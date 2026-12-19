#ifndef UI_ASSETS_H
#define UI_ASSETS_H

#include <stdbool.h>

#include "raylib.h"
#include "theme.h"

typedef struct {
    Font sans_regular;
    Font sans_medium;
    Font sans_semibold;
    Font mono_regular;
    Font mono_medium;
    Font mono_semibold;
    /* [piece set][ChessColor (0 white, 1 black)][PieceType (1..6)]. */
    Texture2D pieces[2][2][7];
    Sound sounds[UI_SOUND_COUNT];
    bool audio_ready;
} UiAssets;

/* Loads every UI asset relative to the running executable. */
bool ui_assets_load(UiAssets *assets);
void ui_assets_unload(UiAssets *assets);
void ui_sound_play(const UiAssets *assets, UiSoundId id, bool enabled);

#endif /* UI_ASSETS_H */
