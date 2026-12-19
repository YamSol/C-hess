# Design direction

## Decision log

The first visual direction, **Match Sheet** — warm paper, serif masthead, editorial contents list, vermilion accents — was rejected by the project owner after review. The critique was direct: it read as a personal art project, its game UX was weak, and it ignored mature references that already solve online chess interfaces well.

Two rules now govern the interface:

1. **Copy proven chess UX, do not reinvent it.** [Lichess.org](https://lichess.org) (and its open-source board component, [Chessground](https://github.com/lichess-org/chessground)) is the primary interaction reference. Familiarity is a feature: players should know where the clocks, moves, draw button, and result panel are without learning a new layout.
2. **Design through OpenDesign.** Visual exploration and the interactive prototype are produced with OpenDesign from reference frames, not hand-coded ad hoc. C/raylib code follows an approved prototype and its handoff spec.

The first manual dark client built while wiring local/online play remains functional but is **provisional** and does not define the final look. Its architecture (app state machine, neutral `UiInput`/`UiAction`, `UiAssets`, `theme.h`) is reusable.

## Reference recording

The redesign is grounded in an 8:45, 1920×1080, 60 fps recording of anonymous 1+0 bullet games on Lichess (`2026-12-18 21-57-42.mp4`, supplied by the maintainer). The mouse cursor is not captured, but the resulting board, panel, and dialog states are.

Extraction and review:

- **258 frames** sampled every 2 seconds from 0:10 to the end (first pass).
- Finer slices: **4:56–5:14** at 0.5 s for right-click annotations and history browsing; **8:20–8:46** at 1 s for endgame/result panels.
- Curated full-resolution frames and contact sheets were copied into the OpenDesign project `references/` folder (10 curated state frames, 19 overview sheets, `NOTES.md`). They are research references and are not committed to the repository.

What the recording demonstrates:

### Game screen

- Dark neutral three-column desktop layout: slim top bar; ~24% left info/chat rail; ~44% square board; ~24% right game rail.
- **Board:** thin low-contrast coordinates in the margin; last move highlighted lime/olive on both squares; selected square muted blue; legal moves as dots and capture rings; hover target while dragging; check marked red; right-click drag creates green arrows; right-click click creates green circles; several annotations persist at once and clear on left click; promotion picker overlays the board.
- **Board customization flyout:** 2D/3D toggle, size/brightness/contrast/hue sliders, a 3-column grid of board color presets with a green selected outline, “Show more”; a piece-set flyout with preview rows and green selection; appearance flyout with Light/Dark/Device theme, roundness slider, background image toggle.
- **Right rail:** two large monospaced clocks (active clock with green top accent; low time in deep red with tenths), small `+` button, player rows with presence dots, captured-piece silhouettes and material differential (`+11`, `+2`, `+6`), move list toolbar (flip, first/prev/next/last, more), numbered SAN rows with current move highlighted slate-blue and a thin cursor, action icon row (takeback arrow, draw `½`, resign flag). Start-of-game hint: “You play the white pieces / It's your turn!” plus a green first-move countdown strip.
- **Left rail:** compact game-info card (format icon + “1+0 • Casual • Bullet”, players, live/result line) and a chat card with quick messages (`GG`, `WP`, `TY`, `GTG`, `BYE`) and input placeholder.
- **Game over:** move panel is replaced by the result (`1-0`, `0-1`, `½-½`), an italic line such as “White resigned • Black is victorious” or “White ran out of time • Black is victorious”, a wide **Rematch** button (muted when unavailable), a bright green **New opponent** primary button, and an analysis-board text link. The left info card repeats the result line and offers quick messages.
- **Aborted/left games** show lines like “Black aborted the game” with the same result-panel structure.
- **Play lobby:** Lichess Play page pattern — tabs, large centered panel with subtle watermark, stacked action buttons on the right, info/news cards on the left.

### Interaction details worth copying

- Clock accent moves between players; low time turns red and shows decimals.
- History navigation changes the highlighted move and the board preview without altering the live game.
- Board themes apply immediately across squares, highlights, coordinates, and move colors.
- Annotations are drawn above pieces but below dialogs; several persist simultaneously.
- Settings flyouts overlay the right rail with a back-chevron header and solid-green selected rows.
- Motion is functional and quick (state changes, hover, fade), never decorative.

## What C-hess adopts — and what it does not

C-hess is not a Lichess clone in branding or scope. It adopts Lichess's proven **layout, density, hierarchy, controls, and feedback patterns** under its own brand:

| Adopt | Leave out (not in C-hess V1) |
|---|---|
| Dark neutral palette, green single accent, compact 3-column table | Lichess wordmark, logo, names, AGPL code, or copied assets |
| Board dominance, selection/last-move/check/promotion feedback | Matchmaking pool, ratings, tournaments, puzzles, learn/watch/community nav |
| Right-rail clocks, captures, move sheet, navigation, action icons | “Analysis board” action; engine is out of scope |
| Left-rail game info + quick chat (chat is a backend addition) | Accounts, sign-in, friends, lobbies with spectators |
| Play/home hub with real modes: **Local table**, **Host a game**, **Join with code** | “Play against computer” and other non-existent modes |
| Settings flyout for theme, board presets, piece sets, sound/coordinates | 3D boards, hue/contrast engine, background image upload (optional later) |
| Lichess-style result panel: result, reason, Rematch, Leave/New table | “New opponent” matchmaking button |

No dead navigation: if a mode or action does not exist, it is not shown.

## Brand and visual tokens

These tokens come from the reference and the OpenDesign brief. The final prototype may refine exact values; porting should update this table and `src/ui/theme.h` together.

| Role | Value |
|---|---|
| Page background | `#161512` (warm near-black) |
| Panel surface | `#262421`; raised/hover `#2e2c29` / `#3a3835` |
| Text | `#e8e6e3`; muted `#9b9893`; dim `#6f6c68` |
| Primary green | `#629924`; hover `#6faf2c`; bright settings highlight ~`#7cb342` |
| Active clock accent | Lime green line ~`#9bbd4d` |
| Last move highlight | `#9fb56b` tone, translucent over board |
| Selected square | Muted blue (~`#5a729a`) |
| Legal target dot / capture ring | Subtle dark/light overlay, consistent across themes |
| Check / danger | `#c94a4a` / `#e05252`; low clock background `#7f1d1d`–`#8b1a1a` |
| Annotation green | `#6fbf4a` / ~85% opacity |
| Borders | 1 px `rgba(255,255,255,.06)`; focus rings in green |
| Radii | 4–6 px panels/buttons; 3–4 px inputs |
| Shadows | Minimal or none |
| UI sans | IBM Plex Sans (400/500/600) — open-source, bundle TTF for raylib |
| Numbers / notation | IBM Plex Mono (400/500/600) with tabular numerals, clocks 34–44 px |

Board theme presets: Brown, Green, Blue, Purple, Grey, Paper, Wood, Olive, Rose, Slate, Sand, Night, Aqua, Coral, Ink, Moss, Lavender, Wine (see the OpenDesign prototype). Piece sets: Papercut plus at least one more; only ship sets whose licenses allow redistribution, and update `assets/CREDITS.md`.

Legacy fonts (DM Serif Display, IBM Plex Mono) and the existing paper palette stay for the old menu only until the port replaces it; new screens must not extend Match Sheet.

## Target geometry at 1280×800

The product is a fixed 1280×800 desktop window. Browser prototypes center a fixed 1280×800 stage (scaled down for smaller viewports), never a mobile layout.

Reference proportions adapted to 1280×800:

- top bar ~52 px; content starts around y = 68;
- horizontal margins ~48 px; columns roughly 264 px (left rail), 560 px (board/center), 312 px (right rail) with ~24 px gaps;
- 560×560 board at x = 336 gives 70 px squares; vertical room for labels and rails; 800 px height leaves room below for the second clock/actions;
- right rail: opponent clock/player block → move sheet toolbar/list → action row → own clock/player block; on game over, result panel replaces the move sheet/actions;
- bottom of the board aligns with the side rails' content; no page scroll at 1280×800;
- dialogs (host room, join errors, disconnect) overlay or replace the center/right content; settings flyout slides over the right rail with a back-chevron header.

The OpenDesign prototype and `DESIGN_SPEC.md` are the pixel-level source of truth once accepted; update exact coordinates here after review.

## Screen and state inventory

The prototype and port target the following reachable states (the demo switcher in the prototype exposes them directly):

| Group | States |
|---|---|
| Play & tables | Play hub; Host · choose side; Host · room code and waiting; Host · relay error; Join · enter code; Join · connecting; Join · not found; Join · room full; Join · expired; Local table · takeback available |
| Game | Start of game · first-move hint; active midgame; selected piece · legal moves; move pending · waiting; low clock; check; promotion overlay; annotations · arrows and circles; draw offer sent; opponent offers a draw; claim draw available; chat active · quick messages |
| Settings | Overview; board presets; piece sets; theme |
| Game over | Checkmate win; resignation loss; timeout loss; draw agreed; rematch offered/waiting; opponent offers rematch |
| Connection & relay | Connection lost; opponent left; relay unreachable |

Every state must be reachable through the UI itself; the switcher is only a review aid.

## Feature gap: what the C backend still needs

The current backend already supports local play, accept/decline draw, draw claim (50-move/threefold on the side to move), resignation, rematch with color swap, disconnect handling, local undo, and flip. The new design intentionally shows the following items; each needs work in C:

| Design feature | Current state | Work required |
|---|---|---|
| Clocks / timeout | Not implemented | Add per-side clock state (initial time, increment) to the table session; host ticks and broadcasts authoritative remaining time or flags; add timeout result/reason to `Game` or session; protocol snapshot fields or a `CLOCK` message; host authority; tests. Prototype clock behavior is a visual mock. |
| Chat + quick messages | Not implemented | Add a `CHAT` game message carrying a bounded quick-phrase id or short text (no free-form HTML); relay remains opaque; guest/host deliver to chat panel; sanitize and cap length; tests. Quick buttons `GG/WP/TY/GTG/BYE`; optional text input later. |
| Right-click annotations | Not implemented | UI-only overlay: drag = arrow, click = circle, multiple allowed, left-click/move clears. No protocol change or opponent visibility in V1. Keep annotations in `app` or a `ui/annotations` module. |
| Board presets (18 themes) | Single sage/cream palette | Move theme definitions into a data table; apply colors to squares, last move, selection, check, move highlight, coordinates; persist selection. No protocol change. |
| Piece-set picker (2+ sets) | One Papercut PNG set | Render prototype sets as SVG outlines; for raylib bundle additional licensed piece PNG/TTF set(s) and add to `UiAssets`; update `assets/CREDITS.md`; no protocol change. |
| Drag-and-drop moves | Click-click only | UI input: pointer-down on own piece starts drag, ghost follows cursor, target highlight, drop applies; release off-target cancels; keep click-click as fallback. No core/protocol change. |
| Premove / hover highlight | Not implemented | Optional after drag/drop; premove requires turn-independent input state and host validation (rejections already supported). |
| History browsing (first/prev/next/last) | Not implemented; table always shows live position | Add `view_ply` preview offset in app; render historical `Position` from snapshots/SAN; disable move input while browsing; “return to live” on new move; host/guest need readable history (`Game.plies` for local/host; guest has SAN list but not historical positions — either request/retain snapshots or restrict guest preview to available history). |
| Takeback online | Local-only undo | Add `TAKEBACK_REQUEST`/`TAKEBACK_RESPONSE` kinds; host undoes two plies (or one on request) and broadcasts a snapshot; guest truncates sheet if ply moves backward. Host local undo already exists. Multi-ply takebacks are playable via existing `DRAW_RESPONSE`-style flow. |
| Draw claim “by intended move” | Claim only when position/clock has already reached threshold | Optional FIDE completeness: test whether the move about to be played would create the third repetition/50-move state before making it. Core addition + tests. |
| Quick rematch/draw banners | Buttons in action grid | Visually match prototype banners/states; logic already exists. |
| Sound toggle | No audio | Add optional raylib audio init with graceful failure, move/capture/check sounds, persisted mute toggle; does not block play if audio device is absent. |
| Settings persistence | None | Persist theme/board/piece/sound/coordinates to a small config file next to app data (or exe dir); load on `app_init`; handle missing/corrupt file gracefully. |
| Responsive/scaled stage | Fixed 1280×800 window | Optional later: render at 1280×800 to a render target and letterbox/scale; not needed for V1 desktop. |
| Reconnect/resume | Out of scope | Would need session tokens, room persistence, and state sync; explicitly deferred. |

Backend changes must keep the rules core free of raylib and keep protocol payloads length-checked. Each new message needs codec tests, relay loopback coverage if forwarded, and an online loopback scenario.

## OpenDesign workflow

- **Project:** `chess-redesign` in the local OpenDesign workspace.
- **Confirmed brief:** product prototype, **web** (desktop-first HTML stage as the design-reference medium), **product shell** scope, **polished** fidelity.
- **Inputs:** `references/NOTES.md` (observed UX inventory and constraints), ten curated full-resolution frames (`01-game-active.jpg` … `10-aborted-game-panel.jpg`), and nineteen overview sheets in `references/video-overview/`.
- **Primary prompt:** build a fixed 1280×800 dark stage that copies Lichess layout/density/controls, branded C-hess only, with Play hub, Host/Join flows, game screen, board interactions and annotations, settings flyout, game-over and disconnect states, plus `DESIGN_SPEC.md` for the C/raylib port.
- **Delivered artifacts (checked in under [`design/`](../design/README.md)):** `index.html`, `styles.css`, `game.css`, `js/engine.js`, `js/data.js`, `js/app.js`, bundled IBM Plex Sans/Mono WOFF2 files with OFL texts, `DESIGN_SPEC.md` (tokens, 1280×800 coordinates, component/interaction reference, state model, backend additions, accessibility notes, deviations), and clean 1280×800 screenshots.

**Status:** the OpenDesign prototype is **delivered and in review**; it is not yet accepted as final nor ported to raylib. It exposes 36 demo states through a switcher above the fixed 1280×800 stage. OpenDesign QA loaded all 36 states in headless Chrome with zero console errors and verified the game rail against 26 game-table variants. A follow-up review fixed the captured-pieces material rows (they were dark-on-dark rather than clipped); captured pieces now use a readable monochrome palette. Known prototype limits are deliberate and recorded in `design/DESIGN_SPEC.md` §10: the opponent, clocks, chat, and relay outcomes are simulated; `Papercut` and `Classic` share vector geometry as finish variants; the prototype relay default is `127.0.0.1:4747` while the C client uses `127.0.0.1:7777`; `New opponent` routes to the Play hub and opens host side selection.

| Prototype snapshot | |
|---|---|
| ![Play hub](../design/screenshots/home.png) | ![Active game table](../design/screenshots/game.png) |
| ![Board annotations](../design/screenshots/annotations.png) | ![Board settings flyout](../design/screenshots/settings-board.png) |

See [../design/README.md](../design/README.md) for how to run the prototype and what is real versus simulated, and [../design/DESIGN_SPEC.md](../design/DESIGN_SPEC.md) for the full handoff.

## Port plan (after design acceptance)

1. **Assets:** add IBM Plex Sans/Mono TTF files (woff2 cannot be loaded by raylib's font loader) with OFL licenses; add the second piece set with a compatible license; keep loader validation strict.
2. **Theme/tokens:** replace `src/ui/theme.h` with the dark token set and layout constants from `DESIGN_SPEC.md`; add board theme table.
3. **UI modules:** split drawing into `board_view` (geometry/input mapping), `table_screen`, `home_screen`, `lobby_modals`, `settings_flyout`, `annotations`; keep `UiInput`/`UiAction` as the app boundary.
4. **App state:** add `color-scheme/board/piece` settings, `view_ply` history preview, drag state, annotation overlay, modal/flyout state, chat/toasts; keep `app_table_*` adapters.
5. **Backend gaps:** clocks, chat, takeback online, claim-by-intended-move (order by risk/benefit; clocks/chat are the largest protocol changes).
6. **Verification:** extend headless tests for every protocol/session change; manual checklist in [testing.md](testing.md) updated for drag/drop, annotations, themes, clocks, chat; capture final screenshots for README.
7. **Remove the old shell:** delete Match Sheet-specific drawing and legacy DM Serif assets if unused; update README/docs/credits.

## Acceptance criteria for the redesign

- At 1280×800, the board is the dominant element, rails are aligned and scroll-free, and every visible control works or opens a clearly defined state.
- All states in the inventory are reachable; no dead nav or placeholder copy.
- Clock, move sheet, action icons, result panel, and settings flyout read like Lichess to a regular chess player while carrying only C-hess branding and real modes.
- Board interaction covers click-to-move, legal markers, last-move/check/selection states, promotion, and right-click annotations; drag-and-drop is included in the final port.
- Every new protocol/session feature has headless tests; the client still runs from `make run` with only w64devkit.
- README, architecture, testing, design docs, credits, and screenshots reflect the shipped UI.

## References

- [Lichess.org](https://lichess.org) — live product and the reference recording.
- [Chessground](https://github.com/lichess-org/chessground) — open-source board UX feature list (arrows/circles, premoves, drag/drop, last move, check, destinations).
- Recorded video: `2026-12-18 21-57-42.mp4` (local reference, not in repo).
- Redesign prototype: OpenDesign project `chess-redesign` (local workspace; `DESIGN_SPEC.md` is the handoff artifact).
