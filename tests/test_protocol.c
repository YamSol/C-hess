#include "test.h"

#include <string.h>

#include "protocol/protocol.h"

static void append_wire(ProtoBuffer *buffer, const uint8_t *wire, size_t wire_len)
{
    memcpy(buffer->data + buffer->len, wire, wire_len);
    buffer->len += wire_len;
}

static bool parse_encoded(ProtoBuffer *buffer, const uint8_t *wire, size_t wire_len, ProtoFrame *out)
{
    buffer->len = 0;
    append_wire(buffer, wire, wire_len);
    return protocol_buffer_parse(buffer, out) == PROTO_PARSE_OK;
}

static void test_frame_layer(void)
{
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    ProtoBuffer buffer = {0};
    ProtoFrame frame;

    uint8_t hello_payload[5] = { 1, 2, 3, 4, 5 };
    TEST_CHECK(protocol_frame_encode(MSG_HELLO, hello_payload, 0, wire, sizeof(wire), &wire_len));
    TEST_EQ_INT(wire_len, PROTOCOL_HEADER_SIZE);
    TEST_EQ_INT(wire[0], 'C');
    TEST_EQ_INT(wire[1], 'H');
    TEST_EQ_INT(wire[2], PROTOCOL_VERSION);
    TEST_EQ_INT(wire[3], MSG_HELLO);
    TEST_EQ_INT(wire[4] | wire[5] | wire[6] | wire[7], 0);

    uint8_t snapshot_payload[3] = { 0xAA, 0xBB, 0xCC };
    uint8_t wire2[PROTOCOL_FRAME_CAP];
    size_t wire2_len = 0;
    TEST_CHECK(protocol_frame_encode(MSG_SNAPSHOT, snapshot_payload, sizeof(snapshot_payload), wire2, sizeof(wire2), &wire2_len));

    /* Coalesced frames in one TCP-like buffer. */
    append_wire(&buffer, wire, wire_len);
    append_wire(&buffer, wire2, wire2_len);
    TEST_EQ_INT(protocol_buffer_parse(&buffer, &frame), PROTO_PARSE_OK);
    TEST_EQ_INT(frame.kind, MSG_HELLO);
    TEST_EQ_INT(frame.length, 0);
    TEST_EQ_INT(buffer.len, wire2_len);
    TEST_EQ_INT(protocol_buffer_parse(&buffer, &frame), PROTO_PARSE_OK);
    TEST_EQ_INT(frame.kind, MSG_SNAPSHOT);
    TEST_EQ_INT(frame.length, 3);
    TEST_CHECK(memcmp(frame.payload, snapshot_payload, 3) == 0);
    TEST_EQ_INT(buffer.len, 0);
    TEST_EQ_INT(protocol_buffer_parse(&buffer, &frame), PROTO_PARSE_INCOMPLETE);

    /* One byte at a time: incomplete until the final byte arrives. */
    buffer.len = 0;
    for (size_t i = 0; i < wire2_len; ++i) {
        buffer.data[buffer.len++] = wire2[i];
        ProtoParseResult parsed = protocol_buffer_parse(&buffer, &frame);
        if (i + 1 < wire2_len) {
            TEST_EQ_INT(parsed, PROTO_PARSE_INCOMPLETE);
        } else {
            TEST_EQ_INT(parsed, PROTO_PARSE_OK);
            TEST_CHECK(memcmp(frame.payload, snapshot_payload, 3) == 0);
        }
    }

    /* Bad magic, bad version, oversized length. */
    buffer.len = 0;
    append_wire(&buffer, wire2, wire2_len);
    buffer.data[0] = 'X';
    TEST_EQ_INT(protocol_buffer_parse(&buffer, &frame), PROTO_PARSE_ERROR);

    buffer.len = 0;
    append_wire(&buffer, wire2, wire2_len);
    buffer.data[2] = (uint8_t)(PROTOCOL_VERSION + 1);
    TEST_EQ_INT(protocol_buffer_parse(&buffer, &frame), PROTO_PARSE_ERROR);

    buffer.len = 0;
    append_wire(&buffer, wire2, wire2_len);
    buffer.data[4] = 0xFF;
    buffer.data[5] = 0xFF;
    buffer.data[6] = 0xFF;
    buffer.data[7] = 0xFF;
    TEST_EQ_INT(protocol_buffer_parse(&buffer, &frame), PROTO_PARSE_ERROR);

    /* Encoder bounds. */
    TEST_CHECK(!protocol_frame_encode(MSG_SNAPSHOT, snapshot_payload, PROTOCOL_MAX_PAYLOAD + 1, wire, sizeof(wire), &wire_len));
    TEST_CHECK(!protocol_frame_encode(MSG_SNAPSHOT, snapshot_payload, 3, wire, PROTOCOL_HEADER_SIZE + 2, &wire_len));
    TEST_CHECK(!protocol_frame_encode(MSG_SNAPSHOT, NULL, 3, wire, sizeof(wire), &wire_len));

    TEST_CHECK(protocol_kind_is_session(MSG_HELLO));
    TEST_CHECK(protocol_kind_is_session(MSG_PING));
    TEST_CHECK(!protocol_kind_is_session(MSG_SNAPSHOT));
    TEST_CHECK(protocol_kind_is_game(MSG_SNAPSHOT));
    TEST_CHECK(protocol_kind_is_game(MSG_REMATCH_RESPONSE));
    TEST_CHECK(!protocol_kind_is_game(MSG_ERROR));
}

static void test_snapshot_codec(void)
{
    SnapshotMsg msg;
    memset(&msg, 0, sizeof(msg));
    msg.ply = 42;
    msg.host_color = 1;
    msg.result = 2;
    msg.end_reason = 9;
    msg.claimable = 7;
    (void)snprintf(msg.fen, sizeof(msg.fen), "%s",
                   "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    (void)snprintf(msg.last_san, sizeof(msg.last_san), "%s", "Qh4#");

    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    TEST_CHECK(protocol_encode_snapshot(&msg, wire, sizeof(wire), &wire_len));

    ProtoBuffer buffer = {0};
    ProtoFrame frame;
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_SNAPSHOT);

    SnapshotMsg decoded;
    TEST_CHECK(protocol_decode_snapshot(frame.payload, frame.length, &decoded));
    TEST_EQ_INT(decoded.ply, 42);
    TEST_EQ_INT(decoded.host_color, 1);
    TEST_EQ_INT(decoded.result, 2);
    TEST_EQ_INT(decoded.end_reason, 9);
    TEST_EQ_INT(decoded.claimable, 7);
    TEST_EQ_STR(decoded.fen, msg.fen);
    TEST_EQ_STR(decoded.last_san, msg.last_san);
    TEST_EQ_INT(decoded.fen_length, strlen(msg.fen));
    TEST_EQ_INT(decoded.last_san_length, 4);

    /* State-only snapshot: empty last SAN is valid. */
    msg.last_san[0] = '\0';
    TEST_CHECK(protocol_encode_snapshot(&msg, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_CHECK(protocol_decode_snapshot(frame.payload, frame.length, &decoded));
    TEST_EQ_INT(decoded.last_san_length, 0);
    TEST_EQ_STR(decoded.last_san, "");

    /* Truncated and extended payloads fail. */
    TEST_CHECK(!protocol_decode_snapshot(frame.payload, frame.length - 1, &decoded));
    uint8_t extended[PROTOCOL_MAX_PAYLOAD];
    memcpy(extended, frame.payload, frame.length);
    extended[frame.length] = 0;
    TEST_CHECK(!protocol_decode_snapshot(extended, frame.length + 1, &decoded));

    /* Invalid fields. */
    msg.host_color = 2;
    TEST_CHECK(!protocol_encode_snapshot(&msg, wire, sizeof(wire), &wire_len));
    msg.host_color = 0;
    msg.result = 4;
    TEST_CHECK(!protocol_encode_snapshot(&msg, wire, sizeof(wire), &wire_len));
    msg.result = 0;
    memset(msg.fen, 'x', sizeof(msg.fen));
    TEST_CHECK(!protocol_encode_snapshot(&msg, wire, sizeof(wire), &wire_len));

    TEST_CHECK(!protocol_encode_snapshot(&msg, wire, 8, &wire_len));

    /* Minimal snapshot: tiny FEN, empty last SAN. */
    SnapshotMsg minimal;
    memset(&minimal, 0, sizeof(minimal));
    (void)snprintf(minimal.fen, sizeof(minimal.fen), "%s", "8/8/8/8/8/8/8/8 w - - 0 1");
    TEST_CHECK(protocol_encode_snapshot(&minimal, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_CHECK(protocol_decode_snapshot(frame.payload, frame.length, &decoded));
    TEST_EQ_STR(decoded.fen, "8/8/8/8/8/8/8/8 w - - 0 1");
}

static void test_move_codecs(void)
{
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    ProtoBuffer buffer = {0};
    ProtoFrame frame;

    MoveRequestMsg request = { .expected_ply = 17, .from = 0x14, .to = 0x34, .promo = 5 };
    TEST_CHECK(protocol_encode_move_request(&request, wire, sizeof(wire), &wire_len));
    TEST_EQ_INT(wire_len, PROTOCOL_HEADER_SIZE + 7);
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_MOVE_REQUEST);

    MoveRequestMsg decoded_request;
    TEST_CHECK(protocol_decode_move_request(frame.payload, frame.length, &decoded_request));
    TEST_EQ_INT(decoded_request.expected_ply, 17);
    TEST_EQ_INT(decoded_request.from, 0x14);
    TEST_EQ_INT(decoded_request.to, 0x34);
    TEST_EQ_INT(decoded_request.promo, 5);
    TEST_CHECK(!protocol_decode_move_request(frame.payload, frame.length - 1, &decoded_request));

    request.promo = 1;
    TEST_CHECK(!protocol_encode_move_request(&request, wire, sizeof(wire), &wire_len));
    request.promo = 0;
    request.from = 128;
    TEST_CHECK(!protocol_encode_move_request(&request, wire, sizeof(wire), &wire_len));
    request.from = 0;
    request.to = 128;
    TEST_CHECK(!protocol_encode_move_request(&request, wire, sizeof(wire), &wire_len));
    request.to = 0x34;
    request.promo = 4;
    TEST_CHECK(protocol_encode_move_request(&request, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_CHECK(protocol_decode_move_request(frame.payload, frame.length, &decoded_request));
    TEST_EQ_INT(decoded_request.promo, 4);

    /* Mutating a valid payload to an invalid promotion must be rejected. */
    frame.payload[6] = 6;
    TEST_CHECK(!protocol_decode_move_request(frame.payload, frame.length, &decoded_request));

    MoveRejectedMsg rejected = { .expected_ply = 99, .reason = MOVE_REJECT_STALE_PLY };
    TEST_CHECK(protocol_encode_move_rejected(&rejected, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_MOVE_REJECTED);
    MoveRejectedMsg decoded_rejected;
    TEST_CHECK(protocol_decode_move_rejected(frame.payload, frame.length, &decoded_rejected));
    TEST_EQ_INT(decoded_rejected.expected_ply, 99);
    TEST_EQ_INT(decoded_rejected.reason, MOVE_REJECT_STALE_PLY);
    frame.payload[4] = 200;
    TEST_CHECK(!protocol_decode_move_rejected(frame.payload, frame.length, &decoded_rejected));
}

static void test_session_codecs(void)
{
    uint8_t wire[PROTOCOL_FRAME_CAP];
    size_t wire_len = 0;
    ProtoBuffer buffer = {0};
    ProtoFrame frame;

    TEST_CHECK(protocol_room_code_valid("ABCDEF"));
    TEST_CHECK(protocol_room_code_valid("234567"));
    TEST_CHECK(protocol_room_code_valid("HJKLMN"));
    TEST_CHECK(!protocol_room_code_valid("abcDEF"));
    TEST_CHECK(!protocol_room_code_valid("ABIDEF"));
    TEST_CHECK(!protocol_room_code_valid("ABODEF"));
    TEST_CHECK(!protocol_room_code_valid("AB0DEF"));
    TEST_CHECK(!protocol_room_code_valid("AB1DEF"));
    TEST_CHECK(!protocol_room_code_valid("ABCDE"));
    TEST_CHECK(!protocol_room_code_valid("ABCDEFG"));
    TEST_CHECK(!protocol_room_code_valid(NULL));

    TEST_CHECK(protocol_encode_join_room("ABCDEF", wire, sizeof(wire), &wire_len));
    TEST_EQ_INT(wire_len, PROTOCOL_HEADER_SIZE + PROTOCOL_ROOM_CODE_LEN);
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_JOIN_ROOM);
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    TEST_CHECK(protocol_decode_join_room(frame.payload, frame.length, code));
    TEST_EQ_STR(code, "ABCDEF");
    TEST_CHECK(!protocol_decode_join_room(frame.payload, frame.length - 1, code));
    TEST_CHECK(!protocol_encode_join_room("abcDEF", wire, sizeof(wire), &wire_len));

    TEST_CHECK(protocol_encode_room_created("HJKLMN", wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_ROOM_CREATED);
    TEST_CHECK(protocol_decode_room_created(frame.payload, frame.length, code));
    TEST_EQ_STR(code, "HJKLMN");

    TEST_CHECK(protocol_encode_joined("234567", ROLE_HOST, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_JOINED);
    uint8_t role = 0;
    TEST_CHECK(protocol_decode_joined(frame.payload, frame.length, code, &role));
    TEST_EQ_STR(code, "234567");
    TEST_EQ_INT(role, ROLE_HOST);
    TEST_CHECK(!protocol_encode_joined("234567", 3, wire, sizeof(wire), &wire_len));
    TEST_CHECK(!protocol_encode_joined("234567", 0, wire, sizeof(wire), &wire_len));

    TEST_CHECK(protocol_encode_error(PROTO_ERR_ROOM_FULL, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_ERROR);
    uint8_t error = 0;
    TEST_CHECK(protocol_decode_error(frame.payload, frame.length, &error));
    TEST_EQ_INT(error, PROTO_ERR_ROOM_FULL);
    TEST_EQ_STR(protocol_error_text(PROTO_ERR_ROOM_NOT_FOUND), "Room not found");

    /* Accept payloads belong only to draw/rematch responses. */
    TEST_CHECK(protocol_encode_accept(MSG_DRAW_RESPONSE, true, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_DRAW_RESPONSE);
    bool accepted = false;
    TEST_CHECK(protocol_decode_accept(frame.payload, frame.length, &accepted));
    TEST_CHECK(accepted);

    TEST_CHECK(protocol_encode_accept(MSG_REMATCH_RESPONSE, false, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_REMATCH_RESPONSE);
    TEST_CHECK(protocol_decode_accept(frame.payload, frame.length, &accepted));
    TEST_CHECK(!accepted);
    TEST_CHECK(!protocol_encode_accept(MSG_SNAPSHOT, true, wire, sizeof(wire), &wire_len));
    frame.payload[0] = 2;
    TEST_CHECK(!protocol_decode_accept(frame.payload, frame.length, &accepted));

    /* Clock updates. */
    ClockMsg clock_msg = { .white_ms = 47000, .black_ms = 39200, .running = 0 };
    TEST_CHECK(protocol_encode_clock_update(&clock_msg, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_CLOCK_UPDATE);
    ClockMsg clock_out;
    TEST_CHECK(protocol_decode_clock_update(frame.payload, frame.length, &clock_out));
    TEST_EQ_INT(clock_out.white_ms, 47000);
    TEST_EQ_INT(clock_out.black_ms, 39200);
    TEST_EQ_INT(clock_out.running, 0);
    clock_msg.running = 3;
    TEST_CHECK(!protocol_encode_clock_update(&clock_msg, wire, sizeof(wire), &wire_len));
    clock_msg.running = 0;
    clock_msg.white_ms = 3600001ul;
    TEST_CHECK(!protocol_encode_clock_update(&clock_msg, wire, sizeof(wire), &wire_len));
    TEST_CHECK(!protocol_decode_clock_update(frame.payload, frame.length - 1, &clock_out));

    /* Chat messages: quick ids and bounded text. */
    ChatMsg chat_msg;
    memset(&chat_msg, 0, sizeof(chat_msg));
    chat_msg.kind = CHAT_KIND_QUICK;
    chat_msg.quick_id = 2;
    TEST_CHECK(protocol_encode_chat(&chat_msg, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_CHAT);
    ChatMsg chat_out;
    TEST_CHECK(protocol_decode_chat(frame.payload, frame.length, &chat_out));
    TEST_EQ_INT(chat_out.kind, CHAT_KIND_QUICK);
    TEST_EQ_INT(chat_out.quick_id, 2);
    TEST_EQ_STR(protocol_chat_quick_text(chat_out.quick_id), "Thank you!");
    chat_msg.quick_id = 5;
    TEST_CHECK(!protocol_encode_chat(&chat_msg, wire, sizeof(wire), &wire_len));

    memset(&chat_msg, 0, sizeof(chat_msg));
    chat_msg.kind = CHAT_KIND_TEXT;
    TEST_CHECK(protocol_encode_chat(&chat_msg, wire, sizeof(wire), &wire_len) == false);
    (void)snprintf(chat_msg.text, sizeof(chat_msg.text), "Good luck!");
    TEST_CHECK(protocol_encode_chat(&chat_msg, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_CHECK(protocol_decode_chat(frame.payload, frame.length, &chat_out));
    TEST_EQ_INT(chat_out.kind, CHAT_KIND_TEXT);
    TEST_EQ_STR(chat_out.text, "Good luck!");
    TEST_CHECK(!protocol_decode_chat(frame.payload, frame.length - 1, &chat_out));
    memset(chat_msg.text, 'x', PROTOCOL_CHAT_TEXT_MAX);
    chat_msg.text[PROTOCOL_CHAT_TEXT_MAX] = '\0';
    TEST_CHECK(protocol_encode_chat(&chat_msg, wire, sizeof(wire), &wire_len));
    memset(chat_msg.text, 'x', sizeof(chat_msg.text));
    TEST_CHECK(!protocol_encode_chat(&chat_msg, wire, sizeof(wire), &wire_len));

    /* Move hints. */
    TEST_CHECK(protocol_encode_move_hint(4u, 36u, wire, sizeof(wire), &wire_len));
    TEST_CHECK(parse_encoded(&buffer, wire, wire_len, &frame));
    TEST_EQ_INT(frame.kind, MSG_MOVE_HINT);
    uint8_t hint_from = 0, hint_to = 0;
    TEST_CHECK(protocol_decode_move_hint(frame.payload, frame.length, &hint_from, &hint_to));
    TEST_EQ_INT(hint_from, 4u);
    TEST_EQ_INT(hint_to, 36u);
    TEST_CHECK(!protocol_encode_move_hint(128, 0, wire, sizeof(wire), &wire_len));
    TEST_CHECK(!protocol_decode_move_hint(frame.payload, 1, &hint_from, &hint_to));
}

void test_protocol(void)
{
    test_frame_layer();
    test_snapshot_codec();
    test_move_codecs();
    test_session_codecs();
}
