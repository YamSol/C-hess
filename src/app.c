#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net/net.h"
#include "ui/ui.h"

static const char ROOM_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

static void copy_cstr(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t len = strlen(src);
    if (len >= cap) len = cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void init_relay_config(App *app)
{
    copy_cstr(app->relay_host, sizeof(app->relay_host), "127.0.0.1");
    copy_cstr(app->relay_port, sizeof(app->relay_port), "7777");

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

/*
 * The player executable can act as relay and player at once. When hosting
 * through a loopback relay address and nobody is listening there yet, bind the
 * port in-process. If another instance already owns the port, just use it.
 */
static void ensure_local_relay(App *app)
{
    if (app->local_relay) return;
    if (!relay_host_is_loopback(app->relay_host)) return;

    uint16_t port = 0;
    if (!relay_parse_port(app->relay_port, &port)) return;
    if (relay_accepts_connections(app->relay_host, app->relay_port)) return;

    char error[160];
    app->local_relay = relay_create(port, error, sizeof(error));
    if (!app->local_relay) {
        fprintf(stderr, "c-hess: could not start local relay: %s\n", error);
    }
}

static void app_clear_notice(App *app)
{
    app->notice[0] = '\0';
    app->notice_remaining = 0.0f;
}

static void app_show_notice(App *app, const char *text, float seconds)
{
    (void)snprintf(app->notice, sizeof(app->notice), "%s", text);
    app->notice_remaining = seconds;
}

static void app_show_error(App *app, const char *text)
{
    app_show_notice(app, text, -1.0f);
}

static void app_reset_table_state(App *app)
{
    app->has_selection = false;
    app->selected = SQUARE_NONE;
    app->promotion = (AppPromotion){0};
    app->confirm_leave = false;
    app->confirm_resign = false;
}

static void app_go_menu(App *app)
{
    online_reset(app->online);
    app->screen = APP_SCREEN_MENU;
    app->play_mode = APP_PLAY_LOCAL;
    app_reset_table_state(app);
    app->board_flipped = false;
    app->join_len = 0;
    app->join_code[0] = '\0';
    app_clear_notice(app);
}

static void app_start_local(App *app)
{
    online_reset(app->online);
    if (!game_init(&app->local_game)) {
        app_show_error(app, "Could not start a new game.");
        return;
    }
    app->screen = APP_SCREEN_TABLE;
    app->play_mode = APP_PLAY_LOCAL;
    app_reset_table_state(app);
    app->board_flipped = false;
    app_clear_notice(app);
}

static void app_open_host_lobby(App *app)
{
    online_reset(app->online);
    app->screen = APP_SCREEN_HOST_LOBBY;
    app->play_mode = APP_PLAY_LOCAL;
    app->host_choice = CHESS_WHITE;
    app_reset_table_state(app);
    app->board_flipped = false;
    app_clear_notice(app);
}

static void app_open_join_lobby(App *app)
{
    online_reset(app->online);
    app->screen = APP_SCREEN_JOIN_LOBBY;
    app->play_mode = APP_PLAY_LOCAL;
    app->join_len = 0;
    app->join_code[0] = '\0';
    app_reset_table_state(app);
    app->board_flipped = false;
    app_clear_notice(app);
}

static void app_enter_online_table(App *app)
{
    app->screen = APP_SCREEN_TABLE;
    app->play_mode = APP_PLAY_ONLINE;
    app_reset_table_state(app);
    app->board_flipped = false;
    app_clear_notice(app);
}

bool app_init(App *app)
{
    *app = (App){0};
    app->screen = APP_SCREEN_MENU;
    app->play_mode = APP_PLAY_LOCAL;
    app->menu_selected = APP_MENU_LOCAL;
    app->last_mouse_x = -1.0f;
    app->last_mouse_y = -1.0f;
    app->host_choice = CHESS_WHITE;
    app->selected = SQUARE_NONE;
    init_relay_config(app);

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

static void update_menu(App *app, const UiInput *input, bool mouse_moved, float dt)
{
    UiAction hover = ui_hit_test(input->mouse_x, input->mouse_y, app);
    if (mouse_moved && hover.type == UI_ACTION_MENU_ITEM) {
        app->menu_selected = hover.value;
    }

    if (input->key_up) app->menu_selected = (app->menu_selected + APP_MENU_COUNT - 1) % APP_MENU_COUNT;
    if (input->key_down) app->menu_selected = (app->menu_selected + 1) % APP_MENU_COUNT;

    int chosen = -1;
    if (input->key_confirm) chosen = app->menu_selected;
    if (input->mouse_clicked && hover.type == UI_ACTION_MENU_ITEM) {
        app->menu_selected = hover.value;
        chosen = hover.value;
    }

    if (input->key_back) {
        app->should_close = true;
        return;
    }

    if (chosen == APP_MENU_LOCAL) {
        app_start_local(app);
        return;
    }
    if (chosen == APP_MENU_HOST) {
        app_open_host_lobby(app);
        return;
    }
    if (chosen == APP_MENU_JOIN) {
        app_open_join_lobby(app);
        return;
    }
    if (chosen == APP_MENU_QUIT) {
        app->should_close = true;
        return;
    }

    float step = dt * 14.0f;
    if (step > 1.0f) step = 1.0f;
    for (int i = 0; i < APP_MENU_COUNT; ++i) {
        float target = (app->menu_selected == i) ? 1.0f : 0.0f;
        app->menu_mix[i] += (target - app->menu_mix[i]) * step;
    }
}

static void update_host_lobby(App *app, const UiInput *input)
{
    OnlineState state = online_state(app->online);
    if (state == ONLINE_HOST_PLAYING) {
        app_enter_online_table(app);
        return;
    }
    if (state == ONLINE_FAILED) {
        app_show_error(app, online_message(app->online));
        online_reset(app->online);
        state = ONLINE_IDLE;
    }

    UiAction action = {0};
    if (input->mouse_clicked) action = ui_hit_test(input->mouse_x, input->mouse_y, app);
    if (input->key_back) {
        online_reset(app->online);
        app_go_menu(app);
        return;
    }
    if (input->key_confirm && state == ONLINE_IDLE) {
        action.type = UI_ACTION_HOST_OPEN_ROOM;
    }

    switch (action.type) {
    case UI_ACTION_HOST_COLOR:
        if (state == ONLINE_IDLE && (action.value == CHESS_WHITE || action.value == CHESS_BLACK)) {
            app->host_choice = (ChessColor)action.value;
            app_clear_notice(app);
        }
        break;

    case UI_ACTION_HOST_OPEN_ROOM:
        if (state == ONLINE_IDLE) {
            app_clear_notice(app);
            ensure_local_relay(app);
            if (!online_host(app->online, app->relay_host, app->relay_port, app->host_choice)) {
                const char *message = online_message(app->online);
                app_show_error(app, message[0] ? message : "Could not reach the relay.");
                online_reset(app->online);
            }
        }
        break;

    case UI_ACTION_HOST_CANCEL:
        if (state != ONLINE_IDLE) {
            online_reset(app->online);
            app_clear_notice(app);
        }
        break;

    case UI_ACTION_LOBBY_BACK:
        online_reset(app->online);
        app_go_menu(app);
        return;

    default:
        break;
    }
}

static void update_join_lobby(App *app, const UiInput *input)
{
    OnlineState state = online_state(app->online);
    if (state == ONLINE_GUEST_PLAYING) {
        app_enter_online_table(app);
        return;
    }
    if (state == ONLINE_FAILED) {
        app_show_error(app, online_message(app->online));
        online_reset(app->online);
        state = ONLINE_IDLE;
    }

    UiAction action = {0};
    if (input->mouse_clicked) action = ui_hit_test(input->mouse_x, input->mouse_y, app);

    if (input->key_back || action.type == UI_ACTION_LOBBY_BACK) {
        online_reset(app->online);
        app_go_menu(app);
        return;
    }

    if (state == ONLINE_CONNECTING) return;

    bool changed = false;
    if (input->key_backspace && app->join_len > 0) {
        --app->join_len;
        app->join_code[app->join_len] = '\0';
        changed = true;
    }
    for (int i = 0; i < input->typed_count && app->join_len < APP_CODE_LEN; ++i) {
        char c = input->typed[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (strchr(ROOM_ALPHABET, c) != NULL) {
            app->join_code[app->join_len++] = c;
            app->join_code[app->join_len] = '\0';
            changed = true;
        }
    }
    if (changed) app_clear_notice(app);

    if (input->key_confirm) action.type = UI_ACTION_JOIN_SUBMIT;

    if (action.type == UI_ACTION_JOIN_CLEAR) {
        app->join_len = 0;
        app->join_code[0] = '\0';
        app_clear_notice(app);
        return;
    }

    if (action.type == UI_ACTION_JOIN_SUBMIT && app->join_len == APP_CODE_LEN) {
        app_clear_notice(app);
        if (!online_join(app->online, app->relay_host, app->relay_port, app->join_code)) {
            const char *message = online_message(app->online);
            app_show_error(app, message[0] ? message : "Could not reach the relay.");
            online_reset(app->online);
        }
    }
}

static bool apply_table_move(App *app, Move move)
{
    app->promotion.active = false;
    app->promotion.candidate_count = 0;
    app->has_selection = false;
    app->selected = SQUARE_NONE;
    app->confirm_resign = false;
    app->confirm_leave = false;

    bool ok;
    if (app->play_mode == APP_PLAY_LOCAL) {
        ok = game_play(&app->local_game, move);
    } else {
        ok = online_local_play(app->online, move);
    }

    if (!ok) {
        app_show_notice(app, "That move was not accepted.", 2.5f);
    } else {
        app_clear_notice(app);
    }
    return ok;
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
    if (found) {
        (void)apply_table_move(app, chosen);
    } else {
        app->promotion.active = false;
        app_show_notice(app, "Choose a knight, bishop, rook, or queen.", 2.5f);
    }
}

static void handle_board_click(App *app, Square square)
{
    app->confirm_resign = false;
    app->confirm_leave = false;

    const Position *pos = app_table_position(app);
    if (!pos || !app_table_local_can_move(app)) return;

    ChessColor us = pos->side_to_move;

    if (app->has_selection) {
        Move legal[CHESS_MAX_MOVES];
        size_t count = app_table_legal_moves(app, legal, CHESS_MAX_MOVES);
        Move candidates[4];
        int candidate_count = 0;
        for (size_t i = 0; i < count; ++i) {
            if (legal[i].from == app->selected && legal[i].to == square && candidate_count < 4) {
                candidates[candidate_count++] = legal[i];
            }
        }

        if (candidate_count > 0) {
            if (candidate_count == 1) {
                (void)apply_table_move(app, candidates[0]);
            } else {
                app->promotion.active = true;
                app->promotion.from = app->selected;
                app->promotion.to = square;
                app->promotion.candidate_count = candidate_count;
                for (int i = 0; i < candidate_count; ++i) app->promotion.candidates[i] = candidates[i];
                app->has_selection = false;
                app_clear_notice(app);
            }
            return;
        }

        if (square == app->selected) {
            app->has_selection = false;
            return;
        }

        Piece target = pos->board[square];
        if (target != PIECE_EMPTY && PIECE_COLOR(target) == us) {
            app->selected = square;
            app_clear_notice(app);
            return;
        }

        app->has_selection = false;
        return;
    }

    Piece target = pos->board[square];
    if (target != PIECE_EMPTY && PIECE_COLOR(target) == us) {
        app->has_selection = true;
        app->selected = square;
        app_clear_notice(app);
    }
}

static void update_table(App *app, const UiInput *input)
{
    bool online_mode = app->play_mode == APP_PLAY_ONLINE;

    if (online_mode && online_state(app->online) == ONLINE_FAILED) {
        if (input->key_confirm || input->key_back) {
            app_go_menu(app);
            return;
        }
        UiAction action = {0};
        if (input->mouse_clicked) action = ui_hit_test(input->mouse_x, input->mouse_y, app);
        if (action.type == UI_ACTION_TABLE_RETURN_MENU) {
            app_go_menu(app);
        }
        return;
    }

    if (app->promotion.active) {
        if (input->key_back) {
            app->promotion.active = false;
            app->has_selection = false;
            return;
        }
        if (input->mouse_clicked) {
            UiAction action = ui_hit_test(input->mouse_x, input->mouse_y, app);
            if (action.type == UI_ACTION_PROMOTION) {
                apply_promotion(app, (PieceType)action.value);
            }
        }
        return;
    }

    if (input->key_back) {
        if (app->has_selection) {
            app->has_selection = false;
        } else {
            app->confirm_leave = false;
            app->confirm_resign = false;
        }
        return;
    }

    UiAction action = {0};
    if (input->mouse_clicked) action = ui_hit_test(input->mouse_x, input->mouse_y, app);

    if (action.type != UI_ACTION_NONE &&
        action.type != UI_ACTION_TABLE_RESIGN &&
        action.type != UI_ACTION_TABLE_LEAVE) {
        app->confirm_resign = false;
        app->confirm_leave = false;
    }

    switch (action.type) {
    case UI_ACTION_TABLE_SQUARE:
        handle_board_click(app, action.square);
        break;

    case UI_ACTION_TABLE_UNDO:
        if (!online_mode && game_undo(&app->local_game)) {
            app->has_selection = false;
            app->promotion.active = false;
            app_clear_notice(app);
        }
        break;

    case UI_ACTION_TABLE_NEW_GAME:
        if (!online_mode && game_init(&app->local_game)) {
            app_reset_table_state(app);
            app_clear_notice(app);
        }
        break;

    case UI_ACTION_TABLE_FLIP:
        app->board_flipped = !app->board_flipped;
        break;

    case UI_ACTION_TABLE_LEAVE: {
        bool ongoing = app_table_result(app) == GAME_RESULT_NONE;
        bool needs_confirm = online_mode ? ongoing : (app->local_game.count > 0 && ongoing);
        if (needs_confirm && !app->confirm_leave) {
            app->confirm_leave = true;
            app->confirm_resign = false;
            app_show_notice(app, "Click LEAVE again to fold the table.", 3.0f);
        } else {
            app_go_menu(app);
            return;
        }
        break;
    }

    case UI_ACTION_TABLE_OFFER_DRAW:
        if (online_mode) {
            if (online_local_offer_draw(app->online)) {
                app_clear_notice(app);
            } else {
                app_show_notice(app, "A draw cannot be offered right now.", 2.5f);
            }
        }
        break;

    case UI_ACTION_TABLE_ACCEPT_DRAW:
        if (online_mode && online_local_respond_draw(app->online, true)) app_clear_notice(app);
        break;

    case UI_ACTION_TABLE_DECLINE_DRAW:
        if (online_mode && online_local_respond_draw(app->online, false)) app_clear_notice(app);
        break;

    case UI_ACTION_TABLE_CLAIM_DRAW:
        if (online_mode) {
            if (online_local_claim_draw(app->online)) app_clear_notice(app);
        } else if (game_claim_draw(&app->local_game)) {
            app->has_selection = false;
            app_clear_notice(app);
        }
        break;

    case UI_ACTION_TABLE_RESIGN:
        if (online_mode) {
            if (!app->confirm_resign) {
                app->confirm_resign = true;
                app->confirm_leave = false;
                app_show_notice(app, "Click RESIGN again to concede the game.", 3.0f);
            } else {
                app->confirm_resign = false;
                if (online_local_resign(app->online)) app_clear_notice(app);
            }
        }
        break;

    case UI_ACTION_TABLE_REQUEST_REMATCH:
        if (online_mode && online_local_request_rematch(app->online)) app_clear_notice(app);
        break;

    case UI_ACTION_TABLE_ACCEPT_REMATCH:
        if (online_mode && online_local_respond_rematch(app->online, true)) {
            app_reset_table_state(app);
            app_clear_notice(app);
        }
        break;

    case UI_ACTION_TABLE_DECLINE_REMATCH:
        if (online_mode && online_local_respond_rematch(app->online, false)) app_clear_notice(app);
        break;

    case UI_ACTION_TABLE_RESYNC:
        if (online_mode && online_local_request_resync(app->online)) app_clear_notice(app);
        break;

    default:
        break;
    }
}

void app_update(App *app, float dt)
{
    UiInput input = ui_poll_input();
    bool mouse_moved = input.mouse_x != app->last_mouse_x || input.mouse_y != app->last_mouse_y;
    app->last_mouse_x = input.mouse_x;
    app->last_mouse_y = input.mouse_y;

    if (app->notice[0] != '\0' && app->notice_remaining > 0.0f) {
        app->notice_remaining -= dt;
        if (app->notice_remaining <= 0.0f) {
            app->notice_remaining = 0.0f;
            app->notice[0] = '\0';
            app->confirm_leave = false;
            app->confirm_resign = false;
        }
    }

    if (app->local_relay) relay_poll(app->local_relay);

    if (app->screen != APP_SCREEN_MENU) {
        OnlineState state = online_state(app->online);
        if (state != ONLINE_IDLE && state != ONLINE_FAILED) online_poll(app->online);
    }

    switch (app->screen) {
    case APP_SCREEN_MENU:
        update_menu(app, &input, mouse_moved, dt);
        break;
    case APP_SCREEN_HOST_LOBBY:
        update_host_lobby(app, &input);
        break;
    case APP_SCREEN_JOIN_LOBBY:
        update_join_lobby(app, &input);
        break;
    case APP_SCREEN_TABLE:
        update_table(app, &input);
        break;
    }
}

bool app_table_is_online(const App *app)
{
    return app->play_mode == APP_PLAY_ONLINE;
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

ChessColor app_board_bottom_color(const App *app)
{
    if (app->play_mode == APP_PLAY_LOCAL) {
        return app->board_flipped ? CHESS_BLACK : CHESS_WHITE;
    }

    const Position *pos = app_table_position(app);
    ChessColor local = pos ? online_local_color(app->online) : CHESS_WHITE;
    return app->board_flipped ? (ChessColor)(local ^ 1u) : local;
}
