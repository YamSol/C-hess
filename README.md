# C-hess

**C-hess is a two-player online chess game written in C11.** It pairs a pure, perft-verified chess rules engine with a host-authoritative network session, a small room-code relay, and a native raylib desktop client. The build needs a C compiler and nothing else: raylib, the build system, fonts, and piece artwork are pinned in this repository.

C11 · raylib 6.2 · [nob.h](https://github.com/tsoding/nob.h) v3.11.0 · Windows x64

> **Project status: active development.** The rules engine, protocol, embedded relay, and host/guest session are implemented and covered by headless tests. The raylib client now implements the simplified Lichess-style redesign: a centered Play hub, two-column game table with clocks and chat, dark/light themes, 18 board themes, two piece sets, annotations, drag-and-drop, history preview, and persistent settings. The OpenDesign prototype remains in [`design/`](design/README.md) as the design reference. See [Status](#status) and [Design direction](#design-direction).

![C-hess — online game table](docs/screenshots/game.png)

*The C11 + raylib client: online table after 1.e4 e5, with clocks, move list, and quiet icon controls.*

## Quick start

**Windows 10/11 x64. Three steps, no PATH setup, no separate relay.**

### 1. Get the code

```powershell
git clone https://github.com/YamSol/C-hess.git
cd C-hess
```

(Or download the ZIP from GitHub and extract it.)

### 2. Run it

```powershell
.\run.cmd
```

The first run builds the game and opens the window. `run.cmd` looks for [w64devkit](https://github.com/skeeto/w64devkit) on `PATH` and in common folders (`%USERPROFILE%\tools\w64devkit`, `C:\w64devkit`, ...). If no compiler is found, it downloads a portable w64devkit once (~70 MB, internet needed for that first run) into `%LOCALAPPDATA%\C-hess\tools`, then builds and launches automatically. Later runs open in a couple of seconds. You can also double-click `run.cmd` in Explorer.

### 3. Play

The window opens on the **Play** screen:

- **Local table** — two players on this PC, untimed, with takeback.
- **Host a game** — choose **White**, **Random**, or **Black**, click **Open room**, then **Copy** the 6-character code. The relay starts inside this window automatically.
- **Join with code** — paste the code from the host and click **Join**. Both windows show the same game with 60-second clocks.

To play online against yourself on one PC, run `.\run.cmd` a second time and join the code from the first window. For a friend on another PC, see [Play online](#play-online).

### Optional: run the tests

```powershell
.\run.cmd test
```

Expected tail: `13812 checks, 0 failures`.

Settings (theme, board, piece set, sound, coordinates, relay) are saved to `settings.cfg` next to the executable. `run.cmd` also accepts `release` and `clean`.

## Features

- **Complete rules in pure C11.** Legal move generation, castling through check, en passant, promotions, checkmate, stalemate, FIDE draw rules, SAN, FEN, and Zobrist hashing. The rules core uses no raylib, no networking headers, and no hidden allocations.
- **One executable for every role.** The same C-hess binary is the desktop client, hosts the room relay in-process when hosting on loopback, or runs relay-only with `--relay`. Two instances on one PC play through `127.0.0.1` with no setup.
- **Host-authoritative online play.** The host validates every move against its own `Game`, owns the 60-second clock, and broadcasts snapshots, clock updates, and move hints; the guest mirrors them. A small TCP relay pairs players by six-character room code and never parses chess payloads. Choose **White**, **Random**, or **Black** when opening a room.
- **Local hot-seat as a first-class mode.** The same engine and table drive an untimed two-player local game with takeback, draw claim, and annotations.
- **Lichess-style desktop UI in raylib.** 1280×800 stage, dark/light themes, 18 board themes, Papercut and Classic piece sets, large clocks with low-time red and tenths, move list with history preview/Return to live, drag-and-drop and click moves, promotion column, right-click arrows/circles, chat popover with quick messages, settings flyout, short system dialogs, and synthesized sounds.
- **Bounded, testable networking.** Non-blocking sockets, an incremental frame decoder, a 64 KB bounded send queue, strict length checks, and no networking threads in the client.
- **Room flow for real use.** Host a room, copy the code, join from a second client, survive denied moves, draw offers, claims, timeouts, resignations, rematches with color swap, chat, peer disconnects, and relay errors.
- **Verification you can run offline.** 13,812 checks across 9 suites, including standard perft positions, clock/chat/move-hint codecs, and real loopback TCP tests for the relay and online session. No external network is required.
- **Reproducible build.** A single `run.cmd` bootstraps the toolchain, builds, and runs; a thin `Makefile` forwards to `nob.c`; raylib, fonts, and pieces are vendored. No CMake or package manager is needed.

## Play online

One executable does everything. The C-hess window also carries the room relay: hosting a game on a loopback relay address (`127.0.0.1` by default) starts the relay inside that instance when no relay is already listening on the port. No separate process or terminal is needed.

**Two instances on one PC:**

```powershell
.\run.cmd    # window 1 — Host a game → White, Random, or Black → Open room → Copy
.\run.cmd    # window 2 — Join with code → paste the code → Join
```

The host window's embedded relay binds `127.0.0.1:7777` only (no listening port on other interfaces, no firewall prompt) and is polled from its frame loop. If a relay is already listening on that address, a new window simply uses it. Close the relay-carrying window only after its table is finished. **Random** picks White or Black when the room is opened.

**Relay-only mode** (same executable, no window). Build the optimized binary once with `.\run.cmd release`, then:

```powershell
.\build\release\chess.exe --relay                # 0.0.0.0:7777
.\build\release\chess.exe --relay --port 9000    # custom port
```

**Across the internet:** run the relay-only command above on a reachable host, then point both players at it with `CHESS_RELAY=host:port` before launching:

```powershell
# PowerShell client (Windows)
$env:CHESS_RELAY = "203.0.113.5:7777"; .\run.cmd
```

```sh
# POSIX shell, if built there with w64devkit-like toolchain on PATH
CHESS_RELAY=203.0.113.5:7777 make run
```

Default relay address is `127.0.0.1:7777`. The client reads the relay address from `CHESS_RELAY` (and also lets you edit it inline on the Play screen); `--port 0-65535` is used in relay mode (default `7777`).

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
| Hub | Click | **Local table**, **Host a game**, **Join with code**, settings gear, relay pencil (inline edit: Enter/Save, Esc/Cancel) |
| Host dialog | Click a side card, `Enter`/Open room, `Esc` | Choose **White**, **Random**, or **Black**; open a room; cancel |
| Room dialog | Copy / Cancel | Copy the 6-character code (`Copied` feedback + toast) or close the room |
| Join dialog | Type/paste code, `Backspace`, `Enter`, `Esc` | Enter the six-box code, submit, cancel, or Try again after an error |
| Board | Click a piece, then a destination | Select and move; click a selected piece again to deselect |
| Board | Drag a piece and drop on a legal target | Drag-and-drop move; release on origin keeps selection |
| Board | Right-click a square / right-drag between squares | Toggle a green circle / draw a green arrow; left press on the board clears annotations |
| Promotion | Click a piece in the column, `Esc` or click elsewhere | Choose queen, knight, rook, or bishop; cancel |
| Move panel | Flip, first, prev, next, last, draw (`½`), resign (flag) | Flip the board; browse history preview (click move cells too); offer/agree draw; open Resign confirm. Local tables add takeback (undo). |
| History preview | Click a nav icon or move cell; **Return to live** | Inspect an earlier position without changing the live game; board input and draw/resign/takeback are disabled while browsing |
| Chat (online) | Top-bar chat icon; quick `GG/WP/TY/GTG/BYE` or type + Enter | Open the 300×360 chat popover; send quick or free text (≤160 chars) |
| Settings (gear) | Theme, board swatch, piece set, Sound, Coordinates | Apply immediately and persist to `settings.cfg`; `Esc` or the close/back control closes the flyout |
| Game over | **Rematch**, **Leave**, or Decline/Accept incoming rematch | Online rematch swaps colors and resets clocks/chat; local rematch resets the local board; Leave returns to the hub |
| Anywhere | `Esc` | Close dialog/flyout/popover, cancel promotion, or clear selection (never closes the window) |
| Window | Close button | Quit; the embedded relay stops if this instance owned it |

## Build system

`Makefile` is a thin launcher: it compiles `nob.c` and forwards every target to `nob`. `nob.c` is the single source of truth for flags, source lists, linking, tests, and staged assets.

| Command | Result |
|---|---|
| `.\run.cmd` | **Recommended for Windows players.** Finds or bootstraps w64devkit, builds the debug client, and opens the game |
| `.\run.cmd test` | Build and run all headless tests |
| `.\run.cmd release` | Optimized client → `build/release/chess.exe` |
| `.\run.cmd clean` | Delete `build/` |
| `make` / `make build` | Debug client → `build/debug/chess.exe` (needs w64devkit on `PATH`) |
| `make run` | Build debug and launch; extra `ARGS="..."` are forwarded (for example `ARGS="--relay --port 7777"`) |
| `make release` | Optimized client → `build/release/chess.exe` |
| `make test` | Build and run `build/tests/chess_tests.exe` |
| `make clean` | Delete `build/` |

Without Make (with a compiler on `PATH`):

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
- **`src/protocol/`** — 8-byte header (`CH`, version, kind, big-endian payload length ≤ 2048), incremental parser, typed encoders/decoders for room, game, clock, chat, and move-hint messages.
- **`src/net/`** — Winsock2 non-blocking TCP and `Conn`: an incremental frame reader plus a bounded 64 KB outgoing queue. A slow peer is disconnected instead of growing memory. Listeners on Windows use `SO_EXCLUSIVEADDRUSE`; `net_tcp_listen_at` binds a specific IPv4 address for the embedded loopback-only relay.
- **`src/relay/`** — room relay shared by both roles, compiled into the same executable. Hosting through a loopback relay address starts it in-process on `127.0.0.1` when no relay is already listening; the app polls it each frame. The same binary runs it headless on all interfaces with `--relay [--port N]`. It validates `HELLO`-first ordering, creates rooms with OS-random codes, pairs a host with one guest, forwards game frames opaquely, expires unfilled rooms after 10 minutes, and notifies the survivor on peer leave.
- **`src/online.c`** — client session state machine. Host owns the authoritative `Game` and 60s+0 clock, emits snapshots, move hints, and clock updates after every change, resolves timeout/resign/draw/rematch/chat; guest mirrors snapshots, keeps SAN and per-ply position history for preview, and gates input while a move request is pending.
- **`src/app.c` + `src/settings.c`** — app state (`HOME` / `TABLE` plus host, room, join, resign, leave, and system modals; settings flyout; chat popover), embedded relay lifecycle, local vs online table adapters, board interaction (click, drag-and-drop, promotion, annotations), history preview, chat draft, toasts, sound cues, and persistent `settings.cfg`.
- **`src/ui/`** — `ui.c` (layout, hit testing, screens, modals, settings, chat, toast), `theme.c` (dark/light palettes and 18 board-theme token rows), `icons.c` (vector glyphs), `assets.c` (IBM Plex Sans/Mono TTF fonts, both piece sets, synthesized sounds). The UI never decides chess rules.
- **Trust model:** casual play. The host can cheat because it owns the game; there are no accounts, ratings, wagers, TLS, or anti-cheat. See [Limitations and non-goals](#limitations-and-non-goals).

Deep dive: [docs/architecture.md](docs/architecture.md). Test matrix: [docs/testing.md](docs/testing.md).

## Status

| Area | State |
|---|---|
| Rules core (`src/chess`) | **Done.** Full legal movegen, FEN, SAN, game results, claimable/automatic draws, perft suite |
| Protocol (`src/protocol`) | **Done.** Session, snapshot, move, draw/rematch, clock update, chat, and move-hint messages encoded/decoded with strict bounds |
| Transport + framing (`src/net`) | **Done.** Non-blocking Winsock2 TCP, exclusive listeners, framed `Conn`, bounded queues |
| Relay (`src/relay`) | **Done.** Embedded in the player executable for loopback hosting (`127.0.0.1`), or headless on all interfaces via `--relay`; room creation/join, opaque forwarding, peer-left, errors, expiry; 64 clients / 64 rooms |
| Online client session (`src/online`) | **Done.** Host/guest flows, move validation, 60s clock + timeout, chat log, move hints, guest history snapshots, draw/claim/resign/rematch, disconnect handling, loopback tests |
| raylib client (`src/app`, `src/ui`) | **Implemented.** Simplified Lichess-style hub/table, dark/light themes, 18 board themes, Papercut + Classic pieces, clocks, move list + history preview, drag-and-drop/click moves, promotion, annotations, chat popover, result panel, settings flyout, system dialogs, sounds, persistent `settings.cfg` |
| Design prototype (`design/`) | **Reference prototype.** OpenDesign simplified pass with 36 states, `DESIGN_SPEC.md`, and screenshots; the raylib client ports it (plus a Random host color option) |
| Not yet built | Online takeback (local only), reconnect/resume, matchmaking/accounts/ratings, engine/analysis, scaled stage for other window sizes, automated UI tests |
| CI / releases / project license | **Not yet set up** |

## Design direction

The first visual direction, **Match Sheet** (paper, serif masthead, editorial menu), was rejected: it read as an art project rather than a chess client. The new direction is deliberately derivative of the best free chess UX: **copy the proven interaction patterns of Lichess.org**, under C-hess's own brand and with only features C-hess actually supports.

The redesign was produced in **OpenDesign** from a frame-by-frame review of an 8:45 Lichess reference recording, then simplified after review into a quiet desktop tool (less text, less info, fewer markings). The interactive prototype, its handoff spec, fonts, and clean screenshots are checked in under [`design/`](design/README.md). The rationale, design tokens, and backend gaps are documented in [docs/design.md](docs/design.md). In short:

- dark neutral canvas and a single raised panel surface; green only on primary actions, lime only as the active-clock accent; restrained 3–7 px radii; sentence-case labels only;
- centered two-column game layout: 560×560 board + 312 px right rail (opponent + clock → move panel with one quiet icon row → own clock); chat is a small popover from the top bar; no left rail and no captured-piece/material rows;
- Lichess-style states: short start hint, last-move highlight, blue selection + legal dots/capture rings, check red, promotion overlay, right-click green arrows/circles, pending-move/waiting banners, game-over panel with score, short reason, **Rematch** and **Leave**, and a single-panel settings flyout for theme, 18 board presets, pieces, sound, and coordinates (off by default);
- a minimal Play home: `Play`, three action rows (**Local table**, **Host a game**, **Join with code**), and one relay line with inline edit.

The raylib client now implements this simplified direction using IBM Plex Sans/Mono TTFs, the 18 board-theme token table, the 1280×800 geometry from `DESIGN_SPEC.md`, and the same interaction model. The **Classic** piece set is [Chessnut](https://github.com/LexLuengas/chessnut-pieces) by Alexis Luengas (Apache 2.0); **Papercut** remains the default. Two deliberate client deviations from the prototype: the Host dialog also offers **Random** (White or Black is picked when the room opens), and connection-loss/opponent-left system dialogs show a single **Leave** action because reconnect/resume is not implemented by the V1 protocol. For future UI changes, start from [design/DESIGN_SPEC.md](design/DESIGN_SPEC.md) and [docs/design.md](docs/design.md) instead of inventing a new visual language.

| Shipped client | |
|---|---|
| ![Play hub](docs/screenshots/home.png) | ![Online game table](docs/screenshots/game.png) |
| ![Chat popover](docs/screenshots/chat.png) | ![Settings flyout](docs/screenshots/settings.png) |
| ![Promotion overlay](docs/screenshots/promotion.png) | ![Game over result](docs/screenshots/result.png) |
| ![Light theme, green board, Classic pieces, coordinates on](docs/screenshots/light.png) | |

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
| `test_game` | Fool's mate, stalemate, insufficient material, 50/75-move rules, threefold/fivefold, castling rights, en passant, promotion, resignation, timeout, agreement |
| `test_protocol` | Frame fragmentation/coalescing, bad magic/version/length, every message codec (including clock, chat, move hint), rejection of invalid payloads |
| `test_relay_loopback` | Loopback/port helpers, local-only relay bind, exclusive listening port; real loopback sockets against an in-process relay: hello, create/join, room full/not found, opaque forwarding, peer-left, re-create, bad-order disconnect |
| `test_online_loopback` | Two full `OnlineSession`s via the in-process relay: host/guest play, illegal moves, clocks, chat both ways, guest history + move hints, draw offer/decline/accept, rematch with color swap, resignation, threefold claim, peer disconnect |

**Latest local result:** 13,812 checks, 0 failures (about 6 seconds including compile on the development machine). Details, perft numbers, and the manual UI smoke checklist are in [docs/testing.md](docs/testing.md).

## Repository layout

```text
.
├── run.cmd                   # one-step Windows launcher (finds/bootstraps w64devkit, build, run/test)
├── Makefile                  # thin launcher; forwards to nob
├── nob.c / nob.h             # build script + vendored NoBuild header
├── src/
│   ├── main.c                # window lifecycle, CLI (--relay/--port), allocates App once
│   ├── app.c / app.h         # screens, modals, table adapters, board interaction, sounds
│   ├── settings.c / .h       # settings.cfg load/save (theme, board, pieces, sound, coords, relay)
│   ├── online.c / online.h   # host/guest session, clocks, chat, history, move hints
│   ├── chess/                # pure C11 rules core (no raylib, no malloc)
│   ├── protocol/             # frame + typed message codecs
│   ├── net/                  # non-blocking TCP + framed Conn
│   ├── relay/                # room relay (embedded loopback on host, or --relay mode)
│   └── ui/                   # ui.c, theme.c (18 board themes), icons.c, assets.c (fonts/pieces/sounds)
├── tests/                    # 9 headless suites (no raylib)
├── docs/
│   ├── architecture.md       # detailed technical reference
│   ├── design.md             # Lichess-style redesign research, simplification pass, port notes
│   ├── testing.md            # test strategy, perft fixtures, manual checks
│   └── screenshots/          # clean 1280x800 captures of the shipping C client
├── design/                   # OpenDesign interactive prototype (design reference, not shipped)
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
- **Not in V1:** engine/bot, matchmaking pool, accounts, ratings, spectators, tournaments, variants, analysis board, reconnect-after-drop, online takeback (local takeback works).
- **Online clocks:** fixed 60 s + 0 increment, host-authoritative; local tables are untimed (`∞`). Clocks continue while a client is disconnected; reconnect/resume is not implemented, so a dropped player cannot return to the live game.
- **Chat:** local-only overlay backed by `MSG_CHAT` quick/text messages with a 64-message bounded log; no persistence across rematches or app restarts, no profanity filter or blocking.
- **Themes and pieces:** settings persist in `settings.cfg` next to the executable; a corrupt or unwritable file falls back to in-memory defaults. Sound uses synthesized tones and silently stays off when no audio device is available.
- **Networking:** plaintext TCP, no TLS or authentication. Room codes are bearer secrets. The embedded host relay binds `127.0.0.1` only; `--relay` binds `0.0.0.0` for self-hosting and is not hardened for hostile internet exposure without TLS, rate limiting, and idle-client reaping. Embedded relay creation supports IPv4 loopback (`127.0.0.0/8`, `localhost`); `::1` is not auto-hosted.
- **Trust:** the host is authoritative and can cheat (including choosing its own color when Random is used). That is acceptable for casual, unrated play.
- **History capacity:** `Game` keeps up to 2,048 plies; attempts beyond that are rejected explicitly. `Game` is ~330 KB and must be heap- or static-allocated.
- **UI automation:** rendering, mouse/keyboard wiring, and the embedded relay flow were smoke-tested manually with two instances and 1280×800 screenshots; automated coverage stops at the headless core/session/socket layers.

## Documentation

| Document | Read it for |
|---|---|
| [docs/architecture.md](docs/architecture.md) | Module boundaries, data model, wire protocol, relay rules, session state machine, build internals |
| [docs/testing.md](docs/testing.md) | Suite-by-suite coverage, perft fixtures, loopback test mechanics, manual play checklist |
| [docs/design.md](docs/design.md) | Why Match Sheet was retired, the simplification pass, Lichess patterns, tokens/states, and what the raylib port implemented |
| [design/README.md](design/README.md) · [design/DESIGN_SPEC.md](design/DESIGN_SPEC.md) | Run the interactive design prototype; pixel-level handoff for the C/raylib port |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Local setup, coding rules, how to add a protocol message or rule test, commit hygiene |
| [assets/CREDITS.md](assets/CREDITS.md) · [vendor/README.md](vendor/README.md) | Third-party versions, checksums, licenses |

## Acknowledgments

- [Lichess](https://lichess.org) and [Chessground](https://github.com/lichess-org/chessground) — interaction and layout reference for the redesign; no Lichess code, logo, or wordmark is used.
- [raylib](https://www.raylib.com) 6.2 — windowing, input, and 2D rendering (zlib license).
- [nob.h](https://github.com/tsoding/nob.h) v3.11.0 by Alexey Kutepov — single-header build system (public domain).
- [w64devkit](https://github.com/skeeto/w64devkit) — portable Windows C/C++ toolchain used for development.
- **Fonts:** IBM Plex Sans and IBM Plex Mono (Regular/Medium/SemiBold TTFs), SIL OFL 1.1; WOFF2 subsets of the same families are used by the design prototype (`design/assets/fonts/`).
- **Pieces:** "Papercut" by Nikolay Anzarov, CC BY 4.0; "Chessnut" (Classic) by Alexis Luengas, Apache 2.0; both rasterized to `assets/pieces/` from the Lichess piece collection.
- Perft positions and node counts follow the standard chess-programming reference set.

## License

No license has been selected for the original C-hess source code yet. Until one is added, the source is all rights reserved by default; please open an issue before redistributing it. Vendored and bundled third-party components remain under their own licenses: raylib (zlib), `nob.h` (public domain), fonts (SIL OFL 1.1), the Papercut piece set (CC BY 4.0), and the Chessnut piece set (Apache 2.0). See [vendor/README.md](vendor/README.md) and [assets/CREDITS.md](assets/CREDITS.md).
