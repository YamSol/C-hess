#include "test.h"

#include "chess/chess.h"

#define START_FEN_TEST "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

static void test_start_position(void)
{
    Position pos;
    position_start(&pos);

    char fen[CHESS_FEN_CAP];
    TEST_CHECK(position_to_fen(&pos, fen, sizeof(fen)));
    TEST_EQ_STR(fen, START_FEN_TEST);

    TEST_EQ_INT(pos.side_to_move, CHESS_WHITE);
    TEST_EQ_INT(pos.castling, CASTLE_ALL);
    TEST_EQ_INT(pos.ep, SQUARE_NONE);
    TEST_EQ_INT(pos.halfmove_clock, 0);
    TEST_EQ_INT(pos.fullmove_number, 1);
    TEST_EQ_INT(pos.board[SQ_E1], PIECE_MAKE(CHESS_WHITE, PIECE_KING));
    TEST_EQ_INT(pos.board[SQ_D8], PIECE_MAKE(CHESS_BLACK, PIECE_QUEEN));
    TEST_EQ_INT(pos.board[SQ_E4], PIECE_EMPTY);
    TEST_EQ_INT(pos.hash, position_compute_hash(&pos));

    TEST_EQ_INT(position_find_king(&pos, CHESS_WHITE), SQ_E1);
    TEST_EQ_INT(position_find_king(&pos, CHESS_BLACK), SQ_E8);
    TEST_CHECK(!position_in_check(&pos, CHESS_WHITE));
    TEST_CHECK(!position_in_check(&pos, CHESS_BLACK));
}

static void test_fen_roundtrips(void)
{
    static const char *const fens[] = {
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 10 24",
        "4k3/8/8/8/8/8/8/4K3 w - - 0 1",
    };

    for (size_t i = 0; i < sizeof(fens) / sizeof(fens[0]); ++i) {
        Position pos;
        char out[CHESS_FEN_CAP];
        TEST_CHECK(position_from_fen(&pos, fens[i]));
        TEST_CHECK(position_to_fen(&pos, out, sizeof(out)));
        TEST_EQ_STR(out, fens[i]);
        TEST_EQ_INT(pos.hash, position_compute_hash(&pos));
    }
}

static void test_fen_defaults_and_errors(void)
{
    Position pos;
    char out[CHESS_FEN_CAP];

    TEST_CHECK(position_from_fen(&pos, "4k3/8/8/8/8/8/8/4K3 w - -"));
    TEST_CHECK(position_to_fen(&pos, out, sizeof(out)));
    TEST_EQ_STR(out, "4k3/8/8/8/8/8/8/4K3 w - - 0 1");

    static const char *const invalid[] = {
        "",
        "8/8/8/8/8/8/8/8 w - - 0 1",                                  /* no kings */
        "4k3/8/8/8/8/8/8/4K3",                                        /* missing fields */
        "4k3/8/8/8/8/8/8/4K3 x - - 0 1",                              /* bad side */
        "4k3/8/8/8/8/8/8/4K3 w K - 0 1",                              /* no white rook */
        "4k3/8/8/8/8/8/8/4K3 w - e3 0 1",                             /* no black pawn */
        "4k3/8/8/8/8/8/8/4K3 w - - 0 0",                              /* fullmove 0 */
        "4k3/8/8/8/8/8/8/4K3 w - - 0 1 junk",                         /* trailing junk */
        "4k3/8/8/8/8/8/8/4K2 w - - 0 1",                              /* rank has 7 files */
        "4k3/8/8/8/8/8/8/4K3/8 w - - 0 1",                            /* too many ranks */
        "4k3/8/8/8/8/8/P7/4K3 w - - 0 1",                             /* fine, control */
        "P3k3/8/8/8/8/8/8/4K3 w - - 0 1",                             /* pawn on rank 8 */
        "4k3/8/8/8/8/8/8/4K2Q w - - 0 1 extra",                       /* extra field */
        "4k3/8/8/8/8/8/8/4K3 w KK - 0 1",                             /* duplicate rights */
        "4k3/8/8/8/8/8/8/4K3 b - e6 0 1",                             /* ep on wrong rank */
    };

    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        bool ok = position_from_fen(&pos, invalid[i]);
        if (strcmp(invalid[i], "4k3/8/8/8/8/8/P7/4K3 w - - 0 1") == 0) {
            TEST_CHECK(ok);
        } else {
            TEST_CHECK(!ok);
        }
    }

    TEST_CHECK(position_from_fen(&pos, "4k3/8/8/8/8/8/8/4K3 w - -"));
    TEST_CHECK(!position_to_fen(&pos, out, 8));
    TEST_CHECK(!position_to_fen(&pos, out, 0));
}

static void test_attacks(void)
{
    Position pos;

    TEST_CHECK(position_from_fen(&pos, "4k3/8/8/8/8/8/4R3/4K3 w - - 0 1"));
    TEST_CHECK(position_in_check(&pos, CHESS_BLACK));
    TEST_CHECK(!position_in_check(&pos, CHESS_WHITE));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_E8, CHESS_WHITE));
    TEST_CHECK(!position_is_square_attacked(&pos, SQ_D8, CHESS_WHITE));

    TEST_CHECK(position_from_fen(&pos, "4k3/8/8/8/3P4/8/8/4K3 b - - 0 1"));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_C5, CHESS_WHITE));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_E5, CHESS_WHITE));
    TEST_CHECK(!position_is_square_attacked(&pos, SQ_D5, CHESS_WHITE));

    TEST_CHECK(position_from_fen(&pos, "4k3/8/8/8/8/5n2/8/4K3 w - - 0 1"));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_E1, CHESS_BLACK));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_D2, CHESS_BLACK));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_H2, CHESS_BLACK));

    TEST_CHECK(position_from_fen(&pos, "4k3/8/8/8/1b6/8/8/4K3 w - - 0 1"));
    TEST_CHECK(position_is_square_attacked(&pos, SQ_E1, CHESS_BLACK));
    TEST_CHECK(!position_is_square_attacked(&pos, SQ_D1, CHESS_BLACK));
}

static void test_pinned_en_passant_key(void)
{
    Position pos;
    TEST_CHECK(position_from_fen(&pos, "k3r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));

    Move legal[CHESS_MAX_MOVES];
    size_t count = movegen_legal(&pos, legal, CHESS_MAX_MOVES);
    TEST_CHECK(count > 0);

    bool found_ep = false;
    for (size_t i = 0; i < count; ++i) {
        if (legal[i].from == SQ_E5 && legal[i].to == SQ_D6) found_ep = true;
    }
    TEST_CHECK(!found_ep);

    Position without_ep = pos;
    without_ep.ep = SQUARE_NONE;
    TEST_EQ_INT(game_repetition_key(&pos), position_compute_hash(&without_ep));
}

void test_fen(void)
{
    test_start_position();
    test_fen_roundtrips();
    test_fen_defaults_and_errors();
    test_attacks();
    test_pinned_en_passant_key();
}
