# Architecture

This document describes what is actually implemented in C-hess today: the rules core, game layer, wire protocol, transport, relay, online client session, raylib client, and build. For the UX redesign in progress, see [design.md](design.md). For verification details, see [testing.md](testing.md).

## Goals and principles

- **Correct chess rules in a pure C11 core.** No raylib, no networking, no malloc, no global game state.
- **Online first.** Host-authoritative play over a small self-hostable relay is a V1 requirement, not an add-on.
- **No hidden failure modes.** Bounded buffers, explicit error returns, strict warning flags, and checked lengths on every wire field.
- **Only a C compiler is required to build.** raylib, the build system, fonts, and piece art are pinned in-repo.
- **UI never decides rules.** The client renders state and sends intent; only `src/chess` validates and mutates a game.
- **Copy proven UX, do not invent it.** The interface follows the simplified Lichess-style prototype in `design/`; the earlier editorial "Match Sheet" direction was retired and removed.

Out of scope for V1: engine/bot, accounts, ratings, matchmaking pool, spectators, tournaments, variants, analysis board, reconnect-after-drop, TLS/anti-cheat.

## System map

```mermaid
flowchart LR
    subgraph Client["C-hess instance (C11 + raylib)"]
        UI["ui/ — draw, layout, assets, input polling"] --> APP["app — screens, selection, embedded relay lifecycle"]
        APP --> CORE["chess/ — position, movegen, SAN, game"]
        APP --> ONLINE["online — host/guest session"]
        APP --> RELAY["relay/ — rooms, pairing, opaque forwarding"]
        ONLINE --> CORE
        ONLINE --> CONN["net/conn — framed, non-blocking connection"]
        CONN --> NET["net/ — Winsock2/POSIX TCP"]
        CONN --> PROTO["protocol/ — frames + typed messages"]
    end

    PEER["Second C-hess instance"]

    ONLINE <-->|"framed TCP"| RELAY
    RELAY <-->|"framed TCP"| PEER
```

One executable and one test binary are built:

| Binary | Sources | Purpose |
|---|---|---|
| `build/{debug,release}/chess.exe` | `src/main.c`, `app.c`, `ui/`, `online.c`, `relay/relay.c`, `chess/`, `protocol/`, `net/`, raylib | Desktop client (local table, host, guest) and room relay (embedded when hosting on loopback, or headless via `--relay`) |
| `build/tests/chess_tests.exe` | `tests/`, `chess/`, `protocol/`, `net/`, `relay/relay.c`, `online.c` (no raylib) | Headless regression suite |

Dependency rules:

- `src/chess/` includes only `src/chess/` headers and the C standard library.
- `src/protocol/` has no chess, socket, or UI dependency.
- `src/net/` is the only place that includes Winsock2/POSIX socket headers.
- `src/relay/` uses `protocol` + `net`; it contains no chess rules and is compiled into both the client and the test binary.
- `src/online.c` is UI-independent and is tested without raylib.
- `src/ui/` is the only layer that includes `raylib.h`.
- `src/app.c` uses neutral `UiInput`/`UiAction` types from `ui.h`; rendering code never mutates `Game`.

## Rules core (`src/chess/`)

### Data model (`types.h`)

- **0x88 board:** `sq = rank * 16 + file`, `a1 = 0`, `h1 = 7`, `a8 = 0x70`, `h8 = 0x77`. Valid iff `(sq & 0x88) == 0`; `SQUARE_NONE = 0x88`. All 64 squares have `SQ_*` constants.
- **Color:** `ChessColor` (`uint8_t`): `CHESS_WHITE = 0`, `CHESS_BLACK = 1`. Named `ChessColor` to avoid colliding with raylib's `Color`.
- **Piece:** one byte. `0` empty; otherwise `(color << 3) | type`, with `PAWN=1 .. KING=6`. Helpers: `PIECE_MAKE`, `PIECE_TYPE`, `PIECE_COLOR`, `PIECE_IS`.
- **Move:** `{ Square from; Square to; PieceType promo; }`. `promo` is `PIECE_NONE` or `KNIGHT/BISHOP/ROOK/QUEEN`. Capture, en passant, castling, double push, and rook relocation are derived from `Position` in `position_do_move`; there are no redundant flags to fall out of sync.
- **Capacity:** `CHESS_MAX_MOVES = 512` (legal max 218; room for pseudo-legal list), `CHESS_MAX_PLIES = 2048`, `CHESS_FEN_CAP = 128`.
- **Position:** `Piece board[128]`, incremental Zobrist `hash`, halfmove/fullmove clocks, en passant square, side to move, 4-bit castling rights. About 144 bytes; copied by value in search, movegen, and snapshots.
- **Game:** `GamePly plies[2049]` where each ply holds `Position`, repetition key, and last `Move`; plus `count`, `result`, `end_reason`. About 330 KB; callers allocate on heap or static storage. Current position is `plies[count].pos`.

### Position operations (`position.c`)

- `position_start`, `position_from_fen`, `position_to_fen` (clocks optional on input, defaulting to 0/1). FEN validation checks eight ranks/files, legal piece characters, exactly one king per side, no pawns on back ranks, castling rights consistent with kings/rooks on home squares, and en passant rank plus the double-pushed pawn behind it.
- `position_compute_hash` / `position_recompute_hash`: deterministic SplitMix64 Zobrist tables (fixed seed) over piece-square, castling rights, en passant file, and side to move.
- `position_find_king`, `position_is_square_attacked`, `position_in_check`: pawn, knight, king, rook/queen, bishop/queen attack detection using 0x88 offsets/rays.
- `position_do_move(pos, move, undo)` returns `false` without mutating on invalid preconditions (no own piece, own-piece capture, king capture, wrong promotion, invalid en passant). It updates pieces, castling rights via a 128-entry mask (king/rook home squares), clocks, en passant square (set only when an enemy pawn is adjacent to the double push), side, and incremental hash. `position_undo_move` restores pieces (including castling rook and en passant capture), hash, clocks, rights, and side exactly.
- Zobrist en passant file is hashed whenever `Position.ep` is set. Repetition equality is handled in the game layer: `game_repetition_key(pos)` recomputes the hash with `ep = SQUARE_NONE` when no **legal** en passant capture exists, so a pinned/unusable en passant target does not create a distinct position.

### Legal move generation (`movegen.c`)

- Pseudo-legal generation: pawn pushes/double pushes/captures/en passant with four promotion choices, knights, bishops, rooks, queens, king moves, and castling.
- Castling generation requires rights, king and rook on home squares, empty path, king not in check, and transit square not attacked; the destination square is validated by the general legality filter.
- `movegen_legal(pos, out, cap)` applies each pseudo move to a working copy, rejects it if the mover's king is attacked, and returns the total legal count (writes up to `cap` entries; pass `CHESS_MAX_MOVES` to never drop moves).
- Non-king moves keep the original king square; king moves and castling use `to` as the new king square.

### SAN (`san.c`)

`san_format(pos, move, out, cap)` assumes legality and formats castling (`O-O`, `O-O-O`), pawn moves/captures/promotions, piece letters, file/rank/both disambiguation by scanning legal alternatives, and `+`/`#` suffixes using the resulting position's check status and legal reply count. Buffer overflow returns `false`.

### Game layer (`game.c`)

- `game_init` / `game_init_fen` initialize `plies[0]`, compute its repetition key, and evaluate automatic terminal states (checkmate/stalemate can already exist in a supplied FEN).
- `game_play(game, move)` rejects ended games and full history, regenerates the legal list, requires an exact `(from, to, promo)` match, applies the move to the next snapshot, computes the repetition key, increments `count`, and updates automatic terminal state.
- **Automatic endings** (evaluated in this order after move count): checkmate (winner is the side that just moved), stalemate (draw), insufficient material, 75-move rule (`halfmove_clock >= 150`), fivefold repetition. Checkmate on the 150th halfmove therefore beats the automatic draw.
- **Claimable draws** are exposed separately via `game_claimable_draw`: 50-move rule (`halfmove_clock >= 100`) and threefold repetition, in that priority. `game_claim_draw` turns the claim into a draw result.
- **Insufficient material:** no pawns/rooks/queens and either at most one minor piece total, or any number of bishops (≥2) all on the same square color. K+NN vs K and opposite-colored bishop endings remain playable.
- **Repetition counting:** `game_repetition_key` values are compared backwards from the current ply to the last irreversible move (`halfmove_clock == 0`, inclusive). Threshold is 3 for a claim and 5 for automatic draw.
- **Other outcomes:** `game_agree_draw`, `game_resign(game, color)`. `game_undo` pops one ply and clears result/end reason (local use only; the online protocol has no undo).
- `game_legal_moves` returns 0 once a result is set. `game_ply_san` formats the SAN for any ply using the position before it. Result/end-reason text accessors feed the UI.

## Protocol (`src/protocol/`)

### Frame format

```
offset  size  field
0       2     magic = "CH" (0x43 0x48)
2       1     version = 1
3       1     kind
4       4     payload length, big-endian uint32
8       N     payload (N <= 2048)
```

- Header is 8 bytes; `PROTOCOL_FRAME_CAP = 2056`.
- `protocol_frame_encode` validates payload/capacity; `proto_buffer_parse` handles partial and coalesced frames, rejects bad magic/version or length > 2048, and preserves incomplete bytes.
- Decoders reject wrong lengths, trailing bytes, out-of-range colors/results/reasons, invalid room-code characters, invalid squares (≥128), and invalid promotion codes (`promo` may be 0 or 2–5).
- `ProtoFrame` holds a 2048-byte payload inline; it is passed by pointer.

### Message kinds

Session control (`0x01–0x1F`), interpreted by the relay:

| Kind | Value | Direction | Payload | Meaning |
|---|---|---|---|---|
| `HELLO` | 0x01 | C→S | empty | Must be the first frame; marks the connection ready |
| `CREATE_ROOM` | 0x02 | C→S | empty | Ask for a new room |
| `JOIN_ROOM` | 0x03 | C→S | 6-byte code | Join a waiting room |
| `ROOM_CREATED` | 0x04 | S→C | 6-byte code | Room code assigned; host waits |
| `JOINED` | 0x05 | S→C | 6-byte code + role u8 | Sent to both peers; role 1 = host, 2 = guest |
| `PEER_LEFT` | 0x06 | S→C | empty | The other peer disconnected; room closed |
| `ERROR` | 0x07 | S→C | u8 code | Relay-level failure (see codes below) |
| `PING` | 0x08 | C→S | empty | Optional client liveness probe |
| `PONG` | 0x09 | S→C | empty | Relay response to `PING` |

Game messages (`0x20–0x3F`), forwarded opaquely by the relay after pairing:

| Kind | Value | Direction | Payload | Meaning |
|---|---|---|---|---|
| `SNAPSHOT` | 0x20 | host→guest | see below | Authoritative state after any accepted change |
| `MOVE_REQUEST` | 0x21 | guest→host | `u32 expected_ply, u8 from, u8 to, u8 promo` (7 bytes) | Guest asks to play a move |
| `MOVE_REJECTED` | 0x22 | host→guest | `u32 expected_ply, u8 reason` (5 bytes) | Request refused; host game unchanged |
| `RESYNC_REQUEST` | 0x23 | guest→host | empty | Guest asks for a fresh snapshot |
| `CLAIM_DRAW` | 0x24 | guest→host | empty | Guest claims a 50-move/threefold draw |
| `RESIGN` | 0x25 | guest→host | empty | Guest resigns |
| `DRAW_OFFER` | 0x26 | both | empty | Offer a draw |
| `DRAW_RESPONSE` | 0x27 | both | `u8 accept` (0/1) | Declination by either side, or guest acceptance |
| `REMATCH_REQUEST` | 0x28 | both | empty | Ask for a rematch after game over |
| `REMATCH_RESPONSE` | 0x29 | both | `u8 accept` (0/1) | Declination by either side, or guest acceptance |
| `CLOCK_UPDATE` | 0x2A | host→guest | `u32 white_ms, u32 black_ms, u8 running` (9 bytes) | Authoritative remaining time; running = 0 white, 1 black, 2 stopped |
| `CHAT` | 0x2B | both | `u8 kind`; quick: `u8 quick_id` (0–4); text: `u8 len + bytes` (≤160) | Quick phrase (`GG/WP/TY/GTG/BYE`) or sanitized text |
| `MOVE_HINT` | 0x2C | host→guest | `u8 from, u8 to` (2 bytes) | Last move squares for guest highlight/preview history |

`SNAPSHOT` payload:

```
u32 ply            game->count
u8  host_color     0 white, 1 black
u8  result         0 none, 1 white wins, 2 black wins, 3 draw
u8  end_reason     GameEndReason value (0..10, including GAME_END_TIMEOUT=10)
u8  claimable      GameEndReason value: 0, 6 (fifty-move), or 7 (threefold)
u16 fen_length
u8  last_san_length
u8  fen[fen_length]           not NUL-terminated on the wire
u8  last_san[last_san_length] not NUL-terminated on the wire
```

- `last_san` is non-empty only when the snapshot follows an accepted move. State-only changes (draw agreement, claim, resignation, rematch reset) send an empty `last_san`.
- `fen` is validated with `position_from_fen` before a guest applies it. `last_san_length > 0` is required to append a move to the guest's sheet.
- After a snapshot that carries `last_san`, the host also sends `MOVE_HINT` with that move's from/to squares; `CLOCK_UPDATE` follows every snapshot and is re-sent every 0.5 s while the clock runs.
- Chat text is sanitized on receipt (control chars stripped, whitespace collapsed, capped at 160 bytes); the relay forwards chat and hints opaquely.

**Error codes (`ERROR.payload`):** `1 BAD_FRAME`, `2 BAD_VERSION`, `3 ROOM_NOT_FOUND`, `4 ROOM_FULL`, `5 NOT_IN_ROOM`, `6 ALREADY_IN_ROOM`, `7 SERVER_FULL`, `8 PROTOCOL`, `9 INTERNAL`, `10 ROOM_EXPIRED`.

- Currently the relay sends `ROOM_NOT_FOUND`, `ROOM_FULL`, `ALREADY_IN_ROOM`, `NOT_IN_ROOM`, `SERVER_FULL`, `PROTOCOL`, `INTERNAL`, `ROOM_EXPIRED`. Malformed framing or wrong version closes the connection rather than sending `BAD_FRAME`/`BAD_VERSION`.
- Unknown session kinds, duplicate `HELLO`, or any session message before `HELLO` trigger `fail_and_close(PROTO_ERR_PROTOCOL)`: the peer gets one `ERROR` frame and the connection is then closed after flushing.

**Move rejection reasons:** `1 STALE_PLY` (guest's expected ply ≠ host's), `2 ILLEGAL` (not in legal list), `3 GAME_OVER`, `4 NOT_YOUR_TURN` (host's turn), `5 INTERNAL` (defined, not currently emitted). On `STALE_PLY` the guest automatically sends `RESYNC_REQUEST` and awaits a snapshot.

**Room codes:** six characters from `ABCDEFGHJKLMNPQRSTUVWXYZ23456789` (32 symbols, no `I/O/0/1`). The relay generates codes with `BCryptGenRandom` on Windows (`/dev/urandom` on POSIX); because the alphabet size is 32, `byte & 31` is unbiased. Codes are checked for collisions across active rooms.

## Transport and framing (`src/net/`)

### `net.c`

- `net_init` / `net_shutdown`: idempotent Winsock 2.2 startup/cleanup on Windows; no-ops on POSIX. `online` and `relay` call `net_init` before using sockets.
- `net_tcp_listen_at(host, port, backlog, &sock)`: IPv4 listener, non-blocking; `host == NULL` binds all interfaces (`AI_PASSIVE`), otherwise the given address. `net_tcp_listen` wraps it with `NULL`. On Windows it sets `SO_EXCLUSIVEADDRUSE` so a second socket cannot bind a port that is already listening; on POSIX it uses `SO_REUSEADDR`. `net_socket_port` queries an ephemeral port.
- `net_tcp_accept`: non-blocking accept, sets non-blocking mode and `TCP_NODELAY`.
- `net_tcp_connect_start(host, port)`: synchronous name resolution (`getaddrinfo`), then non-blocking `connect` on the first usable address; returns `NET_SOCKET_INVALID` on resolution/socket failure. `net_connect_poll` uses zero-timeout `select` and `SO_ERROR` to report `NET_OK`, `NET_WOULD_BLOCK`, or `NET_ERROR`.
- `net_send` / `net_recv`: non-blocking, map would-block and closed conditions into `NetResult`; `net_close` is idempotent.
- POSIX equivalents are implemented under `#else` but are not covered by the Windows test runs.

### `conn.c` — framed connection

`Conn` (~74 KB, embed in heap/static objects) owns:

- a `ProtoBuffer in` (8,200 bytes) for incremental frame parsing;
- `uint8_t out_data[65536]` with `out_start`/`out_count` for queued output;
- the socket handle and an `open` flag.

Operations:

- `conn_send` frames `(kind, payload)`; `conn_send_empty`; `conn_send_wire` queues an already-encoded wire buffer (used by `online.c`'s typed protocol encoders). If the bounded queue lacks room, `conn_send*` returns `false` and the caller treats the peer as gone.
- `conn_flush` sends until the queue is empty (`CONN_OK`), would block (`CONN_AGAIN` with pending bytes), or the peer closes/errors.
- `conn_receive` parses at most one frame per call; it reads only when the parser reports an incomplete frame, returns `CONN_AGAIN` when the socket would block, and `CONN_CLOSED`/`CONN_ERROR` otherwise.
- There is no blocking read/write, no networking thread, and no per-peer memory growth: one slow/stalled peer hits the 64 KB cap and is dropped.

## Relay (`src/relay/`)

The relay is compiled into `chess.exe` and can run in two ways:

- **Embedded in a player instance.** When the user clicks **Open room** and the configured relay host is IPv4 loopback (`127.0.0.0/8` or `localhost`), `app.c` probes the address. If nothing accepts connections there, it creates a loopback-only `Relay` via `relay_create_local` (listening on `127.0.0.1` only, avoiding a firewall prompt and public exposure) on the configured port and polls it from the client frame loop; if another instance already listens there, it simply connects to it. This lets two or more C-hess instances on one PC play with zero setup.
- **Relay-only.** `chess.exe --relay [--port 0-65535]` (default `7777`) skips the window, creates a non-blocking IPv4 listener on all interfaces (`relay_create`), and loops `relay_poll(relay); relay_sleep_ms(5);` until Ctrl+C/SIGTERM, then closes all sockets.

`relay_host_is_loopback(host)` and `relay_parse_port(text, &port)` (strict `1..65535`) decide whether embedding applies; IPv6 `::1` is recognized by the helper but not auto-hosted because the listener is IPv4-only. `relay.c` is also compiled into the test binary so the loopback tests can drive an in-process relay on an ephemeral port.

State and limits:

- `RELAY_MAX_CLIENTS = 64`, `RELAY_MAX_ROOMS = 64`, listen backlog 32.
- Each client: `Conn`, `hello`, `closing`, `room` index, `connected_at`.
- Each room: `active`, `code[7]`, `host` slot, `guest` slot (`-1` until joined), `created_at`.
- Unfilled rooms expire after `RELAY_UNFILLED_TIMEOUT_SECONDS = 600`; the host gets `ERROR ROOM_EXPIRED` and is disconnected after the error flushes.
- A connection that never sends `HELLO` is dropped after `RELAY_PRE_HELLO_TIMEOUT_SECONDS = 15`.
- After `HELLO`, a client that never creates/joins a room is not reaped on a timer; there is no server-side heartbeat. This is a known hardening gap for public deployments.

Per-poll behavior (`relay_poll`):

1. Accept every pending connection; if no free slot, accept and immediately close it. (The `SERVER_FULL` error is sent only when `CREATE_ROOM` cannot allocate a room, not when the client table is full.)
2. For each open client:
   - flush queued output; on close/error, disconnect; if `closing` and the queue is empty, reset the slot;
   - drop clients that have not sent `HELLO` within 15 s;
   - read and handle frames until `CONN_AGAIN`; a parse error disconnects;
   - flush responses immediately so handshakes can complete in one poll.
3. Expire unfilled rooms.

Frame handling:

| State/kind | Behavior |
|---|---|
| `HELLO` | Empty payload and not already hello → mark hello; otherwise `fail_and_close(PROTOCOL)` |
| Any non-`HELLO` before hello | `fail_and_close(PROTOCOL)` |
| `PING` | Empty payload → `PONG`; send failure drops client |
| `CREATE_ROOM` | Empty payload; reject if already in a room (`ALREADY_IN_ROOM`); fail if no free room (`SERVER_FULL`) or CSPRNG fails (`INTERNAL`); create room and reply `ROOM_CREATED(code)` |
| `JOIN_ROOM` | Decode 6-byte code; validate; reject if already in room (`ALREADY_IN_ROOM`), code not found (`ROOM_NOT_FOUND`), or room already has a guest (`ROOM_FULL`); pair and send `JOINED` to host then guest |
| Game kind | Must be paired; forward frame to the peer with `conn_send`; if forwarding fails, drop the peer (which closes the room and sends `PEER_LEFT` to the sender) |
| Anything else | `fail_and_close(PROTOCOL)` |

Room semantics:

- One guest per room; the host slot stays fixed for the room's lifetime.
- When either peer disconnects, leaves, or its queue overflows, the room is deactivated immediately, both slots' `room` links are cleared, and the remaining peer gets `PEER_LEFT` (if its connection is still open and not closing). The remaining peer can then create or join another room without reconnecting.
- The relay does not interpret game payloads beyond frame bounds. Malformed/oversized frames close the connection at the `Conn` layer.
- The relay currently sends `ERROR` then sets `closing`, stops reading, and closes after queued bytes flush.

## Online client session (`src/online.c`)

`OnlineSession` (~1 MB, heap via `online_create`, one per client) embeds the `Conn`, guest mirror (`GuestView`), host `Game`, guest per-ply `Position` snapshots (`history[2049]` + valid/move-hint arrays), bounded chat log (64 entries × 161 bytes), clock state, and all interaction state. It is raylib-free.

### States

| State | Meaning |
|---|---|
| `ONLINE_IDLE` | No socket; initial/reset |
| `ONLINE_CONNECTING` | TCP connect in progress or lobby handshake (`HELLO` + create/join) sent, waiting for `ROOM_CREATED`/`JOINED` |
| `ONLINE_HOST_WAITING` | Room code issued, waiting for guest |
| `ONLINE_HOST_PLAYING` | Paired; host owns authoritative `Game` |
| `ONLINE_GUEST_PLAYING` | Paired; guest mirrors `Snapshot`s; may still be awaiting the first snapshot |
| `ONLINE_FAILED` | Connection closed/rejected; `online_message` explains why; `online_poll` becomes a no-op until `online_reset` |

Internal `ConnectIntent` remembers whether a connecting client is creating a room or joining. `online_host` requires `WHITE`/`BLACK`, resolves/connects, then sends `HELLO` + `CREATE_ROOM`. `online_join` validates the code locally before connecting, then sends `HELLO` + `JOIN_ROOM`. `online_reset` closes the pending/connected socket and clears all state; `online_destroy` frees the session. `net_init()` is called on each new connection attempt so the client works without a relay having been created in the same process.

`online_poll` pumps the connect, flushes, drains every complete frame, handles it, and flushes responses. It never blocks.

### Host behavior

- On `JOINED` with `ROLE_HOST`: initializes a fresh `Game`, clears flags/chat, resets the 60 s clock (`host_clock_reset`), enters `HOST_PLAYING`, and broadcasts the initial snapshot (which is followed by `CLOCK_UPDATE`).
- **Clock:** host-authoritative, base 60,000 ms, no increment. `host_clock_advance` deducts elapsed time from the side to move on each frame's `online_poll` and before any host move/request; at zero it calls `game_timeout`, stops the clock, and broadcasts a timeout snapshot + clock update. `host_broadcast_snapshot` sets the running side to the new position's side to move (or stops it on a terminal result), resets the tick base, and sends `CLOCK_UPDATE` after every snapshot; `online_poll` also re-sends the clock every 0.5 s while running. `online_clock_remaining_ms` returns host remaining directly; guest interpolates from receive time.
- `online_local_play` (host): advances the clock, requires host's turn, not ended, history space; confirms legality before declining a pending opponent draw offer; applies via `game_play`; clears draw flags if the game ended; broadcasts a snapshot with the SAN of the new move. Returns false if the move was not applied or the broadcast failed.
- Incoming `MOVE_REQUEST`: advances the clock (flags if needed), validates `game.result == NONE` (`GAME_OVER`), `expected_ply == game.count` (`STALE_PLY`), `side_to_move != host_color` (`NOT_YOUR_TURN`), then `game_play` (`ILLEGAL`). Accepted moves broadcast a snapshot with `last_san` followed by `MOVE_HINT` and `CLOCK_UPDATE`; rejections send `MOVE_REJECTED` only.
- Incoming `RESYNC_REQUEST`: broadcast a state-only snapshot.
- Incoming `CLAIM_DRAW`: only if it is the guest's turn and `game_claim_draw` succeeds; broadcast a snapshot either way (the guest clears pending state on the snapshot).
- Incoming `RESIGN`: `game_resign(game, guest_color)` if the game is ongoing, then broadcast.
- `DRAW_OFFER` / `REMATCH_REQUEST`: if the host already has its own offer/request pending, treat the peer's matching message as acceptance (draw agreement or rematch reset); otherwise set `draw_offered_to_local` / `rematch_offered_to_local`. Stale offers/requests received after the game ended (or while it is ongoing for rematches) are ignored.
- `DRAW_RESPONSE` / `REMATCH_RESPONSE`: decode `accept`; only act if a local offer/request is pending. Accepting a draw calls `game_agree_draw` and broadcasts. Accepting a rematch calls `host_start_rematch`.
- `host_start_rematch`: flips `host_color`, clears all offer/request flags and the chat log, re-initializes a normal starting game, resets the clock to 60 s each with White running, and broadcasts a ply-0 snapshot followed by `CLOCK_UPDATE`.
- `MOVE_HINT` after a snapshot: when `last_san` is non-empty, the host encodes the move at `game.plies[count]` and sends the two-square hint after the snapshot frame.
- Host local actions: `online_local_offer_draw`, `online_local_respond_draw` (accept applies agreement immediately and broadcasts; decline sends `DRAW_RESPONSE{0}`), `online_local_claim_draw` (only on host's turn), `online_local_resign`, `online_local_request_rematch`, `online_local_respond_rematch` (accept resets immediately), `online_local_request_resync` (broadcast snapshot). A local move automatically declines any pending draw offer from the guest by sending `DRAW_RESPONSE{0}` before applying the move.
- Chat: `online_local_send_chat_quick` / `online_local_send_chat_text` sanitize text, send `CHAT`, and append locally; incoming `CHAT` from the guest appends as opponent text; the log keeps the latest 64 messages and clears on join/rematch/reset.

### Guest behavior

- On `JOINED` with `ROLE_GUEST`: enter `GUEST_PLAYING`, set `awaiting_snapshot`, clear the view. First usable state arrives with the host's snapshot.
- Guest mirror (`GuestView`): `Position pos`, `ply`, `host_color`, `result`, `end_reason`, `claimable`, `valid`, SAN history ring-style fixed array (`char sans[2048][16]`), `san_count`, `san_base_ply`. The session also stores guest per-ply `history[ply]`/`history_valid[ply]` (Position snapshots) and `move_from/to/valid[ply]` (from `MOVE_HINT`) for preview navigation; on receipt, `ply == 0` clears both, backward jumps clear entries above the new ply, and `history[ply]` stores the parsed FEN position.
- Applying a snapshot:
  - decodes and validates fields (`end_reason <= GAME_END_TIMEOUT`, `claimable ∈ {NONE, FIFTY, THREEFOLD}`, FEN parses);
  - history update:
    - first snapshot: clear history, `base = ply`;
    - `ply == 0`: clear history, `base = 0`;
    - `ply == old_ply + 1`: append `last_san` if present (capacity permitting);
    - `ply == old_ply`: state-only update, keep history;
    - `ply > old_ply`: skipped ahead (resync) → clear history, `base = ply`;
    - `ply < old_ply`: keep prefix if `ply >= base`, else clear and set `base = ply`;
  - sets mirror fields, `move_pending = false`, `awaiting_snapshot = false`, clears the notice;
  - when result becomes non-NONE, clears draw flags; when a previous terminal result returns to `NONE`, treats it as a rematch and clears draw/rematch flags, chat log, clock (until the next `CLOCK_UPDATE`), and history/move-hint arrays.
- `CLOCK_UPDATE` (guest): decodes remaining ms for both sides and running side; stores the values plus local receive time `clock_last_tick`; `online_clock_remaining_ms` subtracts elapsed time for the running side locally. The guest never declares a flag; it waits for the host's timeout snapshot.
- `MOVE_HINT` (guest): decodes from/to squares and records them at the current `view.ply`; `online_last_move` and `online_move_at` read host `Game` moves on the host side and hint arrays on the guest side.
- `CHAT` (guest): decoded with the same validation as the host; quick ids resolve via `protocol_chat_quick_text`, text is sanitized before appending. Malformed chat/hint/clock frames fail the session with a clear message.
- `online_local_play` (guest): requires valid mirror, ongoing game, not awaiting snapshot, no move pending, and `side_to_move == host_color ^ 1`; confirms the move is in `movegen_legal(&view.pos)`. A local move declines a pending host draw offer with `DRAW_RESPONSE{0}`. Sends `MOVE_REQUEST { view.ply, from, to, promo }` and sets `move_pending`; the UI is locked until a snapshot or rejection arrives.
- `MOVE_REJECTED`: clears `move_pending`, sets notice from `protocol_reject_text`; on `STALE_PLY`, sends `RESYNC_REQUEST` and sets `awaiting_snapshot`.
- `RESIGN` / `CLAIM_DRAW` / accepted draw response / accepted rematch response / resync request: set `awaiting_snapshot` so the board is locked until the host's snapshot arrives.
- Guest local actions: offer draw (forbidden while another offer is pending or offered), respond to draw (accept sets awaiting snapshot; decline sends `{0}`), claim draw (requires local turn, not awaiting, not move pending, and claimable 50-move/threefold), resign, request rematch (only after game over), respond to rematch (accept sends `{1}` and awaits snapshot; decline sends `{0}`), request resync.
- Simultaneous offers: if the guest already has `draw_offer_pending`/`rematch_pending` when a host offer/request arrives, the guest sends an accepting response and awaits the host's snapshot.

### Shared helpers and accessors

- `send_wire` fails the session (`fail_with`) on encoding or queue failure; `fail_with` closes sockets, clears in-flight flags, sets `ONLINE_FAILED`, and copies a message. `set_notice` only updates the message.
- Accessors unify host/guest: `online_position`, `online_position_at`, `online_ply`, `online_result`, `online_end_reason`, `online_claimable_draw`, `online_legal_moves`, `online_local_can_move`, SAN (`online_san_count`, `online_san_first_ply`, `online_san_at`), `online_last_move` / `online_move_at` (host `Game`, guest hints), `online_clock_active`, `online_clock_running_color`, `online_clock_remaining_ms`, chat accessors (`online_chat_count`, `online_chat_at`), pending/offer flags, local/host color, room code, message. `online_local_color` is `host_color` for host roles and `host_color ^ 1` for guests.
- Local SAN covers plies `1..game.count`; guest SAN starts at `san_base_ply + 1` and may be empty after a resync jump. Full history is not sent on resync; guest preview works for plies whose snapshot/hint was received.

### Known protocol/session gaps

- No undo/takeback request, no reconnect/resume, no spectators, no draw claim "by intended move" (only when the position has already appeared / clock already reached the threshold), no configurable time control or increment.
- A malicious guest can send arbitrary frames; the host rejects invalid moves/states but does not rate-limit messages (chat text is bounded/sanitized but not rate-limited). A stalled host stalls its guest.
- The host can cheat by design (including self-selecting color for a Random room); see trust model.

## Desktop client (`src/app.c`, `src/ui/`)

The raylib client is single-threaded and fixed at **1280×800**. `main.c` seeds `rand` for the Random host color, parses the command line (`--relay`, `--port`, `--help`), runs relay-only mode when asked, and otherwise initializes the window (resizable flag is not set), calls `SetExitKey(KEY_NULL)` so Escape cancels UI state instead of closing, resolves `settings.cfg` next to the executable, creates `Ui`, heap-allocates `App` once with `calloc`, and runs `app_update` / `ui_draw` until `WindowShouldClose` or `app->should_close`. It calls `net_shutdown()` before exiting.

### App state

`App` embeds:

- `screen ∈ {HOME, TABLE}`, `play_mode ∈ {LOCAL, ONLINE}`;
- `OnlineSession *online` (always allocated in `app_init`);
- `Relay *local_relay` (NULL until this instance hosts through an IPv4 loopback address and no relay is already listening);
- relay config (`relay_host`, `relay_port`), loaded from `settings.cfg`/`CHESS_RELAY` (`host:port`) with default `127.0.0.1:7777`, plus inline edit draft/error state;
- persistent settings: `theme` (dark/light), `board_theme` (0..17), `piece_set` (Papercut/Classic), `sound_on`, `coordinates`, and `settings_path`;
- modal state: `APP_MODAL_{NONE,HOST,ROOM,JOIN,RESIGN,LEAVE,SYS}`, host stage (`SIDE`/`CREATING`/`ERROR`) with `host_choice` + `host_random`, room copy feedback timer, join stage/code/error (`ENTRY`/`CONNECTING`/`ERROR`), and system kind/line (`CONNECTION_LOST`/`OPPONENT_LEFT`);
- overlays: `settings_open`, `chat_open`, `chat_draft[161]`, and transient `notice` toast;
- table state: embedded `Game local_game`, `has_selection`/`selected`, `board_flipped`, promotion (`active`, `from`, `to`, candidates), `view_ply` + `view_follow_live`, up to 32 annotations (`circle` or `arrow`), drag state, right-drag annotation state, last mouse position, and `sound_request`.

`App` is about 350 KB; allocation is documented as heap/static only. `app_shutdown` destroys the `OnlineSession` and the embedded relay if one is owned. `app_update` decrements toast/copy timers, calls `relay_poll(app->local_relay)` every frame when present, polls the online session, syncs modal/view/transition state (including sound cues), then routes keyboard and pointer input.

### Screens, modals and input flow

- **HOME:** top bar brand + gear; centered 360 px Play column with **Local table**, **Host a game**, **Join with code**, and a relay line (`Relay host:port` + pencil). Clicking the pencil edits in place; Enter/Save validates `host:port` (`Enter host:port.`, `Use host:port.`, `Invalid port.`), updates relay config, destroys any owned local relay so the next host binds the new port, saves settings, and toasts `Relay saved.`.
- **HOST dialog:** three side cards — **White**, **Random**, **Black** — plus Cancel/Open room. Random picks White or Black in `start_host_room`. Open room ensures the embedded loopback relay, calls `online_host`, and shows an `Opening…` busy state; `HOST_WAITING` moves to the **ROOM** dialog (large code, spinner `Waiting for opponent…`, Cancel/Copy with `Copied` feedback + clipboard toast), while `HOST_PLAYING` enters the table. Failure shows `Relay error` / `Couldn't open the room.` with Try again. Cancelling a waiting room resets the session and toasts `Room closed.`.
- **JOIN dialog:** six boxes; typed/pasted uppercase room-alphabet characters fill them, Backspace deletes, Enter/Join validates all six (`Enter all 6 characters.`), calls `online_join`, and shows `Connecting…` with Cancel. Failures map relay transitions to `Room not found.`, `Room is full.`, `Room is expired.`, or `Can't reach the relay.` with Try again. `GUEST_PLAYING` with a first snapshot enters the table and toasts `Joined CODE.`.
- **TABLE:** online poll runs in `app_update`.
  - `ONLINE_FAILED` opens the system dialog: title `Opponent left` + `The opponent disconnected.` when the message mentions the opponent leaving, otherwise `Connection lost` + `Can't reach the relay.`; a single **Leave** returns to HOME. (Reconnect/resume is not implemented in V1.)
  - Promotion captures pointer input: clicking Q/N/R/B in the 70×280 column applies the move; Esc or clicking elsewhere cancels.
  - Left board press clears annotations; clicking selects/applies as before; dragging (≥4 px) shows a ghost + target overlay and applies on drop; release on origin keeps selection; releasing elsewhere deselects. Only live positions accept moves when `app_table_local_can_move` is true and no modal/settings/promotion is open.
  - Right press/release on a square toggles a circle; right-drag adds an arrow (duplicate arrows ignored); annotations render above pieces in preview/game-over too.
  - Applying a move calls `game_play` (local) or `online_local_play` (online), clears annotations, and returns to live. Move feedback sets `sound_request` (move/capture/check/end, plus notify for opponent chat).
  - Move controls are built by `table_controls`: flip, first/prev/next/last (preview navigation disabled at bounds), plus draw (`½`) and resign for active games; local active also inserts takeback. Game over shows only flip + navigation icons. Draw/resign/takeback are disabled while previewing, pending, awaiting a snapshot, or during an open draw offer where applicable.
  - Footer banners: incoming draw offer (`Draw offered` + Decline/Accept), sent draw offer (`Draw offered…`), `Waiting for opponent…`, and `Claim draw` when the position qualifies. Result block: score + short reason (`Checkmate`, `<Side> resigned`, `<Side> ran out of time`, `Threefold repetition`, etc.), **Rematch** + **Leave**, or incoming `Rematch?` + Decline/Accept; pending rematch shows a spinner. Local Rematch starts a fresh local game.
  - Move panel history: move numbers/columns are rendered from `app_table_san_for_ply`; clicking a move cell or nav control sets `view_ply`; `Return to live` restores the newest ply. Preview uses `app_view_position` / `app_table_last_move_at` and disables draw/resign/takeback + footer banners; clocks keep running live.
  - **Unified table accessors** (`app_table_*`) dispatch between `local_game` and `OnlineSession`: position, position at ply, live/view position, ply, result, reason text, claimable draw, colors, legal moves, SAN accessors, last moves, clocks, room code, and live/preview state.
- **Settings flyout:** single 320 px panel — Theme segmented control, 18 swatches, Pieces previews (Papercut/Classic), Sound and Coordinates switches. Every change applies immediately and calls `settings_save`; Esc/back/close/click-outside closes.
- **Chat popover:** online tables only; top-bar icon toggles it, opening closes settings. Quick row sends `online_local_send_chat_quick`; input + Enter/send calls `online_local_send_chat_text`; messages render wrapped and bottom-aligned above the quick row; Esc/X closes. Board stays interactive while open.
- **Keyboard:** Escape closes modal/settings/chat/promotion/selection in that order; Enter confirms host side, join submit, relay save, or chat send depending on focus; typed characters/paste route to relay draft, join boxes, or chat draft.

### UI layer (`src/ui/`)

- `Ui` owns `UiAssets`: six IBM Plex fonts (Sans/Mono × Regular/Medium/SemiBold, TTF, ASCII + nine punctuation/symbol extras including `∞`, `½`, `…`, middle dot) loaded at 64 px atlas, 24 piece textures (`pieces[set][color][type]` for Papercut and Classic), and five synthesized `Sound`s (move/capture/check/end/notify) with `audio_ready` guarding missing audio devices. Missing fonts/textures fail `ui_create`; `ui_destroy` unloads every resource and closes audio when initialized.
- `assets.c` resolves paths from `GetApplicationDirectory()` so running from any cwd works; `nob` stages `assets/` next to each client executable. Fonts and piece PNGs are licensed in `assets/CREDITS.md`.
- `theme.c` defines dark/light palettes (from `DESIGN_SPEC.md` §3.1–3.2), the 18 board-theme token rows, layout constants in `theme.h`, and theme/piece-set id helpers. `icons.c` draws 15 vector glyphs with raylib primitives (winding normalized so scaled triangles render).
- `ui_poll_input()` converts raylib events into a neutral `UiInput` (mouse left/right pressed/down/released, arrows/Enter/Esc/Backspace, Ctrl+V paste, printable ASCII via `GetCharPressed`). `app.c` never calls raylib directly; clipboard access goes through `ui_clipboard_set/get`.
- `ui_hit_test(x, y, app)` returns a `UiAction` using the same layout helpers as drawing: modal/system dialogs (blocking), promotion column, top-bar buttons, settings controls, chat controls, home actions/relay edit, table board squares, move controls, preview/result/footer buttons, and move-list cells. Disabled controls return NONE.
- Rendering order follows the spec: stage background → top bar (brand, room tag, chat/gear) → home or game (board squares, last move, selection, check gradient, pieces, drag hover, legal dots/rings, check badge, optional coordinates, annotations, promotion shade/column, drag ghost; clocks/rail/move panel/result/footer) → chat popover → settings flyout → modal/system scrim+card → toast. Sound requests queued by app are played in `ui_draw` and cleared.

## Build system

- `run.cmd` (root) is the Windows player entry point: it looks for `cc.exe`/`gcc.exe` on `PATH` or in common w64devkit folders (`%W64DEVKIT_HOME%`, `%USERPROFILE%\tools\w64devkit`, `%USERPROFILE%\w64devkit`, `%LOCALAPPDATA%\w64devkit`, `%LOCALAPPDATA%\C-hess\tools\w64devkit`, `C:\w64devkit`, repo-local `tools\w64devkit`), and if none exists downloads the pinned w64devkit 2.12.1 self-extractor to `%LOCALAPPDATA%\C-hess\tools` via `curl.exe` and extracts it. It then runs `make run|test|release|clean` when `make` is available, or compiles `nob.exe` with the found compiler and forwards the mode to it.
- `Makefile` (root) compiles `nob.c` into `nob.exe` with `$(CC) -std=c11 -O2 -Wall -Wextra`, then runs `./nob <target>`. Targets: `all/build`, `run`, `test`, `release`, `clean`; `ARGS="..."` is appended and `make run ARGS="--relay --port 7777"` runs the relay-only mode. Deleting `nob.exe` and calling `cc -o nob nob.c && ./nob ...` is equivalent.
- `nob.c` uses vendored `nob.h` v3.11.0 (`NOB_GO_REBUILD_URSELF_PLUS(argc, argv, "nob.h")`). It defines:
  - `client_sources`: `main.c`, `app.c`, `settings.c`, `ui/ui.c`, `ui/assets.c`, `ui/theme.c`, `ui/icons.c`, chess core, protocol, net, conn, relay/relay.c, online.
  - `test_sources`: eight C test files (all except `test.h`) + chess core + protocol + net + conn + relay.c + online.c (settings/UI/raylib are not linked).
  - `client_inputs`, `test_inputs`: explicit source + header mtime lists for `nob_needs_rebuild`.
- `compile_sources(output, sources, count, profile, link_flags)` builds one command per target:
  - flags: `-std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Isrc`; optional `-Ivendor/raylib/include`.
  - profiles: `PROFILE_DEBUG` (`-O0 -g3 -DCHESS_DEBUG`), `PROFILE_RELEASE` (`-O2 -DNDEBUG`), `PROFILE_TEST` (`-O2 -g3 -DCHESS_DEBUG`).
  - link flags: `LINK_RAYLIB` (`-Lvendor/raylib/lib -lraylib`, Windows `-lopengl32 -lgdi32 -lwinmm`; POSIX `-lm -lpthread -ldl`), `LINK_NETWORK` (Windows `-lws2_32 -lbcrypt`).
- Asset staging: before returning from `build_client`, `stage_assets(exe_dir)` deletes any existing `<exe_dir>/assets` and recursively copies `assets/` to it. This makes each staged asset tree a clean mirror; it also means build logs are verbose.
- Outputs: `build/debug/chess.exe`, `build/release/chess.exe`, `build/tests/chess_tests.exe`. There is no separate relay executable.
- `nob clean` deletes `build/` recursively; `.gitignore` excludes `/build/`, `/nob`, `/nob.exe`, editor/OS noise.

## Verification summary

`make test` compiles and runs the headless suite: **13,812 checks, 0 failures** in the latest local run (~6 s including compile). Details and test design are in [testing.md](testing.md).

Manual client QA performed after the UI port (two debug instances on one Windows desktop at 1280×800): embedded loopback relay hosting/joining and clipboard copy code; White/Random/Black host choice; clocks ticking on both sides with active accent and guest interpolation; guest last-move highlight; click and drag-and-drop moves; right-click arrow/circle annotations; move-list history preview and Return to live; chat quick + free text both ways; resign confirm and game over; incoming/outgoing rematch with color swap and clock reset; local claim draw (threefold), leave confirm, undo/claim controls; checkmate-less promotion via a QA FEN (a8=Q), piece/board/theme/coordinates switching and settings persistence; light theme; opponent-left dialog; `--relay` and `--help` smoke tests. UI automation stops at the headless layers; screenshots live in `docs/screenshots/`.

## Trust, security, and known limits

- **Casual-play trust only.** Host authority means the host can pick any legal move for itself, ignore guest requests, or lie about results. There are no accounts, ratings, or money at stake.
- **No transport security.** Plaintext TCP; room codes are bearer tokens. The embedded relay binds `127.0.0.1` only; `--relay` binds all interfaces. Exposing a public relay requires TLS termination, authentication/rate limiting, idle-slot reaping, and logging/ops hardening that are not in V1.
- **Input bounds vs. abuse.** Every decoder is length-checked; rooms cap at 64 and payloads at 2048. There is no rate limiting, connection-per-IP cap, or SYN/flood protection beyond the fixed client/room tables and backlog.
- **Fixed capacities:** `CHESS_MAX_PLIES = 2048`; `Game` returns failure rather than overwriting; `Conn` drops peers whose 64 KB queue fills.
- **Single-threaded client.** DNS resolution during connect is synchronous; all other socket I/O is non-blocking and polled per frame.
- **Platform:** Windows x64 tested; POSIX socket code is present but unverified. Client window is fixed at 1280×800; no high-DPI layout pass beyond raylib's `FLAG_WINDOW_HIGHDPI`.

## Related documents

- [design.md](design.md) — UX research, simplification pass, what the raylib port implemented, and the OpenDesign workflow.
- [testing.md](testing.md) — how the suites work, perft fixtures, and manual checks.
- [../CONTRIBUTING.md](../CONTRIBUTING.md) — code conventions and recipes for new rules tests and protocol messages.
- [../README.md](../README.md) — quick start and project overview.
