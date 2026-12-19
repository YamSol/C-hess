#ifndef ONLINE_H
#define ONLINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chess/chess.h"

typedef enum {
    ONLINE_IDLE = 0,
    ONLINE_CONNECTING,     /* TCP connect + HELLO + create/join handshake */
    ONLINE_HOST_WAITING,   /* room code issued, waiting for a guest */
    ONLINE_HOST_PLAYING,   /* host owns the authoritative Game */
    ONLINE_GUEST_PLAYING,  /* guest mirrors snapshots from the host */
    ONLINE_FAILED          /* closed or rejected; message explains why */
} OnlineState;

typedef struct OnlineSession OnlineSession;

OnlineSession *online_create(void);
void online_destroy(OnlineSession *session);

/* Closes any socket and returns the session to ONLINE_IDLE. */
void online_reset(OnlineSession *session);

/* Start hosting a room, or join one by six-character code. */
bool online_host(OnlineSession *session, const char *relay_host, const char *relay_port, ChessColor host_color);
bool online_join(OnlineSession *session, const char *relay_host, const char *relay_port, const char *room_code);

/* Pumps non-blocking I/O and handles every complete frame available. */
void online_poll(OnlineSession *session);

OnlineState online_state(const OnlineSession *session);
bool online_in_table(const OnlineSession *session);
bool online_is_host(const OnlineSession *session);
const char *online_room_code(const OnlineSession *session);
const char *online_message(const OnlineSession *session);

ChessColor online_host_color(const OnlineSession *session);
ChessColor online_local_color(const OnlineSession *session);
bool online_local_can_move(const OnlineSession *session);

bool online_move_pending(const OnlineSession *session);
bool online_awaiting_snapshot(const OnlineSession *session);
bool online_draw_offered_to_local(const OnlineSession *session);
bool online_draw_offer_pending(const OnlineSession *session);
bool online_rematch_offered_to_local(const OnlineSession *session);
bool online_rematch_pending(const OnlineSession *session);

/* Current table state. position is NULL until the guest receives a snapshot. */
const Position *online_position(const OnlineSession *session);
size_t online_ply(const OnlineSession *session);
GameResult online_result(const OnlineSession *session);
GameEndReason online_end_reason(const OnlineSession *session);
GameEndReason online_claimable_draw(const OnlineSession *session);
size_t online_legal_moves(const OnlineSession *session, Move *out, size_t cap);

/* Move sheet: index 0 is the earliest available SAN; first_ply is its 1-based ply. */
size_t online_san_count(const OnlineSession *session);
size_t online_san_first_ply(const OnlineSession *session);
bool online_san_at(const OnlineSession *session, size_t index, char *out, size_t cap);

/* Last accepted move, when known (host only; the guest does not receive squares). */
bool online_last_move(const OnlineSession *session, Square *from, Square *to);
bool online_move_at(const OnlineSession *session, size_t ply, Square *from, Square *to);

/* Position at a history ply for preview navigation. Host: any ply in the game;
 * guest: plies received since joining/resync. */
bool online_position_at(const OnlineSession *session, size_t ply, Position *out);

/* Host-authoritative 60s + 0 clock (online tables only). */
bool online_clock_active(const OnlineSession *session);
bool online_clock_running_color(const OnlineSession *session, ChessColor *out);
uint32_t online_clock_remaining_ms(const OnlineSession *session, ChessColor color);

/* Local chat log and senders. Returns false when the table is not active or
 * the encoded message cannot be sent. Quick ids follow protocol_chat_quick_text. */
bool online_local_send_chat_quick(OnlineSession *session, uint8_t quick_id);
bool online_local_send_chat_text(OnlineSession *session, const char *text);
size_t online_chat_count(const OnlineSession *session);
bool online_chat_at(const OnlineSession *session, size_t index, bool *local_out, char *out, size_t cap);

/* Local table actions. They validate state/turn/legality before sending anything. */
bool online_local_play(OnlineSession *session, Move move);
bool online_local_offer_draw(OnlineSession *session);
bool online_local_respond_draw(OnlineSession *session, bool accept);
bool online_local_claim_draw(OnlineSession *session);
bool online_local_resign(OnlineSession *session);
bool online_local_request_rematch(OnlineSession *session);
bool online_local_respond_rematch(OnlineSession *session, bool accept);
bool online_local_request_resync(OnlineSession *session);

#endif /* ONLINE_H */
