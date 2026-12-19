# Testing

Everything below runs offline on the development machine with `make test`. No external network, relay process, database, or raylib window is required.

## Running

```powershell
.\run.cmd test        # Windows one-step: finds/bootstraps w64devkit, builds, runs suites
```

```sh
make test             # compile and run all headless suites (w64devkit on PATH)
./nob test            # same, without Make
build/tests/chess_tests.exe   # run the existing binary directly
```

`nob test` compiles one executable, `build/tests/chess_tests.exe`, from:

- `tests/test_main.c` plus eight suite files;
- `src/chess/{position,movegen,san,game}.c`;
- `src/protocol/protocol.c`;
- `src/net/{net,conn}.c`;
- `src/relay/relay.c`;
- `src/online.c`.

It does **not** link raylib, `src/main.c`, `src/app.c`, `src/settings.c`, or `src/ui/`. Tests use the `PROFILE_TEST` flags (`-O2 -g3 -DCHESS_DEBUG`): optimized for perft speed while keeping `assert()` active. Link libraries: `ws2_32` and `bcrypt` on Windows.

Latest local result on Windows x64 (w64devkit 2.12.1, GCC 16.2.0):

```text
chess core tests
PASS test_types
PASS test_fen
PASS test_perft
PASS test_make_unmake
PASS test_san
PASS test_game
PASS test_protocol
PASS test_relay_loopback
PASS test_online_loopback
13812 checks, 0 failures
```

Elapsed: about 6 seconds including compilation and staging. The count grows whenever tests are added; trust the number printed by the current run over this snapshot.

## Test harness

`tests/test.h` provides three macros and the process exit contract:

- `TEST_CHECK(cond)` — increments the global check counter; logs `FAIL file:line: condition` and increments failures.
- `TEST_EQ_INT(actual, expected)` / `TEST_EQ_STR(actual, expected)` — typed comparisons with the actual and expected values in the failure line.
- `TEST_RUN(fn)` — runs a suite function and prints `PASS`/`FAIL` with its name.

`test_main.c` defines `test_failures` and `test_checks`, calls each suite through `TEST_RUN`, prints the totals, and exits with `test_failures == 0 ? 0 : 1`. Suites never abort on the first failure; a failed move lookup usually prints a short context line to stderr (for example `play: move not legal...`) before the `FAIL` lines.

## Suites

### `test_types` — `tests/test_types.c`

Locks down the data model:

- 0x88 square arithmetic for corners and `e4`, file/rank extraction, validity for valid/off-board sentinels.
- Piece encoding round-trip for every color × piece type, empty piece behavior, color/type extraction, `PIECE_IS`.
- `Move` equality, `MoveList` basic storage, castling bit distinctness/`CASTLE_ALL`.

### `test_fen` — `tests/test_fen.c`

- Start position: parse, serialize to the canonical start FEN, board spot checks, side, castling, en passant, clocks, hash consistency, king lookup, no check.
- Round trip of Kiwipete, an active en passant FEN, a partial-castling FEN, Position 6, and an empty-board kings-only FEN; output must be byte-identical to input.
- Clocks are optional in input and default to `0 1`; output buffer smaller than required returns `false`.
- Invalid FENs (15 cases) include: empty string, missing kings, truncated fields, bad side, castling without the required rook, en passant with no pawn behind it, fullmove zero, trailing junk, wrong file count, extra rank, pawn on rank 8, duplicate or wrong-rank rights, bad token counts.
- Attack detection: rook on an open file, pawn diagonals, knight off-center, bishop diagonal; non-attacked squares are checked too.
- Pinned en passant: in `k3r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1`, `exd6` is illegal because it exposes the white king; `game_repetition_key` therefore equals the hash of the same position with `ep` cleared.

### `test_perft` — `tests/test_perft.c`

`perft(pos, depth)` uses bulk counting at depth 1 (return the legal move count) and make/legal/undo recursion above. If `position_do_move` rejects a generated move, it prints an error and stops adding that branch. Known node counts are asserted per depth:

| Position | FEN | Depths | Expected nodes |
|---|---|---|---|
| startpos | `rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1` | 1–5 | 20; 400; 8,902; 197,281; **4,865,609** |
| Kiwipete | `r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1` | 1–4 | 48; 2,039; 97,862; **4,085,603** |
| Position 3 | `8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1` | 1–5 | 14; 191; 2,812; 43,238; **674,624** |
| Position 4 | `r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1` | 1–4 | 6; 264; 9,467; **422,333** |
| Position 5 | `rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8` | 1–4 | 44; 1,486; 62,379; **2,103,487** |
| Position 6 | `r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10` | 1–4 | 46; 2,079; 89,890; **3,894,594** |

Together these exercise castling (both sides, blocked/attacked paths), en passant including discovered checks, promotions to all four pieces, pins, double checks, and quiet/forcing move mixes. Each depth reloads the FEN into a fresh `Position`; a regression is reported with the position name, depth, actual count, and expected count.

### `test_make_unmake` — recursive walk in `tests/test_perft.c`

Walks the legal tree to depth 2 from startpos, Kiwipete, Position 4, and Position 5. At every edge it asserts:

1. `position_do_move` returns `true`;
2. `pos->hash == position_compute_hash(pos)` after the move (incremental Zobrist must equal a fresh computation);
3. after `position_undo_move`, `memcmp` of the entire `Position` against the pre-move copy equals zero (bit-identical restore).

This catches stale castling rights, clocks, en passant squares, captured pieces, promoted pieces, rook relocation, or hash update mistakes that perft counts alone might miss.

### `test_san` — `tests/test_san.c`

- Basic piece/pawn notation from the start position (`Nf3`, `e4`, `Nc3`, `e3`).
- Castling for both colors (`O-O`, `O-O-O`).
- File disambiguation with two knights (`Nbd2`, `Nfd2`); rank disambiguation with two rooks (`R1a2`, `R3a2`).
- Pawn capture (`exd5`), en passant (`exd6`), quiet promotion (`a8=Q`, `a8=N`), capture-promotion (`axb8=Q`).
- Check suffix (`Re7+`); a seven-ply Scholar's Mate sequence verifying every SAN and final `Qxf7#`, check on Black, and zero legal replies.
- Too-small output buffer returns `false`.

### `test_game` — `tests/test_game.c`

Covers fool's mate, stalemate/insufficient material, 50/75-move rules, threefold/fivefold, castling rights, en passant, promotion, resignation, agreement, and `game_timeout` (result, `GAME_END_TIMEOUT`, reason text, refusal once ended).

Uses one static `Game` reinitialized per scenario (avoids placing ~330 KB on the stack):

- **Fool's mate:** `f3 e5 g4 Qh4#`; count, result, reason, text accessors, check, zero legal moves; further play/resign/agree refused; SAN for every ply; undo from mate restores ongoing state and allows replaying the mate.
- **Stalemate:** `7k/5Q2/6K1/8/8/8/8/8 b - - 0 1` starts as draw/stalemate, not in check.
- **Insufficient material:** K+B vs K, K+N vs K, same-colored K+B vs K+B → immediate draw; opposite-colored K+B vs K+B and K+N vs K+N remain ongoing.
- **Fifty/75-move:** halfmove 99 has no claim; halfmove 100 is a claimable draw while still ongoing and playable; claim turns it into draw; halfmove 150 is automatic 75-move draw; checkmate with halfmove 150 is checkmate instead of a draw.
- **Threefold/fivefold:** two knight-shuffle cycles (8 plies) return the start position for the third time → claimable but not automatic; claiming ends the game. Four cycles (16 plies) trigger automatic fivefold draw; further play is refused.
- **Castling and rights:** both sides castle; rooks/kings land on the right squares; rights clear; undo twice restores the original position. A rook on f2 attacking f1 makes `O-O` illegal while `O-O-O` stays legal. Capturing a rook on a8 clears the queenside right (`Rxa8+`, rights become `WK|BK`).
- **En passant and promotion:** `e2e4` from a constructed position sets `ep = e3`; `dxe3` removes the pawn on e4, clears ep, resets the halfmove clock, and SAN is `dxe3`. A non-promotion move with `promo = PIECE_NONE` on the last rank is rejected without changing count; queen promotion lands a queen and `a8=Q`; undo restores the pawn; knight promotion gives `a8=N`.
- **Agreement/resignation:** agreement yields draw/`GAME_END_AGREEMENT`; second agreement refused; undo cannot erase an agreement when count is 0. Invalid resigning color refused; White resign gives Black win; further play refused; Black resign gives White win.

### `test_protocol` — `tests/test_protocol.c`

- Frame layer: exact 8-byte header fields, payload length zero and non-zero, coalesced frames in one buffer, one-byte-at-a-time fragmentation, leftover bytes retained, bad magic, bad version, oversized 32-bit length (`0xFFFFFFFF`), and encoder bounds (`payload > MAX`, too-small output buffer, payload pointer NULL with non-zero length).
- Snapshot codec: every field round-trips; full FEN and SAN; state-only snapshot with empty SAN; truncated/extra payload bytes rejected; bad host color/result rejected; oversized FEN rejected; too-small output buffer rejected; minimal FEN accepted.
- Move request: 7-byte payload round trip; truncation rejected; promo values 1, 6, 128, and out-of-range squares rejected; mutating a valid payload to an invalid promo is rejected.
- Move rejection: round trip; unknown reason rejected.
- Session codecs: room-code alphabet validation (lowercase, `I`, `O`, `0`, `1`, wrong lengths, NULL rejected); `JOIN_ROOM`, `ROOM_CREATED`, `JOINED` (both roles; bad roles refused), `ERROR` with text mapping; response payload restricted to draw/rematch kinds; booleans only 0/1.
- Clock, chat, and move-hint codecs: `CLOCK_UPDATE` round-trip (remaining ms, running 0/1/2), invalid running value / over-range time / truncated payload rejected; `CHAT` quick id round-trip + mapped text, invalid id, empty text and unterminated 161-byte text rejected, text round-trip + truncation; `MOVE_HINT` round-trip, out-of-range square and wrong length rejected.

### `test_relay_loopback` — `tests/test_relay.c`

First checks the relay-address helpers: `relay_host_is_loopback` accepts `127.0.0.0/8`, `localhost` (any case), and `::1` while rejecting LAN addresses and malformed input; `relay_parse_port` accepts strict decimals in `1..65535` and rejects `0`, overflow, and trailing characters. Then it runs an in-process `Relay` on port 0 (ephemeral), verifies a second `relay_create` on the same port fails (the listener is exclusive), checks `relay_create_local(0)` starts a loopback-only relay, and connects real clients over `127.0.0.1` using `Conn`s. Pump loops alternate `relay_poll`, `conn_flush`, and small waits, with a bounded iteration count (4,000) so failures time out rather than hang forever. Covered sequence:

1. Connect host, guest, extra; send `HELLO` on each.
2. Host `CREATE_ROOM` → `ROOM_CREATED` with a valid code.
3. Guest `JOIN_ROOM` → host and guest each receive `JOINED` with matching code and correct roles.
4. Extra joining a full room → `ERROR ROOM_FULL`; joining a missing code (one character changed) → `ERROR ROOM_NOT_FOUND`.
5. `PING` → `PONG`.
6. Opaque forwarding host→guest (`SNAPSHOT` bytes `{9,8,7,6}`) and guest→host (`MOVE_REQUEST` bytes `{1,2,3}`).
7. Host disconnects → guest receives `PEER_LEFT`; guest game frame then yields `ERROR NOT_IN_ROOM`; guest can `CREATE_ROOM` again and a new guest can join, with roles reassigned.
8. A raw client sends `PING` before `HELLO` → receives `ERROR PROTOCOL` and is disconnected.

Cleanup closes every connection, destroys the relay, and calls `net_shutdown()`.

### `test_online_loopback` — `tests/test_online.c`

Exercises two complete `OnlineSession`s through an in-process relay (real loopback sockets), validating client logic end to end without a GUI:

1. Host starts with host color **Black**; room reaches `HOST_WAITING`; joining a missing code fails with `Room not found`; reset; joining the real code brings both to `HOST_PLAYING`/`GUEST_PLAYING` once the guest has a position.
2. Color/orientation logic: host local color Black, guest White; local-can-move flags match turn.
3. Illegal local moves are refused before sending; legal `e2e4` sets guest `move_pending`; after pumping, both have ply 1, guest pending clears, host can move, guest cannot; SAN `e4` on both; counts and first-ply accessors agree.
4. Host `e7e5` reaches ply 2; host cannot play again out of turn.
5. Clocks: both sides report an active clock, White running, remaining values in (55000, 60000] for White and exactly 60000 for Black; guest receives the host clock.
6. Chat: quick `GG` from guest reaches host as non-local `Good game!` and is kept locally; host sends `"  nice   opening \\n "` which arrives as `nice opening`; whitespace-only text and out-of-range quick ids are refused.
7. History/hints: host and guest can read positions at plies 0, 1, 2; guest lacks ply 3; `online_last_move` and `online_move_at` report `e7e5` and `e2e4` from move hints on both sides.
8. Draw flow: guest offers, host sees `draw_offered_to_local`, declines; guest's pending clears with `Draw offer declined.` notice; host offers, guest accepts; both reach draw/`GAME_END_AGREEMENT`; SAN history retained; second draw response refused.
9. Rematch: host requests, guest accepts; both reset to ply 0, ongoing, host color swaps to White, host can move and guest cannot, SAN counts reset.
10. Host `e2e4`; guest resigns; both reach White wins/`GAME_END_RESIGNATION`; guest awaiting flag clears.
11. Guest requests rematch, host accepts; colors swap back to Black host; guest can move.
12. Knight-shuffle sequence of 8 plies (guest/host alternating) reaches threefold claimable on both; host claim is refused (not host's turn); guest claims, awaits snapshot, both reach draw/`GAME_END_THREEFOLD_REPETITION_CLAIM` with 8 SAN entries on each side.
13. Destroying the host makes the guest fail with a message containing `Opponent left`; its position accessor returns `NULL`.

The `WAIT_UNTIL` macro inside this file runs up to 20,000 pump steps per condition (no sleep) and prints a timeout line with the source line and condition if it never holds.

## What is not covered

- **UI:** no automated tests for raylib drawing, hit-testing coordinates, keyboard handling, drag-and-drop, annotations, settings, promotion overlay, or visual layout. Those were smoke-tested manually (see the checklist below and `docs/screenshots/`).
- **Embedded relay and `--relay` mode:** tests cover the relay logic in-process, loopback binding, and the address helpers. The app wiring that starts the embedded relay when hosting on loopback, and the `--relay` CLI mode, are smoke-tested manually (see the checklist below).
- **Online timeout:** `game_timeout` and the timeout result reason are unit-tested; a full 60-second wall-clock flag fall is smoke-tested only in manual play (no injected clock).
- **Timers/expiry:** the 10-minute unfilled-room expiry and 15-second pre-`HELLO` timeout are code-reviewed but not deterministically tested (they use wall-clock helpers, not injected time).
- **Fuzzing/soak:** no fuzz harness for frame decoders or long-running connection soak; decoders are bounded and unit-tested against malformed inputs.
- **Sanitizers:** no ASan/UBSan build profile is wired into `nob` yet. If you add one, use a GCC/Clang toolchain with working sanitizer runtime for the host.
- **Cross-platform:** tests are only run on Windows x64; POSIX branches in `net.c` are not exercised.

## Manual client smoke checklist

Run the single `chess.exe` in two instances on the same PC; hosting starts the embedded relay automatically, so no third terminal or relay process is needed:

```sh
make run                                         # instance 1 (host)
make run                                         # instance 2 (guest)
```

Relay-only mode uses the same binary:

```sh
./build/debug/chess.exe --relay --port 7777      # headless; prints "c-hess relay listening on 0.0.0.0:7777"
```

- [ ] Relay-only mode prints `c-hess relay listening on 0.0.0.0:7777`; a second relay on the same port refuses to start with an "already in use" message; `--help` lists the flags.
- [ ] Host: Home → Host a game → three side cards White/Random/Black → Open room → embedded relay starts on `127.0.0.1:7777` with no extra process and no firewall prompt; Room dialog shows a six-character code with Cancel/Copy. Random picks a side on opening and the guest gets the opposite side.
- [ ] Copy in the Room dialog writes the code to the clipboard, shows check + `Copied`, and toasts `Code copied.` Cancel closes and toasts `Room closed.`.
- [ ] Second instance: Join with code → paste six characters (boxes fill) → Join → both tables open; room tag `CODE` appears beside the brand, toast says `Joined CODE.`.
- [ ] Join errors: `FULL42`, `GONE99`, or a missing code show short error lines with Cancel/Try again; a wrong six-character code shows `Room not found.`.
- [ ] Clocks: both sides show 01:00 at start; White's clock ticks, active side has the lime top accent; under 00:10 turns red with tenths; resets to 01:00 on rematch. Local tables show `∞`.
- [ ] Board orientation: each side sees their own color at the bottom; flip control mirrors board/clocks/names; guest's last-move highlight matches the host after each move.
- [ ] Moves: click-select then target, and drag-and-drop; legal dots/capture rings appear; illegal targets do nothing; check shows red radial + `!` badge; start hint reads `You are White · Your move` / `You are Black · Opponent's move`.
- [ ] Promotion from the seventh rank opens the top/bottom 70×280 column; choosing Q/N/R/B completes the move (`a8=Q` SAN); Esc or clicking elsewhere cancels.
- [ ] Right-click toggles green circles, right-drag draws arrows; left board press clears annotations; annotations work in preview and game over.
- [ ] Move list: SAN updates on both sides; current cell highlighted; clicking move cells or first/prev/next/last shows preview bar `n / live` + `Return to live`, blocks board input/draw/resign, and keeps live clocks running.
- [ ] Chat (online): top-bar chat icon opens the 300×360 popover; quick `GG` and free text reach the other side; Enter sends, X/Esc closes; hidden in local tables.
- [ ] Draw: local `½` immediately agrees a draw; online `½` sends `Draw offered…`, receiver gets Draw offered + Decline/Accept; `Claim draw` appears on a claimable position and ends with `Threefold repetition`/`Fifty-move rule`.
- [ ] Resign: flag opens `Resign?` confirm (Cancel/Resign); both sides show score + `<Side> resigned` + Rematch/Leave.
- [ ] Rematch: request from either side → sender sees spinner on Rematch, receiver gets Decline/Accept → accepting starts a fresh 60s game with swapped colors, cleared chat/annotations.
- [ ] Brand click during an active game opens `Leave table?`; confirming returns to the hub. Kills/leaves: closing the other app shows `Opponent left` / `The opponent disconnected.` with Leave; closing the host instance shows `Connection lost` on the guest.
- [ ] Local table: takeback icon, draw/resign icons, Leave modal; brand click with moves confirms; Rematch restarts fresh.
- [ ] Settings gear: theme Dark/Light, 18 swatches, Papercut/Classic previews, Sound and Coordinates switches all apply immediately; coordinates default off; closing/reopening the app keeps choices (`settings.cfg`).
- [ ] Sound: synthesized cues play on move/capture/check/end/notify when Sound is on; app still runs when audio device is missing.
- [ ] With `CHESS_RELAY` pointing at a headless `--relay` instance, two player instances still connect and play normally.
- [ ] Window resize is not supported (fixed 1280×800); UI stays crisp at 100% Windows scaling.

## Adding tests

1. Add a suite file under `tests/` and declare its entry point in `tests/test.h`.
2. Call `TEST_RUN(your_suite)` from `tests/test_main.c`.
3. Add the `.c` file to `test_sources` and both headers/sources to `test_inputs` in `nob.c` (the explicit input list is what triggers rebuilds).
4. Use `TEST_CHECK`/`TEST_EQ_*` inside focused helper functions; keep each suite deterministic and offline.
5. Run `make test` and update the expected summary in [README.md](../README.md) and this document only if the printed totals change.
