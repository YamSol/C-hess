#include "ui.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "assets.h"
#include "raylib.h"
#include "theme.h"

#define TOP_RULE_Y        30
#define BOTTOM_RULE_Y     768
#define LEFT_MARGIN       64
#define TEXT_MARGIN       76
#define RIGHT_MARGIN      1216

#define BOARD_X           76
#define BOARD_Y           352
#define BOARD_SQUARE      48
#define BOARD_SIZE        (BOARD_SQUARE * 8)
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

struct Ui {
    UiAssets assets;
};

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

static int menu_row_top(int index)
{
    return MENU_TOP + index * MENU_ROW_HEIGHT;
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

static void draw_masthead(const UiAssets *assets)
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
              (float)BOARD_X, (float)CAPTION_Y, 11.5f, 0.8f, COL_INK_SOFT);

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int x = BOARD_X + col * BOARD_SQUARE;
            int y = BOARD_Y + row * BOARD_SQUARE;
            bool light = ((row + col) % 2) == 0;
            DrawRectangle(x, y, BOARD_SQUARE, BOARD_SQUARE, light ? COL_BOARD_LIGHT : COL_BOARD_DARK);
        }
    }
    DrawRectangleLinesEx((Rectangle){ (float)BOARD_X, (float)BOARD_Y, (float)BOARD_SIZE, (float)BOARD_SIZE },
                         1.5f, COL_INK);

    for (int col = 0; col < 8; ++col) {
        char file[2] = { (char)('a' + col), '\0' };
        float width = text_width(assets->mono_regular, file, 11.0f, 0.5f);
        float x = (float)(BOARD_X + col * BOARD_SQUARE) + (float)BOARD_SQUARE * 0.5f - width * 0.5f;
        draw_text(assets->mono_regular, file, x, (float)(BOARD_Y + BOARD_SIZE + 6), 11.0f, 0.5f, COL_INK_SOFT);
    }
    for (int row = 0; row < 8; ++row) {
        char rank[2] = { (char)('8' - row), '\0' };
        float width = text_width(assets->mono_regular, rank, 11.0f, 0.5f);
        float x = (float)BOARD_X - 10.0f - width;
        float y = (float)(BOARD_Y + row * BOARD_SQUARE) + (float)BOARD_SQUARE * 0.5f - 6.0f;
        draw_text(assets->mono_regular, rank, x, y, 11.0f, 0.5f, COL_INK_SOFT);
    }
}

static void draw_menu(const UiAssets *assets, const App *app)
{
    draw_text(assets->mono_semibold, "CONTENTS", (float)CONTENT_X, (float)CAPTION_Y, 12.5f, 2.2f, COL_INK);
    draw_text_right(assets->mono_regular, "FOUR WAYS TO SIT DOWN", (float)CONTENT_RIGHT, (float)CAPTION_Y,
                    11.5f, 1.2f, COL_INK_SOFT);
    DrawRectangle(CONTENT_X, 350, CONTENT_RIGHT - CONTENT_X, 1, COL_INK);

    for (int i = 0; i < APP_MENU_COUNT; ++i) {
        int top = menu_row_top(i);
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

static void draw_footer(const UiAssets *assets, const App *app)
{
    if (app->notice_remaining > 0.0f && app->notice[0] != '\0') {
        float alpha = app->notice_remaining / 0.35f;
        if (alpha > 1.0f) alpha = 1.0f;
        if (alpha < 0.0f) alpha = 0.0f;
        draw_text(assets->mono_medium, app->notice, (float)CONTENT_X, (float)FOOTER_Y, 11.5f, 0.2f,
                  Fade(COL_VERMILION_DK, alpha));
        return;
    }

    draw_text(assets->mono_regular, "UP / DOWN  CHOOSE   \xC2\xB7   ENTER  OPEN   \xC2\xB7   ESC  QUIT",
              (float)CONTENT_X, (float)FOOTER_Y, 11.5f, 0.4f, COL_INK_SOFT);
}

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
    input.key_confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
    input.key_back = IsKeyPressed(KEY_ESCAPE);
    return input;
}

int ui_menu_hit_test(float x, float y)
{
    if (x < (float)MENU_HIT_LEFT || x > (float)CONTENT_RIGHT) return -1;
    for (int i = 0; i < APP_MENU_COUNT; ++i) {
        float top = (float)menu_row_top(i);
        if (y >= top && y < top + (float)MENU_ROW_HEIGHT) return i;
    }
    return -1;
}

void ui_draw(Ui *ui, const App *app)
{
    const UiAssets *assets = &ui->assets;
    uint32_t seed = 0xC0FFEEu;

    Vector2 mouse = GetMousePosition();
    int hovered = ui_menu_hit_test(mouse.x, mouse.y);
    SetMouseCursor(hovered >= 0 ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);

    draw_paper(&seed);

    DrawRectangle(LEFT_MARGIN, TOP_RULE_Y, RIGHT_MARGIN - LEFT_MARGIN, 1, COL_RULE);
    DrawRectangle(LEFT_MARGIN, BOTTOM_RULE_Y, RIGHT_MARGIN - LEFT_MARGIN, 1, COL_RULE);

    draw_masthead(assets);
    draw_board_motif(assets);
    draw_menu(assets, app);
    draw_footer(assets, app);
}
