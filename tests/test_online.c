#include "test.h"

#include <stdlib.h>

#include "net/net.h"
#include "online.h"
#include "protocol/protocol.h"
#include "relay/relay.h"

#define WAIT_LIMIT 20000

static void pump_step(Relay *relay, OnlineSession *a, OnlineSession *b)
{
    if (a) online_poll(a);
    if (b) online_poll(b);
    relay_poll(relay);
    if (a) online_poll(a);
    if (b) online_poll(b);
}

#define WAIT_UNTIL(relay, a, b, cond)                                              \
    do {                                                                           \
        for (int wait_i_ = 0; wait_i_ < WAIT_LIMIT && !(cond); ++wait_i_) {         \
            pump_step((relay), (a), (b));                                          \
        }                                                                          \
        if (!(cond)) {                                                             \
            fprintf(stderr, "  WAIT_UNTIL timed out at line %d: %s\n",             \
                    __LINE__, #cond);                                              \
        }                                                                          \
        TEST_CHECK(cond);                                                          \
    } while (0)

static bool play_and_settle(Relay *relay, OnlineSession *mover, OnlineSession *other,
                            Square from, Square to, PieceType promo, size_t expected_ply)
{
    Move move = { .from = from, .to = to, .promo = promo };
    if (!online_local_play(mover, move)) return false;
    WAIT_UNTIL(relay, mover, other, online_ply(mover) == expected_ply && online_ply(other) == expected_ply);
    return online_ply(mover) == expected_ply && online_ply(other) == expected_ply;
}

void test_online_loopback(void)
{
    char error[160];
    Relay *relay = relay_create(0, error, sizeof(error));
    TEST_CHECK(relay != NULL);
    if (!relay) return;

    char port[16];
    (void)snprintf(port, sizeof(port), "%u", (unsigned)relay_port(relay));

    OnlineSession *host = online_create();
    OnlineSession *guest = online_create();
    TEST_CHECK(host != NULL && guest != NULL);
    if (!host || !guest) goto cleanup;

    /* Host opens a room and waits. */
    TEST_CHECK(online_host(host, "127.0.0.1", port, CHESS_BLACK));
    WAIT_UNTIL(relay, host, NULL, online_state(host) == ONLINE_HOST_WAITING);
    char code[PROTOCOL_ROOM_CODE_LEN + 1];
    (void)snprintf(code, sizeof(code), "%s", online_room_code(host));
    TEST_CHECK(protocol_room_code_valid(code));

    /* Joining a code nobody owns fails cleanly and can be retried. */
    char missing[PROTOCOL_ROOM_CODE_LEN + 1];
    (void)snprintf(missing, sizeof(missing), "%s", code);
    missing[5] = (missing[5] == 'A') ? 'B' : 'A';
    TEST_CHECK(online_join(guest, "127.0.0.1", port, missing));
    WAIT_UNTIL(relay, host, guest, online_state(guest) == ONLINE_FAILED);
    TEST_CHECK(strstr(online_message(guest), "Room not found") != NULL);
    online_reset(guest);
    TEST_CHECK(online_state(guest) == ONLINE_IDLE);

    /* Join the real room: both sides enter the table, host plays Black. */
    TEST_CHECK(online_join(guest, "127.0.0.1", port, code));
    WAIT_UNTIL(relay, host, guest,
               online_state(host) == ONLINE_HOST_PLAYING &&
               online_state(guest) == ONLINE_GUEST_PLAYING &&
               online_position(guest) != NULL);
    TEST_CHECK(online_in_table(host));
    TEST_CHECK(online_in_table(guest));
    TEST_CHECK(online_ply(host) == 0 && online_ply(guest) == 0);
    TEST_CHECK(online_result(host) == GAME_RESULT_NONE && online_result(guest) == GAME_RESULT_NONE);
    TEST_CHECK(online_host_color(host) == CHESS_BLACK && online_host_color(guest) == CHESS_BLACK);
    TEST_CHECK(online_local_color(host) == CHESS_BLACK);
    TEST_CHECK(online_local_color(guest) == CHESS_WHITE);
    TEST_CHECK(!online_local_can_move(host));
    TEST_CHECK(online_local_can_move(guest));

    /* Illegal local moves are refused before anything is sent. */
    TEST_CHECK(!online_local_play(guest, (Move){ .from = SQ_E2, .to = SQ_E5, .promo = PIECE_NONE }));
    TEST_CHECK(!online_move_pending(guest));
    TEST_CHECK(!online_local_play(host, (Move){ .from = SQ_E7, .to = SQ_E5, .promo = PIECE_NONE }));

    /* Guest moves first, host validates and confirms. */
    TEST_CHECK(online_local_play(guest, (Move){ .from = SQ_E2, .to = SQ_E4, .promo = PIECE_NONE }));
    TEST_CHECK(online_move_pending(guest));
    WAIT_UNTIL(relay, host, guest,
               online_ply(host) == 1 && online_ply(guest) == 1 && !online_move_pending(guest));
    TEST_CHECK(online_local_can_move(host));
    TEST_CHECK(!online_local_can_move(guest));

    char san[PROTOCOL_SAN_MAX];
    TEST_CHECK(online_san_at(host, 0, san, sizeof(san)));
    TEST_EQ_STR(san, "e4");
    TEST_CHECK(online_san_at(guest, 0, san, sizeof(san)));
    TEST_EQ_STR(san, "e4");
    TEST_CHECK(online_san_count(host) == 1 && online_san_count(guest) == 1);
    TEST_CHECK(online_san_first_ply(host) == 1 && online_san_first_ply(guest) == 1);

    TEST_CHECK(play_and_settle(relay, host, guest, SQ_E7, SQ_E5, PIECE_NONE, 2));
    TEST_CHECK(online_san_count(host) == 2 && online_san_count(guest) == 2);
    TEST_CHECK(!online_local_play(host, (Move){ .from = SQ_D7, .to = SQ_D5, .promo = PIECE_NONE }));

    /* Clock accessors agree and the guest learns the remaining time. */
    WAIT_UNTIL(relay, host, guest, online_clock_active(guest) && online_clock_active(host));
    ChessColor running = CHESS_WHITE;
    TEST_CHECK(online_clock_running_color(host, &running) && running == CHESS_WHITE);
    TEST_CHECK(online_clock_running_color(guest, &running) && running == CHESS_WHITE);
    uint32_t host_white = online_clock_remaining_ms(host, CHESS_WHITE);
    uint32_t guest_white = online_clock_remaining_ms(guest, CHESS_WHITE);
    TEST_CHECK(host_white > 55000 && host_white <= 60000);
    TEST_CHECK(guest_white > 55000 && guest_white <= 60000);
    TEST_EQ_INT(online_clock_remaining_ms(host, CHESS_BLACK), 60000);
    TEST_EQ_INT(online_clock_remaining_ms(guest, CHESS_BLACK), 60000);

    /* Chat: quick and text messages travel both ways and sanitize input. */
    TEST_CHECK(online_local_send_chat_quick(guest, 0));
    WAIT_UNTIL(relay, host, guest, online_chat_count(host) == 1);
    TEST_CHECK(online_chat_count(guest) == 1);
    bool from_local = true;
    char chat_text[PROTOCOL_CHAT_TEXT_MAX + 1];
    TEST_CHECK(online_chat_at(host, 0, &from_local, chat_text, sizeof(chat_text)));
    TEST_CHECK(!from_local);
    TEST_EQ_STR(chat_text, "Good game!");
    TEST_CHECK(online_chat_at(guest, 0, &from_local, chat_text, sizeof(chat_text)));
    TEST_CHECK(from_local);
    TEST_EQ_STR(chat_text, "Good game!");
    TEST_CHECK(online_local_send_chat_text(host, "  nice   opening \n "));
    WAIT_UNTIL(relay, host, guest, online_chat_count(guest) == 2);
    TEST_CHECK(online_chat_at(guest, 1, &from_local, chat_text, sizeof(chat_text)));
    TEST_CHECK(!from_local);
    TEST_EQ_STR(chat_text, "nice opening");
    TEST_CHECK(!online_local_send_chat_text(host, "   \t\n  "));
    TEST_CHECK(!online_local_send_chat_quick(host, 9));

    /* Guest history snapshots let preview navigation read earlier plies. */
    TEST_CHECK(online_ply(host) == 2);
    TEST_CHECK(online_ply(guest) == 2);
    Position hist;
    TEST_CHECK(online_position_at(host, 0, &hist) && hist.side_to_move == CHESS_WHITE);
    TEST_CHECK(online_position_at(guest, 0, &hist) && hist.side_to_move == CHESS_WHITE);
    TEST_CHECK(online_position_at(host, 1, &hist) && hist.side_to_move == CHESS_BLACK);
    TEST_CHECK(online_position_at(guest, 1, &hist) && hist.side_to_move == CHESS_BLACK);
    TEST_CHECK(online_position_at(guest, 2, &hist) && hist.side_to_move == CHESS_WHITE);
    TEST_CHECK(!online_position_at(guest, 3, &hist));

    /* Move hints let both sides highlight the last move and preview history. */
    Square mf = SQUARE_NONE, mt = SQUARE_NONE;
    WAIT_UNTIL(relay, host, guest, online_last_move(guest, &mf, &mt) && mf == SQ_E7 && mt == SQ_E5);
    TEST_CHECK(online_last_move(host, &mf, &mt) && mf == SQ_E7 && mt == SQ_E5);
    TEST_CHECK(online_move_at(guest, 1, &mf, &mt) && mf == SQ_E2 && mt == SQ_E4);
    TEST_CHECK(online_move_at(guest, 2, &mf, &mt) && mf == SQ_E7 && mt == SQ_E5);
    TEST_CHECK(!online_move_at(guest, 3, &mf, &mt));

    /* Draw offer: guest offers, host declines. */
    TEST_CHECK(online_local_offer_draw(guest));
    WAIT_UNTIL(relay, host, guest, online_draw_offered_to_local(host));
    TEST_CHECK(online_draw_offer_pending(guest));
    TEST_CHECK(online_local_respond_draw(host, false));
    WAIT_UNTIL(relay, host, guest, !online_draw_offer_pending(guest));
    TEST_CHECK(strstr(online_message(guest), "declined") != NULL);
    TEST_CHECK(online_result(host) == GAME_RESULT_NONE);

    /* Host offers, guest accepts: both end with an agreed draw. */
    TEST_CHECK(online_local_offer_draw(host));
    WAIT_UNTIL(relay, host, guest, online_draw_offered_to_local(guest));
    TEST_CHECK(online_local_respond_draw(guest, true));
    WAIT_UNTIL(relay, host, guest,
               online_result(host) == GAME_RESULT_DRAW && online_result(guest) == GAME_RESULT_DRAW);
    TEST_CHECK(online_end_reason(host) == GAME_END_AGREEMENT);
    TEST_CHECK(online_end_reason(guest) == GAME_END_AGREEMENT);
    TEST_CHECK(online_san_count(host) == 2 && online_san_count(guest) == 2);
    TEST_CHECK(!online_local_respond_draw(guest, true));

    /* Rematch: host requests, guest accepts, colors swap and history resets. */
    TEST_CHECK(online_local_request_rematch(host));
    WAIT_UNTIL(relay, host, guest, online_rematch_offered_to_local(guest));
    TEST_CHECK(online_local_respond_rematch(guest, true));
    WAIT_UNTIL(relay, host, guest,
               online_ply(host) == 0 && online_ply(guest) == 0 &&
               online_result(host) == GAME_RESULT_NONE && online_result(guest) == GAME_RESULT_NONE);
    TEST_CHECK(online_host_color(host) == CHESS_WHITE && online_host_color(guest) == CHESS_WHITE);
    TEST_CHECK(online_local_color(host) == CHESS_WHITE && online_local_color(guest) == CHESS_BLACK);
    TEST_CHECK(online_local_can_move(host) && !online_local_can_move(guest));
    TEST_CHECK(online_san_count(host) == 0 && online_san_count(guest) == 0);

    TEST_CHECK(play_and_settle(relay, host, guest, SQ_E2, SQ_E4, PIECE_NONE, 1));
    TEST_CHECK(online_local_can_move(guest) && !online_local_can_move(host));

    /* Guest resigns; the host applies it and broadcasts White's win. */
    TEST_CHECK(online_local_resign(guest));
    WAIT_UNTIL(relay, host, guest,
               online_result(host) == GAME_RESULT_WHITE_WINS &&
               online_result(guest) == GAME_RESULT_WHITE_WINS);
    TEST_CHECK(online_end_reason(host) == GAME_END_RESIGNATION);
    TEST_CHECK(online_end_reason(guest) == GAME_END_RESIGNATION);
    TEST_CHECK(online_awaiting_snapshot(guest) == false);

    /* Guest requests a rematch, host accepts: colors swap back to Black host. */
    TEST_CHECK(online_local_request_rematch(guest));
    WAIT_UNTIL(relay, host, guest, online_rematch_offered_to_local(host));
    TEST_CHECK(online_local_respond_rematch(host, true));
    WAIT_UNTIL(relay, host, guest,
               online_ply(host) == 0 && online_ply(guest) == 0 &&
               online_result(host) == GAME_RESULT_NONE && online_result(guest) == GAME_RESULT_NONE);
    TEST_CHECK(online_host_color(host) == CHESS_BLACK && online_host_color(guest) == CHESS_BLACK);
    TEST_CHECK(online_local_can_move(guest) && !online_local_can_move(host));

    /* Threefold repetition: guest claims on its turn, host confirms the draw. */
    static const Move shuffle[8] = {
        { SQ_G1, SQ_F3, PIECE_NONE }, { SQ_G8, SQ_F6, PIECE_NONE },
        { SQ_F3, SQ_G1, PIECE_NONE }, { SQ_F6, SQ_G8, PIECE_NONE },
        { SQ_G1, SQ_F3, PIECE_NONE }, { SQ_G8, SQ_F6, PIECE_NONE },
        { SQ_F3, SQ_G1, PIECE_NONE }, { SQ_F6, SQ_G8, PIECE_NONE },
    };
    for (size_t i = 0; i < 8; ++i) {
        OnlineSession *mover = (i % 2 == 0) ? guest : host;
        OnlineSession *other = (i % 2 == 0) ? host : guest;
        TEST_CHECK(play_and_settle(relay, mover, other, shuffle[i].from, shuffle[i].to, shuffle[i].promo, i + 1));
    }
    TEST_CHECK(online_claimable_draw(host) == GAME_END_THREEFOLD_REPETITION_CLAIM);
    TEST_CHECK(online_claimable_draw(guest) == GAME_END_THREEFOLD_REPETITION_CLAIM);
    TEST_CHECK(!online_local_claim_draw(host)); /* it is White's (guest's) turn */
    TEST_CHECK(online_local_claim_draw(guest));
    TEST_CHECK(online_awaiting_snapshot(guest));
    WAIT_UNTIL(relay, host, guest,
               online_result(host) == GAME_RESULT_DRAW && online_result(guest) == GAME_RESULT_DRAW);
    TEST_CHECK(online_end_reason(host) == GAME_END_THREEFOLD_REPETITION_CLAIM);
    TEST_CHECK(online_end_reason(guest) == GAME_END_THREEFOLD_REPETITION_CLAIM);
    TEST_CHECK(online_san_count(host) == 8 && online_san_count(guest) == 8);

    /* Host disappears: guest gets a clear failure message. */
    online_destroy(host);
    host = NULL;
    WAIT_UNTIL(relay, NULL, guest, online_state(guest) == ONLINE_FAILED);
    TEST_CHECK(strstr(online_message(guest), "Opponent left") != NULL);
    TEST_CHECK(online_position(guest) == NULL);

cleanup:
    online_destroy(host);
    online_destroy(guest);
    relay_destroy(relay);
    net_shutdown();
}
