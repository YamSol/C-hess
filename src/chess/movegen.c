#include "movegen.h"

#include <assert.h>

static bool step_square(Square from, int offset, Square *out)
{
    int sq = (int)from + offset;
    if (sq < 0 || sq > 0x77) return false;
    if (((unsigned)sq & 0x88u) != 0u) return false;
    *out = (Square)sq;
    return true;
}

static void move_add(MoveList *list, Square from, Square to, PieceType promo)
{
    assert(list->count < CHESS_MAX_MOVES);
    if (list->count >= CHESS_MAX_MOVES) return;
    list->items[list->count++] = (Move){ .from = from, .to = to, .promo = promo };
}

static bool is_capturable(const Position *pos, Square to, ChessColor us)
{
    Piece target = pos->board[to];
    return target != PIECE_EMPTY && PIECE_COLOR(target) != us && PIECE_TYPE(target) != PIECE_KING;
}

static void add_pawn_move(MoveList *list, Square from, Square to, bool promotion)
{
    if (!promotion) {
        move_add(list, from, to, PIECE_NONE);
        return;
    }
    move_add(list, from, to, PIECE_QUEEN);
    move_add(list, from, to, PIECE_ROOK);
    move_add(list, from, to, PIECE_BISHOP);
    move_add(list, from, to, PIECE_KNIGHT);
}

static void generate_pawn_moves(const Position *pos, Square from, MoveList *list)
{
    ChessColor us = pos->side_to_move;
    ChessColor opponent = (ChessColor)(us ^ 1u);
    int direction = (us == CHESS_WHITE) ? 16 : -16;
    int start_rank = (us == CHESS_WHITE) ? 1 : 6;
    int promo_rank = (us == CHESS_WHITE) ? 7 : 0;
    int from_file = SQUARE_FILE(from);
    int from_rank = SQUARE_RANK(from);

    Square one;
    if (step_square(from, direction, &one) && pos->board[one] == PIECE_EMPTY) {
        add_pawn_move(list, from, one, SQUARE_RANK(one) == promo_rank);
        if (from_rank == start_rank) {
            Square two;
            if (step_square(from, 2 * direction, &two) && pos->board[two] == PIECE_EMPTY) {
                move_add(list, from, two, PIECE_NONE);
            }
        }
    }

    int capture_rank = from_rank + (us == CHESS_WHITE ? 1 : -1);
    if (capture_rank < 0 || capture_rank > 7) return;

    for (int df = -1; df <= 1; df += 2) {
        int file = from_file + df;
        if (file < 0 || file > 7) continue;

        Square to = SQUARE_MAKE(file, capture_rank);
        Piece target = pos->board[to];
        if (target != PIECE_EMPTY) {
            if (PIECE_COLOR(target) != us && PIECE_TYPE(target) != PIECE_KING) {
                add_pawn_move(list, from, to, capture_rank == promo_rank);
            }
        } else if (to == pos->ep) {
            Square captured_square = (Square)((int)to - direction);
            if (SQUARE_IS_VALID(captured_square) &&
                pos->board[captured_square] == PIECE_MAKE(opponent, PIECE_PAWN)) {
                move_add(list, from, to, PIECE_NONE);
            }
        }
    }
}

static void generate_leaper_moves(const Position *pos, Square from, const int *offsets, size_t offset_count, MoveList *list)
{
    ChessColor us = pos->side_to_move;
    for (size_t i = 0; i < offset_count; ++i) {
        Square to;
        if (!step_square(from, offsets[i], &to)) continue;
        Piece target = pos->board[to];
        if (target == PIECE_EMPTY) {
            move_add(list, from, to, PIECE_NONE);
        } else if (is_capturable(pos, to, us)) {
            move_add(list, from, to, PIECE_NONE);
        }
    }
}

static void generate_slider_moves(const Position *pos, Square from, const int *directions, size_t direction_count, MoveList *list)
{
    ChessColor us = pos->side_to_move;
    for (size_t d = 0; d < direction_count; ++d) {
        Square sq = from;
        while (step_square(sq, directions[d], &sq)) {
            Piece target = pos->board[sq];
            if (target == PIECE_EMPTY) {
                move_add(list, from, sq, PIECE_NONE);
                continue;
            }
            if (is_capturable(pos, sq, us)) move_add(list, from, sq, PIECE_NONE);
            break;
        }
    }
}

static void generate_castling_moves(const Position *pos, MoveList *list)
{
    ChessColor us = pos->side_to_move;
    ChessColor them = (ChessColor)(us ^ 1u);
    if (position_in_check(pos, us)) return;

    if (us == CHESS_WHITE) {
        bool king_home = pos->board[SQ_E1] == PIECE_MAKE(CHESS_WHITE, PIECE_KING);
        if (!king_home) return;
        if ((pos->castling & CASTLE_WK) &&
            pos->board[SQ_H1] == PIECE_MAKE(CHESS_WHITE, PIECE_ROOK) &&
            pos->board[SQ_F1] == PIECE_EMPTY && pos->board[SQ_G1] == PIECE_EMPTY &&
            !position_is_square_attacked(pos, SQ_F1, them)) {
            move_add(list, SQ_E1, SQ_G1, PIECE_NONE);
        }
        if ((pos->castling & CASTLE_WQ) &&
            pos->board[SQ_A1] == PIECE_MAKE(CHESS_WHITE, PIECE_ROOK) &&
            pos->board[SQ_B1] == PIECE_EMPTY && pos->board[SQ_C1] == PIECE_EMPTY && pos->board[SQ_D1] == PIECE_EMPTY &&
            !position_is_square_attacked(pos, SQ_D1, them)) {
            move_add(list, SQ_E1, SQ_C1, PIECE_NONE);
        }
    } else {
        bool king_home = pos->board[SQ_E8] == PIECE_MAKE(CHESS_BLACK, PIECE_KING);
        if (!king_home) return;
        if ((pos->castling & CASTLE_BK) &&
            pos->board[SQ_H8] == PIECE_MAKE(CHESS_BLACK, PIECE_ROOK) &&
            pos->board[SQ_F8] == PIECE_EMPTY && pos->board[SQ_G8] == PIECE_EMPTY &&
            !position_is_square_attacked(pos, SQ_F8, them)) {
            move_add(list, SQ_E8, SQ_G8, PIECE_NONE);
        }
        if ((pos->castling & CASTLE_BQ) &&
            pos->board[SQ_A8] == PIECE_MAKE(CHESS_BLACK, PIECE_ROOK) &&
            pos->board[SQ_B8] == PIECE_EMPTY && pos->board[SQ_C8] == PIECE_EMPTY && pos->board[SQ_D8] == PIECE_EMPTY &&
            !position_is_square_attacked(pos, SQ_D8, them)) {
            move_add(list, SQ_E8, SQ_C8, PIECE_NONE);
        }
    }
}

static void generate_pseudo(const Position *pos, MoveList *list)
{
    static const int knight_offsets[8] = { 33, 31, 18, 14, -14, -18, -31, -33 };
    static const int king_offsets[8] = { 15, 16, 17, 1, -1, -15, -16, -17 };
    static const int bishop_directions[4] = { 15, 17, -15, -17 };
    static const int rook_directions[4] = { 1, -1, 16, -16 };

    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            Square sq = SQUARE_MAKE(file, rank);
            Piece piece = pos->board[sq];
            if (piece == PIECE_EMPTY || PIECE_COLOR(piece) != pos->side_to_move) continue;

            switch (PIECE_TYPE(piece)) {
            case PIECE_PAWN:
                generate_pawn_moves(pos, sq, list);
                break;
            case PIECE_KNIGHT:
                generate_leaper_moves(pos, sq, knight_offsets, 8, list);
                break;
            case PIECE_BISHOP:
                generate_slider_moves(pos, sq, bishop_directions, 4, list);
                break;
            case PIECE_ROOK:
                generate_slider_moves(pos, sq, rook_directions, 4, list);
                break;
            case PIECE_QUEEN:
                generate_slider_moves(pos, sq, bishop_directions, 4, list);
                generate_slider_moves(pos, sq, rook_directions, 4, list);
                break;
            case PIECE_KING:
                generate_leaper_moves(pos, sq, king_offsets, 8, list);
                break;
            case PIECE_NONE:
                break;
            }
        }
    }

    generate_castling_moves(pos, list);
}

size_t movegen_legal(const Position *pos, Move *out, size_t cap)
{
    MoveList pseudo = {0};
    generate_pseudo(pos, &pseudo);

    ChessColor us = pos->side_to_move;
    ChessColor them = (ChessColor)(us ^ 1u);
    Square king_square = position_find_king(pos, us);
    if (king_square == SQUARE_NONE) return 0;

    Position work = *pos;
    size_t total = 0;

    for (size_t i = 0; i < pseudo.count; ++i) {
        Move move = pseudo.items[i];
        Piece moving = work.board[move.from];
        PieceType type = PIECE_TYPE(moving);
        Square moved_king = (type == PIECE_KING) ? move.to : king_square;

        Undo undo;
        if (!position_do_move(&work, move, &undo)) continue;
        bool legal = !position_is_square_attacked(&work, moved_king, them);
        position_undo_move(&work, move, &undo);

        if (legal) {
            if (total < cap) out[total] = move;
            ++total;
        }
    }

    return total;
}
