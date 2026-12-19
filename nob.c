#define NOB_IMPLEMENTATION
#include "nob.h"

#define BUILD_DIR "build/"
#define ASSETS_DIR "assets"
#define RAYLIB_DIR "vendor/raylib"

#if defined(_WIN32)
#define EXE_EXT ".exe"
#else
#define EXE_EXT ""
#endif

typedef enum {
    PROFILE_DEBUG,
    PROFILE_RELEASE,
    PROFILE_TEST
} BuildProfile;

typedef enum {
    LINK_RAYLIB = 1u << 0,
    LINK_NETWORK = 1u << 1
} LinkFlags;

static const char *client_sources[] = {
    "src/main.c",
    "src/app.c",
    "src/ui/ui.c",
    "src/ui/assets.c",
    "src/chess/position.c",
    "src/chess/movegen.c",
    "src/chess/san.c",
    "src/chess/game.c",
    "src/protocol/protocol.c",
    "src/net/net.c",
    "src/net/conn.c",
    "src/online.c",
};

static const char *client_inputs[] = {
    "src/main.c",
    "src/app.c",
    "src/app.h",
    "src/online.c",
    "src/online.h",
    "src/ui/ui.c",
    "src/ui/ui.h",
    "src/ui/assets.c",
    "src/ui/assets.h",
    "src/ui/theme.h",
    "src/chess/chess.h",
    "src/chess/types.h",
    "src/chess/position.h",
    "src/chess/position.c",
    "src/chess/movegen.h",
    "src/chess/movegen.c",
    "src/chess/san.h",
    "src/chess/san.c",
    "src/chess/game.h",
    "src/chess/game.c",
    "src/protocol/protocol.h",
    "src/protocol/protocol.c",
    "src/net/net.h",
    "src/net/net.c",
    "src/net/conn.h",
    "src/net/conn.c",
};

static const char *relay_sources[] = {
    "src/relay/main.c",
    "src/relay/relay.c",
    "src/net/net.c",
    "src/net/conn.c",
    "src/protocol/protocol.c",
};

static const char *relay_inputs[] = {
    "src/relay/main.c",
    "src/relay/relay.c",
    "src/relay/relay.h",
    "src/net/net.c",
    "src/net/net.h",
    "src/net/conn.c",
    "src/net/conn.h",
    "src/protocol/protocol.c",
    "src/protocol/protocol.h",
};

static const char *test_sources[] = {
    "tests/test_main.c",
    "tests/test_types.c",
    "tests/test_fen.c",
    "tests/test_perft.c",
    "tests/test_san.c",
    "tests/test_game.c",
    "tests/test_protocol.c",
    "tests/test_relay.c",
    "tests/test_online.c",
    "src/chess/position.c",
    "src/chess/movegen.c",
    "src/chess/san.c",
    "src/chess/game.c",
    "src/protocol/protocol.c",
    "src/net/net.c",
    "src/net/conn.c",
    "src/relay/relay.c",
    "src/online.c",
};

static const char *test_inputs[] = {
    "tests/test.h",
    "tests/test_main.c",
    "tests/test_types.c",
    "tests/test_fen.c",
    "tests/test_perft.c",
    "tests/test_san.c",
    "tests/test_game.c",
    "tests/test_protocol.c",
    "tests/test_relay.c",
    "tests/test_online.c",
    "src/online.h",
    "src/online.c",
    "src/chess/chess.h",
    "src/chess/types.h",
    "src/chess/position.h",
    "src/chess/position.c",
    "src/chess/movegen.h",
    "src/chess/movegen.c",
    "src/chess/san.h",
    "src/chess/san.c",
    "src/chess/game.h",
    "src/chess/game.c",
    "src/protocol/protocol.h",
    "src/protocol/protocol.c",
    "src/net/net.h",
    "src/net/net.c",
    "src/net/conn.h",
    "src/net/conn.c",
    "src/relay/relay.h",
    "src/relay/relay.c",
};

static void usage(const char *program)
{
    nob_log(NOB_INFO, "Usage: %s [build|run|test|release|relay|run-relay|clean|help]", program);
}

static void add_common_flags(Nob_Cmd *cmd, BuildProfile profile)
{
    nob_cmd_append(cmd,
        "-std=c11",
        "-Wall", "-Wextra", "-Wpedantic", "-Wshadow", "-Wconversion",
        "-Wstrict-prototypes", "-Wmissing-prototypes",
        "-Isrc");
    switch (profile) {
    case PROFILE_RELEASE:
        nob_cmd_append(cmd, "-O2", "-DNDEBUG");
        break;
    case PROFILE_TEST:
        /* Tests are assertion-heavy and run perft; optimize them like release. */
        nob_cmd_append(cmd, "-O2", "-g3", "-DCHESS_DEBUG");
        break;
    case PROFILE_DEBUG:
        nob_cmd_append(cmd, "-O0", "-g3", "-DCHESS_DEBUG");
        break;
    }
}

static bool compile_sources(const char *output, const char *const *sources, size_t source_count,
                            BuildProfile profile, unsigned link_flags)
{
    Nob_Cmd cmd = {0};
    nob_cc(&cmd);
    add_common_flags(&cmd, profile);
    if (link_flags & LINK_RAYLIB) nob_cmd_append(&cmd, "-I" RAYLIB_DIR "/include");
    nob_cc_output(&cmd, output);
    for (size_t i = 0; i < source_count; ++i) {
        nob_cc_inputs(&cmd, sources[i]);
    }

    if (link_flags & LINK_RAYLIB) {
        nob_cmd_append(&cmd, "-L" RAYLIB_DIR "/lib", "-lraylib");
#if defined(_WIN32)
        nob_cmd_append(&cmd, "-lopengl32", "-lgdi32", "-lwinmm");
#else
        nob_cmd_append(&cmd, "-lm", "-lpthread", "-ldl");
#endif
    }

    if (link_flags & LINK_NETWORK) {
#if defined(_WIN32)
        nob_cmd_append(&cmd, "-lws2_32", "-lbcrypt");
#endif
    }

    return nob_cmd_run(&cmd);
}

static bool stage_assets(const char *exe_dir)
{
    const char *destination = nob_temp_sprintf("%sassets", exe_dir);
    int exists = nob_file_exists(destination);
    if (exists < 0) return false;
    if (exists && !nob_delete_directory_recursively(destination)) return false;
    return nob_copy_directory_recursively(ASSETS_DIR, destination);
}

static bool build_client(bool release)
{
    const char *exe_dir = release ? BUILD_DIR "release/" : BUILD_DIR "debug/";
    const char *output = nob_temp_sprintf("%schess%s", exe_dir, EXE_EXT);
    if (!nob_mkdir_if_not_exists(exe_dir)) return false;

    int rebuild_is_needed = nob_needs_rebuild(output, client_inputs, NOB_ARRAY_LEN(client_inputs));
    if (rebuild_is_needed < 0) return false;

    if (rebuild_is_needed) {
        BuildProfile profile = release ? PROFILE_RELEASE : PROFILE_DEBUG;
        if (!compile_sources(output, client_sources, NOB_ARRAY_LEN(client_sources), profile, LINK_RAYLIB | LINK_NETWORK)) return false;
    } else {
        nob_log(NOB_INFO, "%s is up-to-date", output);
    }

    return stage_assets(exe_dir);
}

static bool build_relay(void)
{
    const char *exe_dir = BUILD_DIR "relay/";
    const char *output = nob_temp_sprintf("%schess-relay%s", exe_dir, EXE_EXT);
    if (!nob_mkdir_if_not_exists(exe_dir)) return false;

    int rebuild_is_needed = nob_needs_rebuild(output, relay_inputs, NOB_ARRAY_LEN(relay_inputs));
    if (rebuild_is_needed < 0) return false;

    if (rebuild_is_needed) {
        if (!compile_sources(output, relay_sources, NOB_ARRAY_LEN(relay_sources), PROFILE_RELEASE, LINK_NETWORK)) return false;
    } else {
        nob_log(NOB_INFO, "%s is up-to-date", output);
    }
    return true;
}

static bool build_tests(bool run)
{
    const char *output = BUILD_DIR "tests/chess_tests" EXE_EXT;
    if (!nob_mkdir_if_not_exists(BUILD_DIR "tests/")) return false;

    int rebuild_is_needed = nob_needs_rebuild(output, test_inputs, NOB_ARRAY_LEN(test_inputs));
    if (rebuild_is_needed < 0) return false;

    if (rebuild_is_needed) {
        if (!compile_sources(output, test_sources, NOB_ARRAY_LEN(test_sources), PROFILE_TEST, LINK_NETWORK)) return false;
    } else {
        nob_log(NOB_INFO, "%s is up-to-date", output);
    }

    if (!run) return true;

    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, output);
    return nob_cmd_run(&cmd);
}

static bool run_program(const char *path, int argc, char **argv)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, path);
    for (int i = 0; i < argc; ++i) {
        nob_cmd_append(&cmd, argv[i]);
    }
    return nob_cmd_run(&cmd);
}

int main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF_PLUS(argc, argv, "nob.h");

    const char *program = nob_shift_args(&argc, &argv);
    const char *command = argc > 0 ? nob_shift_args(&argc, &argv) : "build";

    if (strcmp(command, "help") == 0 || strcmp(command, "--help") == 0) {
        usage(program);
        return 0;
    }

    if (!nob_mkdir_if_not_exists(BUILD_DIR)) return 1;

    if (strcmp(command, "build") == 0) {
        return build_client(false) ? 0 : 1;
    }
    if (strcmp(command, "release") == 0) {
        return build_client(true) ? 0 : 1;
    }
    if (strcmp(command, "run") == 0) {
        if (!build_client(false)) return 1;
        return run_program(BUILD_DIR "debug/chess" EXE_EXT, argc, argv) ? 0 : 1;
    }
    if (strcmp(command, "test") == 0) {
        return build_tests(true) ? 0 : 1;
    }
    if (strcmp(command, "relay") == 0) {
        return build_relay() ? 0 : 1;
    }
    if (strcmp(command, "run-relay") == 0) {
        if (!build_relay()) return 1;
        return run_program(BUILD_DIR "relay/chess-relay" EXE_EXT, argc, argv) ? 0 : 1;
    }
    if (strcmp(command, "clean") == 0) {
        if (nob_file_exists(BUILD_DIR) == 1) {
            if (!nob_delete_directory_recursively(BUILD_DIR)) return 1;
        }
        return 0;
    }

    nob_log(NOB_ERROR, "Unknown command: %s", command);
    usage(program);
    return 1;
}
