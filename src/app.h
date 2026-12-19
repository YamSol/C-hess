#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chess/chess.h"
#include "online.h"
#include "relay/relay.h"

#define APP_WINDOW_WIDTH 1280
#define APP_WINDOW_HEIGHT 800
#define APP_NOTICE_CAP 200
#define APP_NOTICE_SECONDS 2.9f
#define APP_RELAY_HOST_CAP 128
#define APP_RELAY_PORT_CAP 16
#define APP_CODE_LEN 6
#define APP_CODE_CAP (APP_CODE_LEN + 1)
#define APP_CHAT_DRAFT_CAP 161
#define APP_ANNOT_MAX 32
#define APP_SETTINGS_PATH_CAP 1024

typedef enum {
    APP_SCREEN_HOME = 0,
    APP_SCREEN_TABLE
} AppScreen;

typedef enum {
    APP_PLAY_LOCAL = 0,
    APP_PLAY_ONLINE
} AppPlayMode;

typedef enum {
    APP_MODAL_NONE = 0,
    APP_MODAL_HOST,
    APP_MODAL_ROOM,
    APP_MODAL_JOIN,
    APP_MODAL_RESIGN,
    APP_MODAL_LEAVE,
    APP_MODAL_SYS
} AppModal;

typedef enum {
    APP_SYS_CONNECTION_LOST = 0,
    APP_SYS_OPPONENT_LEFT,
    APP_SYS_RELAY_ERROR
} AppSystemKind;

typedef enum {
    APP_HOST_SIDE = 0,
    APP_HOST_CREATING,
    APP_HOST_ERROR
} AppHostStage;

typedef enum {
    APP_JOIN_ENTRY = 0,
    APP_JOIN_CONNECTING,
    APP_JOIN_ERROR
} AppJoinStage;

typedef enum {
    APP_ANNOT_CIRCLE = 0,
    APP_ANNOT_ARROW
} AppAnnotKind;

typedef struct {
    AppAnnotKind kind;
    Square from;
    Square to;
} AppAnnotation;

typedef struct {
    bool active;
    Square from;
    int start_x;
    int start_y;
    int current_x;
    int current_y;
    bool dragging;
    bool was_selected;
    Square hover;
} AppDrag;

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

    char notice[APP_NOTICE_CAP];
    float notice_remaining;

    float last_mouse_x;
    float last_mouse_y;

    char relay_host[APP_RELAY_HOST_CAP];
    char relay_port[APP_RELAY_PORT_CAP];
    Relay *local_relay;
    OnlineSession *online;

    bool relay_editing;
    char relay_draft[APP_RELAY_HOST_CAP + APP_RELAY_PORT_CAP + 4];
    int relay_draft_len;
    char relay_error[64];

    int theme;       /* UiThemeId */
    int board_theme; /* board_theme_at index */
    int piece_set;   /* UiPieceSet */
    bool sound_on;
    bool coordinates;
    char settings_path[APP_SETTINGS_PATH_CAP];

    AppModal modal;
    AppHostStage host_stage;
    ChessColor host_choice;
    bool host_random; /* when true, pick White/Black randomly as the room opens */
    float copy_feedback;
    AppJoinStage join_stage;
    char join_code[APP_CODE_CAP];
    int join_len;
    char join_error[96];
    AppSystemKind system_kind;
    char system_line[160];
    bool settings_open;

    bool chat_open;
    char chat_draft[APP_CHAT_DRAFT_CAP];
    int chat_draft_len;

    Game local_game;
    bool has_selection;
    Square selected;
    bool board_flipped;
    AppPromotion promotion;

    int view_ply;
    bool view_follow_live;

    AppAnnotation annotations[APP_ANNOT_MAX];
    int annotation_count;
    AppDrag drag;
    bool annot_dragging;
    Square annot_from;
    Square annot_to;

    size_t prev_ply;
    GameResult prev_result;
    size_t prev_chat_count;

    int sound_request; /* UiSoundId queued by app, consumed by ui_draw (-1 none) */
} App;

bool app_init(App *app, const char *settings_path);
void app_shutdown(App *app);
void app_update(App *app, float dt);

/* Unified table accessors: local table or online host/guest mirror. */
bool app_table_is_online(const App *app);
bool app_table_online_failed(const App *app);
const Position *app_table_position(const App *app);
bool app_table_position_at(const App *app, size_t ply, Position *out);
const Position *app_view_position(const App *app);
size_t app_table_ply(const App *app);
GameResult app_table_result(const App *app);
GameEndReason app_table_end_reason(const App *app);
GameEndReason app_table_claimable_draw(const App *app);
void app_table_reason_text(const App *app, char *out, size_t cap);
ChessColor app_table_local_color(const App *app);
bool app_table_local_can_move(const App *app);
bool app_table_in_check(const App *app);
bool app_table_view_in_check(const App *app);
size_t app_table_legal_moves(const App *app, Move *out, size_t cap);
size_t app_table_san_count(const App *app);
size_t app_table_san_first_ply(const App *app);
bool app_table_san_at(const App *app, size_t index, char *out, size_t cap);
bool app_table_san_for_ply(const App *app, size_t ply, char *out, size_t cap);
bool app_table_last_move(const App *app, Square *from, Square *to);
bool app_table_last_move_at(const App *app, size_t ply, Square *from, Square *to);
ChessColor app_board_bottom_color(const App *app);

bool app_table_clock_active(const App *app);
bool app_table_clock_running(const App *app, ChessColor *out);
uint32_t app_table_clock_ms(const App *app, ChessColor color);
const char *app_room_code(const App *app);
bool app_table_live(const App *app);

#endif /* APP_H */
