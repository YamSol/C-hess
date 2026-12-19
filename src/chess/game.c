#include "game.h"

#include <string.h>

#include "movegen.h"
#include "san.h"

static bool has_legal_en_passant(const Position *pos)
{
    if (!SQUARE_IS_VALID(pos->ep)) return false;

    Move moves[CHESS_MAX_MOVES];
    size_t count = movegen_legal(pos, moves, CHESS_MAX_MOVES);
    for (size_t i = 0; i < count; ++i) {
        Move move = moves[i];
        if (SQUARE_FILE(move.from) == SQUARE_FILE(move.to)) continue;
        if (move.to != pos->ep) continue;
        Piece moving = pos->board[move.from];
        if (PIECE_TYPE(moving) == PIECE_PAWN) return true;
    }
    return false;
}

uint64_t game_repetition_key(const Position *pos)
{
    uint64_t key = position_compute_hash(pos);
    if (!SQUARE_IS_VALID(pos->ep) || has_legal_en_passant(pos)) return key;

    /* An en passant square nobody can legally use does not change the position. */
    Position without_ep = *pos;
    without_ep.ep = SQUARE_NONE;
    return position_compute_hash(&without_ep);
}

static int repetition_count(const Game *game)
{
    uint64_t key = game->plies[game->count].rep_key;
    int count = 0;

    for (size_t i = game->count + 1; i-- > 0;) {
        if (game->plies[i].rep_key == key) ++count;
        if (i == 0 || game->plies[i].pos.halfmove_clock == 0) break;
    }
    return count;
}

static bool insufficient_material(const Position *pos)
{
    int knights = 0;
    int bishops = 0;
    int bishop_square_colors = 0;
    bool has_heavy_or_pawn = false;

    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            Piece piece = pos->board[SQUARE_MAKE(file, rank)];
            if (piece == PIECE_EMPTY) continue;
            switch (PIECE_TYPE(piece)) {
            case PIECE_PAWN:
            case PIECE_ROOK:
            case PIECE_QUEEN:
                has_heavy_or_pawn = true;
                break;
            case PIECE_KNIGHT:
                ++knights;
                break;
            case PIECE_BISHOP:
                ++bishops;
                bishop_square_colors |= 1 << ((file + rank) & 1);
                break;
            case PIECE_KING:
            case PIECE_NONE:
                break;
            }
        }
    }

    if (has_heavy_or_pawn) return false;

    /* K vs K, K+minor vs K. */
    if (knights + bishops <= 1) return true;

    /* Only bishops, all on the same square color (includes K+B vs K+B same color). */
    if (knights == 0 && bishops >= 2 && (bishop_square_colors == 1 || bishop_square_colors == 2)) return true;

    return false;
}

static void update_terminal(Game *game)
{
    const Position *pos = &game->plies[game->count].pos;

    Move moves[CHESS_MAX_MOVES];
    size_t move_count = movegen_legal(pos, moves, CHESS_MAX_MOVES);

    if (move_count == 0) {
        if (position_in_check(pos, pos->side_to_move)) {
            game->result = (pos->side_to_move == CHESS_WHITE) ? GAME_RESULT_BLACK_WINS : GAME_RESULT_WHITE_WINS;
            game->end_reason = GAME_END_CHECKMATE;
        } else {
            game->result = GAME_RESULT_DRAW;
            game->end_reason = GAME_END_STALEMATE;
        }
        return;
    }

    if (insufficient_material(pos)) {
        game->result = GAME_RESULT_DRAW;
        game->end_reason = GAME_END_INSUFFICIENT_MATERIAL;
        return;
    }

    if (pos->halfmove_clock >= 150) {
        game->result = GAME_RESULT_DRAW;
        game->end_reason = GAME_END_SEVENTYFIVE_MOVES;
        return;
    }

    if (repetition_count(game) >= 5) {
        game->result = GAME_RESULT_DRAW;
        game->end_reason = GAME_END_FIVEFOLD_REPETITION;
        return;
    }
}

bool game_init(Game *game)
{
    return game_init_fen(game, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

bool game_init_fen(Game *game, const char *fen)
{
    if (!game || !fen) return false;

    memset(game, 0, sizeof(*game));
    if (!position_from_fen(&game->plies[0].pos, fen)) return false;

    game->plies[0].move = (Move){ .from = SQUARE_NONE, .to = SQUARE_NONE, .promo = PIECE_NONE };
    game->plies[0].rep_key = game_repetition_key(&game->plies[0].pos);
    game->count = 0;
    game->result = GAME_RESULT_NONE;
    game->end_reason = GAME_END_NONE;
    update_terminal(game);
    return true;
}

size_t game_legal_moves(const Game *game, Move *out, size_t cap)
{
    if (game->result != GAME_RESULT_NONE) return 0;
    return movegen_legal(&game->plies[game->count].pos, out, cap);
}

bool game_in_check(const Game *game)
{
    const Position *pos = &game->plies[game->count].pos;
    return position_in_check(pos, pos->side_to_move);
}

bool game_play(Game *game, Move move)
{
    if (game->result != GAME_RESULT_NONE) return false;
    if (game->count >= CHESS_MAX_PLIES) return false;

    const Position *current = &game->plies[game->count].pos;
    Move legal[CHESS_MAX_MOVES];
    size_t count = movegen_legal(current, legal, CHESS_MAX_MOVES);

    bool found = false;
    for (size_t i = 0; i < count; ++i) {
        if (move_equal(legal[i], move)) {
            found = true;
            break;
        }
    }
    if (!found) return false;

    GamePly *next = &game->plies[game->count + 1];
    next->pos = *current;
    Undo undo;
    bool applied = position_do_move(&next->pos, move, &undo);
    if (!applied) return false;
    next->move = move;
    next->rep_key = game_repetition_key(&next->pos);

    ++game->count;
    game->result = GAME_RESULT_NONE;
    game->end_reason = GAME_END_NONE;
    update_terminal(game);
    return true;
}

bool game_undo(Game *game)
{
    if (game->count == 0) return false;
    --game->count;
    game->result = GAME_RESULT_NONE;
    game->end_reason = GAME_END_NONE;
    return true;
}

GameEndReason game_claimable_draw(const Game *game)
{
    if (game->result != GAME_RESULT_NONE) return GAME_END_NONE;

    const Position *pos = &game->plies[game->count].pos;
    if (pos->halfmove_clock >= 100) return GAME_END_FIFTY_MOVES_CLAIM;
    if (repetition_count(game) >= 3) return GAME_END_THREEFOLD_REPETITION_CLAIM;
    return GAME_END_NONE;
}

bool game_claim_draw(Game *game)
{
    GameEndReason claim = game_claimable_draw(game);
    if (claim == GAME_END_NONE) return false;
    game->result = GAME_RESULT_DRAW;
    game->end_reason = claim;
    return true;
}

bool game_agree_draw(Game *game)
{
    if (game->result != GAME_RESULT_NONE) return false;
    game->result = GAME_RESULT_DRAW;
    game->end_reason = GAME_END_AGREEMENT;
    return true;
}

bool game_resign(Game *game, ChessColor resigning_color)
{
    if (game->result != GAME_RESULT_NONE) return false;
    if (resigning_color != CHESS_WHITE && resigning_color != CHESS_BLACK) return false;

    game->result = (resigning_color == CHESS_WHITE) ? GAME_RESULT_BLACK_WINS : GAME_RESULT_WHITE_WINS;
    game->end_reason = GAME_END_RESIGNATION;
    return true;
}

bool game_timeout(Game *game, ChessColor flagged_color)
{
    if (game->result != GAME_RESULT_NONE) return false;
    if (flagged_color != CHESS_WHITE && flagged_color != CHESS_BLACK) return false;

    game->result = (flagged_color == CHESS_WHITE) ? GAME_RESULT_BLACK_WINS : GAME_RESULT_WHITE_WINS;
    game->end_reason = GAME_END_TIMEOUT;
    return true;
}

const char *game_result_text(const Game *game)
{
    switch (game->result) {
    case GAME_RESULT_WHITE_WINS: return "White wins";
    case GAME_RESULT_BLACK_WINS: return "Black wins";
    case GAME_RESULT_DRAW: return "Draw";
    case GAME_RESULT_NONE: return "In progress";
    }
    return "In progress";
}

const char *game_end_reason_text(GameEndReason reason)
{
    switch (reason) {
    case GAME_END_CHECKMATE: return "Checkmate";
    case GAME_END_STALEMATE: return "Stalemate";
    case GAME_END_INSUFFICIENT_MATERIAL: return "Insufficient material";
    case GAME_END_SEVENTYFIVE_MOVES: return "75-move rule";
    case GAME_END_FIVEFOLD_REPETITION: return "Fivefold repetition";
    case GAME_END_FIFTY_MOVES_CLAIM: return "Fifty-move claim";
    case GAME_END_THREEFOLD_REPETITION_CLAIM: return "Threefold repetition claim";
    case GAME_END_AGREEMENT: return "Draw agreed";
    case GAME_END_RESIGNATION: return "Resignation";
    case GAME_END_TIMEOUT: return "Timeout";
    case GAME_END_NONE: return "In progress";
    }
    return "In progress";
}

bool game_ply_san(const Game *game, size_t ply, char *out, size_t cap)
{
    if (ply == 0 || ply > game->count) return false;
    return san_format(&game->plies[ply - 1].pos, game->plies[ply].move, out, cap);
}
