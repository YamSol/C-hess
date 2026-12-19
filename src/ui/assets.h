#ifndef UI_ASSETS_H
#define UI_ASSETS_H

#include <stdbool.h>
#include "raylib.h"

typedef struct {
    Font display;
    Font display_italic;
    Font mono_regular;
    Font mono_medium;
    Font mono_semibold;
    /* Indexed by [ChessColor (0 white, 1 black)][PieceType] (1..6). */
    Texture2D pieces[2][7];
} UiAssets;

/* Loads every UI asset relative to the running executable. */
bool ui_assets_load(UiAssets *assets);
void ui_assets_unload(UiAssets *assets);

#endif /* UI_ASSETS_H */
