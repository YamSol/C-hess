#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ASSET_PATH_CAP 1024
#define GLYPH_ATLAS_SIZE 96

static bool make_font_path(char *buffer, size_t cap, const char *relative)
{
    const char *base = GetApplicationDirectory();
    size_t base_len = base ? strlen(base) : 0;
    bool needs_separator = base_len > 0 && base[base_len - 1] != '/' && base[base_len - 1] != '\\';
    int written = snprintf(buffer, cap, "%s%s%s", base ? base : "", needs_separator ? "/" : "", relative);
    if (written < 0 || (size_t)written >= cap) {
        TraceLog(LOG_ERROR, "ASSET: path too long for %s", relative);
        return false;
    }
    return true;
}

static int *make_codepoints(int *out_count)
{
    enum { FIRST = 32, LAST = 126, EXTRA_COUNT = 6 };
    static const int extras[EXTRA_COUNT] = {
        0x00B7, /* middle dot */
        0x2013, /* en dash */
        0x2014, /* em dash */
        0x2019, /* right single quote */
        0x201C, /* left double quote */
        0x201D, /* right double quote */
    };

    int count = (LAST - FIRST + 1) + EXTRA_COUNT;
    int *codepoints = (int *)malloc((size_t)count * sizeof(int));
    if (!codepoints) return NULL;

    int at = 0;
    for (int cp = FIRST; cp <= LAST; ++cp) codepoints[at++] = cp;
    for (int i = 0; i < EXTRA_COUNT; ++i) codepoints[at++] = extras[i];

    *out_count = count;
    return codepoints;
}

static bool load_font(Font *font, const char *relative, int *codepoints, int codepoint_count)
{
    char path[ASSET_PATH_CAP];
    if (!make_font_path(path, sizeof(path), relative)) return false;
    if (!FileExists(path)) {
        TraceLog(LOG_ERROR, "ASSET: missing font %s", path);
        return false;
    }

    *font = LoadFontEx(path, GLYPH_ATLAS_SIZE, codepoints, codepoint_count);
    if (!IsFontValid(*font)) {
        TraceLog(LOG_ERROR, "ASSET: could not load font %s", path);
        return false;
    }
    SetTextureFilter(font->texture, TEXTURE_FILTER_BILINEAR);
    return true;
}

static bool load_texture(Texture2D *texture, const char *relative)
{
    char path[ASSET_PATH_CAP];
    if (!make_font_path(path, sizeof(path), relative)) return false;
    if (!FileExists(path)) {
        TraceLog(LOG_ERROR, "ASSET: missing texture %s", path);
        return false;
    }
    *texture = LoadTexture(path);
    if (!IsTextureValid(*texture)) {
        TraceLog(LOG_ERROR, "ASSET: could not load texture %s", path);
        return false;
    }
    SetTextureFilter(*texture, TEXTURE_FILTER_BILINEAR);
    return true;
}

bool ui_assets_load(UiAssets *assets)
{
    memset(assets, 0, sizeof(*assets));

    int codepoint_count = 0;
    int *codepoints = make_codepoints(&codepoint_count);
    if (!codepoints) {
        TraceLog(LOG_ERROR, "ASSET: out of memory building the glyph list");
        return false;
    }

    bool ok = load_font(&assets->display, "assets/fonts/DMSerifDisplay-Regular.ttf", codepoints, codepoint_count)
           && load_font(&assets->display_italic, "assets/fonts/DMSerifDisplay-Italic.ttf", codepoints, codepoint_count)
           && load_font(&assets->mono_regular, "assets/fonts/IBMPlexMono-Regular.ttf", codepoints, codepoint_count)
           && load_font(&assets->mono_medium, "assets/fonts/IBMPlexMono-Medium.ttf", codepoints, codepoint_count)
           && load_font(&assets->mono_semibold, "assets/fonts/IBMPlexMono-SemiBold.ttf", codepoints, codepoint_count);

    free(codepoints);

    static const char *const piece_files[2][7] = {
        { NULL, "assets/pieces/wP.png", "assets/pieces/wN.png", "assets/pieces/wB.png",
          "assets/pieces/wR.png", "assets/pieces/wQ.png", "assets/pieces/wK.png" },
        { NULL, "assets/pieces/bP.png", "assets/pieces/bN.png", "assets/pieces/bB.png",
          "assets/pieces/bR.png", "assets/pieces/bQ.png", "assets/pieces/bK.png" },
    };
    for (int color = 0; ok && color < 2; ++color) {
        for (int type = 1; ok && type <= 6; ++type) {
            ok = load_texture(&assets->pieces[color][type], piece_files[color][type]);
        }
    }

    if (!ok) ui_assets_unload(assets);
    return ok;
}

void ui_assets_unload(UiAssets *assets)
{
    if (IsFontValid(assets->display)) UnloadFont(assets->display);
    if (IsFontValid(assets->display_italic)) UnloadFont(assets->display_italic);
    if (IsFontValid(assets->mono_regular)) UnloadFont(assets->mono_regular);
    if (IsFontValid(assets->mono_medium)) UnloadFont(assets->mono_medium);
    if (IsFontValid(assets->mono_semibold)) UnloadFont(assets->mono_semibold);
    for (int color = 0; color < 2; ++color) {
        for (int type = 1; type <= 6; ++type) {
            if (IsTextureValid(assets->pieces[color][type])) UnloadTexture(assets->pieces[color][type]);
        }
    }
    memset(assets, 0, sizeof(*assets));
}
