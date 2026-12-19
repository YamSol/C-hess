#include "test.h"

#include <string.h>

#include "chess/chess.h"

typedef struct {
    const char *name;
    const char *fen;
    int max_depth;
    uint64_t expected[5];
} PerftCase;

static const PerftCase PERFT_CASES[] = {
    {
        "startpos",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        5,
        { 20, 400, 8902, 197281, 4865609 },
    },
    {
        "kiwipete",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        4,
        { 48, 2039, 97862, 4085603, 0 },
    },
    {
        "position 3",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        5,
        { 14, 191, 2812, 43238, 674624 },
    },
    {
        "position 4",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        4,
        { 6, 264, 9467, 422333, 0 },
    },
    {
        "position 5",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        4,
        { 44, 1486, 62379, 2103487, 0 },
    },
    {
        "position 6",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        4,
        { 46, 2079, 89890, 3894594, 0 },
    },
};

static uint64_t perft(Position *pos, int depth)
{
    if (depth == 0) return 1;

    MoveList moves = {0};
    size_t count = movegen_legal(pos, moves.items, CHESS_MAX_MOVES);
    if (depth == 1) return (uint64_t)count;

    uint64_t nodes = 0;
    for (size_t i = 0; i < count; ++i) {
        Undo undo;
        if (!position_do_move(pos, moves.items[i], &undo)) {
            fprintf(stderr, "  perft: generated move rejected at depth %d\n", depth);
            return nodes;
        }
        nodes += perft(pos, depth - 1);
        position_undo_move(pos, moves.items[i], &undo);
    }
    return nodes;
}

void test_perft(void)
{
    size_t case_count = sizeof(PERFT_CASES) / sizeof(PERFT_CASES[0]);

    for (size_t c = 0; c < case_count; ++c) {
        const PerftCase *tc = &PERFT_CASES[c];
        for (int depth = 1; depth <= tc->max_depth; ++depth) {
            Position pos;
            TEST_CHECK(position_from_fen(&pos, tc->fen));
            uint64_t nodes = perft(&pos, depth);
            if (nodes != tc->expected[depth - 1]) {
                fprintf(stderr, "  perft %s depth %d: got %llu, expected %llu\n",
                        tc->name, depth, (unsigned long long)nodes,
                        (unsigned long long)tc->expected[depth - 1]);
            }
            TEST_EQ_INT(nodes, tc->expected[depth - 1]);
        }
    }
}

static void walk_make_unmake(Position *pos, int depth)
{
    Position before = *pos;

    MoveList moves = {0};
    size_t count = movegen_legal(pos, moves.items, CHESS_MAX_MOVES);

    for (size_t i = 0; i < count; ++i) {
        Undo undo;
        TEST_CHECK(position_do_move(pos, moves.items[i], &undo));
        TEST_CHECK(pos->hash == position_compute_hash(pos));

        if (depth > 1) walk_make_unmake(pos, depth - 1);

        position_undo_move(pos, moves.items[i], &undo);
        TEST_CHECK(memcmp(pos, &before, sizeof(before)) == 0);
    }
}

void test_make_unmake(void)
{
    static const char *const fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
    };

    for (size_t i = 0; i < sizeof(fens) / sizeof(fens[0]); ++i) {
        Position pos;
        TEST_CHECK(position_from_fen(&pos, fens[i]));
        walk_make_unmake(&pos, 2);
    }
}
