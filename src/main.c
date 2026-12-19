#include <stdio.h>
#include <stdlib.h>

#include "raylib.h"

#include "app.h"
#include "ui/ui.h"

#define MAX_FRAME_TIME 0.1f

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
    InitWindow(APP_WINDOW_WIDTH, APP_WINDOW_HEIGHT, "C-hess - Match Sheet");
    if (!IsWindowReady()) {
        fprintf(stderr, "Could not open a window.\n");
        return 1;
    }
    SetTargetFPS(60);

    Ui *ui = ui_create();
    if (!ui) {
        CloseWindow();
        return 1;
    }

    App *app = (App *)calloc(1, sizeof(*app));
    if (!app || !app_init(app)) {
        fprintf(stderr, "Could not initialize the application.\n");
        if (app) free(app);
        ui_destroy(ui);
        CloseWindow();
        return 1;
    }

    while (!WindowShouldClose() && !app->should_close) {
        float dt = GetFrameTime();
        if (dt > MAX_FRAME_TIME) dt = MAX_FRAME_TIME;

        app_update(app, dt);

        BeginDrawing();
        ui_draw(ui, app);
        EndDrawing();
    }

    app_shutdown(app);
    free(app);
    ui_destroy(ui);
    CloseWindow();
    return 0;
}
