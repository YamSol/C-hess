#include "protocol.h"

#include <string.h>

typedef struct {
    uint8_t *data;
    size_t cap;
    size_t len;
    bool ok;
} ProtoWriter;

typedef struct {
    const uint8_t *data;
    size_t len;
    size_t pos;
    bool ok;
} ProtoReader;

static void writer_init(ProtoWriter *w, uint8_t *data, size_t cap)
{
    w->data = data;
    w->cap = cap;
    w->len = 0;
    w->ok = true;
}

static void writer_u8(ProtoWriter *w, uint8_t value)
{
    if (!w->ok || w->len + 1 > w->cap) {
        w->ok = false;
        return;
    }
    w->data[w->len++] = value;
}

static void writer_u16(ProtoWriter *w, uint16_t value)
{
    if (!w->ok || w->len + 2 > w->cap) {
        w->ok = false;
        return;
    }
    w->data[w->len++] = (uint8_t)(value >> 8);
    w->data[w->len++] = (uint8_t)(value & 0xFFu);
}

static void writer_u32(ProtoWriter *w, uint32_t value)
{
    if (!w->ok || w->len + 4 > w->cap) {
        w->ok = false;
        return;
    }
    w->data[w->len++] = (uint8_t)(value >> 24);
    w->data[w->len++] = (uint8_t)(value >> 16);
    w->data[w->len++] = (uint8_t)(value >> 8);
    w->data[w->len++] = (uint8_t)(value & 0xFFu);
}

static void writer_bytes(ProtoWriter *w, const void *data, size_t count)
{
    if (!w->ok || w->len + count > w->cap) {
        w->ok = false;
        return;
    }
    if (count > 0) memcpy(w->data + w->len, data, count);
    w->len += count;
}

static void reader_init(ProtoReader *r, const uint8_t *data, size_t len)
{
    r->data = data;
    r->len = len;
    r->pos = 0;
    r->ok = true;
}

static uint8_t reader_u8(ProtoReader *r)
{
    if (!r->ok || r->pos + 1 > r->len) {
        r->ok = false;
        return 0;
    }
    return r->data[r->pos++];
}

static uint16_t reader_u16(ProtoReader *r)
{
    if (!r->ok || r->pos + 2 > r->len) {
        r->ok = false;
        return 0;
    }
    uint16_t value = (uint16_t)((uint16_t)r->data[r->pos] << 8) | (uint16_t)r->data[r->pos + 1];
    r->pos += 2;
    return value;
}

static uint32_t reader_u32(ProtoReader *r)
{
    if (!r->ok || r->pos + 4 > r->len) {
        r->ok = false;
        return 0;
    }
    uint32_t value = ((uint32_t)r->data[r->pos] << 24) |
                     ((uint32_t)r->data[r->pos + 1] << 16) |
                     ((uint32_t)r->data[r->pos + 2] << 8) |
                     (uint32_t)r->data[r->pos + 3];
    r->pos += 4;
    return value;
}

static bool reader_bytes(ProtoReader *r, void *out, size_t count)
{
    if (!r->ok || r->pos + count > r->len) {
        r->ok = false;
        return false;
    }
    if (count > 0) memcpy(out, r->data + r->pos, count);
    r->pos += count;
    return true;
}

static bool reader_done(const ProtoReader *r)
{
    return r->ok && r->pos == r->len;
}

static size_t bounded_strlen(const char *s, size_t cap)
{
    size_t len = 0;
    while (len < cap && s[len] != '\0') ++len;
    return len;
}

bool protocol_frame_encode(uint8_t kind, const void *payload, size_t length,
                           uint8_t *out, size_t cap, size_t *out_len)
{
    if (!out || !out_len || length > PROTOCOL_MAX_PAYLOAD) return false;
    if (cap < PROTOCOL_HEADER_SIZE + length) return false;
    if (length > 0 && !payload) return false;

    out[0] = 'C';
    out[1] = 'H';
    out[2] = (uint8_t)PROTOCOL_VERSION;
    out[3] = kind;
    out[4] = (uint8_t)(length >> 24);
    out[5] = (uint8_t)(length >> 16);
    out[6] = (uint8_t)(length >> 8);
    out[7] = (uint8_t)(length & 0xFFu);
    if (length > 0) memcpy(out + PROTOCOL_HEADER_SIZE, payload, length);
    *out_len = PROTOCOL_HEADER_SIZE + length;
    return true;
}

ProtoParseResult protocol_buffer_parse(ProtoBuffer *buffer, ProtoFrame *out)
{
    if (!buffer || !out) return PROTO_PARSE_ERROR;
    if (buffer->len < PROTOCOL_HEADER_SIZE) return PROTO_PARSE_INCOMPLETE;

    const uint8_t *data = buffer->data;
    if (data[0] != 'C' || data[1] != 'H') return PROTO_PARSE_ERROR;
    if (data[2] != PROTOCOL_VERSION) return PROTO_PARSE_ERROR;

    uint32_t length = ((uint32_t)data[4] << 24) |
                      ((uint32_t)data[5] << 16) |
                      ((uint32_t)data[6] << 8) |
                      (uint32_t)data[7];
    if (length > PROTOCOL_MAX_PAYLOAD) return PROTO_PARSE_ERROR;

    size_t frame_size = PROTOCOL_HEADER_SIZE + (size_t)length;
    if (buffer->len < frame_size) return PROTO_PARSE_INCOMPLETE;

    out->kind = data[3];
    out->length = length;
    if (length > 0) memcpy(out->payload, data + PROTOCOL_HEADER_SIZE, length);

    size_t remaining = buffer->len - frame_size;
    if (remaining > 0) memmove(buffer->data, buffer->data + frame_size, remaining);
    buffer->len = remaining;
    return PROTO_PARSE_OK;
}

bool protocol_kind_is_session(uint8_t kind)
{
    return kind >= 0x01u && kind <= 0x1Fu;
}

bool protocol_kind_is_game(uint8_t kind)
{
    return kind >= 0x20u && kind <= 0x3Fu;
}

bool protocol_room_code_valid(const char *code)
{
    if (!code || strlen(code) != PROTOCOL_ROOM_CODE_LEN) return false;
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    for (size_t i = 0; i < PROTOCOL_ROOM_CODE_LEN; ++i) {
        if (!strchr(alphabet, code[i])) return false;
    }
    return true;
}

static bool encode_code(uint8_t kind, const char *code, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!code || !protocol_room_code_valid(code)) return false;
    return protocol_frame_encode(kind, code, PROTOCOL_ROOM_CODE_LEN, out, cap, out_len);
}

static bool decode_code(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1])
{
    if (!payload || len != PROTOCOL_ROOM_CODE_LEN || !code_out) return false;
    memcpy(code_out, payload, PROTOCOL_ROOM_CODE_LEN);
    code_out[PROTOCOL_ROOM_CODE_LEN] = '\0';
    return protocol_room_code_valid(code_out);
}

bool protocol_encode_join_room(const char *code, uint8_t *out, size_t cap, size_t *out_len)
{
    return encode_code(MSG_JOIN_ROOM, code, out, cap, out_len);
}

bool protocol_decode_join_room(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1])
{
    return decode_code(payload, len, code_out);
}

bool protocol_encode_room_created(const char *code, uint8_t *out, size_t cap, size_t *out_len)
{
    return encode_code(MSG_ROOM_CREATED, code, out, cap, out_len);
}

bool protocol_decode_room_created(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1])
{
    return decode_code(payload, len, code_out);
}

bool protocol_encode_joined(const char *code, uint8_t role, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!protocol_room_code_valid(code)) return false;
    if (role != ROLE_HOST && role != ROLE_GUEST) return false;

    ProtoWriter w;
    writer_init(&w, out, cap);
    writer_bytes(&w, code, PROTOCOL_ROOM_CODE_LEN);
    writer_u8(&w, role);
    if (!w.ok) return false;

    uint8_t payload[PROTOCOL_ROOM_CODE_LEN + 1];
    memcpy(payload, out, w.len);
    return protocol_frame_encode(MSG_JOINED, payload, w.len, out, cap, out_len);
}

bool protocol_decode_joined(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1], uint8_t *role_out)
{
    if (!payload || !role_out || len != PROTOCOL_ROOM_CODE_LEN + 1) return false;

    ProtoReader r;
    reader_init(&r, payload, len);
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    if (!reader_bytes(&r, code, PROTOCOL_ROOM_CODE_LEN)) return false;
    code[PROTOCOL_ROOM_CODE_LEN] = '\0';
    uint8_t role = reader_u8(&r);
    if (!reader_done(&r)) return false;
    if (!protocol_room_code_valid(code)) return false;
    if (role != ROLE_HOST && role != ROLE_GUEST) return false;

    if (code_out) memcpy(code_out, code, sizeof(code));
    *role_out = role;
    return true;
}

bool protocol_encode_error(uint8_t error, uint8_t *out, size_t cap, size_t *out_len)
{
    return protocol_frame_encode(MSG_ERROR, &error, 1, out, cap, out_len);
}

bool protocol_decode_error(const uint8_t *payload, size_t len, uint8_t *error_out)
{
    if (!payload || !error_out || len != 1) return false;
    *error_out = payload[0];
    return true;
}

bool protocol_encode_snapshot(const SnapshotMsg *msg, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!msg || !out || !out_len) return false;
    if (msg->host_color > 1) return false;
    if (msg->result > 3) return false;
    if (msg->end_reason > 15 || msg->claimable > 15) return false;

    size_t fen_len = bounded_strlen(msg->fen, PROTOCOL_FEN_MAX);
    size_t san_len = bounded_strlen(msg->last_san, PROTOCOL_SAN_MAX);
    if (fen_len == 0 || fen_len >= PROTOCOL_FEN_MAX) return false;
    if (san_len >= PROTOCOL_SAN_MAX) return false;

    uint8_t payload[11 + PROTOCOL_FEN_MAX + PROTOCOL_SAN_MAX];
    ProtoWriter w;
    writer_init(&w, payload, sizeof(payload));
    writer_u32(&w, msg->ply);
    writer_u8(&w, msg->host_color);
    writer_u8(&w, msg->result);
    writer_u8(&w, msg->end_reason);
    writer_u8(&w, msg->claimable);
    writer_u16(&w, (uint16_t)fen_len);
    writer_u8(&w, (uint8_t)san_len);
    writer_bytes(&w, msg->fen, fen_len);
    writer_bytes(&w, msg->last_san, san_len);
    if (!w.ok) return false;

    return protocol_frame_encode(MSG_SNAPSHOT, payload, w.len, out, cap, out_len);
}

bool protocol_decode_snapshot(const uint8_t *payload, size_t len, SnapshotMsg *out)
{
    if (!payload || !out) return false;

    ProtoReader r;
    reader_init(&r, payload, len);

    SnapshotMsg msg;
    memset(&msg, 0, sizeof(msg));
    msg.ply = reader_u32(&r);
    msg.host_color = reader_u8(&r);
    msg.result = reader_u8(&r);
    msg.end_reason = reader_u8(&r);
    msg.claimable = reader_u8(&r);
    uint16_t fen_len = reader_u16(&r);
    uint8_t san_len = reader_u8(&r);
    if (!r.ok) return false;
    if (msg.host_color > 1 || msg.result > 3) return false;
    if (fen_len == 0 || fen_len >= PROTOCOL_FEN_MAX) return false;
    if (san_len >= PROTOCOL_SAN_MAX) return false;
    if (r.pos + (size_t)fen_len + (size_t)san_len != r.len) return false;

    if (!reader_bytes(&r, msg.fen, fen_len)) return false;
    msg.fen[fen_len] = '\0';
    if (!reader_bytes(&r, msg.last_san, san_len)) return false;
    msg.last_san[san_len] = '\0';
    msg.fen_length = fen_len;
    msg.last_san_length = san_len;
    if (!reader_done(&r)) return false;

    *out = msg;
    return true;
}

static bool valid_promo(uint8_t promo)
{
    return promo == 0 || (promo >= 2 && promo <= 5);
}

bool protocol_encode_move_request(const MoveRequestMsg *msg, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!msg || !out || !out_len) return false;
    if (msg->from >= 128 || msg->to >= 128 || !valid_promo(msg->promo)) return false;

    uint8_t payload[7];
    ProtoWriter w;
    writer_init(&w, payload, sizeof(payload));
    writer_u32(&w, msg->expected_ply);
    writer_u8(&w, msg->from);
    writer_u8(&w, msg->to);
    writer_u8(&w, msg->promo);
    if (!w.ok) return false;
    return protocol_frame_encode(MSG_MOVE_REQUEST, payload, w.len, out, cap, out_len);
}

bool protocol_decode_move_request(const uint8_t *payload, size_t len, MoveRequestMsg *out)
{
    if (!payload || !out || len != 7) return false;

    ProtoReader r;
    reader_init(&r, payload, len);
    MoveRequestMsg msg;
    msg.expected_ply = reader_u32(&r);
    msg.from = reader_u8(&r);
    msg.to = reader_u8(&r);
    msg.promo = reader_u8(&r);
    if (!reader_done(&r)) return false;
    if (msg.from >= 128 || msg.to >= 128 || !valid_promo(msg.promo)) return false;

    *out = msg;
    return true;
}

bool protocol_encode_move_rejected(const MoveRejectedMsg *msg, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!msg || !out || !out_len) return false;

    uint8_t payload[5];
    ProtoWriter w;
    writer_init(&w, payload, sizeof(payload));
    writer_u32(&w, msg->expected_ply);
    writer_u8(&w, msg->reason);
    if (!w.ok) return false;
    return protocol_frame_encode(MSG_MOVE_REJECTED, payload, w.len, out, cap, out_len);
}

bool protocol_decode_move_rejected(const uint8_t *payload, size_t len, MoveRejectedMsg *out)
{
    if (!payload || !out || len != 5) return false;

    ProtoReader r;
    reader_init(&r, payload, len);
    MoveRejectedMsg msg;
    msg.expected_ply = reader_u32(&r);
    msg.reason = reader_u8(&r);
    if (!reader_done(&r)) return false;
    if (msg.reason > MOVE_REJECT_INTERNAL) return false;

    *out = msg;
    return true;
}

bool protocol_encode_accept(uint8_t kind, bool accept, uint8_t *out, size_t cap, size_t *out_len)
{
    if (kind != MSG_DRAW_RESPONSE && kind != MSG_REMATCH_RESPONSE) return false;
    uint8_t payload = accept ? 1u : 0u;
    return protocol_frame_encode(kind, &payload, 1, out, cap, out_len);
}

bool protocol_decode_accept(const uint8_t *payload, size_t len, bool *accept_out)
{
    if (!payload || !accept_out || len != 1) return false;
    if (payload[0] > 1) return false;
    *accept_out = payload[0] == 1;
    return true;
}

bool protocol_encode_clock_update(const ClockMsg *msg, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!msg || !out || !out_len) return false;
    if (msg->running > 2) return false;
    if (msg->white_ms > 3600000ul || msg->black_ms > 3600000ul) return false;

    uint8_t payload[9];
    ProtoWriter w;
    writer_init(&w, payload, sizeof(payload));
    writer_u32(&w, msg->white_ms);
    writer_u32(&w, msg->black_ms);
    writer_u8(&w, msg->running);
    if (!w.ok) return false;
    return protocol_frame_encode(MSG_CLOCK_UPDATE, payload, w.len, out, cap, out_len);
}

bool protocol_decode_clock_update(const uint8_t *payload, size_t len, ClockMsg *out)
{
    if (!payload || !out || len != 9) return false;
    ProtoReader r;
    reader_init(&r, payload, len);
    ClockMsg msg;
    msg.white_ms = reader_u32(&r);
    msg.black_ms = reader_u32(&r);
    msg.running = reader_u8(&r);
    if (!reader_done(&r)) return false;
    if (msg.running > 2) return false;
    *out = msg;
    return true;
}

bool protocol_encode_chat(const ChatMsg *msg, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!msg || !out || !out_len) return false;

    uint8_t payload[2 + PROTOCOL_CHAT_TEXT_MAX];
    ProtoWriter w;
    writer_init(&w, payload, sizeof(payload));
    if (msg->kind == CHAT_KIND_QUICK) {
        if (msg->quick_id >= PROTOCOL_CHAT_QUICK_COUNT) return false;
        writer_u8(&w, msg->kind);
        writer_u8(&w, msg->quick_id);
    } else if (msg->kind == CHAT_KIND_TEXT) {
        size_t len = bounded_strlen(msg->text, PROTOCOL_CHAT_TEXT_MAX + 1);
        if (len == 0 || len > PROTOCOL_CHAT_TEXT_MAX) return false;
        writer_u8(&w, msg->kind);
        writer_u8(&w, (uint8_t)len);
        writer_bytes(&w, msg->text, len);
    } else {
        return false;
    }
    if (!w.ok) return false;
    return protocol_frame_encode(MSG_CHAT, payload, w.len, out, cap, out_len);
}

bool protocol_decode_chat(const uint8_t *payload, size_t len, ChatMsg *out)
{
    if (!payload || !out || len < 2) return false;
    ProtoReader r;
    reader_init(&r, payload, len);
    ChatMsg msg;
    memset(&msg, 0, sizeof(msg));
    msg.kind = reader_u8(&r);
    if (!r.ok) return false;

    if (msg.kind == CHAT_KIND_QUICK) {
        if (len != 2) return false;
        msg.quick_id = reader_u8(&r);
        if (!reader_done(&r) || msg.quick_id >= PROTOCOL_CHAT_QUICK_COUNT) return false;
    } else if (msg.kind == CHAT_KIND_TEXT) {
        uint8_t text_len = reader_u8(&r);
        if (!r.ok || text_len == 0 || text_len > PROTOCOL_CHAT_TEXT_MAX) return false;
        if (r.pos + (size_t)text_len != r.len) return false;
        if (!reader_bytes(&r, msg.text, text_len)) return false;
        msg.text[text_len] = '\0';
        msg.text_length = text_len;
        if (!reader_done(&r)) return false;
    } else {
        return false;
    }

    *out = msg;
    return true;
}

bool protocol_encode_move_hint(uint8_t from, uint8_t to, uint8_t *out, size_t cap, size_t *out_len)
{
    if (!out || !out_len || from >= 128 || to >= 128) return false;
    uint8_t payload[2] = { from, to };
    return protocol_frame_encode(MSG_MOVE_HINT, payload, 2, out, cap, out_len);
}

bool protocol_decode_move_hint(const uint8_t *payload, size_t len, uint8_t *from_out, uint8_t *to_out)
{
    if (!payload || !from_out || !to_out || len != 2) return false;
    if (payload[0] >= 128 || payload[1] >= 128) return false;
    *from_out = payload[0];
    *to_out = payload[1];
    return true;
}

const char *protocol_chat_quick_text(uint8_t quick_id)
{
    switch (quick_id) {
    case 0: return "Good game!";
    case 1: return "Well played!";
    case 2: return "Thank you!";
    case 3: return "Good game, gotta go!";
    case 4: return "Bye!";
    default: return "";
    }
}

const char *protocol_error_text(uint8_t error)
{
    switch (error) {
    case PROTO_ERR_NONE: return "No error";
    case PROTO_ERR_BAD_FRAME: return "Malformed frame";
    case PROTO_ERR_BAD_VERSION: return "Protocol version mismatch";
    case PROTO_ERR_ROOM_NOT_FOUND: return "Room not found";
    case PROTO_ERR_ROOM_FULL: return "Room is already full";
    case PROTO_ERR_NOT_IN_ROOM: return "Not in a room";
    case PROTO_ERR_ALREADY_IN_ROOM: return "Already in a room";
    case PROTO_ERR_SERVER_FULL: return "Relay is full";
    case PROTO_ERR_PROTOCOL: return "Unexpected message";
    case PROTO_ERR_INTERNAL: return "Relay error";
    case PROTO_ERR_ROOM_EXPIRED: return "Room code expired";
    }
    return "Unknown relay error";
}

const char *protocol_reject_text(uint8_t reason)
{
    switch (reason) {
    case MOVE_REJECT_STALE_PLY: return "Move was for an older position";
    case MOVE_REJECT_ILLEGAL: return "Illegal move";
    case MOVE_REJECT_GAME_OVER: return "The game is already over";
    case MOVE_REJECT_NOT_YOUR_TURN: return "It is not your turn";
    case MOVE_REJECT_INTERNAL: return "Host could not apply the move";
    case MOVE_REJECT_NONE: return "No error";
    }
    return "Unknown rejection";
}
