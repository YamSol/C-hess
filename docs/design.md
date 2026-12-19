# Design direction

## Decision log

The first visual direction, **Match Sheet** — warm paper, serif masthead, editorial contents list, vermilion accents — was rejected by the project owner after review. The critique was direct: it read as a personal art project, its game UX was weak, and it ignored mature references that already solve online chess interfaces well.

Two rules now govern the interface:

1. **Copy proven chess UX, do not reinvent it.** [Lichess.org](https://lichess.org) (and its open-source board component, [Chessground](https://github.com/lichess-org/chessground)) is the primary interaction reference. Familiarity is a feature: players should know where the clocks, moves, draw button, and result panel are without learning a new layout.
2. **Design through OpenDesign.** Visual exploration and the interactive prototype are produced with OpenDesign from reference frames, not hand-coded ad hoc. C/raylib code follows an approved prototype and its handoff spec.

The first manual dark client built while wiring local/online play remains functional but is **provisional** and does not define the final look. Its architecture (app state machine, neutral `UiInput`/`UiAction`, `UiAssets`, `theme.h`) is reusable.

### Simplification pass

The first OpenDesign prototype (a faithful copy of Lichess's full three-column table) was reviewed by the project owner and rejected as **too verbose for a desktop application**: too much text, too much information, too many markings. The redesigned pass keeps the proven Lichess interaction model but strips the interface to a quiet desktop tool:

- **Play hub:** a single centered 360 px column with the heading `Play`, three action rows (**Local table**, **Host a game**, **Join with code**), and one small relay line with inline edit. No hero, watermark, descriptive cards, chips, numbered steps, or top-nav links.
- **Game screen:** the left rail (game-info card + chat) and the captured-pieces/material rows are removed. A 560×560 board and a 312 px right rail are centered as a two-column composition under a slim top bar. Chat is a 300×360 popover opened from the top-bar icon.
- **Right rail:** opponent name + clock → move panel with one quiet icon row (flip, first, prev, next, last, draw, resign; local adds takeback) → own name + clock. No presence dots, format labels, LIVE/FINAL tags, or material rows.
- **Game over:** score + one short reason + **Rematch** (primary) and **Leave** (secondary). `New opponent` and ghost links are removed; incoming/declined rematch states remain.
- **Copy:** sentence-case labels only. Eyebrows, uppercase micro-labels, helper paragraphs, status dots, decorative dividers/icons, and non-functional markings are gone.
- **Defaults:** board coordinates start **off**; example annotations appear only in the annotations demo state.
- **Dialogs:** all 400 px wide and terse (side choice + Open room; `Room` with code, waiting line, Copy/Cancel; `Join a game` with six boxes; short system dialogs). Settings is a single 320 px panel with Theme, Board (18 swatches), Pieces, Sound, Coordinates.

All 36 demo states and behaviors remain. The simplified handoff is [design/DESIGN_SPEC.md](../design/DESIGN_SPEC.md).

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
| Dark neutral palette, green primary actions, lime active-clock accent | Lichess wordmark, logo, names, AGPL code, or copied assets |
| Board dominance, selection/last-move/check/promotion feedback, right-click annotations | Matchmaking pool, ratings, tournaments, puzzles, learn/watch/community nav |
| Right rail with clocks, move sheet, navigation, draw/resign icons | Captured-piece and material rows (deliberately removed in the simplification pass) |
| Chat as a popover with quick messages (`GG/WP/TY/GTG/BYE`) and compact input (backend addition) | Left game-info/chat rail, presence dots, format labels, LIVE/FINAL tags |
| Centered Play hub with only real modes: **Local table**, **Host a game**, **Join with code**, plus one relay line | Hero/watermark panels, descriptive cards, steps, chips, top-nav links |
| Single-panel settings for theme, 18 board presets, pieces, sound, coordinates (off by default) | 3D boards, hue/contrast engine, background image upload (optional later) |
| Terse result panel: score, short reason, **Rematch** + **Leave** | “New opponent” matchmaking button, analysis links, extra ghost actions |

No dead navigation: if a mode or action does not exist, it is not shown. Extra explanation is removed, not shortened.

## Brand and visual tokens

Final delivered tokens (dark default; light theme variants in [DESIGN_SPEC.md §3.2](../design/DESIGN_SPEC.md)). Porting should update `src/ui/theme.h` from this table and the spec together.

| Role | Value |
|---|---|
| Page background / stage | `#161512` |
| Panel surface | `#262421`; raised `#302e2b`; hover `#34322f` |
| Text | `#e9e7e3`; muted `#a6a39d` |
| Selected control outline | `#d6d2ca` |
| Primary green | `#4f7f1f`; hover `#528320`; active `#47731b` |
| Active clock accent | Lime `#9bbd4d` (3 px top accent) |
| Danger / confirm | `#a63838`; hover `#b24343`; danger text `#f0a3a3` |
| Low clock (<10 s) | Background `#7f1d1d`, border `#d36b6b`, text `#f4dada` |
| Current move cell | `#303b48` |
| Focus ring | `#8fb7ef` |
| Annotation green | `#63b84a` |
| Borders | 1 px `rgba(255,255,255,.07)`; strong `rgba(255,255,255,.13)` |
| Radii | 3–4 px controls/inputs; 6 px panels; 7 px modal cards; 10 px switches |
| Shadows | Only on overlays (settings, chat popover, modals) |
| UI sans | IBM Plex Sans (400/500/600) — bundle TTF for raylib; WOFF2 in prototype |
| Numbers / notation | IBM Plex Mono (400/500/600), tabular numerals; clocks 40 px, room code 40 px, SAN 12.5 px |

Board theme presets (18, all visible in the settings grid): Brown (default), Green, Blue, Purple, Grey, Paper, Wood, Olive, Rose, Slate, Sand, Night, Aqua, Coral, Ink, Moss, Lavender, Wine. Board state overlays are fixed across themes: blue selection (`rgba(66,110,170,.84)`), 18 px quiet-target dot, 58 px capture ring, red radial check + `!` badge. Coordinates default **off**. Piece sets: `Papercut` and `Classic` (finish variants of the same geometry in the prototype); the raylib port needs a genuinely distinct second set with a redistributable license and updated `assets/CREDITS.md`.

The port replaced the legacy paper palette and DM Serif Display fonts entirely; the client now ships IBM Plex Sans/Mono TTFs (with the OFL texts) and the dark/light token sets above.

## Target geometry at 1280×800

The product is a fixed 1280×800 desktop window. Browser prototypes center a fixed 1280×800 stage (scaled down for smaller viewports), never a mobile layout.

Final delivered geometry at 1280×800 (see [DESIGN_SPEC.md §4](../design/DESIGN_SPEC.md) for element-level coordinates):

- **Top bar:** 52 px, same `--bg` as the stage, no border, 24 px side padding. Home = brand + gear. Local game = brand + gear. Online game (incl. game over) = brand + room-code tag + chat icon + gear. No nav links, relay chip, or sound button.
- **Play hub:** one 360 px centered column (`x=460..820`): `Play` heading (30/600), three 360×54 action rows with 8 px gaps, then an 18 px-gapped relay line with inline edit. No hero/watermark/descriptions.
- **Game table:** two columns centered in `x` and `y` under the bar: board 560×560 at `(192,146)` (70 px squares) + 24 px gap + right rail 312×560 at `(776,146)`; 192 px side margins and 94 px vertical margins. No left rail.
- **Right rail:** top player block 82 px (name row + 60 px clock) → 12 px gap → move panel 312×372 (icon row 42 px + move list/result) → 12 px gap → bottom player block 82 px. Total 560 px, no overflow.
- **Chat popover:** 300×360 overlay at `x=956..1256`, `y=60..420` (top 8 px inside the screen area, right 24 px), above game content but below settings/modals/system dialogs.
- **Dialogs:** every modal is 400 px wide, centered over a dim scrim; no header close X. Settings is a single 320×748 right panel (`x=960..1280`, `y=52..800`) with Theme, Board grid, Pieces, Sound, Coordinates.

The OpenDesign prototype and `DESIGN_SPEC.md` are the pixel-level source of truth; porting follows those values.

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

## Feature status: what the raylib port implemented

The V1 backend already supported local play, accept/decline draw, draw claim (50-move/threefold on the side to move), resignation, rematch with color swap, disconnect handling, local undo, and flip. The port added the remaining UI and backend pieces:

| Design feature | Status in C client | How it works |
|---|---|---|
| Clocks / timeout | **Done** | Host-authoritative 60 s + 0 clock in `online.c`; host ticks from a monotonic clock, broadcasts `CLOCK_UPDATE` on every state change and every 0.5 s, flags at zero and emits `GAME_END_TIMEOUT`; guest interpolates from its local receive time and never flags. Local tables show untimed `∞`. |
| Chat + quick messages | **Done** | `MSG_CHAT` carries a quick id (`GG/WP/TY/GTG/BYE`) or sanitized text ≤160 chars; relay forwards opaquely; bounded 64-entry local log; top-bar popover with quick row and input; cleared on rematch; hidden in local games. |
| Right-click annotations | **Done** | UI-only: right-click toggles a circle, right-drag draws an arrow, dedupe exact arrows, left board press clears; max 32; drawn above pieces. Not transmitted. |
| Board presets (18 themes) | **Done** | `src/ui/theme.c` holds the 18 token rows; swatch grid applies immediately and persists. |
| Piece-set picker (2 sets) | **Done** | Papercut (CC BY 4.0) and Classic/Chessnut (Apache 2.0) PNG sets in `assets/pieces/`; previews and board swap live; persisted. |
| Drag-and-drop moves | **Done** | Pointer-down arms drag at 4 px, 64 px ghost, legal-target hover overlay, drop applies (including promotion); click-to-move retained; release on origin keeps selection. |
| Premove | Not implemented | Out of scope for V1; host validation of rejected moves already handles stale/illegal requests. |
| History browsing | **Done** | `view_ply` preview in `app.c`; local/host read `Game.plies`, guest keeps per-ply `Position` snapshots; move controls and move cells navigate; Return to live; input/draw/resign/takeback blocked while browsing; clocks keep running live. |
| Last-move highlight for guest | **Done** | `MSG_MOVE_HINT` (from/to squares) sent after snapshots with a move; guest stores per-ply hints so live and preview highlights match the host. |
| Takeback online | Not implemented | Local takeback works; the simplified online control row has no takeback button. Would need request/response messages + host two-ply undo. |
| Draw claim “by intended move” | Not implemented | Claim works when the live position/clock already qualifies; intended-move claims are optional FIDE completeness. |
| Quick rematch/draw banners | **Done** | Footer pending/offered banners and rematch prompt match the prototype; logic uses existing session flags. |
| Sound | **Done** | Optional raylib audio init with graceful fallback; synthesized move/capture/check/end/notify tones; Sound toggle persists. |
| Settings persistence | **Done** | `settings.cfg` next to the executable (`src/settings.c`), loaded on `app_init`; corrupt/missing file falls back to defaults; coordinates default off. |
| Random host color | **Added beyond prototype** | Host dialog offers White / Random / Black; Random picks a side when Open room is pressed. |
| Responsive/scaled stage | Not implemented | Fixed 1280×800 window; render-target letterboxing is optional future work. |
| Reconnect/resume | Out of scope | System dialogs (connection lost / opponent left) show a single Leave action; room persistence and resume tokens are deferred. |

Protocol changes stayed length-checked and headless-tested: codec tests, relay loopback coverage, and online loopback scenarios cover clock, chat, move hints, guest history, and timeout results.

## OpenDesign workflow

- **Project:** `chess-redesign` in the local OpenDesign workspace.
- **Confirmed brief:** product prototype, **web** (desktop-first HTML stage as the design-reference medium), **product shell** scope, **polished** fidelity.
- **Inputs:** `references/NOTES.md` (observed UX inventory and constraints), ten curated full-resolution frames (`01-game-active.jpg` … `10-aborted-game-panel.jpg`), and nineteen overview sheets in `references/video-overview/`.
- **Primary prompt:** build a fixed 1280×800 dark stage that copies Lichess layout/density/controls, branded C-hess only, with Play hub, Host/Join flows, game screen, board interactions and annotations, settings flyout, game-over and disconnect states, plus `DESIGN_SPEC.md` for the C/raylib port.
- **Delivered artifacts (checked in under [`design/`](../design/README.md)):** `index.html`, `styles.css`, `game.css`, `js/engine.js`, `js/data.js`, `js/app.js`, bundled IBM Plex Sans/Mono WOFF2 files with OFL texts, `DESIGN_SPEC.md` (tokens, 1280×800 coordinates, component/interaction reference, state model, backend additions, accessibility notes, deviations), and clean 1280×800 screenshots.

**Status:** the **simplified pass** is **ported to the C11 + raylib client** (commit `9dbffa6` and follow-ups). OpenDesign kept all 36 demo state IDs and reported 94/94 headless-Chrome checks passing across them with 0 console errors (board 560×560, rail 312×560 in every game-table state). Known prototype limits are deliberate and recorded in `design/DESIGN_SPEC.md` §10: the opponent, clocks, chat, and relay outcomes are simulated in the prototype; `Papercut` and `Classic` share vector geometry there while the C client ships Papercut and Chessnut (Classic); the prototype relay default is `127.0.0.1:4747` while the C client uses `127.0.0.1:7777`; `New opponent` was removed and game over offers only Rematch and Leave.

| Prototype snapshot (design reference) | |
|---|---|
| ![Play hub, simplified](../design/screenshots/home.png) | ![Active game table, simplified](../design/screenshots/game.png) |
| ![Board annotations](../design/screenshots/annotations.png) | ![Chat popover](../design/screenshots/chat.png) |
| ![Board settings flyout](../design/screenshots/settings-board.png) | ![Game over](../design/screenshots/game-over.png) |

The shipped client screenshots are in [`docs/screenshots/`](screenshots/home.png) (home, game, chat, settings, promotion, result, light theme). See [../design/README.md](../design/README.md) for how to run the prototype and what is real versus simulated, and [../design/DESIGN_SPEC.md](../design/DESIGN_SPEC.md) for the full handoff.

## Port outcome (completed)

1. **Assets:** IBM Plex Sans/Mono TTFs (Regular/Medium/SemiBold) with OFL texts added; Classic piece set added as Chessnut (Apache 2.0) PNGs rasterized from the Lichess collection; legacy DM Serif files removed.
2. **Theme/tokens:** `src/ui/theme.c` owns dark/light palettes, 18 board-theme rows, layout constants, and piece-set ids; `theme.h` keeps the 1280×800 geometry.
3. **UI modules:** retained the `UiInput`/`UiAction` + `app` boundary; split rendering into `ui.c` (layout, hit testing, screens, modals, settings, chat, toast), `theme.c`, `icons.c`, and `assets.c` rather than one file per screen.
4. **App state:** added persistent settings, modal stages, relay inline edit, chat draft/log, `view_ply`, drag state, annotation array, toasts, and sound cues; kept `app_table_*` adapters and added `app_table_position_at` / `app_table_last_move_at` / clock accessors.
5. **Backend:** clocks/timeout, chat, move hints, guest history snapshots, and timeout results are implemented and tested. Online takeback and claim-by-intended-move remain out of scope; the simplified online control row does not expose takeback.
6. **Verification:** headless totals rose to 13,812 checks; two-instance manual QA covered embedded relay hosting/joining, clocks, moves, chat, preview, resign, rematch color swap, claim draw, promotion, drag-and-drop, leave confirm, opponent-left, settings persistence/light theme, and both piece sets; shipped-client screenshots are in `docs/screenshots/`.
7. **Old shell removed:** Match Sheet drawing, theme, and DM Serif assets are gone.

## Acceptance criteria for the redesign

- At 1280×800, the board is the dominant element, the centered two-column table is aligned and clip-free, and every visible control works or opens a clearly defined state.
- All states in the inventory are reachable; no dead nav or placeholder copy; the interface stays terse (labels, not explanations).
- Clock, move sheet, action icons, result panel, chat popover, and settings flyout read like Lichess to a regular chess player while carrying only C-hess branding and real modes.
- Board interaction covers click-to-move, legal markers, last-move/check/selection states, promotion, and right-click annotations; drag-and-drop is included in the final port.
- Every new protocol/session feature has headless tests; the client still runs from `make run` with only w64devkit.
- README, architecture, testing, design docs, credits, and screenshots reflect the shipped UI.

## References

- [Lichess.org](https://lichess.org) — live product and the reference recording.
- [Chessground](https://github.com/lichess-org/chessground) — open-source board UX feature list (arrows/circles, premoves, drag/drop, last move, check, destinations).
- Recorded video: `2026-12-18 21-57-42.mp4` (local reference, not in repo).
- Redesign prototype: OpenDesign project `chess-redesign` (local workspace; `DESIGN_SPEC.md` is the handoff artifact).
