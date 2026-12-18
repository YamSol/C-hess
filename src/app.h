#ifndef APP_H
#define APP_H

#include <stdbool.h>

#define APP_NOTICE_CAP 128
#define APP_NOTICE_SECONDS 3.2f

typedef enum {
    APP_MENU_LOCAL = 0,
    APP_MENU_HOST,
    APP_MENU_JOIN,
    APP_MENU_QUIT,
    APP_MENU_COUNT
} AppMenuItem;

typedef struct {
    bool should_close;
    int menu_selected;
    float menu_mix[APP_MENU_COUNT];
    char notice[APP_NOTICE_CAP];
    float notice_remaining;
    float last_mouse_x;
    float last_mouse_y;
} App;

void app_init(App *app);
void app_update(App *app, float dt);

#endif /* APP_H */
