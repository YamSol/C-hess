#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net/net.h"
#include "relay.h"

static volatile sig_atomic_t keep_running = 1;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    keep_running = 0;
}

static void usage(const char *program)
{
    fprintf(stderr, "Usage: %s [--port <0-65535>]\n", program);
}

int main(int argc, char **argv)
{
    unsigned long port = RELAY_DEFAULT_PORT;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "--port") == 0) {
            if (i + 1 >= argc) {
                usage(argv[0]);
                return 2;
            }
            const char *text = argv[++i];
            char *end = NULL;
            port = strtoul(text, &end, 10);
            if (!end || *end != '\0' || port > 65535ul) {
                fprintf(stderr, "chess-relay: invalid port '%s'\n", text);
                return 2;
            }
            continue;
        }
        fprintf(stderr, "chess-relay: unknown argument '%s'\n", argv[i]);
        usage(argv[0]);
        return 2;
    }

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    char error[160];
    Relay *relay = relay_create((uint16_t)port, error, sizeof(error));
    if (!relay) {
        fprintf(stderr, "chess-relay: %s\n", error);
        return 1;
    }

    printf("chess-relay listening on 0.0.0.0:%u (Ctrl+C to stop)\n",
           (unsigned)relay_port(relay));
    fflush(stdout);

    while (keep_running) {
        relay_poll(relay);
        relay_sleep_ms(5);
    }

    relay_destroy(relay);
    net_shutdown();
    return 0;
}
