#include "app.h"

#include <stdio.h>

#include "ui/ui.h"

static void show_notice(App *app, const char *text)
{
    (void)snprintf(app->notice, sizeof(app->notice), "%s", text);
    app->notice_remaining = APP_NOTICE_SECONDS;
}

static void activate_menu_item(App *app, AppMenuItem item)
{
    switch (item) {
    case APP_MENU_LOCAL:
        show_notice(app, "Local play opens once the rules core passes perft.");
        break;
    case APP_MENU_HOST:
    case APP_MENU_JOIN:
        show_notice(app, "Online tables open with the relay milestone.");
        break;
    case APP_MENU_QUIT:
        app->should_close = true;
        break;
    case APP_MENU_COUNT:
        break;
    }
}

void app_init(App *app)
{
    *app = (App){0};
    app->menu_selected = APP_MENU_LOCAL;
    app->last_mouse_x = -1.0f;
    app->last_mouse_y = -1.0f;
}

void app_update(App *app, float dt)
{
    UiInput input = ui_poll_input();

    bool mouse_moved = input.mouse_x != app->last_mouse_x || input.mouse_y != app->last_mouse_y;
    app->last_mouse_x = input.mouse_x;
    app->last_mouse_y = input.mouse_y;

    int hovered = ui_menu_hit_test(input.mouse_x, input.mouse_y);
    if (hovered >= 0 && (mouse_moved || input.mouse_clicked)) {
        app->menu_selected = hovered;
    }

    if (input.key_up) {
        app->menu_selected = (app->menu_selected + APP_MENU_COUNT - 1) % APP_MENU_COUNT;
    }
    if (input.key_down) {
        app->menu_selected = (app->menu_selected + 1) % APP_MENU_COUNT;
    }

    int chosen = -1;
    if (input.key_confirm) {
        chosen = app->menu_selected;
    }
    if (input.mouse_clicked && hovered >= 0) {
        chosen = hovered;
        app->menu_selected = hovered;
    }

    if (input.key_back) {
        app->should_close = true;
    } else if (chosen >= 0) {
        activate_menu_item(app, (AppMenuItem)chosen);
    }

    float step = dt * 14.0f;
    if (step > 1.0f) step = 1.0f;
    for (int i = 0; i < APP_MENU_COUNT; ++i) {
        float target = (app->menu_selected == i) ? 1.0f : 0.0f;
        app->menu_mix[i] += (target - app->menu_mix[i]) * step;
    }

    if (app->notice_remaining > 0.0f) {
        app->notice_remaining -= dt;
        if (app->notice_remaining <= 0.0f) {
            app->notice_remaining = 0.0f;
            app->notice[0] = '\0';
        }
    }
}
