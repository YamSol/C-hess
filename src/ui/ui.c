#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "icons.h"
#include "protocol/protocol.h"
#include "theme.h"

#define PANEL_X UI_RAIL_X
#define PANEL_Y (UI_RAIL_Y + 94.0f)
#define PANEL_W UI_RAIL_W
#define PANEL_H 372.0f
#define PANEL_BOTTOM (PANEL_Y + PANEL_H)
#define BODY_TOP (PANEL_Y + 42.0f)
#define PREVIEW_BAR_H 34.0f

struct Ui {
    UiAssets assets;
};

/* ---------- primitives ---------- */

static bool point_in(float x, float y, Rectangle r)
{
    return x >= r.x && y >= r.y && x < r.x + r.width && y < r.y + r.height;
}

static void round_rect(float x, float y, float w, float h, float r, Color color)
{
    if (w <= 0.0f || h <= 0.0f) return;
    float min_side = fminf(w, h);
    float roundness = (min_side > 0.0f) ? (2.0f * r / min_side) : 0.0f;
    if (roundness > 1.0f) roundness = 1.0f;
    if (r <= 0.2f) roundness = 0.0f;
    DrawRectangleRounded((Rectangle){x, y, w, h}, roundness, 8, color);
}

static void panel_box(float x, float y, float w, float h, float r, Color fill, Color border)
{
    round_rect(x, y, w, h, r, border);
    round_rect(x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, fmaxf(r - 1.0f, 0.0f), fill);
}

static void draw_text(Font font, const char *text, float x, float y, float size, Color color)
{
    DrawTextEx(font, text, (Vector2){x, y}, size, 0.0f, color);
}

static void draw_text_spacing(Font font, const char *text, float x, float y, float size, float spacing, Color color)
{
    DrawTextEx(font, text, (Vector2){x, y}, size, spacing, color);
}

static float text_width(Font font, const char *text, float size)
{
    return MeasureTextEx(font, text, size, 0.0f).x;
}

static void draw_text_vcenter(Font font, const char *text, float x, float cy, float size, Color color)
{
    draw_text(font, text, x, cy - size * 0.62f, size, color);
}

static void draw_text_centered(Font font, const char *text, float cx, float cy, float size, Color color)
{
    float w = text_width(font, text, size);
    draw_text_vcenter(font, text, cx - w * 0.5f, cy, size, color);
}

static void draw_text_right(Font font, const char *text, float right_x, float cy, float size, Color color)
{
    float w = text_width(font, text, size);
    draw_text_vcenter(font, text, right_x - w, cy, size, color);
}

static Color color_alpha(Color c, float alpha)
{
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    c.a = (unsigned char)((float)c.a * alpha);
    return c;
}

static void draw_spinner(float cx, float cy, float radius, Color color)
{
    float start = (float)(GetTime() * 240.0);
    DrawRing((Vector2){cx, cy}, radius - 1.6f, radius, start, start + 265.0f, 20, color);
}

static void ui_clipboard_set_impl(const char *text)
{
    SetClipboardText(text ? text : "");
}

static const char *ui_clipboard_get_impl(void)
{
    return GetClipboardText();
}

/* ---------- shared geometry ---------- */

static Rectangle home_action_rect(int index)
{
    return (Rectangle){UI_HOME_X, 328.5f + (float)index * 62.0f, UI_HOME_W, 54.0f};
}

static Rectangle top_gear_rect(void)
{
    return (Rectangle){1220.0f, 8.0f, 36.0f, 36.0f};
}

static Rectangle top_chat_rect(void)
{
    return (Rectangle){1182.0f, 8.0f, 36.0f, 36.0f};
}

static Rectangle top_brand_rect(void)
{
    return (Rectangle){20.0f, 8.0f, 150.0f, 36.0f};
}

static Rectangle relay_input_rect(void)
{
    return (Rectangle){504.0f, 524.5f, 180.0f, 30.0f};
}

static Rectangle relay_save_rect(void)
{
    return (Rectangle){692.0f, 525.5f, 54.0f, 28.0f};
}

static Rectangle relay_cancel_rect(void)
{
    return (Rectangle){752.0f, 525.5f, 54.0f, 28.0f};
}

static Rectangle preview_return_rect(void)
{
    return (Rectangle){986.0f, BODY_TOP + 4.0f, 94.0f, 26.0f};
}

typedef struct {
    Rectangle rect;
    UiIcon icon;
    bool half;
    UiActionType action;
    int value;
    bool enabled;
} UiControl;

static int table_controls(const App *app, UiControl out[8])
{
    int count = 0;
    bool online = app_table_is_online(app);
    bool over = app_table_result(app) != GAME_RESULT_NONE;
    bool live = app_table_live(app);
    size_t ply = app_table_ply(app);
    int view = app->view_ply;
    bool clickable = !app->settings_open;

    float x0 = PANEL_X + 8.0f;
    float y0 = PANEL_Y + 6.0f;
    float w = 34.0f;
    float h = 32.0f;
    float gap = 2.0f;

#define ADD_CTRL(icon_, half_, action_, value_, enabled_)                         \
    do {                                                                          \
        UiControl *c_ = &out[count];                                              \
        c_->rect = (Rectangle){x0 + (float)count * (w + gap), y0, w, h};          \
        c_->icon = (icon_);                                                       \
        c_->half = (half_);                                                       \
        c_->action = (action_);                                                   \
        c_->value = (value_);                                                     \
        c_->enabled = clickable && (enabled_);                                    \
        ++count;                                                                  \
    } while (0)

    ADD_CTRL(UI_ICON_FLIP, false, UI_ACTION_TABLE_FLIP, 0, true);
    ADD_CTRL(UI_ICON_NAV_FIRST, false, UI_ACTION_TABLE_NAV, 0, view > 0);
    ADD_CTRL(UI_ICON_NAV_PREV, false, UI_ACTION_TABLE_NAV, view - 1, view > 0);
    ADD_CTRL(UI_ICON_NAV_NEXT, false, UI_ACTION_TABLE_NAV, view + 1, (size_t)view < ply);
    ADD_CTRL(UI_ICON_NAV_LAST, false, UI_ACTION_TABLE_NAV, (int)ply, (size_t)view < ply);

    if (!over) {
        if (!online) {
            bool can_undo = live && app_table_result(app) == GAME_RESULT_NONE && app->local_game.count > 0;
            ADD_CTRL(UI_ICON_TAKEBACK, false, UI_ACTION_TABLE_UNDO, 0, can_undo);
        }
        bool draw_enabled;
        bool resign_enabled;
        if (online) {
            draw_enabled = live && !online_move_pending(app->online) && !online_awaiting_snapshot(app->online) &&
                           !online_draw_offered_to_local(app->online) && !online_draw_offer_pending(app->online);
            resign_enabled = live && !online_awaiting_snapshot(app->online);
        } else {
            draw_enabled = live;
            resign_enabled = live;
        }
        ADD_CTRL(UI_ICON_HALF, true, UI_ACTION_TABLE_DRAW, 0, draw_enabled);
        ADD_CTRL(UI_ICON_FLAG, false, UI_ACTION_TABLE_RESIGN, 0, resign_enabled);
    }
#undef ADD_CTRL
    return count;
}

typedef enum {
    FOOTER_NONE = 0,
    FOOTER_CLAIM,
    FOOTER_PENDING,
    FOOTER_DRAW_SENT,
    FOOTER_DRAW_OFFERED
} FooterKind;

typedef struct {
    FooterKind kind;
    float height;
    Rectangle claim;
    Rectangle decline;
    Rectangle accept;
} FooterLayout;

static FooterLayout footer_layout(const App *app, bool preview)
{
    FooterLayout f;
    memset(&f, 0, sizeof(f));
    if (preview || app_table_result(app) != GAME_RESULT_NONE) return f;

    bool online = app_table_is_online(app);
    if (online) {
        if (online_draw_offered_to_local(app->online)) {
            f.kind = FOOTER_DRAW_OFFERED;
            f.height = 46.0f;
            f.accept = (Rectangle){PANEL_X + 8.0f + 206.0f, PANEL_BOTTOM - 8.0f - 34.0f, 90.0f, 30.0f};
            f.decline = (Rectangle){PANEL_X + 8.0f + 110.0f, PANEL_BOTTOM - 8.0f - 34.0f, 90.0f, 30.0f};
            return f;
        }
        if (online_draw_offer_pending(app->online)) {
            f.kind = FOOTER_DRAW_SENT;
            f.height = 36.0f;
            return f;
        }
        if (online_move_pending(app->online) || online_awaiting_snapshot(app->online)) {
            f.kind = FOOTER_PENDING;
            f.height = 32.0f;
            return f;
        }
        GameEndReason claim = app_table_claimable_draw(app);
        if (claim != GAME_END_NONE && app_table_local_can_move(app)) {
            f.kind = FOOTER_CLAIM;
            f.height = 40.0f;
            f.claim = (Rectangle){PANEL_X + 8.0f, PANEL_BOTTOM - 8.0f - 32.0f, PANEL_W - 16.0f, 32.0f};
            return f;
        }
    } else {
        GameEndReason claim = app_table_claimable_draw(app);
        if (claim != GAME_END_NONE &&
            (claim == GAME_END_FIFTY_MOVES_CLAIM || claim == GAME_END_THREEFOLD_REPETITION_CLAIM)) {
            f.kind = FOOTER_CLAIM;
            f.height = 40.0f;
            f.claim = (Rectangle){PANEL_X + 8.0f, PANEL_BOTTOM - 8.0f - 32.0f, PANEL_W - 16.0f, 32.0f};
        }
    }
    return f;
}

typedef struct {
    int start_no;
    int rows;
    float top;
} MoveListLayout;

static void move_list_layout(const App *app, float footer_h, bool preview, MoveListLayout *out)
{
    float top = BODY_TOP + (preview ? PREVIEW_BAR_H : 0.0f);
    float bottom = PANEL_BOTTOM - 8.0f - footer_h;
    int rows = (int)((bottom - top) / 26.0f);
    if (rows < 1) rows = 1;
    int live_ply = (int)app_table_ply(app);
    int last_move_no = (live_ply + 1) / 2;
    if (last_move_no < 1) last_move_no = 1;
    int first_ply = (int)app_table_san_first_ply(app);
    int first_move_no = (first_ply + 1) / 2;
    if (first_move_no < 1) first_move_no = 1;
    int start = last_move_no - rows + 1;
    if (start < first_move_no) start = first_move_no;
    out->start_no = start;
    out->rows = rows;
    out->top = top;
}

static bool move_cell_rect(const App *app, size_t ply, Rectangle *out)
{
    bool preview = !app_table_live(app);
    FooterLayout footer = footer_layout(app, preview);
    MoveListLayout layout;
    move_list_layout(app, footer.height, preview, &layout);
    if (ply == 0) return false;
    int move_no = (int)((ply + 1) / 2);
    if (move_no < layout.start_no) return false;
    int row = move_no - layout.start_no;
    if (row >= layout.rows) return false;
    float y = layout.top + (float)row * 26.0f + 1.0f;
    if ((ply & 1u) != 0) {
        *out = (Rectangle){PANEL_X + 8.0f + 28.0f, y, 134.0f, 24.0f};
    } else {
        *out = (Rectangle){PANEL_X + 8.0f + 28.0f + 134.0f, y, 134.0f, 24.0f};
    }
    return true;
}

typedef struct {
    bool preview;
    bool incoming;
    float score_y;
    float reason_y;
    float actions_y;
    Rectangle rematch;
    Rectangle leave;
    Rectangle decline;
    Rectangle accept;
    float prompt_y;
} ResultLayout;

static ResultLayout result_layout(const App *app)
{
    ResultLayout r;
    memset(&r, 0, sizeof(r));
    r.preview = !app_table_live(app);
    r.incoming = app_table_is_online(app) && online_rematch_offered_to_local(app->online);
    float top = BODY_TOP + (r.preview ? PREVIEW_BAR_H : 0.0f);
    float avail = PANEL_BOTTOM - top;
    float total = 67.0f + (r.incoming ? 62.0f : 84.0f);
    float start = top + (avail - total) * 0.5f;
    if (start < top + 4.0f) start = top + 4.0f;
    r.score_y = start;
    r.reason_y = start + 36.0f;
    r.actions_y = start + 67.0f;
    if (r.incoming) {
        r.prompt_y = r.actions_y;
        r.decline = (Rectangle){PANEL_X + 8.0f, r.actions_y + 24.0f, 144.0f, 38.0f};
        r.accept = (Rectangle){PANEL_X + 8.0f + 152.0f, r.actions_y + 24.0f, 144.0f, 38.0f};
    } else {
        r.rematch = (Rectangle){PANEL_X + 8.0f, r.actions_y, PANEL_W - 16.0f, 38.0f};
        r.leave = (Rectangle){PANEL_X + 8.0f, r.actions_y + 46.0f, PANEL_W - 16.0f, 38.0f};
    }
    return r;
}

typedef struct {
    Rectangle card;
    Rectangle primary;
    Rectangle secondary;
    bool has_secondary;
    Rectangle side[3];
    Rectangle boxes[6];
    float title_y;
    float line_y;
    float code_y;
    float prompt_y;
    float error_y;
    float cards_y;
    float actions_y;
    bool busy;
    bool error;
} ModalLayout;

static void modal_layout(const App *app, ModalLayout *out)
{
    memset(out, 0, sizeof(*out));
    float card_h = 140.0f;
    switch (app->modal) {
    case APP_MODAL_HOST:
        if (app->host_stage == APP_HOST_ERROR) card_h = 135.0f;
        else card_h = 211.0f;
        break;
    case APP_MODAL_ROOM:
        card_h = 206.0f;
        break;
    case APP_MODAL_JOIN:
        if (app->join_stage == APP_JOIN_ENTRY) card_h = app->join_error[0] ? 215.0f : 191.0f;
        else if (app->join_stage == APP_JOIN_CONNECTING) card_h = 175.0f;
        else card_h = 135.0f;
        break;
    case APP_MODAL_RESIGN:
    case APP_MODAL_LEAVE:
        card_h = 105.0f;
        break;
    case APP_MODAL_SYS:
        card_h = 142.0f;
        break;
    case APP_MODAL_NONE:
    default:
        break;
    }

    float x = (float)(UI_WIN_W - UI_MODAL_W) * 0.5f;
    float y = (float)UI_WIN_H * 0.5f - card_h * 0.5f;
    out->card = (Rectangle){x, y, (float)UI_MODAL_W, card_h};
    out->title_y = y + 16.0f;
    float content_x = x + 18.0f;
    float content_w = (float)UI_MODAL_W - 36.0f;
    float btn_w = (content_w - 9.0f) * 0.5f;
    float btn_y = y + card_h - 18.0f - 38.0f;
    out->actions_y = btn_y;
    out->secondary = (Rectangle){content_x, btn_y, btn_w, 38.0f};
    out->primary = (Rectangle){content_x + btn_w + 9.0f, btn_y, btn_w, 38.0f};
    out->has_secondary = true;

    switch (app->modal) {
    case APP_MODAL_HOST:
        if (app->host_stage == APP_HOST_ERROR) {
            out->line_y = out->title_y + 31.0f;
        } else {
            out->cards_y = y + 45.0f;
            float side_w = (content_w - 16.0f) / 3.0f;
            for (int i = 0; i < 3; ++i) {
                out->side[i] = (Rectangle){content_x + (float)i * (side_w + 8.0f), out->cards_y, side_w, 96.0f};
            }
            out->busy = app->host_stage == APP_HOST_CREATING;
            if (out->busy) out->has_secondary = true;
        }
        break;
    case APP_MODAL_ROOM:
        out->code_y = y + 74.0f;
        out->prompt_y = y + 122.0f;
        break;
    case APP_MODAL_JOIN:
        if (app->join_stage == APP_JOIN_ENTRY) {
            out->prompt_y = y + 45.0f; /* label row */
            float box_w = 54.0f;
            float gap = 8.0f;
            float boxes_y = y + 69.0f;
            for (int i = 0; i < 6; ++i) {
                out->boxes[i] = (Rectangle){content_x + (float)i * (box_w + gap), boxes_y, box_w, 52.0f};
            }
            out->error_y = boxes_y + 52.0f + 8.0f;
        } else if (app->join_stage == APP_JOIN_CONNECTING) {
            out->prompt_y = y + 76.0f;
            out->has_secondary = false;
            out->primary = (Rectangle){content_x, btn_y, content_w, 38.0f};
            out->busy = true;
        } else {
            out->error = true;
            out->line_y = out->title_y + 32.0f;
        }
        break;
    case APP_MODAL_RESIGN:
    case APP_MODAL_LEAVE:
        break;
    case APP_MODAL_SYS:
        out->title_y = y + 22.0f;
        out->line_y = y + 50.0f;
        out->has_secondary = false;
        out->primary = (Rectangle){content_x, btn_y, content_w, 38.0f};
        break;
    case APP_MODAL_NONE:
    default:
        break;
    }
}

static Rectangle settings_header_back_rect(void)
{
    return (Rectangle){UI_SETTINGS_X + 8.0f, UI_SETTINGS_Y + 8.0f, 32.0f, 32.0f};
}

static Rectangle settings_header_close_rect(void)
{
    return (Rectangle){UI_SETTINGS_X + UI_SETTINGS_W - 40.0f, UI_SETTINGS_Y + 8.0f, 32.0f, 32.0f};
}

static Rectangle settings_theme_seg_rect(void)
{
    return (Rectangle){978.0f, 126.0f, 284.0f, 38.0f};
}

static Rectangle settings_theme_btn_rect(int index)
{
    return (Rectangle){981.0f + (float)index * 140.0f, 129.0f, 138.0f, 32.0f};
}

static Rectangle settings_swatch_rect(int index)
{
    int col = index % 4;
    int row = index / 4;
    return (Rectangle){978.0f + (float)col * 73.0f, 202.0f + (float)row * 53.0f, 65.0f, 45.0f};
}

static Rectangle settings_piece_rect(int index)
{
    return (Rectangle){978.0f + (float)index * 146.0f, 497.0f, 138.0f, 42.0f};
}

static Rectangle settings_sound_row_rect(void)
{
    return (Rectangle){978.0f, 553.0f, 284.0f, 38.0f};
}

static Rectangle settings_coords_row_rect(void)
{
    return (Rectangle){978.0f, 593.0f, 284.0f, 38.0f};
}

static Rectangle settings_switch_rect(float row_y)
{
    return (Rectangle){1226.0f, row_y + 9.0f, 36.0f, 20.0f};
}

static Rectangle chat_close_rect(void)
{
    return (Rectangle){UI_CHAT_X + UI_CHAT_W - 6.0f - 28.0f, UI_CHAT_Y + 5.0f, 28.0f, 28.0f};
}

static Rectangle chat_quick_rect(int index)
{
    float w = 53.6f;
    return (Rectangle){UI_CHAT_X + 8.0f + (float)index * (w + 4.0f), UI_CHAT_Y + 286.0f, w, 28.0f};
}

static Rectangle chat_input_rect(void)
{
    return (Rectangle){UI_CHAT_X + 8.0f, UI_CHAT_Y + 320.0f, 246.0f, 32.0f};
}

static Rectangle chat_send_rect(void)
{
    return (Rectangle){UI_CHAT_X + 260.0f, UI_CHAT_Y + 320.0f, 32.0f, 32.0f};
}

static bool modal_hit_test(const App *app, float x, float y, UiAction *out)
{
    ModalLayout ml;
    modal_layout(app, &ml);
    if (!point_in(x, y, ml.card)) {
        if (app->modal == APP_MODAL_SYS) return false;
        out->type = UI_ACTION_MODAL_CLOSE;
        return true;
    }

    switch (app->modal) {
    case APP_MODAL_HOST:
        if (app->host_stage == APP_HOST_ERROR) {
            if (point_in(x, y, ml.secondary)) {
                out->type = UI_ACTION_MODAL_CLOSE;
                return true;
            }
            if (point_in(x, y, ml.primary)) {
                out->type = UI_ACTION_HOST_OPEN;
                return true;
            }
            return true;
        }
        if (app->host_stage == APP_HOST_SIDE) {
            static const int side_values[3] = { 0, 2, 1 }; /* White, Random, Black */
            for (int i = 0; i < 3; ++i) {
                if (point_in(x, y, ml.side[i])) {
                    out->type = UI_ACTION_HOST_SIDE;
                    out->value = side_values[i];
                    return true;
                }
            }
            if (point_in(x, y, ml.secondary)) {
                out->type = UI_ACTION_MODAL_CLOSE;
                return true;
            }
            if (point_in(x, y, ml.primary)) {
                out->type = UI_ACTION_HOST_OPEN;
                return true;
            }
        }
        return true;

    case APP_MODAL_ROOM:
        if (point_in(x, y, ml.secondary)) {
            out->type = UI_ACTION_MODAL_CLOSE;
            return true;
        }
        if (point_in(x, y, ml.primary)) {
            out->type = UI_ACTION_ROOM_COPY;
            return true;
        }
        return true;

    case APP_MODAL_JOIN:
        if (app->join_stage == APP_JOIN_CONNECTING) {
            if (point_in(x, y, ml.primary)) out->type = UI_ACTION_MODAL_CLOSE;
            return true;
        }
        if (point_in(x, y, ml.secondary)) {
            out->type = UI_ACTION_MODAL_CLOSE;
            return true;
        }
        if (point_in(x, y, ml.primary)) {
            out->type = app->join_stage == APP_JOIN_ERROR ? UI_ACTION_JOIN_TRY_AGAIN : UI_ACTION_JOIN_SUBMIT;
            return true;
        }
        return true;

    case APP_MODAL_RESIGN:
        if (point_in(x, y, ml.secondary)) {
            out->type = UI_ACTION_MODAL_CLOSE;
            return true;
        }
        if (point_in(x, y, ml.primary)) {
            out->type = UI_ACTION_CONFIRM_RESIGN;
            return true;
        }
        return true;

    case APP_MODAL_LEAVE:
        if (point_in(x, y, ml.secondary)) {
            out->type = UI_ACTION_MODAL_CLOSE;
            return true;
        }
        if (point_in(x, y, ml.primary)) {
            out->type = UI_ACTION_CONFIRM_LEAVE;
            return true;
        }
        return true;

    case APP_MODAL_SYS:
        if (point_in(x, y, ml.primary)) {
            out->type = UI_ACTION_SYS_LEAVE;
            return true;
        }
        return true;

    case APP_MODAL_NONE:
    default:
        return false;
    }
}

/* ---------- input ---------- */

UiInput ui_poll_input(void)
{
    UiInput input;
    memset(&input, 0, sizeof(input));
    Vector2 mouse = GetMousePosition();
    input.mouse_x = mouse.x;
    input.mouse_y = mouse.y;
    input.mouse_pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    input.mouse_down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    input.mouse_released = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    input.mouse_right_pressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    input.mouse_right_down = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    input.mouse_right_released = IsMouseButtonReleased(MOUSE_BUTTON_RIGHT);
    input.key_up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    input.key_down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    input.key_left = IsKeyPressed(KEY_LEFT);
    input.key_right = IsKeyPressed(KEY_RIGHT);
    input.key_confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    input.key_back = IsKeyPressed(KEY_ESCAPE);
    input.key_backspace = IsKeyPressed(KEY_BACKSPACE);
    input.paste = (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V);

    int codepoint = 0;
    while (input.typed_count < (int)sizeof(input.typed) - 1 && (codepoint = GetCharPressed()) > 0) {
        if (codepoint >= 32 && codepoint <= 126) {
            input.typed[input.typed_count++] = (char)codepoint;
        }
    }
    input.typed[input.typed_count] = '\0';
    return input;
}

/* ---------- board geometry ---------- */

static void display_to_square(int row, int col, ChessColor bottom, Square *out)
{
    int rank = (bottom == CHESS_WHITE) ? 7 - row : row;
    int file = (bottom == CHESS_WHITE) ? col : 7 - col;
    *out = (Square)(rank * 16 + file);
}

static void square_to_display(Square sq, ChessColor bottom, int *row, int *col)
{
    int rank = (int)(sq >> 4);
    int file = (int)(sq & 7);
    *row = (bottom == CHESS_WHITE) ? 7 - rank : rank;
    *col = (bottom == CHESS_WHITE) ? file : 7 - file;
}

static Rectangle square_rect_for(const App *app, Square sq)
{
    ChessColor bottom = app_board_bottom_color(app);
    int row = 0, col = 0;
    square_to_display(sq, bottom, &row, &col);
    return (Rectangle){UI_BOARD_X + (float)col * UI_SQUARE_SIZE,
                       UI_BOARD_Y + (float)row * UI_SQUARE_SIZE,
                       UI_SQUARE_SIZE, UI_SQUARE_SIZE};
}

bool ui_board_square_at(const App *app, float x, float y, Square *out)
{
    if (!out) return false;
    if (x < (float)UI_BOARD_X || y < (float)UI_BOARD_Y ||
        x >= (float)(UI_BOARD_X + UI_BOARD_SIZE) || y >= (float)(UI_BOARD_Y + UI_BOARD_SIZE)) {
        return false;
    }
    int col = (int)((x - (float)UI_BOARD_X) / (float)UI_SQUARE_SIZE);
    int row = (int)((y - (float)UI_BOARD_Y) / (float)UI_SQUARE_SIZE);
    if (col < 0 || col > 7 || row < 0 || row > 7) return false;
    display_to_square(row, col, app_board_bottom_color(app), out);
    return true;
}

static void promotion_column(const App *app, float *x_out, float *y_out)
{
    const Position *pos = app_table_position(app);
    ChessColor promoting = pos ? pos->side_to_move : CHESS_WHITE;
    Rectangle dest = square_rect_for(app, app->promotion.to);
    *x_out = dest.x;
    *y_out = (promoting == CHESS_WHITE) ? (float)UI_BOARD_Y
                                        : (float)(UI_BOARD_Y + UI_BOARD_SIZE - 280);
}

bool ui_promotion_option_at(const App *app, float x, float y, PieceType *out)
{
    if (!app->promotion.active) return false;
    float px = 0.0f, py = 0.0f;
    promotion_column(app, &px, &py);
    static const PieceType order[4] = { PIECE_QUEEN, PIECE_KNIGHT, PIECE_ROOK, PIECE_BISHOP };
    for (int i = 0; i < 4; ++i) {
        Rectangle r = {px, py + (float)i * 70.0f, 70.0f, 70.0f};
        if (point_in(x, y, r)) {
            if (out) *out = order[i];
            return true;
        }
    }
    return false;
}

/* ---------- hit testing ---------- */

static UiAction make_action(UiActionType type, int value)
{
    UiAction a;
    a.type = type;
    a.value = value;
    a.square = SQUARE_NONE;
    return a;
}

UiAction ui_hit_test(float x, float y, const App *app)
{
    UiAction none = make_action(UI_ACTION_NONE, 0);

    if (app->modal != APP_MODAL_NONE) {
        UiAction action = none;
        if (modal_hit_test(app, x, y, &action)) return action;
        if (app->modal != APP_MODAL_NONE) return none;
    }

    if (app->screen == APP_SCREEN_TABLE && app->promotion.active) {
        PieceType promo = PIECE_NONE;
        if (ui_promotion_option_at(app, x, y, &promo)) {
            return make_action(UI_ACTION_TABLE_PROMOTION, (int)promo);
        }
        return make_action(UI_ACTION_TABLE_PROMOTION_CANCEL, 0);
    }

    if (point_in(x, y, top_gear_rect())) {
        return make_action(UI_ACTION_SETTINGS_TOGGLE, 0);
    }
    if (app->screen == APP_SCREEN_TABLE && app_table_is_online(app) && point_in(x, y, top_chat_rect())) {
        return make_action(UI_ACTION_CHAT_TOGGLE, 0);
    }
    if (point_in(x, y, top_brand_rect())) {
        return make_action(UI_ACTION_BRAND_HOME, 0);
    }

    if (app->settings_open) {
        if (!point_in(x, y, (Rectangle){(float)UI_SETTINGS_X, (float)UI_SETTINGS_Y,
                                        (float)UI_SETTINGS_W, (float)UI_SETTINGS_H})) {
            return make_action(UI_ACTION_SETTINGS_CLOSE, 0);
        }
        if (point_in(x, y, settings_header_back_rect()) || point_in(x, y, settings_header_close_rect())) {
            return make_action(UI_ACTION_SETTINGS_CLOSE, 0);
        }
        for (int i = 0; i < 2; ++i) {
            if (point_in(x, y, settings_theme_btn_rect(i))) return make_action(UI_ACTION_SETTINGS_THEME, i);
        }
        for (int i = 0; i < board_theme_count(); ++i) {
            if (point_in(x, y, settings_swatch_rect(i))) return make_action(UI_ACTION_SETTINGS_BOARD, i);
        }
        for (int i = 0; i < 2; ++i) {
            if (point_in(x, y, settings_piece_rect(i))) return make_action(UI_ACTION_SETTINGS_PIECES, i);
        }
        if (point_in(x, y, settings_sound_row_rect())) return make_action(UI_ACTION_SETTINGS_SOUND, 0);
        if (point_in(x, y, settings_coords_row_rect())) return make_action(UI_ACTION_SETTINGS_COORDINATES, 0);
        return none;
    }

    if (app->chat_open && app->screen == APP_SCREEN_TABLE && app_table_is_online(app)) {
        Rectangle chat = {(float)UI_CHAT_X, (float)UI_CHAT_Y, (float)UI_CHAT_W, (float)UI_CHAT_H};
        if (point_in(x, y, chat)) {
            if (point_in(x, y, chat_close_rect())) return make_action(UI_ACTION_CHAT_CLOSE, 0);
            for (int i = 0; i < 5; ++i) {
                if (point_in(x, y, chat_quick_rect(i))) return make_action(UI_ACTION_CHAT_QUICK, i);
            }
            if (point_in(x, y, chat_send_rect())) return make_action(UI_ACTION_CHAT_SEND, 0);
            return none;
        }
    }

    if (app->screen == APP_SCREEN_HOME) {
        if (app->relay_editing) {
            if (point_in(x, y, relay_save_rect())) return make_action(UI_ACTION_RELAY_SAVE, 0);
            if (point_in(x, y, relay_cancel_rect())) return make_action(UI_ACTION_RELAY_CANCEL, 0);
            return none;
        }
        if (point_in(x, y, home_action_rect(0))) return make_action(UI_ACTION_HOME_LOCAL, 0);
        if (point_in(x, y, home_action_rect(1))) return make_action(UI_ACTION_HOME_HOST, 0);
        if (point_in(x, y, home_action_rect(2))) return make_action(UI_ACTION_HOME_JOIN, 0);
        if (y >= 512.0f && y <= 560.0f && x >= 462.0f && x <= 780.0f) {
            return make_action(UI_ACTION_RELAY_EDIT, 0);
        }
        return none;
    }

    /* Table screen. */
    Square sq = SQUARE_NONE;
    if (ui_board_square_at(app, x, y, &sq)) {
        UiAction action = make_action(UI_ACTION_TABLE_SQUARE, 0);
        action.square = sq;
        return action;
    }

    UiControl controls[8];
    int control_count = table_controls(app, controls);
    for (int i = 0; i < control_count; ++i) {
        if (point_in(x, y, controls[i].rect)) {
            if (!controls[i].enabled) return none;
            return make_action(controls[i].action, controls[i].value);
        }
    }

    if (app_table_result(app) != GAME_RESULT_NONE) {
        ResultLayout rl = result_layout(app);
        if (rl.preview && point_in(x, y, preview_return_rect())) {
            return make_action(UI_ACTION_TABLE_RETURN_LIVE, 0);
        }
        if (rl.incoming) {
            if (point_in(x, y, rl.decline)) return make_action(UI_ACTION_TABLE_DECLINE_REMATCH, 0);
            if (point_in(x, y, rl.accept)) return make_action(UI_ACTION_TABLE_ACCEPT_REMATCH, 0);
        } else {
            if (point_in(x, y, rl.rematch)) return make_action(UI_ACTION_TABLE_REMATCH, 0);
            if (point_in(x, y, rl.leave)) return make_action(UI_ACTION_TABLE_LEAVE, 0);
        }
    } else {
        bool preview = !app_table_live(app);
        if (preview && point_in(x, y, preview_return_rect())) {
            return make_action(UI_ACTION_TABLE_RETURN_LIVE, 0);
        }
        FooterLayout footer = footer_layout(app, preview);
        if (footer.kind == FOOTER_CLAIM && point_in(x, y, footer.claim)) {
            return make_action(UI_ACTION_TABLE_CLAIM, 0);
        }
        if (footer.kind == FOOTER_DRAW_OFFERED) {
            if (point_in(x, y, footer.decline)) return make_action(UI_ACTION_TABLE_DECLINE_DRAW, 0);
            if (point_in(x, y, footer.accept)) return make_action(UI_ACTION_TABLE_ACCEPT_DRAW, 0);
        }
    }

    /* Move list cells. */
    size_t live = app_table_ply(app);
    for (size_t ply = 1; ply <= live; ++ply) {
        Rectangle cell;
        if (!move_cell_rect(app, ply, &cell)) continue;
        if (point_in(x, y, cell)) return make_action(UI_ACTION_TABLE_NAV, (int)ply);
    }

    return none;
}

/* ---------- drawing: top bar / home ---------- */

static void draw_top_bar(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    /* Brand */
    round_rect(24.0f, 12.0f, 28.0f, 28.0f, 7.0f, pal->green);
    draw_text_centered(assets->sans_semibold, "C", 38.0f, 26.0f, 19.0f, pal->white);
    draw_text_vcenter(assets->sans_semibold, "C-hess", 61.0f, 26.0f, 19.0f, pal->text);
    float word_right = 61.0f + text_width(assets->sans_semibold, "C-hess", 19.0f);

    if (app->screen == APP_SCREEN_TABLE && app_table_is_online(app)) {
        const char *code = app_room_code(app);
        if (code && code[0] != '\0') {
            draw_text_vcenter(assets->mono_medium, code, word_right + 14.0f, 26.0f, 11.5f, pal->muted);
        }
        Rectangle chat = top_chat_rect();
        if (point_in(mouse.x, mouse.y, chat) || app->chat_open) {
            round_rect(chat.x, chat.y, chat.width, chat.height, 4.0f, pal->hover);
        }
        ui_icon_draw(UI_ICON_CHAT, chat.x + chat.width * 0.5f, chat.y + chat.height * 0.5f, 19.0f, pal->text);
    }

    Rectangle gear = top_gear_rect();
    if (point_in(mouse.x, mouse.y, gear) || app->settings_open) {
        round_rect(gear.x, gear.y, gear.width, gear.height, 4.0f, pal->hover);
    }
    ui_icon_draw(UI_ICON_GEAR, gear.x + gear.width * 0.5f, gear.y + gear.height * 0.5f, 19.0f, pal->text);
}

static void draw_home(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    draw_text(assets->sans_semibold, "Play", (float)UI_HOME_X + 2.0f, 272.0f, 30.0f, pal->text);

    static const char *const labels[3] = { "Local table", "Host a game", "Join with code" };
    for (int i = 0; i < 3; ++i) {
        Rectangle r = home_action_rect(i);
        bool hover = point_in(mouse.x, mouse.y, r) && !app->relay_editing;
        panel_box(r.x, r.y, r.width, r.height, 6.0f, hover ? pal->hover : pal->panel, pal->border);
        draw_text_vcenter(assets->sans_medium, labels[i], r.x + 18.0f, r.y + r.height * 0.5f, 15.0f, pal->text);
    }

    float relay_y = 524.5f + 15.0f;
    if (app->relay_editing) {
        draw_text_vcenter(assets->sans_regular, "Relay", 462.0f, relay_y, 12.0f, pal->muted);
        Rectangle input = relay_input_rect();
        panel_box(input.x, input.y, input.width, input.height, 4.0f,
                  pal->bg, pal->selection);
        draw_text_vcenter(assets->mono_regular, app->relay_draft, input.x + 8.0f, input.y + input.height * 0.5f, 12.0f,
                          app->relay_draft[0] ? pal->text : pal->muted);
        Rectangle save = relay_save_rect();
        round_rect(save.x, save.y, save.width, save.height, 4.0f, pal->green);
        draw_text_centered(assets->sans_semibold, "Save", save.x + save.width * 0.5f, save.y + save.height * 0.5f,
                           12.0f, pal->white);
        Rectangle cancel = relay_cancel_rect();
        draw_text_centered(assets->sans_medium, "Cancel", cancel.x + cancel.width * 0.5f,
                           cancel.y + cancel.height * 0.5f, 12.0f, pal->muted);
        if (app->relay_error[0] != '\0') {
            draw_text(assets->sans_regular, app->relay_error, 462.0f, 560.0f, 12.0f, pal->danger_text);
        }
    } else {
        draw_text_vcenter(assets->sans_regular, "Relay", 462.0f, relay_y, 12.0f, pal->muted);
        float width = text_width(assets->sans_regular, "Relay", 12.0f);
        char address[APP_RELAY_HOST_CAP + APP_RELAY_PORT_CAP + 4];
        (void)snprintf(address, sizeof(address), "%s:%s", app->relay_host, app->relay_port);
        float addr_x = 462.0f + width + 8.0f;
        draw_text_vcenter(assets->mono_regular, address, addr_x, relay_y, 12.0f, pal->text);
        float addr_w = text_width(assets->mono_regular, address, 12.0f);
        Rectangle edit = {addr_x + addr_w + 8.0f, relay_y - 12.0f, 24.0f, 24.0f};
        if (point_in(mouse.x, mouse.y, edit)) {
            round_rect(edit.x, edit.y, edit.width, edit.height, 4.0f, pal->hover);
        }
        ui_icon_draw(UI_ICON_EDIT, edit.x + 12.0f, edit.y + 12.0f, 15.0f, pal->muted);
    }
}

/* ---------- drawing: board ---------- */

static void draw_piece_texture(const UiAssets *assets, int piece_set, Piece piece, float x, float y, float size,
                               float alpha, Color tint)
{
    if (piece == PIECE_EMPTY) return;
    int color = (int)PIECE_COLOR(piece);
    int type = (int)PIECE_TYPE(piece);
    Texture2D tex = assets->pieces[piece_set][color][type];
    if (!IsTextureValid(tex)) return;
    Color t = color_alpha(tint, alpha);
    DrawTexturePro(tex, (Rectangle){0, 0, (float)tex.width, (float)tex.height},
                   (Rectangle){x, y, size, size}, (Vector2){0, 0}, 0.0f, t);
}

static char file_char(int file)
{
    return (char)('a' + file);
}

static char rank_char(int rank)
{
    return (char)('1' + rank);
}

static void draw_arrow(Vector2 from, Vector2 to, float thickness, float head_len, float head_w, Color color)
{
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.0f) return;
    float ux = dx / len;
    float uy = dy / len;

    /* Leave a small margin inside both squares and stop the shaft at the head base. */
    float margin = 9.0f;
    float head = head_len;
    if (len < margin * 2.0f + head) {
        head = fmaxf(8.0f, len * 0.45f);
        margin = fminf(margin, len * 0.2f);
    }
    Vector2 start = {from.x + ux * margin, from.y + uy * margin};
    Vector2 tip = {to.x - ux * margin, to.y - uy * margin};
    Vector2 base = {tip.x - ux * head, tip.y - uy * head};
    Vector2 shaft_end = {base.x + ux * 1.5f, base.y + uy * 1.5f};
    if ((shaft_end.x - start.x) * ux + (shaft_end.y - start.y) * uy > 0.0f) {
        DrawLineEx(start, shaft_end, thickness, color);
    }

    Vector2 left = {base.x - uy * head_w * 0.5f, base.y + ux * head_w * 0.5f};
    Vector2 right = {base.x + uy * head_w * 0.5f, base.y - ux * head_w * 0.5f};
    float cross = (left.x - tip.x) * (right.y - tip.y) - (left.y - tip.y) * (right.x - tip.x);
    if (cross > 0.0f) DrawTriangle(tip, right, left, color);
    else DrawTriangle(tip, left, right, color);
}

static void draw_board(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    const BoardTheme *theme = board_theme_at(app->board_theme);
    if (!theme) theme = board_theme_at(0);

    Position pos;
    const Position *view_pos = app_view_position(app);
    if (view_pos) pos = *view_pos;
    else memset(&pos, 0, sizeof(pos));

    ChessColor bottom = app_board_bottom_color(app);
    bool live = app_table_live(app);
    GameResult result = app_table_result(app);
    bool interactive = live && result == GAME_RESULT_NONE && app_table_local_can_move(app) &&
                       !app->promotion.active && app->modal == APP_MODAL_NONE && !app->settings_open;

    /* Squares */
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            Color c = ((row + col) % 2 == 0) ? theme->light : theme->dark;
            DrawRectangle(UI_BOARD_X + col * UI_SQUARE_SIZE, UI_BOARD_Y + row * UI_SQUARE_SIZE,
                          UI_SQUARE_SIZE, UI_SQUARE_SIZE, c);
        }
    }

    /* Last move highlight at the viewed ply. */
    Square last_from = SQUARE_NONE, last_to = SQUARE_NONE;
    if (app_table_last_move_at(app, (size_t)app->view_ply, &last_from, &last_to)) {
        Rectangle r1 = square_rect_for(app, last_from);
        Rectangle r2 = square_rect_for(app, last_to);
        DrawRectangle((int)r1.x, (int)r1.y, (int)r1.width, (int)r1.height, theme->last);
        DrawRectangle((int)r2.x, (int)r2.y, (int)r2.width, (int)r2.height, theme->last);
    }

    /* Selection highlight */
    if (live && app->has_selection && app->view_ply == (int)app_table_ply(app)) {
        Rectangle sel = square_rect_for(app, app->selected);
        DrawRectangle((int)sel.x, (int)sel.y, (int)sel.width, (int)sel.height, pal->selection_square);
    }

    /* Checked king radial + badge (under pieces, badge over). */
    Square king_sq = SQUARE_NONE;
    if (position_in_check(&pos, pos.side_to_move)) {
        for (int i = 0; i < 128; ++i) {
            if (SQUARE_IS_VALID((Square)i) && pos.board[i] == PIECE_MAKE(pos.side_to_move, PIECE_KING)) {
                king_sq = (Square)i;
                break;
            }
        }
        if (SQUARE_IS_VALID(king_sq)) {
            Rectangle kr = square_rect_for(app, king_sq);
            Vector2 center = {kr.x + kr.width * 0.5f, kr.y + kr.height * 0.5f};
            DrawCircleGradient(center, kr.width * 0.66f, pal->check_red,
                               (Color){150, 30, 30, 230});
        }
    }

    /* Pieces */
    bool dragging_source_visible = false;
    Square drag_from = SQUARE_NONE;
    if (app->drag.active && app->drag.dragging) {
        drag_from = app->drag.from;
        dragging_source_visible = true;
    }
    for (int i = 0; i < 128; ++i) {
        if (!SQUARE_IS_VALID((Square)i)) continue;
        Piece piece = pos.board[i];
        if (piece == PIECE_EMPTY) continue;
        if (dragging_source_visible && (Square)i == drag_from) continue;
        Rectangle r = square_rect_for(app, (Square)i);
        float piece_size = 62.0f;
        draw_piece_texture(assets, app->piece_set, piece, r.x + (r.width - piece_size) * 0.5f,
                           r.y + (r.height - piece_size) * 0.5f, piece_size, 1.0f, WHITE);
    }

    /* Drag hover over a legal target */
    if (app->drag.active && app->drag.dragging && SQUARE_IS_VALID(app->drag.hover) && interactive) {
        Move legal[CHESS_MAX_MOVES];
        size_t count = app_table_legal_moves(app, legal, CHESS_MAX_MOVES);
        bool legal_target = false;
        for (size_t i = 0; i < count; ++i) {
            if (legal[i].from == app->drag.from && legal[i].to == app->drag.hover) {
                legal_target = true;
                break;
            }
        }
        if (legal_target) {
            Rectangle hr = square_rect_for(app, app->drag.hover);
            DrawRectangle((int)hr.x, (int)hr.y, (int)hr.width, (int)hr.height, pal->drag_hover);
        }
    }
    /* Legal target dots/rings */
    if (live && app->has_selection && app->view_ply == (int)app_table_ply(app) && interactive) {
        Move legal[CHESS_MAX_MOVES];
        size_t count = app_table_legal_moves(app, legal, CHESS_MAX_MOVES);
        bool drawn[128] = {false};
        for (size_t i = 0; i < count; ++i) {
            if (legal[i].from != app->selected) continue;
            Square to = legal[i].to;
            if (!SQUARE_IS_VALID(to) || drawn[to]) continue;
            drawn[to] = true;
            Rectangle tr = square_rect_for(app, to);
            Vector2 center = {tr.x + tr.width * 0.5f, tr.y + tr.height * 0.5f};
            bool capture = pos.board[to] != PIECE_EMPTY;
            if (!capture) {
                /* en passant target is an empty square occupied by an adjacent enemy pawn */
                int rank = (int)(to >> 4);
                int file = (int)(to & 7);
                if (file > 0 && pos.board[to - 1] == PIECE_MAKE((ChessColor)(pos.side_to_move ^ 1u), PIECE_PAWN)) capture = true;
                if (file < 7 && pos.board[to + 1] == PIECE_MAKE((ChessColor)(pos.side_to_move ^ 1u), PIECE_PAWN)) capture = true;
                (void)rank;
            }
            if (capture) {
                DrawRing(center, 24.0f, 30.0f, 0.0f, 360.0f, 32, (Color){18, 18, 15, 77});
            } else {
                DrawCircleV(center, 9.0f, (Color){18, 18, 15, 77});
            }
        }
    }

    /* Check badge over the king piece */
    if (SQUARE_IS_VALID(king_sq)) {
        Rectangle kr = square_rect_for(app, king_sq);
        Vector2 badge = {kr.x + 13.0f, kr.y + 13.0f};
        DrawCircleV(badge, 10.0f, (Color){255, 255, 255, 240});
        DrawCircleV(badge, 8.5f, (Color){126, 24, 24, 255});
        draw_text_centered(assets->sans_semibold, "!", badge.x, badge.y, 11.0f, WHITE);
    }

    /* Coordinates */
    if (app->coordinates) {
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                bool light_sq = ((row + col) % 2 == 0);
                Color coord_color = light_sq ? theme->coord_light : theme->coord_dark;
                float x = (float)UI_BOARD_X + (float)col * UI_SQUARE_SIZE;
                float y = (float)UI_BOARD_Y + (float)row * UI_SQUARE_SIZE;
                if (row == 7) {
                    Square sq;
                    display_to_square(row, col, bottom, &sq);
                    char label[2] = { file_char((int)(sq & 7)), '\0' };
                    float w = text_width(assets->sans_semibold, label, 10.0f);
                    draw_text(assets->sans_semibold, label, x + (float)UI_SQUARE_SIZE - w - 4.0f,
                              y + (float)UI_SQUARE_SIZE - 14.0f, 10.0f, coord_color);
                }
                if (col == 7) {
                    Square sq;
                    display_to_square(row, col, bottom, &sq);
                    char label[2] = { rank_char((int)(sq >> 4)), '\0' };
                    draw_text(assets->sans_semibold, label, x + (float)UI_SQUARE_SIZE - 12.0f, y + 4.0f, 10.0f,
                              coord_color);
                }
            }
        }
    }

    /* Annotations */
    Color annot = color_alpha(pal->annot, 0.88f);
    Color annot_preview = color_alpha(pal->annot, 0.70f);
    for (int i = 0; i < app->annotation_count; ++i) {
        const AppAnnotation *a = &app->annotations[i];
        if (a->kind == APP_ANNOT_CIRCLE) {
            Rectangle r = square_rect_for(app, a->from);
            Vector2 center = {r.x + r.width * 0.5f, r.y + r.height * 0.5f};
            DrawRing(center, 24.2f, 29.8f, 0.0f, 360.0f, 32, annot);
        } else if (SQUARE_IS_VALID(a->to) && a->from != a->to) {
            Rectangle fr = square_rect_for(app, a->from);
            Rectangle tr = square_rect_for(app, a->to);
            draw_arrow((Vector2){fr.x + 35.0f, fr.y + 35.0f}, (Vector2){tr.x + 35.0f, tr.y + 35.0f},
                       9.5f, 25.0f, 26.0f, annot);
        }
    }
    if (app->annot_dragging && SQUARE_IS_VALID(app->annot_from)) {
        if (SQUARE_IS_VALID(app->annot_to) && app->annot_to != app->annot_from) {
            Rectangle fr = square_rect_for(app, app->annot_from);
            Rectangle tr = square_rect_for(app, app->annot_to);
            draw_arrow((Vector2){fr.x + 35.0f, fr.y + 35.0f}, (Vector2){tr.x + 35.0f, tr.y + 35.0f},
                       9.5f, 25.0f, 26.0f, annot_preview);
        } else {
            Rectangle r = square_rect_for(app, app->annot_from);
            Vector2 center = {r.x + r.width * 0.5f, r.y + r.height * 0.5f};
            DrawRing(center, 24.2f, 29.8f, 0.0f, 360.0f, 32, annot_preview);
        }
    }

    /* Promotion overlay */
    if (app->promotion.active) {
        DrawRectangle(UI_BOARD_X, UI_BOARD_Y, UI_BOARD_SIZE, UI_BOARD_SIZE, (Color){0, 0, 0, 120});
        float px = 0.0f, py = 0.0f;
        promotion_column(app, &px, &py);
        panel_box(px, py, 70.0f, 280.0f, 0.0f, pal->panel, pal->border_strong);
        static const PieceType order[4] = { PIECE_QUEEN, PIECE_KNIGHT, PIECE_ROOK, PIECE_BISHOP };
        ChessColor promoting = pos.side_to_move;
        for (int i = 0; i < 4; ++i) {
            Rectangle cell = {px, py + (float)i * 70.0f, 70.0f, 70.0f};
            if (point_in(mouse.x, mouse.y, cell)) {
                DrawRectangle((int)cell.x + 1, (int)cell.y, 68, 70, pal->raised);
            }
            Piece piece = PIECE_MAKE(promoting, order[i]);
            draw_piece_texture(assets, app->piece_set, piece, cell.x + 7.0f, cell.y + 7.0f, 56.0f, 1.0f, WHITE);
        }
    }

    /* Drag ghost */
    if (app->drag.active && app->drag.dragging) {
        Piece piece = pos.board[drag_from];
        if (piece != PIECE_EMPTY) {
            draw_piece_texture(assets, app->piece_set, piece,
                               (float)app->drag.current_x - 32.0f, (float)app->drag.current_y - 32.0f,
                               64.0f, 0.92f, WHITE);
        }
    }
}

/* ---------- drawing: rail ---------- */

static const char *format_clock_text(char *buf, size_t cap, uint32_t ms)
{
    if (ms < 10000u) {
        unsigned tenths = ms / 100u;
        unsigned minutes = tenths / 600u;
        unsigned seconds = (tenths / 10u) % 60u;
        unsigned tenth = tenths % 10u;
        (void)snprintf(buf, cap, "%02u:%02u.%u", minutes, seconds, tenth);
    } else {
        unsigned total_seconds = ms / 1000u;
        unsigned minutes = total_seconds / 60u;
        unsigned seconds = total_seconds % 60u;
        (void)snprintf(buf, cap, "%02u:%02u", minutes, seconds);
    }
    return buf;
}

static void draw_clock_block(const UiAssets *assets, const App *app, const UiPalette *pal,
                             float block_y, ChessColor color, const char *name)
{
    draw_text_vcenter(assets->sans_medium, name, UI_RAIL_X + 2.0f, block_y + 9.0f, 13.0f, pal->muted);

    Rectangle clock = {UI_RAIL_X, block_y + 22.0f, UI_RAIL_W, 60.0f};
    bool clock_active = app_table_clock_active(app);
    bool low = false;
    uint32_t ms = 0;
    if (clock_active) {
        ms = app_table_clock_ms(app, color);
        low = ms < 10000u;
    }

    panel_box(clock.x, clock.y, clock.width, clock.height, 6.0f,
              low ? pal->low_bg : pal->panel, low ? pal->low_border : pal->border);

    ChessColor running = CHESS_WHITE;
    if (clock_active && app_table_clock_running(app, &running) && running == color &&
        app_table_result(app) == GAME_RESULT_NONE) {
        DrawRectangle((int)clock.x + 4, (int)clock.y, (int)clock.width - 8, 3, pal->lime);
    }

    if (!clock_active) {
        draw_text_vcenter(assets->sans_regular, "\xE2\x88\x9E", clock.x + 16.0f, clock.y + clock.height * 0.5f,
                          32.0f, pal->muted);
    } else {
        char buf[32];
        format_clock_text(buf, sizeof(buf), ms);
        draw_text_vcenter(assets->mono_medium, buf, clock.x + 16.0f, clock.y + clock.height * 0.5f, 40.0f,
                          low ? pal->low_text : pal->text);
    }
}

static void draw_button_box(const UiAssets *assets, const UiPalette *pal, Rectangle r, const char *label,
                            int style, bool disabled, bool hovered, bool spinner)
{
    /* style: 0 secondary, 1 primary green, 2 danger, 3 ghost */
    Color fill = pal->raised;
    Color border = pal->border;
    Color text = pal->text;
    if (style == 1) {
        fill = hovered ? pal->green_hover : pal->green;
        border = fill;
        text = pal->white;
    } else if (style == 2) {
        fill = hovered ? pal->danger_hover : pal->danger;
        border = fill;
        text = pal->white;
    } else if (style == 0) {
        fill = hovered ? pal->hover : pal->raised;
    } else {
        fill = hovered ? pal->hover : (Color){0, 0, 0, 0};
        border = (Color){0, 0, 0, 0};
    }
    if (disabled) {
        fill = color_alpha(fill, 0.45f);
        border = color_alpha(border, 0.45f);
        text = color_alpha(text, 0.45f);
    }
    if (border.a > 0) panel_box(r.x, r.y, r.width, r.height, 5.0f, fill, border);
    else round_rect(r.x, r.y, r.width, r.height, 5.0f, fill);
    float cy = r.y + r.height * 0.5f;
    if (spinner) {
        float tw = text_width(assets->sans_semibold, label, 13.5f);
        draw_spinner(r.x + r.width * 0.5f - tw * 0.5f - 10.0f, cy, 6.0f, text);
        draw_text_centered(assets->sans_semibold, label, r.x + r.width * 0.5f + 4.0f, cy, 13.5f, text);
    } else {
        draw_text_centered(assets->sans_semibold, label, r.x + r.width * 0.5f, cy, 13.5f, text);
    }
}

static void draw_result_block(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    ResultLayout rl = result_layout(app);
    if (rl.preview) {
        size_t live = app_table_ply(app);
        char counter[32];
        (void)snprintf(counter, sizeof(counter), "%d / %d", app->view_ply, (int)live);
        draw_text_vcenter(assets->mono_regular, counter, PANEL_X + 12.0f, BODY_TOP + 17.0f, 11.5f, pal->muted);
        Rectangle ret = preview_return_rect();
        bool hover = point_in(mouse.x, mouse.y, ret);
        draw_button_box(assets, pal, ret, "Return to live", 0, false, hover, false);
    }

    GameResult result = app_table_result(app);
    const char *score = "1-0";
    if (result == GAME_RESULT_BLACK_WINS) score = "0-1";
    else if (result == GAME_RESULT_DRAW) score = "\xC2\xBD\xE2\x80\x93\xC2\xBD";
    char reason[96];
    app_table_reason_text(app, reason, sizeof(reason));

    draw_text_centered(assets->mono_semibold, score, PANEL_X + PANEL_W * 0.5f, rl.score_y + 15.0f, 26.0f, pal->text);
    draw_text_centered(assets->sans_regular, reason, PANEL_X + PANEL_W * 0.5f, rl.reason_y + 8.0f, 12.5f, pal->muted);

    if (rl.incoming) {
        draw_text_centered(assets->sans_medium, "Rematch?", PANEL_X + PANEL_W * 0.5f, rl.prompt_y + 10.0f, 13.0f,
                           pal->text);
        bool dh = point_in(mouse.x, mouse.y, rl.decline);
        bool ah = point_in(mouse.x, mouse.y, rl.accept);
        draw_button_box(assets, pal, rl.decline, "Decline", 0, false, dh, false);
        draw_button_box(assets, pal, rl.accept, "Accept", 1, false, ah, false);
    } else {
        bool pending = app_table_is_online(app) && online_rematch_pending(app->online);
        bool rh = point_in(mouse.x, mouse.y, rl.rematch);
        bool lh = point_in(mouse.x, mouse.y, rl.leave);
        draw_button_box(assets, pal, rl.rematch, "Rematch", 1, pending, rh, pending);
        draw_button_box(assets, pal, rl.leave, "Leave", 0, false, lh, false);
    }
}

static void draw_active_panel(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    bool preview = !app_table_live(app);
    FooterLayout footer = footer_layout(app, preview);
    size_t live = app_table_ply(app);

    if (preview) {
        char counter[32];
        (void)snprintf(counter, sizeof(counter), "%d / %d", app->view_ply, (int)live);
        draw_text_vcenter(assets->mono_regular, counter, PANEL_X + 12.0f, BODY_TOP + 17.0f, 11.5f, pal->muted);
        Rectangle ret = preview_return_rect();
        bool hover = point_in(mouse.x, mouse.y, ret);
        draw_button_box(assets, pal, ret, "Return to live", 0, false, hover, false);
    }

    if (live == 0 && !preview) {
        float cy = BODY_TOP + 80.0f;
        if (app_table_is_online(app)) {
            ChessColor local = app_table_local_color(app);
            const char *hint = (local == CHESS_WHITE) ? "You are White \xC2\xB7 Your move"
                                                      : "You are Black \xC2\xB7 Opponent's move";
            draw_text_centered(assets->sans_medium, hint, PANEL_X + PANEL_W * 0.5f, cy, 14.0f, pal->muted);
        } else {
            draw_text_centered(assets->sans_regular, "White to move", PANEL_X + PANEL_W * 0.5f, cy, 13.0f, pal->muted);
        }
    } else {
        MoveListLayout layout;
        move_list_layout(app, footer.height, preview, &layout);
        int live_ply = (int)live;
        int last_move_no = (live_ply + 1) / 2;
        BeginScissorMode(UI_RAIL_X, (int)BODY_TOP, UI_RAIL_W, (int)(PANEL_BOTTOM - BODY_TOP));
        for (int move_no = layout.start_no; move_no <= last_move_no; ++move_no) {
            int row = move_no - layout.start_no;
            if (row >= layout.rows) break;
            float row_y = layout.top + (float)row * 26.0f;
            char num[16];
            (void)snprintf(num, sizeof(num), "%d.", move_no);
            draw_text_right(assets->mono_regular, num, PANEL_X + 8.0f + 28.0f - 5.0f, row_y + 13.0f, 11.0f, pal->muted);

            for (int half = 0; half < 2; ++half) {
                int ply = move_no * 2 - 1 + half;
                if (ply > live_ply) continue;
                char san[PROTOCOL_SAN_MAX];
                if (!app_table_san_for_ply(app, (size_t)ply, san, sizeof(san))) continue;
                float x = PANEL_X + 8.0f + 28.0f + (float)half * 134.0f;
                Rectangle cell = {x, row_y + 1.0f, 134.0f, 24.0f};
                bool current = app->view_ply == ply;
                if (current) {
                    round_rect(cell.x, cell.y, cell.width, cell.height, 3.0f, pal->move_current);
                } else if (point_in(mouse.x, mouse.y, cell)) {
                    round_rect(cell.x, cell.y, cell.width, cell.height, 3.0f, pal->hover);
                }
                Color text = (ply > app->view_ply) ? color_alpha(pal->muted, 0.75f) : pal->text;
                draw_text_vcenter(assets->mono_medium, san, cell.x + 9.0f, cell.y + cell.height * 0.5f, 12.5f, text);
            }
        }
        EndScissorMode();
    }

    /* Footer */
    float cy_pending = PANEL_BOTTOM - 8.0f - 12.0f;
    if (footer.kind == FOOTER_CLAIM) {
        bool hover = point_in(mouse.x, mouse.y, footer.claim);
        draw_button_box(assets, pal, footer.claim, "Claim draw", 0, false, hover, false);
    } else if (footer.kind == FOOTER_PENDING) {
        const char *label = "Waiting for opponent\xE2\x80\xA6";
        float tw = text_width(assets->sans_regular, label, 12.0f);
        float cx = PANEL_X + PANEL_W * 0.5f;
        draw_spinner(cx - tw * 0.5f - 12.0f, cy_pending, 6.0f, pal->muted);
        draw_text_vcenter(assets->sans_regular, label, cx - tw * 0.5f + 4.0f, cy_pending, 12.0f, pal->muted);
    } else if (footer.kind == FOOTER_DRAW_SENT) {
        const char *label = "Draw offered\xE2\x80\xA6";
        float tw = text_width(assets->sans_regular, label, 12.0f);
        float cx = PANEL_X + PANEL_W * 0.5f;
        draw_spinner(cx - tw * 0.5f - 12.0f, cy_pending - 2.0f, 6.0f, pal->muted);
        draw_text_vcenter(assets->sans_regular, label, cx - tw * 0.5f + 4.0f, cy_pending - 2.0f, 12.0f, pal->muted);
    } else if (footer.kind == FOOTER_DRAW_OFFERED) {
        draw_text_vcenter(assets->sans_medium, "Draw offered", PANEL_X + 12.0f, footer.decline.y + 15.0f, 12.5f,
                          pal->text);
        bool dh = point_in(mouse.x, mouse.y, footer.decline);
        bool ah = point_in(mouse.x, mouse.y, footer.accept);
        draw_button_box(assets, pal, footer.decline, "Decline", 0, false, dh, false);
        draw_button_box(assets, pal, footer.accept, "Accept", 1, false, ah, false);
    }
}

static void draw_table(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    draw_board(assets, app, pal, mouse);

    /* Player blocks */
    ChessColor bottom = app_board_bottom_color(app);
    ChessColor top = (ChessColor)(bottom ^ 1u);
    const char *top_name;
    const char *bottom_name;
    if (app_table_is_online(app)) {
        ChessColor local = app_table_local_color(app);
        top_name = (top == local) ? "You" : "Opponent";
        bottom_name = (bottom == local) ? "You" : "Opponent";
    } else {
        top_name = (top == CHESS_WHITE) ? "White" : "Black";
        bottom_name = (bottom == CHESS_WHITE) ? "White" : "Black";
    }
    draw_clock_block(assets, app, pal, (float)UI_RAIL_Y, top, top_name);
    draw_clock_block(assets, app, pal, (float)(UI_RAIL_Y + 478), bottom, bottom_name);

    /* Move panel */
    panel_box(PANEL_X, PANEL_Y, PANEL_W, PANEL_H, 6.0f, pal->panel, pal->border);

    UiControl controls[8];
    int control_count = table_controls(app, controls);
    for (int i = 0; i < control_count; ++i) {
        UiControl *c = &controls[i];
        bool hover = point_in(mouse.x, mouse.y, c->rect);
        if (hover && c->enabled) {
            round_rect(c->rect.x, c->rect.y, c->rect.width, c->rect.height, 4.0f, pal->hover);
        }
        Color color = c->enabled ? pal->muted : color_alpha(pal->muted, 0.32f);
        if (hover && c->enabled) color = pal->text;
        float cx = c->rect.x + c->rect.width * 0.5f;
        float cy = c->rect.y + c->rect.height * 0.5f;
        if (c->half) {
            draw_text_centered(assets->mono_medium, "\xC2\xBD", cx, cy, 15.0f, color);
        } else {
            ui_icon_draw(c->icon, cx, cy, 18.0f, color);
        }
    }

    if (app_table_result(app) != GAME_RESULT_NONE) {
        draw_result_block(assets, app, pal, mouse);
    } else {
        draw_active_panel(assets, app, pal, mouse);
    }
}

/* ---------- drawing: overlays ---------- */

static void draw_settings(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    /* Panel (a soft two-step shadow to the left, kept subtle in both themes) */
    DrawRectangle(UI_SETTINGS_X - 6, UI_SETTINGS_Y, 6, UI_SETTINGS_H, color_alpha(pal->shadow, 0.18f));
    DrawRectangle(UI_SETTINGS_X - 2, UI_SETTINGS_Y, 2, UI_SETTINGS_H, color_alpha(pal->shadow, 0.30f));
    DrawRectangle(UI_SETTINGS_X, UI_SETTINGS_Y, UI_SETTINGS_W, UI_SETTINGS_H, pal->panel);
    DrawRectangle(UI_SETTINGS_X, UI_SETTINGS_Y, 1, UI_SETTINGS_H, pal->border_strong);

    Rectangle back = settings_header_back_rect();
    if (point_in(mouse.x, mouse.y, back)) round_rect(back.x, back.y, back.width, back.height, 4.0f, pal->hover);
    ui_icon_draw(UI_ICON_CHEVRON_LEFT, back.x + 16.0f, back.y + 16.0f, 16.0f, pal->muted);
    draw_text_vcenter(assets->sans_semibold, "Settings", (float)UI_SETTINGS_X + 48.0f, (float)UI_SETTINGS_Y + 24.0f,
                      15.0f, pal->text);
    Rectangle close = settings_header_close_rect();
    if (point_in(mouse.x, mouse.y, close)) round_rect(close.x, close.y, close.width, close.height, 4.0f, pal->hover);
    ui_icon_draw(UI_ICON_CLOSE, close.x + 16.0f, close.y + 16.0f, 14.0f, pal->muted);

    /* Theme */
    draw_text_vcenter(assets->sans_medium, "Theme", 978.0f, 108.0f, 12.5f, pal->muted);
    Rectangle seg = settings_theme_seg_rect();
    panel_box(seg.x, seg.y, seg.width, seg.height, 4.0f, pal->bg, pal->border);
    static const char *const theme_labels[2] = { "Dark", "Light" };
    for (int i = 0; i < 2; ++i) {
        Rectangle r = settings_theme_btn_rect(i);
        bool active = app->theme == i;
        bool hover = point_in(mouse.x, mouse.y, r);
        if (active) panel_box(r.x, r.y, r.width, r.height, 3.0f, pal->raised, pal->selection);
        else if (hover) round_rect(r.x, r.y, r.width, r.height, 3.0f, pal->hover);
        draw_text_centered(assets->sans_medium, theme_labels[i], r.x + r.width * 0.5f, r.y + r.height * 0.5f, 12.5f,
                           active ? pal->text : pal->muted);
    }

    /* Board swatches */
    draw_text_vcenter(assets->sans_medium, "Board", 978.0f, 184.0f, 12.5f, pal->muted);
    for (int i = 0; i < board_theme_count(); ++i) {
        const BoardTheme *t = board_theme_at(i);
        Rectangle r = settings_swatch_rect(i);
        bool selected = app->board_theme == i;
        bool hover = point_in(mouse.x, mouse.y, r);
        DrawRectangle((int)r.x, (int)r.y, 33, 22, t->light);
        DrawRectangle((int)r.x + 33, (int)r.y, 32, 22, t->dark);
        DrawRectangle((int)r.x, (int)r.y + 22, 33, 22, t->dark);
        DrawRectangle((int)r.x + 33, (int)r.y + 22, 32, 22, t->light);
        round_rect(r.x, r.y, r.width, r.height, 4.0f, (Color){0, 0, 0, 0});
        if (selected) {
            DrawRectangleRoundedLinesEx(r, 2.0f * 4.0f / 45.0f, 8, 2.0f, pal->selection);
            Vector2 cc = {r.x + r.width - 11.0f, r.y + 11.0f};
            DrawCircleV(cc, 8.0f, pal->selection);
            ui_icon_draw(UI_ICON_CHECK, cc.x, cc.y, 11.0f, pal->panel);
        } else if (hover) {
            DrawRectangleRoundedLinesEx(r, 2.0f * 4.0f / 45.0f, 8, 1.0f, pal->border_strong);
        }
    }

    /* Pieces */
    draw_text_vcenter(assets->sans_medium, "Pieces", 978.0f, 479.0f, 12.5f, pal->muted);
    static const char *const piece_labels[2] = { "Papercut", "Classic" };
    for (int i = 0; i < 2; ++i) {
        Rectangle r = settings_piece_rect(i);
        bool active = app->piece_set == i;
        bool hover = point_in(mouse.x, mouse.y, r);
        if (active) panel_box(r.x, r.y, r.width, r.height, 4.0f, pal->raised, pal->selection);
        else panel_box(r.x, r.y, r.width, r.height, 4.0f, hover ? pal->hover : pal->bg, pal->border);
        float px = r.x + 8.0f;
        float py = r.y + 11.0f;
        draw_piece_texture(assets, i, PIECE_MAKE(CHESS_WHITE, PIECE_KING), px, py, 20.0f, 1.0f, WHITE);
        draw_piece_texture(assets, i, PIECE_MAKE(CHESS_WHITE, PIECE_QUEEN), px + 16.0f, py, 20.0f, 1.0f, WHITE);
        draw_piece_texture(assets, i, PIECE_MAKE(CHESS_WHITE, PIECE_KNIGHT), px + 32.0f, py, 20.0f, 1.0f, WHITE);
        draw_text_vcenter(assets->sans_medium, piece_labels[i], px + 58.0f, r.y + r.height * 0.5f, 12.5f,
                          active ? pal->text : pal->muted);
    }

    /* Toggles */
    static const char *const toggle_labels[2] = { "Sound", "Coordinates" };
    Rectangle rows[2] = { settings_sound_row_rect(), settings_coords_row_rect() };
    bool values[2] = { app->sound_on, app->coordinates };
    for (int i = 0; i < 2; ++i) {
        Rectangle row = rows[i];
        if (point_in(mouse.x, mouse.y, row)) round_rect(row.x, row.y, row.width, row.height, 5.0f, pal->hover);
        draw_text_vcenter(assets->sans_regular, toggle_labels[i], row.x + 2.0f, row.y + row.height * 0.5f, 13.0f,
                          pal->text);
        Rectangle sw = settings_switch_rect(row.y);
        round_rect(sw.x, sw.y, sw.width, sw.height, 10.0f, values[i] ? pal->text : pal->raised);
        float knob_x = values[i] ? (sw.x + sw.width - 2.0f - 16.0f) : (sw.x + 2.0f);
        DrawCircleV((Vector2){knob_x + 8.0f, sw.y + 10.0f}, 8.0f, values[i] ? pal->panel : pal->muted);
    }
}

static int wrap_text(Font font, const char *text, float size, float max_w,
                     char lines[16][PROTOCOL_CHAT_TEXT_MAX + 1], int max_lines)
{
    int count = 0;
    const char *p = text;
    while (*p && count < max_lines) {
        while (*p == ' ') ++p;
        if (!*p) break;

        const char *line_start = p;
        const char *line_end = p;
        while (*p) {
            const char *word_start = p;
            while (*p && *p != ' ') ++p;
            const char *word_end = p;
            if (word_end == word_start) break;

            char candidate[PROTOCOL_CHAT_TEXT_MAX + 1];
            size_t len = (size_t)(word_end - line_start);
            if (len > PROTOCOL_CHAT_TEXT_MAX) len = PROTOCOL_CHAT_TEXT_MAX;
            memcpy(candidate, line_start, len);
            candidate[len] = '\0';
            if (line_end != line_start && text_width(font, candidate, size) > max_w) {
                p = word_start;
                break;
            }
            line_end = word_end;
            while (*p == ' ') ++p;
        }

        if (line_end == line_start) {
            /* Single word wider than the popover: hard-break at characters. */
            size_t n = 1;
            while (line_start[n] != '\0' && n < PROTOCOL_CHAT_TEXT_MAX) {
                char probe[PROTOCOL_CHAT_TEXT_MAX + 1];
                memcpy(probe, line_start, n + 1);
                probe[n + 1] = '\0';
                if (text_width(font, probe, size) > max_w) break;
                ++n;
            }
            memcpy(lines[count], line_start, n);
            lines[count][n] = '\0';
            ++count;
            p = line_start + n;
            while (*p == ' ') ++p;
            continue;
        }

        size_t len = (size_t)(line_end - line_start);
        if (len > PROTOCOL_CHAT_TEXT_MAX) len = PROTOCOL_CHAT_TEXT_MAX;
        memcpy(lines[count], line_start, len);
        lines[count][len] = '\0';
        ++count;
    }
    return count;
}

static void draw_chat(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    /* popover shadow */
    round_rect((float)UI_CHAT_X - 4.0f, (float)UI_CHAT_Y + 8.0f, (float)UI_CHAT_W + 8.0f,
               (float)UI_CHAT_H + 4.0f, 10.0f, color_alpha(pal->shadow, 0.35f));
    panel_box((float)UI_CHAT_X, (float)UI_CHAT_Y, (float)UI_CHAT_W, (float)UI_CHAT_H, 6.0f,
              pal->panel, pal->border_strong);
    draw_text_vcenter(assets->sans_semibold, "Chat", (float)UI_CHAT_X + 12.0f, (float)UI_CHAT_Y + 19.0f, 13.0f,
                      pal->text);
    Rectangle close = chat_close_rect();
    if (point_in(mouse.x, mouse.y, close)) round_rect(close.x, close.y, close.width, close.height, 4.0f, pal->hover);
    ui_icon_draw(UI_ICON_CLOSE, close.x + 14.0f, close.y + 14.0f, 13.0f, pal->muted);

    float area_top = (float)UI_CHAT_Y + 38.0f;
    float area_bottom = (float)UI_CHAT_Y + 286.0f - 6.0f;
    float area_left = (float)UI_CHAT_X + 12.0f;
    float area_w = (float)UI_CHAT_W - 24.0f;

    size_t count = app->play_mode == APP_PLAY_ONLINE ? online_chat_count(app->online) : 0;
    size_t first = count;
    float total_h = 0.0f;
    char lines[16][PROTOCOL_CHAT_TEXT_MAX + 1];
    for (size_t idx = count; idx > 0; --idx) {
        bool local = false;
        char text[PROTOCOL_CHAT_TEXT_MAX + 1];
        if (!online_chat_at(app->online, idx - 1, &local, text, sizeof(text))) break;
        int line_count = wrap_text(assets->sans_regular, text, 12.5f, area_w, lines, 16);
        if (line_count < 1) line_count = 1;
        float h = 14.0f + (float)line_count * 17.0f + 7.0f;
        if (first != count && total_h + h > (area_bottom - area_top)) break;
        total_h += h;
        first = idx - 1;
    }

    float y = area_bottom - total_h;
    BeginScissorMode(UI_CHAT_X + 4, (int)area_top, UI_CHAT_W - 8, (int)(area_bottom - area_top));
    for (size_t idx = first; idx < count; ++idx) {
        bool local = false;
        char text[PROTOCOL_CHAT_TEXT_MAX + 1];
        if (!online_chat_at(app->online, idx, &local, text, sizeof(text))) continue;
        draw_text(assets->sans_medium, local ? "You" : "Opponent", area_left, y, 10.5f, pal->muted);
        y += 14.0f;
        int line_count = wrap_text(assets->sans_regular, text, 12.5f, area_w, lines, 16);
        for (int l = 0; l < line_count; ++l) {
            draw_text(assets->sans_regular, lines[l], area_left, y, 12.5f, pal->text);
            y += 17.0f;
        }
        y += 7.0f;
    }
    EndScissorMode();

    static const char *const quick_labels[5] = { "GG", "WP", "TY", "GTG", "BYE" };
    for (int i = 0; i < 5; ++i) {
        Rectangle r = chat_quick_rect(i);
        bool hover = point_in(mouse.x, mouse.y, r);
        panel_box(r.x, r.y, r.width, r.height, 4.0f, hover ? pal->hover : pal->raised, pal->border);
        draw_text_centered(assets->sans_semibold, quick_labels[i], r.x + r.width * 0.5f, r.y + r.height * 0.5f, 10.5f,
                           pal->text);
    }

    Rectangle input = chat_input_rect();
    panel_box(input.x, input.y, input.width, input.height, 4.0f, pal->bg, pal->selection);
    if (app->chat_draft_len == 0) {
        draw_text_vcenter(assets->sans_regular, "Message", input.x + 9.0f, input.y + input.height * 0.5f, 12.5f,
                          pal->muted);
    } else {
        draw_text_vcenter(assets->sans_regular, app->chat_draft, input.x + 9.0f, input.y + input.height * 0.5f, 12.5f,
                          pal->text);
    }
    Rectangle send = chat_send_rect();
    bool shover = point_in(mouse.x, mouse.y, send);
    panel_box(send.x, send.y, send.width, send.height, 4.0f, shover ? pal->hover : pal->raised, pal->border);
    ui_icon_draw(UI_ICON_SEND, send.x + 16.0f, send.y + 16.0f, 16.0f, pal->text);
}

static void draw_modal(const UiAssets *assets, const App *app, const UiPalette *pal, Vector2 mouse)
{
    DrawRectangle(0, 0, UI_WIN_W, UI_WIN_H, pal->scrim);
    ModalLayout ml;
    modal_layout(app, &ml);
    Rectangle card = ml.card;
    round_rect(card.x - 6.0f, card.y + 10.0f, card.width + 12.0f, card.height + 8.0f, 10.0f,
               color_alpha(pal->shadow, 0.5f));
    panel_box(card.x, card.y, card.width, card.height, 7.0f, pal->panel, pal->border_strong);

    float content_x = card.x + 18.0f;
    float title_x = content_x;

    switch (app->modal) {
    case APP_MODAL_HOST:
        if (app->host_stage == APP_HOST_ERROR) {
            draw_text(assets->sans_semibold, "Relay error", title_x, ml.title_y, 16.0f, pal->text);
            draw_text_vcenter(assets->sans_regular, "Couldn't open the room.", title_x, ml.line_y + 8.0f, 13.0f,
                              pal->muted);
            bool hover = point_in(mouse.x, mouse.y, ml.secondary);
            draw_button_box(assets, pal, ml.secondary, "Cancel", 0, false, hover, false);
            hover = point_in(mouse.x, mouse.y, ml.primary);
            draw_button_box(assets, pal, ml.primary, "Try again", 1, false, hover, false);
        } else {
            draw_text(assets->sans_semibold, "Host a game", title_x, ml.title_y, 16.0f, pal->text);
            bool busy = app->host_stage == APP_HOST_CREATING;
            static const char *const side_labels[3] = { "White", "Random", "Black" };
            for (int i = 0; i < 3; ++i) {
                Rectangle r = ml.side[i];
                bool selected;
                if (i == 1) selected = app->host_random;
                else selected = !app->host_random &&
                                app->host_choice == ((i == 0) ? CHESS_WHITE : CHESS_BLACK);
                bool hover = point_in(mouse.x, mouse.y, r) && !busy;
                if (selected) panel_box(r.x, r.y, r.width, r.height, 5.0f, pal->raised, pal->selection);
                else panel_box(r.x, r.y, r.width, r.height, 5.0f, hover ? pal->hover : pal->bg, pal->border);
                float alpha = busy ? 0.5f : 1.0f;
                if (i == 1) {
                    draw_piece_texture(assets, app->piece_set, PIECE_MAKE(CHESS_WHITE, PIECE_KING),
                                       r.x + r.width * 0.5f - 24.0f, r.y + 20.0f, 26.0f, alpha, WHITE);
                    draw_piece_texture(assets, app->piece_set, PIECE_MAKE(CHESS_BLACK, PIECE_KING),
                                       r.x + r.width * 0.5f - 2.0f, r.y + 20.0f, 26.0f, alpha, WHITE);
                } else {
                    Piece king = PIECE_MAKE((i == 0) ? CHESS_WHITE : CHESS_BLACK, PIECE_KING);
                    draw_piece_texture(assets, app->piece_set, king, r.x + r.width * 0.5f - 20.0f, r.y + 14.0f, 40.0f,
                                       alpha, WHITE);
                }
                draw_text_centered(assets->sans_medium, side_labels[i], r.x + r.width * 0.5f, r.y + 74.0f, 13.5f,
                                   busy ? color_alpha(pal->text, 0.5f) : pal->text);
            }
            bool hover = point_in(mouse.x, mouse.y, ml.secondary) && !busy;
            draw_button_box(assets, pal, ml.secondary, "Cancel", 0, busy, hover, false);
            hover = point_in(mouse.x, mouse.y, ml.primary) && !busy;
            draw_button_box(assets, pal, ml.primary, busy ? "Opening\xE2\x80\xA6" : "Open room", 1, busy, hover, busy);
        }
        break;

    case APP_MODAL_ROOM: {
        draw_text(assets->sans_semibold, "Room", title_x, ml.title_y, 16.0f, pal->text);
        const char *code = online_room_code(app->online);
        draw_text_spacing(assets->mono_semibold, code, card.x + card.width * 0.5f -
                          text_width(assets->mono_semibold, code, 40.0f) * 0.5f - 3.0f, ml.code_y, 40.0f, 6.4f,
                          pal->text);
        const char *waiting = "Waiting for opponent\xE2\x80\xA6";
        float tw = text_width(assets->sans_regular, waiting, 13.0f);
        draw_spinner(card.x + card.width * 0.5f - tw * 0.5f - 12.0f, ml.prompt_y, 6.0f, pal->muted);
        draw_text_vcenter(assets->sans_regular, waiting, card.x + card.width * 0.5f - tw * 0.5f + 4.0f, ml.prompt_y,
                          13.0f, pal->muted);
        bool hover = point_in(mouse.x, mouse.y, ml.secondary);
        draw_button_box(assets, pal, ml.secondary, "Cancel", 0, false, hover, false);
        hover = point_in(mouse.x, mouse.y, ml.primary);
        bool copied = app->copy_feedback > 0.0f;
        if (copied) draw_button_box(assets, pal, ml.primary, "Copied", 1, false, hover, false);
        else draw_button_box(assets, pal, ml.primary, "Copy", 1, false, hover, false);
        float icon_x = ml.primary.x + ml.primary.width * 0.5f - 30.0f;
        float cy = ml.primary.y + ml.primary.height * 0.5f;
        if (copied) ui_icon_draw(UI_ICON_CHECK, icon_x, cy, 15.0f, pal->white);
        else ui_icon_draw(UI_ICON_COPY, icon_x, cy, 15.0f, pal->white);
        break;
    }

    case APP_MODAL_JOIN:
        draw_text(assets->sans_semibold, "Join a game", title_x, ml.title_y, 16.0f, pal->text);
        if (app->join_stage == APP_JOIN_ENTRY) {
            draw_text_vcenter(assets->sans_medium, "Room code", content_x, ml.prompt_y + 8.0f, 12.5f, pal->muted);
            for (int i = 0; i < 6; ++i) {
                Rectangle b = ml.boxes[i];
                bool focused = (i == app->join_len) || (app->join_len == 6 && i == 5);
                panel_box(b.x, b.y, b.width, b.height, 5.0f, pal->bg,
                          focused ? pal->selection : pal->border_strong);
                if (i < app->join_len) {
                    char c[2] = { app->join_code[i], '\0' };
                    draw_text_centered(assets->mono_semibold, c, b.x + b.width * 0.5f, b.y + b.height * 0.5f, 22.0f,
                                       pal->text);
                }
            }
            if (app->join_error[0] != '\0') {
                draw_text(assets->sans_regular, app->join_error, content_x, ml.error_y, 12.5f, pal->danger_text);
            }
            bool hover = point_in(mouse.x, mouse.y, ml.secondary);
            draw_button_box(assets, pal, ml.secondary, "Cancel", 0, false, hover, false);
            hover = point_in(mouse.x, mouse.y, ml.primary);
            draw_button_box(assets, pal, ml.primary, "Join", 1, false, hover, false);
        } else if (app->join_stage == APP_JOIN_CONNECTING) {
            const char *label = "Connecting\xE2\x80\xA6";
            float tw = text_width(assets->sans_regular, label, 13.0f);
            float cx = card.x + card.width * 0.5f;
            draw_spinner(cx - tw * 0.5f - 12.0f, ml.prompt_y + 4.0f, 7.0f, pal->muted);
            draw_text_vcenter(assets->sans_regular, label, cx - tw * 0.5f + 4.0f, ml.prompt_y + 4.0f, 13.0f,
                              pal->muted);
            bool hover = point_in(mouse.x, mouse.y, ml.primary);
            draw_button_box(assets, pal, ml.primary, "Cancel", 0, false, hover, false);
        } else {
            draw_text_centered(assets->sans_regular, app->join_error, card.x + card.width * 0.5f, ml.line_y + 8.0f,
                               13.0f, pal->danger_text);
            bool hover = point_in(mouse.x, mouse.y, ml.secondary);
            draw_button_box(assets, pal, ml.secondary, "Cancel", 0, false, hover, false);
            hover = point_in(mouse.x, mouse.y, ml.primary);
            draw_button_box(assets, pal, ml.primary, "Try again", 1, false, hover, false);
        }
        break;

    case APP_MODAL_RESIGN:
        draw_text(assets->sans_semibold, "Resign?", title_x, ml.title_y, 16.0f, pal->text);
        {
            bool hover = point_in(mouse.x, mouse.y, ml.secondary);
            draw_button_box(assets, pal, ml.secondary, "Cancel", 0, false, hover, false);
            hover = point_in(mouse.x, mouse.y, ml.primary);
            draw_button_box(assets, pal, ml.primary, "Resign", 2, false, hover, false);
        }
        break;

    case APP_MODAL_LEAVE:
        draw_text(assets->sans_semibold, "Leave table?", title_x, ml.title_y, 16.0f, pal->text);
        {
            bool hover = point_in(mouse.x, mouse.y, ml.secondary);
            draw_button_box(assets, pal, ml.secondary, "Cancel", 0, false, hover, false);
            hover = point_in(mouse.x, mouse.y, ml.primary);
            draw_button_box(assets, pal, ml.primary, "Leave", 2, false, hover, false);
        }
        break;

    case APP_MODAL_SYS: {
        const char *title = "Connection lost";
        if (app->system_kind == APP_SYS_OPPONENT_LEFT) title = "Opponent left";
        else if (app->system_kind == APP_SYS_RELAY_ERROR) title = "Relay unreachable";
        const char *line = app->system_line[0] ? app->system_line : "Can't reach the relay.";
        draw_text(assets->sans_semibold, title, content_x, ml.title_y, 17.0f, pal->text);
        draw_text_vcenter(assets->sans_regular, line, content_x, ml.line_y + 8.0f, 13.0f, pal->muted);
        bool hover = point_in(mouse.x, mouse.y, ml.primary);
        draw_button_box(assets, pal, ml.primary, "Leave", 1, false, hover, false);
        break;
    }

    case APP_MODAL_NONE:
    default:
        break;
    }
}

static void draw_toast(const UiAssets *assets, const App *app, const UiPalette *pal)
{
    if (app->notice[0] == '\0' || app->notice_remaining <= 0.0f) return;
    float alpha = 1.0f;
    if (app->notice_remaining < 0.2f) alpha = app->notice_remaining / 0.2f;
    float w = text_width(assets->sans_medium, app->notice, 12.5f) + 28.0f;
    float h = 31.0f;
    float x = ((float)UI_WIN_W - w) * 0.5f;
    float y = (float)UI_WIN_H - 22.0f - h;
    round_rect(x, y, w, h, 4.0f, color_alpha(pal->toast_bg, alpha));
    draw_text_centered(assets->sans_medium, app->notice, x + w * 0.5f, y + h * 0.5f, 12.5f,
                       color_alpha(pal->toast_fg, alpha));
}

/* ---------- lifecycle / draw entry ---------- */

Ui *ui_create(void)
{
    Ui *ui = (Ui *)calloc(1, sizeof(*ui));
    if (!ui) return NULL;
    if (!ui_assets_load(&ui->assets)) {
        free(ui);
        return NULL;
    }
    return ui;
}

void ui_destroy(Ui *ui)
{
    if (!ui) return;
    ui_assets_unload(&ui->assets);
    free(ui);
}

void ui_clipboard_set(const char *text)
{
    ui_clipboard_set_impl(text);
}

const char *ui_clipboard_get(void)
{
    return ui_clipboard_get_impl();
}

void ui_draw(Ui *ui, App *app)
{
    UiPalette pal = ui_palette(app->theme == 1 ? UI_THEME_LIGHT : UI_THEME_DARK);
    Vector2 mouse = GetMousePosition();

    if (app->sound_request >= 0) {
        if (app->sound_request < (int)UI_SOUND_COUNT) {
            ui_sound_play(&ui->assets, (UiSoundId)app->sound_request, app->sound_on);
        }
        app->sound_request = -1;
    }

    ClearBackground(pal.bg);
    draw_top_bar(&ui->assets, app, &pal, mouse);

    if (app->screen == APP_SCREEN_HOME) {
        draw_home(&ui->assets, app, &pal, mouse);
    } else {
        draw_table(&ui->assets, app, &pal, mouse);
    }

    if (app->chat_open && app->screen == APP_SCREEN_TABLE && app_table_is_online(app)) {
        draw_chat(&ui->assets, app, &pal, mouse);
    }
    if (app->settings_open) {
        draw_settings(&ui->assets, app, &pal, mouse);
    }
    if (app->modal != APP_MODAL_NONE) {
        draw_modal(&ui->assets, app, &pal, mouse);
    }
    draw_toast(&ui->assets, app, &pal);
}
