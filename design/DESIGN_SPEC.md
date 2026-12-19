# C-hess — Desktop Client Design Specification

> Simplified desktop pass. Fixed **1280×800** stage for the C11 + raylib client.
> Prototype entry: `index.html` (+ `styles.css`, `game.css`, `js/engine.js`, `js/data.js`, `js/app.js`, `assets/fonts/`).
> Reference basis: `references/NOTES.md`, `references/01..10-*.jpg`, `references/video-overview/*`.

---

## 1. Goal and product boundary

C-hess is a private two-player chess client: no accounts, ratings, matchmaking pool or chess engine. Online play uses a host-created room code; a relay pairs both clients and the host's game is authoritative. Local hot-seat is the second mode.

This pass keeps the proven Lichess-style dark interaction model but strips the interface down to a quiet desktop tool: fewer surfaces, fewer labels, no helper paragraphs, no decorative hero, no left game rail and no captured-material rows. All working behavior and **all 36 demo state IDs** are preserved.

Not in V1 and not present in the UI: accounts, sign-in, ratings, matchmaking pool, "play against computer", analysis board, puzzles, watch, learn, tournaments, 3D board, background images, dead top-navigation items.

The prototype simulates three things that real C-hess gets from the relay/opponent: the scripted opponent (opening-book first replies, then legal moves), clock movement/timeouts, and relay availability/disconnect events. These simulations are not product features and have no controls inside the stage.

---

## 2. Deliverables and how to run

| File | Purpose |
|---|---|
| `index.html` | Runnable prototype entry. Open directly in a current Chromium/Firefox browser. |
| `styles.css` | Shell, layout primitives, tokens, top bar, centered Play hub, modals, single-panel settings flyout, system dialogs, toasts. |
| `game.css` | Centered two-column game layout, board, right rail, move controls/panel, result block, chat popover. |
| `js/engine.js` | Local rules engine: legal moves, castling, en passant, promotion, SAN, check/checkmate/stalemate, insufficient material, threefold repetition, fifty-move rule, FEN, snapshots. |
| `js/data.js` | Board themes, piece-set definitions, quick-chat presets, Opera Game sample, claim sequence, promotion FEN, opening book, demo-state catalogue. |
| `js/app.js` | State, rendering, interaction flows, scripted opponent, clocks, persistence, demo loader. |
| `assets/fonts/*.woff2` | Self-hosted IBM Plex Sans (400/500/600) and IBM Plex Mono (400/500/600), plus licence note. |
| `DESIGN_SPEC.md` | This document. |

The page centers the 1280×800 stage, scales it down (never above 1:1) to fit the viewport, and keeps a 34 px "Demo state" bar outside the stage. No build step or network access is required.

Settings use `localStorage` key `chess.settings.v2` for theme, board theme, piece set, sound, coordinates and relay address. If storage is unavailable, settings work in memory for the session. Coordinates default to **off** for a fresh profile.

---

## 3. Design direction

**One line:** a quiet dark desktop chess tool — page `#161512`, one raised panel surface (`#262421`), generous whitespace, concise sentence-case labels, neutral selected states, green only on primary actions and the active clock accent, and functional board colors.

- **Brand mark:** 32×32 rounded square (`#5a8b22`, radius 7) with an ivory "C" arc and chevron. Wordmark `C-hess` in IBM Plex Sans 600, 19 px. No Lichess logo, wordmark, knight mark or `lichess.org` string.
- **Removed visual noise:** decorative eyebrows, uppercase micro-labels (PLAY, RELAY, ROOM CODE, LIVE, FINAL, 1+0 • BULLET, C-HESS V1), numbered steps, pill/chip rows, status dots, toolbar text labels, underlines, helper paragraphs, explanatory subtext, hero/watermark panel, game-info card, chat rail and captured/material rows.
- **Surfaces:** stage ground `--bg` with a single `--panel` surface for clocks, move panel, modals, settings flyout and chat popover. `--raised` / `--hover` are control-state fills, not extra layers. One thin border per panel at most; no decorative dividers.
- **Color roles:** primary green (`--green`) only for primary modal actions (Open room, Copy, Join, Reconnect, Rematch, Accept, Save relay) and lime (`--lime`) only as the active clock's 3 px top accent, plus red for low clock/errors/destructive confirm. Board states keep their functional colors (last move, selection, legal dots/capture rings, check, drag hover, promotion, annotations).
- **Typography:** sentence-case product sans (IBM Plex Sans) and mono numerals/codes/SAN (IBM Plex Mono). Copy is reduced to labels, not shortened explanations.
- **Motion:** functional only. Modal/flyout/toast/popover fade+shift 140–180 ms ease-out; hover/pressed 80–150 ms; clocks 180 ms. Reduced motion gets near-zero durations and static loading indicators.

### 3.1 Color tokens — Dark (default)

| Token | Value | Use |
|---|---|---|
| `--bg` | `#161512` | Stage ground, top bar, inputs, segmented control wells, side cards |
| `--panel` | `#262421` | Clocks, move panel, modals, settings panel, chat popover |
| `--raised` | `#302e2b` | Secondary buttons, hover surfaces, selected controls, section highlight |
| `--hover` | `#34322f` | Hover fill for neutral controls |
| `--border` / `--border-strong` | `rgba(255,255,255,.07)` / `rgba(255,255,255,.13)` | Panel and control borders |
| `--text` | `#e9e7e3` | Primary text, switches ON track |
| `--muted` | `#a6a39d` | Secondary text, labels, movement icons |
| `--selection` | `#d6d2ca` | Neutral selected outline for side, swatch, segment, piece option |
| `--green` / `--green-hover` / `--green-active` | `#4f7f1f` / `#528320` / `#47731b` | Primary buttons |
| `--lime` | `#9bbd4d` | Active clock top accent |
| `--danger` / `--danger-hover` | `#a63838` / `#b24343` | Resign/Leave confirm |
| `--danger-text` | `#f0a3a3` | Inline errors, invalid border |
| `--low-bg` / `--low-border` / `--low-text` | `#7f1d1d` / `#d36b6b` / `#f4dada` | Low clock (<10 s) |
| `--move-current-bg` | `#303b48` | Current move cell highlight |
| `--focus` | `#8fb7ef` | Keyboard focus ring |
| `--annot` | `#63b84a` | Right-click board annotations |

White text on `--green` measures ~4.8:1; hover stays above 4.5:1. `--muted` on `--bg`/`--panel` is >6:1. Disabled states combine reduced opacity with non-color cues where they matter.

### 3.2 Color tokens — Light

| Token | Value |
|---|---|
| `--bg` / `--panel` / `--raised` / `--hover` | `#f0efec` / `#ffffff` / `#e9e7e2` / `#e2e0da` |
| `--border` / `--border-strong` | `rgba(24,22,19,.10)` / `rgba(24,22,19,.20)` |
| `--text` / `--muted` / `--selection` | `#24221f` / `#5f5c56` / `#3a3732` |
| `--green` / `--green-hover` / `--green-active` | `#456f1c` / `#3b6117` / `#345613` |
| `--lime` | `#5d881f` |
| `--danger` / `--danger-hover` / `--danger-text` | `#a63838` / `#933030` / `#8f2929` |
| `--low-bg` / `--low-border` / `--low-text` | `#8b1f1f` / `#b84949` / `#f6dddd` |
| `--move-current-bg` | `#e4e9ef` |
| `--focus` / `--annot` | `#1f5fbf` / `#3f8f2c` |

Board colors are independent of interface theme. Switch ON uses `--text` track with `--panel` knob; OFF uses `--raised` track with `--muted` knob.

### 3.3 Board theme presets (18, all visible in the settings grid)

| ID | Name | Light square | Dark square | Last-move overlay | Coord on light / dark |
|---|---|---|---|---|---|
| `brown` | Brown (default) | `#f0d9b5` | `#b58863` | `rgba(155,199,0,.42)` | `rgba(56,38,18,.72)` / `rgba(255,255,255,.86)` |
| `green` | Green | `#eeeed2` | `#769656` | `rgba(255,235,59,.46)` | `rgba(46,58,26,.70)` / `rgba(255,255,255,.86)` |
| `blue` | Blue | `#dee3e6` | `#8ca2ad` | `rgba(155,199,0,.40)` | `rgba(24,36,46,.68)` / `rgba(18,30,40,.72)` |
| `purple` | Purple | `#e8e0ef` | `#916fb0` | `rgba(180,210,95,.44)` | `rgba(44,26,60,.68)` / `rgba(255,255,255,.86)` |
| `grey` | Grey | `#e7e7e7` | `#9a9a9a` | `rgba(170,204,70,.46)` | `rgba(34,34,34,.68)` / `rgba(20,20,20,.68)` |
| `paper` | Paper | `#f2efe8` | `#c7bfb1` | `rgba(160,196,80,.50)` | `rgba(50,44,34,.68)` / `rgba(40,34,26,.70)` |
| `wood` | Wood | `#e2c08d` | `#9a6838` | `rgba(170,205,80,.46)` | `rgba(58,36,14,.72)` / `rgba(255,246,228,.88)` |
| `olive` | Olive | `#e8e5c8` | `#85874e` | `rgba(200,220,95,.45)` | `rgba(46,44,18,.70)` / `rgba(255,255,235,.86)` |
| `rose` | Rose | `#f1dfe4` | `#b37b8e` | `rgba(190,215,95,.46)` | `rgba(70,34,46,.68)` / `rgba(255,255,255,.86)` |
| `slate` | Slate | `#dfe4ea` | `#68788b` | `rgba(155,199,0,.42)` | `rgba(28,38,50,.68)` / `rgba(255,255,255,.88)` |
| `sand` | Sand | `#f3e3c3` | `#bd9460` | `rgba(140,184,75,.46)` | `rgba(62,42,18,.72)` / `rgba(255,250,236,.88)` |
| `night` | Night | `#aeb7c4` | `#4f5d6e` | `rgba(155,199,0,.42)` | `rgba(22,28,36,.72)` / `rgba(240,244,250,.88)` |
| `aqua` | Aqua | `#d9ecec` | `#6f9fa3` | `rgba(170,205,80,.46)` | `rgba(18,42,46,.70)` / `rgba(12,34,38,.74)` |
| `coral` | Coral | `#f4e1dc` | `#c47a6b` | `rgba(180,210,85,.46)` | `rgba(66,30,24,.70)` / `rgba(255,250,246,.90)` |
| `ink` | Ink | `#cfd3d8` | `#555b63` | `rgba(155,199,0,.42)` | `rgba(24,26,30,.72)` / `rgba(255,255,255,.86)` |
| `moss` | Moss | `#e3ead5` | `#7a9163` | `rgba(180,205,90,.46)` | `rgba(34,46,24,.70)` / `rgba(255,255,240,.86)` |
| `lavender` | Lavender | `#e8e2f2` | `#8780ae` | `rgba(190,210,95,.46)` | `rgba(38,30,64,.68)` / `rgba(255,255,255,.86)` |
| `wine` | Wine | `#efdcdc` | `#98595d` | `rgba(195,210,95,.46)` | `rgba(58,22,26,.70)` / `rgba(255,240,240,.88)` |

Board state overlays are fixed across themes (drawn above square, below piece):

| State | Treatment |
|---|---|
| Last move (origin + destination) | theme `last` overlay |
| Selected square | `rgba(66,110,170,.84)` blue overlay |
| Legal quiet target | 18 px circle, `rgba(18,18,15,.30)` |
| Legal capture target | 58 px ring, 6 px stroke `rgba(18,18,15,.30)` |
| Drag hover over legal target | `rgba(255,255,255,.36)` overlay (blue-white if selected) |
| Checked king | red radial `rgba(240,84,84,.97)` → `rgba(194,48,48,.94)` 44% → `rgba(126,24,24,.90)` plus a 20 px dark-red `!` badge with white border at the square's top-left |
| Coordinates (only when setting is ON) | 10 px Sans 600, 84% opacity, file letter bottom-right on the display bottom row, rank number top-right on the right column |

**Default:** the Coordinates toggle is **OFF** for a fresh profile; turning it ON renders the 16 labels and works in every game/demo state. The choice persists in `chess.settings.v2`.

### 3.4 Typography

- **UI sans:** `"IBM Plex Sans"` 400/500/600, fallback `"Segoe UI", system-ui, sans-serif`.
- **Numerals / code / SAN:** `"IBM Plex Mono"` 400/500/600, tabular numerals, fallback `"Cascadia Mono", Consolas, monospace`.
- Base stage 13 px / 1.4.

| Role | Size / weight | Font |
|---|---|---|
| Brand wordmark | 19 / 600, −0.012em | Sans |
| Home heading | 30 / 600, −0.02em, line-height 1.1 | Sans |
| Home action | 15 / 500 | Sans |
| System title | 17 / 600 | Sans |
| Modal title | 16 / 600 | Sans |
| Buttons | 13.5 / 600 (small 12–12.5); side-option labels 13.5 / 500 | Sans |
| Body / modal line | 13 / 400–500, line-height 1.5 | Sans |
| Field / section label, toggle label | 12.5 / 500; toggle label 13 / 400 | Sans |
| Chat message / input, offer title | 12.5 | Sans |
| Result score | 26 / 600 mono | Mono |
| Result reason | 12.5 / 400, line-height 1.4 | Sans |
| Clock | 40 / 500, −0.035em, tabular | Mono |
| Room code | 40 / 600, +0.16em | Mono |
| Join code digits | 22 / 600 | Mono |
| SAN moves | 12.5 / 500 | Mono |
| Move numbers | 11 / 400 | Mono |
| Preview counter | 11.5 / 400 | Mono |
| Relay address / input, room tag | 12 / 500; room tag 11.5 / 500 | Mono |
| Board coordinates | 10 / 600 | Sans |

Body tokens (`--text`, `--muted`, `--danger-text`) meet ≥4.5:1 on `--bg` and `--panel`. Primary button labels are white on `--green`/`--danger`.

### 3.5 Spacing, radii, icons

- Rhythm: 4 px base; layout gutters 8 / 12 / 18 / 24; control padding 8–16; stack gaps 4–12. No arbitrary decorative offsets.
- Radii: 3–4 px controls/segments/inputs, 6 px panels/cards/dialogs, 7 px modal cards, 10 px switch pills.
- Borders: 1 px; focus ring 2 px solid `--focus`, offset 2 px (3 px on board).
- Icons: 15-symbol functional set, 24×24 viewBox, 18–19 px rendered. Stroke glyphs use 1.9 px round caps/joins; filled directional transport glyphs (`nav-first/prev/next/last`) and the filled settings cog. **Gear path:** Google Material Icons "settings" (Apache 2.0). All other glyphs are original for this prototype.
- Symbols: `chat`, `gear`, `chevron-left`, `close`, `check`, `copy`, `flip`, `nav-first`, `nav-prev`, `nav-next`, `nav-last`, `takeback`, `flag`, `send`, `edit`. Everything else from the previous build (top nav, sound, relay, info, alert, wifi, moon/sun, key, users, clock, etc.) is removed.
- Icons appear only on functional controls: top-bar chat/settings, relay pencil, move controls, Copy/Copied, chat close/send, flip/nav/takeback/flag. No icon tiles on the hub, no icons in toggles/segments, no system-dialog icon circles.

---

## 4. 1280×800 layout coordinates

Origin is the stage top-left. Values are CSS px at 1:1; the browser may scale the whole stage uniformly, the desktop build uses them directly.

### 4.1 Top bar — `x 0..1280, y 0..52`

| Element | Position |
|---|---|
| Bar | `x=0, y=0, w=1280, h=52`; same `--bg` as stage, no border; padding `0 24px` |
| Brand button | starts x=24; 28×28 mark + 9 px gap + wordmark; vertically centered |
| Room tag (online game only) | 14 px after brand; mono 11.5/500 muted, plain text (e.g. `K7M2QX`), no box |
| Chat button | 36×36 icon button; online game only; sits immediately left of gear (2 px gap); `aria-expanded` reflects popover |
| Settings button (gear) | 36×36 icon button; right edge at x=1256 (24 px padding) |

Visible controls by screen: **Home** = brand + gear. **Local game** = brand + gear. **Online game (incl. game over)** = brand + room code + chat + gear. No top-nav links, relay chip or sound button exist.

### 4.2 Play hub (`#screen-home`, stage y=52..800)

Single centered column, 360 px wide, centered horizontally (`x=460..820`); group vertically centered in the 748 px area below the bar with 24 px bottom padding. Measured at 1:1: column `y=273.5..554.5`, height 281.

| Element | Geometry |
|---|---|
| `.home` | fills screen; flex center; padding `0 24px 24px` |
| Heading "Play" | 30/600; line 33 px; margin `0 0 22px 2px` → y≈273.5..306.5 |
| Action rows | 360×54 px each, 8 px vertical gaps: y≈328.5..382.5, 390.5..444.5, 452.5..506.5; `--panel`, 1 px `--border`, radius 6; text 15/500 left-aligned, 18 px side padding |
| Relay line | 18 px below actions; min-height 30; left aligned with 2 px pad; label "Relay" 12 muted + address 12 mono text + 24×24 pencil button. Inline edit: label + input 30 px high (flex, mono 12) + Save (28 px primary) + Cancel (28 px ghost); optional error line 12 px danger-text wraps below |

No hero card, watermark, cards, chips, numbered steps, descriptions or marketing copy.

### 4.3 Game table (`#screen-game`, stage y=52..800)

Two-column composition centered horizontally **and** vertically in the 748 px area below the top bar. Content width 560 + 24 + 312 = 896; margins 192 each.

| Region | x range | y range | Size |
|---|---|---|---|
| Board (`#board`) | 192..752 | 146..706 | 560×560 |
| Gap | 752..776 | — | 24 |
| Right rail (`#right-rail`) | 776..1088 | 146..706 | 312×560 |
| Outer margins | 0..192 and 1088..1280 | 52 above/below content inside 748: top 94, bottom 94 | 192 each side |

CSS: `.game-grid { position:absolute; inset:0; display:grid; grid-template-columns:560px 312px; column-gap:24px; align-items:center; justify-content:center; }` inside the screen area. There is no left rail.

**Right rail** — flex column, 312×560, 12 px gaps.

| Row | Rail-relative y | Height | Content |
|---|---|---|---|
| Top player block | 0..82 | 82 | name row 18 px (13/500 muted, 2 px pad) + 4 px gap + clock 60 px |
| Gap | 82..94 | 12 | — |
| Move panel | 94..466 | 372 | `--panel`, 1 px border, radius 6; see below |
| Gap | 466..478 | 12 | — |
| Bottom player block | 478..560 | 82 | name row 18 px + 4 px gap + clock 60 px |

- **Names:** online = `Opponent` (top) / `You` (bottom) per board orientation; local = colour name (`Black` top / `White` bottom at default white orientation). No presence dots, format label, LIVE/FINAL meta, material/captured rows, info card or chat rail.
- **Clock:** 312×60, `--panel`, 1 px `--border`, 3 px top accent. Time 40/500 mono at left, 16 px inset. Active = `--lime` top accent (background unchanged). Low (<10 s) = `--low-bg`, `--low-border` top accent, `--low-text`, one decimal (`00:04.6`). Local/untimed = a muted `∞` (Sans 32 px) and no active accent. At ≥10 s display truncates to whole seconds; under 10 s to tenths. No meta text.
- **Move panel** (312×372):
  - `.move-controls`: padding `6px 8px 4px`, 34×32 icon buttons, 2 px gaps → row height 42. Online active: flip, first, prev, next, last, draw (`½`), resign (flag) = 7 buttons. Local active inserts takeback after last = 8 buttons. Game over: flip + first/prev/next/last = 5 buttons. Disabled controls use opacity .3 and `aria-disabled`.
  - `.mp-body`: flex 1, min-height 0.
    - Move list: padding `2px 8px 8px`; rows 26 px high, columns `28px 1fr 1fr`; number 11 mono muted right-aligned; SAN cells 24 px high, radius 3, 9 px horizontal padding, mono 12.5/500. Current cell uses `--move-current-bg` only (no cursor bar); future cells muted; hover `--hover`.
    - Start hint (ply 0 online): centered line 14/500, e.g. `You are White · Your move` / `You are Black · Opponent's move`. No icon, no progress strip.
    - Empty line: centered 13 muted (`White to move` for fresh local; `Promotion` for FEN promotion state).
    - Preview bar: padding `4px 10px 8px 12px`; counter `5 / 33` mono 11.5 muted; `Return to live` button 26 px high neutral `--raised` with border, 12/500.
  - `.mp-footer` (active live only, absent when empty): padding `0 8px 8px`, 6 px gap.
    - Claim draw: full-width 32 px neutral button (`--raised`, 1 px border, 12.5/500), label "Claim draw"; tooltip carries basis (threefold / fifty-move).
    - Pending: 24 px centered line, 12 muted spinner + `Waiting for opponent…`.
    - Draw sent: 28 px centered line, 12 muted spinner + `Draw offered…`.
    - Draw received: 38 px row: title `Draw offered` 12.5/500 + Decline (secondary 30 px) + Accept (primary 30 px).
  - Result block (game over): optional preview bar at top, then `.result-main` centered vertically with 5 px gap: score 26/600 mono, reason 12.5 muted. Actions block 100% wide, 14 px top margin, 8 px gaps, 38 px buttons: `Rematch` primary, `Leave` secondary. Rematch waiting (held demo) keeps `Rematch` with spinner + `is-disabled`; Leave remains active. Incoming rematch mini-state replaces the two buttons with prompt `Rematch?` 13/500 and a two-column 38 px row: `Decline` secondary, `Accept` primary. No "New opponent" button or ghost links; no analysis button.

### 4.4 Chat popover

- Overlay, not layout: absolute inside `#screen-game`; **x=956..1256, y=60..420** in stage coordinates (top 8 px inside the screen area, right 24 px), 300×360. z-index 35 (above game content, below settings flyout 40, modals 60, system 70).
- `--panel`, 1 px `--border-strong`, radius 6, shadow `0 16px 40px rgba(0,0,0,.4)`, 140 ms fade. It overlays the right portion of the rail; the board stays fully visible and playable.
- Header 38 px: title `Chat` 13/600 at 12 px left; 28×28 close X at right (6 px right padding). No divider.
- Messages: flex 1, overflow-y auto, padding `2px 12px 8px`, 7 px gap; each message is author line (`You`/`Opponent`, 10.5/500 muted) over text 12.5/1.4. Empty message list shows nothing (no helper text).
- Quick row: 5 equal columns, 4 px gaps, padding `0 8px 6px`; buttons 28 px high, `--raised`, label 10.5/600 (`GG`, `WP`, `TY`, `GTG`, `BYE`), hover `--hover`.
- Input row: padding `0 8px 8px`, 6 px gap; input 32 px high, `--bg`, 1 px border, placeholder `Message`, 12.5; send button 32×32 neutral `--raised` with send icon.

### 4.5 Modals

- Scrim `#modal-root`: inset 0, `rgba(8,8,7,.64)`, centered, 24 px padding, 160 ms fade.
- `.modal-card`: **width 400 px** for every dialog, max-height 720, `--panel`, 1 px `--border-strong`, radius 7, shadow `0 24px 56px rgba(0,0,0,.5)`. No header close X: exit is Cancel/Stay/Resign, Escape or backdrop action; focus is trapped while open and restored on close.
- Header: padding `16px 18px 2px`; title 16/600. Confirm cards use `.modal-card.confirm` with header bottom padding 14 and no body.
- Body: padding `10px 18px 16px`, 12 px gap; `.modal-line` 13 muted; `.modal-line.error` danger-text.
- Actions: padding `0 18px 18px`; two equal buttons, 38 px high, 9 px gap; secondary first, primary last; destructive confirm uses `--danger`.
- **Host side choice:** title `Host a game`; two cards in a `1fr 1fr` grid (177×96 px each, 10 px gap), each with king glyph 40 px + `White`/`Black` 13.5/500. The White glyph uses the normal ivory piece; the Black glyph is drawn dark with a 2.6 px ivory outline (`--stroke:#e9e7e3`, detail `#e9e7e3`) so it stays readable on the dark card. Selected card gets `--raised` fill + 1 px `--selection` border. Actions `Cancel` (secondary) + `Open room` (primary). Creating state disables cards/buttons and replaces the primary label with spinner + `Opening…`. No lead, note, Random option or metadata.
- **Host error:** title `Relay error`; line `Couldn't open the room.`; actions `Cancel` + `Try again`.
- **Room code card:** title `Room`; `.room-body` centered (`padding 12px 18px 24px`, 14 px gap): code 40/600 mono with +0.16em tracking and matching left padding, then spinner + `Waiting for opponent…` 13 muted. Actions `Cancel` (secondary) + `Copy` (primary with 15 px copy icon; feedback swaps icon+label to check + `Copied` for 1.7 s). No label above the code, no metadata wells, no descriptions.
- **Join dialog:** title `Join a game`. Entry: label `Room code` 12.5/500 muted + six inputs in a 6-col grid, 8 px gaps → 54×52 px each, mono 22/600 centered, 1 px `--border-strong`, radius 5; focus border `--selection`. Inline `.field-error` 12.5 danger-text only when needed. Actions `Cancel` + `Join` (primary). Connecting: centered 22 px spinner + `Connecting…` 13 muted; single full-width `Cancel` action; focus rests on card. Error: one error line in place of the boxes — `Room not found.`, `Room is full.`, or `Room has expired.` — actions `Cancel` + `Try again`.
- **Confirm dialogs:** `Resign?` with `Cancel` + `Resign` (danger); `Leave table?` with `Cancel` + `Leave` (danger). No body copy.

### 4.6 Settings flyout (single panel)

- Anchored right: `x=960..1280, y=52..800` → **320×748**, `--panel`, 1 px left border `--border-strong`, shadow, 180 ms slide from +16 px. No subpages, no intro copy, no helper captions.
- Header 48 px: 32×32 chevron-left button at left (muted; data-action `settings-back`, focus key `flyout:back`), title `Settings` 15/600, 32×32 close X at right. Back from a highlighted demo section returns the panel to overview (clears highlight); back on overview closes and focuses the gear. Close X always closes.
- Scroll body: padding `2px 18px 18px`; content width 284.
- Sections (each `.settings-section` padded 8 px with −8 px horizontal margin, 8 px bottom margin, radius 5; `.is-target` = `--raised` highlight):

| Section | Geometry | Contents |
|---|---|---|
| Theme | label 16 px + 8 gap + segmented 38 px (30 px buttons + 3 px padding + 1 px border) | two equal buttons `Dark` / `Light`; active = `--raised` fill + `--selection` border; `aria-pressed`; no icons |
| Board | label 16 + 8 gap + 4-col grid, 8 px gaps, 5 rows | 18 compact swatches 65×44.8 px (aspect 1.45), radius 4, 2×2 theme quadrants; hover border `--border-strong`; selected 2 px `--selection` border + 16 px check disc (`--selection` fill, `--panel` check). No names under swatches; `aria-label`/`title` carry the theme name. All 18 visible; no Show more. |
| Pieces | label 16 + 8 gap + row 42 px | two equal 138×42 px options, 8 px gap: 3-piece preview strip (K, Q, N at 20 px, −4 px overlap) + `Papercut` / `Classic` 12.5/500. Active = `--raised` + `--selection` border. |
| Toggles | 4 px top/2 px bottom padding + two 38 px rows (2 px gap) | `Sound` and `Coordinates` labels 13/400 text left, 36×20 switch right (16 px knob, 2 px inset, 16 px travel; ON track `--text`, knob `--panel`; OFF track `--raised`, knob `--muted`). |

- Header 48 + body ≈553 = ≈601 px, fits the 748 px panel with no scroll; the scroll container remains for small font scaling.
- Demo mapping: `settings-home` opens the panel with no target highlight; `settings-board`, `settings-pieces`, `settings-theme` open the same panel with the Board / Pieces / Theme section highlighted (`.is-target`). All four IDs remain in the switcher.
- Every control applies immediately: theme swaps stage tokens; board swatch recolors board variables; pieces swaps piece fills/strokes on board and previews; sound toggles Web Audio; coordinates toggles the 16 board labels and persists.
- Focus: opening focuses the back chevron; choosing a control restores focus to its stable `data-focus-key` (`theme:dark|light`, `board:<id>`, `pieces:<id>`, `toggle:sound`, `toggle:coordinates`). Escape, gear again, or clicking outside closes; explicit close/Escape returns focus to gear.

### 4.7 System dialogs

- Scrim `#system-root`: inset 0, `rgba(8,8,7,.66)`, centered, 24 px padding, z 70; focus trapped; no icon.
- Card: **400 px wide**, `--panel`, 1 px `--border-strong`, radius 7, shadow, padding `22px 22px 18px`.
- Title 17/600, line 13 muted (6 px gap, 18 px below line), actions row with equal 38 px buttons, 9 px gap.

| State | Title | One short line | Actions |
|---|---|---|---|
| Connection lost | `Connection lost` | `Can't reach the relay.` | `Reconnect` (primary; busy = disabled spinner + `Reconnecting…`, focus on card) + `Leave` (secondary) |
| Opponent left | `Opponent left` | `The opponent disconnected.` | `Leave` (primary) + `Wait` (secondary) |
| Still waiting | `Opponent left` | `Still waiting for the opponent.` | `Leave` (primary, full width) |
| Relay unreachable | `Relay unreachable` | `Can't reach the relay.` | `Reconnect` (primary) + `Leave` (secondary) |

`Reconnect` succeeds after ~950 ms, clears the overlay, marks relay online, restores focus to the board (game) or first hub action, and toasts `Reconnected.` / `Relay online.`. Leave returns to the hub (dismisses the overlay for `relay-error`).

### 4.8 Toasts

Bottom 22 px, centered, `#f0ede8` with `#1c1b18` text in Dark (inverse in Light), 12.5/500, padding 8×14, radius 4, 180 ms in, auto-dismiss 2.9 s, pointer-events none. Copy is short: `Code copied.`, `Room closed.`, `Relay saved.`, `Draw declined.`, `Rematch declined.`, `Colors swapped.`, `Reconnected.`, `Joined K7M2QX.`, `Copy failed.`

---

## 5. Components and interactions

### 5.1 Board

Board interaction logic is unchanged from the previous build. Board is interactive only in the live position of an active game, with no blocking promotion/modal/system/settings layer, and when it is the local side to move (local) or the user's colour's turn (online).

- **Click-to-move:** left pointerdown clears annotations. If a piece is selected and the pressed square is a legal destination, the move executes (or opens promotion). Otherwise pressing an own piece selects it (blue square, legal dots/rings, keyboard cursor); pressing the same selected piece without dragging deselects; pressing an invalid square deselects.
- **Drag-and-drop:** pressing an own piece arms a drag. After ≥4 px the source dims and a 64 px ghost follows the pointer; a legal hover target gets a white overlay. Drop on a legal target executes; drop on origin keeps selection; drop elsewhere deselects. `#drag-layer` covers the full stage using `top:-52px`; coordinates use stage-local scaling.
- **Promotion:** pawn moves onto the last rank open a 70×280 px overlay column aligned to the destination file (top for White, bottom for Black), buttons Q, N, R, B at 70×70, first focused. Choosing completes the move; Escape, clicking the shade/board, or clicking a non-column area cancels and refocuses the board.
- **Right-click annotations:** context menu suppressed. Right press/release on one square toggles a green circle; right drag to another square adds a green arrow (duplicates ignored; no reverse dedupe); preview follows pointer across squares. Any left pointerdown on the board clears all annotations; any human move clears them. Annotations are allowed in preview and game-over positions. Rendering: circles r=27 stroke 5.5; arrows stroke 9.5, head 25 long × 26 wide; `--annot` green at 0.9/0.86 opacity (preview 0.72/0.70).
- **Flip:** swaps orientation; board, coordinates, annotations and the rail's top/bottom player blocks/clocks mirror. Selection/legal hints clear.
- **Keyboard:** `#board` is a focusable `role="grid"` (rows `display:contents`, 64 `gridcell` children, `aria-activedescendant`). Arrow keys move the display cursor; Enter/Space selects/switches/moves/opens promotion. Escape cancels promotion/selection. Square labels include square, colour, piece, check, selected. The board is rebuilt on selection/cursor moves while the outer `#board` keeps focus.

### 5.2 History preview / Return to live

- Move controls first/prev/next/last and every move-cell (SAN buttons) jump to a ply. Current move cell uses subtle `--move-current-bg` only.
- Away from live: board, last-move highlight, check badge and current cell follow `viewPly`; move cells after `viewPly` are muted; body shows preview bar (`viewPly / total` + `Return to live`) above the move list; footer actions are hidden; draw/resign/takeback controls become `is-disabled` and all their handlers guard `isLive()`; flip and history controls stay active.
- Live clocks keep running in preview. Incoming live moves update history/livePly without changing `viewPly`; returning live jumps to newest ply and focuses the board.
- In game over, the same preview bar appears above score/reason inside the result block; history controls remain the only move-control icons; `Return to live` restores the final position.
- Snapshots: board array, side to move, last move, check square per ply. Raylib can re-simulate from initial FEN + move list instead.

### 5.3 Clocks and start hint

- Online 1+0 casual bullet: 60 s each, no increment; only side to move ticks. Prototype pauses on `G.freeze` (held demo snapshots), settings flyout, resign/leave confirm, or any system dialog; the raylib online client follows host clock events instead.
- `<10 s` switches to one decimal and deep red. At 0 the opponent wins by timeout (`0-1`/`1-0`, reason `"White ran out of time"`/`"Black ran out of time"`). Timeout suppressed once result exists.
- Start hint is one centered line only at ply 0 of a fresh online game: `You are White · Your move` or `You are Black · Opponent's move`. It disappears once the first move exists. No first-move progress strip or timer.
- Player names: `Opponent`/`You` online; `White`/`Black` local, ordered by board orientation. No material/captured computations are displayed anywhere.

### 5.4 Draws, resignation, rematch, leave

- **Offer (online):** ½ control sets `drawOffer="sent"`, footer shows spinner + `Draw offered…`; scripted opponent declines after 1.5 s → footer clears and toast `Draw declined.` Demo `game-draw-sent` holds the offered state.
- **Incoming:** `drawOffer="received"` shows `Draw offered` + Decline/Accept. Decline clears the banner and toasts `Draw declined.` Accept ends `½–½`, reason `Draw agreed`. Demo `game-draw-received`.
- **Claim:** when the engine reports threefold repetition or half-move clock ≥100, footer shows neutral `Claim draw` button; clicking ends `½–½` with the short reason `Threefold repetition` or `Fifty-move rule`. Demo `game-claim` repeats `Nf3 Nf6 Ng1 Ng8` twice and is genuinely claimable.
- **Local:** ½ immediately agrees a draw (`Draw agreed`); Claim draw appears if the local position qualifies.
- **Resign:** flag opens `Resign?` confirm (Cancel focused). Confirm ends the game: score `0-1`/`1-0`, reason `White resigned`/`Black resigned`; focus moves to Rematch. Local resigns side to move.
- **Game over:** score, short reason, `Rematch` primary + `Leave` secondary (or `Rematch?` + Decline/Accept incoming). No `New opponent`, no analysis, no history details.
- **Rematch offer:** primary shows spinner + `Rematch` disabled; after 1.45 s scripted opponent accepts (held in `over-rematch-wait`). Accept starts fresh 1+0 in same room with colours swapped, clocks 01:00, board oriented to new colour, chat/annotations cleared, toast `Colors swapped.` If user is now Black, hint shows `You are Black · Opponent's move` and scripted White opening arrives after 1.1 s.
- **Incoming rematch (`over-rematch-in`):** `Rematch?` prompt + Decline/Accept. Decline returns default Rematch/Leave actions and toasts `Rematch declined.` Accept swaps colours.
- **Leave:** game-over `Leave` returns to hub, focuses Local table. Brand click / `requestLeave` during an active game (or local game with moves) opens `Leave table?` confirm; local fresh 0-move game leaves directly. Local rematch (`Rematch`) starts a fresh local table. Leaving discards the table; no resume-last-game feature is implied.

### 5.5 Chat popover

- Available in online games only (hidden in Home and local games). The top-bar chat button toggles `S.chatPopoverOpen`; opening closes settings if open, renders the overlay and focuses the input; closing via X, chat button, or Escape returns focus to the chat button.
- `game-chat` demo is the only demo that opens the popover by default; all other game states start closed. It never occupies board/rail layout; board remains interactive with the popover open. Opening settings closes the popover; modals/system dialogs layer above it.
- Quick presets and mapped texts: `GG → Good game!`, `WP → Well played!`, `TY → Thank you!`, `GTG → Good game, gotta go!`, `BYE → Bye!`. Free text trimmed/collapsed to ≤160 chars. Enter or send appends a message (author line + text), clears draft, scrolls to newest, plays notify sound; empty/whitespace ignored. No empty-state copy.
- First quick message per game triggers one scripted opponent reply after ~0.95 s (GG→Good game!, TY→You too!, WP→Thanks!, GTG→GG, take care!, BYE→Bye!). Free text gets no automatic reply. Draft and input focus survive opponent moves/replies and scripted chat replies.
- Chat author labels are muted (no green), message text uses `--text`.

### 5.6 Relay inline editing

Home hub shows `Relay 127.0.0.1:4747` + pencil. Pencil enters inline edit **in place**: input (30 px, mono 12), Save (primary, 28 px), Cancel (ghost, 28 px); Enter saves, Escape/ Cancel returns to view and focuses the pencil. Validation: non-empty `host:port`, host `[A-Za-z0-9][A-Za-z0-9.-]*`, port 1–65535. Errors are short inline lines: `Enter host:port.`, `Use host:port.`, `Invalid port.`; invalid save keeps edit open, marks input, focuses it. Valid save updates `S.relayAddress`, marks relay online, persists `chess.settings.v2`, toasts `Relay saved.` and focuses the pencil. No relay modal, copy control or explanatory text. `sys-relay-error` Leave/Reconnect and host error Try again are the recovery paths inside flows.

### 5.7 Host and Join flows

**Host:** Home → `Host a game` modal with two side cards (`White` default, `Black`), `Cancel` + `Open room`; selecting updates `aria-checked`, selected style and focus. `Open room` disables cards/buttons with `Opening…` for 720 ms; focus rests on the card to avoid accidental activation. If relay offline → `Relay error` (`Couldn't open the room.`) with Cancel/Try again. Retry re-enters creating for 780 ms, marks relay online, then opens the room. Room: `K7M2QX` in 40 px mono, `Waiting for opponent…`, Cancel/Copy. Copy uses clipboard API + legacy fallback; success toasts `Code copied.` and swaps to check + `Copied` for 1.7 s; failure toasts `Copy failed.`. Cancel closes, clears timers, syncs demo to `play`, toasts `Room closed.` and restores focus to the Host trigger. Waiting is held until a relay join event/demo switch.

**Join:** Home → `Join a game` modal with label `Room code`, six 54×52 inputs. Typing alphanumeric uppercases and advances/selects next; non-alphanumerics dropped; Backspace on empty clears/focuses previous; arrows move; paste fills from current box (or from 0 for six chars) and focuses first empty/last. Blur validation on incomplete non-empty code shows `Enter all 6 characters.`; Join/Enter with missing chars shows the same, marks empty inputs and focuses first empty. Cancel closes. `Join` (or Enter) with six chars shows `Connecting…` + spinner (focus on card; Cancel active) for 950 ms.

| Code | Result |
|---|---|
| `K7M2QX` | Game table as Black, room tag `K7M2QX`, hint `You are Black · Opponent's move`, one seeded opponent chat message `Good luck.`, toast `Joined K7M2QX.`, scripted White opening after 1.1 s |
| `FULL42` | Error line `Room is full.` |
| `GONE99` | Error line `Room has expired.` |
| Any other six characters (e.g. `Q4T9ZP`) | Error line `Room not found.` |

Error state: title remains `Join a game`, single error line, Cancel (closes) + Try again (primary, focuses; clears boxes to entry). Cancel during connecting returns to entry with code preserved and Join focused. No hint paragraphs, no metadata, no error icons.

### 5.8 Demo-state bar (outside the stage)

`#demo-bar` is the same 34 px dark pill above the stage: label `Demo state`, previous/next buttons, grouped `<select>` with the same **36 states**. Selecting a demo resets transient state, cancels timers, closes modal/settings/system/chat/relay editing, clears toasts, then builds the real state used by the flows. User visual preferences (theme, board, piece set, sound, coordinates, relay address) are preserved across demo switches; relay status resets to online except `sys-relay-error`. Held states set `G.freeze=true` (clocks/scripts paused); a real user move in a held game unfreezes and continues.

| Group | IDs, in order |
|---|---|
| Play & tables | `play` (initial), `host-side`, `host-waiting`, `host-error`, `join-code`, `join-connecting`, `join-notfound`, `join-full`, `join-expired`, `local-fresh`, `local-active` |
| Game | `game-start`, `game-active`, `game-selected`, `game-pending`, `game-low`, `game-check`, `game-promotion`, `game-annotations`, `game-draw-sent`, `game-draw-received`, `game-claim`, `game-chat` |
| Settings flyout | `settings-home`, `settings-board`, `settings-pieces`, `settings-theme` |
| Game over | `over-mate`, `over-resign`, `over-timeout`, `over-draw`, `over-rematch-wait`, `over-rematch-in` |
| Connection & relay | `sys-disconnect`, `sys-opponent-left`, `sys-relay-error` |

| ID | Constructed state |
|---|---|
| `play` | Hub with three action rows, relay line, coordinates off, dark theme, relay online. |
| `host-side` / `host-waiting` / `host-error` | Hub dimmed by Host side choice (White selected), Room `K7M2QX` waiting, or Relay error (`Couldn't open the room.`). |
| `join-code` / `join-connecting` / `join-notfound` / `join-full` / `join-expired` | Hub + Join dialog: empty entry, Connecting…, or error line for codes `Q4T9ZP`, `FULL42`, `GONE99`. |
| `local-fresh` / `local-active` | Local table: fresh (empty line `White to move`, takeback disabled, chat hidden) or after `1.e4 e5 2.Nf3 Nc6 3.Bb5 a6` (takeback enabled, current 3.Bb5 highlighted). Both clocks show muted `∞` (untimed); names Black top / White bottom. |
| `game-start` | Fresh online game, user White, 01:00 each, hint `You are White · Your move`, scripted opponent enabled. |
| `game-active` | Opera Game after 14…Qe6, White to move, clocks 00:47 / 00:39 (47 s / 39.2 s), clocks running; rail names Opponent/You; 7 controls. |
| `game-selected` | Same position, Bishop g5 selected, legal dots/capture ring, clock frozen. |
| `game-pending` | Same position + `15.Bxd7+`, clocks 46.2 / 39.2, Black to move and in check, status line `Waiting for opponent…`, held. |
| `game-low` | Midgame with White 7.4 s, running; red clock + tenths; can flag naturally. |
| `game-check` | Opera Game after `11.Bxb5+`, checks e8, held; 21 plies. |
| `game-promotion` | FEN `1r5k/P4ppp/8/8/8/8/6PP/1R4K1 w - - 0 42`, clocks 42 / 39.5, promotion column open for a7–a8, frozen; body shows `Promotion`. |
| `game-annotations` | Midgame + arrows b5→d7, d1→d8, b3→b8 and circles d7, f6; held. |
| `game-draw-sent` / `game-draw-received` | Midgame + `Draw offered…` line / `Draw offered` banner with Decline/Accept; held. |
| `game-claim` | Fresh game after `Nf3 Nf6 Ng1 Ng8` ×2; neutral `Claim draw` button available; held. |
| `game-chat` | Midgame + chat popover open with three seeded messages; held; top-bar chat active. |
| `settings-home` / `-board` / `-pieces` / `-theme` | Midgame behind single-panel settings; no highlight / Board / Pieces / Theme section highlighted (`.is-target`); clock paused. |
| `over-mate` | Full Opera Game to `17.Rd8#`; result `1-0`, `Checkmate`, clocks 00:45 / 00:38, 5 history icons, Rematch + Leave. |
| `over-resign` | Midgame result `0-1`, `White resigned`. |
| `over-timeout` | Midgame result `0-1`, `White ran out of time`, White clock `00:00.0` low-red. |
| `over-draw` | Midgame result `½–½`, `Draw agreed`. |
| `over-rematch-wait` / `over-rematch-in` | Checkmate result with Rematch disabled+spinner (Leave active) or `Rematch?` with Decline/Accept. Held. |
| `sys-disconnect` / `sys-opponent-left` | Midgame behind respective system dialog; clocks paused. |
| `sys-relay-error` | Hub behind `Relay unreachable` dialog; relay offline until Reconnect or Leave. |

Flow transitions keep the switcher on the nearest matching state via `syncDemoTag` (Host create → `host-waiting`, Join submit → `join-connecting` → `join-*`, join/rematch success → `game-start`, game end → matching `over-*` when user is White, Leave/close → `play`). It never changes behavior.

---

## 6. State model

```
S.screen          "home" | "game"
S.demo            one of 36 demo IDs
S.theme           "dark" | "light"
S.boardTheme      board preset ID
S.pieceSet        "papercut" | "classic"
S.sound           bool (settings only)
S.coordinates     bool (default false; settings only)
S.relayAddress    "host:port" (default placeholder 127.0.0.1:4747)
S.relayOnline     bool
S.relayEditing    bool; S.relayDraft; S.relayError
S.settingsOpen    bool; S.settingsPage "home"|"board"|"pieces"|"theme" (highlight target)
S.modal           null | "host" | "join" | "resign" | "leave"
S.confirm         null | { kind, next }
S.host            { step:"side"|"creating"|"waiting"|"error", side:"white"|"black", code }
S.join            { code[6], status:"entry"|"connecting"|"error", errorType:"not-found"|"full"|"expired", inlineError }
S.system          null | { type:"disconnected"|"opponent-left"|"opponent-waiting"|"relay-error", busy }
S.chatPopoverOpen bool; S.chatDraft
S._scale          stage fit factor (browser only)

G.mode            "online" | "local"
G.userColor       "w" | "b" | null
G.roomCode        "K7M2QX" or null
G.engine          ChessGame (board, turn, moveHistory, SAN, repetition)
G.snapshots       [{ board, turn, lastMove, checkSq, ply }]
G.orientation     bottom colour "w"|"b"
G.viewPly         0..livePly (livePly = engine.moveHistory.length)
G.selected, G.legalMoves, G.promotion
G.annotations     [{type:"circle", sq} | {type:"arrow", from, to}]
G.clocks          { w, b } seconds
G.pending         bool (online waiting for scripted opponent)
G.drawOffer       null | "sent" | "received"
G.rematch         null | "sent" | "received"
G.result          null | { base, score, winner, reason }
G.freeze          bool (held demo clock/script pause)
G.showStartHint   bool
G.chat            [{ who:"you"|"opponent", text }]
G.cursor, G.quickReplied
```

**Removed from the model:** `startCounts`, `captures`/material derivation, `chatOpen`, `firstMoveLeft`, `showAllBoards`, relay modal state, `new-opponent`.

**Game phases:** start (hint) → active live → active pending (Waiting for opponent…) → active live; live ↔ preview (`viewPly < livePly`, preview bar, Return to live); active ↔ offer sent / offer received; claim banner; resign confirm; timeout/checkmate/stalemate/insufficient; result with Rematch (sent/held/accepted swapped) or incoming rematch (accept/decline) or Leave. System overlays pause clocks and block board input; chat popover is an independent overlay; settings pauses the prototype clock while open.

---

## 7. Content and assets

### 7.1 Unchanged sample data

- **Opera Game** (Paris Opera House, 1858): White Paul Morphy, Black Duke Karl & Count Isouard, `1-0`.

```
1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7
8. Nc3 c6 9. Bg5 b5 10. Nxb5 cxb5 11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7
14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8#
```

Default midgame = after 14…Qe6 (28 plies). Full game drives `over-mate`.
- Claim sequence: `Nf3 Nf6 Ng1 Ng8 Nf3 Nf6 Ng1 Ng8`.
- Promotion FEN: `1r5k/P4ppp/8/8/8/8/6PP/1R4K1 w - - 0 42`.
- Codes: default/success `K7M2QX`; `FULL42` full; `GONE99` expired; `Q4T9ZP` and other six-character strings not found.
- Relay placeholder: `127.0.0.1:4747`.
- Quick chat: GG, WP, TY, GTG, BYE with mapped texts in §5.5.
- Scripted opponent: White openings `e2e4 d2d4 g1f3 c2c4`; Black replies keyed to White's first move (e.g. `e2e4 → e7e5 c7c5 e7e6 c7c6 d7d6`), general legal opening moves for the first eight plies, then random legal moves. Because legal moves are scanned by square, White's first scripted move will normally be `c4` unless that pawn is unavailable.

### 7.2 Assets

| Asset | Prototype | Desktop build |
|---|---|---|
| UI font | IBM Plex Sans 400/500/600 local `.woff2` | Bundle TTF/OTF, SIL OFL 1.1 |
| Numeric/code font | IBM Plex Mono 400/500/600 local `.woff2` | Bundle TTF/OTF, SIL OFL 1.1 |
| Brand mark | Original inline SVG 32×32 (green rounded square, ivory C arc + chevron) | Rasterize 28 px bar mark / keep vector |
| UI icons | 15 SVG symbols: 14 original functional glyphs + Material "settings" gear (Apache 2.0); 18–19 px optical size | Export or draw at 1×/2×; include Material Icons licence notice for the gear |
| Piece sets | `Papercut` (ivory outlined white, solid near-black black, 2.8/2.4 px strokes) and `Classic` (ivory fill + 1.25 px warm outline, charcoal black) from the same six silhouettes, 60×60 on board, previews 20 px | Ship real piece art. C project already has Papercut by Nikolay Anzarov (CC BY 4.0) — keep attribution in asset/licence records. Source/commission a distinct second open-source set for Classic. |
| Board themes | Code-drawn squares/overlays using the 18 token rows in §3.3 | Code-drawn; no image sets |
| Sounds | None shipped; optional Web Audio synth (move, capture, check, end, notify) behind Sound toggle (default on) | Ship 4–5 short WAV/OGG files mapped to the same events |
| Photos / stock imagery | None | None |
| Attribution in UI | None | None by default; keep licence records with assets |

Removed from the previous asset list: captured-piece monochrome palette/glyph row (material rows are gone), speaker/alert/moon/sun/nav icons, and unused font weight needs. No Lichess assets are used.

---

## 8. Backend additions required in C-hess (C11 protocol)

The UI simplification changes presentation only. Presentation removals (captured pieces/material, game info card, chat toggle) need no protocol change. The additions below remain required for the UI to be real; message names are proposals.

### 8.1 Chat and quick chat

- `CHAT_SEND { kind: "quick"|"text", id?: "gg"|"wp"|"ty"|"gtg"|"bye", text?: string }` forwarded relay ↔ peer or host ↔ guest; never authoritative to game state.
- Presets resolved from IDs on both ends; free text trimmed/whitespace-collapsed to 160 characters, control characters stripped, rate-limited (suggest 2 msg/s, burst 5). Dropped or answered with a non-fatal error when peer chat is off/unavailable.
- Client shows chat as a local overlay popover in online games only; incoming messages scroll to newest unless the user scrolled up (prototype always scrolls), and messages are not persisted in saves. No chat enabled toggle in this pass (removed UI); server-side blocking can still apply to text delivery.
- Chat must not block move delivery or occupy layout space.

### 8.2 Clocks

- V1 online: base 60 000 ms, increment 0. Room/game snapshot carries `clock { base_ms, inc_ms, remaining_ms[2], last_move_ms, running, flagged }`.
- Host authoritative: starts clocks, switches running colour on each move, applies increment, detects flag fall, broadcasts `CLOCK_UPDATE` / authoritative data in `MOVE_APPLIED`. Guest interpolates from its monotonic clock and never decides a flag alone; may send `FLAG_NOTICE` for host confirmation.
- `TIMEOUT` result uses the same result event with reason code so UI can print the short line `<Side> ran out of time` beside score.
- Reconnect resync includes remaining/running. Prototype pauses visible clock during system overlay; production protocol must state whether time continues while disconnected (recommended: continues unless host/server applies pause) and the UI line should match.
- Low-time threshold `< 10 000 ms`, tenths only below 10 s. Start-of-game hint no longer includes a first-move progress strip/timer; any first-move policy must be defined in the protocol, not implied by UI.

### 8.3 Themes, piece sets, coordinates default

- Persist local settings: `theme` (`DARK`/`LIGHT`), `board_theme` (18 IDs), `piece_set` (`PAPERCUT`/`CLASSIC`), `sound` bool, `coordinates` bool (default `OFF`; new profile should not enable labels), `relay_address` string. Browser prototype uses key `chess.settings.v2`.
- Board themes are data tables (light, dark, last, coordinate colors); overlays computed at draw time. Pieces are textures/svgs per set, e.g. `assets/pieces/<set>/{w,b}{K,Q,R,B,N,P}.png` at 120×120/128×128 (2× for 60–64 px draw). Settings are local-only and never sent to the opponent.

### 8.4 Annotations

- Client-local array (suggest max 32): `{ type: CIRCLE, sq }` or `{ type: ARROW, from, to }`; not transmitted.
- Right press/release same square toggles circle; right drag elsewhere adds arrow (dedupe exact arrow); live preview; any left board press clears all; moving or starting a new game clears; history browsing keeps them attached to squares.
- Draw after pieces, before promotion overlay: circle radius 0.39×square, stroke ≈0.08×square; arrow line ≈0.135×square, head ≈0.36×square, alpha 0.86–0.90; color `#63b84a` (light `#3f8f2c`). Same square→screen mapping as pieces for flipped boards.

### 8.5 History navigation preview

- Keep full move history + initial FEN; re-simulate to `view_ply` (scratch engine) or store per-ply `{board, turn, castling, ep, last_move, check_square}` snapshots. Cache the latest few.
- UI `view_ply` is separate from live ply: board, last-move/check highlights, current move cell follow `view_ply`; clocks/result follow live state.
- While `view_ply < live_ply`: block selection/drag/promotion, hide footer actions, disable draw/resign/takeback controls, show preview bar + Return to live. Incoming events update live/move list without changing `view_ply`; if live was displayed, follow new live ply. Game-over preview keeps result block and Return to live.

### 8.6 Draw and rematch state machine

- Draw events: `DRAW_OFFER`, `DRAW_ACCEPT`, `DRAW_DECLINE`, `DRAW_CLAIM { basis: THREEFOLD|FIFTY }`. Host validates a claim against authoritative position history/half-move clock and emits `GAME_OVER { result: DRAW, reason: DRAW_CLAIMED, basis }`. Offers clear on any move/decline/end; sender shows `Draw offered…`; receiver shows `Draw offered` + Decline/Accept.
- Rematch: `REMATCH_OFFER`, `REMATCH_ACCEPT`, `REMATCH_DECLINE`, valid after `GAME_OVER`. On accept both start a new game in the same room with colours swapped, clocks reset, host remains authoritative. Offerer shows disabled `Rematch` + spinner; receiver sees `Rematch?` + Decline/Accept; decline restores Rematch/Leave. The UI no longer has "New opponent" or analysis; Leave returns to hub, and a new room is created from Host / Open room if desired.
- Result reasons used for short lines: `Checkmate`, `<Side> resigned`, `<Side> ran out of time`, `Stalemate`, `Draw agreed`, `Draw claimed`/basis, `Insufficient material`. Score is carried separately (`1-0`, `0-1`, `½–½`).

### 8.7 Rooms, errors, disconnect

- Join failure codes: `ROOM_NOT_FOUND` → "Room not found.", `ROOM_FULL` → "Room is full.", `ROOM_EXPIRED` → "Room has expired."; transport-level `RELAY_UNREACHABLE`. Room codes six chars from unambiguous uppercase alphabet (suggest `ABCDEFGHJKLMNPQRSTUVWXYZ23456789`); normalize input uppercase.
- Expiry policy explicit (host cancel, timeout before first join, host leaves waiting room); host Cancel returns `ROOM_CLOSED` → `Cancel room` closes Room dialog with toast `Room closed.`.
- `PEER_LEFT`/disconnect: pause/continue policy explicit; send presence for waiting/leave UI; map states to short system dialogs in §4.7. Reconnect/Leave only; relay unreachable uses Reconnect/Leave and real relay choice is local settings (inline relay edit on hub), not a system-dialog action.

### 8.8 Suggested C shapes (illustrative)

```c
typedef enum { THEME_DARK, THEME_LIGHT } AppTheme;
typedef enum { PIECE_PAPERCUT, PIECE_CLASSIC } PieceSet;

typedef struct {
    uint32_t base_ms, inc_ms, remaining_ms[2];
    int running;        /* 0 white, 1 black, -1 none */
    bool flagged;
} ChessClock;

typedef enum { ANNOT_CIRCLE, ANNOT_ARROW } AnnotKind;
typedef struct { AnnotKind kind; uint8_t from, to; } BoardAnnotation;

typedef enum { RES_NONE, RES_WHITE_WIN, RES_BLACK_WIN, RES_DRAW } GameResult;
typedef enum {
    REASON_NONE, REASON_CHECKMATE, REASON_RESIGNATION, REASON_TIMEOUT,
    REASON_STALEMATE, REASON_AGREEMENT, REASON_CLAIM_THREEFOLD,
    REASON_CLAIM_FIFTY, REASON_INSUFFICIENT, REASON_ABORTED
} ResultReason;

typedef struct { uint64_t id; uint8_t from, to, promotion; } ChessMove;
```

**Raylib draw order:** stage bg → top bar (brand, room code, chat/gear buttons) → screen: hub or game → game: board squares (theme) → state overlays → pieces → legal dots/rings/check badge/optional coordinates → annotations → promotion shade/column → right rail: top player name + clock, move panel (controls, body, footer/result), bottom player name + clock → drag ghost → chat popover → settings flyout → modal/system scrim+card → toast. Use §4 coordinates 1:1 and §3.4 pixel font sizes; derive hit rects from the same constants. Material/captured-piece drawing is removed.

---

## 9. Keyboard, focus and accessibility

- Native buttons/inputs or proper roles (`switch`, `radiogroup`/`radio`, `dialog`, `status`, `alert`); visible `:focus-visible` ring 2 px `--focus`, offset 2 px (3 px on board). Inputs (`relay-input`, `code-input`, `chat-input`) rely on this ring plus a `--selection` border, never `outline:none`.
- Top-bar chat button has `aria-expanded` and `aria-controls="chat-popover"`; settings gear likewise controls the flyout. Room tag is plain text. Brand is "C-hess — Home".
- Modals/system: custom layer with `role="dialog" aria-modal="true"`, focus enters on open (data-autofocus or card), Tab/Shift+Tab cycle within the active dialog, Escape closes/cancels where allowed, focus returns to the trigger or its re-rendered equivalent. Confirm dialogs focus Cancel; join entry focuses first empty box or Join when complete; Room waiting focuses Copy; join/relay creating/busy states focus card.
- Settings: opening focuses the back chevron; each control restores focus via stable focus keys; Escape/gear/outside click close; explicit close/Escape focuses gear. Chat: opening focuses input; closing via X/chat button/Escape focuses chat button. Relay inline: edit focuses input, save/cancel/Escape focuses pencil.
- Board: fully playable with arrows + Enter/Space; `aria-activedescendant` tracks cursor square; square labels include square/colour/piece/check/selected. `#sr-status` polite live region announces moves/check/results/preview/rematch/chat open state.
- Non-color cues: active clock has lime top rail; low clock adds red + decimals; selected side/swatch/segment/piece option have border/fill/check plus ARIA state; checked king has badge; disabled controls use opacity .3–.55 and tooltips/ARIA; switches expose `role="switch"` + `aria-checked`.
- Reduced motion: animations/transitions collapse to ~0 ms; spinners become static rings alongside loading text.
- Fixed 1280×800 desktop stage; page-level scale preserves pointer mapping. Not a mobile layout target.

---

## 10. Deliberate deviations and known limits

1. **Desktop compact type:** 12–15 px chrome/labels with 40 px clocks follow the supplied reference notes and 1280×800 desktop density rather than a 16 px web-body baseline. Copy volume is deliberately tiny.
2. **Custom modal/system layers instead of native `<dialog>`:** the stage is CSS-transformed/scaled and the external Demo state bar must remain usable while forcing states; custom layers implement dialog roles, scrim, focus entry/trap/return, Escape, without escaping the scaled stage.
3. **Chat overlay:** the popover overlaps the right side of the right rail when open; it does not shift board/rail layout. This is an intentional overlay; chat is unavailable in local tables and on the hub.
4. **Simulated relay/opponent/clocks:** all scripted behavior described in §1 is prototype-only. Copy failure, blocked audio and storage unavailability fall back gracefully with concise feedback/memory state.
5. **Piece sets share geometry:** Papercut/Classic differ in finish only; desktop build needs two genuinely distinct licensed sets (Papercut exists in the C project; second must be sourced).
6. **Removed presentation data:** captured pieces/material differential, game info card, chat toggle, status meta labels and New opponent were removed on purpose; no backend protocol field is required for their removal.
7. **Settings storage key bumped to `chess.settings.v2`:** this guarantees fresh defaults (dark, brown board, Papercut, sound on, coordinates off) for the simplified prototype while still persisting new choices; no migration from `v1` is performed.
8. **Gear glyph:** Material Icons `settings` path (Apache 2.0); include licence/attribution record when shipping assets. Remaining icons and piece geometry are original to this prototype.
