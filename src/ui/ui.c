#include "ui.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "raylib.h"
#include "theme.h"

/* ---- Layout ------------------------------------------------------------ */

#define TOP_RULE_Y        30
#define BOTTOM_RULE_Y     768
#define LEFT_MARGIN       64
#define RIGHT_MARGIN      1216

/* Menu illustration */
#define MOTIF_X           76
#define MOTIF_Y           352
#define MOTIF_SQUARE      48
#define MOTIF_SIZE        (MOTIF_SQUARE * 8)
#define CAPTION_Y         324
#define DIVIDER_X         660
#define DIVIDER_TOP       320
#define DIVIDER_BOTTOM    756
#define CONTENT_X         700
#define CONTENT_RIGHT     RIGHT_MARGIN
#define MENU_TOP          362
#define MENU_ROW_HEIGHT   86
#define MENU_HIT_LEFT     (CONTENT_X - 24)
#define FOOTER_Y          730

/* Sheet header used outside the menu */
#define HEADER_RULE_Y     88
#define HEADER_RIGHT_X    1224

/* Table */
#define BOARD_X           64
#define BOARD_Y           112
#define BOARD_SQUARE      80
#define BOARD_SIZE        (BOARD_SQUARE * 8)
#define PANEL_X           744
#define PANEL_RIGHT       1224
#define PANEL_BOTTOM      772
#define BTN_W             234
#define BTN_H             38
#define BTN_GAP_X         12
#define BTN_GAP_Y         8
#define TABLE_BTN_TOP     526
#define PROMO_W           436
#define PROMO_H           160
#define PROMO_OPT         84
#define PROMO_GAP         10
#define FAILED_X          370
#define FAILED_Y          282
#define FAILED_W          540
#define FAILED_H          244

/* Lobby */
#define LOBBY_X           80
#define LOBBY_COLOR_Y     326
#define LOBBY_COLOR_W     248
#define LOBBY_COLOR_H     76
#define LOBBY_COLOR_STEP  264
#define HOST_CODE_X       80
#define HOST_CODE_Y       462
#define HOST_CODE_W       62
#define HOST_CODE_H       80
#define HOST_CODE_STEP    72
#define HOST_BTN_Y        704
#define JOIN_BOX_X        80
#define JOIN_BOX_Y        300
#define JOIN_BOX_W        62
#define JOIN_BOX_H        84
#define JOIN_BOX_STEP     72
#define JOIN_BTN_Y        512
#define LOBBY_BTN_H       44
#define LOBBY_COLUMN_RULE 724
#define LOBBY_NOTE_X      772

#define COL_PAPER_LIGHT   ((Color){ 0xF7, 0xF1, 0xE5, 0xFF })
#define COL_VERMILION_TINT ((Color){ 0xF4, 0xDF, 0xD6, 0xFF })

/* ---- Types ------------------------------------------------------------- */

struct Ui {
    UiAssets assets;
};

typedef struct {
    Rectangle rect;
    const char *label;
    UiActionType action;
    int value;
    bool primary;
    bool disabled;
} UiButton;

static const PieceType PROMO_ORDER[4] = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT };

/* ---- Text and drawing helpers ----------------------------------------- */

static void draw_text(Font font, const char *text, float x, float y, float size, float spacing, Color color)
{
    DrawTextEx(font, text, (Vector2){ x, y }, size, spacing, color);
}

static float text_width(Font font, const char *text, float size, float spacing)
{
    return MeasureTextEx(font, text, size, spacing).x;
}

static void draw_text_right(Font font, const char *text, float right_x, float y, float size, float spacing, Color color)
{
    draw_text(font, text, right_x - text_width(font, text, size, spacing), y, size, spacing, color);
}

static void draw_text_centered(Font font, const char *text, float center_x, float y, float size, float spacing, Color color)
{
    draw_text(font, text, center_x - text_width(font, text, size, spacing) * 0.5f, y, size, spacing, color);
}

static void draw_text_fit(Font font, const char *text, float x, float y, float size, float spacing,
                          Color color, float max_width)
{
    char buffer[APP_NOTICE_CAP + 8];
    size_t len = strlen(text);
    if (len >= APP_NOTICE_CAP + 4) len = APP_NOTICE_CAP + 3;
    memcpy(buffer, text, len);
    buffer[len] = '\0';

    if (text_width(font, buffer, size, spacing) > max_width) {
        while (len > 0 && text_width(font, buffer, size, spacing) > max_width - 14.0f) {
            buffer[--len] = '\0';
        }
        memcpy(buffer + len, "...", 4);
    }
    draw_text(font, buffer, x, y, size, spacing, color);
}

static void draw_text_fit_centered(Font font, const char *text, float center_x, float y, float size,
                                   float spacing, Color color, float max_width)
{
    char buffer[APP_NOTICE_CAP + 8];
    size_t len = strlen(text);
    if (len >= APP_NOTICE_CAP + 4) len = APP_NOTICE_CAP + 3;
    memcpy(buffer, text, len);
    buffer[len] = '\0';

    if (text_width(font, buffer, size, spacing) > max_width) {
        while (len > 0 && text_width(font, buffer, size, spacing) > max_width - 16.0f) {
            buffer[--len] = '\0';
        }
        memcpy(buffer + len, "...", 4);
    }
    draw_text_centered(font, buffer, center_x, y, size, spacing, color);
}

static void draw_paper(uint32_t *seed)
{
    ClearBackground(COL_PAPER);

    for (int i = 0; i < 220; ++i) {
        *seed = *seed * 1664525u + 1013904223u;
        int x = (int)((*seed >> 16) % (uint32_t)UI_WIDTH);
        *seed = *seed * 1664525u + 1013904223u;
        int y = (int)((*seed >> 16) % (uint32_t)UI_HEIGHT);
        unsigned char alpha = (unsigned char)(10u + ((*seed >> 8) % 18u));
        DrawPixel(x, y, (Color){ 0x5A, 0x49, 0x32, alpha });
        if ((i & 7) == 0) {
            DrawPixel(x + 1, y, (Color){ 0x5A, 0x49, 0x32, (unsigned char)(alpha / 2u) });
        }
    }
}

static void draw_sheet_header(const UiAssets *assets, const char *right_text)
{
    draw_text(assets->display, "C-hess", 54.0f, 22.0f, 44.0f, 0.0f, COL_INK);
    draw_text(assets->mono_semibold, "MATCH SHEET", 192.0f, 36.0f, 11.5f, 2.0f, COL_INK_SOFT);
    draw_text_right(assets->mono_semibold, right_text, (float)HEADER_RIGHT_X, 36.0f, 12.0f, 1.6f, COL_INK);
    DrawRectangle(56, HEADER_RULE_Y, HEADER_RIGHT_X - 56, 1, COL_RULE);
}

/* ---- Buttons and shared hit regions ------------------------------------ */

static Rectangle host_color_rect(int color)
{
    return (Rectangle){
        (float)LOBBY_X + (float)color * (float)LOBBY_COLOR_STEP,
        (float)LOBBY_COLOR_Y,
        (float)LOBBY_COLOR_W,
        (float)LOBBY_COLOR_H
    };
}

static Rectangle failed_button_rect(void)
{
    return (Rectangle){ (float)FAILED_X + 160.0f, (float)FAILED_Y + 174.0f, 220.0f, 44.0f };
}

static Rectangle promotion_panel_rect(void)
{
    return (Rectangle){
        (float)BOARD_X + ((float)BOARD_SIZE - (float)PROMO_W) * 0.5f,
        (float)BOARD_Y + ((float)BOARD_SIZE - (float)PROMO_H) * 0.5f,
        (float)PROMO_W,
        (float)PROMO_H
    };
}

static Rectangle promotion_option_rect(int index)
{
    Rectangle panel = promotion_panel_rect();
    float total = 4.0f * (float)PROMO_OPT + 3.0f * (float)PROMO_GAP;
    float start = panel.x + (panel.width - total) * 0.5f;
    return (Rectangle){
        start + (float)index * (float)(PROMO_OPT + PROMO_GAP),
        panel.y + 58.0f,
        (float)PROMO_OPT,
        (float)PROMO_OPT
    };
}

static int host_lobby_buttons(const App *app, UiButton *out, int max)
{
    OnlineState state = online_state(app->online);
    int count = 0;
    float x = (float)LOBBY_X;
    const float y = (float)HOST_BTN_Y;
    const float h = (float)LOBBY_BTN_H;

    if (state == ONLINE_IDLE) {
        if (count < max) out[count++] = (UiButton){ { x, y, 184.0f, h }, "OPEN ROOM", UI_ACTION_HOST_OPEN_ROOM, 0, true, false };
        x += 184.0f + 12.0f;
        if (count < max) out[count++] = (UiButton){ { x, y, 112.0f, h }, "BACK", UI_ACTION_LOBBY_BACK, 0, false, false };
    } else {
        if (count < max) out[count++] = (UiButton){ { x, y, 178.0f, h }, "CANCEL ROOM", UI_ACTION_HOST_CANCEL, 0, false, false };
        x += 178.0f + 12.0f;
        if (count < max) out[count++] = (UiButton){ { x, y, 112.0f, h }, "BACK", UI_ACTION_LOBBY_BACK, 0, false, false };
    }
    return count;
}

static int join_lobby_buttons(const App *app, UiButton *out, int max)
{
    OnlineState state = online_state(app->online);
    int count = 0;
    float x = (float)LOBBY_X;
    const float y = (float)JOIN_BTN_Y;
    const float h = (float)LOBBY_BTN_H;

    if (state == ONLINE_CONNECTING) {
        if (count < max) out[count++] = (UiButton){ { x, y, 186.0f, h }, "JOINING...", UI_ACTION_JOIN_SUBMIT, 0, true, true };
        x += 186.0f + 12.0f;
        if (count < max) out[count++] = (UiButton){ { x, y, 112.0f, h }, "CLEAR", UI_ACTION_JOIN_CLEAR, 0, false, true };
        x += 112.0f + 12.0f;
        if (count < max) out[count++] = (UiButton){ { x, y, 112.0f, h }, "BACK", UI_ACTION_LOBBY_BACK, 0, false, false };
        return count;
    }

    if (count < max) out[count++] = (UiButton){ { x, y, 186.0f, h }, "TAKE A SEAT", UI_ACTION_JOIN_SUBMIT, 0, true, app->join_len != APP_CODE_LEN };
    x += 186.0f + 12.0f;
    if (count < max) out[count++] = (UiButton){ { x, y, 112.0f, h }, "CLEAR", UI_ACTION_JOIN_CLEAR, 0, false, app->join_len == 0 };
    x += 112.0f + 12.0f;
    if (count < max) out[count++] = (UiButton){ { x, y, 112.0f, h }, "BACK", UI_ACTION_LOBBY_BACK, 0, false, false };
    return count;
}

static void table_button_action(const App *app, UiButton *out, int max, int *count_out)
{
    int count = 0;
    bool online = app_table_is_online(app);

    if (online && app_table_online_failed(app)) {
        *count_out = 0;
        return;
    }

    if (!online) {
        if (count < max) out[count++] = (UiButton){ {0}, "NEW GAME", UI_ACTION_TABLE_NEW_GAME, 0, true, false };
        if (count < max) out[count++] = (UiButton){ {0}, "UNDO MOVE", UI_ACTION_TABLE_UNDO, 0, false, app->local_game.count == 0 };
        if (app_table_claimable_draw(app) != GAME_END_NONE && count < max) {
            out[count++] = (UiButton){ {0}, "CLAIM DRAW", UI_ACTION_TABLE_CLAIM_DRAW, 0, false, false };
        }
        if (count < max) out[count++] = (UiButton){ {0}, "FLIP BOARD", UI_ACTION_TABLE_FLIP, 0, false, false };
        if (count < max) out[count++] = (UiButton){ {0}, app->confirm_leave ? "CONFIRM LEAVE" : "LEAVE TABLE", UI_ACTION_TABLE_LEAVE, 0, false, false };
    } else {
        const OnlineSession *online_session = app->online;
        GameResult result = app_table_result(app);
        bool awaiting = online_awaiting_snapshot(online_session);
        bool move_pending = online_move_pending(online_session);

        if (awaiting) {
            if (count < max) out[count++] = (UiButton){ {0}, "RESYNC", UI_ACTION_TABLE_RESYNC, 0, false, false };
            if (count < max) out[count++] = (UiButton){ {0}, app->confirm_leave ? "CONFIRM LEAVE" : "LEAVE TABLE", UI_ACTION_TABLE_LEAVE, 0, false, false };
        } else if (result == GAME_RESULT_NONE) {
            if (online_draw_offered_to_local(online_session)) {
                if (count < max) out[count++] = (UiButton){ {0}, "ACCEPT DRAW", UI_ACTION_TABLE_ACCEPT_DRAW, 0, true, false };
                if (count < max) out[count++] = (UiButton){ {0}, "DECLINE DRAW", UI_ACTION_TABLE_DECLINE_DRAW, 0, false, false };
            } else if (online_draw_offer_pending(online_session)) {
                if (count < max) out[count++] = (UiButton){ {0}, "DRAW OFFERED...", UI_ACTION_NONE, 0, false, true };
            } else {
                if (count < max) out[count++] = (UiButton){ {0}, "OFFER DRAW", UI_ACTION_TABLE_OFFER_DRAW, 0, false, move_pending };
            }

            GameEndReason claim = app_table_claimable_draw(app);
            if ((claim == GAME_END_FIFTY_MOVES_CLAIM || claim == GAME_END_THREEFOLD_REPETITION_CLAIM) &&
                app_table_local_can_move(app) && count < max) {
                out[count++] = (UiButton){ {0}, "CLAIM DRAW", UI_ACTION_TABLE_CLAIM_DRAW, 0, false, false };
            }

            if (count < max) out[count++] = (UiButton){ {0}, app->confirm_resign ? "CONFIRM RESIGN" : "RESIGN", UI_ACTION_TABLE_RESIGN, 0, false, false };
            if (count < max) out[count++] = (UiButton){ {0}, "FLIP BOARD", UI_ACTION_TABLE_FLIP, 0, false, false };
            if (count < max) out[count++] = (UiButton){ {0}, app->confirm_leave ? "CONFIRM LEAVE" : "LEAVE TABLE", UI_ACTION_TABLE_LEAVE, 0, false, false };
        } else {
            if (online_rematch_offered_to_local(online_session)) {
                if (count < max) out[count++] = (UiButton){ {0}, "ACCEPT REMATCH", UI_ACTION_TABLE_ACCEPT_REMATCH, 0, true, false };
                if (count < max) out[count++] = (UiButton){ {0}, "DECLINE REMATCH", UI_ACTION_TABLE_DECLINE_REMATCH, 0, false, false };
            } else if (online_rematch_pending(online_session)) {
                if (count < max) out[count++] = (UiButton){ {0}, "REMATCH OFFERED...", UI_ACTION_NONE, 0, false, true };
            } else {
                if (count < max) out[count++] = (UiButton){ {0}, "REQUEST REMATCH", UI_ACTION_TABLE_REQUEST_REMATCH, 0, true, false };
            }
            if (count < max) out[count++] = (UiButton){ {0}, "FLIP BOARD", UI_ACTION_TABLE_FLIP, 0, false, false };
            if (count < max) out[count++] = (UiButton){ {0}, "LEAVE TABLE", UI_ACTION_TABLE_LEAVE, 0, false, false };
        }
    }

    for (int i = 0; i < count; ++i) {
        int col = i % 2;
        int row = i / 2;
        out[i].rect = (Rectangle){
            (float)PANEL_X + (float)col * (float)(BTN_W + BTN_GAP_X),
            (float)TABLE_BTN_TOP + (float)row * (float)(BTN_H + BTN_GAP_Y),
            (float)BTN_W,
            (float)BTN_H
        };
    }

    *count_out = count;
}

static void draw_button(const UiAssets *assets, const UiButton *button, Vector2 mouse)
{
    bool hovered = !button->disabled && CheckCollisionPointRec(mouse, button->rect);
    Color fill;
    Color border;
    Color text;

    if (button->disabled) {
        fill = COL_PAPER_EDGE;
        border = COL_RULE;
        text = COL_INK_SOFT;
    } else if (button->primary) {
        fill = hovered ? COL_VERMILION_DK : COL_VERMILION;
        border = fill;
        text = COL_PAPER;
    } else if (hovered) {
        fill = COL_INK;
        border = COL_INK;
        text = COL_PAPER;
    } else {
        fill = COL_PAPER_EDGE;
        border = COL_INK;
        text = COL_INK;
    }

    DrawRectangle((int)button->rect.x, (int)button->rect.y, (int)button->rect.width, (int)button->rect.height, fill);
    DrawRectangleLinesEx(button->rect, hovered ? 2.0f : 1.5f, border);

    const float size = 12.5f;
    const float spacing = 1.4f;
    float width = text_width(assets->mono_semibold, button->label, size, spacing);
    float height = MeasureTextEx(assets->mono_semibold, button->label, size, spacing).y;
    draw_text(assets->mono_semibold, button->label,
              button->rect.x + (button->rect.width - width) * 0.5f,
              button->rect.y + (button->rect.height - height) * 0.5f + 1.0f,
              size, spacing, text);
}

static UiAction button_hit(const UiButton *buttons, int count, float x, float y)
{
    Vector2 point = { x, y };
    for (int i = 0; i < count; ++i) {
        if (buttons[i].disabled) continue;
        if (buttons[i].action == UI_ACTION_NONE) continue;
        if (CheckCollisionPointRec(point, buttons[i].rect)) {
            return (UiAction){ .type = buttons[i].action, .value = buttons[i].value, .square = SQUARE_NONE };
        }
    }
    return (UiAction){0};
}

/* ---- Board geometry ---------------------------------------------------- */

static Square square_from_display(int row, int col, ChessColor bottom)
{
    if (bottom == CHESS_WHITE) return SQUARE_MAKE(col, 7 - row);
    return SQUARE_MAKE(7 - col, row);
}

static void display_from_square(Square sq, ChessColor bottom, int *row, int *col)
{
    int file = SQUARE_FILE(sq);
    int rank = SQUARE_RANK(sq);
    if (bottom == CHESS_WHITE) {
        *row = 7 - rank;
        *col = file;
    } else {
        *row = rank;
        *col = 7 - file;
    }
}

static Rectangle square_rect(Square sq, ChessColor bottom)
{
    int row = 0, col = 0;
    display_from_square(sq, bottom, &row, &col);
    return (Rectangle){
        (float)BOARD_X + (float)col * (float)BOARD_SQUARE,
        (float)BOARD_Y + (float)row * (float)BOARD_SQUARE,
        (float)BOARD_SQUARE,
        (float)BOARD_SQUARE
    };
}

static bool board_square_at(float x, float y, ChessColor bottom, Square *out)
{
    if (x < (float)BOARD_X || x >= (float)(BOARD_X + BOARD_SIZE)) return false;
    if (y < (float)BOARD_Y || y >= (float)(BOARD_Y + BOARD_SIZE)) return false;
    int col = (int)((x - (float)BOARD_X) / (float)BOARD_SQUARE);
    int row = (int)((y - (float)BOARD_Y) / (float)BOARD_SQUARE);
    if (col < 0) col = 0;
    if (col > 7) col = 7;
    if (row < 0) row = 0;
    if (row > 7) row = 7;
    *out = square_from_display(row, col, bottom);
    return true;
}

static int menu_row_at(float x, float y)
{
    if (x < (float)MENU_HIT_LEFT || x > (float)CONTENT_RIGHT) return -1;
    for (int i = 0; i < APP_MENU_COUNT; ++i) {
        float top = (float)(MENU_TOP + i * MENU_ROW_HEIGHT);
        if (y >= top && y < top + (float)MENU_ROW_HEIGHT) return i;
    }
    return -1;
}

UiAction ui_hit_test(float x, float y, const App *app)
{
    if (!app) return (UiAction){0};
    Vector2 point = { x, y };

    switch (app->screen) {
    case APP_SCREEN_MENU: {
        int item = menu_row_at(x, y);
        if (item >= 0) return (UiAction){ .type = UI_ACTION_MENU_ITEM, .value = item, .square = SQUARE_NONE };
        return (UiAction){0};
    }

    case APP_SCREEN_HOST_LOBBY: {
        if (online_state(app->online) == ONLINE_IDLE) {
            for (int color = 0; color < 2; ++color) {
                if (CheckCollisionPointRec(point, host_color_rect(color))) {
                    return (UiAction){ .type = UI_ACTION_HOST_COLOR, .value = color, .square = SQUARE_NONE };
                }
            }
        }
        UiButton buttons[4];
        int count = host_lobby_buttons(app, buttons, 4);
        return button_hit(buttons, count, x, y);
    }

    case APP_SCREEN_JOIN_LOBBY: {
        UiButton buttons[4];
        int count = join_lobby_buttons(app, buttons, 4);
        return button_hit(buttons, count, x, y);
    }

    case APP_SCREEN_TABLE: {
        if (app_table_online_failed(app)) {
            if (CheckCollisionPointRec(point, failed_button_rect())) {
                return (UiAction){ .type = UI_ACTION_TABLE_RETURN_MENU, .square = SQUARE_NONE };
            }
            return (UiAction){0};
        }

        if (app->promotion.active) {
            for (int i = 0; i < 4; ++i) {
                if (CheckCollisionPointRec(point, promotion_option_rect(i))) {
                    return (UiAction){ .type = UI_ACTION_PROMOTION, .value = (int)PROMO_ORDER[i], .square = SQUARE_NONE };
                }
            }
            return (UiAction){0};
        }

        UiButton buttons[8];
        int button_count = 0;
        table_button_action(app, buttons, 8, &button_count);
        UiAction action = button_hit(buttons, button_count, x, y);
        if (action.type != UI_ACTION_NONE) return action;

        Square square = SQUARE_NONE;
        if (board_square_at(x, y, app_board_bottom_color(app), &square)) {
            return (UiAction){ .type = UI_ACTION_TABLE_SQUARE, .square = square };
        }
        return (UiAction){0};
    }
    }

    return (UiAction){0};
}

/* ---- Menu screen ------------------------------------------------------- */

static const char *const MENU_TITLES[APP_MENU_COUNT] = {
    "Local table",
    "Host a game",
    "Join a game",
    "Quit",
};

static const char *const MENU_DESCRIPTIONS[APP_MENU_COUNT] = {
    "Two players, one board, no wires.",
    "Open a table and share its code.",
    "Enter a code and take the other chair.",
    "Fold the board for now.",
};

static void draw_menu_masthead(const UiAssets *assets)
{
    DrawRectangle(LEFT_MARGIN, 53, 8, 8, COL_VERMILION);
    draw_text(assets->mono_semibold, "MATCH SHEET", 80.0f, 50.0f, 12.5f, 2.0f, COL_INK);
    draw_text_right(assets->mono_regular, "VOL. I  \xC2\xB7  No. 01", (float)RIGHT_MARGIN, 50.0f, 12.5f, 1.2f, COL_INK_SOFT);

    draw_text(assets->display, "C-hess", 60.0f, 66.0f, 152.0f, 0.0f, COL_INK);
    draw_text(assets->display_italic, "A chess bulletin for two players.", 74.0f, 230.0f, 30.0f, 0.0f, COL_INK_SOFT);

    DrawRectangle(LEFT_MARGIN, 298, RIGHT_MARGIN - LEFT_MARGIN, 2, COL_INK);
    DrawRectangle(LEFT_MARGIN, 304, RIGHT_MARGIN - LEFT_MARGIN, 1, COL_RULE);
    DrawRectangle(DIVIDER_X, DIVIDER_TOP, 1, DIVIDER_BOTTOM - DIVIDER_TOP, COL_RULE);
}

static void draw_board_motif(const UiAssets *assets)
{
    draw_text(assets->mono_medium, "FIG. 1 \xE2\x80\x94 THE TABLE, BEFORE ANYONE SITS DOWN.",
              (float)MOTIF_X, (float)CAPTION_Y, 11.5f, 0.8f, COL_INK_SOFT);

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int x = MOTIF_X + col * MOTIF_SQUARE;
            int y = MOTIF_Y + row * MOTIF_SQUARE;
            bool light = ((row + col) % 2) == 0;
            DrawRectangle(x, y, MOTIF_SQUARE, MOTIF_SQUARE, light ? COL_BOARD_LIGHT : COL_BOARD_DARK);
        }
    }
    DrawRectangleLinesEx((Rectangle){ (float)MOTIF_X, (float)MOTIF_Y, (float)MOTIF_SIZE, (float)MOTIF_SIZE },
                         1.5f, COL_INK);

    for (int col = 0; col < 8; ++col) {
        char file[2] = { (char)('a' + col), '\0' };
        float width = text_width(assets->mono_regular, file, 11.0f, 0.5f);
        float x = (float)(MOTIF_X + col * MOTIF_SQUARE) + (float)MOTIF_SQUARE * 0.5f - width * 0.5f;
        draw_text(assets->mono_regular, file, x, (float)(MOTIF_Y + MOTIF_SIZE + 6), 11.0f, 0.5f, COL_INK_SOFT);
    }
    for (int row = 0; row < 8; ++row) {
        char rank[2] = { (char)('8' - row), '\0' };
        float width = text_width(assets->mono_regular, rank, 11.0f, 0.5f);
        float x = (float)MOTIF_X - 10.0f - width;
        float y = (float)(MOTIF_Y + row * MOTIF_SQUARE) + (float)MOTIF_SQUARE * 0.5f - 6.0f;
        draw_text(assets->mono_regular, rank, x, y, 11.0f, 0.5f, COL_INK_SOFT);
    }
}

static void draw_menu_contents(const UiAssets *assets, const App *app)
{
    draw_text(assets->mono_semibold, "CONTENTS", (float)CONTENT_X, (float)CAPTION_Y, 12.5f, 2.2f, COL_INK);
    draw_text_right(assets->mono_regular, "FOUR WAYS TO SIT DOWN", (float)CONTENT_RIGHT, (float)CAPTION_Y,
                    11.5f, 1.2f, COL_INK_SOFT);
    DrawRectangle(CONTENT_X, 350, CONTENT_RIGHT - CONTENT_X, 1, COL_INK);

    for (int i = 0; i < APP_MENU_COUNT; ++i) {
        int top = MENU_TOP + i * MENU_ROW_HEIGHT;
        float mix = app->menu_mix[i];
        if (mix < 0.0f) mix = 0.0f;
        if (mix > 1.0f) mix = 1.0f;

        if (mix > 0.01f) {
            DrawRectangle(MENU_HIT_LEFT, top + 12, 4, MENU_ROW_HEIGHT - 26, Fade(COL_VERMILION, mix));
        }

        char number[8];
        (void)snprintf(number, sizeof(number), "%02d", i + 1);
        Color number_color = ColorLerp(COL_INK_SOFT, COL_VERMILION, mix);
        draw_text(assets->mono_medium, number, (float)CONTENT_X, (float)(top + 23), 12.5f, 1.0f, number_color);

        float title_x = (float)(CONTENT_X + 46) + mix * 10.0f;
        draw_text(assets->display, MENU_TITLES[i], title_x, (float)(top + 4), 40.0f, 0.0f, COL_INK);
        draw_text(assets->mono_regular, MENU_DESCRIPTIONS[i], title_x, (float)(top + 51), 13.5f, 0.0f, COL_INK_SOFT);

        int rule_y = top + MENU_ROW_HEIGHT - 1;
        DrawRectangle(CONTENT_X, rule_y, CONTENT_RIGHT - CONTENT_X, 1, COL_RULE);
        if (mix > 0.01f) {
            DrawRectangle(CONTENT_X, rule_y - 1, (int)(160.0f * mix), 2, COL_VERMILION);
        }
    }
}

static void draw_menu_footer(const UiAssets *assets, const App *app)
{
    if (app->notice[0] != '\0') {
        draw_text_fit(assets->mono_medium, app->notice, (float)CONTENT_X, (float)FOOTER_Y, 11.5f, 0.2f,
                      COL_VERMILION_DK, 516.0f);
        return;
    }
    draw_text(assets->mono_regular, "UP / DOWN  CHOOSE   \xC2\xB7   ENTER  OPEN   \xC2\xB7   ESC  QUIT",
              (float)CONTENT_X, (float)FOOTER_Y, 11.5f, 0.4f, COL_INK_SOFT);
}

static void draw_menu_screen(const UiAssets *assets, const App *app)
{
    DrawRectangle(LEFT_MARGIN, TOP_RULE_Y, RIGHT_MARGIN - LEFT_MARGIN, 1, COL_RULE);
    DrawRectangle(LEFT_MARGIN, BOTTOM_RULE_Y, RIGHT_MARGIN - LEFT_MARGIN, 1, COL_RULE);
    draw_menu_masthead(assets);
    draw_board_motif(assets);
    draw_menu_contents(assets, app);
    draw_menu_footer(assets, app);
}

/* ---- Lobby screens ----------------------------------------------------- */

static void draw_lobby_note(const UiAssets *assets, const char *headline, const char *const *lines, int line_count)
{
    DrawRectangle(LOBBY_COLUMN_RULE, 124, 1, 632, COL_RULE);
    draw_text(assets->mono_semibold, "A NOTE ON THE TABLE", (float)LOBBY_NOTE_X, 140.0f, 11.5f, 2.0f, COL_INK);
    DrawRectangle(LOBBY_NOTE_X, 166, 452, 1, COL_RULE);
    draw_text(assets->display_italic, headline, (float)(LOBBY_NOTE_X - 2), 188.0f, 34.0f, 0.0f, COL_INK);
    float y = 256.0f;
    for (int i = 0; i < line_count; ++i) {
        if (lines[i][0] != '\0') {
            draw_text(assets->mono_regular, lines[i], (float)LOBBY_NOTE_X, y, 13.5f, 0.1f, COL_INK_SOFT);
        }
        y += 25.0f;
    }
}

static void draw_host_lobby(const UiAssets *assets, const App *app, Vector2 mouse)
{
    OnlineState state = online_state(app->online);
    draw_sheet_header(assets, "HOST A GAME");

    draw_text(assets->mono_semibold, "HOST A GAME", (float)LOBBY_X, 126.0f, 12.5f, 2.2f, COL_INK);
    draw_text(assets->display, "Set the table.", 76.0f, 148.0f, 64.0f, 0.0f, COL_INK);
    draw_text(assets->mono_regular, "Open a room, share the code, and wait for your opponent.",
              (float)LOBBY_X, 230.0f, 13.5f, 0.0f, COL_INK_SOFT);
    DrawRectangle(LOBBY_X, 260, 600, 1, COL_RULE);

    draw_text(assets->mono_semibold, "YOUR SIDE", (float)LOBBY_X, 288.0f, 12.0f, 2.0f, COL_INK);
    for (int color = 0; color < 2; ++color) {
        Rectangle rect = host_color_rect(color);
        bool selected = app->host_choice == color;
        bool hovered = state == ONLINE_IDLE && CheckCollisionPointRec(mouse, rect);
        Color fill = selected ? COL_VERMILION_TINT : (hovered ? COL_PAPER_EDGE : COL_PAPER_LIGHT);

        DrawRectangleRec(rect, fill);
        DrawRectangleLinesEx(rect, selected ? 2.5f : 1.5f, selected ? COL_VERMILION : (hovered ? COL_INK : COL_RULE));

        const Texture2D *king = &assets->pieces[color][PIECE_KING];
        DrawTexturePro(*king, (Rectangle){ 0, 0, (float)king->width, (float)king->height },
                       (Rectangle){ rect.x + 14.0f, rect.y + 12.0f, 52.0f, 52.0f }, (Vector2){ 0, 0 }, 0.0f, WHITE);

        draw_text(assets->display, color == CHESS_WHITE ? "White" : "Black", rect.x + 80.0f, rect.y + 10.0f, 29.0f, 0.0f, COL_INK);
        draw_text(assets->mono_regular, color == CHESS_WHITE ? "You open the game." : "You answer White's move.",
                  rect.x + 80.0f, rect.y + 45.0f, 11.5f, 0.0f, COL_INK_SOFT);

        if (selected) {
            DrawRectangle((int)(rect.x + rect.width - 22.0f), (int)(rect.y + 15.0f), 8, 8, COL_VERMILION);
        }
    }

    draw_text(assets->mono_semibold, "ROOM CODE", (float)LOBBY_X, 432.0f, 12.0f, 2.0f, COL_INK);
    const char *code = online_room_code(app->online);
    for (int i = 0; i < APP_CODE_LEN; ++i) {
        Rectangle rect = {
            (float)HOST_CODE_X + (float)i * (float)HOST_CODE_STEP,
            (float)HOST_CODE_Y,
            (float)HOST_CODE_W,
            (float)HOST_CODE_H
        };
        bool has_code = state == ONLINE_HOST_WAITING && code[i] != '\0';
        Color fill = has_code ? COL_PAPER_LIGHT : COL_PAPER;
        Color border = has_code ? COL_INK : COL_RULE;
        DrawRectangleRec(rect, fill);
        DrawRectangleLinesEx(rect, has_code ? 1.8f : 1.2f, border);
        if (has_code) {
            char ch[2] = { code[i], '\0' };
            draw_text_centered(assets->mono_semibold, ch, rect.x + rect.width * 0.5f, rect.y + 18.0f, 44.0f, 0.0f, COL_INK);
        }
    }

    if (state == ONLINE_HOST_WAITING) {
        draw_text(assets->mono_medium, "Share this code. Waiting for your opponent to join...",
                  (float)LOBBY_X, 560.0f, 13.0f, 0.2f, COL_INK_SOFT);
    } else if (state == ONLINE_CONNECTING) {
        draw_text(assets->mono_medium, "Opening the room...", (float)LOBBY_X, 560.0f, 13.0f, 0.2f, COL_INK_SOFT);
    } else {
        draw_text(assets->display_italic, "A code appears here when you open the room.",
                  (float)LOBBY_X, 556.0f, 23.0f, 0.0f, COL_INK_SOFT);
    }

    draw_text(assets->mono_medium, "RELAY", (float)LOBBY_X, 620.0f, 11.5f, 1.8f, COL_INK_SOFT);
    char relay_line[APP_RELAY_HOST_CAP + APP_RELAY_PORT_CAP + 4];
    (void)snprintf(relay_line, sizeof(relay_line), "%s:%s", app->relay_host, app->relay_port);
    draw_text(assets->mono_medium, relay_line, (float)LOBBY_X + 72.0f, 618.0f, 13.0f, 0.4f, COL_INK);

    if (app->notice[0] != '\0') {
        draw_text_fit(assets->mono_medium, app->notice, (float)LOBBY_X, 652.0f, 13.0f, 0.2f, COL_VERMILION_DK, 620.0f);
    }

    UiButton buttons[4];
    int count = host_lobby_buttons(app, buttons, 4);
    for (int i = 0; i < count; ++i) draw_button(assets, &buttons[i], mouse);

    static const char *const note_lines[] = {
        "Every move your opponent sends is",
        "checked against the rules before",
        "the board moves.",
        "",
        "If either chair is pulled away,",
        "the table folds.",
    };
    draw_lobby_note(assets, "The host keeps the score.", note_lines, 6);
}

static void draw_join_lobby(const UiAssets *assets, const App *app, Vector2 mouse)
{
    OnlineState state = online_state(app->online);
    draw_sheet_header(assets, "JOIN A GAME");

    draw_text(assets->mono_semibold, "JOIN A GAME", (float)LOBBY_X, 126.0f, 12.5f, 2.2f, COL_INK);
    draw_text(assets->display, "Take the other chair.", 76.0f, 148.0f, 64.0f, 0.0f, COL_INK);
    draw_text(assets->mono_regular, "Type the six-character code your host sent you.",
              (float)LOBBY_X, 230.0f, 13.5f, 0.0f, COL_INK_SOFT);
    DrawRectangle(LOBBY_X, 260, 600, 1, COL_RULE);

    for (int i = 0; i < APP_CODE_LEN; ++i) {
        Rectangle rect = {
            (float)JOIN_BOX_X + (float)i * (float)JOIN_BOX_STEP,
            (float)JOIN_BOX_Y,
            (float)JOIN_BOX_W,
            (float)JOIN_BOX_H
        };
        bool filled = i < app->join_len;
        bool active = state == ONLINE_IDLE && i == app->join_len;
        Color border = active ? COL_VERMILION : (filled ? COL_INK : COL_RULE);
        DrawRectangleRec(rect, COL_PAPER_LIGHT);
        DrawRectangleLinesEx(rect, active ? 2.2f : 1.5f, border);
        if (filled) {
            char ch[2] = { app->join_code[i], '\0' };
            draw_text_centered(assets->display, ch, rect.x + rect.width * 0.5f, rect.y + 13.0f, 52.0f, 0.0f, COL_INK);
        } else if (active) {
            DrawRectangle((int)(rect.x + 24.0f), (int)(rect.y + rect.height - 14.0f), 14, 3, COL_VERMILION);
        }
    }

    if (app->notice[0] != '\0') {
        draw_text_fit(assets->mono_medium, app->notice, (float)LOBBY_X, 404.0f, 13.0f, 0.2f, COL_VERMILION_DK, 620.0f);
    } else if (state == ONLINE_CONNECTING) {
        draw_text(assets->mono_medium, "Knocking on the relay...", (float)LOBBY_X, 404.0f, 13.0f, 0.2f, COL_INK_SOFT);
    } else {
        draw_text(assets->mono_regular, "Letters and digits only. The code never uses I, O, 0, or 1.",
                  (float)LOBBY_X, 404.0f, 12.5f, 0.2f, COL_INK_SOFT);
    }

    draw_text(assets->mono_medium, "RELAY", (float)LOBBY_X, 456.0f, 11.5f, 1.8f, COL_INK_SOFT);
    char relay_line[APP_RELAY_HOST_CAP + APP_RELAY_PORT_CAP + 4];
    (void)snprintf(relay_line, sizeof(relay_line), "%s:%s", app->relay_host, app->relay_port);
    draw_text(assets->mono_medium, relay_line, (float)LOBBY_X + 72.0f, 454.0f, 13.0f, 0.4f, COL_INK);

    UiButton buttons[4];
    int count = join_lobby_buttons(app, buttons, 4);
    for (int i = 0; i < count; ++i) draw_button(assets, &buttons[i], mouse);

    static const char *const note_lines[] = {
        "White opens the game. Your host",
        "checks every move against the rules",
        "before it counts.",
        "",
        "If the relay or the other player",
        "drops away, the table folds.",
    };
    draw_lobby_note(assets, "Sit down; the host calls the moves.", note_lines, 6);
}

/* ---- Table screen ------------------------------------------------------ */

static void draw_piece(const UiAssets *assets, Piece piece, float x, float y, float size)
{
    if (piece == PIECE_EMPTY) return;
    const Texture2D *texture = &assets->pieces[PIECE_COLOR(piece)][PIECE_TYPE(piece)];
    DrawTexturePro(*texture, (Rectangle){ 0, 0, (float)texture->width, (float)texture->height },
                   (Rectangle){ x, y, size, size }, (Vector2){ 0, 0 }, 0.0f, WHITE);
}

static void draw_board(const UiAssets *assets, const App *app, Vector2 mouse)
{
    const Position *pos = app_table_position(app);
    ChessColor bottom = app_board_bottom_color(app);
    bool local_turn = pos != NULL && app_table_local_can_move(app);
    Square hover_square = SQUARE_NONE;
    bool hover_valid = !app->promotion.active && board_square_at(mouse.x, mouse.y, bottom, &hover_square);

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int x = BOARD_X + col * BOARD_SQUARE;
            int y = BOARD_Y + row * BOARD_SQUARE;
            bool light = ((row + col) % 2) == 0;
            DrawRectangle(x, y, BOARD_SQUARE, BOARD_SQUARE, light ? COL_BOARD_LIGHT : COL_BOARD_DARK);
        }
    }

    if (pos) {
        Square last_from = SQUARE_NONE;
        Square last_to = SQUARE_NONE;
        if (app_table_last_move(app, &last_from, &last_to)) {
            Color last_color = (Color){ 0xF2, 0xC2, 0x6B, 70 };
            Rectangle r1 = square_rect(last_from, bottom);
            Rectangle r2 = square_rect(last_to, bottom);
            DrawRectangleRec(r1, last_color);
            DrawRectangleRec(r2, last_color);
        }

        if (app_table_in_check(app)) {
            Square king = position_find_king(pos, pos->side_to_move);
            if (king != SQUARE_NONE) {
                Rectangle kr = square_rect(king, bottom);
                DrawRectangleRec(kr, (Color){ 0xC5, 0x48, 0x2F, 75 });
            }
        }

        if (app->has_selection && SQUARE_IS_VALID(app->selected)) {
            Rectangle sr = square_rect(app->selected, bottom);
            DrawRectangleRec(sr, (Color){ 0xC5, 0x48, 0x2F, 70 });
            Rectangle inset = { sr.x + 2.0f, sr.y + 2.0f, sr.width - 4.0f, sr.height - 4.0f };
            DrawRectangleLinesEx(inset, 3.0f, COL_VERMILION);
        }

        if (hover_valid && local_turn && hover_square != app->selected) {
            Rectangle hr = square_rect(hover_square, bottom);
            Rectangle inset = { hr.x + 2.0f, hr.y + 2.0f, hr.width - 4.0f, hr.height - 4.0f };
            DrawRectangleLinesEx(inset, 1.5f, (Color){ 0x1C, 0x1A, 0x16, 75 });
        }

        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                Square sq = square_from_display(row, col, bottom);
                Piece piece = pos->board[sq];
                if (piece == PIECE_EMPTY) continue;
                float x = (float)BOARD_X + (float)col * (float)BOARD_SQUARE + 2.0f;
                float y = (float)BOARD_Y + (float)row * (float)BOARD_SQUARE + 2.0f;
                draw_piece(assets, piece, x, y, (float)BOARD_SQUARE - 4.0f);
            }
        }

        if (app->has_selection && SQUARE_IS_VALID(app->selected) && local_turn) {
            Move legal[CHESS_MAX_MOVES];
            size_t count = app_table_legal_moves(app, legal, CHESS_MAX_MOVES);
            bool seen[128] = { false };
            Piece moving = pos->board[app->selected];
            for (size_t i = 0; i < count; ++i) {
                Move move = legal[i];
                if (move.from != app->selected || move.to >= 128 || seen[move.to]) continue;
                seen[move.to] = true;

                bool capture = pos->board[move.to] != PIECE_EMPTY ||
                               (PIECE_TYPE(moving) == PIECE_PAWN && move.to == pos->ep &&
                                SQUARE_FILE(move.to) != SQUARE_FILE(move.from));
                Rectangle tr = square_rect(move.to, bottom);
                Vector2 center = { tr.x + tr.width * 0.5f, tr.y + tr.height * 0.5f };
                if (capture) {
                    DrawRing(center, 29.0f, 35.0f, 0.0f, 360.0f, 44, COL_VERMILION);
                } else {
                    DrawCircleV(center, 8.0f, (Color){ 0x1C, 0x1A, 0x16, 95 });
                }
            }
        }
    }

    DrawRectangleLinesEx((Rectangle){ (float)BOARD_X, (float)BOARD_Y, (float)BOARD_SIZE, (float)BOARD_SIZE },
                         1.5f, COL_INK);

    for (int col = 0; col < 8; ++col) {
        int file_index = (bottom == CHESS_WHITE) ? col : 7 - col;
        char file[2] = { (char)('a' + file_index), '\0' };
        float width = text_width(assets->mono_regular, file, 11.5f, 0.5f);
        float x = (float)BOARD_X + ((float)col + 0.5f) * (float)BOARD_SQUARE - width * 0.5f;
        draw_text(assets->mono_regular, file, x, (float)(BOARD_Y + BOARD_SIZE + 7), 11.5f, 0.5f, COL_INK_SOFT);
    }
    for (int row = 0; row < 8; ++row) {
        int rank_index = (bottom == CHESS_WHITE) ? 7 - row : row;
        char rank[2] = { (char)('1' + rank_index), '\0' };
        float width = text_width(assets->mono_regular, rank, 11.5f, 0.5f);
        float x = (float)BOARD_X - 10.0f - width;
        float y = (float)BOARD_Y + ((float)row + 0.5f) * (float)BOARD_SQUARE - 6.0f;
        draw_text(assets->mono_regular, rank, x, y, 11.5f, 0.5f, COL_INK_SOFT);
    }
}

static const char *table_notice_text(const App *app, bool *is_error)
{
    *is_error = false;
    if (app->notice[0] != '\0') {
        *is_error = true;
        return app->notice;
    }
    if (!app_table_is_online(app)) return "";

    const OnlineSession *session = app->online;
    const char *message = online_message(session);
    if (message[0] != '\0') {
        *is_error = true;
        return message;
    }
    if (online_awaiting_snapshot(session) && !online_move_pending(session)) return "Waiting for the host...";
    if (online_move_pending(session)) return "Move sent. Waiting for the host to confirm...";
    if (app_table_result(app) == GAME_RESULT_NONE && !app_table_local_can_move(app)) return "Waiting for your opponent...";
    return "";
}

static void draw_table_panel(const UiAssets *assets, const App *app, Vector2 mouse)
{
    const bool online = app_table_is_online(app);
    const Position *pos = app_table_position(app);
    const size_t ply = app_table_ply(app);
    const GameResult result = app_table_result(app);
    const ChessColor local = app_table_local_color(app);

    draw_text(assets->mono_semibold, "THE GAME", (float)PANEL_X, 112.0f, 12.5f, 2.2f, COL_INK);
    char ply_text[32];
    if (pos) (void)snprintf(ply_text, sizeof(ply_text), "PLY %zu", ply);
    else (void)snprintf(ply_text, sizeof(ply_text), "PLY -");
    draw_text_right(assets->mono_regular, ply_text, (float)PANEL_RIGHT, 112.0f, 11.5f, 1.2f, COL_INK_SOFT);

    const char *headline = "Waiting for the host...";
    if (pos) {
        if (result == GAME_RESULT_WHITE_WINS) headline = "White wins.";
        else if (result == GAME_RESULT_BLACK_WINS) headline = "Black wins.";
        else if (result == GAME_RESULT_DRAW) headline = "A draw.";
        else if (app_table_in_check(app)) headline = pos->side_to_move == CHESS_WHITE ? "White is in check." : "Black is in check.";
        else headline = pos->side_to_move == CHESS_WHITE ? "White to move." : "Black to move.";
    }
    draw_text_fit(assets->display, headline, (float)PANEL_X, 136.0f, 36.0f, 0.0f, COL_INK, 480.0f);

    char subline[160];
    if (!online) {
        (void)snprintf(subline, sizeof(subline), "LOCAL TABLE  \xC2\xB7  YOU PLAY BOTH SIDES");
    } else {
        const char *role = online_is_host(app->online) ? "HOST" : "GUEST";
        (void)snprintf(subline, sizeof(subline), "%s  \xC2\xB7  YOU ARE %s  \xC2\xB7  ROOM %s",
                       role, local == CHESS_WHITE ? "WHITE" : "BLACK", online_room_code(app->online));
    }
    draw_text_fit(assets->mono_medium, subline, (float)PANEL_X, 186.0f, 12.0f, 0.8f, COL_INK_SOFT, 480.0f);

    DrawRectangle(PANEL_X, 210, PANEL_RIGHT - PANEL_X, 1, COL_RULE);

    draw_text(assets->mono_semibold, "MOVE SHEET", (float)PANEL_X, 222.0f, 12.5f, 2.2f, COL_INK);

    size_t count = app_table_san_count(app);
    size_t first = app_table_san_first_ply(app);
    if (count == 0) {
        draw_text(assets->display_italic, "No moves yet.", (float)PANEL_X, 250.0f, 24.0f, 0.0f, COL_INK_SOFT);
    } else {
        size_t last_ply = first + count - 1;
        size_t last_move_no = (last_ply + 1) / 2;
        size_t first_move_no = last_move_no > 10 ? last_move_no - 9 : 1;
        float row_y = 252.0f;

        for (size_t move_no = first_move_no; move_no <= last_move_no; ++move_no) {
            char number[24];
            (void)snprintf(number, sizeof(number), "%zu.", move_no);
            draw_text_right(assets->mono_regular, number, (float)PANEL_X + 36.0f, row_y + 7.0f, 12.0f, 0.2f, COL_INK_SOFT);

            for (int side = 0; side < 2; ++side) {
                size_t wanted = move_no * 2 - 1 + (size_t)side;
                if (wanted < first || wanted >= first + count) continue;
                char san[32];
                if (!app_table_san_at(app, wanted - first, san, sizeof(san))) continue;
                bool latest = wanted == last_ply;
                draw_text(assets->display, san,
                          (float)PANEL_X + 48.0f + (float)side * 132.0f, row_y,
                          23.0f, 0.0f, latest ? COL_VERMILION_DK : COL_INK);
            }
            row_y += 25.0f;
        }
    }

    DrawRectangle(PANEL_X, 510, PANEL_RIGHT - PANEL_X, 1, COL_RULE);

    UiButton buttons[8];
    int button_count = 0;
    table_button_action(app, buttons, 8, &button_count);
    for (int i = 0; i < button_count; ++i) draw_button(assets, &buttons[i], mouse);

    bool is_error = false;
    const char *note = table_notice_text(app, &is_error);
    if (note[0] != '\0') {
        draw_text_fit(assets->mono_medium, note, (float)PANEL_X, 686.0f, 12.5f, 0.2f,
                      is_error ? COL_VERMILION_DK : COL_INK_SOFT, 480.0f);
    }
}

static void draw_promotion_modal(const UiAssets *assets, const App *app, Vector2 mouse)
{
    if (!app->promotion.active) return;

    DrawRectangle(BOARD_X, BOARD_Y, BOARD_SIZE, BOARD_SIZE, Fade(COL_PAPER, 0.50f));

    Rectangle panel = promotion_panel_rect();
    DrawRectangle((int)panel.x + 5, (int)panel.y + 5, (int)panel.width, (int)panel.height, COL_PAPER_EDGE);
    DrawRectangleRec(panel, COL_PAPER);
    DrawRectangleLinesEx(panel, 2.0f, COL_INK);

    draw_text(assets->mono_semibold, "PROMOTE TO", panel.x + 20.0f, panel.y + 16.0f, 11.5f, 2.0f, COL_INK);
    draw_text_right(assets->mono_regular, "ESC CANCELS", panel.x + panel.width - 20.0f, panel.y + 16.0f,
                    10.5f, 1.2f, COL_INK_SOFT);

    ChessColor color = CHESS_WHITE;
    const Position *pos = app_table_position(app);
    if (pos && SQUARE_IS_VALID(app->promotion.from)) {
        Piece pawn = pos->board[app->promotion.from];
        if (pawn != PIECE_EMPTY) color = PIECE_COLOR(pawn);
    }

    for (int i = 0; i < 4; ++i) {
        Rectangle rect = promotion_option_rect(i);
        bool hovered = CheckCollisionPointRec(mouse, rect);
        DrawRectangleRec(rect, hovered ? COL_VERMILION_TINT : COL_PAPER_LIGHT);
        DrawRectangleLinesEx(rect, hovered ? 2.5f : 1.5f, hovered ? COL_VERMILION : COL_INK);
        draw_piece(assets, PIECE_MAKE(color, PROMO_ORDER[i]), rect.x + 4.0f, rect.y + 4.0f, rect.width - 8.0f);
    }
}

static void draw_table_failure(const UiAssets *assets, const App *app, Vector2 mouse)
{
    if (!app_table_online_failed(app)) return;

    DrawRectangle(0, 0, UI_WIDTH, UI_HEIGHT, Fade(COL_PAPER, 0.88f));

    Rectangle panel = { (float)FAILED_X, (float)FAILED_Y, (float)FAILED_W, (float)FAILED_H };
    DrawRectangle((int)panel.x + 6, (int)panel.y + 6, (int)panel.width, (int)panel.height, COL_PAPER_EDGE);
    DrawRectangleRec(panel, COL_PAPER);
    DrawRectangleLinesEx(panel, 2.0f, COL_INK);

    draw_text_centered(assets->mono_semibold, "THE TABLE IS CLOSED", (float)UI_WIDTH * 0.5f, panel.y + 24.0f,
                       11.5f, 2.2f, COL_INK);

    const char *message = online_message(app->online);
    if (message[0] == '\0') message = "The connection was lost.";
    draw_text_fit_centered(assets->display, message, (float)UI_WIDTH * 0.5f, panel.y + 58.0f, 34.0f, 0.0f,
                           COL_INK, panel.width - 56.0f);
    draw_text_centered(assets->display_italic, "The game could not continue.", (float)UI_WIDTH * 0.5f,
                       panel.y + 108.0f, 22.0f, 0.0f, COL_INK_SOFT);

    UiButton button = { failed_button_rect(), "RETURN TO MENU", UI_ACTION_TABLE_RETURN_MENU, 0, true, false };
    draw_button(assets, &button, mouse);
}

static void draw_table_screen(const UiAssets *assets, const App *app, Vector2 mouse)
{
    if (!app_table_is_online(app)) {
        draw_sheet_header(assets, "LOCAL TABLE");
    } else {
        char header[64];
        (void)snprintf(header, sizeof(header), "ONLINE  \xC2\xB7  %s  \xC2\xB7  YOU ARE %s",
                       online_is_host(app->online) ? "HOST" : "GUEST",
                       app_table_local_color(app) == CHESS_WHITE ? "WHITE" : "BLACK");
        draw_sheet_header(assets, header);
    }

    draw_board(assets, app, mouse);
    draw_table_panel(assets, app, mouse);
    draw_promotion_modal(assets, app, mouse);
    draw_table_failure(assets, app, mouse);
}

/* ---- Public API -------------------------------------------------------- */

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

UiInput ui_poll_input(void)
{
    Vector2 mouse = GetMousePosition();
    UiInput input = {0};
    input.mouse_x = mouse.x;
    input.mouse_y = mouse.y;
    input.mouse_clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    input.key_up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    input.key_down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    input.key_confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    input.key_back = IsKeyPressed(KEY_ESCAPE);
    input.key_backspace = IsKeyPressed(KEY_BACKSPACE);

    int codepoint = 0;
    while ((codepoint = GetCharPressed()) > 0 && input.typed_count < (int)sizeof(input.typed)) {
        if (codepoint >= 32 && codepoint <= 126) {
            input.typed[input.typed_count++] = (char)codepoint;
        }
    }
    return input;
}

void ui_draw(Ui *ui, const App *app)
{
    const UiAssets *assets = &ui->assets;
    uint32_t seed = 0xC0FFEEu;
    Vector2 mouse = GetMousePosition();

    UiAction hover = ui_hit_test(mouse.x, mouse.y, app);
    SetMouseCursor(hover.type != UI_ACTION_NONE ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);

    draw_paper(&seed);

    switch (app->screen) {
    case APP_SCREEN_MENU:
        draw_menu_screen(assets, app);
        break;
    case APP_SCREEN_HOST_LOBBY:
        draw_host_lobby(assets, app, mouse);
        break;
    case APP_SCREEN_JOIN_LOBBY:
        draw_join_lobby(assets, app, mouse);
        break;
    case APP_SCREEN_TABLE:
        draw_table_screen(assets, app, mouse);
        break;
    }
}
