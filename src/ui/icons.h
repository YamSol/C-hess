#ifndef UI_ICONS_H
#define UI_ICONS_H

#include "raylib.h"

typedef enum {
    UI_ICON_CHAT = 0,
    UI_ICON_GEAR,
    UI_ICON_CHEVRON_LEFT,
    UI_ICON_CLOSE,
    UI_ICON_CHECK,
    UI_ICON_COPY,
    UI_ICON_FLIP,
    UI_ICON_NAV_FIRST,
    UI_ICON_NAV_PREV,
    UI_ICON_NAV_NEXT,
    UI_ICON_NAV_LAST,
    UI_ICON_TAKEBACK,
    UI_ICON_FLAG,
    UI_ICON_SEND,
    UI_ICON_EDIT,
    UI_ICON_HALF,
    UI_ICON_COUNT
} UiIcon;

/* Draws a vector glyph centered at (cx, cy) inside a size x size box. */
void ui_icon_draw(UiIcon icon, float cx, float cy, float size, Color color);

#endif /* UI_ICONS_H */
