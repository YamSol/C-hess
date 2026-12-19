#include "settings.h"

#include <stdio.h>
#include <string.h>

static void copy_text(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t len = src ? strlen(src) : 0;
    if (len >= cap) len = cap - 1;
    if (len > 0) memcpy(dst, src, len);
    dst[len] = '\0';
}

void settings_defaults(Settings *settings)
{
    if (!settings) return;
    memset(settings, 0, sizeof(*settings));
    settings->theme = 0;
    copy_text(settings->board, sizeof(settings->board), "brown");
    settings->piece_set = 0;
    settings->sound = true;
    settings->coordinates = false;
    copy_text(settings->relay_host, sizeof(settings->relay_host), "127.0.0.1");
    copy_text(settings->relay_port, sizeof(settings->relay_port), "7777");
}

static void trim_line(char *line)
{
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ' || line[len - 1] == '\t')) {
        line[--len] = '\0';
    }
}

bool settings_load(Settings *settings, const char *path)
{
    if (!settings) return false;
    settings_defaults(settings);
    if (!path || path[0] == '\0') return false;

    FILE *file = fopen(path, "rb");
    if (!file) return false;

    char line[256];
    while (fgets(line, sizeof(line), file)) {
        trim_line(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line;
        const char *value = eq + 1;

        if (strcmp(key, "theme") == 0) {
            settings->theme = (strcmp(value, "light") == 0) ? 1 : 0;
        } else if (strcmp(key, "board") == 0) {
            copy_text(settings->board, sizeof(settings->board), value);
        } else if (strcmp(key, "pieces") == 0) {
            settings->piece_set = (strcmp(value, "classic") == 0) ? 1 : 0;
        } else if (strcmp(key, "sound") == 0) {
            settings->sound = (strcmp(value, "1") == 0 || strcmp(value, "true") == 0);
        } else if (strcmp(key, "coordinates") == 0) {
            settings->coordinates = (strcmp(value, "1") == 0 || strcmp(value, "true") == 0);
        } else if (strcmp(key, "relay_host") == 0) {
            if (value[0] != '\0') copy_text(settings->relay_host, sizeof(settings->relay_host), value);
        } else if (strcmp(key, "relay_port") == 0) {
            if (value[0] != '\0') copy_text(settings->relay_port, sizeof(settings->relay_port), value);
        }
    }
    fclose(file);
    return true;
}

bool settings_save(const Settings *settings, const char *path)
{
    if (!settings || !path || path[0] == '\0') return false;
    FILE *file = fopen(path, "wb");
    if (!file) return false;
    bool ok = fprintf(file,
                      "theme=%s\n"
                      "board=%s\n"
                      "pieces=%s\n"
                      "sound=%d\n"
                      "coordinates=%d\n"
                      "relay_host=%s\n"
                      "relay_port=%s\n",
                      settings->theme == 1 ? "light" : "dark",
                      settings->board,
                      settings->piece_set == 1 ? "classic" : "papercut",
                      settings->sound ? 1 : 0,
                      settings->coordinates ? 1 : 0,
                      settings->relay_host,
                      settings->relay_port) > 0;
    if (fclose(file) != 0) ok = false;
    return ok;
}
