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
} UiAssets;

/* Loads every UI asset relative to the running executable. */
bool ui_assets_load(UiAssets *assets);
void ui_assets_unload(UiAssets *assets);

#endif /* UI_ASSETS_H */
