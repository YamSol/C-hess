#ifndef CHESS_SAN_H
#define CHESS_SAN_H

#include "position.h"

/*
 * Formats a legal move in Standard Algebraic Notation, including check/mate
 * suffixes. Returns false if the output buffer is too small.
 */
bool san_format(const Position *pos, Move move, char *out, size_t cap);

#endif /* CHESS_SAN_H */
