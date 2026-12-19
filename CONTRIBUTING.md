# Contributing to C-hess

C-hess is a C11 online chess client with a pure rules core, a small room-code relay, and a raylib desktop front end. Contributions are welcome while the project is in active development. For larger changes, open an issue first so the approach can be agreed on before a big patch.

## Set up

Requirements:

- Windows x64
- [w64devkit](https://github.com/skeeto/w64devkit) 2.x on `PATH` (GCC, GNU Make, gdb) — or just use `run.cmd`, which finds it or bootstraps a portable copy automatically
- Git

```powershell
git clone https://github.com/YamSol/C-hess.git
cd C-hess
.\run.cmd test
.\run.cmd
```

PowerShell equivalents with w64devkit on `PATH`: `make test`, `make run`.

Everything else is vendored: raylib 6.2 (`vendor/raylib/`), `nob.h` (`nob.h`), fonts and pieces (`assets/`).

## Before opening a pull request

```powershell
.\run.cmd test       # all headless suites, zero failures
.\run.cmd release    # optimized client (includes the embedded relay) must build without warnings
```

Also do at least one manual smoke test of the client flow you changed. The manual checklist is in [docs/testing.md](docs/testing.md#manual-client-smoke-checklist). For UI changes, include a 1280×800 screenshot (window client area only) in the pull request.

## Ground rules

- **Rules live in `src/chess/`.** No raylib, socket headers, file I/O, or malloc there. The UI and network layers must never re-implement chess rules.
- **Keep layers honest.** `protocol/` has no chess or socket dependency; `net/` is the only code including OS socket headers; `ui/` is the only code including raylib (`main.c` uses raylib for the window/CLI and `OnlineSession` stays raylib-free); the relay never parses game payloads beyond frame bounds; app state is raylib-free and talks to the UI through `UiInput`/`UiAction`.
- **No attribution noise.** Do not add tool, agent, or AI names as authors, co-authors, commit trailers, or generated-by lines in commits, PRs, issues, docs, or assets. Commit under your own name.
- **Small, atomic commits.** One logical change per commit, imperative summary, and a body explaining the *why* when it is not obvious. Keep the tree buildable at each commit.
- **Don't drive-by redesign.** The visual direction is set in [docs/design.md](docs/design.md) and produced through OpenDesign. Bug fixes and mechanical cleanups are welcome; a new palette, layout language, or icon style needs an issue and an approved reference prototype.
- **No new dependencies casually.** Prefer what is already vendored. If a dependency is added, pin the version, add its license to `assets/CREDITS.md` or `vendor/README.md`, and update the build script.
- **Never commit secrets.** Relay addresses or test keys belong in local environment variables, not in tracked files.

## Code style

- **Language:** C11, no compiler extensions. Strict flags are always on (`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes`). First-party code builds warning-free; do not silence warnings with pragmas unless unavoidable and explained.
- **Formatting:** 4 spaces, no tabs, braces on the same line for functions in existing files, `/* ... */` for short trailing comments in interfaces. Match the surrounding file before introducing a new pattern. Names are `snake_case`; public names carry their module prefix (`position_`, `movegen_`, `game_`, `protocol_`, `net_`, `conn_`, `online_`, `app_`, `ui_`).
- **Types:** `<stdint.h>` fixed-width types for wire/state data; `bool` for success/conditions; enums for closed sets. Avoid `int` in structs and binary layouts.
- **Memory:** core structs are caller-owned and fixed-capacity; no hidden allocations. If a module must allocate, provide one `create`/`destroy` pair and document the size. `Conn` (~74 KB), `Game` (~330 KB), `App` (~350 KB), `OnlineSession` (~1 MB with guest history), `Relay` (~5 MB), and `Ui` assets must not live on small stacks.
- **Errors:** validate at API boundaries and return `false`/error enums without mutating on failure. Internal invariants use `assert()`. Wire decoders check lengths, trailing bytes, enum ranges, and indices.
- **Strings:** no unbounded `strcpy`/`sprintf`; use bounded copies and `snprintf` with checked results where relevant. Protocol fields are length-prefixed and not NUL-terminated on the wire.
- **Macros:** macros are welcome for constants, capacity limits, small pure accessors, and flag masks. Do not hide control flow or side effects in macros.
- **Tests:** every core rule, protocol codec, and session behavior change needs a headless test in `tests/`. See [docs/testing.md](docs/testing.md#adding-tests) for the harness and registration steps.

## Recipes

### Add or change a chess rule

1. Change the smallest layer possible: `position.c` (legality basics), `movegen.c` (generated moves), `game.c` (results/draws), `san.c` (notation).
2. Add a targeted FEN-based case to `tests/test_fen.c`, `tests/test_game.c`, or `tests/test_san.c`.
3. Run perft (`tests/test_perft.c`). A movegen change must keep all six reference positions green; if a new reference case is added, extend the table in [docs/testing.md](docs/testing.md).
4. Verify `test_make_unmake` still passes: incremental hash and exact undo are non-negotiable.

### Add a protocol message

1. Add a `MessageKind` value in `src/protocol/protocol.h` inside the correct range (`0x01–0x1F` session/relay, `0x20–0x3F` game). Reserve a new value; do not renumber existing ones.
2. Add encode/decode helpers in `protocol.c` with pooled primitive writers/readers (`writer_u8/u16/u32/bytes`, `reader_*`), exact-length checks, and enum/range validation. Frame encoders must never write a payload into the same buffer they later frame unless the payload is copied to a local buffer first.
3. If the relay must interpret it, implement handling in `src/relay/relay.c` (including state guards and error paths). Game messages are forwarded opaquely; no relay change is needed unless routing changes.
4. Handle it in `src/online.c` on the correct side, with explicit state and payload-length validation. Unexpected kinds or states fail closed (`fail_with`), not silently.
5. Add codec tests in `tests/test_protocol.c` (round trip, truncation, extra bytes, invalid values). Add relay coverage in `tests/test_relay.c` if the relay handles it, and an end-to-end scenario in `tests/test_online.c`.
6. Update the message tables in [docs/architecture.md](docs/architecture.md), bump `PROTOCOL_VERSION` if the change is not backward compatible, and update the docs/testing coverage.

### Add or change UI behavior

1. Keep the design direction from [docs/design.md](docs/design.md) and [design/DESIGN_SPEC.md](design/DESIGN_SPEC.md) (`src/ui/theme.c` owns palettes and the 18 board-theme token rows). No ad-hoc theme or layout language.
2. `UiInput` in `ui.h` is the only input source for `app.c`; add neutral fields there (mouse pressed/down/released, right-button, keys, typed text, paste) rather than calling raylib from `app.c`. Clipboard access goes through `ui_clipboard_set/get`.
3. Draw and hit-test must share the same layout helpers or button/control list builders (`home_action_rect`, `table_controls`, `footer_layout`, `result_layout`, `modal_layout`, settings/chat rects, `move_cell_rect`). A new clickable control needs a `UiAction` returned by `ui_hit_test` and a case in `app.c`.
4. Table behavior must go through `app_table_*` / `online_*` APIs; never read or mutate `local_game` from `ui.c`. New persistent preferences go through `src/settings.c` and `App` fields; never write settings from `ui.c`.
5. Online protocol/session additions need codec tests in `tests/test_protocol.c` (and relay/online loopback scenarios as applicable). Update `docs/architecture.md`, `README.md`, and the manual checklist in [docs/testing.md](docs/testing.md); test both a 1280×800 window and the affected local/online states.

### Change the build

- `nob.c` is the only build definition. Add new source/header files to the explicit `*_sources` and `*_inputs` arrays; the input lists are required for rebuild detection.
- Do not duplicate compiler flags or source lists in `Makefile`; it is only a launcher.
- Test both `make test`, `make release`, and a clean `make clean && make` after build changes.

## Commit and PR checklist

- [ ] Commit(s) are atomic and self-explanatory; no tool/agent attribution anywhere.
- [ ] `make test` passes; totals in README/testing docs updated only if they changed.
- [ ] `make release` builds without warnings.
- [ ] Docs updated for behavior, protocol, architecture, or design changes.
- [ ] UI change verified manually and screenshot attached.
- [ ] New third-party assets have a license and are credited in `assets/CREDITS.md` or `vendor/README.md`.

## Reporting bugs and security issues

Open a GitHub issue at <https://github.com/YamSol/C-hess/issues> with steps to reproduce, expected vs. actual behavior, and the exact build/test output or relay log lines. For anything security-sensitive (for example, a crash reachable from a malformed frame), describe the impact without publishing a working exploit; the project has no formal security contact or bug bounty yet.
