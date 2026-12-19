# C-hess

**C-hess is a two-player online chess game written in C11.** It pairs a pure, perft-verified chess rules engine with a host-authoritative network session, a small room-code relay, and a native raylib desktop client. The build needs a C compiler and nothing else: raylib, the build system, fonts, and piece artwork are pinned in this repository.

C11 · raylib 6.2 · [nob.h](https://github.com/tsoding/nob.h) v3.11.0 · Windows x64

> **Project status: active development.** The rules engine, protocol, relay, and host/guest session are implemented and covered by headless tests. Local and online play are wired into the raylib client. The visual layer is being redesigned around a proven Lichess-style desktop table — the earlier "Match Sheet" direction has been retired. The approved-for-review design prototype now lives in [`design/`](design/README.md). See [Status](#status) and [Design direction](#design-direction).

![C-hess redesign prototype — active game table](design/screenshots/game.png)

*Design target: the OpenDesign Lichess-style prototype in [`design/`](design/README.md). The raylib port is in progress; this is not yet a screenshot of the shipping C client.*

## Contents

- [Features](#features)
- [Quick start](#quick-start)
- [Play online](#play-online)
- [Controls](#controls)
- [Build system](#build-system)
- [Architecture](#architecture)
- [Status](#status)
- [Design direction](#design-direction)
- [Testing](#testing)
- [Repository layout](#repository-layout)
- [Limitations and non-goals](#limitations-and-non-goals)
- [Documentation](#documentation)
- [Acknowledgments](#acknowledgments)
- [License](#license)

## Features

- **Complete rules in pure C11.** Legal move generation, castling through check, en passant, promotions, checkmate, stalemate, FIDE draw rules, SAN, FEN, and Zobrist hashing. The rules core uses no raylib, no networking headers, and no hidden allocations.
- **One executable for every role.** The same C-hess binary is the desktop client, hosts the room relay in-process when hosting on loopback, or runs relay-only with `--relay`. Two instances on one PC play through `127.0.0.1` with no setup.
- **Host-authoritative online play.** The host validates every move against its own `Game`; the guest mirrors snapshots. A small TCP relay pairs players by six-character room code and never parses chess payloads.
- **Local hot-seat as a first-class mode.** The same engine and table drive a two-player local game with undo.
- **Bounded, testable networking.** Non-blocking sockets, an incremental frame decoder, a 64 KB bounded send queue, strict length checks, and no networking threads in the client.
- **Room flow for real use.** Host a room, copy the code, join from a second client, survive denied moves, draw offers, claims, resignations, rematches with color swap, peer disconnects, and relay errors.
- **Verification you can run offline.** 13,733 checks across 9 suites, including standard perft positions and real loopback TCP tests for the relay and online session. No external network is required.
- **Reproducible build.** A thin `Makefile` forwards to `nob.c`; raylib, fonts, and pieces are vendored. No CMake, package manager, or download step is needed to build.

## Quick start

Requirements:

- **Windows x64** (the tested target; the socket layer has untested POSIX branches)
- [**w64devkit**](https://github.com/skeeto/w64devkit) 2.x on `PATH` (tested with 2.12.1: GCC 16.2.0, GNU Make 4.4.1)

```sh
git clone https://github.com/YamSol/C-hess.git
cd C-hess
make test     # build and run all headless tests
make run      # build the debug client and open it
```

Expected tail of `make test`:

```text
PASS test_relay_loopback
PASS test_online_loopback
13733 checks, 0 failures
```

`make run` opens a 1280×800 raylib window. The menu currently uses the retired Match Sheet shell while the replacement table is being ported; the playable local/online table lives behind **Local table**, **Host a game**, and **Join a game**.

## Play online

One executable does everything. The C-hess window also carries the room relay: hosting a game on a loopback relay address (`127.0.0.1` by default) starts the relay inside that instance when no relay is already listening on the port. No separate process or terminal is needed.

**Two instances on one PC:**

```sh
make run    # instance 1 — Host a game → pick White or Black → Open room → note the code
make run    # instance 2 — Join a game → type the code → Take a seat
```

The host instance's embedded relay accepts the guest on `127.0.0.1:7777`; the host can also run other things while the window is open because the relay is polled from its frame loop. If a relay is already listening on that address, a new instance simply uses it. Close the relay-carrying instance only after its table is finished.

**Relay-only mode:** the same executable can run just the relay, with no window:

```sh
./build/release/chess.exe --relay                # 0.0.0.0:7777
./build/release/chess.exe --relay --port 9000    # custom port
make run ARGS="--relay --port 7777"              # via Make
```

**Across the internet:** run one instance as a relay on a reachable host and point both players at it with `CHESS_RELAY=host:port` before launching:

```sh
# On the relay host (no window)
./chess.exe --relay --port 7777
```

```sh
# PowerShell client
$env:CHESS_RELAY = "203.0.113.5:7777"; make run
```

```sh
# POSIX shell client
CHESS_RELAY=203.0.113.5:7777 make run
```

Default relay address is `127.0.0.1:7777`. The client reads the relay address from `CHESS_RELAY`; `--port 0-65535` is used in relay mode (default `7777`).

Flow at a glance:

1. Host creates a room; the relay returns a six-character code from an unambiguous alphabet (no `I`, `O`, `0`, `1`).
2. Guest joins. The host starts a fresh game, sends a snapshot, and becomes the authority regardless of color.
3. Guest sends `MoveRequest { expected_ply, from, to, promo }`; host checks turn, ply, and legality, applies the move, and broadcasts a snapshot with the SAN of the accepted move. Rejections leave the host's game untouched.
4. Draw offers, draw claims, resignations, and rematches travel as explicit messages; the host resolves them and broadcasts the resulting state. Rematches swap colors.
5. If either peer disconnects, the relay notifies the other; the table closes with a clear message. Reconnecting to a live game is not implemented.

The full message table and state machine are in [docs/architecture.md](docs/architecture.md#online-multiplayer).

## Controls

| Context | Input | Action |
|---|---|---|
| Menu | `↑`/`W`, `↓`/`S`, `Enter`, mouse | Move selection and activate |
| Menu / lobbies | `Esc` | Back / quit |
| Join lobby | Letter and digit keys, `Backspace`, `Enter` | Enter the 6-character code, delete, submit |
| Table | Click a piece, then a destination square | Select and move; click the selected square again to deselect |
| Promotion | Click a piece, or `Esc` | Choose queen, rook, bishop, or knight; cancel |
| Table | `Esc` | Cancel selection / promotion / pending confirmation |
| Local table | **New game**, **Undo move**, **Flip board**, **Leave table** | Local controls; **Claim draw** appears when a draw is claimable |
| Online table | **Offer draw**, **Accept/Decline draw**, **Claim draw**, **Resign**, **Flip board**, **Leave table** | Contextual action grid |
| Online game over | **Request rematch**, **Accept/Decline rematch**, **Leave table** | Rematch swaps colors and resets the sheet |
| Destructive actions | Click **Leave table** or **Resign** twice | Second click confirms; the prompt expires after a few seconds |

Drag-and-drop, keyboard move-history browsing, board annotations, clocks, chat, and board/piece customization are part of the redesign, not current controls.

## Build system

`Makefile` is a thin launcher: it compiles `nob.c` and forwards every target to `nob`. `nob.c` is the single source of truth for flags, source lists, linking, tests, and staged assets.

| Command | Result |
|---|---|
| `make` / `make build` | Debug client → `build/debug/chess.exe` |
| `make run` | Build debug and launch; extra `ARGS="..."` are forwarded (for example `ARGS="--relay --port 7777"`) |
| `make release` | Optimized client → `build/release/chess.exe` |
| `make test` | Build and run `build/tests/chess_tests.exe` |
| `make clean` | Delete `build/` |

Without Make:

```sh
cc -std=c11 -O2 -o nob nob.c
./nob          # debug build
./nob test     # tests
./nob run      # launch (forward args, e.g. ./nob run --relay)
./nob release  # release client
```

- **Profiles:** debug (`-O0 -g3 -DCHESS_DEBUG`), release (`-O2 -DNDEBUG`), tests (`-O2 -g3 -DCHESS_DEBUG` so perft stays fast while assertions remain on).
- **Warnings:** `-std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes` on every first-party translation unit.
- **Libraries:** linked statically from `vendor/raylib/lib/libraylib.a` plus Windows system libraries (`opengl32`, `gdi32`, `winmm`, `ws2_32`, `bcrypt`). All library names live in `nob.c`.
- **Assets:** `assets/` is staged beside the debug and release executable; the client resolves fonts and textures relative to the running executable, so launching from any working directory works.
- **Dependencies:** `nob.h` + `nob.c` + `vendor/raylib` + `assets` are checked in. See [vendor/README.md](vendor/README.md) for versions, checksums, and licenses.

## Architecture

```mermaid
flowchart LR
    subgraph Client["C-hess instance (C11 + raylib)"]
        UI["ui/ — rendering, layout, assets, input"]
        APP["app — screens, embedded relay lifecycle"]
        ONLINE["online — host/guest session state machine"]
        RELAY["relay/ — rooms, pairing, opaque forwarding"]
        CORE["chess/ — position, movegen, SAN, game"]
        NET["net/ — non-blocking sockets + framed Conn"]
        PROTO["protocol/ — frame + message codecs"]
        UI --> APP
        APP --> CORE
        APP --> ONLINE
        APP --> RELAY
        ONLINE --> CORE
        ONLINE --> NET
        NET --> PROTO
    end

    PEER["Second C-hess instance"]

    ONLINE <-->|"TCP: framed messages"| RELAY
    RELAY <-->|"TCP: framed messages"| PEER
```

- **`src/chess/`** — pure rules. 0x88 board, one-byte piece encoding `(color << 3) | type`, `Move { from, to, promo }` with derived capture/castling/en-passant semantics, snapshot-based `Game`, incremental Zobrist hashing, FEN, SAN, and FIDE draw status. No raylib, no malloc, no I/O.
- **`src/protocol/`** — 8-byte header (`CH`, version, kind, big-endian payload length ≤ 2048), incremental parser, typed encoders/decoders for room and game messages.
- **`src/net/`** — Winsock2 non-blocking TCP and `Conn`: an incremental frame reader plus a bounded 64 KB outgoing queue. A slow peer is disconnected instead of growing memory.
- **`src/relay/`** — room relay shared by both roles, compiled into the same executable. Hosting through a loopback relay address starts it in-process when no relay is already listening there; the app polls it each frame. The same binary runs it headless with `--relay [--port N]`. It validates `HELLO`-first ordering, creates rooms with OS-random codes, pairs a host with one guest, forwards game frames opaquely, expires unfilled rooms after 10 minutes, and notifies the survivor on peer leave.
- **`src/online.c`** — client session state machine. Host owns the authoritative `Game` and emits snapshots after every accepted change; guest mirrors snapshots, keeps an incremental SAN sheet, and gates input while a move request is pending.
- **`src/app.c` + `src/ui/`** — screens (`MENU → HOST_LOBBY / JOIN_LOBBY → TABLE`), embedded relay lifecycle for hosting, local vs online table adapters, click selection, promotion overlay, confirmations, and raylib rendering. The UI never decides chess rules.
- **Trust model:** casual play. The host can cheat because it owns the game; there are no accounts, ratings, wagers, TLS, or anti-cheat. See [Limitations and non-goals](#limitations-and-non-goals).

Deep dive: [docs/architecture.md](docs/architecture.md). Test matrix: [docs/testing.md](docs/testing.md).

## Status

| Area | State |
|---|---|
| Rules core (`src/chess`) | **Done.** Full legal movegen, FEN, SAN, game results, claimable/automatic draws, perft suite |
| Protocol (`src/protocol`) | **Done.** All current session and game messages encoded/decoded with strict bounds |
| Transport + framing (`src/net`) | **Done.** Non-blocking Winsock2 TCP, framed `Conn`, bounded queues |
| Relay (`src/relay`) | **Done.** Embedded in the player executable for loopback hosting, or headless via `--relay`; room creation/join, opaque forwarding, peer-left, errors, expiry; 64 clients / 64 rooms |
| Online client session (`src/online`) | **Done.** Host/guest flows, move validation, draw/claim/resign/rematch, disconnect handling, loopback tests |
| raylib client (`src/app`, `src/ui`) | **Playable, provisional look.** Local and online tables work; visual layer is awaiting the Lichess-style redesign port |
| Design prototype (`design/`) | **Simplified pass delivered, in review.** OpenDesign prototype with 36 states, `DESIGN_SPEC.md`, and screenshots; not yet ported |
| Clocks, chat, annotations, drag-and-drop, themes, piece-set picker | **Not yet implemented in C** — specified in `design/DESIGN_SPEC.md` §8 |
| CI / releases / project license | **Not yet set up** |

## Design direction

The first visual direction, **Match Sheet** (paper, serif masthead, editorial menu), was rejected: it read as an art project rather than a chess client. The new direction is deliberately derivative of the best free chess UX: **copy the proven interaction patterns of Lichess.org**, under C-hess's own brand and with only features C-hess actually supports.

The redesign was produced in **OpenDesign** from a frame-by-frame review of an 8:45 Lichess reference recording, then simplified after review into a quiet desktop tool (less text, less info, fewer markings). The interactive prototype, its handoff spec, fonts, and clean screenshots are checked in under [`design/`](design/README.md). The rationale, design tokens, and backend gaps are documented in [docs/design.md](docs/design.md). In short:

- dark neutral canvas and a single raised panel surface; green only on primary actions, lime only as the active-clock accent; restrained 3–7 px radii; sentence-case labels only;
- centered two-column game layout: 560×560 board + 312 px right rail (opponent + clock → move panel with one quiet icon row → own clock); chat is a small popover from the top bar; no left rail and no captured-piece/material rows;
- Lichess-style states: short start hint, last-move highlight, blue selection + legal dots/capture rings, check red, promotion overlay, right-click green arrows/circles, pending-move/waiting banners, game-over panel with score, short reason, **Rematch** and **Leave**, and a single-panel settings flyout for theme, 18 board presets, pieces, sound, and coordinates (off by default);
- a minimal Play home: `Play`, three action rows (**Local table**, **Host a game**, **Join with code**), and one relay line with inline edit.

The current raylib screens remain the old shell plus provisional table until the OpenDesign prototype is reviewed and ported. For future UI changes, start from [design/DESIGN_SPEC.md](design/DESIGN_SPEC.md) and [docs/design.md](docs/design.md) instead of inventing a new visual language.

## Testing

```sh
make test
```

`tests/test_main.c` runs nine suites in one headless executable; it links the rules core, protocol, sockets, relay, and online session, but **not** raylib.

| Suite | Covers |
|---|---|
| `test_types` | 0x88 squares, piece encoding, moves, castling flags |
| `test_fen` | Start position, FEN round-trips, invalid FEN rejection, attack detection, pinned-en-passant key canonicalization |
| `test_perft` | Six standard positions; start position to depth 5 (4,865,609 nodes), Kiwipete to depth 4 (4,085,603 nodes), positions 3–6 |
| `test_make_unmake` | Bit-identical undo, incremental hash equals recomputed hash across full trees |
| `test_san` | Disambiguation, captures, promotions, castling, check/mate suffixes |
| `test_game` | Fool's mate, stalemate, insufficient material, 50/75-move rules, threefold/fivefold, castling rights, en passant, promotion, resignation, agreement |
| `test_protocol` | Frame fragmentation/coalescing, bad magic/version/length, every message codec, rejection of invalid payloads |
| `test_relay_loopback` | Real loopback sockets against an in-process relay: hello, create/join, room full/not found, opaque forwarding, peer-left, re-create, bad-order disconnect |
| `test_online_loopback` | Two full `OnlineSession`s via the in-process relay: host/guest play, illegal moves, draw offer/decline/accept, rematch with color swap, resignation, threefold claim, peer disconnect |

**Latest local result:** 13,733 checks, 0 failures (about 6 seconds including compile on the development machine). Details, perft numbers, and the manual UI smoke checklist are in [docs/testing.md](docs/testing.md).

## Repository layout

```text
.
├── Makefile                  # thin launcher; forwards to nob
├── nob.c / nob.h             # build script + vendored NoBuild header
├── src/
│   ├── main.c                # window lifecycle; allocates App once
│   ├── app.c / app.h         # screens, local/online table adapters, input
│   ├── online.c / online.h   # host/guest session state machine
│   ├── chess/                # pure C11 rules core (no raylib, no malloc)
│   ├── protocol/             # frame + typed message codecs
│   ├── net/                  # non-blocking TCP + framed Conn
│   ├── relay/                # room relay (embedded on host, or --relay mode)
│   └── ui/                   # raylib rendering, assets, theme, input polling
├── tests/                    # 9 headless suites (no raylib)
├── docs/
│   ├── architecture.md       # detailed technical reference
│   ├── design.md             # Lichess-style redesign research and targets
│   └── testing.md            # test strategy, perft fixtures, manual checks
├── design/                   # OpenDesign interactive prototype (not shipped)
│   ├── README.md             # how to run it + what is real vs simulated
│   ├── DESIGN_SPEC.md        # tokens, coordinates, states, backend additions
│   ├── index.html + css/js   # fixed 1280x800 Lichess-style prototype
│   ├── assets/fonts/         # IBM Plex Sans/Mono WOFF2 + OFL licenses
│   └── screenshots/          # clean 1280x800 design captures
├── assets/                   # fonts, piece PNGs, licenses/credits
├── vendor/                   # pinned raylib 6.2 (headers, static lib, license)
└── build/                    # generated; ignored by git
```

## Limitations and non-goals

- **Platform:** Windows x64 is the only built and tested target. The POSIX branches in `net.c` are not exercised by the test suite.
- **Not in V1:** engine/bot, matchmaking pool, accounts, ratings, spectators, tournaments, variants, analysis board, reconnect-after-drop.
- **Not yet built:** clocks, chat/quick chat, board annotations, move-history browsing, drag-and-drop, multiple board themes, piece-set picker, persistent settings, sound. [docs/design.md](docs/design.md) tracks what each needs in the C backend.
- **Networking:** plaintext TCP, no TLS or authentication. Room codes are bearer secrets; the relay binds `0.0.0.0` and is intended for self-hosting. Do not treat it as hardened for hostile internet exposure without adding TLS, rate limiting, and idle-client reaping.
- **Trust:** the host is authoritative and can cheat. That is acceptable for casual, unrated play.
- **History capacity:** `Game` keeps up to 2,048 plies; attempts beyond that are rejected explicitly. `Game` is ~330 KB and must be heap- or static-allocated.
- **UI automation:** rendering and mouse/keyboard wiring are manually smoke-tested; automated coverage stops at the headless core/session/socket layers.

## Documentation

| Document | Read it for |
|---|---|
| [docs/architecture.md](docs/architecture.md) | Module boundaries, data model, wire protocol, relay rules, session state machine, build internals |
| [docs/testing.md](docs/testing.md) | Suite-by-suite coverage, perft fixtures, loopback test mechanics, manual play checklist |
| [docs/design.md](docs/design.md) | Why Match Sheet was retired, Lichess patterns to copy, design tokens/states, backend gaps for the redesign |
| [design/README.md](design/README.md) · [design/DESIGN_SPEC.md](design/DESIGN_SPEC.md) | Run the interactive design prototype; pixel-level handoff for the C/raylib port |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Local setup, coding rules, how to add a protocol message or rule test, commit hygiene |
| [assets/CREDITS.md](assets/CREDITS.md) · [vendor/README.md](vendor/README.md) | Third-party versions, checksums, licenses |

## Acknowledgments

- [Lichess](https://lichess.org) and [Chessground](https://github.com/lichess-org/chessground) — interaction and layout reference for the redesign; no Lichess code, logo, or wordmark is used.
- [raylib](https://www.raylib.com) 6.2 — windowing, input, and 2D rendering (zlib license).
- [nob.h](https://github.com/tsoding/nob.h) v3.11.0 by Alexey Kutepov — single-header build system (public domain).
- [w64devkit](https://github.com/skeeto/w64devkit) — portable Windows C/C++ toolchain used for development.
- **Fonts:** DM Serif Display and IBM Plex Mono, SIL OFL 1.1 (legacy shell; see `assets/CREDITS.md`); IBM Plex Sans and IBM Plex Mono for the design prototype (`design/assets/fonts/`).
- **Pieces:** "Papercut" by Nikolay Anzarov, CC BY 4.0; rasterized to `assets/pieces/` from the Lichess piece collection.
- Perft positions and node counts follow the standard chess-programming reference set.

## License

No license has been selected for the original C-hess source code yet. Until one is added, the source is all rights reserved by default; please open an issue before redistributing it. Vendored and bundled third-party components remain under their own licenses: raylib (zlib), `nob.h` (public domain), fonts (SIL OFL 1.1), and the Papercut piece set (CC BY 4.0). See [vendor/README.md](vendor/README.md) and [assets/CREDITS.md](assets/CREDITS.md).
