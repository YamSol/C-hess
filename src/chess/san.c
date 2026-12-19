#include "san.h"

#include <stdio.h>
#include <string.h>

#include "movegen.h"

typedef struct {
    char data[32];
    size_t length;
    bool overflow;
} SanBuffer;

static void san_put(SanBuffer *buffer, char c)
{
    if (buffer->length + 1 >= sizeof(buffer->data)) {
        buffer->overflow = true;
        return;
    }
    buffer->data[buffer->length++] = c;
}

static char piece_letter(PieceType type)
{
    static const char letters[7] = { '\0', 'P', 'N', 'B', 'R', 'Q', 'K' };
    if (type < PIECE_PAWN || type > PIECE_KING) return '\0';
    return letters[type];
}

bool san_format(const Position *pos, Move move, char *out, size_t cap)
{
    if (!pos || !out || cap == 0) return false;
    if (!SQUARE_IS_VALID(move.from) || !SQUARE_IS_VALID(move.to)) return false;

    Piece moving = pos->board[move.from];
    if (moving == PIECE_EMPTY) return false;

    ChessColor us = pos->side_to_move;
    PieceType type = PIECE_TYPE(moving);
    int from_file = SQUARE_FILE(move.from);
    int from_rank = SQUARE_RANK(move.from);
    int to_file = SQUARE_FILE(move.to);
    int to_rank = SQUARE_RANK(move.to);

    bool is_castle = type == PIECE_KING && to_file - from_file == 2;
    bool is_castle_queenside = type == PIECE_KING && to_file - from_file == -2;
    bool is_ep = type == PIECE_PAWN && to_file != from_file && move.to == pos->ep && pos->board[move.to] == PIECE_EMPTY;
    bool is_capture = pos->board[move.to] != PIECE_EMPTY || is_ep;

    SanBuffer buffer = {0};

    if (is_castle || is_castle_queenside) {
        san_put(&buffer, 'O');
        san_put(&buffer, '-');
        san_put(&buffer, 'O');
        if (is_castle_queenside) {
            san_put(&buffer, '-');
            san_put(&buffer, 'O');
        }
    } else {
        if (type == PIECE_PAWN) {
            if (is_capture) {
                san_put(&buffer, (char)('a' + from_file));
                san_put(&buffer, 'x');
            }
        } else {
            san_put(&buffer, piece_letter(type));

            Move legal[CHESS_MAX_MOVES];
            size_t count = movegen_legal(pos, legal, CHESS_MAX_MOVES);
            bool ambiguous = false;
            bool same_file = false;
            bool same_rank = false;

            for (size_t i = 0; i < count; ++i) {
                Move other = legal[i];
                if (other.from == move.from || other.to != move.to) continue;
                Piece other_piece = pos->board[other.from];
                if (other_piece == PIECE_EMPTY || PIECE_COLOR(other_piece) != us || PIECE_TYPE(other_piece) != type) continue;
                ambiguous = true;
                if (SQUARE_FILE(other.from) == from_file) same_file = true;
                if (SQUARE_RANK(other.from) == from_rank) same_rank = true;
            }

            if (ambiguous) {
                if (!same_file) {
                    san_put(&buffer, (char)('a' + from_file));
                } else if (!same_rank) {
                    san_put(&buffer, (char)('1' + from_rank));
                } else {
                    san_put(&buffer, (char)('a' + from_file));
                    san_put(&buffer, (char)('1' + from_rank));
                }
            }

            if (is_capture) san_put(&buffer, 'x');
        }

        san_put(&buffer, (char)('a' + to_file));
        san_put(&buffer, (char)('1' + to_rank));

        if (type == PIECE_PAWN && move.promo != PIECE_NONE) {
            char promo = piece_letter(move.promo);
            if (promo != '\0') {
                san_put(&buffer, '=');
                san_put(&buffer, promo);
            }
        }
    }

    Position next = *pos;
    Undo undo;
    if (position_do_move(&next, move, &undo)) {
        ChessColor opponent = (ChessColor)(us ^ 1u);
        if (position_in_check(&next, opponent)) {
            Move replies[CHESS_MAX_MOVES];
            size_t reply_count = movegen_legal(&next, replies, CHESS_MAX_MOVES);
            san_put(&buffer, reply_count == 0 ? '#' : '+');
        }
    }

    if (buffer.overflow || buffer.length + 1 > cap) return false;
    memcpy(out, buffer.data, buffer.length);
    out[buffer.length] = '\0';
    return true;
}
