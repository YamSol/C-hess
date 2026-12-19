# Architecture

## Goals

- Correct chess rules in a pure C11 core that is easy to test and reason about.
- Online multiplayer as the first-class V1 mode, with local hot-seat kept as a
  free test mode on the same engine and UI.
- No hidden allocations or undefined behavior in the rules core.
- A build that needs only a C compiler, with all dependencies pinned in-repo.
- A deliberate visual identity (Match Sheet), not a generic dashboard.

Out of scope for V1: engine/bot, accounts, ratings, spectators, tournament
clocks, variants, anti-cheat beyond host authority, and reconnect-after-drop.

## Layers

```text
main.c
  └─ app        screens, selection, local interaction, session orchestration
      ├─ chess  rules and game state (pure C11, no raylib, no malloc)
      ├─ online client session state machine (planned)
      │   ├─ protocol  bounded framing and message codecs (planned)
      │   └─ net       non-blocking TCP sockets (planned)
      └─ ui     raylib drawing, assets, layout, input polling
```

`chess` never includes raylib or networking headers. `ui` never decides rules.
The relay server is a separate executable built from `src/relay/` with
`src/protocol/` and `src/net/`; it contains no chess logic.

## Rules core (`src/chess/`)

- **Board:** 0x88 indexing. `a1 = 0`, `h1 = 7`, `a8 = 112`, `h8 = 119`.
  Off-board test is `(sq & 0x88) != 0`; `SQUARE_NONE` is `0x88`.
- **Pieces:** one byte. `0` is empty; otherwise `(color << 3) | type`, where
  type is `PAWN..KING`. Color and type are extracted with small macros.
- **Move:** `{ from, to, promo }`. Capture, en passant, castling, and double
  push are derived from the position when the move is applied, so there are no
  redundant flags to fall out of sync.
- **Position:** 128-byte board, side to move, castling bits, en passant square,
  halfmove clock, fullmove number, and incremental Zobrist hash. Small enough
  to copy by value.
- **Search-style move application:** `position_do_move` / `position_undo_move`
  with an `Undo` value holding prior rights, clocks, hash, and captured piece.
  Used by legal move generation and perft.
- **Game:** array of position snapshots (`CHESS_MAX_PLIES`, default 2048) plus
  metadata. Undo in local play is `count--`; repetition scans snapshots. Fixed
  capacity with an explicit error if exhausted.
- **Rules:** full legal move generation (pins, checks, castling through check,
  en passant edge cases, four promotion choices), checkmate, stalemate, and
  FIDE draw conditions. Draw state distinguishes claimable (threefold,
  50-move) from automatic (fivefold, 75-move, dead position).
- **API shape:** `movegen_legal(pos, out, cap) -> count`, `game_play(game, move)`
  validates membership in the legal list before mutating state. UI code never
  applies a move directly.
- **Support modules:** FEN parse/serialize for fixtures and snapshots; SAN
  generation for the move sheet; deterministic Zobrist keys with a fixed seed.

### Reliability gates

- Perft on the start position (depths 1–5) and standard test positions.
- `do_move` then `undo_move` restores a bit-identical position and hash.
- Incremental hash equals a hash recomputed from scratch after every test move.
- FEN parse/serialize round trip.
- Tests link only the core; no window or raylib needed.

## Online multiplayer

### Topology

- One small relay/rendezvous server, `chess-relay`, accepts outbound TCP
  connections from both players. No player needs to open a port.
- The host creates a room and receives a short code. The guest joins with that
  code. The relay pairs them and forwards framed messages between them.
- The relay is deliberately dumb: it validates framing and room membership,
  then forwards game frames opaquely. It does not generate moves or judge chess.

```text
Host (authoritative Game) <──TCP──> chess-relay <──TCP──> Guest (mirror Game)
```

For local development both clients and the relay can run on loopback.

### Authority model

- The host owns the authoritative `Game`, regardless of which color the host
  plays. The host can play white or black; rematches swap colors.
- The guest highlights legal moves locally with the core, but sends a
  `MoveRequest { expected_ply, from, to, promo }` instead of committing.
- The host checks `expected_ply == game.count` and whose turn it is, validates
  the move through `game_play`, applies it, and broadcasts a `Snapshot`. The
  snapshot carries the new FEN, ply, result, end reason, claimable draw,
  host color, and the SAN of the move just accepted. The guest mirrors that
  state. On join, rematch, or resync, the host sends a snapshot with an empty
  SAN; the guest then resets or keeps its local move sheet.
- On any other state change (claim, agreement, resignation) the host also
  broadcasts a `Snapshot` with an empty SAN. The guest never needs to trust its
  own repetition/draw history.
- Rejected requests return `MoveRejected { expected_ply, reason }` and leave the
  host's game untouched.
- This is casual-play trust: the host can cheat because it owns the game. There
  are no accounts, ratings, or wagers in V1, so that is acceptable.

### Transport and framing

- TCP, non-blocking sockets, polled once per frame from the single-threaded
  main loop. No blocking reads, no UI stalls, and no networking threads in V1.
- Windows uses Winsock2 (`ws2_32`, `bcrypt` for room-code randomness); a POSIX
  backend sits behind the same interface. Only the `net` module knows socket
  APIs.
- `src/net/conn` adds a bounded outgoing queue (64 KB) and an incremental frame
  decoder that handles partial reads and coalesced frames. A slow peer is
  disconnected rather than allowed to grow memory without limit.
- Frame header (8 bytes, big-endian integers):

  | Field     | Size | Notes                                      |
  |-----------|------|--------------------------------------------|
  | `magic`   | 2    | ASCII `CH`                                 |
  | `version` | 1    | Protocol version, starts at 1              |
  | `kind`    | 1    | Message kind                               |
  | `length`  | 4    | Payload byte count, capped at 2048         |

- Every payload is decoded with explicit length checks; no field is trusted.
  Malformed, oversized, or wrong-version frames close the connection.
- Kind ranges:
  - `0x01..0x1F`: session control interpreted by the relay (`Hello`,
    `CreateRoom`, `JoinRoom`, `RoomCreated`, `Joined`, `PeerLeft`, `Error`,
    `Ping`, `Pong`).
  - `0x20..0x3F`: game messages forwarded opaquely between paired peers
    (`Snapshot`, `MoveRequest`, `MoveRejected`, `ResyncRequest`, `ClaimDraw`,
    `Resign`, `DrawOffer`, `DrawResponse`, `RematchRequest`,
    `RematchResponse`).
- Room codes are six characters from an unambiguous 32-character alphabet
  (no `0/O/1/I`), generated by the relay from an OS CSPRNG and checked for
  collisions. Unfilled rooms expire after 10 minutes; filled rooms are removed
  when either peer leaves, and the remaining peer receives `PeerLeft`.
- The relay never parses game payloads. It enforces framing, HELLO-before-
  anything ordering, room membership, and a 64-client cap.

### Client session flow

```text
MENU ──> HOST_LOBBY (show code, wait) ──> TABLE_HOST
  │                                        (authoritative Game)
  ├──> JOIN_LOBBY (enter code, wait) ────> TABLE_GUEST
  │                                        (mirrored Game, pending flag)
  └──> LOCAL_TABLE (hot-seat, same UI) ──> TABLE_LOCAL
```

- In `TABLE_GUEST`, the board is locked while a move request is pending. A
  rejection or timeout clears the pending flag and shows a short notice.
- `TABLE_HOST` only accepts moves from the guest when it is the guest's turn.
- Resign and draw offers are explicit messages with accept/decline responses.
  Online undo is not part of V1; local play keeps undo.
- A disconnect ends the online table with a clear notice and returns to the
  menu. Reconnecting to an in-progress game is deferred.

### Online test strategy

- Protocol codec unit tests: round-trip every message, truncated frames,
  oversized frames, wrong version, garbage lengths.
- Loopback integration test: an in-process relay on an ephemeral port with real
  loopback sockets covers HELLO, room creation/join, room-full/not-found,
  opaque forwarding, peer-left, re-create, and protocol-error disconnect.
- No external network dependency in the test suite.

## UI

- Fixed 1280x800 canvas. `main.c` owns the window and allocates `App` once;
  `ui_create` / `ui_destroy` own all fonts, textures, and other GPU resources.
- `ui` polls raw input into a neutral `UiInput`; `app` turns it into actions.
- Screens: menu (implemented), host lobby, join lobby, table (planned). The
  table reuses the editorial grid: board diagram on the left, match sheet with
  players, turn, SAN move list, status, and actions on the right.
- Assets are pre-rasterized PNGs and TTFs loaded from `assets/` next to the
  executable. Missing assets fail loudly instead of drawing placeholders.
- Identity: Match Sheet. Paper `#F2EADB`, ink `#1C1A16`, vermilion `#C5482F`,
  sage `#7F8A6B`; DM Serif Display for masthead and headings, IBM Plex Mono for
  labels, notation, and controls.

## Build

- `Makefile` is a thin launcher: it builds `nob` and forwards targets.
- `nob.c` owns compiler flags, sources, linking, asset staging, and tests.
- `./nob` builds debug; `./nob run` builds and launches; `./nob release` builds
  optimized; `./nob test` builds and runs headless tests; `./nob relay` builds
  `build/relay/chess-relay`; `./nob run-relay` builds and starts it; `./nob
  clean` clears `build/`. Extra arguments after `run` or `run-relay` are passed
  to the program (`./nob run-relay --port 7777`).
- Debug flags: `-std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion
  -Wstrict-prototypes -Wmissing-prototypes -O0 -g3`.
- Raylib is statically linked from `vendor/raylib/lib/libraylib.a`; Windows
  system libraries (`opengl32`, `gdi32`, `winmm`; later `ws2_32`) are listed in
  one place in `nob.c`.

## Milestones

1. **Done:** build bootstrap, vendored raylib/fonts, Match Sheet menu shell.
2. **Done:** rules core: types, position, FEN, attacks, legal move generation,
   make/unmake, Zobrist, perft suite green. Headless only.
3. **Done:** game layer: snapshots, statuses, claimable/automatic draws, SAN,
   tests.
4. **Done:** transport and protocol: `net`, framing, message codecs, relay
   server, and loopback integration tests.
5. **Next:** online client: host/guest lobbies, request/accept flow, snapshots,
   resign/draw/rematch, disconnect handling.
6. **Table UI:** piece sprites, legal-target marks, promotion picker, move
   sheet, result state, animations.
7. **Polish:** sound, packaging, release build, optional engine later in
   `src/engine/` on top of the same core.
