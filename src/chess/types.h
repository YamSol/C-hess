#ifndef CHESS_TYPES_H
#define CHESS_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Fixed capacities. All core buffers are caller-owned.
 * A legal position has at most 218 legal moves; 512 leaves room for the
 * pseudo-legal list used during filtering.
 */
#define CHESS_MAX_MOVES 512
#define CHESS_MAX_PLIES 2048
#define CHESS_FEN_CAP 128

/*
 * 0x88 squares: sq = rank * 16 + file, where a1 = 0, h1 = 7, a8 = 0x70, h8 = 0x77.
 * A square is on the board exactly when (sq & 0x88) == 0.
 */
typedef uint8_t Square;
#define SQUARE_NONE ((Square)0x88)
#define SQUARE_MAKE(file, rank) ((Square)(((rank) << 4) | (file)))
#define SQUARE_FILE(sq) ((int)((sq) & 7u))
#define SQUARE_RANK(sq) ((int)((sq) >> 4))
#define SQUARE_IS_VALID(sq) (((sq) & 0x88u) == 0u)

enum {
    SQ_A1 = 0x00, SQ_B1 = 0x01, SQ_C1 = 0x02, SQ_D1 = 0x03,
    SQ_E1 = 0x04, SQ_F1 = 0x05, SQ_G1 = 0x06, SQ_H1 = 0x07,
    SQ_A2 = 0x10, SQ_B2 = 0x11, SQ_C2 = 0x12, SQ_D2 = 0x13,
    SQ_E2 = 0x14, SQ_F2 = 0x15, SQ_G2 = 0x16, SQ_H2 = 0x17,
    SQ_A3 = 0x20, SQ_B3 = 0x21, SQ_C3 = 0x22, SQ_D3 = 0x23,
    SQ_E3 = 0x24, SQ_F3 = 0x25, SQ_G3 = 0x26, SQ_H3 = 0x27,
    SQ_A4 = 0x30, SQ_B4 = 0x31, SQ_C4 = 0x32, SQ_D4 = 0x33,
    SQ_E4 = 0x34, SQ_F4 = 0x35, SQ_G4 = 0x36, SQ_H4 = 0x37,
    SQ_A5 = 0x40, SQ_B5 = 0x41, SQ_C5 = 0x42, SQ_D5 = 0x43,
    SQ_E5 = 0x44, SQ_F5 = 0x45, SQ_G5 = 0x46, SQ_H5 = 0x47,
    SQ_A6 = 0x50, SQ_B6 = 0x51, SQ_C6 = 0x52, SQ_D6 = 0x53,
    SQ_E6 = 0x54, SQ_F6 = 0x55, SQ_G6 = 0x56, SQ_H6 = 0x57,
    SQ_A7 = 0x60, SQ_B7 = 0x61, SQ_C7 = 0x62, SQ_D7 = 0x63,
    SQ_E7 = 0x64, SQ_F7 = 0x65, SQ_G7 = 0x66, SQ_H7 = 0x67,
    SQ_A8 = 0x70, SQ_B8 = 0x71, SQ_C8 = 0x72, SQ_D8 = 0x73,
    SQ_E8 = 0x74, SQ_F8 = 0x75, SQ_G8 = 0x76, SQ_H8 = 0x77
};

/* A color is one bit in the piece encoding. */
typedef uint8_t ChessColor;
#define CHESS_WHITE ((ChessColor)0u)
#define CHESS_BLACK ((ChessColor)1u)
#define CHESS_COLOR_COUNT 2

typedef enum {
    PIECE_NONE = 0,
    PIECE_PAWN = 1,
    PIECE_KNIGHT = 2,
    PIECE_BISHOP = 3,
    PIECE_ROOK = 4,
    PIECE_QUEEN = 5,
    PIECE_KING = 6
} PieceType;

/* 0 is empty; otherwise (color << 3) | type. */
typedef uint8_t Piece;
#define PIECE_EMPTY ((Piece)0u)
#define PIECE_MAKE(color, type) ((Piece)((((unsigned)(color)) << 3) | ((unsigned)(type) & 7u)))
#define PIECE_TYPE(piece) ((PieceType)((piece) & 7u))
#define PIECE_COLOR(piece) ((ChessColor)(((piece) >> 3) & 1u))
#define PIECE_IS(piece, color, type) ((piece) == PIECE_MAKE((color), (type)))

enum {
    CASTLE_NONE = 0,
    CASTLE_WK = 1 << 0,
    CASTLE_WQ = 1 << 1,
    CASTLE_BK = 1 << 2,
    CASTLE_BQ = 1 << 3,
    CASTLE_ALL = CASTLE_WK | CASTLE_WQ | CASTLE_BK | CASTLE_BQ
};

/*
 * A move carries only its destination data. Capture, en passant, castling and
 * double push are derived from the position when the move is applied.
 * promo is PIECE_NONE unless a pawn reaches the last rank.
 */
typedef struct {
    Square from;
    Square to;
    PieceType promo;
} Move;

typedef struct {
    Move items[CHESS_MAX_MOVES];
    size_t count;
} MoveList;

static inline bool move_equal(Move a, Move b)
{
    return a.from == b.from && a.to == b.to && a.promo == b.promo;
}

typedef struct {
    Piece board[128];
    uint64_t hash;
    uint16_t halfmove_clock;
    uint16_t fullmove_number;
    Square ep;
    ChessColor side_to_move;
    uint8_t castling;
} Position;

#endif /* CHESS_TYPES_H */
