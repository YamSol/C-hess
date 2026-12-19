# Architecture

This document describes what is actually implemented in C-hess today: the rules core, game layer, wire protocol, transport, relay, online client session, raylib client, and build. For the UX redesign in progress, see [design.md](design.md). For verification details, see [testing.md](testing.md).

## Goals and principles

- **Correct chess rules in a pure C11 core.** No raylib, no networking, no malloc, no global game state.
- **Online first.** Host-authoritative play over a small self-hostable relay is a V1 requirement, not an add-on.
- **No hidden failure modes.** Bounded buffers, explicit error returns, strict warning flags, and checked lengths on every wire field.
- **Only a C compiler is required to build.** raylib, the build system, fonts, and piece art are pinned in-repo.
- **UI never decides rules.** The client renders state and sends intent; only `src/chess` validates and mutates a game.
- **Copy proven UX, do not invent it.** The interface is being redesigned around Lichess-style interaction patterns; the earlier editorial "Match Sheet" direction was retired.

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

`SNAPSHOT` payload:

```
u32 ply            game->count
u8  host_color     0 white, 1 black
u8  result         0 none, 1 white wins, 2 black wins, 3 draw
u8  end_reason     GameEndReason value (0..9)
u8  claimable      GameEndReason value: 0, 6 (fifty-move), or 7 (threefold)
u16 fen_length
u8  last_san_length
u8  fen[fen_length]           not NUL-terminated on the wire
u8  last_san[last_san_length] not NUL-terminated on the wire
```

- `last_san` is non-empty only when the snapshot follows an accepted move. State-only changes (draw agreement, claim, resignation, rematch reset) send an empty `last_san`.
- `fen` is validated with `position_from_fen` before a guest applies it. `last_san_length > 0` is required to append a move to the guest's sheet.

**Error codes (`ERROR.payload`):** `1 BAD_FRAME`, `2 BAD_VERSION`, `3 ROOM_NOT_FOUND`, `4 ROOM_FULL`, `5 NOT_IN_ROOM`, `6 ALREADY_IN_ROOM`, `7 SERVER_FULL`, `8 PROTOCOL`, `9 INTERNAL`, `10 ROOM_EXPIRED`.

- Currently the relay sends `ROOM_NOT_FOUND`, `ROOM_FULL`, `ALREADY_IN_ROOM`, `NOT_IN_ROOM`, `SERVER_FULL`, `PROTOCOL`, `INTERNAL`, `ROOM_EXPIRED`. Malformed framing or wrong version closes the connection rather than sending `BAD_FRAME`/`BAD_VERSION`.
- Unknown session kinds, duplicate `HELLO`, or any session message before `HELLO` trigger `fail_and_close(PROTO_ERR_PROTOCOL)`: the peer gets one `ERROR` frame and the connection is then closed after flushing.

**Move rejection reasons:** `1 STALE_PLY` (guest's expected ply ≠ host's), `2 ILLEGAL` (not in legal list), `3 GAME_OVER`, `4 NOT_YOUR_TURN` (host's turn), `5 INTERNAL` (defined, not currently emitted). On `STALE_PLY` the guest automatically sends `RESYNC_REQUEST` and awaits a snapshot.

**Room codes:** six characters from `ABCDEFGHJKLMNPQRSTUVWXYZ23456789` (32 symbols, no `I/O/0/1`). The relay generates codes with `BCryptGenRandom` on Windows (`/dev/urandom` on POSIX); because the alphabet size is 32, `byte & 31` is unbiased. Codes are checked for collisions across active rooms.

## Transport and framing (`src/net/`)

### `net.c`

- `net_init` / `net_shutdown`: idempotent Winsock 2.2 startup/cleanup on Windows; no-ops on POSIX. `online` and `relay` call `net_init` before using sockets.
- `net_tcp_listen(port, backlog, &sock)`: IPv4 listener on all interfaces (`AI_PASSIVE`), non-blocking. On Windows it sets `SO_EXCLUSIVEADDRUSE` so a second socket cannot bind a port that is already listening; on POSIX it uses `SO_REUSEADDR`. `net_socket_port` queries an ephemeral port.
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

- **Embedded in a player instance.** When the user clicks **Open room** and the configured relay host is a loopback address (`127.0.0.0/8`, `localhost`, or `::1`), `app.c` probes the address. If nothing accepts connections there, it creates a `Relay` on the configured port and polls it from the client frame loop; if another instance already listens there, it simply connects to it. This lets two or more C-hess instances on one PC play with zero setup.
- **Relay-only.** `chess.exe --relay [--port 0-65535]` (default `7777`) skips the window, creates a non-blocking IPv4 listener, and loops `relay_poll(relay); relay_sleep_ms(5);` until Ctrl+C/SIGTERM, then closes all sockets.

`relay_host_is_loopback(host)` and `relay_parse_port(text, &port)` (strict `1..65535`) decide whether embedding applies. `relay.c` is also compiled into the test binary so the loopback tests can drive an in-process relay on an ephemeral port.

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

`OnlineSession` (~460 KB, heap via `online_create`, one per client) embeds the `Conn`, guest mirror (`GuestView`), host `Game`, and all interaction state. It is raylib-free.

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

- On `JOINED` with `ROLE_HOST`: initializes a fresh `Game`, clears flags, enters `HOST_PLAYING`, and broadcasts the initial snapshot.
- `online_local_play` (host): requires host's turn, not ended, history space; confirms legality before declining a pending opponent draw offer; applies via `game_play`; clears draw flags if the game ended; broadcasts a snapshot with the SAN of the new move. Returns false if the move was not applied or the broadcast failed.
- Incoming `MOVE_REQUEST`: validates `game.result == NONE` (`GAME_OVER`), `expected_ply == game.count` (`STALE_PLY`), `side_to_move != host_color` (`NOT_YOUR_TURN`), then `game_play` (`ILLEGAL`). Accepted moves broadcast a snapshot with `last_san`; rejections send `MOVE_REJECTED` only.
- Incoming `RESYNC_REQUEST`: broadcast a state-only snapshot.
- Incoming `CLAIM_DRAW`: only if it is the guest's turn and `game_claim_draw` succeeds; broadcast a snapshot either way (the guest clears pending state on the snapshot).
- Incoming `RESIGN`: `game_resign(game, guest_color)` if the game is ongoing, then broadcast.
- `DRAW_OFFER` / `REMATCH_REQUEST`: if the host already has its own offer/request pending, treat the peer's matching message as acceptance (draw agreement or rematch reset); otherwise set `draw_offered_to_local` / `rematch_offered_to_local`. Stale offers/requests received after the game ended (or while it is ongoing for rematches) are ignored.
- `DRAW_RESPONSE` / `REMATCH_RESPONSE`: decode `accept`; only act if a local offer/request is pending. Accepting a draw calls `game_agree_draw` and broadcasts. Accepting a rematch calls `host_start_rematch`.
- `host_start_rematch`: flips `host_color`, clears all offer/request flags, re-initializes a normal starting game, and broadcasts a ply-0 snapshot with empty `last_san`.
- Host local actions: `online_local_offer_draw`, `online_local_respond_draw` (accept applies agreement immediately and broadcasts; decline sends `DRAW_RESPONSE{0}`), `online_local_claim_draw` (only on host's turn), `online_local_resign`, `online_local_request_rematch`, `online_local_respond_rematch` (accept resets immediately), `online_local_request_resync` (broadcast snapshot). A local move automatically declines any pending draw offer from the guest by sending `DRAW_RESPONSE{0}` before applying the move.

### Guest behavior

- On `JOINED` with `ROLE_GUEST`: enter `GUEST_PLAYING`, set `awaiting_snapshot`, clear the view. First usable state arrives with the host's snapshot.
- Guest mirror (`GuestView`): `Position pos`, `ply`, `host_color`, `result`, `end_reason`, `claimable`, `valid`, SAN history ring-style fixed array (`char sans[2048][16]`), `san_count`, `san_base_ply`.
- Applying a snapshot:
  - decodes and validates fields (`end_reason <= GAME_END_RESIGNATION`, `claimable ∈ {NONE, FIFTY, THREEFOLD}`, FEN parses);
  - history update:
    - first snapshot: clear history, `base = ply`;
    - `ply == 0`: clear history, `base = 0`;
    - `ply == old_ply + 1`: append `last_san` if present (capacity permitting);
    - `ply == old_ply`: state-only update, keep history;
    - `ply > old_ply`: skipped ahead (resync) → clear history, `base = ply`;
    - `ply < old_ply`: keep prefix if `ply >= base`, else clear and set `base = ply`;
  - sets mirror fields, `move_pending = false`, `awaiting_snapshot = false`, clears the notice;
  - when result becomes non-NONE, clears draw flags; when a previous terminal result returns to `NONE`, treats it as a rematch and clears draw/rematch flags.
- `online_local_play` (guest): requires valid mirror, ongoing game, not awaiting snapshot, no move pending, and `side_to_move == host_color ^ 1`; confirms the move is in `movegen_legal(&view.pos)`. A local move declines a pending host draw offer with `DRAW_RESPONSE{0}`. Sends `MOVE_REQUEST { view.ply, from, to, promo }` and sets `move_pending`; the UI is locked until a snapshot or rejection arrives.
- `MOVE_REJECTED`: clears `move_pending`, sets notice from `protocol_reject_text`; on `STALE_PLY`, sends `RESYNC_REQUEST` and sets `awaiting_snapshot`.
- `RESIGN` / `CLAIM_DRAW` / accepted draw response / accepted rematch response / resync request: set `awaiting_snapshot` so the board is locked until the host's snapshot arrives.
- Guest local actions: offer draw (forbidden while another offer is pending or offered), respond to draw (accept sets awaiting snapshot; decline sends `{0}`), claim draw (requires local turn, not awaiting, not move pending, and claimable 50-move/threefold), resign, request rematch (only after game over), respond to rematch (accept sends `{1}` and awaits snapshot; decline sends `{0}`), request resync.
- Simultaneous offers: if the guest already has `draw_offer_pending`/`rematch_pending` when a host offer/request arrives, the guest sends an accepting response and awaits the host's snapshot.

### Shared helpers and accessors

- `send_wire` fails the session (`fail_with`) on encoding or queue failure; `fail_with` closes sockets, clears in-flight flags, sets `ONLINE_FAILED`, and copies a message. `set_notice` only updates the message.
- Accessors unify host/guest: `online_position`, `online_ply`, `online_result`, `online_end_reason`, `online_claimable_draw`, `online_legal_moves`, `online_local_can_move`, SAN (`online_san_count`, `online_san_first_ply`, `online_san_at`), `online_last_move` (host only), pending/offer flags, local/host color, room code, message. `online_local_color` is `host_color` for host roles and `host_color ^ 1` for guests.
- Local SAN covers plies `1..game.count`; guest SAN starts at `san_base_ply + 1` and may be empty after a resync jump. Full history is not sent on resync.

### Known protocol/session gaps

- No clocks/timeouts/flag falls, no chat or quick messages, no undo/takeback request, no reconnect/resume, no spectators, no draw claim "by intended move" (only when the position has already appeared / clock already reached the threshold).
- A malicious guest can send arbitrary frames; the host rejects invalid moves/states but does not rate-limit messages. A stalled host stalls its guest.
- The host can cheat by design; see trust model.

## Desktop client (`src/app.c`, `src/ui/`)

The raylib client is single-threaded and fixed at **1280×800**. `main.c` parses the command line (`--relay`, `--port`, `--help`), runs relay-only mode when asked, and otherwise initializes the window (resizable flag is not set), creates `Ui`, heap-allocates `App` once with `calloc`, and runs `app_update` / `ui_draw` until `WindowShouldClose` or `app->should_close`. It calls `net_shutdown()` before exiting.

### App state

`App` embeds:

- `screen ∈ {MENU, HOST_LOBBY, JOIN_LOBBY, TABLE}`, `play_mode ∈ {LOCAL, ONLINE}`;
- `OnlineSession *online` (always allocated in `app_init`);
- `Relay *local_relay` (NULL until this instance hosts through a loopback address and no relay is already listening);
- relay config (`relay_host`, `relay_port`), parsed once at startup from `CHESS_RELAY` (`host:port`) with default `127.0.0.1:7777`;
- menu selection + per-item mix animation; transient/persistent `notice`;
- host lobby `host_choice`; join lobby `join_code[7]` + `join_len`;
- local `Game local_game` (embedded), selection (`has_selection`, `selected`), `board_flipped`, promotion dialog (`active`, `from`, `to`, up to 4 candidate moves), confirmation flags for leave/resign, last mouse position.

`App` is about 340 KB; allocation is documented as heap/static only. `app_shutdown` destroys the `OnlineSession` and the embedded relay if one is owned. `app_update` calls `relay_poll(app->local_relay)` every frame when present, before polling the online session.

### Screens and input flow

- **MENU:** mouse hover/click or Up/W, Down/S, Enter/KP Enter selects `Local table`, `Host a game`, `Join a game`, `Quit`; Esc quits. `Local table` starts a new local `Game`. Host/Join reset the session and open their lobby.
- **HOST_LOBBY:** `online_poll` runs each frame. `ONLINE_FAILED` → copy message into the lobby notice, reset session, stay in setup. Clicking a color tile (White/Black) when idle sets host color. **Open room** first runs `ensure_local_relay` (probe the address; if loopback and nothing is listening, `relay_create` on the configured port and keep it polled) and then calls `online_host`; while connecting/waiting the room code is shown with **Cancel room**/**Back**. The embedded relay stays alive until the instance exits so rooms can be recreated without rebinding. `JOINED` as host transitions to TABLE. Esc behaves like Back.
- **JOIN_LOBBY:** `ONLINE_FAILED` → notice, reset, return to editable state. In `CONNECTING`, editing is disabled except Back. In `IDLE`, typed ASCII letters/digits are uppercased and filtered to the 32-character room alphabet; Backspace deletes; Enter or **Take a seat** (enabled only at 6 chars) calls `online_join`; **Clear** empties; **Back** resets and returns to the menu. `GUEST_PLAYING` transitions to TABLE (the table may briefly show “Waiting for the host…” before the first snapshot).
- **TABLE:** online mode polls the session (already done in `app_update`).
  - `ONLINE_FAILED` → modal failure overlay; mouse click on **Return to menu**, Enter, or Esc resets to MENU. No other table input is accepted.
  - Promotion dialog captures input first: click one of queen/rook/bishop/knight or Esc to cancel. Candidate moves come from the legal list; choosing a piece calls the same apply path.
  - Esc cancels selection, then pending confirmations; it does not leave the table by itself.
  - Clicking: `UI_ACTION_TABLE_SQUARE` maps to a square, then select/apply logic runs. A piece of the side to move selects; clicking a legal target applies if one candidate exists, otherwise opens promotion; clicking another own piece reselects; clicking elsewhere deselects. Only local moves are allowed (`online_local_can_move`/local ongoing).
  - Applying a move: local path calls `game_play(&local_game, move)`; online path calls `online_local_play(online, move)`. On failure a transient “That move was not accepted.” notice is shown. Success clears selection/promotion/confirmations/notice.
  - Local-only buttons: **New game** (`game_init`), **Undo move** (`game_undo`; disabled at ply 0), **Claim draw** when `game_claimable_draw` is 50-move/threefold, **Flip board**, **Leave table**.
  - Online buttons are generated from state: `awaiting_snapshot` → Resync, Leave; ongoing → Accept/Decline draw if offered, disabled “Draw offered…” if local offer pending, otherwise Offer draw (disabled while a move is pending); Claim draw when claimable and local can move; Resign; Flip; Leave. Game over → Accept/Decline rematch if offered, disabled “Rematch offered…” if pending, otherwise Request rematch; Flip; Leave.
  - Destructive confirmations: **Leave table** during an ongoing online game or a non-empty ongoing local game requires a second click within the transient notice window; **Resign** similarly requires two clicks. Starting another action clears pending confirmations; notice expiry clears them.
  - **Unified table accessors** (`app_table_*`) dispatch between `local_game` and `OnlineSession`, so the UI draws one table regardless of mode.
  - Board orientation: local default white at bottom; online default local player's color at bottom; Flip toggles. Last move highlight is available for local and host (guest snapshots carry no from/to squares). Promotion modal is drawn over the board.
  - Move sheet: shows up to the latest 10 move numbers (white/black columns) using display type; latest SAN in vermilion. Notice line prefers `app->notice`, then `online_message`, then waiting hints.

### UI layer (`src/ui/`)

- `Ui` owns `UiAssets`: five fonts (DM Serif Display Regular/Italic, IBM Plex Mono Regular/Medium/SemiBold, loaded with ASCII + six punctuation extras) and 12 piece textures (`pieces[color][type]`). Missing assets or invalid fonts/textures fail `ui_create` with a log line rather than drawing placeholders. `ui_destroy` unloads every resource.
- `assets.c` resolves paths from `GetApplicationDirectory()` (the executable directory) so running from any cwd works; `nob` stages `assets/` next to each client executable.
- `theme.h` defines the legacy Match Sheet palette (paper/ink/vermilion/sage) and 1280×800 constants.
- `ui_poll_input()` converts raylib events into a neutral `UiInput` (mouse pos/click, Up/W, Down/S, Enter/KP Enter, Esc, Backspace, printable ASCII typed via `GetCharPressed`). `app` never calls raylib directly.
- `ui_hit_test(x, y, app)` returns a `UiAction`: menu item, lobby buttons/color tiles, table buttons, board square, promotion piece, or failure-overlay return. Drawing and hit-testing call the same layout helpers (`host_lobby_buttons`, `join_lobby_buttons`, `table_button_action`, button rect helpers), preventing drift.
- Rendering: paper speckle background, menu masthead/board motif/contents list, lobby layouts with note column, and the table screen (header, labels, prompt target dots/capture rings, last-move/check/selection/hover highlights, pieces, right panel, promotion overlay, failure overlay). All drawing is immediate-mode raylib calls; the only animations are the menu selection mix and notice fade.
- **Status of visuals:** the menu still carries the rejected Match Sheet identity and the table is a provisional implementation. The redesign target and interaction inventory are in [design.md](design.md). Ports of the OpenDesign prototype should replace layout/theme/drawing inside `src/ui` while preserving the `UiInput`/`UiAction` + `app` boundaries where practical.

## Build system

- `Makefile` (root) compiles `nob.c` into `nob.exe` with `$(CC) -std=c11 -O2 -Wall -Wextra`, then runs `./nob <target>`. Targets: `all/build`, `run`, `test`, `release`, `clean`; `ARGS="..."` is appended and `make run ARGS="--relay --port 7777"` runs the relay-only mode. Deleting `nob.exe` and calling `cc -o nob nob.c && ./nob ...` is equivalent.
- `nob.c` uses vendored `nob.h` v3.11.0 (`NOB_GO_REBUILD_URSELF_PLUS(argc, argv, "nob.h")`). It defines:
  - `client_sources`: `main.c`, `app.c`, `ui/ui.c`, `ui/assets.c`, chess core, protocol, net, conn, relay/relay.c, online.
  - `test_sources`: eight C test files (all except `test.h`) + chess core + protocol + net + conn + relay.c + online.c.
  - `client_inputs`, `test_inputs`: explicit source + header mtime lists for `nob_needs_rebuild`.
- `compile_sources(output, sources, count, profile, link_flags)` builds one command per target:
  - flags: `-std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Isrc`; optional `-Ivendor/raylib/include`.
  - profiles: `PROFILE_DEBUG` (`-O0 -g3 -DCHESS_DEBUG`), `PROFILE_RELEASE` (`-O2 -DNDEBUG`), `PROFILE_TEST` (`-O2 -g3 -DCHESS_DEBUG`).
  - link flags: `LINK_RAYLIB` (`-Lvendor/raylib/lib -lraylib`, Windows `-lopengl32 -lgdi32 -lwinmm`; POSIX `-lm -lpthread -ldl`), `LINK_NETWORK` (Windows `-lws2_32 -lbcrypt`).
- Asset staging: before returning from `build_client`, `stage_assets(exe_dir)` deletes any existing `<exe_dir>/assets` and recursively copies `assets/` to it. This makes each staged asset tree a clean mirror; it also means build logs are verbose.
- Outputs: `build/debug/chess.exe`, `build/release/chess.exe`, `build/tests/chess_tests.exe`. There is no separate relay executable.
- `nob clean` deletes `build/` recursively; `.gitignore` excludes `/build/`, `/nob`, `/nob.exe`, editor/OS noise.

## Verification summary

`make test` compiles and runs the headless suite: **13,733 checks, 0 failures** in the latest local run (~6 s including compile). Details and test design are in [testing.md](testing.md).

Manual client checks performed during wiring: host/guest room creation and join (including two instances on one PC with the host's embedded relay), White/Black color assignment and board orientation, guest move requests and host confirmation, move sheet updates, draw offer/decline/accept, rematch color swap and sheet reset, resign, Return-to-menu failure overlay, local selection/promotion/undo/new game/flip, and leave/resign confirmations. These are manual; the UI has no automated tests yet.

## Trust, security, and known limits

- **Casual-play trust only.** Host authority means the host can pick any legal move for itself, ignore guest requests, or lie about results. There are no accounts, ratings, or money at stake.
- **No transport security.** Plaintext TCP; room codes are bearer tokens. The relay binds all interfaces. Exposing it publicly requires TLS termination, authentication/rate limiting, idle-slot reaping, and logging/ops hardening that are not in V1.
- **Input bounds vs. abuse.** Every decoder is length-checked; rooms cap at 64 and payloads at 2048. There is no rate limiting, connection-per-IP cap, or SYN/flood protection beyond the fixed client/room tables and backlog.
- **Fixed capacities:** `CHESS_MAX_PLIES = 2048`; `Game` returns failure rather than overwriting; `Conn` drops peers whose 64 KB queue fills.
- **Single-threaded client.** DNS resolution during connect is synchronous; all other socket I/O is non-blocking and polled per frame.
- **Platform:** Windows x64 tested; POSIX socket code is present but unverified. Client window is fixed at 1280×800; no high-DPI layout pass beyond raylib's `FLAG_WINDOW_HIGHDPI`.

## Related documents

- [design.md](design.md) — UX research, redesign targets, feature gaps, and the OpenDesign workflow.
- [testing.md](testing.md) — how the suites work, perft fixtures, and manual checks.
- [../CONTRIBUTING.md](../CONTRIBUTING.md) — code conventions and recipes for new rules tests and protocol messages.
- [../README.md](../README.md) — quick start and project overview.
