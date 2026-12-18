#include "test.h"

#include "chess/chess.h"

int test_failures = 0;
int test_checks = 0;

static void test_squares(void)
{
    TEST_EQ_INT(SQUARE_MAKE(0, 0), 0x00);
    TEST_EQ_INT(SQUARE_MAKE(7, 0), 0x07);
    TEST_EQ_INT(SQUARE_MAKE(0, 7), 0x70);
    TEST_EQ_INT(SQUARE_MAKE(7, 7), 0x77);
    TEST_EQ_INT(SQ_E4, 0x34);
    TEST_EQ_INT(SQ_H8, 0x77);
    TEST_EQ_INT(SQUARE_FILE(SQ_E4), 4);
    TEST_EQ_INT(SQUARE_RANK(SQ_E4), 3);

    TEST_CHECK(SQUARE_IS_VALID(SQ_A1));
    TEST_CHECK(SQUARE_IS_VALID(SQ_H8));
    TEST_CHECK(!SQUARE_IS_VALID(SQUARE_NONE));
    TEST_CHECK(!SQUARE_IS_VALID(0x08));
    TEST_CHECK(!SQUARE_IS_VALID(0x80));
}

static void test_piece_encoding(void)
{
    Piece white_king = PIECE_MAKE(CHESS_WHITE, PIECE_KING);
    Piece black_queen = PIECE_MAKE(CHESS_BLACK, PIECE_QUEEN);

    TEST_CHECK(PIECE_EMPTY == PIECE_NONE);
    TEST_CHECK(PIECE_TYPE(PIECE_EMPTY) == PIECE_NONE);
    TEST_CHECK(white_king != PIECE_EMPTY);
    TEST_CHECK(black_queen != PIECE_EMPTY);
    TEST_CHECK(white_king != black_queen);
    TEST_EQ_INT(PIECE_TYPE(white_king), PIECE_KING);
    TEST_EQ_INT(PIECE_COLOR(white_king), CHESS_WHITE);
    TEST_EQ_INT(PIECE_TYPE(black_queen), PIECE_QUEEN);
    TEST_EQ_INT(PIECE_COLOR(black_queen), CHESS_BLACK);
    TEST_CHECK(PIECE_IS(white_king, CHESS_WHITE, PIECE_KING));
    TEST_CHECK(!PIECE_IS(white_king, CHESS_BLACK, PIECE_KING));

    for (unsigned color = 0; color < CHESS_COLOR_COUNT; ++color) {
        for (unsigned type = PIECE_PAWN; type <= PIECE_KING; ++type) {
            Piece piece = PIECE_MAKE(color, type);
            TEST_CHECK(piece != PIECE_EMPTY);
            TEST_EQ_INT(PIECE_COLOR(piece), color);
            TEST_EQ_INT(PIECE_TYPE(piece), type);
        }
    }
}

static void test_moves(void)
{
    Move quiet = { .from = SQ_E2, .to = SQ_E4, .promo = PIECE_NONE };
    Move same = { .from = SQ_E2, .to = SQ_E4, .promo = PIECE_NONE };
    Move queen_promo = { .from = SQ_A7, .to = SQ_A8, .promo = PIECE_QUEEN };
    Move knight_promo = { .from = SQ_A7, .to = SQ_A8, .promo = PIECE_KNIGHT };

    TEST_CHECK(move_equal(quiet, same));
    TEST_CHECK(!move_equal(quiet, queen_promo));
    TEST_CHECK(!move_equal(queen_promo, knight_promo));

    MoveList list = {0};
    list.items[list.count++] = quiet;
    list.items[list.count++] = queen_promo;
    list.items[list.count++] = knight_promo;
    TEST_EQ_INT(list.count, 3);
    TEST_CHECK(move_equal(list.items[1], queen_promo));

    TEST_CHECK(CASTLE_WK != CASTLE_WQ);
    TEST_EQ_INT(CASTLE_WK | CASTLE_WQ | CASTLE_BK | CASTLE_BQ, CASTLE_ALL);
}

int main(void)
{
    printf("chess core tests\n");
    TEST_RUN(test_squares);
    TEST_RUN(test_piece_encoding);
    TEST_RUN(test_moves);
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures == 0 ? 0 : 1;
}
