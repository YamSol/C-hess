#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "relay.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#else
#include <unistd.h>
#endif

#include "net/conn.h"
#include "net/net.h"
#include "protocol/protocol.h"

#define RELAY_MAX_CLIENTS 64
#define RELAY_MAX_ROOMS 64
#define RELAY_UNFILLED_TIMEOUT_SECONDS 600.0
#define RELAY_PRE_HELLO_TIMEOUT_SECONDS 15.0

#define RELAY_BACKLOG 32

typedef struct {
    Conn conn;
    bool hello;
    bool closing;
    int room;
    double connected_at;
} RelayClient;

typedef struct {
    bool active;
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    int host;
    int guest;
    double created_at;
} RelayRoom;

struct Relay {
    NetSocket listener;
    uint16_t port;
    RelayClient clients[RELAY_MAX_CLIENTS];
    RelayRoom rooms[RELAY_MAX_ROOMS];
};

static const char ROOM_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
_Static_assert(sizeof(ROOM_ALPHABET) - 1 == 32, "room alphabet must have 32 characters");

static double now_seconds(void)
{
#if defined(_WIN32)
    return (double)GetTickCount64() / 1000.0;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1000000000.0;
#endif
}

static bool random_bytes(uint8_t *out, size_t len)
{
#if defined(_WIN32)
    return BCryptGenRandom(NULL, out, (ULONG)len, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
    FILE *file = fopen("/dev/urandom", "rb");
    if (!file) return false;
    size_t got = fread(out, 1, len, file);
    fclose(file);
    return got == len;
#endif
}

static bool room_code_in_use(const Relay *relay, const char *code)
{
    for (int i = 0; i < RELAY_MAX_ROOMS; ++i) {
        if (relay->rooms[i].active && strcmp(relay->rooms[i].code, code) == 0) return true;
    }
    return false;
}

static bool generate_room_code(const Relay *relay, char out[PROTOCOL_ROOM_CODE_LEN + 1])
{
    for (int attempt = 0; attempt < 64; ++attempt) {
        uint8_t bytes[PROTOCOL_ROOM_CODE_LEN];
        if (!random_bytes(bytes, sizeof(bytes))) return false;
        for (size_t i = 0; i < PROTOCOL_ROOM_CODE_LEN; ++i) {
            out[i] = ROOM_ALPHABET[bytes[i] & 31u];
        }
        out[PROTOCOL_ROOM_CODE_LEN] = '\0';
        if (!room_code_in_use(relay, out)) return true;
    }
    return false;
}

static void reset_client(RelayClient *client)
{
    conn_close(&client->conn);
    client->hello = false;
    client->closing = false;
    client->room = -1;
    client->connected_at = 0.0;
}

/* Forward declaration: closing a room may need to drop a peer whose queue overflowed. */
static void force_disconnect(Relay *relay, int slot);

static void close_room(Relay *relay, int room_index, int leaver_slot, bool notify_peer)
{
    if (room_index < 0 || room_index >= RELAY_MAX_ROOMS) return;
    RelayRoom *room = &relay->rooms[room_index];
    if (!room->active) {
        if (leaver_slot >= 0 && leaver_slot < RELAY_MAX_CLIENTS && relay->clients[leaver_slot].room == room_index) {
            relay->clients[leaver_slot].room = -1;
        }
        return;
    }

    int peer = (room->host == leaver_slot) ? room->guest : room->host;
    room->active = false;
    room->host = -1;
    room->guest = -1;
    room->code[0] = '\0';

    if (leaver_slot >= 0 && leaver_slot < RELAY_MAX_CLIENTS && relay->clients[leaver_slot].room == room_index) {
        relay->clients[leaver_slot].room = -1;
    }

    if (peer >= 0 && peer < RELAY_MAX_CLIENTS && peer != leaver_slot) {
        relay->clients[peer].room = -1;
        if (notify_peer && !relay->clients[peer].closing) {
            if (!conn_send_empty(&relay->clients[peer].conn, MSG_PEER_LEFT)) {
                force_disconnect(relay, peer);
            }
        }
    }
}

static void force_disconnect(Relay *relay, int slot)
{
    if (slot < 0 || slot >= RELAY_MAX_CLIENTS) return;
    RelayClient *client = &relay->clients[slot];
    if (!conn_is_open(&client->conn)) {
        client->hello = false;
        client->closing = false;
        client->room = -1;
        return;
    }

    if (client->room >= 0) {
        close_room(relay, client->room, slot, true);
    }
    reset_client(client);
}

static bool send_error(Relay *relay, int slot, uint8_t error)
{
    RelayClient *client = &relay->clients[slot];
    return conn_send(&client->conn, MSG_ERROR, &error, 1);
}

static void fail_and_close(Relay *relay, int slot, uint8_t error)
{
    RelayClient *client = &relay->clients[slot];
    if (!conn_is_open(&client->conn)) return;
    if (client->room >= 0) close_room(relay, client->room, slot, true);
    if (send_error(relay, slot, error)) {
        client->closing = true;
    } else {
        reset_client(client);
    }
}

static bool send_joined(Relay *relay, int slot, const char *code, uint8_t role)
{
    uint8_t payload[PROTOCOL_ROOM_CODE_LEN + 1];
    memcpy(payload, code, PROTOCOL_ROOM_CODE_LEN);
    payload[PROTOCOL_ROOM_CODE_LEN] = role;
    return conn_send(&relay->clients[slot].conn, MSG_JOINED, payload, sizeof(payload));
}

static int find_free_client_slot(const Relay *relay)
{
    for (int i = 0; i < RELAY_MAX_CLIENTS; ++i) {
        if (!conn_is_open(&relay->clients[i].conn)) return i;
    }
    return -1;
}

static int find_free_room(const Relay *relay)
{
    for (int i = 0; i < RELAY_MAX_ROOMS; ++i) {
        if (!relay->rooms[i].active) return i;
    }
    return -1;
}

static int find_room_by_code(const Relay *relay, const char *code)
{
    for (int i = 0; i < RELAY_MAX_ROOMS; ++i) {
        if (relay->rooms[i].active && strcmp(relay->rooms[i].code, code) == 0) return i;
    }
    return -1;
}

static void handle_create_room(Relay *relay, int slot, double now)
{
    RelayClient *client = &relay->clients[slot];
    if (client->room >= 0) {
        if (!send_error(relay, slot, PROTO_ERR_ALREADY_IN_ROOM)) force_disconnect(relay, slot);
        return;
    }

    int room_index = find_free_room(relay);
    if (room_index < 0) {
        fail_and_close(relay, slot, PROTO_ERR_SERVER_FULL);
        return;
    }

    RelayRoom *room = &relay->rooms[room_index];
    if (!generate_room_code(relay, room->code)) {
        fail_and_close(relay, slot, PROTO_ERR_INTERNAL);
        return;
    }

    room->active = true;
    room->host = slot;
    room->guest = -1;
    room->created_at = now;
    client->room = room_index;

    if (!conn_send(&client->conn, MSG_ROOM_CREATED, room->code, PROTOCOL_ROOM_CODE_LEN)) {
        close_room(relay, room_index, slot, false);
        force_disconnect(relay, slot);
    }
}

static void handle_join_room(Relay *relay, int slot, const uint8_t *payload, size_t length)
{
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    if (!protocol_decode_join_room(payload, length, code)) {
        fail_and_close(relay, slot, PROTO_ERR_PROTOCOL);
        return;
    }

    RelayClient *client = &relay->clients[slot];
    if (client->room >= 0) {
        if (!send_error(relay, slot, PROTO_ERR_ALREADY_IN_ROOM)) force_disconnect(relay, slot);
        return;
    }

    int room_index = find_room_by_code(relay, code);
    if (room_index < 0) {
        if (!send_error(relay, slot, PROTO_ERR_ROOM_NOT_FOUND)) force_disconnect(relay, slot);
        return;
    }

    RelayRoom *room = &relay->rooms[room_index];
    if (room->guest >= 0) {
        if (!send_error(relay, slot, PROTO_ERR_ROOM_FULL)) force_disconnect(relay, slot);
        return;
    }
    if (room->host == slot) {
        if (!send_error(relay, slot, PROTO_ERR_ALREADY_IN_ROOM)) force_disconnect(relay, slot);
        return;
    }

    int host_slot = room->host;
    room->guest = slot;
    client->room = room_index;

    if (!send_joined(relay, host_slot, room->code, ROLE_HOST)) {
        force_disconnect(relay, host_slot);
        return;
    }
    if (!client->conn.open || client->room != room_index) return;
    if (!send_joined(relay, slot, room->code, ROLE_GUEST)) {
        force_disconnect(relay, slot);
    }
}

static void handle_game_frame(Relay *relay, int slot, const ProtoFrame *frame)
{
    RelayClient *client = &relay->clients[slot];
    if (client->room < 0) {
        if (!send_error(relay, slot, PROTO_ERR_NOT_IN_ROOM)) force_disconnect(relay, slot);
        return;
    }

    RelayRoom *room = &relay->rooms[client->room];
    int peer = (room->host == slot) ? room->guest : room->host;
    if (peer < 0 || peer >= RELAY_MAX_CLIENTS || !conn_is_open(&relay->clients[peer].conn)) {
        force_disconnect(relay, slot);
        return;
    }

    if (!conn_send(&relay->clients[peer].conn, frame->kind, frame->payload, frame->length)) {
        force_disconnect(relay, peer);
    }
}

static void handle_frame(Relay *relay, int slot, const ProtoFrame *frame, double now)
{
    RelayClient *client = &relay->clients[slot];

    if (frame->kind == MSG_HELLO) {
        if (frame->length != 0 || client->hello) {
            fail_and_close(relay, slot, PROTO_ERR_PROTOCOL);
            return;
        }
        client->hello = true;
        return;
    }

    if (!client->hello) {
        fail_and_close(relay, slot, PROTO_ERR_PROTOCOL);
        return;
    }

    if (frame->kind == MSG_PING) {
        if (frame->length != 0 || !conn_send_empty(&client->conn, MSG_PONG)) {
            force_disconnect(relay, slot);
        }
        return;
    }

    if (frame->kind == MSG_CREATE_ROOM) {
        if (frame->length != 0) {
            fail_and_close(relay, slot, PROTO_ERR_PROTOCOL);
            return;
        }
        handle_create_room(relay, slot, now);
        return;
    }

    if (frame->kind == MSG_JOIN_ROOM) {
        handle_join_room(relay, slot, frame->payload, frame->length);
        return;
    }

    if (protocol_kind_is_game(frame->kind)) {
        handle_game_frame(relay, slot, frame);
        return;
    }

    fail_and_close(relay, slot, PROTO_ERR_PROTOCOL);
}

static void expire_rooms(Relay *relay, double now)
{
    for (int i = 0; i < RELAY_MAX_ROOMS; ++i) {
        RelayRoom *room = &relay->rooms[i];
        if (!room->active || room->guest >= 0) continue;
        if (now - room->created_at <= RELAY_UNFILLED_TIMEOUT_SECONDS) continue;

        int host_slot = room->host;
        room->active = false;
        room->host = -1;
        room->guest = -1;
        room->code[0] = '\0';

        if (host_slot >= 0 && host_slot < RELAY_MAX_CLIENTS) {
            RelayClient *host = &relay->clients[host_slot];
            host->room = -1;
            if (conn_is_open(&host->conn) && !host->closing) {
                uint8_t error = PROTO_ERR_ROOM_EXPIRED;
                if (conn_send(&host->conn, MSG_ERROR, &error, 1)) {
                    host->closing = true;
                } else {
                    force_disconnect(relay, host_slot);
                }
            }
        }
    }
}

static Relay *relay_create_bound(uint16_t port, bool loopback_only, char *err, size_t err_cap)
{
    if (err && err_cap > 0) err[0] = '\0';
    if (!net_init()) {
        if (err && err_cap > 0) snprintf(err, err_cap, "socket startup failed");
        return NULL;
    }

    Relay *relay = (Relay *)calloc(1, sizeof(*relay));
    if (!relay) {
        if (err && err_cap > 0) snprintf(err, err_cap, "out of memory");
        return NULL;
    }

    relay->listener = NET_SOCKET_INVALID;
    for (int i = 0; i < RELAY_MAX_CLIENTS; ++i) {
        conn_init(&relay->clients[i].conn);
        relay->clients[i].room = -1;
    }

    char port_text[16];
    (void)snprintf(port_text, sizeof(port_text), "%u", (unsigned)port);
    if (net_tcp_listen_at(loopback_only ? "127.0.0.1" : NULL, port_text, RELAY_BACKLOG, &relay->listener) != NET_OK) {
        if (err && err_cap > 0) {
            snprintf(err, err_cap, "could not listen on port %u (already in use or unavailable)", (unsigned)port);
        }
        free(relay);
        return NULL;
    }

    if (!net_socket_port(relay->listener, &relay->port)) {
        relay->port = port;
    }
    return relay;
}

Relay *relay_create(uint16_t port, char *err, size_t err_cap)
{
    return relay_create_bound(port, false, err, err_cap);
}

Relay *relay_create_local(uint16_t port, char *err, size_t err_cap)
{
    return relay_create_bound(port, true, err, err_cap);
}

void relay_destroy(Relay *relay)
{
    if (!relay) return;
    if (relay->listener != NET_SOCKET_INVALID) net_close(relay->listener);
    for (int i = 0; i < RELAY_MAX_CLIENTS; ++i) {
        conn_close(&relay->clients[i].conn);
    }
    free(relay);
}

uint16_t relay_port(const Relay *relay)
{
    return relay ? relay->port : 0;
}

void relay_poll(Relay *relay)
{
    if (!relay) return;
    double now = now_seconds();

    /* Accept every pending connection. */
    for (;;) {
        NetSocket sock = NET_SOCKET_INVALID;
        NetResult accepted = net_tcp_accept(relay->listener, &sock);
        if (accepted == NET_WOULD_BLOCK) break;
        if (accepted != NET_OK) break;

        int slot = find_free_client_slot(relay);
        if (slot < 0) {
            net_close(sock);
            continue;
        }

        RelayClient *client = &relay->clients[slot];
        conn_open(&client->conn, sock);
        client->hello = false;
        client->closing = false;
        client->room = -1;
        client->connected_at = now;
    }

    for (int slot = 0; slot < RELAY_MAX_CLIENTS; ++slot) {
        RelayClient *client = &relay->clients[slot];
        if (!conn_is_open(&client->conn)) continue;

        /* Flush anything queued earlier. */
        ConnResult flushed = conn_flush(&client->conn);
        if (flushed == CONN_CLOSED || flushed == CONN_ERROR) {
            force_disconnect(relay, slot);
            continue;
        }
        if (client->closing && client->conn.out_count == 0) {
            reset_client(client);
            continue;
        }
        if (client->closing) continue;

        if (!client->hello && now - client->connected_at > RELAY_PRE_HELLO_TIMEOUT_SECONDS) {
            force_disconnect(relay, slot);
            continue;
        }

        /* Drain all complete frames currently available. */
        bool disconnected = false;
        for (;;) {
            ProtoFrame frame;
            ConnResult received = conn_receive(&client->conn, &frame);
            if (received == CONN_AGAIN) break;
            if (received != CONN_OK) {
                force_disconnect(relay, slot);
                disconnected = true;
                break;
            }

            handle_frame(relay, slot, &frame, now);
            client = &relay->clients[slot];

            if (!conn_is_open(&client->conn)) {
                disconnected = true;
                break;
            }
            if (client->closing) break;
            if (client->room < 0 || !relay->rooms[client->room].active) {
                /* keep draining: a client may queue CREATE after PEER_LEFT, etc. */
            }
        }
        if (disconnected) continue;

        /* Push responses out immediately so one poll can complete a handshake. */
        client = &relay->clients[slot];
        if (conn_is_open(&client->conn)) {
            flushed = conn_flush(&client->conn);
            if (flushed == CONN_CLOSED || flushed == CONN_ERROR) {
                force_disconnect(relay, slot);
                continue;
            }
            if (client->closing && client->conn.out_count == 0) {
                reset_client(client);
            }
        }
    }

    expire_rooms(relay, now);
}

void relay_sleep_ms(unsigned milliseconds)
{
#if defined(_WIN32)
    Sleep(milliseconds);
#else
    usleep(milliseconds * 1000u);
#endif
}

static bool ascii_equal_nocase(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0') {
        unsigned char a = (unsigned char)*left++;
        unsigned char b = (unsigned char)*right++;
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return *left == '\0' && *right == '\0';
}

static bool parse_ipv4_octet(const char **cursor, unsigned *out)
{
    const char *p = *cursor;
    unsigned value = 0;
    int digits = 0;
    while (*p >= '0' && *p <= '9') {
        if (++digits > 3) return false;
        value = value * 10u + (unsigned)(*p - '0');
        if (value > 255u) return false;
        ++p;
    }
    if (digits == 0) return false;
    *cursor = p;
    *out = value;
    return true;
}

bool relay_host_is_loopback(const char *host)
{
    if (!host || host[0] == '\0') return false;
    if (ascii_equal_nocase(host, "localhost")) return true;
    if (strcmp(host, "::1") == 0 || strcmp(host, "[::1]") == 0) return true;

    const char *p = host;
    unsigned first = 0;
    if (!parse_ipv4_octet(&p, &first) || *p != '.') return false;
    ++p;
    for (int part = 0; part < 3; ++part) {
        unsigned octet = 0;
        if (!parse_ipv4_octet(&p, &octet)) return false;
        if (part < 2) {
            if (*p != '.') return false;
            ++p;
        }
    }
    return *p == '\0' && first == 127u;
}

bool relay_parse_port(const char *text, uint16_t *port_out)
{
    if (!text || text[0] == '\0') return false;
    unsigned long value = 0;
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') return false;
        value = value * 10ul + (unsigned long)(*p - '0');
        if (value > 65535ul) return false;
    }
    if (value == 0ul) return false;
    if (port_out) *port_out = (uint16_t)value;
    return true;
}
