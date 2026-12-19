#include "assets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ASSET_PATH_CAP 1024
#define GLYPH_ATLAS_SIZE 64
#define PI_VALUE 3.14159265358979323846

static bool make_asset_path(char *buffer, size_t cap, const char *relative)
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
    enum { FIRST = 32, LAST = 126, EXTRA_COUNT = 9 };
    static const int extras[EXTRA_COUNT] = {
        0x00B7, /* middle dot */
        0x00BD, /* one half */
        0x2013, /* en dash */
        0x2014, /* em dash */
        0x2019, /* right single quote */
        0x201C, /* left double quote */
        0x201D, /* right double quote */
        0x2026, /* ellipsis */
        0x221E, /* infinity */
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
    if (!make_asset_path(path, sizeof(path), relative)) return false;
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
    if (!make_asset_path(path, sizeof(path), relative)) return false;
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

static Sound make_tone(double freq_start, double freq_end, double seconds, double volume)
{
    const unsigned rate = 44100;
    unsigned frames = (unsigned)(rate * seconds);
    if (frames == 0) frames = 1;
    short *samples = (short *)malloc((size_t)frames * sizeof(short));
    if (!samples) return (Sound){0};

    double phase = 0.0;
    for (unsigned i = 0; i < frames; ++i) {
        double k = (double)i / (double)frames;
        double freq = freq_start + (freq_end - freq_start) * k;
        phase += 2.0 * PI_VALUE * freq / (double)rate;
        double envelope = 1.0 - k;
        envelope *= envelope;
        double value = sin(phase) * envelope * volume;
        samples[i] = (short)(value * 32767.0);
    }

    Wave wave = {0};
    wave.frameCount = frames;
    wave.sampleRate = rate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

static void load_sounds(UiAssets *assets)
{
    InitAudioDevice();
    assets->audio_ready = IsAudioDeviceReady();
    if (!assets->audio_ready) return;

    assets->sounds[UI_SOUND_MOVE] = make_tone(420.0, 300.0, 0.055, 0.45);
    assets->sounds[UI_SOUND_CAPTURE] = make_tone(260.0, 140.0, 0.085, 0.55);
    assets->sounds[UI_SOUND_CHECK] = make_tone(720.0, 880.0, 0.10, 0.50);
    assets->sounds[UI_SOUND_END] = make_tone(520.0, 240.0, 0.24, 0.50);
    assets->sounds[UI_SOUND_NOTIFY] = make_tone(880.0, 920.0, 0.07, 0.40);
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

    bool ok = load_font(&assets->sans_regular, "assets/fonts/IBMPlexSans-Regular.ttf", codepoints, codepoint_count)
           && load_font(&assets->sans_medium, "assets/fonts/IBMPlexSans-Medium.ttf", codepoints, codepoint_count)
           && load_font(&assets->sans_semibold, "assets/fonts/IBMPlexSans-SemiBold.ttf", codepoints, codepoint_count)
           && load_font(&assets->mono_regular, "assets/fonts/IBMPlexMono-Regular.ttf", codepoints, codepoint_count)
           && load_font(&assets->mono_medium, "assets/fonts/IBMPlexMono-Medium.ttf", codepoints, codepoint_count)
           && load_font(&assets->mono_semibold, "assets/fonts/IBMPlexMono-SemiBold.ttf", codepoints, codepoint_count);

    free(codepoints);

    static const char *const piece_names[2][7] = {
        { NULL, "P", "N", "B", "R", "Q", "K" },
        { NULL, "P", "N", "B", "R", "Q", "K" },
    };
    static const char *const piece_prefix[2] = { "w", "b" };
    static const char *const set_dirs[2] = { "assets/pieces/", "assets/pieces/classic/" };

    for (int set = 0; ok && set < 2; ++set) {
        for (int color = 0; ok && color < 2; ++color) {
            for (int type = 1; ok && type <= 6; ++type) {
                char relative[128];
                (void)snprintf(relative, sizeof(relative), "%s%s%s.png",
                               set_dirs[set], piece_prefix[color], piece_names[color][type]);
                ok = load_texture(&assets->pieces[set][color][type], relative);
            }
        }
    }

    if (ok) {
        load_sounds(assets);
    } else {
        ui_assets_unload(assets);
    }
    return ok;
}

void ui_assets_unload(UiAssets *assets)
{
    if (IsFontValid(assets->sans_regular)) UnloadFont(assets->sans_regular);
    if (IsFontValid(assets->sans_medium)) UnloadFont(assets->sans_medium);
    if (IsFontValid(assets->sans_semibold)) UnloadFont(assets->sans_semibold);
    if (IsFontValid(assets->mono_regular)) UnloadFont(assets->mono_regular);
    if (IsFontValid(assets->mono_medium)) UnloadFont(assets->mono_medium);
    if (IsFontValid(assets->mono_semibold)) UnloadFont(assets->mono_semibold);
    for (int set = 0; set < 2; ++set) {
        for (int color = 0; color < 2; ++color) {
            for (int type = 1; type <= 6; ++type) {
                if (IsTextureValid(assets->pieces[set][color][type])) UnloadTexture(assets->pieces[set][color][type]);
            }
        }
    }
    if (assets->audio_ready) {
        for (int i = 0; i < UI_SOUND_COUNT; ++i) {
            if (assets->sounds[i].frameCount > 0) UnloadSound(assets->sounds[i]);
        }
        CloseAudioDevice();
        assets->audio_ready = false;
    }
    memset(assets, 0, sizeof(*assets));
}

void ui_sound_play(const UiAssets *assets, UiSoundId id, bool enabled)
{
    if (!assets || !enabled || !assets->audio_ready) return;
    if ((int)id < 0 || id >= UI_SOUND_COUNT) return;
    if (assets->sounds[id].frameCount > 0) PlaySound(assets->sounds[id]);
}
