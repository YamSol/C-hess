#include "raylib.h"

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "C-hess");
    SetWindowMinSize(1024, 640);
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground((Color){ 0xF3, 0xEB, 0xDD, 0xFF });
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
