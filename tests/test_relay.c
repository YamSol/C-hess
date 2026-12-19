#include "test.h"

#include <stdlib.h>

#include "net/conn.h"
#include "net/net.h"
#include "protocol/protocol.h"
#include "relay/relay.h"

#define PUMP_LIMIT 4000

static bool wait_connected(Relay *relay, NetSocket sock)
{
    for (int i = 0; i < PUMP_LIMIT; ++i) {
        NetResult result = net_connect_poll(sock);
        if (result == NET_OK) return true;
        if (result != NET_WOULD_BLOCK) return false;
        relay_poll(relay);
        relay_sleep_ms(1);
    }
    return false;
}

static bool peer_connect(Relay *relay, const char *name, Conn **out)
{
    char port_text[16];
    (void)snprintf(port_text, sizeof(port_text), "%u", (unsigned)relay_port(relay));

    NetSocket sock = net_tcp_connect_start("127.0.0.1", port_text);
    if (sock == NET_SOCKET_INVALID) {
        fprintf(stderr, "  %s: connect_start failed\n", name);
        return false;
    }
    if (!wait_connected(relay, sock)) {
        fprintf(stderr, "  %s: connect timed out\n", name);
        net_close(sock);
        return false;
    }

    Conn *conn = (Conn *)calloc(1, sizeof(*conn));
    if (!conn) {
        net_close(sock);
        return false;
    }
    conn_open(conn, sock);
    *out = conn;
    return true;
}

static void peer_close(Conn *conn)
{
    if (!conn) return;
    conn_close(conn);
    free(conn);
}

static bool peer_send(Relay *relay, Conn *conn, uint8_t kind, const void *payload, size_t len)
{
    if (!conn_send(conn, kind, payload, len)) return false;
    for (int i = 0; i < PUMP_LIMIT; ++i) {
        ConnResult result = conn_flush(conn);
        if (result == CONN_OK) return true;
        if (result != CONN_AGAIN) return false;
        relay_poll(relay);
        relay_sleep_ms(1);
    }
    return false;
}

static bool peer_send_empty(Relay *relay, Conn *conn, uint8_t kind)
{
    return peer_send(relay, conn, kind, NULL, 0);
}

static bool peer_wait(Relay *relay, Conn *conn, ProtoFrame *out)
{
    for (int i = 0; i < PUMP_LIMIT; ++i) {
        ConnResult result = conn_receive(conn, out);
        if (result == CONN_OK) return true;
        if (result != CONN_AGAIN) {
            fprintf(stderr, "  peer_wait: connection ended (result %d)\n", (int)result);
            return false;
        }
        relay_poll(relay);
        (void)conn_flush(conn);
        relay_sleep_ms(1);
    }
    fprintf(stderr, "  peer_wait: timed out\n");
    return false;
}

static bool wait_error(Relay *relay, Conn *conn, uint8_t expected)
{
    ProtoFrame frame;
    if (!peer_wait(relay, conn, &frame)) return false;
    if (frame.kind != MSG_ERROR) {
        fprintf(stderr, "  expected ERROR, got kind 0x%02X\n", (unsigned)frame.kind);
        return false;
    }
    uint8_t error = 0;
    if (!protocol_decode_error(frame.payload, frame.length, &error)) return false;
    if (error != expected) {
        fprintf(stderr, "  expected relay error %u, got %u\n", (unsigned)expected, (unsigned)error);
        return false;
    }
    return true;
}

static bool expect_joined(Relay *relay, Conn *conn, const char *code, uint8_t expected_role)
{
    ProtoFrame frame;
    if (!peer_wait(relay, conn, &frame)) return false;
    if (frame.kind != MSG_JOINED) {
        fprintf(stderr, "  expected JOINED, got kind 0x%02X\n", (unsigned)frame.kind);
        return false;
    }
    char joined_code[PROTOCOL_ROOM_CODE_LEN + 1];
    uint8_t role = 0;
    if (!protocol_decode_joined(frame.payload, frame.length, joined_code, &role)) return false;
    return strcmp(joined_code, code) == 0 && role == expected_role;
}

void test_relay_loopback(void)
{
    TEST_CHECK(relay_host_is_loopback("127.0.0.1"));
    TEST_CHECK(relay_host_is_loopback("127.0.0.42"));
    TEST_CHECK(relay_host_is_loopback("localhost"));
    TEST_CHECK(relay_host_is_loopback("LOCALHOST"));
    TEST_CHECK(relay_host_is_loopback("::1"));
    TEST_CHECK(!relay_host_is_loopback("192.168.0.10"));
    TEST_CHECK(!relay_host_is_loopback("127.0.0.256"));
    TEST_CHECK(!relay_host_is_loopback("127.0.0"));
    TEST_CHECK(!relay_host_is_loopback("127.0.0.1.5"));
    TEST_CHECK(!relay_host_is_loopback(""));
    TEST_CHECK(!relay_host_is_loopback(NULL));

    uint16_t parsed_port = 0;
    TEST_CHECK(relay_parse_port("7777", &parsed_port));
    TEST_EQ_INT(parsed_port, 7777);
    TEST_CHECK(relay_parse_port("65535", &parsed_port));
    TEST_EQ_INT(parsed_port, 65535);
    TEST_CHECK(!relay_parse_port("0", &parsed_port));
    TEST_CHECK(!relay_parse_port("65536", &parsed_port));
    TEST_CHECK(!relay_parse_port("80x", &parsed_port));
    TEST_CHECK(!relay_parse_port("", &parsed_port));

    char error[160];
    Relay *relay = relay_create(0, error, sizeof(error));
    TEST_CHECK(relay != NULL);
    if (!relay) {
        fprintf(stderr, "  relay_create failed: %s\n", error);
        return;
    }
    TEST_CHECK(relay_port(relay) != 0);

    /* The listening port is exclusive: a second relay cannot bind it. */
    Relay *duplicate = relay_create(relay_port(relay), error, sizeof(error));
    TEST_CHECK(duplicate == NULL);
    if (duplicate) relay_destroy(duplicate);

    /* Embedded hosts can bind loopback only. */
    Relay *local_relay = relay_create_local(0, error, sizeof(error));
    TEST_CHECK(local_relay != NULL && relay_port(local_relay) != 0);
    if (local_relay) relay_destroy(local_relay);

    Conn *host = NULL;
    Conn *guest = NULL;
    Conn *extra = NULL;
    Conn *guest2 = NULL;
    Conn *raw = NULL;

    TEST_CHECK(peer_connect(relay, "host", &host));
    TEST_CHECK(peer_connect(relay, "guest", &guest));
    TEST_CHECK(peer_connect(relay, "extra", &extra));
    if (!host || !guest || !extra) goto cleanup;

    TEST_CHECK(peer_send_empty(relay, host, MSG_HELLO));
    TEST_CHECK(peer_send_empty(relay, guest, MSG_HELLO));
    TEST_CHECK(peer_send_empty(relay, extra, MSG_HELLO));

    /* Host creates a room and gets a six-character code. */
    TEST_CHECK(peer_send_empty(relay, host, MSG_CREATE_ROOM));
    ProtoFrame frame;
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    TEST_CHECK(peer_wait(relay, host, &frame));
    TEST_EQ_INT(frame.kind, MSG_ROOM_CREATED);
    TEST_CHECK(protocol_decode_room_created(frame.payload, frame.length, code));
    TEST_CHECK(protocol_room_code_valid(code));

    /* Guest joins and both sides learn their roles. */
    uint8_t join_payload[PROTOCOL_ROOM_CODE_LEN];
    memcpy(join_payload, code, sizeof(join_payload));
    TEST_CHECK(peer_send(relay, guest, MSG_JOIN_ROOM, join_payload, sizeof(join_payload)));
    TEST_CHECK(expect_joined(relay, host, code, ROLE_HOST));
    TEST_CHECK(expect_joined(relay, guest, code, ROLE_GUEST));

    /* A third client cannot join a full room or a code that does not exist. */
    TEST_CHECK(peer_send(relay, extra, MSG_JOIN_ROOM, join_payload, sizeof(join_payload)));
    TEST_CHECK(wait_error(relay, extra, PROTO_ERR_ROOM_FULL));

    char missing[PROTOCOL_ROOM_CODE_LEN + 1];
    memcpy(missing, code, sizeof(missing));
    missing[5] = (missing[5] == 'A') ? 'B' : 'A';
    TEST_CHECK(peer_send(relay, extra, MSG_JOIN_ROOM, missing, PROTOCOL_ROOM_CODE_LEN));
    TEST_CHECK(wait_error(relay, extra, PROTO_ERR_ROOM_NOT_FOUND));

    /* Ping is answered by the relay and keeps the connection open. */
    TEST_CHECK(peer_send_empty(relay, extra, MSG_PING));
    TEST_CHECK(peer_wait(relay, extra, &frame));
    TEST_EQ_INT(frame.kind, MSG_PONG);

    /* Game frames are forwarded opaquely in both directions. */
    static const uint8_t snapshot_payload[] = { 9, 8, 7, 6 };
    TEST_CHECK(peer_send(relay, host, MSG_SNAPSHOT, snapshot_payload, sizeof(snapshot_payload)));
    TEST_CHECK(peer_wait(relay, guest, &frame));
    TEST_EQ_INT(frame.kind, MSG_SNAPSHOT);
    TEST_EQ_INT(frame.length, sizeof(snapshot_payload));
    TEST_CHECK(memcmp(frame.payload, snapshot_payload, sizeof(snapshot_payload)) == 0);

    static const uint8_t move_payload[] = { 1, 2, 3 };
    TEST_CHECK(peer_send(relay, guest, MSG_MOVE_REQUEST, move_payload, sizeof(move_payload)));
    TEST_CHECK(peer_wait(relay, host, &frame));
    TEST_EQ_INT(frame.kind, MSG_MOVE_REQUEST);
    TEST_EQ_INT(frame.length, sizeof(move_payload));
    TEST_CHECK(memcmp(frame.payload, move_payload, sizeof(move_payload)) == 0);

    /* Host leaves: guest is notified and the room is gone. */
    peer_close(host);
    host = NULL;
    TEST_CHECK(peer_wait(relay, guest, &frame));
    TEST_EQ_INT(frame.kind, MSG_PEER_LEFT);

    /* After PEER_LEFT, game frames are refused but a new room can be created. */
    TEST_CHECK(peer_send_empty(relay, guest, MSG_RESYNC_REQUEST));
    TEST_CHECK(wait_error(relay, guest, PROTO_ERR_NOT_IN_ROOM));

    TEST_CHECK(peer_send_empty(relay, guest, MSG_CREATE_ROOM));
    TEST_CHECK(peer_wait(relay, guest, &frame));
    TEST_EQ_INT(frame.kind, MSG_ROOM_CREATED);
    char code2[PROTOCOL_ROOM_CODE_LEN + 1];
    TEST_CHECK(protocol_decode_room_created(frame.payload, frame.length, code2));

    TEST_CHECK(peer_connect(relay, "guest2", &guest2));
    if (guest2) {
        TEST_CHECK(peer_send_empty(relay, guest2, MSG_HELLO));
        uint8_t join2[PROTOCOL_ROOM_CODE_LEN];
        memcpy(join2, code2, sizeof(join2));
        TEST_CHECK(peer_send(relay, guest2, MSG_JOIN_ROOM, join2, sizeof(join2)));
        TEST_CHECK(expect_joined(relay, guest, code2, ROLE_HOST));
        TEST_CHECK(expect_joined(relay, guest2, code2, ROLE_GUEST));
    }

    /* A client that skips HELLO gets PROTOCOL and is disconnected. */
    TEST_CHECK(peer_connect(relay, "raw", &raw));
    if (raw) {
        TEST_CHECK(peer_send_empty(relay, raw, MSG_PING));
        TEST_CHECK(wait_error(relay, raw, PROTO_ERR_PROTOCOL));
        bool closed = false;
        for (int i = 0; i < PUMP_LIMIT && !closed; ++i) {
            ConnResult result = conn_receive(raw, &frame);
            if (result == CONN_AGAIN) {
                relay_poll(relay);
                relay_sleep_ms(1);
            } else if (result == CONN_CLOSED || result == CONN_ERROR) {
                closed = true;
            }
        }
        TEST_CHECK(closed);
    }

cleanup:
    peer_close(host);
    peer_close(guest);
    peer_close(extra);
    peer_close(guest2);
    peer_close(raw);
    relay_destroy(relay);
    net_shutdown();
}
