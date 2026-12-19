#include "online.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "net/conn.h"
#include "net/net.h"
#include "protocol/protocol.h"

#define ONLINE_CHAT_MAX 64
#define ONLINE_CHAT_TEXT_CAP (PROTOCOL_CHAT_TEXT_MAX + 1)
#define ONLINE_CLOCK_BASE_MS 60000u
#define ONLINE_CLOCK_RESEND_SECONDS 0.5

static double online_now_seconds(void)
{
#if defined(_WIN32)
    return (double)GetTickCount64() / 1000.0;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1000000000.0;
#endif
}

typedef struct {
    bool local;
    char text[ONLINE_CHAT_TEXT_CAP];
} OnlineChatEntry;

typedef enum {
    INTENT_NONE = 0,
    INTENT_HOST,
    INTENT_JOIN
} ConnectIntent;

typedef struct {
    bool valid;
    Position pos;
    uint32_t ply;
    uint8_t host_color;
    uint8_t result;
    uint8_t end_reason;
    uint8_t claimable;
    size_t san_count;
    uint32_t san_base_ply;
    char sans[CHESS_MAX_PLIES][PROTOCOL_SAN_MAX];
} GuestView;

struct OnlineSession {
    OnlineState state;
    Conn conn;
    NetSocket connect_sock;
    ConnectIntent intent;
    char relay_host[128];
    char relay_port[16];
    char room_code[PROTOCOL_ROOM_CODE_LEN + 1];
    char message[200];
    ChessColor host_color;
    bool awaiting_snapshot;
    bool move_pending;
    bool draw_offered_to_local;
    bool draw_offer_pending;
    bool rematch_offered_to_local;
    bool rematch_pending;

    /* Host-authoritative clock (60000 ms base, no increment). */
    bool clock_active;
    bool clock_running_valid;
    uint32_t clock_remaining_ms[2];
    ChessColor clock_running;
    double clock_last_tick;
    double clock_last_broadcast;

    /* Local chat log; quick messages store their resolved text. */
    OnlineChatEntry chat[ONLINE_CHAT_MAX];
    size_t chat_count;

    Game game;
    GuestView view;

    /* Guest per-ply position snapshots and last-move hints for history preview. */
    Position history[CHESS_MAX_PLIES + 1];
    uint8_t history_valid[CHESS_MAX_PLIES + 1];
    uint8_t move_from[CHESS_MAX_PLIES + 1];
    uint8_t move_to[CHESS_MAX_PLIES + 1];
    uint8_t move_valid[CHESS_MAX_PLIES + 1];
};

static void fail_with(OnlineSession *session, const char *format, ...)
{
    char text[sizeof(session->message)];
    va_list args;
    va_start(args, format);
    (void)vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    if (session->connect_sock != NET_SOCKET_INVALID) {
        net_close(session->connect_sock);
        session->connect_sock = NET_SOCKET_INVALID;
    }
    conn_close(&session->conn);

    session->state = ONLINE_FAILED;
    session->intent = INTENT_NONE;
    session->awaiting_snapshot = false;
    session->move_pending = false;
    session->draw_offered_to_local = false;
    session->draw_offer_pending = false;
    session->rematch_offered_to_local = false;
    session->rematch_pending = false;
    (void)memcpy(session->message, text, sizeof(session->message));
}

static void set_notice(OnlineSession *session, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    (void)vsnprintf(session->message, sizeof(session->message), format, args);
    va_end(args);
}

static bool session_is_host_role(const OnlineSession *session)
{
    return session->state == ONLINE_HOST_WAITING || session->state == ONLINE_HOST_PLAYING;
}

static bool send_wire(OnlineSession *session, bool encoded, const uint8_t *wire, size_t wire_len)
{
    if (!encoded) {
        fail_with(session, "Could not encode a message.");
        return false;
    }
    if (!conn_send_wire(&session->conn, wire, wire_len)) {
        fail_with(session, "Connection to the relay was lost.");
        return false;
    }
    return true;
}

static bool send_empty(OnlineSession *session, uint8_t kind)
{
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    bool ok = protocol_frame_encode(kind, NULL, 0, wire, sizeof(wire), &wire_len);
    return send_wire(session, ok, wire, wire_len);
}

static bool send_accept(OnlineSession *session, uint8_t kind, bool accept)
{
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    bool ok = protocol_encode_accept(kind, accept, wire, sizeof(wire), &wire_len);
    return send_wire(session, ok, wire, wire_len);
}

static bool send_move_rejected(OnlineSession *session, uint32_t expected_ply, uint8_t reason)
{
    MoveRejectedMsg msg;
    msg.expected_ply = expected_ply;
    msg.reason = reason;
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    bool ok = protocol_encode_move_rejected(&msg, wire, sizeof(wire), &wire_len);
    return send_wire(session, ok, wire, wire_len);
}

static bool host_send_clock(OnlineSession *session)
{
    if (!session->clock_active) return true;
    ClockMsg msg;
    msg.white_ms = session->clock_remaining_ms[CHESS_WHITE];
    msg.black_ms = session->clock_remaining_ms[CHESS_BLACK];
    msg.running = session->clock_running_valid ? (uint8_t)session->clock_running : 2u;
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    bool ok = protocol_encode_clock_update(&msg, wire, sizeof(wire), &wire_len);
    return send_wire(session, ok, wire, wire_len);
}

static void host_clock_reset(OnlineSession *session)
{
    double now = online_now_seconds();
    session->clock_active = true;
    session->clock_running_valid = true;
    session->clock_remaining_ms[CHESS_WHITE] = ONLINE_CLOCK_BASE_MS;
    session->clock_remaining_ms[CHESS_BLACK] = ONLINE_CLOCK_BASE_MS;
    session->clock_running = CHESS_WHITE;
    session->clock_last_tick = now;
    session->clock_last_broadcast = now;
}

static bool host_broadcast_snapshot(OnlineSession *session, const char *last_san)
{
    SnapshotMsg msg;
    (void)memset(&msg, 0, sizeof(msg));
    msg.ply = (uint32_t)session->game.count;
    msg.host_color = (uint8_t)session->host_color;
    msg.result = (uint8_t)session->game.result;
    msg.end_reason = (uint8_t)session->game.end_reason;
    msg.claimable = (uint8_t)game_claimable_draw(&session->game);

    const Position *pos = &session->game.plies[session->game.count].pos;
    if (!position_to_fen(pos, msg.fen, sizeof(msg.fen))) {
        fail_with(session, "Could not encode the position.");
        return false;
    }
    if (last_san && last_san[0] != '\0') {
        (void)snprintf(msg.last_san, sizeof(msg.last_san), "%s", last_san);
    }

    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    bool ok = protocol_encode_snapshot(&msg, wire, sizeof(wire), &wire_len);
    if (!send_wire(session, ok, wire, wire_len)) return false;
    session->message[0] = '\0';

    if (last_san && last_san[0] != '\0' && session->game.count > 0) {
        Move hint_move = session->game.plies[session->game.count].move;
        bool hint_ok = protocol_encode_move_hint((uint8_t)hint_move.from, (uint8_t)hint_move.to,
                                                 wire, sizeof(wire), &wire_len);
        if (!send_wire(session, hint_ok, wire, wire_len)) return false;
    }

    if (session->clock_active) {
        double now = online_now_seconds();
        if (session->game.result != GAME_RESULT_NONE) {
            session->clock_running_valid = false;
        } else {
            session->clock_running_valid = true;
            session->clock_running = pos->side_to_move;
        }
        session->clock_last_tick = now;
        session->clock_last_broadcast = now;
        if (!host_send_clock(session)) return false;
    }
    return true;
}

/* Deducts elapsed time from the side to move and flags it at zero. */
static void host_clock_advance(OnlineSession *session, double now)
{
    if (session->state != ONLINE_HOST_PLAYING || !session->clock_active) return;
    if (!session->clock_running_valid || session->game.result != GAME_RESULT_NONE) {
        session->clock_last_tick = now;
        return;
    }
    double elapsed = now - session->clock_last_tick;
    if (elapsed < 0.0) elapsed = 0.0;
    session->clock_last_tick = now;
    uint64_t elapsed_ms = (uint64_t)(elapsed * 1000.0 + 0.5);
    uint32_t *remaining = &session->clock_remaining_ms[session->clock_running];
    if (elapsed_ms >= (uint64_t)*remaining) {
        *remaining = 0;
        ChessColor flagged = session->clock_running;
        session->clock_running_valid = false;
        if (game_timeout(&session->game, flagged)) {
            session->draw_offered_to_local = false;
            session->draw_offer_pending = false;
            session->rematch_offered_to_local = false;
            session->rematch_pending = false;
        }
        (void)host_broadcast_snapshot(session, NULL);
    } else {
        *remaining -= (uint32_t)elapsed_ms;
    }
}

static void host_start_rematch(OnlineSession *session)
{
    session->host_color = (ChessColor)(session->host_color ^ 1u);
    session->draw_offered_to_local = false;
    session->draw_offer_pending = false;
    session->rematch_offered_to_local = false;
    session->rematch_pending = false;
    session->chat_count = 0;

    if (!game_init(&session->game)) {
        fail_with(session, "Could not start a new game.");
        return;
    }
    host_clock_reset(session);
    (void)host_broadcast_snapshot(session, NULL);
}

static void host_handle_move_request(OnlineSession *session, const ProtoFrame *frame)
{
    MoveRequestMsg request;
    if (!protocol_decode_move_request(frame->payload, frame->length, &request)) {
        fail_with(session, "Opponent sent a malformed move.");
        return;
    }

    host_clock_advance(session, online_now_seconds());
    if (session->state == ONLINE_FAILED) return;
    if (session->game.result != GAME_RESULT_NONE) {
        (void)send_move_rejected(session, request.expected_ply, MOVE_REJECT_GAME_OVER);
        return;
    }
    if (request.expected_ply != (uint32_t)session->game.count) {
        (void)send_move_rejected(session, request.expected_ply, MOVE_REJECT_STALE_PLY);
        return;
    }

    const Position *pos = &session->game.plies[session->game.count].pos;
    if (pos->side_to_move == session->host_color) {
        (void)send_move_rejected(session, request.expected_ply, MOVE_REJECT_NOT_YOUR_TURN);
        return;
    }

    Move move = {
        .from = (Square)request.from,
        .to = (Square)request.to,
        .promo = (PieceType)request.promo
    };
    if (!game_play(&session->game, move)) {
        (void)send_move_rejected(session, request.expected_ply, MOVE_REJECT_ILLEGAL);
        return;
    }

    char san[PROTOCOL_SAN_MAX];
    if (!game_ply_san(&session->game, session->game.count, san, sizeof(san))) san[0] = '\0';
    if (session->game.result != GAME_RESULT_NONE) {
        session->draw_offered_to_local = false;
        session->draw_offer_pending = false;
    }
    (void)host_broadcast_snapshot(session, san);
}

static void guest_handle_snapshot(OnlineSession *session, const ProtoFrame *frame)
{
    SnapshotMsg msg;
    if (!protocol_decode_snapshot(frame->payload, frame->length, &msg)) {
        fail_with(session, "Host sent a malformed position.");
        return;
    }
    if (msg.end_reason > GAME_END_TIMEOUT) {
        fail_with(session, "Host sent an invalid game status.");
        return;
    }
    if (msg.claimable != GAME_END_NONE &&
        msg.claimable != GAME_END_FIFTY_MOVES_CLAIM &&
        msg.claimable != GAME_END_THREEFOLD_REPETITION_CLAIM) {
        fail_with(session, "Host sent an invalid draw status.");
        return;
    }

    Position pos;
    if (!position_from_fen(&pos, msg.fen)) {
        fail_with(session, "Host sent an invalid position.");
        return;
    }

    GuestView *view = &session->view;
    bool had_view = view->valid;
    uint32_t old_ply = had_view ? view->ply : 0;
    GameResult old_result = had_view ? (GameResult)view->result : GAME_RESULT_NONE;

    size_t count = view->san_count;
    uint32_t base = view->san_base_ply;

    if (!had_view) {
        count = 0;
        base = msg.ply;
    } else if (msg.ply == 0) {
        count = 0;
        base = 0;
    } else if (msg.ply == old_ply + 1) {
        if (msg.last_san_length > 0 && count < CHESS_MAX_PLIES) {
            size_t len = msg.last_san_length;
            if (len >= PROTOCOL_SAN_MAX) len = PROTOCOL_SAN_MAX - 1;
            memcpy(view->sans[count], msg.last_san, len);
            view->sans[count][len] = '\0';
            ++count;
        }
    } else if (msg.ply == old_ply) {
        /* State-only update: history stays. */
    } else if (msg.ply > old_ply) {
        /* Jumped forward (resync): history restarts at this ply. */
        count = 0;
        base = msg.ply;
    } else {
        /* Jumped backward; keep the prefix that still matches. */
        if (msg.ply >= base && (size_t)(msg.ply - base) <= count) {
            count = (size_t)(msg.ply - base);
        } else {
            count = 0;
            base = msg.ply;
        }
    }

    view->san_count = count;
    view->san_base_ply = base;
    view->pos = pos;
    view->ply = msg.ply;
    view->host_color = msg.host_color;
    view->result = msg.result;
    view->end_reason = msg.end_reason;
    view->claimable = msg.claimable;
    view->valid = true;

    session->host_color = (ChessColor)msg.host_color;
    session->move_pending = false;
    session->awaiting_snapshot = false;
    session->message[0] = '\0';

    if (msg.result != GAME_RESULT_NONE) {
        session->draw_offered_to_local = false;
        session->draw_offer_pending = false;
    }
    if (old_result != GAME_RESULT_NONE && msg.result == GAME_RESULT_NONE) {
        /* A rematch started. */
        session->rematch_offered_to_local = false;
        session->rematch_pending = false;
        session->draw_offered_to_local = false;
        session->draw_offer_pending = false;
        session->chat_count = 0;
    }

    if (msg.ply == 0) {
        (void)memset(session->history_valid, 0, sizeof(session->history_valid));
        (void)memset(session->move_valid, 0, sizeof(session->move_valid));
    } else if (had_view && msg.ply < old_ply) {
        for (size_t ply = (size_t)msg.ply + 1; ply <= CHESS_MAX_PLIES; ++ply) {
            session->history_valid[ply] = 0;
            session->move_valid[ply] = 0;
        }
    }
    if (msg.ply <= CHESS_MAX_PLIES) {
        session->history[msg.ply] = pos;
        session->history_valid[msg.ply] = 1;
    }
}

static void guest_handle_move_rejected(OnlineSession *session, const ProtoFrame *frame)
{
    MoveRejectedMsg rejected;
    if (!protocol_decode_move_rejected(frame->payload, frame->length, &rejected)) {
        fail_with(session, "Host sent a malformed rejection.");
        return;
    }
    session->move_pending = false;
    set_notice(session, "Move rejected: %s.", protocol_reject_text(rejected.reason));
    if (rejected.reason == MOVE_REJECT_STALE_PLY) {
        if (send_empty(session, MSG_RESYNC_REQUEST)) session->awaiting_snapshot = true;
    }
}

static void host_handle_draw_offer(OnlineSession *session, const ProtoFrame *frame)
{
    if (frame->length != 0) {
        fail_with(session, "Opponent sent a malformed draw offer.");
        return;
    }
    if (session->game.result != GAME_RESULT_NONE) return;

    if (session->draw_offer_pending) {
        /* Both sides offered: treat as agreement. */
        session->draw_offer_pending = false;
        session->draw_offered_to_local = false;
        if (game_agree_draw(&session->game)) (void)host_broadcast_snapshot(session, NULL);
        return;
    }
    session->draw_offered_to_local = true;
}

static void host_handle_draw_response(OnlineSession *session, const ProtoFrame *frame)
{
    bool accept = false;
    if (!protocol_decode_accept(frame->payload, frame->length, &accept)) {
        fail_with(session, "Opponent sent a malformed draw response.");
        return;
    }
    if (!session->draw_offer_pending) return;
    session->draw_offer_pending = false;
    if (accept) {
        session->draw_offered_to_local = false;
        if (session->game.result == GAME_RESULT_NONE && game_agree_draw(&session->game)) {
            (void)host_broadcast_snapshot(session, NULL);
        }
    } else {
        set_notice(session, "Draw offer declined.");
    }
}

static void guest_handle_draw_offer(OnlineSession *session, const ProtoFrame *frame)
{
    if (frame->length != 0) {
        fail_with(session, "Host sent a malformed draw offer.");
        return;
    }
    if (!session->view.valid || session->view.result != GAME_RESULT_NONE) return;

    if (session->draw_offer_pending) {
        /* Both sides offered: tell the host we accept. */
        if (send_accept(session, MSG_DRAW_RESPONSE, true)) session->awaiting_snapshot = true;
        return;
    }
    session->draw_offered_to_local = true;
}

static void guest_handle_draw_response(OnlineSession *session, const ProtoFrame *frame)
{
    bool accept = false;
    if (!protocol_decode_accept(frame->payload, frame->length, &accept)) {
        fail_with(session, "Host sent a malformed draw response.");
        return;
    }
    if (!session->draw_offer_pending) return;
    session->draw_offer_pending = false;
    if (!accept) set_notice(session, "Draw offer declined.");
}

static void host_handle_rematch_request(OnlineSession *session, const ProtoFrame *frame)
{
    if (frame->length != 0) {
        fail_with(session, "Opponent sent a malformed rematch request.");
        return;
    }
    if (session->game.result == GAME_RESULT_NONE) return;

    if (session->rematch_pending) {
        host_start_rematch(session);
        return;
    }
    session->rematch_offered_to_local = true;
}

static void host_handle_rematch_response(OnlineSession *session, const ProtoFrame *frame)
{
    bool accept = false;
    if (!protocol_decode_accept(frame->payload, frame->length, &accept)) {
        fail_with(session, "Opponent sent a malformed rematch response.");
        return;
    }
    if (!session->rematch_pending) return;
    session->rematch_pending = false;
    if (accept) {
        host_start_rematch(session);
    } else {
        set_notice(session, "Rematch declined.");
    }
}

static void guest_handle_rematch_request(OnlineSession *session, const ProtoFrame *frame)
{
    if (frame->length != 0) {
        fail_with(session, "Host sent a malformed rematch request.");
        return;
    }
    if (!session->view.valid || session->view.result == GAME_RESULT_NONE) return;

    if (session->rematch_pending) {
        if (send_accept(session, MSG_REMATCH_RESPONSE, true)) session->awaiting_snapshot = true;
        return;
    }
    session->rematch_offered_to_local = true;
}

static void guest_handle_rematch_response(OnlineSession *session, const ProtoFrame *frame)
{
    bool accept = false;
    if (!protocol_decode_accept(frame->payload, frame->length, &accept)) {
        fail_with(session, "Host sent a malformed rematch response.");
        return;
    }
    if (!session->rematch_pending) return;
    session->rematch_pending = false;
    if (!accept) set_notice(session, "Rematch declined.");
}

static void chat_append(OnlineSession *session, bool local, const char *text)
{
    if (session->chat_count >= ONLINE_CHAT_MAX) {
        (void)memmove(&session->chat[0], &session->chat[1],
                      (ONLINE_CHAT_MAX - 1) * sizeof(session->chat[0]));
        session->chat_count = ONLINE_CHAT_MAX - 1;
    }
    OnlineChatEntry *entry = &session->chat[session->chat_count];
    entry->local = local;
    (void)snprintf(entry->text, sizeof(entry->text), "%s", text);
    ++session->chat_count;
}

static size_t sanitize_chat_text(const char *input, char *out, size_t cap)
{
    if (!input || !out || cap == 0) return 0;
    size_t written = 0;
    bool pending_space = false;
    for (const unsigned char *p = (const unsigned char *)input; *p != '\0'; ++p) {
        unsigned char c = *p;
        if (c < 0x20 || c == 0x7f) {
            if (c == '\n' || c == '\r' || c == '\t') pending_space = written > 0;
            continue;
        }
        if (c == ' ') {
            if (written > 0) pending_space = true;
            continue;
        }
        if (pending_space) {
            if (written + 1 >= cap) break;
            out[written++] = ' ';
            pending_space = false;
        }
        if (written + 1 >= cap) break;
        out[written++] = (char)c;
    }
    out[written] = '\0';
    return written;
}

static void handle_chat(OnlineSession *session, const ProtoFrame *frame)
{
    ChatMsg msg;
    if (!protocol_decode_chat(frame->payload, frame->length, &msg)) {
        fail_with(session, "Opponent sent a malformed chat message.");
        return;
    }
    if (msg.kind == CHAT_KIND_QUICK) {
        chat_append(session, false, protocol_chat_quick_text(msg.quick_id));
    } else {
        char clean[ONLINE_CHAT_TEXT_CAP];
        if (sanitize_chat_text(msg.text, clean, sizeof(clean)) == 0) return;
        chat_append(session, false, clean);
    }
}

static void guest_handle_move_hint(OnlineSession *session, const ProtoFrame *frame)
{
    uint8_t from = 0, to = 0;
    if (!protocol_decode_move_hint(frame->payload, frame->length, &from, &to)) {
        fail_with(session, "Host sent a malformed move hint.");
        return;
    }
    if (!session->view.valid) return;
    uint32_t ply = session->view.ply;
    if (ply >= 1 && ply <= CHESS_MAX_PLIES) {
        session->move_from[ply] = from;
        session->move_to[ply] = to;
        session->move_valid[ply] = 1;
    }
}

static void guest_handle_clock_update(OnlineSession *session, const ProtoFrame *frame)
{
    ClockMsg msg;
    if (!protocol_decode_clock_update(frame->payload, frame->length, &msg)) {
        fail_with(session, "Host sent a malformed clock update.");
        return;
    }
    session->clock_active = true;
    session->clock_remaining_ms[CHESS_WHITE] = msg.white_ms;
    session->clock_remaining_ms[CHESS_BLACK] = msg.black_ms;
    session->clock_running_valid = msg.running != 2u;
    session->clock_running = (ChessColor)(msg.running & 1u);
    session->clock_last_tick = online_now_seconds();
}

static void handle_joined(OnlineSession *session, const ProtoFrame *frame)
{
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    uint8_t role = 0;
    if (!protocol_decode_joined(frame->payload, frame->length, code, &role)) {
        fail_with(session, "Relay sent a malformed room confirmation.");
        return;
    }
    if (session->intent == INTENT_HOST) {
        if (session->state != ONLINE_CONNECTING && session->state != ONLINE_HOST_WAITING) {
            fail_with(session, "Relay sent an unexpected room confirmation.");
            return;
        }
        if (role != ROLE_HOST) {
            fail_with(session, "Relay assigned the wrong role.");
            return;
        }
        if (!game_init(&session->game)) {
            fail_with(session, "Could not start a new game.");
            return;
        }
        session->state = ONLINE_HOST_PLAYING;
        session->intent = INTENT_NONE;
        session->awaiting_snapshot = false;
        session->move_pending = false;
        session->draw_offered_to_local = false;
        session->draw_offer_pending = false;
        session->rematch_offered_to_local = false;
        session->rematch_pending = false;
        session->chat_count = 0;
        host_clock_reset(session);
        (void)host_broadcast_snapshot(session, NULL);
    } else if (session->intent == INTENT_JOIN) {
        if (session->state != ONLINE_CONNECTING) {
            fail_with(session, "Relay sent an unexpected room confirmation.");
            return;
        }
        if (role != ROLE_GUEST) {
            fail_with(session, "Relay assigned the wrong role.");
            return;
        }
        session->state = ONLINE_GUEST_PLAYING;
        session->intent = INTENT_NONE;
        session->awaiting_snapshot = true;
        session->move_pending = false;
        session->draw_offered_to_local = false;
        session->draw_offer_pending = false;
        session->rematch_offered_to_local = false;
        session->rematch_pending = false;
        session->chat_count = 0;
        session->clock_active = false;
        session->clock_running_valid = false;
        (void)memset(&session->view, 0, sizeof(session->view));
        (void)memset(session->history_valid, 0, sizeof(session->history_valid));
        (void)memset(session->move_valid, 0, sizeof(session->move_valid));
    } else {
        fail_with(session, "Relay sent an unexpected room confirmation.");
    }
}

static void handle_frame(OnlineSession *session, const ProtoFrame *frame)
{
    bool host = session->state == ONLINE_HOST_PLAYING;
    bool guest = session->state == ONLINE_GUEST_PLAYING;

    switch (frame->kind) {
    case MSG_ERROR: {
        uint8_t error = 0;
        if (!protocol_decode_error(frame->payload, frame->length, &error)) {
            fail_with(session, "Relay sent a malformed error.");
            return;
        }
        fail_with(session, "%s", protocol_error_text(error));
        return;
    }
    case MSG_ROOM_CREATED: {
        if (session->state != ONLINE_CONNECTING || session->intent != INTENT_HOST) {
            fail_with(session, "Relay sent an unexpected room code.");
            return;
        }
        char code[PROTOCOL_ROOM_CODE_LEN + 1];
        if (!protocol_decode_room_created(frame->payload, frame->length, code)) {
            fail_with(session, "Relay sent a malformed room code.");
            return;
        }
        (void)memcpy(session->room_code, code, sizeof(session->room_code));
        session->state = ONLINE_HOST_WAITING;
        session->message[0] = '\0';
        return;
    }
    case MSG_JOINED:
        handle_joined(session, frame);
        return;
    case MSG_PEER_LEFT:
        fail_with(session, "Opponent left the table.");
        return;
    case MSG_PONG:
        if (frame->length != 0) fail_with(session, "Relay sent a malformed pong.");
        return;

    case MSG_SNAPSHOT:
        if (!guest) {
            fail_with(session, "Unexpected position update.");
            return;
        }
        guest_handle_snapshot(session, frame);
        return;

    case MSG_MOVE_REQUEST:
        if (!host) {
            fail_with(session, "Unexpected move request.");
            return;
        }
        host_handle_move_request(session, frame);
        return;

    case MSG_MOVE_REJECTED:
        if (!guest) {
            fail_with(session, "Unexpected move rejection.");
            return;
        }
        guest_handle_move_rejected(session, frame);
        return;

    case MSG_RESYNC_REQUEST:
        if (!host || frame->length != 0) {
            fail_with(session, "Unexpected resync request.");
            return;
        }
        (void)host_broadcast_snapshot(session, NULL);
        return;

    case MSG_CLAIM_DRAW: {
        if (!host || frame->length != 0) {
            fail_with(session, "Unexpected draw claim.");
            return;
        }
        const Position *pos = &session->game.plies[session->game.count].pos;
        bool guest_to_move = pos->side_to_move != session->host_color;
        if (guest_to_move && session->game.result == GAME_RESULT_NONE && game_claim_draw(&session->game)) {
            session->draw_offered_to_local = false;
            session->draw_offer_pending = false;
        }
        (void)host_broadcast_snapshot(session, NULL);
        return;
    }

    case MSG_RESIGN:
        if (!host || frame->length != 0) {
            fail_with(session, "Unexpected resignation.");
            return;
        }
        if (game_resign(&session->game, (ChessColor)(session->host_color ^ 1u))) {
            session->draw_offered_to_local = false;
            session->draw_offer_pending = false;
            session->rematch_offered_to_local = false;
            session->rematch_pending = false;
        }
        (void)host_broadcast_snapshot(session, NULL);
        return;

    case MSG_DRAW_OFFER:
        if (host) {
            host_handle_draw_offer(session, frame);
        } else if (guest) {
            guest_handle_draw_offer(session, frame);
        } else {
            fail_with(session, "Unexpected draw offer.");
        }
        return;

    case MSG_DRAW_RESPONSE:
        if (host) {
            host_handle_draw_response(session, frame);
        } else if (guest) {
            guest_handle_draw_response(session, frame);
        } else {
            fail_with(session, "Unexpected draw response.");
        }
        return;

    case MSG_REMATCH_REQUEST:
        if (host) {
            host_handle_rematch_request(session, frame);
        } else if (guest) {
            guest_handle_rematch_request(session, frame);
        } else {
            fail_with(session, "Unexpected rematch request.");
        }
        return;

    case MSG_REMATCH_RESPONSE:
        if (host) {
            host_handle_rematch_response(session, frame);
        } else if (guest) {
            guest_handle_rematch_response(session, frame);
        } else {
            fail_with(session, "Unexpected rematch response.");
        }
        return;

    case MSG_CLOCK_UPDATE:
        if (!guest) {
            fail_with(session, "Unexpected clock update.");
            return;
        }
        guest_handle_clock_update(session, frame);
        return;

    case MSG_CHAT:
        if (!host && !guest) {
            fail_with(session, "Unexpected chat message.");
            return;
        }
        handle_chat(session, frame);
        return;

    case MSG_MOVE_HINT:
        if (!guest) {
            fail_with(session, "Unexpected move hint.");
            return;
        }
        guest_handle_move_hint(session, frame);
        return;

    default:
        fail_with(session, "Unexpected message from the relay.");
        return;
    }
}

OnlineSession *online_create(void)
{
    OnlineSession *session = (OnlineSession *)calloc(1, sizeof(*session));
    if (!session) return NULL;
    session->connect_sock = NET_SOCKET_INVALID;
    conn_init(&session->conn);
    session->intent = INTENT_NONE;
    return session;
}

void online_destroy(OnlineSession *session)
{
    if (!session) return;
    if (session->connect_sock != NET_SOCKET_INVALID) net_close(session->connect_sock);
    conn_close(&session->conn);
    free(session);
}

void online_reset(OnlineSession *session)
{
    if (!session) return;
    if (session->connect_sock != NET_SOCKET_INVALID) net_close(session->connect_sock);
    conn_close(&session->conn);
    (void)memset(session, 0, sizeof(*session));
    session->connect_sock = NET_SOCKET_INVALID;
    conn_init(&session->conn);
    session->state = ONLINE_IDLE;
    session->intent = INTENT_NONE;
}

static bool begin_connect(OnlineSession *session, const char *host, const char *port, ConnectIntent intent)
{
    if (!session || !host || !port || host[0] == '\0' || port[0] == '\0') return false;
    if (strlen(host) >= sizeof(session->relay_host) || strlen(port) >= sizeof(session->relay_port)) return false;

    online_reset(session);
    (void)snprintf(session->relay_host, sizeof(session->relay_host), "%s", host);
    (void)snprintf(session->relay_port, sizeof(session->relay_port), "%s", port);
    if (!net_init()) {
        fail_with(session, "Could not start networking.");
        return false;
    }
    session->intent = intent;
    session->state = ONLINE_CONNECTING;
    session->connect_sock = net_tcp_connect_start(host, port);
    if (session->connect_sock == NET_SOCKET_INVALID) {
        fail_with(session, "Could not resolve or reach the relay.");
        return false;
    }
    return true;
}

bool online_host(OnlineSession *session, const char *relay_host, const char *relay_port, ChessColor host_color)
{
    if (host_color != CHESS_WHITE && host_color != CHESS_BLACK) return false;
    if (!begin_connect(session, relay_host, relay_port, INTENT_HOST)) return false;
    session->host_color = host_color;
    return true;
}

bool online_join(OnlineSession *session, const char *relay_host, const char *relay_port, const char *room_code)
{
    if (!protocol_room_code_valid(room_code)) return false;
    if (!begin_connect(session, relay_host, relay_port, INTENT_JOIN)) return false;
    (void)memcpy(session->room_code, room_code, PROTOCOL_ROOM_CODE_LEN + 1);
    return true;
}

static bool flush_session(OnlineSession *session)
{
    if (session->connect_sock != NET_SOCKET_INVALID) {
        NetResult result = net_connect_poll(session->connect_sock);
        if (result == NET_WOULD_BLOCK) return true;
        if (result != NET_OK) {
            net_close(session->connect_sock);
            session->connect_sock = NET_SOCKET_INVALID;
            fail_with(session, "Could not reach the relay.");
            return false;
        }

        NetSocket sock = session->connect_sock;
        session->connect_sock = NET_SOCKET_INVALID;
        if (!conn_open(&session->conn, sock)) {
            net_close(sock);
            fail_with(session, "Could not open the relay connection.");
            return false;
        }

        if (!send_empty(session, MSG_HELLO)) return false;
        if (session->intent == INTENT_HOST) {
            if (!send_empty(session, MSG_CREATE_ROOM)) return false;
        } else if (session->intent == INTENT_JOIN) {
            uint8_t wire[PROTOCOL_FRAME_CAP];
            size_t wire_len = 0;
            bool ok = protocol_encode_join_room(session->room_code, wire, sizeof(wire), &wire_len);
            if (!send_wire(session, ok, wire, wire_len)) return false;
        }
    }

    if (conn_is_open(&session->conn)) {
        ConnResult flushed = conn_flush(&session->conn);
        if (flushed == CONN_CLOSED || flushed == CONN_ERROR) {
            fail_with(session, "Connection to the relay was lost.");
            return false;
        }
    }
    return true;
}

void online_poll(OnlineSession *session)
{
    if (!session || session->state == ONLINE_IDLE || session->state == ONLINE_FAILED) return;
    if (!flush_session(session)) return;
    if (!conn_is_open(&session->conn)) return;

    for (;;) {
        ProtoFrame frame;
        ConnResult received = conn_receive(&session->conn, &frame);
        if (received == CONN_AGAIN) break;
        if (received != CONN_OK) {
            fail_with(session, "Connection to the relay was lost.");
            return;
        }
        handle_frame(session, &frame);
        if (session->state == ONLINE_FAILED || !conn_is_open(&session->conn)) return;
    }

    if (session->state == ONLINE_HOST_PLAYING && session->clock_active) {
        double now = online_now_seconds();
        host_clock_advance(session, now);
        if (session->state == ONLINE_FAILED) return;
        if (session->clock_running_valid && now - session->clock_last_broadcast >= ONLINE_CLOCK_RESEND_SECONDS) {
            if (!host_send_clock(session)) return;
            session->clock_last_broadcast = now;
        }
    }

    if (conn_is_open(&session->conn)) {
        ConnResult flushed = conn_flush(&session->conn);
        if (flushed == CONN_CLOSED || flushed == CONN_ERROR) {
            fail_with(session, "Connection to the relay was lost.");
        }
    }
}

OnlineState online_state(const OnlineSession *session)
{
    return session ? session->state : ONLINE_IDLE;
}

bool online_in_table(const OnlineSession *session)
{
    return session && (session->state == ONLINE_HOST_PLAYING || session->state == ONLINE_GUEST_PLAYING);
}

bool online_is_host(const OnlineSession *session)
{
    return session && session_is_host_role(session);
}

const char *online_room_code(const OnlineSession *session)
{
    return session ? session->room_code : "";
}

const char *online_message(const OnlineSession *session)
{
    return session ? session->message : "";
}

ChessColor online_host_color(const OnlineSession *session)
{
    return session ? session->host_color : CHESS_WHITE;
}

ChessColor online_local_color(const OnlineSession *session)
{
    if (!session) return CHESS_WHITE;
    if (session_is_host_role(session)) return session->host_color;
    return (ChessColor)(session->host_color ^ 1u);
}

bool online_local_can_move(const OnlineSession *session)
{
    if (!session) return false;

    if (session->state == ONLINE_HOST_PLAYING) {
        const Position *pos = &session->game.plies[session->game.count].pos;
        return session->game.result == GAME_RESULT_NONE &&
               session->game.count < CHESS_MAX_PLIES &&
               pos->side_to_move == session->host_color;
    }

    if (session->state == ONLINE_GUEST_PLAYING) {
        if (!session->view.valid) return false;
        if (session->view.result != GAME_RESULT_NONE) return false;
        if (session->awaiting_snapshot || session->move_pending) return false;
        return session->view.pos.side_to_move == (ChessColor)(session->view.host_color ^ 1u);
    }

    return false;
}

bool online_move_pending(const OnlineSession *session)
{
    return session && session->move_pending;
}

bool online_awaiting_snapshot(const OnlineSession *session)
{
    return session && session->awaiting_snapshot;
}

bool online_draw_offered_to_local(const OnlineSession *session)
{
    return session && session->draw_offered_to_local;
}

bool online_draw_offer_pending(const OnlineSession *session)
{
    return session && session->draw_offer_pending;
}

bool online_rematch_offered_to_local(const OnlineSession *session)
{
    return session && session->rematch_offered_to_local;
}

bool online_rematch_pending(const OnlineSession *session)
{
    return session && session->rematch_pending;
}

const Position *online_position(const OnlineSession *session)
{
    if (!session) return NULL;
    if (session->state == ONLINE_HOST_PLAYING) {
        return &session->game.plies[session->game.count].pos;
    }
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        return &session->view.pos;
    }
    return NULL;
}

size_t online_ply(const OnlineSession *session)
{
    if (!session) return 0;
    if (session->state == ONLINE_HOST_PLAYING) return session->game.count;
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) return session->view.ply;
    return 0;
}

GameResult online_result(const OnlineSession *session)
{
    if (!session) return GAME_RESULT_NONE;
    if (session->state == ONLINE_HOST_PLAYING) return session->game.result;
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        return (GameResult)session->view.result;
    }
    return GAME_RESULT_NONE;
}

GameEndReason online_end_reason(const OnlineSession *session)
{
    if (!session) return GAME_END_NONE;
    if (session->state == ONLINE_HOST_PLAYING) return session->game.end_reason;
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        return (GameEndReason)session->view.end_reason;
    }
    return GAME_END_NONE;
}

GameEndReason online_claimable_draw(const OnlineSession *session)
{
    if (!session) return GAME_END_NONE;
    if (session->state == ONLINE_HOST_PLAYING) return game_claimable_draw(&session->game);
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        return (GameEndReason)session->view.claimable;
    }
    return GAME_END_NONE;
}

size_t online_legal_moves(const OnlineSession *session, Move *out, size_t cap)
{
    if (!session) return 0;
    if (session->state == ONLINE_HOST_PLAYING) {
        return game_legal_moves(&session->game, out, cap);
    }
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        if (session->view.result != GAME_RESULT_NONE) return 0;
        return movegen_legal(&session->view.pos, out, cap);
    }
    return 0;
}

size_t online_san_count(const OnlineSession *session)
{
    if (!session) return 0;
    if (session->state == ONLINE_HOST_PLAYING) return session->game.count;
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) return session->view.san_count;
    return 0;
}

size_t online_san_first_ply(const OnlineSession *session)
{
    if (!session || session->state != ONLINE_GUEST_PLAYING) return 1;
    return (size_t)session->view.san_base_ply + 1;
}

bool online_san_at(const OnlineSession *session, size_t index, char *out, size_t cap)
{
    if (!session || !out || cap == 0) return false;
    if (session->state == ONLINE_HOST_PLAYING) {
        return game_ply_san(&session->game, index + 1, out, cap);
    }
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        if (index >= session->view.san_count) return false;
        (void)snprintf(out, cap, "%s", session->view.sans[index]);
        return true;
    }
    return false;
}

bool online_last_move(const OnlineSession *session, Square *from, Square *to)
{
    if (!session) return false;
    if (session->state == ONLINE_HOST_PLAYING) {
        if (session->game.count == 0) return false;
        Move move = session->game.plies[session->game.count].move;
        if (!SQUARE_IS_VALID(move.from) || !SQUARE_IS_VALID(move.to)) return false;
        if (from) *from = move.from;
        if (to) *to = move.to;
        return true;
    }
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        return online_move_at(session, session->view.ply, from, to);
    }
    return false;
}

bool online_move_at(const OnlineSession *session, size_t ply, Square *from, Square *to)
{
    if (!session) return false;
    if (session->state == ONLINE_HOST_PLAYING) {
        if (ply == 0 || ply > session->game.count) return false;
        Move move = session->game.plies[ply].move;
        if (!SQUARE_IS_VALID(move.from) || !SQUARE_IS_VALID(move.to)) return false;
        if (from) *from = move.from;
        if (to) *to = move.to;
        return true;
    }
    if (session->state == ONLINE_GUEST_PLAYING && ply >= 1 && ply <= CHESS_MAX_PLIES && session->move_valid[ply]) {
        Square from_sq = (Square)session->move_from[ply];
        Square to_sq = (Square)session->move_to[ply];
        if (!SQUARE_IS_VALID(from_sq) || !SQUARE_IS_VALID(to_sq)) return false;
        if (from) *from = from_sq;
        if (to) *to = to_sq;
        return true;
    }
    return false;
}

bool online_position_at(const OnlineSession *session, size_t ply, Position *out)
{
    if (!session || !out) return false;
    if (session->state == ONLINE_HOST_PLAYING) {
        if (ply > session->game.count) return false;
        *out = session->game.plies[ply].pos;
        return true;
    }
    if (session->state == ONLINE_GUEST_PLAYING && ply <= CHESS_MAX_PLIES && session->history_valid[ply]) {
        *out = session->history[ply];
        return true;
    }
    return false;
}

bool online_clock_active(const OnlineSession *session)
{
    return session && session->clock_active && online_in_table(session);
}

bool online_clock_running_color(const OnlineSession *session, ChessColor *out)
{
    if (!session || !session->clock_active || !session->clock_running_valid) return false;
    if (online_result(session) != GAME_RESULT_NONE) return false;
    if (out) *out = session->clock_running;
    return true;
}

uint32_t online_clock_remaining_ms(const OnlineSession *session, ChessColor color)
{
    if (!session || !session->clock_active) return 0;
    if (color != CHESS_WHITE && color != CHESS_BLACK) return 0;
    uint32_t remaining = session->clock_remaining_ms[color];
    if (session->state == ONLINE_GUEST_PLAYING && session->clock_running_valid &&
        session->clock_running == color && online_result(session) == GAME_RESULT_NONE) {
        double elapsed = online_now_seconds() - session->clock_last_tick;
        if (elapsed > 0.0) {
            uint64_t deducted = (uint64_t)(elapsed * 1000.0);
            remaining = (deducted >= (uint64_t)remaining) ? 0u : (uint32_t)((uint64_t)remaining - deducted);
        }
    }
    return remaining;
}

static bool chat_send(OnlineSession *session, const ChatMsg *msg, bool local, const char *resolved_text)
{
    if (!session || !online_in_table(session)) return false;
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    bool ok = protocol_encode_chat(msg, wire, sizeof(wire), &wire_len);
    if (!send_wire(session, ok, wire, wire_len)) return false;
    chat_append(session, local, resolved_text);
    return true;
}

bool online_local_send_chat_quick(OnlineSession *session, uint8_t quick_id)
{
    if (quick_id >= PROTOCOL_CHAT_QUICK_COUNT) return false;
    ChatMsg msg;
    (void)memset(&msg, 0, sizeof(msg));
    msg.kind = CHAT_KIND_QUICK;
    msg.quick_id = quick_id;
    return chat_send(session, &msg, true, protocol_chat_quick_text(quick_id));
}

bool online_local_send_chat_text(OnlineSession *session, const char *text)
{
    if (!session || !text) return false;
    ChatMsg msg;
    (void)memset(&msg, 0, sizeof(msg));
    msg.kind = CHAT_KIND_TEXT;
    size_t len = sanitize_chat_text(text, msg.text, sizeof(msg.text));
    if (len == 0) return false;
    msg.text_length = (uint16_t)len;
    return chat_send(session, &msg, true, msg.text);
}

size_t online_chat_count(const OnlineSession *session)
{
    return session ? session->chat_count : 0;
}

bool online_chat_at(const OnlineSession *session, size_t index, bool *local_out, char *out, size_t cap)
{
    if (!session || !out || cap == 0 || index >= session->chat_count) return false;
    if (local_out) *local_out = session->chat[index].local;
    (void)snprintf(out, cap, "%s", session->chat[index].text);
    return true;
}

static void host_clear_draw_flags(OnlineSession *session)
{
    session->draw_offered_to_local = false;
    session->draw_offer_pending = false;
}

bool online_local_play(OnlineSession *session, Move move)
{
    if (!session) return false;

    if (session->state == ONLINE_HOST_PLAYING) {
        host_clock_advance(session, online_now_seconds());
        if (session->state == ONLINE_FAILED) return false;
        if (session->game.result != GAME_RESULT_NONE || session->game.count >= CHESS_MAX_PLIES) return false;
        const Position *pos = &session->game.plies[session->game.count].pos;
        if (pos->side_to_move != session->host_color) return false;

        /* Confirm legality before doing side effects like declining an offer. */
        Move legal[CHESS_MAX_MOVES];
        size_t count = movegen_legal(pos, legal, CHESS_MAX_MOVES);
        bool found = false;
        for (size_t i = 0; i < count; ++i) {
            if (move_equal(legal[i], move)) {
                found = true;
                break;
            }
        }
        if (!found) return false;

        if (session->draw_offered_to_local) {
            if (!send_accept(session, MSG_DRAW_RESPONSE, false)) return false;
            session->draw_offered_to_local = false;
        }

        if (!game_play(&session->game, move)) return false;
        char san[PROTOCOL_SAN_MAX];
        if (!game_ply_san(&session->game, session->game.count, san, sizeof(san))) san[0] = '\0';
        if (session->game.result != GAME_RESULT_NONE) host_clear_draw_flags(session);
        return host_broadcast_snapshot(session, san);
    }

    if (session->state == ONLINE_GUEST_PLAYING) {
        if (!session->view.valid || session->view.result != GAME_RESULT_NONE) return false;
        if (session->awaiting_snapshot || session->move_pending) return false;
        ChessColor local = (ChessColor)(session->view.host_color ^ 1u);
        if (session->view.pos.side_to_move != local) return false;

        Move legal[CHESS_MAX_MOVES];
        size_t count = movegen_legal(&session->view.pos, legal, CHESS_MAX_MOVES);
        bool found = false;
        for (size_t i = 0; i < count; ++i) {
            if (move_equal(legal[i], move)) {
                found = true;
                break;
            }
        }
        if (!found) return false;

        if (session->draw_offered_to_local) {
            if (!send_accept(session, MSG_DRAW_RESPONSE, false)) return false;
            session->draw_offered_to_local = false;
        }

        MoveRequestMsg request;
        request.expected_ply = session->view.ply;
        request.from = (uint8_t)move.from;
        request.to = (uint8_t)move.to;
        request.promo = (uint8_t)move.promo;
        uint8_t wire[PROTOCOL_FRAME_CAP];
        size_t wire_len = 0;
        bool ok = protocol_encode_move_request(&request, wire, sizeof(wire), &wire_len);
        if (!send_wire(session, ok, wire, wire_len)) return false;
        session->move_pending = true;
        return true;
    }

    return false;
}

bool online_local_offer_draw(OnlineSession *session)
{
    if (!session) return false;
    if (session->state != ONLINE_HOST_PLAYING && session->state != ONLINE_GUEST_PLAYING) return false;
    if (online_result(session) != GAME_RESULT_NONE) return false;
    if (session->state == ONLINE_GUEST_PLAYING) {
        if (!session->view.valid || session->awaiting_snapshot) return false;
    }
    if (session->draw_offer_pending || session->draw_offered_to_local) return false;
    if (!send_empty(session, MSG_DRAW_OFFER)) return false;
    session->draw_offer_pending = true;
    return true;
}

bool online_local_respond_draw(OnlineSession *session, bool accept)
{
    if (!session || !session->draw_offered_to_local) return false;
    if (session->state != ONLINE_HOST_PLAYING && session->state != ONLINE_GUEST_PLAYING) return false;

    if (session->state == ONLINE_HOST_PLAYING) {
        session->draw_offered_to_local = false;
        if (!accept) return send_accept(session, MSG_DRAW_RESPONSE, false);
        if (session->game.result != GAME_RESULT_NONE) return false;
        host_clear_draw_flags(session);
        if (!game_agree_draw(&session->game)) return false;
        return host_broadcast_snapshot(session, NULL);
    }

    if (!session->view.valid) return false;
    if (!send_accept(session, MSG_DRAW_RESPONSE, accept)) return false;
    session->draw_offered_to_local = false;
    if (accept) session->awaiting_snapshot = true;
    return true;
}

bool online_local_claim_draw(OnlineSession *session)
{
    if (!session) return false;
    GameEndReason claim = online_claimable_draw(session);
    if (claim != GAME_END_FIFTY_MOVES_CLAIM && claim != GAME_END_THREEFOLD_REPETITION_CLAIM) return false;

    if (session->state == ONLINE_HOST_PLAYING) {
        const Position *pos = &session->game.plies[session->game.count].pos;
        if (pos->side_to_move != session->host_color) return false;
        if (!game_claim_draw(&session->game)) return false;
        host_clear_draw_flags(session);
        return host_broadcast_snapshot(session, NULL);
    }
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        ChessColor local = (ChessColor)(session->view.host_color ^ 1u);
        if (session->view.pos.side_to_move != local) return false;
        if (session->awaiting_snapshot || session->move_pending) return false;
        if (!send_empty(session, MSG_CLAIM_DRAW)) return false;
        session->awaiting_snapshot = true;
        return true;
    }
    return false;
}

bool online_local_resign(OnlineSession *session)
{
    if (!session) return false;
    if (online_result(session) != GAME_RESULT_NONE) return false;

    if (session->state == ONLINE_HOST_PLAYING) {
        if (!game_resign(&session->game, session->host_color)) return false;
        host_clear_draw_flags(session);
        session->rematch_offered_to_local = false;
        session->rematch_pending = false;
        return host_broadcast_snapshot(session, NULL);
    }
    if (session->state == ONLINE_GUEST_PLAYING && session->view.valid) {
        if (!send_empty(session, MSG_RESIGN)) return false;
        session->awaiting_snapshot = true;
        return true;
    }
    return false;
}

bool online_local_request_rematch(OnlineSession *session)
{
    if (!session || !online_in_table(session)) return false;
    if (online_result(session) == GAME_RESULT_NONE) return false;
    if (session->rematch_pending || session->rematch_offered_to_local) return false;
    if (session->state == ONLINE_GUEST_PLAYING && !session->view.valid) return false;
    if (!send_empty(session, MSG_REMATCH_REQUEST)) return false;
    session->rematch_pending = true;
    return true;
}

bool online_local_respond_rematch(OnlineSession *session, bool accept)
{
    if (!session || !online_in_table(session) || !session->rematch_offered_to_local) return false;

    if (session->state == ONLINE_HOST_PLAYING) {
        session->rematch_offered_to_local = false;
        if (accept) {
            host_start_rematch(session);
            return session->state != ONLINE_FAILED;
        }
        return send_accept(session, MSG_REMATCH_RESPONSE, false);
    }

    if (!send_accept(session, MSG_REMATCH_RESPONSE, accept)) return false;
    session->rematch_offered_to_local = false;
    if (accept) session->awaiting_snapshot = true;
    return true;
}

bool online_local_request_resync(OnlineSession *session)
{
    if (!session) return false;
    if (session->state == ONLINE_HOST_PLAYING) {
        return host_broadcast_snapshot(session, NULL);
    }
    if (session->state == ONLINE_GUEST_PLAYING) {
        if (!send_empty(session, MSG_RESYNC_REQUEST)) return false;
        session->awaiting_snapshot = true;
        return true;
    }
    return false;
}
