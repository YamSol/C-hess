#ifndef CHESS_MOVEGEN_H
#define CHESS_MOVEGEN_H

#include "position.h"

/*
 * Writes legal moves to out (up to cap of them) and returns the total number
 * of legal moves in the position. Pass an array of CHESS_MAX_MOVES to be sure
 * nothing is dropped (the legal maximum is 218; CHESS_MAX_MOVES is 512).
 */
size_t movegen_legal(const Position *pos, Move *out, size_t cap);

#endif /* CHESS_MOVEGEN_H */
