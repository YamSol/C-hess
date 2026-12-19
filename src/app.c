#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net/net.h"
#include "settings.h"
#include "ui/theme.h"
#include "ui/ui.h"

static const char ROOM_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

static void copy_cstr(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t len = src ? strlen(src) : 0;
    if (len >= cap) len = cap - 1;
    if (len > 0) memcpy(dst, src, len);
    dst[len] = '\0';
}

static void app_clear_notice(App *app)
{
    app->notice[0] = '\0';
    app->notice_remaining = 0.0f;
}

static void app_toast(App *app, const char *text)
{
    copy_cstr(app->notice, sizeof(app->notice), text);
    app->notice_remaining = APP_NOTICE_SECONDS;
}

static void app_save_settings(const App *app)
{
    Settings settings;
    settings_defaults(&settings);
    settings.theme = app->theme;
    const BoardTheme *theme = board_theme_at(app->board_theme);
    copy_cstr(settings.board, sizeof(settings.board), theme ? theme->id : "brown");
    settings.piece_set = app->piece_set;
    settings.sound = app->sound_on;
    settings.coordinates = app->coordinates;
    copy_cstr(settings.relay_host, sizeof(settings.relay_host), app->relay_host);
    copy_cstr(settings.relay_port, sizeof(settings.relay_port), app->relay_port);
    (void)settings_save(&settings, app->settings_path);
}

static void apply_relay_env(App *app)
{
    const char *env = getenv("CHESS_RELAY");
    if (!env || env[0] == '\0') return;
    const char *colon = strrchr(env, ':');
    if (colon && colon != env && colon[1] != '\0') {
        size_t host_len = (size_t)(colon - env);
        size_t port_len = strlen(colon + 1);
        if (host_len < sizeof(app->relay_host) && port_len < sizeof(app->relay_port)) {
            memcpy(app->relay_host, env, host_len);
            app->relay_host[host_len] = '\0';
            copy_cstr(app->relay_port, sizeof(app->relay_port), colon + 1);
        }
    } else if (strlen(env) < sizeof(app->relay_host)) {
        copy_cstr(app->relay_host, sizeof(app->relay_host), env);
    }
}

static void app_load_settings(App *app)
{
    Settings settings;
    (void)settings_load(&settings, app->settings_path);
    app->theme = settings.theme == 1 ? 1 : 0;
    int board = board_theme_index(settings.board);
    app->board_theme = board >= 0 ? board : 0;
    app->piece_set = settings.piece_set == 1 ? 1 : 0;
    app->sound_on = settings.sound;
    app->coordinates = settings.coordinates;
    copy_cstr(app->relay_host, sizeof(app->relay_host), settings.relay_host);
    copy_cstr(app->relay_port, sizeof(app->relay_port), settings.relay_port);
    apply_relay_env(app);
}

static bool relay_accepts_connections(const char *host, const char *port)
{
    if (!net_init()) return false;
    NetSocket sock = net_tcp_connect_start(host, port);
    if (sock == NET_SOCKET_INVALID) return false;

    bool listening = false;
    for (int attempt = 0; attempt < 25; ++attempt) {
        NetResult result = net_connect_poll(sock);
        if (result == NET_OK) {
            listening = true;
            break;
        }
        if (result != NET_WOULD_BLOCK) break;
        relay_sleep_ms(2);
    }
    net_close(sock);
    return listening;
}

static void ensure_local_relay(App *app)
{
    if (app->local_relay) return;
    /* Embedded relay listens on IPv4 loopback only; remote or IPv6 relays are not started locally. */
    bool ipv4_loopback = strncmp(app->relay_host, "127.", 4) == 0 ||
                         strcmp(app->relay_host, "localhost") == 0;
    if (!ipv4_loopback) return;

    uint16_t port = 0;
    if (!relay_parse_port(app->relay_port, &port)) return;
    if (relay_accepts_connections(app->relay_host, app->relay_port)) return;

    char error[160];
    app->local_relay = relay_create_local(port, error, sizeof(error));
    if (!app->local_relay) {
        fprintf(stderr, "c-hess: could not start local relay: %s\n", error);
    }
}

static void reset_board_interaction(App *app)
{
    app->has_selection = false;
    app->selected = SQUARE_NONE;
    app->promotion = (AppPromotion){0};
    app->drag = (AppDrag){0};
    app->annot_dragging = false;
}

static void clear_annotations(App *app)
{
    app->annotation_count = 0;
    app->annot_dragging = false;
}

static void app_reset_table_state(App *app)
{
    reset_board_interaction(app);
    clear_annotations(app);
    app->view_ply = 0;
    app->view_follow_live = true;
}

static void reset_transition_tracking(App *app)
{
    app->prev_ply = 0;
    app->prev_result = GAME_RESULT_NONE;
    app->prev_chat_count = online_chat_count(app->online);
}

static void app_go_home(App *app)
{
    online_reset(app->online);
    app->screen = APP_SCREEN_HOME;
    app->play_mode = APP_PLAY_LOCAL;
    app->modal = APP_MODAL_NONE;
    app->host_stage = APP_HOST_SIDE;
    app->join_stage = APP_JOIN_ENTRY;
    app->settings_open = false;
    app->chat_open = false;
    app->relay_editing = false;
    app->relay_error[0] = '\0';
    app_reset_table_state(app);
    app->board_flipped = false;
    app->join_len = 0;
    app->join_code[0] = '\0';
    app->join_error[0] = '\0';
    reset_transition_tracking(app);
}

static void app_start_local(App *app)
{
    online_reset(app->online);
    if (!game_init(&app->local_game)) {
        app_toast(app, "Could not start a new game.");
        return;
    }
    app->screen = APP_SCREEN_TABLE;
    app->play_mode = APP_PLAY_LOCAL;
    app->modal = APP_MODAL_NONE;
    app->settings_open = false;
    app->chat_open = false;
    app_reset_table_state(app);
    app->board_flipped = false;
    reset_transition_tracking(app);
    app_clear_notice(app);
}

static void app_enter_online_table(App *app)
{
    app->screen = APP_SCREEN_TABLE;
    app->play_mode = APP_PLAY_ONLINE;
    app->modal = APP_MODAL_NONE;
    app->host_stage = APP_HOST_SIDE;
    app->join_stage = APP_JOIN_ENTRY;
    app->settings_open = false;
    app->chat_open = false;
    app_reset_table_state(app);
    app->board_flipped = false;
    reset_transition_tracking(app);
    app_clear_notice(app);
}

static void open_host_modal(App *app)
{
    online_reset(app->online);
    app->screen = APP_SCREEN_HOME;
    app->modal = APP_MODAL_HOST;
    app->host_stage = APP_HOST_SIDE;
    app->host_choice = CHESS_WHITE;
    app->relay_editing = false;
    app->settings_open = false;
    app->chat_open = false;
    app->notice[0] = '\0';
    app->notice_remaining = 0.0f;
    app->system_line[0] = '\0';
}

static void open_join_modal(App *app)
{
    online_reset(app->online);
    app->screen = APP_SCREEN_HOME;
    app->modal = APP_MODAL_JOIN;
    app->join_stage = APP_JOIN_ENTRY;
    app->join_len = 0;
    app->join_code[0] = '\0';
    app->join_error[0] = '\0';
    app->relay_editing = false;
    app->settings_open = false;
    app->chat_open = false;
    app->notice[0] = '\0';
    app->notice_remaining = 0.0f;
}

static void modal_close(App *app)
{
    switch (app->modal) {
    case APP_MODAL_HOST:
        online_reset(app->online);
        app->modal = APP_MODAL_NONE;
        app->host_stage = APP_HOST_SIDE;
        break;
    case APP_MODAL_ROOM:
        online_reset(app->online);
        app->modal = APP_MODAL_NONE;
        app_toast(app, "Room closed.");
        break;
    case APP_MODAL_JOIN:
        online_reset(app->online);
        app->modal = APP_MODAL_NONE;
        app->join_stage = APP_JOIN_ENTRY;
        break;
    case APP_MODAL_RESIGN:
    case APP_MODAL_LEAVE:
    case APP_MODAL_SYS:
        app->modal = APP_MODAL_NONE;
        break;
    case APP_MODAL_NONE:
        break;
    }
}

static bool validate_relay_address(const char *text, char *host, size_t host_cap,
                                   char *port, size_t port_cap, char *error, size_t error_cap)
{
    if (!text || text[0] == '\0') {
        copy_cstr(error, error_cap, "Enter host:port.");
        return false;
    }
    const char *colon = strchr(text, ':');
    if (!colon || colon == text || colon[1] == '\0') {
        copy_cstr(error, error_cap, "Use host:port.");
        return false;
    }
    size_t host_len = (size_t)(colon - text);
    if (host_len >= host_cap) {
        copy_cstr(error, error_cap, "Use host:port.");
        return false;
    }
    for (size_t i = 0; i < host_len; ++i) {
        char c = text[i];
        bool alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        bool digit = c >= '0' && c <= '9';
        bool extra = (i > 0) && (c == '.' || c == '-');
        if (!alpha && !digit && !extra) {
            copy_cstr(error, error_cap, "Use host:port.");
            return false;
        }
    }
    uint16_t parsed_port = 0;
    if (!relay_parse_port(colon + 1, &parsed_port)) {
        copy_cstr(error, error_cap, "Invalid port.");
        return false;
    }
    memcpy(host, text, host_len);
    host[host_len] = '\0';
    (void)snprintf(port, port_cap, "%u", (unsigned)parsed_port);
    return true;
}

static bool app_table_is_online_impl(const App *app)
{
    return app->play_mode == APP_PLAY_ONLINE;
}

static bool candidates_for(const App *app, Square from, Square to, Move out[4])
{
    Move legal[CHESS_MAX_MOVES];
    size_t count = app_table_legal_moves(app, legal, CHESS_MAX_MOVES);
    int found = 0;
    for (size_t i = 0; i < count; ++i) {
        if (legal[i].from == from && legal[i].to == to && found < 4) {
            out[found++] = legal[i];
        }
    }
    return found > 0;
}

static int candidates_count(const App *app, Square from, Square to, Move out[4])
{
    if (!candidates_for(app, from, to, out)) return 0;
    Move legal[CHESS_MAX_MOVES];
    size_t count = app_table_legal_moves(app, legal, CHESS_MAX_MOVES);
    int found = 0;
    for (size_t i = 0; i < count; ++i) {
        if (legal[i].from == from && legal[i].to == to && found < 4) {
            out[found++] = legal[i];
        }
    }
    return found;
}

static bool apply_table_move(App *app, Move move)
{
    app->promotion.active = false;
    app->promotion.candidate_count = 0;
    app->has_selection = false;
    app->selected = SQUARE_NONE;
    app->drag = (AppDrag){0};

    bool ok;
    if (app->play_mode == APP_PLAY_LOCAL) {
        ok = game_play(&app->local_game, move);
    } else {
        ok = online_local_play(app->online, move);
    }
    if (ok) {
        clear_annotations(app);
        app->view_follow_live = true;
        app->view_ply = (int)app_table_ply(app);
    }
    return ok;
}

static void open_promotion(App *app, Square from, Square to)
{
    Move candidates[4];
    int count = candidates_count(app, from, to, candidates);
    if (count <= 0) return;
    if (count == 1) {
        (void)apply_table_move(app, candidates[0]);
        return;
    }
    app->promotion.active = true;
    app->promotion.from = from;
    app->promotion.to = to;
    app->promotion.candidate_count = count;
    for (int i = 0; i < count; ++i) app->promotion.candidates[i] = candidates[i];
    app->has_selection = false;
    app->drag = (AppDrag){0};
    app_clear_notice(app);
}

static void apply_promotion(App *app, PieceType promo)
{
    Move chosen = {0};
    bool found = false;
    for (int i = 0; i < app->promotion.candidate_count; ++i) {
        if (app->promotion.candidates[i].promo == promo) {
            chosen = app->promotion.candidates[i];
            found = true;
            break;
        }
    }
    app->promotion.active = false;
    app->promotion.candidate_count = 0;
    if (found) (void)apply_table_move(app, chosen);
}

static bool is_own_piece(const Position *pos, Square square)
{
    if (!pos || !SQUARE_IS_VALID(square)) return false;
    Piece piece = pos->board[square];
    return piece != PIECE_EMPTY && PIECE_COLOR(piece) == pos->side_to_move;
}

static void handle_board_press(App *app, Square square)
{
    clear_annotations(app);
    app->promotion.active = false;

    if (!app_table_live(app) || app_table_result(app) != GAME_RESULT_NONE) return;
    if (!app_table_local_can_move(app)) return;
    const Position *pos = app_table_position(app);
    if (!pos) return;

    if (app->has_selection) {
        Move candidates[4];
        int count = candidates_count(app, app->selected, square, candidates);
        if (count > 0) {
            open_promotion(app, app->selected, square);
            return;
        }
        if (square == app->selected) {
            app->drag.active = true;
            app->drag.from = square;
            app->drag.start_x = app->drag.current_x = (int)app->last_mouse_x;
            app->drag.start_y = app->drag.current_y = (int)app->last_mouse_y;
            app->drag.dragging = false;
            app->drag.was_selected = true;
            app->drag.hover = SQUARE_NONE;
            return;
        }
        if (is_own_piece(pos, square)) {
            app->selected = square;
            app->has_selection = true;
            app->drag.active = true;
            app->drag.from = square;
            app->drag.start_x = app->drag.current_x = (int)app->last_mouse_x;
            app->drag.start_y = app->drag.current_y = (int)app->last_mouse_y;
            app->drag.dragging = false;
            app->drag.was_selected = false;
            app->drag.hover = SQUARE_NONE;
            return;
        }
        app->has_selection = false;
        app->selected = SQUARE_NONE;
        return;
    }

    if (is_own_piece(pos, square)) {
        app->selected = square;
        app->has_selection = true;
        app->drag.active = true;
        app->drag.from = square;
        app->drag.start_x = app->drag.current_x = (int)app->last_mouse_x;
        app->drag.start_y = app->drag.current_y = (int)app->last_mouse_y;
        app->drag.dragging = false;
        app->drag.was_selected = false;
        app->drag.hover = SQUARE_NONE;
    }
}

static void update_drag(App *app, const UiInput *input)
{
    if (!app->drag.active) return;
    app->drag.current_x = (int)input->mouse_x;
    app->drag.current_y = (int)input->mouse_y;
    int dx = app->drag.current_x - app->drag.start_x;
    int dy = app->drag.current_y - app->drag.start_y;
    if (!app->drag.dragging && (dx * dx + dy * dy) >= 16) {
        app->drag.dragging = true;
    }
    Square hover = SQUARE_NONE;
    if (ui_board_square_at(app, input->mouse_x, input->mouse_y, &hover)) {
        app->drag.hover = hover;
    } else {
        app->drag.hover = SQUARE_NONE;
    }
}

static void finish_drag(App *app, const UiInput *input)
{
    if (!app->drag.active) return;
    AppDrag drag = app->drag;

    Square hover = SQUARE_NONE;
    (void)ui_board_square_at(app, input->mouse_x, input->mouse_y, &hover);

    if (drag.dragging) {
        Move candidates[4];
        if (SQUARE_IS_VALID(hover) && candidates_count(app, drag.from, hover, candidates) > 0) {
            open_promotion(app, drag.from, hover);
        } else if (hover == drag.from) {
            app->has_selection = true;
            app->selected = drag.from;
        } else {
            app->has_selection = false;
            app->selected = SQUARE_NONE;
        }
    } else if (drag.was_selected && hover == drag.from) {
        app->has_selection = false;
        app->selected = SQUARE_NONE;
    }
    app->drag = (AppDrag){0};
}

static void add_annotation(App *app, AppAnnotKind kind, Square from, Square to)
{
    if (app->annotation_count >= APP_ANNOT_MAX) return;
    for (int i = 0; i < app->annotation_count; ++i) {
        AppAnnotation *a = &app->annotations[i];
        if (a->kind != kind) continue;
        if (kind == APP_ANNOT_CIRCLE && a->from == from) {
            app->annotations[i] = app->annotations[app->annotation_count - 1];
            --app->annotation_count;
            return;
        }
        if (kind == APP_ANNOT_ARROW && a->from == from && a->to == to) return;
    }
    AppAnnotation *slot = &app->annotations[app->annotation_count++];
    slot->kind = kind;
    slot->from = from;
    slot->to = to;
}

static int count_board_pieces(const Position *pos)
{
    int count = 0;
    for (int i = 0; i < 128; ++i) {
        if (pos->board[i] != PIECE_EMPTY) ++count;
    }
    return count;
}

static void sync_table_view(App *app)
{
    if (app->screen != APP_SCREEN_TABLE) return;
    size_t live = app_table_ply(app);
    if (app->view_follow_live || (size_t)app->view_ply > live) {
        app->view_ply = (int)live;
        app->view_follow_live = true;
    }
    if ((size_t)app->view_ply > live) app->view_ply = (int)live;
}

static void update_transitions(App *app)
{
    /* Online state machine drives the host/join/system dialogs. */
    OnlineState state = online_state(app->online);

    if (app->modal == APP_MODAL_HOST && app->host_stage == APP_HOST_CREATING) {
        if (state == ONLINE_HOST_WAITING) {
            app->modal = APP_MODAL_ROOM;
            app->copy_feedback = 0.0f;
        } else if (state == ONLINE_HOST_PLAYING) {
            app->modal = APP_MODAL_NONE;
            app_enter_online_table(app);
        } else if (state == ONLINE_FAILED) {
            char message[160];
            copy_cstr(message, sizeof(message), online_message(app->online));
            online_reset(app->online);
            app->host_stage = APP_HOST_ERROR;
            copy_cstr(app->system_line, sizeof(app->system_line),
                      message[0] ? message : "Couldn't open the room.");
        }
    }

    if (app->modal == APP_MODAL_ROOM) {
        if (state == ONLINE_HOST_PLAYING) {
            app->modal = APP_MODAL_NONE;
            app_enter_online_table(app);
        } else if (state == ONLINE_FAILED) {
            char message[160];
            copy_cstr(message, sizeof(message), online_message(app->online));
            online_reset(app->online);
            app->modal = APP_MODAL_HOST;
            app->host_stage = APP_HOST_ERROR;
            copy_cstr(app->system_line, sizeof(app->system_line),
                      message[0] ? message : "Couldn't open the room.");
        }
    }

    if (app->modal == APP_MODAL_JOIN && app->join_stage == APP_JOIN_CONNECTING) {
        if (state == ONLINE_GUEST_PLAYING && online_position(app->online) != NULL) {
            char code[APP_CODE_CAP];
            copy_cstr(code, sizeof(code), online_room_code(app->online));
            app->modal = APP_MODAL_NONE;
            app_enter_online_table(app);
            char toast[64];
            (void)snprintf(toast, sizeof(toast), "Joined %s.", code);
            app_toast(app, toast);
        } else if (state == ONLINE_FAILED) {
            char message[160];
            copy_cstr(message, sizeof(message), online_message(app->online));
            online_reset(app->online);
            app->join_stage = APP_JOIN_ERROR;
            if (strstr(message, "Room not found")) copy_cstr(app->join_error, sizeof(app->join_error), "Room not found.");
            else if (strstr(message, "full")) copy_cstr(app->join_error, sizeof(app->join_error), "Room is full.");
            else if (strstr(message, "expired")) copy_cstr(app->join_error, sizeof(app->join_error), "Room is expired.");
            else if (strstr(message, "relay")) copy_cstr(app->join_error, sizeof(app->join_error), "Can't reach the relay.");
            else copy_cstr(app->join_error, sizeof(app->join_error), message[0] ? message : "Can't reach the relay.");
        }
    }

    if (app->screen == APP_SCREEN_TABLE && app->play_mode == APP_PLAY_ONLINE && state == ONLINE_FAILED) {
        const char *message = online_message(app->online);
        app->settings_open = false;
        app->chat_open = false;
        app->promotion.active = false;
        app->drag = (AppDrag){0};
        app->annot_dragging = false;
        if (app->modal != APP_MODAL_SYS) {
            app->modal = APP_MODAL_SYS;
            if (strstr(message, "Opponent left")) {
                app->system_kind = APP_SYS_OPPONENT_LEFT;
                copy_cstr(app->system_line, sizeof(app->system_line), "The opponent disconnected.");
            } else {
                app->system_kind = APP_SYS_CONNECTION_LOST;
                if (strstr(message, "relay") || strstr(message, "connection") || message[0] == '\0') {
                    copy_cstr(app->system_line, sizeof(app->system_line), "Can't reach the relay.");
                } else {
                    copy_cstr(app->system_line, sizeof(app->system_line), message);
                }
            }
        }
    }

    sync_table_view(app);

    if (app->screen == APP_SCREEN_TABLE) {
        size_t live = app_table_ply(app);
        GameResult result = app_table_result(app);
        if (live > app->prev_ply) {
            int sound = 0; /* move */
            if (result != GAME_RESULT_NONE && app->prev_result == GAME_RESULT_NONE) {
                sound = 3; /* end */
            } else {
                Position prev_pos, cur_pos;
                if (live > 0 && app_table_position_at(app, live - 1, &prev_pos) &&
                    app_table_position_at(app, live, &cur_pos) &&
                    count_board_pieces(&cur_pos) < count_board_pieces(&prev_pos)) {
                    sound = 1; /* capture */
                }
                if (app_table_view_in_check(app)) sound = 2; /* check */
            }
            app->sound_request = sound;
        } else if (result != GAME_RESULT_NONE && app->prev_result == GAME_RESULT_NONE) {
            app->sound_request = 3;
        }
        app->prev_ply = live;
        app->prev_result = result;

        if (app->play_mode == APP_PLAY_ONLINE) {
            size_t chat = online_chat_count(app->online);
            if (chat > app->prev_chat_count) {
                bool local = true;
                char text[APP_CHAT_DRAFT_CAP];
                if (online_chat_at(app->online, chat - 1, &local, text, sizeof(text)) && !local) {
                    app->sound_request = 4; /* notify */
                }
            }
            app->prev_chat_count = chat;
        }
    } else {
        app->prev_ply = 0;
        app->prev_result = GAME_RESULT_NONE;
        app->prev_chat_count = 0;
    }

}

static bool is_room_char(char c)
{
    return strchr(ROOM_ALPHABET, c) != NULL;
}

static void append_chat_char(App *app, char c)
{
    if (app->chat_draft_len >= APP_CHAT_DRAFT_CAP - 1) return;
    app->chat_draft[app->chat_draft_len++] = c;
    app->chat_draft[app->chat_draft_len] = '\0';
}

static void chat_backspace(App *app)
{
    if (app->chat_draft_len > 0) {
        app->chat_draft[--app->chat_draft_len] = '\0';
    }
}

static void append_join_char(App *app, char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (!is_room_char(c)) return;
    if (app->join_len >= APP_CODE_LEN) return;
    app->join_code[app->join_len++] = c;
    app->join_code[app->join_len] = '\0';
    app->join_error[0] = '\0';
}

static void append_relay_char(App *app, char c)
{
    size_t cap = sizeof(app->relay_draft);
    if ((size_t)app->relay_draft_len >= cap - 1) return;
    app->relay_draft[app->relay_draft_len++] = c;
    app->relay_draft[app->relay_draft_len] = '\0';
    app->relay_error[0] = '\0';
}

static void submit_join(App *app)
{
    if (app->join_len < APP_CODE_LEN) {
        copy_cstr(app->join_error, sizeof(app->join_error), "Enter all 6 characters.");
        return;
    }
    app->join_error[0] = '\0';
    if (!online_join(app->online, app->relay_host, app->relay_port, app->join_code)) {
        const char *message = online_message(app->online);
        copy_cstr(app->join_error, sizeof(app->join_error), message[0] ? message : "Can't reach the relay.");
        online_reset(app->online);
        return;
    }
    app->join_stage = APP_JOIN_CONNECTING;
}

static void submit_chat(App *app)
{
    if (app->chat_draft_len == 0) return;
    (void)online_local_send_chat_text(app->online, app->chat_draft);
    app->chat_draft_len = 0;
    app->chat_draft[0] = '\0';
}

static void handle_keyboard_input(App *app, const UiInput *input)
{
    if (input->key_back) {
        if (app->modal == APP_MODAL_SYS) return;
        if (app->modal != APP_MODAL_NONE) {
            modal_close(app);
            return;
        }
        if (app->settings_open) {
            app->settings_open = false;
            return;
        }
        if (app->chat_open) {
            app->chat_open = false;
            return;
        }
        if (app->promotion.active) {
            app->promotion.active = false;
            return;
        }
        if (app->has_selection) {
            app->has_selection = false;
            app->selected = SQUARE_NONE;
            app->drag = (AppDrag){0};
        }
        return;
    }

    if (input->key_confirm) {
        if (app->modal == APP_MODAL_HOST && app->host_stage == APP_HOST_SIDE) {
            /* handled through action path below is not possible; do it here */
            app->host_stage = APP_HOST_CREATING;
            ensure_local_relay(app);
            app_clear_notice(app);
            if (!online_host(app->online, app->relay_host, app->relay_port, app->host_choice)) {
                const char *message = online_message(app->online);
                copy_cstr(app->system_line, sizeof(app->system_line),
                          message[0] ? message : "Couldn't open the room.");
                app->host_stage = APP_HOST_ERROR;
                online_reset(app->online);
            }
            return;
        }
        if (app->modal == APP_MODAL_JOIN && app->join_stage == APP_JOIN_ENTRY) {
            submit_join(app);
            return;
        }
        if (app->chat_open && app->modal == APP_MODAL_NONE && !app->settings_open) {
            submit_chat(app);
            return;
        }
        if (app->relay_editing) {
            char host[APP_RELAY_HOST_CAP];
            char port[APP_RELAY_PORT_CAP];
            if (validate_relay_address(app->relay_draft, host, sizeof(host), port, sizeof(port),
                                       app->relay_error, sizeof(app->relay_error))) {
                relay_destroy(app->local_relay);
                app->local_relay = NULL;
                copy_cstr(app->relay_host, sizeof(app->relay_host), host);
                copy_cstr(app->relay_port, sizeof(app->relay_port), port);
                app->relay_editing = false;
                app_save_settings(app);
                app_toast(app, "Relay saved.");
            }
            return;
        }
    }

    if (app->relay_editing) {
        for (int i = 0; i < input->typed_count; ++i) append_relay_char(app, input->typed[i]);
        if (input->key_backspace && app->relay_draft_len > 0) {
            app->relay_draft[--app->relay_draft_len] = '\0';
            app->relay_error[0] = '\0';
        }
        if (input->paste && app->modal == APP_MODAL_NONE) {
            const char *clip = ui_clipboard_get();
            if (clip) for (size_t i = 0; clip[i] && i < 200; ++i) append_relay_char(app, clip[i]);
        }
        return;
    }

    if (app->modal == APP_MODAL_JOIN && app->join_stage == APP_JOIN_ENTRY) {
        for (int i = 0; i < input->typed_count; ++i) append_join_char(app, input->typed[i]);
        if (input->key_backspace && app->join_len > 0) {
            app->join_code[--app->join_len] = '\0';
            app->join_error[0] = '\0';
        }
        if (input->paste) {
            const char *clip = ui_clipboard_get();
            if (clip) for (size_t i = 0; clip[i] && i < 200; ++i) append_join_char(app, clip[i]);
        }
        return;
    }

    if (app->chat_open && app->modal == APP_MODAL_NONE && !app->settings_open) {
        for (int i = 0; i < input->typed_count; ++i) append_chat_char(app, input->typed[i]);
        if (input->key_backspace) chat_backspace(app);
        if (input->paste) {
            const char *clip = ui_clipboard_get();
            if (clip) for (size_t i = 0; clip[i] && i < 200; ++i) append_chat_char(app, clip[i]);
        }
    }
}

static void handle_action(App *app, const UiAction *action)
{
    switch (action->type) {
    case UI_ACTION_BRAND_HOME:
        if (app->screen == APP_SCREEN_HOME) break;
        if (app->modal != APP_MODAL_NONE) break;
        if (app->play_mode == APP_PLAY_ONLINE) {
            if (online_state(app->online) != ONLINE_FAILED && app_table_result(app) == GAME_RESULT_NONE) {
                app->modal = APP_MODAL_LEAVE;
            } else {
                app_go_home(app);
            }
        } else if (app_table_result(app) == GAME_RESULT_NONE && app->local_game.count > 0) {
            app->modal = APP_MODAL_LEAVE;
        } else {
            app_go_home(app);
        }
        break;

    case UI_ACTION_CHAT_TOGGLE:
        if (app->screen == APP_SCREEN_TABLE && app->play_mode == APP_PLAY_ONLINE && app->modal == APP_MODAL_NONE) {
            app->chat_open = !app->chat_open;
            if (app->chat_open) app->settings_open = false;
        }
        break;

    case UI_ACTION_SETTINGS_TOGGLE:
        if (app->modal == APP_MODAL_NONE) {
            app->settings_open = !app->settings_open;
            if (app->settings_open) app->chat_open = false;
        }
        break;

    case UI_ACTION_HOME_LOCAL:
        app_start_local(app);
        break;

    case UI_ACTION_HOME_HOST:
        open_host_modal(app);
        break;

    case UI_ACTION_HOME_JOIN:
        open_join_modal(app);
        break;

    case UI_ACTION_RELAY_EDIT: {
        app->relay_editing = true;
        app->relay_error[0] = '\0';
        int written = snprintf(app->relay_draft, sizeof(app->relay_draft), "%s:%s", app->relay_host, app->relay_port);
        if (written < 0 || (size_t)written >= sizeof(app->relay_draft)) {
            app->relay_draft[0] = '\0';
            written = 0;
        }
        app->relay_draft_len = written;
        break;
    }

    case UI_ACTION_RELAY_SAVE: {
        char host[APP_RELAY_HOST_CAP];
        char port[APP_RELAY_PORT_CAP];
        if (validate_relay_address(app->relay_draft, host, sizeof(host), port, sizeof(port),
                                   app->relay_error, sizeof(app->relay_error))) {
            relay_destroy(app->local_relay);
            app->local_relay = NULL;
            copy_cstr(app->relay_host, sizeof(app->relay_host), host);
            copy_cstr(app->relay_port, sizeof(app->relay_port), port);
            app->relay_editing = false;
            app_save_settings(app);
            app_toast(app, "Relay saved.");
        } else {
            app->relay_editing = true;
        }
        break;
    }

    case UI_ACTION_RELAY_CANCEL:
        app->relay_editing = false;
        app->relay_error[0] = '\0';
        break;

    case UI_ACTION_MODAL_CLOSE:
        if (app->modal != APP_MODAL_SYS) modal_close(app);
        break;

    case UI_ACTION_HOST_SIDE:
        if (app->modal == APP_MODAL_HOST && app->host_stage == APP_HOST_SIDE) {
            if (action->value == CHESS_WHITE || action->value == CHESS_BLACK) {
                app->host_choice = (ChessColor)action->value;
            }
        }
        break;

    case UI_ACTION_HOST_OPEN:
        if (app->modal == APP_MODAL_HOST &&
            (app->host_stage == APP_HOST_SIDE || app->host_stage == APP_HOST_ERROR)) {
            app_clear_notice(app);
            app->host_stage = APP_HOST_CREATING;
            app->system_line[0] = '\0';
            ensure_local_relay(app);
            if (!online_host(app->online, app->relay_host, app->relay_port, app->host_choice)) {
                const char *message = online_message(app->online);
                copy_cstr(app->system_line, sizeof(app->system_line),
                          message[0] ? message : "Couldn't open the room.");
                online_reset(app->online);
                app->host_stage = APP_HOST_ERROR;
            }
        }
        break;

    case UI_ACTION_ROOM_COPY:
        if (app->modal == APP_MODAL_ROOM) {
            const char *code = online_room_code(app->online);
            if (code[0] != '\0') {
                ui_clipboard_set(code);
                app->copy_feedback = 1.7f;
                app_toast(app, "Code copied.");
            }
        }
        break;

    case UI_ACTION_JOIN_SUBMIT:
        if (app->modal == APP_MODAL_JOIN && app->join_stage == APP_JOIN_ENTRY) submit_join(app);
        break;

    case UI_ACTION_JOIN_TRY_AGAIN:
        if (app->modal == APP_MODAL_JOIN && app->join_stage == APP_JOIN_ERROR) {
            app->join_stage = APP_JOIN_ENTRY;
            app->join_len = 0;
            app->join_code[0] = '\0';
            app->join_error[0] = '\0';
        }
        break;

    case UI_ACTION_CONFIRM_RESIGN:
        if (app->modal == APP_MODAL_RESIGN) {
            app->modal = APP_MODAL_NONE;
            if (app->play_mode == APP_PLAY_ONLINE) {
                (void)online_local_resign(app->online);
            } else {
                const Position *pos = app_table_position(app);
                if (pos) (void)game_resign(&app->local_game, pos->side_to_move);
            }
        }
        break;

    case UI_ACTION_CONFIRM_LEAVE:
        if (app->modal == APP_MODAL_LEAVE) {
            app->modal = APP_MODAL_NONE;
            app_go_home(app);
        }
        break;

    case UI_ACTION_SYS_LEAVE:
        if (app->modal == APP_MODAL_SYS) app_go_home(app);
        break;

    case UI_ACTION_SETTINGS_CLOSE:
        app->settings_open = false;
        break;

    case UI_ACTION_SETTINGS_THEME:
        if (action->value == 0 || action->value == 1) {
            app->theme = action->value;
            app_save_settings(app);
        }
        break;

    case UI_ACTION_SETTINGS_BOARD:
        if (action->value >= 0 && action->value < board_theme_count()) {
            app->board_theme = action->value;
            app_save_settings(app);
        }
        break;

    case UI_ACTION_SETTINGS_PIECES:
        if (action->value == 0 || action->value == 1) {
            app->piece_set = action->value;
            app_save_settings(app);
        }
        break;

    case UI_ACTION_SETTINGS_SOUND:
        app->sound_on = !app->sound_on;
        app_save_settings(app);
        break;

    case UI_ACTION_SETTINGS_COORDINATES:
        app->coordinates = !app->coordinates;
        app_save_settings(app);
        break;

    case UI_ACTION_CHAT_CLOSE:
        app->chat_open = false;
        break;

    case UI_ACTION_CHAT_QUICK:
        if (app->chat_open && action->value >= 0 && action->value < 5) {
            (void)online_local_send_chat_quick(app->online, (uint8_t)action->value);
        }
        break;

    case UI_ACTION_CHAT_SEND:
        if (app->chat_open) submit_chat(app);
        break;

    case UI_ACTION_TABLE_PROMOTION:
        if (app->promotion.active) apply_promotion(app, (PieceType)action->value);
        break;

    case UI_ACTION_TABLE_PROMOTION_CANCEL:
        if (app->promotion.active) {
            app->promotion.active = false;
            app->promotion.candidate_count = 0;
        }
        break;

    case UI_ACTION_TABLE_FLIP:
        if (app->screen == APP_SCREEN_TABLE) {
            app->board_flipped = !app->board_flipped;
            app->has_selection = false;
            app->selected = SQUARE_NONE;
            app->drag = (AppDrag){0};
        }
        break;

    case UI_ACTION_TABLE_NAV:
        if (app->screen == APP_SCREEN_TABLE) {
            int live = (int)app_table_ply(app);
            int target = action->value;
            if (target < 0) target = 0;
            if (target > live) target = live;
            app->view_ply = target;
            app->view_follow_live = (target >= live);
            app->has_selection = false;
            app->selected = SQUARE_NONE;
            app->drag = (AppDrag){0};
            app->promotion.active = false;
        }
        break;

    case UI_ACTION_TABLE_RETURN_LIVE:
        if (app->screen == APP_SCREEN_TABLE) {
            app->view_ply = (int)app_table_ply(app);
            app->view_follow_live = true;
        }
        break;

    case UI_ACTION_TABLE_UNDO:
        if (app->screen == APP_SCREEN_TABLE && app->play_mode == APP_PLAY_LOCAL &&
            app_table_live(app) && game_undo(&app->local_game)) {
            app->has_selection = false;
            app->selected = SQUARE_NONE;
            app->promotion.active = false;
            app->view_ply = (int)app_table_ply(app);
            app->view_follow_live = true;
        }
        break;

    case UI_ACTION_TABLE_DRAW:
        if (app->screen == APP_SCREEN_TABLE && app_table_live(app) && app_table_result(app) == GAME_RESULT_NONE) {
            if (app->play_mode == APP_PLAY_LOCAL) {
                (void)game_agree_draw(&app->local_game);
            } else {
                (void)online_local_offer_draw(app->online);
            }
        }
        break;

    case UI_ACTION_TABLE_CLAIM:
        if (app->screen == APP_SCREEN_TABLE && app_table_live(app)) {
            if (app->play_mode == APP_PLAY_LOCAL) {
                (void)game_claim_draw(&app->local_game);
            } else {
                (void)online_local_claim_draw(app->online);
            }
        }
        break;

    case UI_ACTION_TABLE_ACCEPT_DRAW:
        if (app->play_mode == APP_PLAY_ONLINE) (void)online_local_respond_draw(app->online, true);
        break;

    case UI_ACTION_TABLE_DECLINE_DRAW:
        if (app->play_mode == APP_PLAY_ONLINE) (void)online_local_respond_draw(app->online, false);
        break;

    case UI_ACTION_TABLE_RESIGN:
        if (app->screen == APP_SCREEN_TABLE && app->modal == APP_MODAL_NONE &&
            app_table_live(app) && app_table_result(app) == GAME_RESULT_NONE) {
            app->modal = APP_MODAL_RESIGN;
        }
        break;

    case UI_ACTION_TABLE_LEAVE:
        if (app->screen == APP_SCREEN_TABLE) {
            bool ongoing = app_table_result(app) == GAME_RESULT_NONE;
            if (app->play_mode == APP_PLAY_ONLINE) {
                if (ongoing) app->modal = APP_MODAL_LEAVE;
                else app_go_home(app);
            } else {
                if (ongoing && app->local_game.count > 0) app->modal = APP_MODAL_LEAVE;
                else app_go_home(app);
            }
        }
        break;

    case UI_ACTION_TABLE_REMATCH:
        if (app->screen == APP_SCREEN_TABLE && app_table_result(app) != GAME_RESULT_NONE) {
            if (app->play_mode == APP_PLAY_ONLINE) {
                (void)online_local_request_rematch(app->online);
            } else if (game_init(&app->local_game)) {
                app_reset_table_state(app);
                app_clear_notice(app);
            }
        }
        break;

    case UI_ACTION_TABLE_ACCEPT_REMATCH:
        if (app->play_mode == APP_PLAY_ONLINE) (void)online_local_respond_rematch(app->online, true);
        break;

    case UI_ACTION_TABLE_DECLINE_REMATCH:
        if (app->play_mode == APP_PLAY_ONLINE) (void)online_local_respond_rematch(app->online, false);
        break;

    default:
        break;
    }
}

bool app_init(App *app, const char *settings_path)
{
    *app = (App){0};
    app->screen = APP_SCREEN_HOME;
    app->play_mode = APP_PLAY_LOCAL;
    app->last_mouse_x = -1.0f;
    app->last_mouse_y = -1.0f;
    app->host_choice = CHESS_WHITE;
    app->selected = SQUARE_NONE;
    app->sound_request = -1;
    if (settings_path) copy_cstr(app->settings_path, sizeof(app->settings_path), settings_path);
    app_load_settings(app);

    app->online = online_create();
    if (!app->online) return false;
    return true;
}

void app_shutdown(App *app)
{
    if (!app) return;
    online_destroy(app->online);
    app->online = NULL;
    relay_destroy(app->local_relay);
    app->local_relay = NULL;
}

static void handle_pointer(App *app, const UiInput *input)
{
    bool overlays_block_board = (app->modal != APP_MODAL_NONE) || app->settings_open;

    /* Right-button board annotations (allowed in preview and game over). */
    if (app->screen == APP_SCREEN_TABLE && !overlays_block_board && !app->promotion.active) {
        if (input->mouse_right_pressed) {
            Square sq = SQUARE_NONE;
            if (ui_board_square_at(app, input->mouse_x, input->mouse_y, &sq)) {
                app->annot_dragging = true;
                app->annot_from = sq;
                app->annot_to = sq;
            }
        } else if (app->annot_dragging && input->mouse_right_down) {
            Square sq = SQUARE_NONE;
            if (ui_board_square_at(app, input->mouse_x, input->mouse_y, &sq)) {
                app->annot_to = sq;
            }
        } else if (app->annot_dragging && input->mouse_right_released) {
            Square from = app->annot_from;
            Square to = app->annot_to;
            app->annot_dragging = false;
            if (SQUARE_IS_VALID(from)) {
                if (to == from) add_annotation(app, APP_ANNOT_CIRCLE, from, SQUARE_NONE);
                else if (SQUARE_IS_VALID(to)) add_annotation(app, APP_ANNOT_ARROW, from, to);
            }
        }
    }

    if (input->mouse_pressed) {
        UiAction action = ui_hit_test(input->mouse_x, input->mouse_y, app);
        if (action.type == UI_ACTION_TABLE_SQUARE) {
            handle_board_press(app, action.square);
        } else {
            if (app->promotion.active && action.type != UI_ACTION_TABLE_PROMOTION) {
                /* Any click outside the promotion column cancels it. */
                app->promotion.active = false;
                app->promotion.candidate_count = 0;
                if (action.type == UI_ACTION_NONE || action.type == UI_ACTION_TABLE_PROMOTION_CANCEL) return;
            }
            handle_action(app, &action);
        }
    }

    if (app->drag.active) {
        if (input->mouse_down) update_drag(app, input);
        if (input->mouse_released) finish_drag(app, input);
    }
}

void app_update(App *app, float dt)
{
    UiInput input = ui_poll_input();
    app->last_mouse_x = input.mouse_x;
    app->last_mouse_y = input.mouse_y;

    if (app->notice[0] != '\0' && app->notice_remaining > 0.0f) {
        app->notice_remaining -= dt;
        if (app->notice_remaining <= 0.0f) {
            app->notice_remaining = 0.0f;
            app->notice[0] = '\0';
        }
    }
    if (app->copy_feedback > 0.0f) {
        app->copy_feedback -= dt;
        if (app->copy_feedback < 0.0f) app->copy_feedback = 0.0f;
    }

    if (app->local_relay) relay_poll(app->local_relay);

    OnlineState state = online_state(app->online);
    if (state != ONLINE_IDLE && state != ONLINE_FAILED) online_poll(app->online);

    update_transitions(app);

    handle_keyboard_input(app, &input);
    handle_pointer(app, &input);
}

bool app_table_is_online(const App *app)
{
    return app_table_is_online_impl(app);
}

bool app_table_online_failed(const App *app)
{
    return app->screen == APP_SCREEN_TABLE &&
           app->play_mode == APP_PLAY_ONLINE &&
           online_state(app->online) == ONLINE_FAILED;
}

const Position *app_table_position(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_position(app->online);
    return &app->local_game.plies[app->local_game.count].pos;
}

bool app_table_position_at(const App *app, size_t ply, Position *out)
{
    if (!out) return false;
    if (app->play_mode == APP_PLAY_ONLINE) return online_position_at(app->online, ply, out);
    if (ply > app->local_game.count) return false;
    *out = app->local_game.plies[ply].pos;
    return true;
}

const Position *app_view_position(const App *app)
{
    size_t live = app_table_ply(app);
    if ((size_t)app->view_ply >= live) return app_table_position(app);
    static Position scratch; /* single-threaded UI process; copied immediately by callers */
    if (app_table_position_at(app, (size_t)app->view_ply, &scratch)) return &scratch;
    return app_table_position(app);
}

size_t app_table_ply(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_ply(app->online);
    return app->local_game.count;
}

GameResult app_table_result(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_result(app->online);
    return app->local_game.result;
}

GameEndReason app_table_end_reason(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_end_reason(app->online);
    return app->local_game.end_reason;
}

GameEndReason app_table_claimable_draw(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_claimable_draw(app->online);
    return game_claimable_draw(&app->local_game);
}

void app_table_reason_text(const App *app, char *out, size_t cap)
{
    if (!out || cap == 0) return;
    GameResult result = app_table_result(app);
    GameEndReason reason = app_table_end_reason(app);
    const char *text = "";
    switch (reason) {
    case GAME_END_CHECKMATE: text = "Checkmate"; break;
    case GAME_END_STALEMATE: text = "Stalemate"; break;
    case GAME_END_INSUFFICIENT_MATERIAL: text = "Insufficient material"; break;
    case GAME_END_SEVENTYFIVE_MOVES: text = "75-move rule"; break;
    case GAME_END_FIVEFOLD_REPETITION: text = "Fivefold repetition"; break;
    case GAME_END_FIFTY_MOVES_CLAIM: text = "Fifty-move rule"; break;
    case GAME_END_THREEFOLD_REPETITION_CLAIM: text = "Threefold repetition"; break;
    case GAME_END_AGREEMENT: text = "Draw agreed"; break;
    case GAME_END_RESIGNATION:
        text = (result == GAME_RESULT_WHITE_WINS) ? "Black resigned" : "White resigned";
        break;
    case GAME_END_TIMEOUT:
        text = (result == GAME_RESULT_WHITE_WINS) ? "Black ran out of time" : "White ran out of time";
        break;
    case GAME_END_NONE:
    default:
        text = "";
        break;
    }
    copy_cstr(out, cap, text);
}

ChessColor app_table_local_color(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_local_color(app->online);
    return CHESS_WHITE;
}

bool app_table_local_can_move(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_local_can_move(app->online);
    return app->local_game.result == GAME_RESULT_NONE && app->local_game.count < CHESS_MAX_PLIES;
}

bool app_table_in_check(const App *app)
{
    const Position *pos = app_table_position(app);
    return pos && position_in_check(pos, pos->side_to_move);
}

bool app_table_view_in_check(const App *app)
{
    const Position *pos = app_view_position(app);
    return pos && position_in_check(pos, pos->side_to_move);
}

size_t app_table_legal_moves(const App *app, Move *out, size_t cap)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_legal_moves(app->online, out, cap);
    return game_legal_moves(&app->local_game, out, cap);
}

size_t app_table_san_count(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_san_count(app->online);
    return app->local_game.count;
}

size_t app_table_san_first_ply(const App *app)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_san_first_ply(app->online);
    return 1;
}

bool app_table_san_at(const App *app, size_t index, char *out, size_t cap)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_san_at(app->online, index, out, cap);
    return game_ply_san(&app->local_game, index + 1, out, cap);
}

bool app_table_san_for_ply(const App *app, size_t ply, char *out, size_t cap)
{
    if (!out || cap == 0 || ply == 0) return false;
    size_t first = app_table_san_first_ply(app);
    if (ply < first) return false;
    return app_table_san_at(app, ply - first, out, cap);
}

bool app_table_last_move(const App *app, Square *from, Square *to)
{
    if (app->play_mode == APP_PLAY_ONLINE) return online_last_move(app->online, from, to);
    if (app->local_game.count == 0) return false;
    Move move = app->local_game.plies[app->local_game.count].move;
    if (!SQUARE_IS_VALID(move.from) || !SQUARE_IS_VALID(move.to)) return false;
    if (from) *from = move.from;
    if (to) *to = move.to;
    return true;
}

bool app_table_last_move_at(const App *app, size_t ply, Square *from, Square *to)
{
    if (ply == 0) return false;
    if (app->play_mode == APP_PLAY_ONLINE) return online_move_at(app->online, ply, from, to);
    if (ply > app->local_game.count) return false;
    Move move = app->local_game.plies[ply].move;
    if (!SQUARE_IS_VALID(move.from) || !SQUARE_IS_VALID(move.to)) return false;
    if (from) *from = move.from;
    if (to) *to = move.to;
    return true;
}

ChessColor app_board_bottom_color(const App *app)
{
    if (app->play_mode == APP_PLAY_LOCAL) {
        return app->board_flipped ? CHESS_BLACK : CHESS_WHITE;
    }

    const Position *pos = app_table_position(app);
    ChessColor local = pos ? online_local_color(app->online) : CHESS_WHITE;
    return app->board_flipped ? (ChessColor)(local ^ 1u) : local;
}

bool app_table_clock_active(const App *app)
{
    return app->play_mode == APP_PLAY_ONLINE && online_clock_active(app->online);
}

bool app_table_clock_running(const App *app, ChessColor *out)
{
    if (app->play_mode != APP_PLAY_ONLINE) return false;
    return online_clock_running_color(app->online, out);
}

uint32_t app_table_clock_ms(const App *app, ChessColor color)
{
    if (app->play_mode != APP_PLAY_ONLINE) return 0;
    return online_clock_remaining_ms(app->online, color);
}

const char *app_room_code(const App *app)
{
    if (app->play_mode != APP_PLAY_ONLINE) return "";
    return online_room_code(app->online);
}

bool app_table_live(const App *app)
{
    return (size_t)app->view_ply >= app_table_ply(app);
}
