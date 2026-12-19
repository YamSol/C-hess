# C-hess

A two-player chess game written in C11, rendered with raylib, built with
[nob.h](https://github.com/tsoding/nob.h), and designed for online play from day
one. The visual identity is **Match Sheet**: warm paper, ink, vermilion, muted
sage, editorial serif display type, and monospaced notation.

## Status

The repository currently contains the build foundation, the Match Sheet menu
shell, a complete headless rules engine (FEN, legal move generation,
make/unmake, Zobrist hashing, SAN, game history, checkmate/stalemate, FIDE draw
handling, perft-verified), and the online transport stack: bounded binary
protocol, non-blocking framed TCP connections, and the `chess-relay` room
server. Wiring the online client and the playable table into the UI is the next
milestone. See [docs/architecture.md](docs/architecture.md).

## Build

Requirements:

- Windows x64
- [w64devkit](https://github.com/skeeto/w64devkit) (GCC, GNU Make, gdb) on `PATH`
- Nothing else: raylib 6.2, fonts, and `nob.h` are vendored in this repository

From the repository root, in the w64devkit shell (or with its `bin/` on `PATH`):

```sh
make run        # build debug and launch the menu shell
make            # build debug
make release    # build optimized
make test       # build and run headless tests
make relay      # build build/relay/chess-relay
make run-relay  # build and start the relay (ARGS="--port 7777" is forwarded)
make clean      # remove build/
```

`Makefile` is only a front door. It compiles `nob.c` into `nob` and forwards
every target to it; `nob.c` owns the real build. You can bypass Make entirely:

```sh
cc -std=c11 -O2 -o nob nob.c
./nob run
```

Build outputs live under `build/debug/` and `build/release/`. Assets are staged
next to the executable by `nob`, and the game resolves them relative to the
executable directory.

## Layout

```text
src/chess/     pure C rules: position, movegen, SAN, game, no raylib, no malloc
src/net/       non-blocking TCP transport and framed connections
src/relay/     thin room-code rendezvous and relay server (`chess-relay`)
src/protocol/  bounded frame and message codecs shared by client and relay
src/ui/        raylib rendering, assets, layout, input polling
src/app.c      screen and interaction state machine
tests/         headless tests, no raylib link
assets/        fonts now; pieces later
vendor/        pinned raylib 6.2 headers and static library
```

## Third-party

- raylib 6.2 — zlib license, see `vendor/raylib/LICENSE`
- nob.h v3.11.0 — public domain
- DM Serif Display, IBM Plex Mono — SIL OFL 1.1, see `assets/CREDITS.md`
