#ifndef CHESS_POSITION_H
#define CHESS_POSITION_H

#include "types.h"

/*
 * Everything position_do_move may change. Restoring these fields plus moving
 * the pieces back is enough to make position_undo_move exact.
 */
typedef struct {
    uint64_t hash;
    Square ep;
    uint16_t halfmove_clock;
    uint16_t fullmove_number;
    uint8_t castling;
    ChessColor side_to_move;
    Piece captured;
    Square captured_square;
} Undo;

void position_start(Position *pos);
bool position_from_fen(Position *pos, const char *fen);
bool position_to_fen(const Position *pos, char *out, size_t cap);

uint64_t position_compute_hash(const Position *pos);
void position_recompute_hash(Position *pos);

Square position_find_king(const Position *pos, ChessColor color);
bool position_is_square_attacked(const Position *pos, Square sq, ChessColor by_color);
bool position_in_check(const Position *pos, ChessColor color);

/*
 * position_do_move expects a generated move: a piece of the side to move on
 * from, and either an empty or enemy-occupied destination. It returns false
 * and leaves the position untouched if those preconditions fail.
 */
bool position_do_move(Position *pos, Move move, Undo *undo);
void position_undo_move(Position *pos, Move move, const Undo *undo);

#endif /* CHESS_POSITION_H */
