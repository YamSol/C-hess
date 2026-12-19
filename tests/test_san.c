#include "test.h"

#include "chess/chess.h"

static Move find_legal_move(const Position *pos, Square from, Square to, PieceType promo)
{
    Move legal[CHESS_MAX_MOVES];
    size_t count = movegen_legal(pos, legal, CHESS_MAX_MOVES);
    for (size_t i = 0; i < count; ++i) {
        if (legal[i].from == from && legal[i].to == to && legal[i].promo == promo) return legal[i];
    }
    return (Move){ .from = SQUARE_NONE, .to = SQUARE_NONE, .promo = PIECE_NONE };
}

static void expect_san(const char *fen, Square from, Square to, PieceType promo, const char *expected)
{
    Position pos;
    TEST_CHECK(position_from_fen(&pos, fen));
    Move move = find_legal_move(&pos, from, to, promo);
    TEST_CHECK(SQUARE_IS_VALID(move.from));
    if (!SQUARE_IS_VALID(move.from)) return;

    char san[32];
    TEST_CHECK(san_format(&pos, move, san, sizeof(san)));
    if (strcmp(san, expected) != 0) {
        fprintf(stderr, "  san: got \"%s\", expected \"%s\"\n", san, expected);
    }
    TEST_EQ_STR(san, expected);
}

static void test_basic_san(void)
{
    const char *start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    expect_san(start, SQ_G1, SQ_F3, PIECE_NONE, "Nf3");
    expect_san(start, SQ_E2, SQ_E4, PIECE_NONE, "e4");
    expect_san(start, SQ_B1, SQ_C3, PIECE_NONE, "Nc3");
    expect_san(start, SQ_E2, SQ_E3, PIECE_NONE, "e3");
}

static void test_castling_san(void)
{
    const char *fen = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";

    expect_san(fen, SQ_E1, SQ_G1, PIECE_NONE, "O-O");
    expect_san(fen, SQ_E1, SQ_C1, PIECE_NONE, "O-O-O");

    const char *black_fen = "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1";
    expect_san(black_fen, SQ_E8, SQ_G8, PIECE_NONE, "O-O");
    expect_san(black_fen, SQ_E8, SQ_C8, PIECE_NONE, "O-O-O");
}

static void test_disambiguation(void)
{
    const char *knights = "4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1";
    expect_san(knights, SQ_B1, SQ_D2, PIECE_NONE, "Nbd2");
    expect_san(knights, SQ_F3, SQ_D2, PIECE_NONE, "Nfd2");

    const char *rooks = "4k3/8/8/8/8/R7/8/R3K3 w - - 0 1";
    expect_san(rooks, SQ_A1, SQ_A2, PIECE_NONE, "R1a2");
    expect_san(rooks, SQ_A3, SQ_A2, PIECE_NONE, "R3a2");
}

static void test_captures_and_promotions(void)
{
    expect_san("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", SQ_E4, SQ_D5, PIECE_NONE, "exd5");
    expect_san("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", SQ_E5, SQ_D6, PIECE_NONE, "exd6");

    expect_san("8/P7/7k/8/8/8/8/K7 w - - 0 1", SQ_A7, SQ_A8, PIECE_QUEEN, "a8=Q");
    expect_san("8/P7/7k/8/8/8/8/K7 w - - 0 1", SQ_A7, SQ_A8, PIECE_KNIGHT, "a8=N");
    expect_san("1r6/P6k/8/8/8/8/8/K7 w - - 0 1", SQ_A7, SQ_B8, PIECE_QUEEN, "axb8=Q");
}

static void test_check_suffixes(void)
{
    expect_san("4k3/8/8/8/8/8/4R3/4K3 w - - 0 1", SQ_E2, SQ_E7, PIECE_NONE, "Re7+");

    Position pos;
    TEST_CHECK(position_from_fen(&pos, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));

    static const struct { Square from, to; const char *san; } moves[] = {
        { SQ_E2, SQ_E4, "e4" },
        { SQ_E7, SQ_E5, "e5" },
        { SQ_D1, SQ_H5, "Qh5" },
        { SQ_B8, SQ_C6, "Nc6" },
        { SQ_F1, SQ_C4, "Bc4" },
        { SQ_G8, SQ_F6, "Nf6" },
        { SQ_H5, SQ_F7, "Qxf7#" },
    };

    for (size_t i = 0; i < sizeof(moves) / sizeof(moves[0]); ++i) {
        Move move = find_legal_move(&pos, moves[i].from, moves[i].to, PIECE_NONE);
        TEST_CHECK(SQUARE_IS_VALID(move.from));
        char san[32];
        TEST_CHECK(san_format(&pos, move, san, sizeof(san)));
        TEST_EQ_STR(san, moves[i].san);
        TEST_CHECK(position_do_move(&pos, move, NULL));
    }

    TEST_EQ_INT(pos.side_to_move, CHESS_BLACK);
    TEST_CHECK(position_in_check(&pos, CHESS_BLACK));
    Move replies[CHESS_MAX_MOVES];
    TEST_EQ_INT(movegen_legal(&pos, replies, CHESS_MAX_MOVES), 0);

    char small[2];
    TEST_CHECK(position_from_fen(&pos, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    Move f3 = find_legal_move(&pos, SQ_G1, SQ_F3, PIECE_NONE);
    TEST_CHECK(!san_format(&pos, f3, small, sizeof(small)));
}

void test_san(void)
{
    test_basic_san();
    test_castling_san();
    test_disambiguation();
    test_captures_and_promotions();
    test_check_suffixes();
}
