#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>

#define SETTINGS_RELAY_HOST_CAP 128
#define SETTINGS_RELAY_PORT_CAP 16
#define SETTINGS_BOARD_CAP 24

typedef struct {
    int theme; /* 0 dark, 1 light */
    char board[SETTINGS_BOARD_CAP];
    int piece_set; /* 0 papercut, 1 classic */
    bool sound;
    bool coordinates;
    char relay_host[SETTINGS_RELAY_HOST_CAP];
    char relay_port[SETTINGS_RELAY_PORT_CAP];
} Settings;

void settings_defaults(Settings *settings);
bool settings_load(Settings *settings, const char *path);
bool settings_save(const Settings *settings, const char *path);

#endif /* SETTINGS_H */
