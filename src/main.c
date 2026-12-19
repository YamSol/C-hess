#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <time.h>

#include "raylib.h"

#include "app.h"
#include "net/net.h"
#include "relay/relay.h"
#include "ui/ui.h"

#define MAX_FRAME_TIME 0.1f

static volatile sig_atomic_t relay_keep_running = 1;

static void relay_handle_signal(int signal_number)
{
    (void)signal_number;
    relay_keep_running = 0;
}

static void print_usage(FILE *stream, const char *program)
{
    fprintf(stream,
            "Usage: %s [--relay [--port <0-65535>]]\n"
            "\n"
            "With no arguments, opens the C-hess window. Hosting a game on a\n"
            "loopback relay address starts an embedded relay automatically.\n"
            "  --relay         run only the room relay, with no window\n"
            "  --port <n>      relay port (default %u)\n"
            "  -h, --help      show this help\n",
            program, (unsigned)RELAY_DEFAULT_PORT);
}

static bool parse_port(const char *text, uint16_t *port_out)
{
    if (!text || text[0] == '\0') return false;
    unsigned long value = 0;
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') return false;
        value = value * 10ul + (unsigned long)(*p - '0');
        if (value > 65535ul) return false;
    }
    if (port_out) *port_out = (uint16_t)value;
    return true;
}

static int run_relay_mode(uint16_t port)
{
    signal(SIGINT, relay_handle_signal);
    signal(SIGTERM, relay_handle_signal);

    char error[160];
    Relay *relay = relay_create(port, error, sizeof(error));
    if (!relay) {
        fprintf(stderr, "c-hess: %s\n", error);
        return 1;
    }

    printf("c-hess relay listening on 0.0.0.0:%u (Ctrl+C to stop)\n",
           (unsigned)relay_port(relay));
    fflush(stdout);

    while (relay_keep_running) {
        relay_poll(relay);
        relay_sleep_ms(5);
    }

    relay_destroy(relay);
    net_shutdown();
    return 0;
}

int main(int argc, char **argv)
{
    bool relay_mode = false;
    bool port_given = false;
    uint16_t relay_port_value = RELAY_DEFAULT_PORT;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(stdout, argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "--relay") == 0) {
            relay_mode = true;
            continue;
        }
        if (strcmp(argv[i], "--port") == 0) {
            if (i + 1 >= argc || !parse_port(argv[++i], &relay_port_value)) {
                print_usage(stderr, argv[0]);
                return 2;
            }
            port_given = true;
            continue;
        }
        fprintf(stderr, "c-hess: unknown argument '%s'\n", argv[i]);
        print_usage(stderr, argv[0]);
        return 2;
    }

    if (relay_mode) {
        return run_relay_mode(relay_port_value);
    }
    if (port_given) {
        fprintf(stderr, "c-hess: --port requires --relay\n");
        print_usage(stderr, argv[0]);
        return 2;
    }

    srand((unsigned)time(NULL));
    SetConfigFlags(FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
    InitWindow(APP_WINDOW_WIDTH, APP_WINDOW_HEIGHT, "C-hess");
    if (!IsWindowReady()) {
        fprintf(stderr, "Could not open a window.\n");
        return 1;
    }
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); /* Escape cancels UI state instead of closing the window */

    Ui *ui = ui_create();
    if (!ui) {
        CloseWindow();
        return 1;
    }

    char settings_path[APP_SETTINGS_PATH_CAP];
    const char *dir = GetApplicationDirectory();
    size_t dir_len = dir ? strlen(dir) : 0;
    bool sep = dir_len > 0 && dir[dir_len - 1] != '/' && dir[dir_len - 1] != '\\';
    (void)snprintf(settings_path, sizeof(settings_path), "%s%ssettings.cfg", dir ? dir : "", sep ? "/" : "");

    App *app = (App *)calloc(1, sizeof(*app));
    if (!app || !app_init(app, settings_path)) {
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
    net_shutdown();
    return 0;
}
