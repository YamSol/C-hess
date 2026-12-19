#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stddef.h>

#include "chess/chess.h"
#include "online.h"
#include "relay/relay.h"

#define APP_WINDOW_WIDTH 1280
#define APP_WINDOW_HEIGHT 800
#define APP_NOTICE_CAP 200
#define APP_NOTICE_SECONDS 3.2f
#define APP_RELAY_HOST_CAP 128
#define APP_RELAY_PORT_CAP 16
#define APP_CODE_LEN 6
#define APP_CODE_CAP (APP_CODE_LEN + 1)

typedef enum {
    APP_MENU_LOCAL = 0,
    APP_MENU_HOST,
    APP_MENU_JOIN,
    APP_MENU_QUIT,
    APP_MENU_COUNT
} AppMenuItem;

typedef enum {
    APP_SCREEN_MENU = 0,
    APP_SCREEN_HOST_LOBBY,
    APP_SCREEN_JOIN_LOBBY,
    APP_SCREEN_TABLE
} AppScreen;

typedef enum {
    APP_PLAY_LOCAL = 0,
    APP_PLAY_ONLINE
} AppPlayMode;

typedef struct {
    bool active;
    Square from;
    Square to;
    int candidate_count;
    Move candidates[4];
} AppPromotion;

/*
 * App embeds a full local Game (about 330 KB), so it must be allocated on the
 * heap or static storage, never on a small stack.
 */
typedef struct {
    AppScreen screen;
    AppPlayMode play_mode;
    bool should_close;

    int menu_selected;
    float menu_mix[APP_MENU_COUNT];

    char notice[APP_NOTICE_CAP];
    float notice_remaining; /* > 0 fades out; < 0 stays until replaced or cleared */

    float last_mouse_x;
    float last_mouse_y;

    char relay_host[APP_RELAY_HOST_CAP];
    char relay_port[APP_RELAY_PORT_CAP];
    Relay *local_relay; /* embedded relay owned by this instance, when hosting locally */
    OnlineSession *online;

    ChessColor host_choice;
    char join_code[APP_CODE_CAP];
    int join_len;

    Game local_game;
    bool has_selection;
    Square selected;
    bool board_flipped;
    AppPromotion promotion;
    bool confirm_leave;
    bool confirm_resign;
} App;

bool app_init(App *app);
void app_shutdown(App *app);
void app_update(App *app, float dt);

/* Unified table accessors: local table or online host/guest mirror. */
bool app_table_is_online(const App *app);
bool app_table_online_failed(const App *app);
const Position *app_table_position(const App *app);
size_t app_table_ply(const App *app);
GameResult app_table_result(const App *app);
GameEndReason app_table_end_reason(const App *app);
GameEndReason app_table_claimable_draw(const App *app);
ChessColor app_table_local_color(const App *app);
bool app_table_local_can_move(const App *app);
bool app_table_in_check(const App *app);
size_t app_table_legal_moves(const App *app, Move *out, size_t cap);
size_t app_table_san_count(const App *app);
size_t app_table_san_first_ply(const App *app);
bool app_table_san_at(const App *app, size_t index, char *out, size_t cap);
bool app_table_last_move(const App *app, Square *from, Square *to);
ChessColor app_board_bottom_color(const App *app);

#endif /* APP_H */
