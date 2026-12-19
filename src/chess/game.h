#ifndef CHESS_GAME_H
#define CHESS_GAME_H

#include "position.h"

typedef enum {
    GAME_RESULT_NONE = 0,
    GAME_RESULT_WHITE_WINS,
    GAME_RESULT_BLACK_WINS,
    GAME_RESULT_DRAW
} GameResult;

typedef enum {
    GAME_END_NONE = 0,
    GAME_END_CHECKMATE,
    GAME_END_STALEMATE,
    GAME_END_INSUFFICIENT_MATERIAL,
    GAME_END_SEVENTYFIVE_MOVES,
    GAME_END_FIVEFOLD_REPETITION,
    GAME_END_FIFTY_MOVES_CLAIM,
    GAME_END_THREEFOLD_REPETITION_CLAIM,
    GAME_END_AGREEMENT,
    GAME_END_RESIGNATION,
    GAME_END_TIMEOUT
} GameEndReason;

typedef struct {
    Position pos;
    uint64_t rep_key;
    Move move; /* move that led to this snapshot; none for plies[0] */
} GamePly;

/*
 * A full game is large (about 330 KB) because every ply keeps a position
 * snapshot. Callers allocate Game on the heap or as a static object, never on
 * a small thread stack.
 */
typedef struct {
    GamePly plies[CHESS_MAX_PLIES + 1];
    size_t count; /* plies[count] is the current position */
    GameResult result;
    GameEndReason end_reason;
} Game;

bool game_init(Game *game);
bool game_init_fen(Game *game, const char *fen);

/* Validates move against the legal list, applies it, and updates draws/results. */
bool game_play(Game *game, Move move);
bool game_undo(Game *game);

/* Returns 0 when the game has already ended. */
size_t game_legal_moves(const Game *game, Move *out, size_t cap);
bool game_in_check(const Game *game);

/* Draws that the player to move may claim right now, or GAME_END_NONE. */
GameEndReason game_claimable_draw(const Game *game);
bool game_claim_draw(Game *game);
bool game_agree_draw(Game *game);
bool game_resign(Game *game, ChessColor resigning_color);
bool game_timeout(Game *game, ChessColor flagged_color);

/* Zobrist key with a non-capturable en passant square canonicalized away. */
uint64_t game_repetition_key(const Position *pos);

const char *game_result_text(const Game *game);
const char *game_end_reason_text(GameEndReason reason);

/* Formats the SAN of ply (1..count) using the position before that ply. */
bool game_ply_san(const Game *game, size_t ply, char *out, size_t cap);

#endif /* CHESS_GAME_H */
