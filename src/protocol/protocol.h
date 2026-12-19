#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PROTOCOL_VERSION 1u
#define PROTOCOL_HEADER_SIZE 8u
#define PROTOCOL_MAX_PAYLOAD 2048u
#define PROTOCOL_FRAME_CAP (PROTOCOL_HEADER_SIZE + PROTOCOL_MAX_PAYLOAD)
#define PROTOCOL_ROOM_CODE_LEN 6u
#define PROTOCOL_FEN_MAX 160u
#define PROTOCOL_SAN_MAX 16u
#define PROTOCOL_CHAT_TEXT_MAX 160u
#define PROTOCOL_CHAT_QUICK_COUNT 5u

/*
 * Frame header (big-endian):
 *   magic[2] = "CH", version u8, kind u8, payload length u32.
 *
 * Kinds 0x01..0x1F are session control handled by the relay.
 * Kinds 0x20..0x3F are game messages relayed opaquely between paired peers.
 */
typedef enum {
    MSG_HELLO = 0x01,
    MSG_CREATE_ROOM = 0x02,
    MSG_JOIN_ROOM = 0x03,
    MSG_ROOM_CREATED = 0x04,
    MSG_JOINED = 0x05,
    MSG_PEER_LEFT = 0x06,
    MSG_ERROR = 0x07,
    MSG_PING = 0x08,
    MSG_PONG = 0x09,

    MSG_SNAPSHOT = 0x20,
    MSG_MOVE_REQUEST = 0x21,
    MSG_MOVE_REJECTED = 0x22,
    MSG_RESYNC_REQUEST = 0x23,
    MSG_CLAIM_DRAW = 0x24,
    MSG_RESIGN = 0x25,
    MSG_DRAW_OFFER = 0x26,
    MSG_DRAW_RESPONSE = 0x27,
    MSG_REMATCH_REQUEST = 0x28,
    MSG_REMATCH_RESPONSE = 0x29,
    MSG_CLOCK_UPDATE = 0x2A,
    MSG_CHAT = 0x2B,
    MSG_MOVE_HINT = 0x2C
} MessageKind;

/*
 * Clock update payload: remaining time for White and Black in milliseconds and
 * the running side (0 white, 1 black, 2 stopped). The host is authoritative.
 */
typedef struct {
    uint32_t white_ms;
    uint32_t black_ms;
    uint8_t running;
} ClockMsg;

typedef enum {
    CHAT_KIND_QUICK = 0,
    CHAT_KIND_TEXT = 1
} ChatKind;

typedef struct {
    uint8_t kind;      /* ChatKind */
    uint8_t quick_id;  /* 0..PROTOCOL_CHAT_QUICK_COUNT-1 for quick */
    uint16_t text_length;
    char text[PROTOCOL_CHAT_TEXT_MAX + 1];
} ChatMsg;

typedef enum {
    ROLE_HOST = 1,
    ROLE_GUEST = 2
} RoomRole;

typedef enum {
    PROTO_ERR_NONE = 0,
    PROTO_ERR_BAD_FRAME = 1,
    PROTO_ERR_BAD_VERSION = 2,
    PROTO_ERR_ROOM_NOT_FOUND = 3,
    PROTO_ERR_ROOM_FULL = 4,
    PROTO_ERR_NOT_IN_ROOM = 5,
    PROTO_ERR_ALREADY_IN_ROOM = 6,
    PROTO_ERR_SERVER_FULL = 7,
    PROTO_ERR_PROTOCOL = 8,
    PROTO_ERR_INTERNAL = 9,
    PROTO_ERR_ROOM_EXPIRED = 10
} ProtocolError;

typedef enum {
    MOVE_REJECT_NONE = 0,
    MOVE_REJECT_STALE_PLY = 1,
    MOVE_REJECT_ILLEGAL = 2,
    MOVE_REJECT_GAME_OVER = 3,
    MOVE_REJECT_NOT_YOUR_TURN = 4,
    MOVE_REJECT_INTERNAL = 5
} MoveRejectReason;

typedef struct {
    uint8_t kind;
    uint32_t length;
    uint8_t payload[PROTOCOL_MAX_PAYLOAD];
} ProtoFrame;

typedef struct {
    uint8_t data[PROTOCOL_FRAME_CAP];
    size_t len;
} ProtoBuffer;

typedef enum {
    PROTO_PARSE_ERROR = -1,
    PROTO_PARSE_INCOMPLETE = 0,
    PROTO_PARSE_OK = 1
} ProtoParseResult;

typedef struct {
    uint32_t ply;
    uint8_t host_color;
    uint8_t result;
    uint8_t end_reason;
    uint8_t claimable;
    uint16_t fen_length;
    char fen[PROTOCOL_FEN_MAX];
    uint8_t last_san_length;
    char last_san[PROTOCOL_SAN_MAX];
} SnapshotMsg;

typedef struct {
    uint32_t expected_ply;
    uint8_t from;
    uint8_t to;
    uint8_t promo;
} MoveRequestMsg;

typedef struct {
    uint32_t expected_ply;
    uint8_t reason;
} MoveRejectedMsg;

/* Frame layer. */
bool protocol_frame_encode(uint8_t kind, const void *payload, size_t length,
                           uint8_t *out, size_t cap, size_t *out_len);
ProtoParseResult protocol_buffer_parse(ProtoBuffer *buffer, ProtoFrame *out);
bool protocol_kind_is_session(uint8_t kind);
bool protocol_kind_is_game(uint8_t kind);
bool protocol_room_code_valid(const char *code);

/* Session messages. */
bool protocol_encode_join_room(const char *code, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_join_room(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1]);
bool protocol_encode_room_created(const char *code, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_room_created(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1]);
bool protocol_encode_joined(const char *code, uint8_t role, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_joined(const uint8_t *payload, size_t len, char code_out[PROTOCOL_ROOM_CODE_LEN + 1], uint8_t *role_out);
bool protocol_encode_error(uint8_t error, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_error(const uint8_t *payload, size_t len, uint8_t *error_out);

/* Game messages. */
bool protocol_encode_snapshot(const SnapshotMsg *msg, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_snapshot(const uint8_t *payload, size_t len, SnapshotMsg *out);
bool protocol_encode_move_request(const MoveRequestMsg *msg, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_move_request(const uint8_t *payload, size_t len, MoveRequestMsg *out);
bool protocol_encode_move_rejected(const MoveRejectedMsg *msg, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_move_rejected(const uint8_t *payload, size_t len, MoveRejectedMsg *out);
bool protocol_encode_accept(uint8_t kind, bool accept, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_accept(const uint8_t *payload, size_t len, bool *accept_out);
bool protocol_encode_clock_update(const ClockMsg *msg, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_clock_update(const uint8_t *payload, size_t len, ClockMsg *out);
bool protocol_encode_chat(const ChatMsg *msg, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_chat(const uint8_t *payload, size_t len, ChatMsg *out);
bool protocol_encode_move_hint(uint8_t from, uint8_t to, uint8_t *out, size_t cap, size_t *out_len);
bool protocol_decode_move_hint(const uint8_t *payload, size_t len, uint8_t *from_out, uint8_t *to_out);
const char *protocol_chat_quick_text(uint8_t quick_id);

const char *protocol_error_text(uint8_t error);
const char *protocol_reject_text(uint8_t reason);

#endif /* PROTOCOL_H */
