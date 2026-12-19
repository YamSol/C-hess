#include "position.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define START_FEN "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

static uint64_t zob_piece[2][7][128];
static uint64_t zob_castling[16];
static uint64_t zob_ep_file[8];
static uint64_t zob_side;
static uint8_t castle_mask[128];
static bool zobrist_ready;

static uint64_t splitmix64(uint64_t *state)
{
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static void zobrist_init(void)
{
    if (zobrist_ready) return;

    uint64_t seed = 0x43484553535A4F42ULL; /* "CHESSZOB" */
    for (int color = 0; color < 2; ++color) {
        for (int type = 0; type < 7; ++type) {
            for (int sq = 0; sq < 128; ++sq) {
                zob_piece[color][type][sq] = splitmix64(&seed);
            }
        }
    }
    for (int i = 0; i < 16; ++i) zob_castling[i] = splitmix64(&seed);
    for (int file = 0; file < 8; ++file) zob_ep_file[file] = splitmix64(&seed);
    zob_side = splitmix64(&seed);

    for (int sq = 0; sq < 128; ++sq) castle_mask[sq] = (uint8_t)CASTLE_ALL;
    castle_mask[SQ_E1] = (uint8_t)(CASTLE_ALL & ~(CASTLE_WK | CASTLE_WQ));
    castle_mask[SQ_H1] = (uint8_t)(CASTLE_ALL & ~CASTLE_WK);
    castle_mask[SQ_A1] = (uint8_t)(CASTLE_ALL & ~CASTLE_WQ);
    castle_mask[SQ_E8] = (uint8_t)(CASTLE_ALL & ~(CASTLE_BK | CASTLE_BQ));
    castle_mask[SQ_H8] = (uint8_t)(CASTLE_ALL & ~CASTLE_BK);
    castle_mask[SQ_A8] = (uint8_t)(CASTLE_ALL & ~CASTLE_BQ);

    zobrist_ready = true;
}

static bool piece_from_char(char c, Piece *out)
{
    ChessColor color;
    char lower;

    if (c >= 'A' && c <= 'Z') {
        color = CHESS_WHITE;
        lower = (char)(c - 'A' + 'a');
    } else if (c >= 'a' && c <= 'z') {
        color = CHESS_BLACK;
        lower = c;
    } else {
        return false;
    }

    PieceType type;
    switch (lower) {
    case 'p': type = PIECE_PAWN; break;
    case 'n': type = PIECE_KNIGHT; break;
    case 'b': type = PIECE_BISHOP; break;
    case 'r': type = PIECE_ROOK; break;
    case 'q': type = PIECE_QUEEN; break;
    case 'k': type = PIECE_KING; break;
    default: return false;
    }

    *out = PIECE_MAKE(color, type);
    return true;
}

static char piece_to_char(Piece piece)
{
    static const char letters[7] = { ' ', 'p', 'n', 'b', 'r', 'q', 'k' };
    char c = letters[PIECE_TYPE(piece)];
    if (PIECE_COLOR(piece) == CHESS_WHITE) c = (char)(c - 'a' + 'A');
    return c;
}

static const char *skip_spaces(const char *p)
{
    while (*p == ' ' || *p == '\t') ++p;
    return p;
}

static bool parse_uint(const char **cursor, unsigned max_value, unsigned *out)
{
    const char *p = *cursor;
    if (*p < '0' || *p > '9') return false;

    unsigned value = 0;
    while (*p >= '0' && *p <= '9') {
        unsigned digit = (unsigned)(*p - '0');
        if (value > (max_value - digit) / 10u) return false;
        value = value * 10u + digit;
        ++p;
    }

    *cursor = p;
    *out = value;
    return true;
}

static bool fen_append_char(char *out, size_t cap, size_t *used, char c)
{
    if (*used + 1 >= cap) return false;
    out[(*used)++] = c;
    out[*used] = '\0';
    return true;
}

static bool fen_append_str(char *out, size_t cap, size_t *used, const char *s)
{
    size_t len = strlen(s);
    if (*used + len >= cap) return false;
    memcpy(out + *used, s, len);
    *used += len;
    out[*used] = '\0';
    return true;
}

void position_start(Position *pos)
{
    bool ok = position_from_fen(pos, START_FEN);
    assert(ok);
    (void)ok;
}

bool position_from_fen(Position *pos, const char *fen)
{
    if (!pos || !fen) return false;

    Position tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.ep = SQUARE_NONE;
    tmp.fullmove_number = 1;

    const char *p = skip_spaces(fen);
    int rank = 7;
    int file = 0;
    int kings[2] = { 0, 0 };

    while (*p != '\0' && *p != ' ') {
        char c = *p++;
        if (c == '/') {
            if (file != 8 || rank == 0) return false;
            --rank;
            file = 0;
            continue;
        }
        if (c >= '1' && c <= '8') {
            file += c - '0';
            if (file > 8) return false;
            continue;
        }

        Piece piece;
        if (!piece_from_char(c, &piece)) return false;
        if (file >= 8) return false;

        PieceType type = PIECE_TYPE(piece);
        if (type == PIECE_PAWN && (rank == 0 || rank == 7)) return false;
        if (type == PIECE_KING) ++kings[PIECE_COLOR(piece)];

        tmp.board[SQUARE_MAKE(file, rank)] = piece;
        ++file;
    }
    if (rank != 0 || file != 8) return false;
    if (kings[CHESS_WHITE] != 1 || kings[CHESS_BLACK] != 1) return false;

    /* Side to move. */
    p = skip_spaces(p);
    if (*p == 'w') {
        tmp.side_to_move = CHESS_WHITE;
    } else if (*p == 'b') {
        tmp.side_to_move = CHESS_BLACK;
    } else {
        return false;
    }
    ++p;
    if (*p != '\0' && *p != ' ' && *p != '\t') return false;

    /* Castling availability. */
    p = skip_spaces(p);
    if (*p == '-') {
        tmp.castling = CASTLE_NONE;
        ++p;
    } else {
        uint8_t rights = 0;
        bool any = false;
        while (*p != '\0' && *p != ' ' && *p != '\t') {
            uint8_t bit;
            switch (*p) {
            case 'K': bit = CASTLE_WK; break;
            case 'Q': bit = CASTLE_WQ; break;
            case 'k': bit = CASTLE_BK; break;
            case 'q': bit = CASTLE_BQ; break;
            default: return false;
            }
            if (rights & bit) return false;
            rights = (uint8_t)(rights | bit);
            any = true;
            ++p;
        }
        if (!any) return false;
        tmp.castling = rights;
    }
    if (*p != '\0' && *p != ' ' && *p != '\t') return false;

    bool rights_consistent =
        (!(tmp.castling & CASTLE_WK) || (tmp.board[SQ_E1] == PIECE_MAKE(CHESS_WHITE, PIECE_KING) && tmp.board[SQ_H1] == PIECE_MAKE(CHESS_WHITE, PIECE_ROOK))) &&
        (!(tmp.castling & CASTLE_WQ) || (tmp.board[SQ_E1] == PIECE_MAKE(CHESS_WHITE, PIECE_KING) && tmp.board[SQ_A1] == PIECE_MAKE(CHESS_WHITE, PIECE_ROOK))) &&
        (!(tmp.castling & CASTLE_BK) || (tmp.board[SQ_E8] == PIECE_MAKE(CHESS_BLACK, PIECE_KING) && tmp.board[SQ_H8] == PIECE_MAKE(CHESS_BLACK, PIECE_ROOK))) &&
        (!(tmp.castling & CASTLE_BQ) || (tmp.board[SQ_E8] == PIECE_MAKE(CHESS_BLACK, PIECE_KING) && tmp.board[SQ_A8] == PIECE_MAKE(CHESS_BLACK, PIECE_ROOK)));
    if (!rights_consistent) return false;

    /* En passant target square. */
    p = skip_spaces(p);
    if (*p == '-') {
        tmp.ep = SQUARE_NONE;
        ++p;
    } else {
        if (p[0] < 'a' || p[0] > 'h' || (p[1] != '3' && p[1] != '6')) return false;
        int ep_file = p[0] - 'a';
        int ep_rank = p[1] - '1';
        int expected_rank = (tmp.side_to_move == CHESS_WHITE) ? 5 : 2;
        if (ep_rank != expected_rank) return false;

        Square ep = SQUARE_MAKE(ep_file, ep_rank);
        if (tmp.board[ep] != PIECE_EMPTY) return false;

        int behind = (tmp.side_to_move == CHESS_WHITE) ? (int)ep - 16 : (int)ep + 16;
        ChessColor pawn_color = (tmp.side_to_move == CHESS_WHITE) ? CHESS_BLACK : CHESS_WHITE;
        if (behind < 0 || behind > 0x77 || !SQUARE_IS_VALID((Square)behind)) return false;
        if (tmp.board[behind] != PIECE_MAKE(pawn_color, PIECE_PAWN)) return false;
        tmp.ep = ep;
        p += 2;
    }
    if (*p != '\0' && *p != ' ' && *p != '\t') return false;

    /* Clocks are optional; default to 0 and 1. */
    p = skip_spaces(p);
    if (*p != '\0') {
        unsigned halfmove = 0;
        if (!parse_uint(&p, 65535u, &halfmove)) return false;
        tmp.halfmove_clock = (uint16_t)halfmove;

        p = skip_spaces(p);
        if (*p != '\0') {
            unsigned fullmove = 0;
            if (!parse_uint(&p, 65535u, &fullmove) || fullmove == 0) return false;
            tmp.fullmove_number = (uint16_t)fullmove;
            p = skip_spaces(p);
        }
        if (*p != '\0') return false;
    }

    tmp.hash = position_compute_hash(&tmp);
    *pos = tmp;
    return true;
}

bool position_to_fen(const Position *pos, char *out, size_t cap)
{
    if (!pos || !out || cap == 0) return false;

    size_t used = 0;
    out[0] = '\0';

    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            Piece piece = pos->board[SQUARE_MAKE(file, rank)];
            if (piece == PIECE_EMPTY) {
                ++empty;
                continue;
            }
            if (empty > 0) {
                char digit = (char)('0' + empty);
                if (!fen_append_char(out, cap, &used, digit)) return false;
                empty = 0;
            }
            if (!fen_append_char(out, cap, &used, piece_to_char(piece))) return false;
        }
        if (empty > 0) {
            char digit = (char)('0' + empty);
            if (!fen_append_char(out, cap, &used, digit)) return false;
        }
        if (rank > 0 && !fen_append_char(out, cap, &used, '/')) return false;
    }

    if (!fen_append_char(out, cap, &used, ' ')) return false;
    if (!fen_append_char(out, cap, &used, pos->side_to_move == CHESS_WHITE ? 'w' : 'b')) return false;
    if (!fen_append_char(out, cap, &used, ' ')) return false;

    if (pos->castling == CASTLE_NONE) {
        if (!fen_append_char(out, cap, &used, '-')) return false;
    } else {
        if ((pos->castling & CASTLE_WK) && !fen_append_char(out, cap, &used, 'K')) return false;
        if ((pos->castling & CASTLE_WQ) && !fen_append_char(out, cap, &used, 'Q')) return false;
        if ((pos->castling & CASTLE_BK) && !fen_append_char(out, cap, &used, 'k')) return false;
        if ((pos->castling & CASTLE_BQ) && !fen_append_char(out, cap, &used, 'q')) return false;
    }

    if (!fen_append_char(out, cap, &used, ' ')) return false;
    if (SQUARE_IS_VALID(pos->ep)) {
        if (!fen_append_char(out, cap, &used, (char)('a' + SQUARE_FILE(pos->ep)))) return false;
        if (!fen_append_char(out, cap, &used, (char)('1' + SQUARE_RANK(pos->ep)))) return false;
    } else {
        if (!fen_append_char(out, cap, &used, '-')) return false;
    }

    char clocks[24];
    int n = snprintf(clocks, sizeof(clocks), " %u %u",
                     (unsigned)pos->halfmove_clock, (unsigned)pos->fullmove_number);
    if (n < 0 || (size_t)n >= sizeof(clocks)) return false;
    return fen_append_str(out, cap, &used, clocks);
}

uint64_t position_compute_hash(const Position *pos)
{
    zobrist_init();

    uint64_t hash = 0;
    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            Square sq = SQUARE_MAKE(file, rank);
            Piece piece = pos->board[sq];
            if (piece != PIECE_EMPTY) {
                hash ^= zob_piece[PIECE_COLOR(piece)][PIECE_TYPE(piece)][sq];
            }
        }
    }

    hash ^= zob_castling[pos->castling & 0x0Fu];
    if (SQUARE_IS_VALID(pos->ep)) hash ^= zob_ep_file[SQUARE_FILE(pos->ep)];
    if (pos->side_to_move == CHESS_BLACK) hash ^= zob_side;
    return hash;
}

void position_recompute_hash(Position *pos)
{
    pos->hash = position_compute_hash(pos);
}

Square position_find_king(const Position *pos, ChessColor color)
{
    Piece king = PIECE_MAKE(color, PIECE_KING);
    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            Square sq = SQUARE_MAKE(file, rank);
            if (pos->board[sq] == king) return sq;
        }
    }
    return SQUARE_NONE;
}

bool position_is_square_attacked(const Position *pos, Square sq, ChessColor by_color)
{
    if (!SQUARE_IS_VALID(sq)) return false;

    int target_file = SQUARE_FILE(sq);
    int target_rank = SQUARE_RANK(sq);

    /* Pawns. A white pawn attacks from one rank below the target. */
    int pawn_rank = target_rank + (by_color == CHESS_WHITE ? -1 : 1);
    if (pawn_rank >= 0 && pawn_rank <= 7) {
        Piece pawn = PIECE_MAKE(by_color, PIECE_PAWN);
        for (int df = -1; df <= 1; df += 2) {
            int file = target_file + df;
            if (file >= 0 && file <= 7 && pos->board[SQUARE_MAKE(file, pawn_rank)] == pawn) {
                return true;
            }
        }
    }

    /* Knights. */
    static const int knight_offsets[8] = { 33, 31, 18, 14, -14, -18, -31, -33 };
    Piece knight = PIECE_MAKE(by_color, PIECE_KNIGHT);
    for (size_t i = 0; i < 8; ++i) {
        int s = (int)sq + knight_offsets[i];
        if (s >= 0 && s <= 0x77 && ((unsigned)s & 0x88u) == 0u && pos->board[s] == knight) {
            return true;
        }
    }

    /* Adjacent kings. */
    static const int king_offsets[8] = { 15, 16, 17, 1, -1, -15, -16, -17 };
    Piece king = PIECE_MAKE(by_color, PIECE_KING);
    for (size_t i = 0; i < 8; ++i) {
        int s = (int)sq + king_offsets[i];
        if (s >= 0 && s <= 0x77 && ((unsigned)s & 0x88u) == 0u && pos->board[s] == king) {
            return true;
        }
    }

    /* Sliding pieces: rooks/queens on orthogonal rays. */
    static const int rook_dirs[4] = { 1, -1, 16, -16 };
    Piece rook = PIECE_MAKE(by_color, PIECE_ROOK);
    Piece queen = PIECE_MAKE(by_color, PIECE_QUEEN);
    for (size_t d = 0; d < 4; ++d) {
        int s = (int)sq;
        for (;;) {
            s += rook_dirs[d];
            if (s < 0 || s > 0x77 || ((unsigned)s & 0x88u) != 0u) break;
            Piece piece = pos->board[s];
            if (piece == PIECE_EMPTY) continue;
            if (piece == rook || piece == queen) return true;
            break;
        }
    }

    /* Sliding pieces: bishops/queens on diagonal rays. */
    static const int bishop_dirs[4] = { 15, 17, -15, -17 };
    Piece bishop = PIECE_MAKE(by_color, PIECE_BISHOP);
    for (size_t d = 0; d < 4; ++d) {
        int s = (int)sq;
        for (;;) {
            s += bishop_dirs[d];
            if (s < 0 || s > 0x77 || ((unsigned)s & 0x88u) != 0u) break;
            Piece piece = pos->board[s];
            if (piece == PIECE_EMPTY) continue;
            if (piece == bishop || piece == queen) return true;
            break;
        }
    }

    return false;
}

bool position_in_check(const Position *pos, ChessColor color)
{
    Square king = position_find_king(pos, color);
    if (king == SQUARE_NONE) return false;
    return position_is_square_attacked(pos, king, (ChessColor)(color ^ 1u));
}

bool position_do_move(Position *pos, Move move, Undo *undo)
{
    zobrist_init();

    if (!SQUARE_IS_VALID(move.from) || !SQUARE_IS_VALID(move.to) || move.from == move.to) return false;

    Piece moving = pos->board[move.from];
    if (moving == PIECE_EMPTY) return false;

    ChessColor mover = pos->side_to_move;
    ChessColor opponent = (ChessColor)(mover ^ 1u);
    PieceType type = PIECE_TYPE(moving);
    if (PIECE_COLOR(moving) != mover || type == PIECE_NONE) return false;

    if (move.promo != PIECE_NONE) {
        if (type != PIECE_PAWN) return false;
        if (move.promo < PIECE_KNIGHT || move.promo > PIECE_QUEEN) return false;
    }

    bool is_ep = type == PIECE_PAWN && SQUARE_FILE(move.from) != SQUARE_FILE(move.to) &&
                 move.to == pos->ep && pos->board[move.to] == PIECE_EMPTY;

    Square captured_square = SQUARE_NONE;
    Piece captured = PIECE_EMPTY;

    if (is_ep) {
        int cap = (mover == CHESS_WHITE) ? (int)move.to - 16 : (int)move.to + 16;
        if (cap < 0 || cap > 0x77 || !SQUARE_IS_VALID((Square)cap)) return false;
        captured_square = (Square)cap;
        captured = pos->board[captured_square];
        if (captured != PIECE_MAKE(opponent, PIECE_PAWN)) return false;
    } else if (pos->board[move.to] != PIECE_EMPTY) {
        captured_square = move.to;
        captured = pos->board[move.to];
        if (PIECE_COLOR(captured) == mover || PIECE_TYPE(captured) == PIECE_KING) return false;
    }

    Undo saved;
    saved.hash = pos->hash;
    saved.ep = pos->ep;
    saved.halfmove_clock = pos->halfmove_clock;
    saved.fullmove_number = pos->fullmove_number;
    saved.castling = pos->castling;
    saved.side_to_move = mover;
    saved.captured = captured;
    saved.captured_square = captured_square;

    uint64_t hash = pos->hash;
    hash ^= zob_piece[mover][type][move.from];
    hash ^= zob_castling[pos->castling & 0x0Fu];
    if (SQUARE_IS_VALID(pos->ep)) hash ^= zob_ep_file[SQUARE_FILE(pos->ep)];
    hash ^= zob_side;

    if (captured != PIECE_EMPTY) {
        hash ^= zob_piece[PIECE_COLOR(captured)][PIECE_TYPE(captured)][captured_square];
        pos->board[captured_square] = PIECE_EMPTY;
    }

    Piece placed = moving;
    if (move.promo != PIECE_NONE) placed = PIECE_MAKE(mover, move.promo);
    pos->board[move.from] = PIECE_EMPTY;
    pos->board[move.to] = placed;
    hash ^= zob_piece[mover][PIECE_TYPE(placed)][move.to];

    int castle_delta = (int)SQUARE_FILE(move.to) - (int)SQUARE_FILE(move.from);
    if (type == PIECE_KING && (castle_delta == 2 || castle_delta == -2)) {
        Square rook_from = (Square)(castle_delta > 0 ? (int)move.to + 1 : (int)move.to - 2);
        Square rook_to = (Square)(castle_delta > 0 ? (int)move.to - 1 : (int)move.to + 1);
        Piece rook = pos->board[rook_from];
        if (rook == PIECE_MAKE(mover, PIECE_ROOK)) {
            pos->board[rook_from] = PIECE_EMPTY;
            pos->board[rook_to] = rook;
            hash ^= zob_piece[mover][PIECE_ROOK][rook_from];
            hash ^= zob_piece[mover][PIECE_ROOK][rook_to];
        }
    }

    pos->castling = (uint8_t)(pos->castling & castle_mask[move.from] & castle_mask[move.to]);

    if (type == PIECE_PAWN || captured != PIECE_EMPTY) {
        pos->halfmove_clock = 0;
    } else if (pos->halfmove_clock < UINT16_MAX) {
        ++pos->halfmove_clock;
    }

    if (mover == CHESS_BLACK && pos->fullmove_number < UINT16_MAX) ++pos->fullmove_number;

    pos->ep = SQUARE_NONE;
    if (type == PIECE_PAWN && (int)move.to - (int)move.from == (mover == CHESS_WHITE ? 32 : -32)) {
        Square mid = (Square)(((int)move.from + (int)move.to) / 2);
        int mid_file = SQUARE_FILE(mid);
        int to_rank = SQUARE_RANK(move.to);
        Piece enemy_pawn = PIECE_MAKE(opponent, PIECE_PAWN);
        for (int df = -1; df <= 1; df += 2) {
            int file = mid_file + df;
            if (file >= 0 && file <= 7 && pos->board[SQUARE_MAKE(file, to_rank)] == enemy_pawn) {
                pos->ep = mid;
                break;
            }
        }
    }

    pos->side_to_move = opponent;

    hash ^= zob_castling[pos->castling & 0x0Fu];
    if (SQUARE_IS_VALID(pos->ep)) hash ^= zob_ep_file[SQUARE_FILE(pos->ep)];
    pos->hash = hash;

    if (undo) *undo = saved;
    return true;
}

void position_undo_move(Position *pos, Move move, const Undo *undo)
{
    ChessColor mover = undo->side_to_move;
    Piece placed = pos->board[move.to];
    PieceType placed_type = PIECE_TYPE(placed);

    Piece original = placed;
    if (move.promo != PIECE_NONE) original = PIECE_MAKE(mover, PIECE_PAWN);

    pos->board[move.to] = PIECE_EMPTY;
    pos->board[move.from] = original;

    int castle_delta = (int)SQUARE_FILE(move.to) - (int)SQUARE_FILE(move.from);
    if (placed_type == PIECE_KING && (castle_delta == 2 || castle_delta == -2)) {
        Square rook_from = (Square)(castle_delta > 0 ? (int)move.to + 1 : (int)move.to - 2);
        Square rook_to = (Square)(castle_delta > 0 ? (int)move.to - 1 : (int)move.to + 1);
        Piece rook = pos->board[rook_to];
        pos->board[rook_to] = PIECE_EMPTY;
        pos->board[rook_from] = rook;
    }

    if (undo->captured != PIECE_EMPTY && SQUARE_IS_VALID(undo->captured_square)) {
        pos->board[undo->captured_square] = undo->captured;
    }

    pos->hash = undo->hash;
    pos->ep = undo->ep;
    pos->halfmove_clock = undo->halfmove_clock;
    pos->fullmove_number = undo->fullmove_number;
    pos->castling = undo->castling;
    pos->side_to_move = undo->side_to_move;
}
