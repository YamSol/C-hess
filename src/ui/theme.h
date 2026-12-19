#ifndef UI_THEME_H
#define UI_THEME_H

#include <stdbool.h>

#include "raylib.h"

/* Fixed 1280x800 desktop stage (DESIGN_SPEC.md section 4). */
#define UI_WIN_W 1280
#define UI_WIN_H 800
#define UI_TOP_BAR_H 52

#define UI_BOARD_X 192
#define UI_BOARD_Y 146
#define UI_BOARD_SIZE 560
#define UI_SQUARE_SIZE 70

#define UI_RAIL_X 776
#define UI_RAIL_Y 146
#define UI_RAIL_W 312
#define UI_RAIL_H 560

#define UI_HOME_X 460
#define UI_HOME_W 360

#define UI_SETTINGS_X 960
#define UI_SETTINGS_Y 52
#define UI_SETTINGS_W 320
#define UI_SETTINGS_H 748

#define UI_CHAT_X 956
#define UI_CHAT_Y 60
#define UI_CHAT_W 300
#define UI_CHAT_H 360

#define UI_MODAL_W 400

typedef enum {
    UI_THEME_DARK = 0,
    UI_THEME_LIGHT = 1
} UiThemeId;

typedef enum {
    UI_PIECES_PAPERCUT = 0,
    UI_PIECES_CLASSIC = 1
} UiPieceSet;

typedef enum {
    UI_SOUND_MOVE = 0,
    UI_SOUND_CAPTURE,
    UI_SOUND_CHECK,
    UI_SOUND_END,
    UI_SOUND_NOTIFY,
    UI_SOUND_COUNT
} UiSoundId;

typedef struct {
    Color bg;
    Color panel;
    Color raised;
    Color hover;
    Color border;
    Color border_strong;
    Color text;
    Color muted;
    Color selection;
    Color green;
    Color green_hover;
    Color green_active;
    Color lime;
    Color danger;
    Color danger_hover;
    Color danger_text;
    Color low_bg;
    Color low_border;
    Color low_text;
    Color move_current;
    Color focus;
    Color annot;
    Color scrim;
    Color shadow;
    Color white;
    Color toast_bg;
    Color toast_fg;
    Color check_red;
    Color selection_square;
    Color drag_hover;
} UiPalette;

typedef struct {
    const char *id;
    const char *name;
    Color light;
    Color dark;
    Color last;
    Color coord_light;
    Color coord_dark;
} BoardTheme;

UiPalette ui_palette(UiThemeId theme);
const char *ui_theme_id(UiThemeId theme);
bool ui_theme_from_id(const char *id, UiThemeId *out);

int board_theme_count(void);
const BoardTheme *board_theme_at(int index);
int board_theme_index(const char *id);

const char *ui_piece_set_id(UiPieceSet set);
bool ui_piece_set_from_id(const char *id, UiPieceSet *out);

#endif /* UI_THEME_H */
