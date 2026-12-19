#include "test.h"

#include "chess/chess.h"

static Game game;

static bool find_game_move(const Game *g, Square from, Square to, PieceType promo, Move *out)
{
    Move legal[CHESS_MAX_MOVES];
    size_t count = game_legal_moves(g, legal, CHESS_MAX_MOVES);
    for (size_t i = 0; i < count; ++i) {
        if (legal[i].from == from && legal[i].to == to && legal[i].promo == promo) {
            if (out) *out = legal[i];
            return true;
        }
    }
    return false;
}

static bool play(Game *g, Square from, Square to, PieceType promo)
{
    Move move;
    if (!find_game_move(g, from, to, promo, &move)) {
        fprintf(stderr, "  play: move not legal: %d -> %d (promo %d)\n", (int)from, (int)to, (int)promo);
        return false;
    }
    return game_play(g, move);
}

static void expect_ply_san(const Game *g, size_t ply, const char *expected)
{
    char san[32];
    TEST_CHECK(game_ply_san(g, ply, san, sizeof(san)));
    if (strcmp(san, expected) != 0) {
        fprintf(stderr, "  ply %zu SAN: got \"%s\", expected \"%s\"\n", ply, san, expected);
    }
    TEST_EQ_STR(san, expected);
}

static void test_fools_mate(void)
{
    TEST_CHECK(game_init(&game));
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_EQ_INT(game.end_reason, GAME_END_NONE);
    TEST_EQ_INT(game.count, 0);
    TEST_CHECK(!game_undo(&game));

    TEST_CHECK(play(&game, SQ_F2, SQ_F3, PIECE_NONE));
    TEST_CHECK(play(&game, SQ_E7, SQ_E5, PIECE_NONE));
    TEST_CHECK(play(&game, SQ_G2, SQ_G4, PIECE_NONE));
    TEST_CHECK(play(&game, SQ_D8, SQ_H4, PIECE_NONE));

    TEST_EQ_INT(game.count, 4);
    TEST_EQ_INT(game.result, GAME_RESULT_BLACK_WINS);
    TEST_EQ_INT(game.end_reason, GAME_END_CHECKMATE);
    TEST_EQ_STR(game_result_text(&game), "Black wins");
    TEST_EQ_STR(game_end_reason_text(game.end_reason), "Checkmate");
    TEST_CHECK(game_in_check(&game));
    TEST_EQ_INT(game_legal_moves(&game, NULL, 0), 0);

    expect_ply_san(&game, 1, "f3");
    expect_ply_san(&game, 2, "e5");
    expect_ply_san(&game, 3, "g4");
    expect_ply_san(&game, 4, "Qh4#");

    TEST_CHECK(!game_play(&game, (Move){ .from = SQ_E2, .to = SQ_E4, .promo = PIECE_NONE }));
    TEST_CHECK(!game_resign(&game, CHESS_WHITE));
    TEST_CHECK(!game_agree_draw(&game));
    TEST_EQ_INT(game.result, GAME_RESULT_BLACK_WINS);

    TEST_CHECK(game_undo(&game));
    TEST_EQ_INT(game.count, 3);
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_EQ_INT(game.end_reason, GAME_END_NONE);
    TEST_CHECK(!game_in_check(&game));
    TEST_CHECK(play(&game, SQ_D8, SQ_H4, PIECE_NONE));
    TEST_EQ_INT(game.result, GAME_RESULT_BLACK_WINS);
    TEST_EQ_INT(game.end_reason, GAME_END_CHECKMATE);
}

static void test_stalemate_and_insufficient_material(void)
{
    TEST_CHECK(game_init_fen(&game, "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_STALEMATE);
    TEST_CHECK(!game_in_check(&game));
    TEST_EQ_INT(game_legal_moves(&game, NULL, 0), 0);

    TEST_CHECK(game_init_fen(&game, "8/8/8/4k3/8/8/8/4K2B w - - 0 1"));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_INSUFFICIENT_MATERIAL);

    TEST_CHECK(game_init_fen(&game, "8/8/8/4k3/8/8/8/4K1N1 w - - 0 1"));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_INSUFFICIENT_MATERIAL);

    TEST_CHECK(game_init_fen(&game, "8/8/1b6/4k3/8/8/8/4K1B1 w - - 0 1"));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_INSUFFICIENT_MATERIAL);

    TEST_CHECK(game_init_fen(&game, "8/8/2b5/4k3/8/8/8/4K1B1 w - - 0 1"));
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_EQ_INT(game.end_reason, GAME_END_NONE);

    TEST_CHECK(game_init_fen(&game, "8/8/8/4k1n1/8/8/8/4K1N1 w - - 0 1"));
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_CHECK(game_legal_moves(&game, NULL, 0) > 0);
}

static void test_fifty_and_seventyfive_move_rules(void)
{
    TEST_CHECK(game_init_fen(&game, "8/8/8/4k3/8/8/8/R3K3 w - - 99 80"));
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_EQ_INT(game_claimable_draw(&game), GAME_END_NONE);
    TEST_CHECK(!game_claim_draw(&game));

    TEST_CHECK(game_init_fen(&game, "8/8/8/4k3/8/8/8/R3K3 w - - 100 80"));
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_EQ_INT(game_claimable_draw(&game), GAME_END_FIFTY_MOVES_CLAIM);
    TEST_CHECK(game_legal_moves(&game, NULL, 0) > 0);
    TEST_CHECK(game_claim_draw(&game));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_FIFTY_MOVES_CLAIM);
    TEST_EQ_INT(game_claimable_draw(&game), GAME_END_NONE);
    TEST_CHECK(!game_claim_draw(&game));

    TEST_CHECK(game_init_fen(&game, "8/8/8/4k3/8/8/8/R3K3 w - - 150 120"));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_SEVENTYFIVE_MOVES);

    /* Checkmate on the 150th halfmove takes precedence over the 75-move draw. */
    TEST_CHECK(game_init_fen(&game, "7k/6Q1/5K2/8/8/8/8/8 b - - 150 100"));
    TEST_EQ_INT(game.result, GAME_RESULT_WHITE_WINS);
    TEST_EQ_INT(game.end_reason, GAME_END_CHECKMATE);
}

static void test_threefold_and_fivefold(void)
{
    TEST_CHECK(game_init(&game));

    for (int cycle = 1; cycle <= 2; ++cycle) {
        TEST_CHECK(play(&game, SQ_G1, SQ_F3, PIECE_NONE));
        TEST_CHECK(play(&game, SQ_G8, SQ_F6, PIECE_NONE));
        TEST_CHECK(play(&game, SQ_F3, SQ_G1, PIECE_NONE));
        TEST_CHECK(play(&game, SQ_F6, SQ_G8, PIECE_NONE));
        TEST_EQ_INT(game.result, GAME_RESULT_NONE);
        if (cycle == 1) {
            TEST_EQ_INT(game_claimable_draw(&game), GAME_END_NONE);
        }
    }

    TEST_EQ_INT(game.count, 8);
    TEST_EQ_INT(game.result, GAME_RESULT_NONE);
    TEST_EQ_INT(game_claimable_draw(&game), GAME_END_THREEFOLD_REPETITION_CLAIM);
    TEST_CHECK(game_claim_draw(&game));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_THREEFOLD_REPETITION_CLAIM);

    /* If nobody claims, the fifth occurrence ends the game automatically. */
    TEST_CHECK(game_init(&game));
    for (int cycle = 1; cycle <= 4; ++cycle) {
        TEST_CHECK(play(&game, SQ_G1, SQ_F3, PIECE_NONE));
        TEST_CHECK(play(&game, SQ_G8, SQ_F6, PIECE_NONE));
        TEST_CHECK(play(&game, SQ_F3, SQ_G1, PIECE_NONE));
        TEST_CHECK(play(&game, SQ_F6, SQ_G8, PIECE_NONE));
        if (cycle < 4) {
            TEST_EQ_INT(game.result, GAME_RESULT_NONE);
        }
    }
    TEST_EQ_INT(game.count, 16);
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_FIVEFOLD_REPETITION);
    TEST_CHECK(!game_play(&game, (Move){ .from = SQ_G1, .to = SQ_F3, .promo = PIECE_NONE }));
}

static void test_castling_and_rights(void)
{
    TEST_CHECK(game_init_fen(&game, "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"));

    TEST_CHECK(play(&game, SQ_E1, SQ_G1, PIECE_NONE));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_G1], PIECE_MAKE(CHESS_WHITE, PIECE_KING));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_F1], PIECE_MAKE(CHESS_WHITE, PIECE_ROOK));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_H1], PIECE_EMPTY);
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_E1], PIECE_EMPTY);
    TEST_EQ_INT(game.plies[game.count].pos.castling, CASTLE_BK | CASTLE_BQ);
    expect_ply_san(&game, 1, "O-O");

    TEST_CHECK(play(&game, SQ_E8, SQ_C8, PIECE_NONE));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_C8], PIECE_MAKE(CHESS_BLACK, PIECE_KING));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_D8], PIECE_MAKE(CHESS_BLACK, PIECE_ROOK));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_A8], PIECE_EMPTY);
    TEST_EQ_INT(game.plies[game.count].pos.castling, CASTLE_NONE);
    expect_ply_san(&game, 2, "O-O-O");

    TEST_CHECK(game_undo(&game));
    TEST_CHECK(game_undo(&game));
    TEST_EQ_INT(game.count, 0);
    TEST_EQ_INT(game.plies[0].pos.castling, CASTLE_ALL);

    /* A rook on f2 attacks f1, so kingside castling is illegal; queenside is fine. */
    TEST_CHECK(game_init_fen(&game, "r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1"));
    TEST_CHECK(!find_game_move(&game, SQ_E1, SQ_G1, PIECE_NONE, NULL));
    TEST_CHECK(find_game_move(&game, SQ_E1, SQ_C1, PIECE_NONE, NULL));

    /* Capturing a rook on its home square clears that side's right. */
    TEST_CHECK(game_init_fen(&game, "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"));
    TEST_CHECK(play(&game, SQ_A1, SQ_A8, PIECE_NONE));
    TEST_EQ_INT(game.plies[game.count].pos.castling, CASTLE_WK | CASTLE_BK);
    expect_ply_san(&game, 1, "Rxa8+");
}

static void test_en_passant_and_promotion(void)
{
    TEST_CHECK(game_init_fen(&game, "4k3/8/8/8/3p4/8/4P3/4K3 w - - 0 1"));

    TEST_CHECK(play(&game, SQ_E2, SQ_E4, PIECE_NONE));
    TEST_EQ_INT(game.plies[game.count].pos.ep, SQ_E3);
    expect_ply_san(&game, 1, "e4");

    TEST_CHECK(play(&game, SQ_D4, SQ_E3, PIECE_NONE));
    const Position *pos = &game.plies[game.count].pos;
    TEST_EQ_INT(pos->board[SQ_E3], PIECE_MAKE(CHESS_BLACK, PIECE_PAWN));
    TEST_EQ_INT(pos->board[SQ_D4], PIECE_EMPTY);
    TEST_EQ_INT(pos->board[SQ_E4], PIECE_EMPTY);
    TEST_EQ_INT(pos->ep, SQUARE_NONE);
    TEST_EQ_INT(pos->halfmove_clock, 0);
    expect_ply_san(&game, 1, "e4");
    expect_ply_san(&game, 2, "dxe3");

    TEST_CHECK(game_init_fen(&game, "8/P7/7k/8/8/8/8/K7 w - - 0 1"));
    TEST_CHECK(!game_play(&game, (Move){ .from = SQ_A7, .to = SQ_A8, .promo = PIECE_NONE }));
    TEST_EQ_INT(game.count, 0);

    TEST_CHECK(play(&game, SQ_A7, SQ_A8, PIECE_QUEEN));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_A8], PIECE_MAKE(CHESS_WHITE, PIECE_QUEEN));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_A7], PIECE_EMPTY);
    expect_ply_san(&game, 1, "a8=Q");

    TEST_CHECK(game_undo(&game));
    TEST_EQ_INT(game.plies[game.count].pos.board[SQ_A7], PIECE_MAKE(CHESS_WHITE, PIECE_PAWN));
    TEST_CHECK(play(&game, SQ_A7, SQ_A8, PIECE_KNIGHT));
    expect_ply_san(&game, 1, "a8=N");
}

static void test_resignation_and_agreement(void)
{
    TEST_CHECK(game_init(&game));
    TEST_CHECK(game_agree_draw(&game));
    TEST_EQ_INT(game.result, GAME_RESULT_DRAW);
    TEST_EQ_INT(game.end_reason, GAME_END_AGREEMENT);
    TEST_CHECK(!game_agree_draw(&game));
    TEST_CHECK(!game_undo(&game)); /* count is still zero, undo cannot erase agreement */

    TEST_CHECK(game_init(&game));
    TEST_CHECK(!game_resign(&game, (ChessColor)7));
    TEST_CHECK(game_resign(&game, CHESS_WHITE));
    TEST_EQ_INT(game.result, GAME_RESULT_BLACK_WINS);
    TEST_EQ_INT(game.end_reason, GAME_END_RESIGNATION);
    TEST_EQ_STR(game_end_reason_text(game.end_reason), "Resignation");
    TEST_CHECK(!game_play(&game, (Move){ .from = SQ_E2, .to = SQ_E4, .promo = PIECE_NONE }));

    TEST_CHECK(game_init(&game));
    TEST_CHECK(game_resign(&game, CHESS_BLACK));
    TEST_EQ_INT(game.result, GAME_RESULT_WHITE_WINS);

    TEST_CHECK(game_init(&game));
    TEST_CHECK(!game_timeout(&game, (ChessColor)9));
    TEST_CHECK(game_timeout(&game, CHESS_WHITE));
    TEST_EQ_INT(game.result, GAME_RESULT_BLACK_WINS);
    TEST_EQ_INT(game.end_reason, GAME_END_TIMEOUT);
    TEST_EQ_STR(game_end_reason_text(game.end_reason), "Timeout");
    TEST_CHECK(!game_timeout(&game, CHESS_BLACK));
}

void test_game(void)
{
    test_fools_mate();
    test_stalemate_and_insufficient_material();
    test_fifty_and_seventyfive_move_rules();
    test_threefold_and_fivefold();
    test_castling_and_rights();
    test_en_passant_and_promotion();
    test_resignation_and_agreement();
}
