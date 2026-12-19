#include "theme.h"

#include <string.h>

#define HEX6(v) \
    { (unsigned char)(((v) >> 16) & 0xff), (unsigned char)(((v) >> 8) & 0xff), \
      (unsigned char)((v) & 0xff), 255 }
#define HEX8(v) \
    { (unsigned char)(((v) >> 24) & 0xff), (unsigned char)(((v) >> 16) & 0xff), \
      (unsigned char)(((v) >> 8) & 0xff), (unsigned char)((v) & 0xff) }

UiPalette ui_palette(UiThemeId theme)
{
    if (theme == UI_THEME_LIGHT) {
        UiPalette p = {
            .bg = HEX6(0xf0efec),
            .panel = HEX6(0xffffff),
            .raised = HEX6(0xe9e7e2),
            .hover = HEX6(0xe2e0da),
            .border = HEX8(0x1816131a),
            .border_strong = HEX8(0x18161333),
            .text = HEX6(0x24221f),
            .muted = HEX6(0x5f5c56),
            .selection = HEX6(0x3a3732),
            .green = HEX6(0x456f1c),
            .green_hover = HEX6(0x3b6117),
            .green_active = HEX6(0x345613),
            .lime = HEX6(0x5d881f),
            .danger = HEX6(0xa63838),
            .danger_hover = HEX6(0x933030),
            .danger_text = HEX6(0x8f2929),
            .low_bg = HEX6(0x8b1f1f),
            .low_border = HEX6(0xb84949),
            .low_text = HEX6(0xf6dddd),
            .move_current = HEX6(0xe4e9ef),
            .focus = HEX6(0x1f5fbf),
            .annot = HEX6(0x3f8f2c),
            .scrim = HEX8(0x080807a3),
            .shadow = HEX8(0x00000059),
            .white = HEX6(0xffffff),
            .toast_bg = HEX6(0x1c1b18),
            .toast_fg = HEX6(0xf0ede8),
            .check_red = HEX8(0xf05454fa),
            .selection_square = HEX8(0x426eaaD6),
            .drag_hover = HEX8(0xffffff5c),
        };
        return p;
    }

    UiPalette p = {
        .bg = HEX6(0x161512),
        .panel = HEX6(0x262421),
        .raised = HEX6(0x302e2b),
        .hover = HEX6(0x34322f),
        .border = HEX8(0xffffff12),
        .border_strong = HEX8(0xffffff21),
        .text = HEX6(0xe9e7e3),
        .muted = HEX6(0xa6a39d),
        .selection = HEX6(0xd6d2ca),
        .green = HEX6(0x4f7f1f),
        .green_hover = HEX6(0x528320),
        .green_active = HEX6(0x47731b),
        .lime = HEX6(0x9bbd4d),
        .danger = HEX6(0xa63838),
        .danger_hover = HEX6(0xb24343),
        .danger_text = HEX6(0xf0a3a3),
        .low_bg = HEX6(0x7f1d1d),
        .low_border = HEX6(0xd36b6b),
        .low_text = HEX6(0xf4dada),
        .move_current = HEX6(0x303b48),
        .focus = HEX6(0x8fb7ef),
        .annot = HEX6(0x63b84a),
        .scrim = HEX8(0x080807a3),
        .shadow = HEX8(0x00000066),
        .white = HEX6(0xffffff),
        .toast_bg = HEX6(0xf0ede8),
        .toast_fg = HEX6(0x1c1b18),
        .check_red = HEX8(0xf05454fa),
        .selection_square = HEX8(0x426eaaD6),
        .drag_hover = HEX8(0xffffff5c),
    };
    return p;
}

const char *ui_theme_id(UiThemeId theme)
{
    return theme == UI_THEME_LIGHT ? "light" : "dark";
}

bool ui_theme_from_id(const char *id, UiThemeId *out)
{
    if (!id || !out) return false;
    if (strcmp(id, "dark") == 0) {
        *out = UI_THEME_DARK;
        return true;
    }
    if (strcmp(id, "light") == 0) {
        *out = UI_THEME_LIGHT;
        return true;
    }
    return false;
}

static const BoardTheme BOARD_THEMES[] = {
    { "brown", "Brown", HEX6(0xf0d9b5), HEX6(0xb58863), HEX8(0x9bc7006b), HEX8(0x382612b8), HEX8(0xffffffdb) },
    { "green", "Green", HEX6(0xeeeed2), HEX6(0x769656), HEX8(0xffeb3b75), HEX8(0x2e3a1ab3), HEX8(0xffffffdb) },
    { "blue", "Blue", HEX6(0xdee3e6), HEX6(0x8ca2ad), HEX8(0x9bc70066), HEX8(0x18242ead), HEX8(0x121e28b8) },
    { "purple", "Purple", HEX6(0xe8e0ef), HEX6(0x916fb0), HEX8(0xb4d25f70), HEX8(0x2c1a3cad), HEX8(0xffffffdb) },
    { "grey", "Grey", HEX6(0xe7e7e7), HEX6(0x9a9a9a), HEX8(0xaacc4675), HEX8(0x222222ad), HEX8(0x141414ad) },
    { "paper", "Paper", HEX6(0xf2efe8), HEX6(0xc7bfb1), HEX8(0xa0c45080), HEX8(0x322c22ad), HEX8(0x28221ab3) },
    { "wood", "Wood", HEX6(0xe2c08d), HEX6(0x9a6838), HEX8(0xaacd5075), HEX8(0x3a240eb8), HEX8(0xfff6e4e0) },
    { "olive", "Olive", HEX6(0xe8e5c8), HEX6(0x85874e), HEX8(0xc8dc5f73), HEX8(0x2e2c12b3), HEX8(0xffffebdb) },
    { "rose", "Rose", HEX6(0xf1dfe4), HEX6(0xb37b8e), HEX8(0xbed75f75), HEX8(0x46222ead), HEX8(0xffffffdb) },
    { "slate", "Slate", HEX6(0xdfe4ea), HEX6(0x68788b), HEX8(0x9bc7006b), HEX8(0x1c2632ad), HEX8(0xffffffe0) },
    { "sand", "Sand", HEX6(0xf3e3c3), HEX6(0xbd9460), HEX8(0x8cb84b75), HEX8(0x3e2a12b8), HEX8(0xfffaecE0) },
    { "night", "Night", HEX6(0xaeb7c4), HEX6(0x4f5d6e), HEX8(0x9bc7006b), HEX8(0x161c24b8), HEX8(0xf0f4fae0) },
    { "aqua", "Aqua", HEX6(0xd9ecec), HEX6(0x6f9fa3), HEX8(0xaacd5075), HEX8(0x122a2eb3), HEX8(0x0c2226bd) },
    { "coral", "Coral", HEX6(0xf4e1dc), HEX6(0xc47a6b), HEX8(0xb4d25575), HEX8(0x421e18b3), HEX8(0xfffaf6e6) },
    { "ink", "Ink", HEX6(0xcfd3d8), HEX6(0x555b63), HEX8(0x9bc7006b), HEX8(0x181a1eb8), HEX8(0xffffffdb) },
    { "moss", "Moss", HEX6(0xe3ead5), HEX6(0x7a9163), HEX8(0xb4cd5a75), HEX8(0x222e18b3), HEX8(0xfffff0db) },
    { "lavender", "Lavender", HEX6(0xe8e2f2), HEX6(0x8780ae), HEX8(0xbed25f75), HEX8(0x261e40ad), HEX8(0xffffffdb) },
    { "wine", "Wine", HEX6(0xefdcdc), HEX6(0x98595d), HEX8(0xc3d25f75), HEX8(0x3a161aB3), HEX8(0xfff0f0e0) },
};

int board_theme_count(void)
{
    return (int)(sizeof(BOARD_THEMES) / sizeof(BOARD_THEMES[0]));
}

const BoardTheme *board_theme_at(int index)
{
    if (index < 0 || index >= board_theme_count()) return NULL;
    return &BOARD_THEMES[index];
}

int board_theme_index(const char *id)
{
    if (!id) return -1;
    for (int i = 0; i < board_theme_count(); ++i) {
        if (strcmp(BOARD_THEMES[i].id, id) == 0) return i;
    }
    return -1;
}

const char *ui_piece_set_id(UiPieceSet set)
{
    return set == UI_PIECES_CLASSIC ? "classic" : "papercut";
}

bool ui_piece_set_from_id(const char *id, UiPieceSet *out)
{
    if (!id || !out) return false;
    if (strcmp(id, "papercut") == 0) {
        *out = UI_PIECES_PAPERCUT;
        return true;
    }
    if (strcmp(id, "classic") == 0) {
        *out = UI_PIECES_CLASSIC;
        return true;
    }
    return false;
}
