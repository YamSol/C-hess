# C-hess — Desktop Client Design Specification

> Handoff for the C11 + raylib implementation at a fixed **1280×800** window.
> Prototype entry point: `index.html` (plus `styles.css`, `game.css`, `js/engine.js`, `js/data.js`, `js/app.js`, `assets/fonts/`).
> Reference basis: `references/NOTES.md`, `references/01..10-*.jpg`, `references/video-overview/*`.

---

## 1. Goal and product boundary

C-hess is a private two-player chess client with no accounts, no ratings, no matchmaking pool and no chess engine. Online play uses a host-created room with a six-character code; a relay pairs the two clients and the host's game is authoritative. Local hot-seat is a second real mode.

This prototype is a clickable specification for that client. It deliberately copies the **layout, density, hierarchy, controls and feedback patterns** of a proven desktop chess client, with C-hess branding and only the features listed in `references/NOTES.md`.

Not in V1 and not present in the UI: accounts, sign-in, ratings, matchmaking pool, "play against computer", analysis board, puzzles, watch, learn, tournaments, 3D board, background-image settings, dead top-navigation items.

The prototype simulates three things that real C-hess gets from the relay/opponent:

1. The scripted opponent (opening-book first replies, then legal moves).
2. Clock movement and timeout.
3. Relay availability, guest joining and disconnect events.

These simulations are for demonstrating states. They are not product features and are not exposed as fake controls inside the stage.

---

## 2. Deliverables and how to run

| File | Purpose |
|---|---|
| `index.html` | Runnable prototype entry. Open directly in a current Chromium/Firefox browser. |
| `styles.css` | Page shell, design tokens, top bar, Play hub, modals, settings flyout, system overlay, toasts. |
| `game.css` | Game table, board, annotations, chat, clocks, move list, action strip, game-over panel. |
| `js/engine.js` | Local chess rules engine: legal move generation, castling, en passant, promotion, SAN, check/checkmate/stalemate, insufficient material, threefold repetition, fifty-move rule, FEN, snapshots. |
| `js/data.js` | Board themes, piece-set definitions, quick-chat presets, Opera Game sample, claim sequence, promotion FEN, opening book, demo-state catalogue. |
| `js/app.js` | State, rendering, interaction flows, scripted opponent, clocks, persistence, demo loader. |
| `assets/fonts/*.woff2` | Self-hosted IBM Plex Sans (400/500/600) and IBM Plex Mono (400/500/600). |
| `DESIGN_SPEC.md` | This document. |

The page centers the 1280×800 stage, scales it down (never above 1:1) to fit the viewport, and keeps a 34 px "Demo state" bar outside the stage. State never depends on network access or a build step.

Persistence uses `localStorage` key `chess.settings.v1` for theme, board theme, piece set, sound, coordinates and relay address. If storage is unavailable, settings work in memory for the session.

---

## 3. Design direction

**One line:** Lichess-grade dark desktop chess chrome — neutral warm-charcoal surfaces, a board-dominant three-column table, lime active-clock rails, green action fills and slate-blue move selection — branded as C-hess with an original geometric mark.

- **Brand mark:** 32×32 rounded square (`#5a8b22`, radius 7) with an ivory "C" arc and a small ivory chevron/diamond in the opening. Wordmark `C-hess` in IBM Plex Sans 600, 20 px. The mark doubles as a large low-opacity watermark in the Play hero (5.5% opacity).
- **No Lichess assets:** no Lichess logo, wordmark, knight mark, or `lichess.org` string appears in the UI. No editorial/serif direction, no paper, no magazine masthead.
- **Density:** desktop-native compact chrome. The reference notes explicitly call for 13–14 px body/button text, so the stage intentionally uses 12.5–13.5 px chrome rather than the 16 px web-body default. Clocks and codes are large display numerals.
- **Surfaces:** flat, almost no drop shadows inside the stage; 3–7 px radii; 1 px low-contrast borders; hover is a raised neutral surface.
- **Motion:** functional only. Modals/flyout 160–200 ms ease-out; hover/pressed 80–160 ms; clock and highlights 80–180 ms. Reduced-motion users get near-zero animation and a static loading indicator.

### 3.1 Color tokens — Dark (default)

| Token | Value | Use |
|---|---|---|
| `--bg` | `#161512` | Page/stage ground, input wells, room-code card |
| `--bar` | `#1c1b18` | Top bar |
| `--panel` | `#262421` | Cards, chat, move panel, clocks, modals, flyout |
| `--panel-2` | `#2e2c29` | Mode buttons, action buttons, selected secondary surfaces |
| `--raised` | `#383632` | Switch off-state, scrollbar thumb |
| `--hover` | `#3b3935` | Hover surface |
| `--border` / `--border-strong` | `rgba(255,255,255,.065)` / `.12` | Panel and control borders |
| `--text` | `#e9e7e3` | Primary text |
| `--muted` | `#a6a39d` | Secondary text |
| `--dim` | `#918d87` | Tertiary text (still ≥4.5:1 on panels) |
| `--green` / `--green-hover` / `--green-active` | `#4f7f1f` / `#528320` / `#47731b` | Primary buttons, switches, selected rows |
| `--green-strong` | `#629924` | Status dots and accent rails |
| `--green-soft` | `rgba(98,153,36,.16)` | Claim/preview/selected tints |
| `--lime` | `#9bbd4d` | Active clock top rail, settings chevron, focus accents |
| `--accent-text` | `#a9c96a` | Active nav, text accents, material advantage |
| `--move-current-bg` / `--move-current-text` / `--move-cursor` | `#3d4b5f` / `#ffffff` / `#9cc1f0` | Current move cell and right cursor |
| `--danger` / `--danger-hover` | `#a63838` / `#b24343` | Resign/leave confirmation |
| `--err-bg` / `--err-border` / `--err-text` / `--err-icon` | `rgba(214,102,102,.10)` / `.30` / `#f0a3a3` / `#e57b7b` | Errors, offline relay |
| `--low-bg` / `--low-border` / `--low-text` | `#7f1d1d` / `#d36b6b` / `#f4dada` | Low clock (under 10 s) |
| `--focus` | `#8fb7ef` | Keyboard focus ring |
| `--annot` | `#63b84a` | Right-click board annotations |
| `--capture-fill` / `--capture-stroke` / `--capture-detail` | `#d9d6cf` / `#d9d6cf` / `#262421` | Captured-piece silhouettes in the material rows (light glyphs + dark detail lines on the dark ground) |

White text on `--green` measures ~4.8:1. Hover stays above 4.5:1. Disabled controls use reduced opacity plus non-color cues (spinner/label change).

### 3.2 Color tokens — Light (optional)

| Token | Value |
|---|---|
| `--bg` / `--bar` / `--panel` / `--panel-2` | `#f0efec` / `#ffffff` / `#ffffff` / `#f4f3f0` |
| `--raised` / `--hover` | `#e6e4df` / `#e9e7e2` |
| `--border` / `--border-strong` | `rgba(24,22,19,.10)` / `rgba(24,22,19,.20)` |
| `--text` / `--muted` / `--dim` | `#24221f` / `#5f5c56` / `#6f6b65` |
| `--green` / `--green-hover` / `--green-active` | `#456f1c` / `#3b6117` / `#345613` |
| `--green-strong` / `--lime` / `--accent-text` | `#4f7f1f` / `#5d881f` / `#3f6719` |
| `--green-soft` | `rgba(69,111,28,.11)` |
| `--blue-deep` / `--move-current-bg` / `--move-current-text` / `--move-cursor` | `#d6e1ee` / `#cfddeb` / `#1b2838` / `#2b67a8` |
| `--err-bg` / `--err-border` / `--err-text` / `--err-icon` | `rgba(170,48,48,.08)` / `.26` / `#8f2929` / `#a83535` |
| `--low-bg` / `--low-border` / `--low-text` | `#8b1f1f` / `#b84949` / `#f6dddd` |
| `--focus` / `--annot` | `#1f5fbf` / `#3f8f2c` |
| `--capture-fill` / `--capture-stroke` / `--capture-detail` | `#54504a` / `#54504a` / `#f2f1ed` |

Board colors are independent of the interface theme. Captured-piece silhouettes invert with the interface theme (light glyphs in Dark, dark ink glyphs in Light) so both material rows keep ≥3:1 contrast against the stage ground regardless of the captured piece's colour.

### 3.3 Board theme presets (18; first 12 shown, "Show more" reveals all)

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

Board state overlays are fixed across themes (drawn above the square, below the piece):

| State | Treatment |
|---|---|
| Last move (origin + destination) | theme `last` overlay |
| Selected square | `rgba(66,110,170,.84)` blue overlay |
| Legal quiet target | 18 px circle, `rgba(18,18,15,.30)` |
| Legal capture target | 58 px ring, 6 px stroke `rgba(18,18,15,.30)` |
| Drag hover over a legal target | `rgba(255,255,255,.36)` overlay (blue-white if selected) |
| Checked king | red radial `rgba(240,84,84,.97)` → `rgba(194,48,48,.94)` 44% → `rgba(126,24,24,.90)` plus a 20 px dark-red `!` badge with white border at the square's top-left (not color alone) |
| Coordinates | 10 px Sans 600, 84% opacity, file letter at bottom-right on the bottom display row, rank number at top-right on the right display column |

### 3.4 Typography

- **UI sans:** `"IBM Plex Sans"` 400/500/600, fallback `"Segoe UI", system-ui, sans-serif`.
- **Numerals / code:** `"IBM Plex Mono"` 400/500/600, fallback `"Cascadia Mono", Consolas, monospace`, `font-variant-numeric: tabular-nums`.
- Base stage: 13 px / 1.4.

| Role | Size / weight | Font |
|---|---|---|
| Brand wordmark | 20 / 600, -0.015em | Sans |
| Hero title | 29 / 600, -0.022em, line-height 1.15 | Sans |
| System dialog title | 18 / 600 | Sans |
| Modal title | 16 / 600 | Sans |
| Mode button title / flyout subpage title | 15 / 600 | Sans |
| Result score | 22 / 600 mono | Mono |
| Body / modal lead | 13 / 400–500, line-height 1.5–1.56 | Sans |
| Buttons | 13.5 / 600 (small 12–12.5, large 14); uppercase actions 12–12.5 / 600, +0.045em | Sans |
| Cards, rows, labels | 12.5–13.5 / 500–600 | Sans |
| Navigation links, material diff, quick chat | 10–12 / 600, tracking .05–.09em when uppercase | Sans/Mono |
| Section labels / overline | 10.5–11 / 600, uppercase, tracking .09–.13em | Sans |
| Clock | 38 / 500, -0.035em, tabular | Mono |
| Room code | 40 / 600, +0.20em | Mono |
| Join code digits | 24 / 600 | Mono |
| SAN moves | 12.5 / 500 | Mono |
| Move numbers | 11.5 / 400 | Mono |
| Coordinates | 10 / 600 | Sans |

Body-text tokens (`--text`, `--muted`, `--dim`) are chosen for ≥4.5:1 on `--bg` and `--panel`. Primary control labels are always white on `--green`, `--danger`, or `--panel-2` with verified contrast.

### 3.5 Spacing, radii, icons

- Major rhythm: 4 px base; layout gutters 12 / 16 / 24 / 48; micro spacing 2–10 px inside controls for optical alignment.
- Radii: 3–4 px controls/small inputs, 5–6 px cards, 7 px modals, 9 px switch pills. No oversized radii.
- Borders: 1 px; focus ring: 2 px solid `--focus`, offset 2 px (offset 3 px on board and modals).
- Icons: one family, 24×24 viewBox, 1.8–2.2 px round-cap/round-join strokes, filled only for directional transport glyphs (`nav-first/prev/next/last`) and chart-like accents. Functional icons render through an `icon(name, size)` helper that always emits `svg.od-icon` with `--od-icon-size`; content SVGs (brand mark, pieces, annotations) keep their own geometry.
- Symbol set: local-users, key, enter, relay, gear, sound-on, sound-off, chevrons, close, check, copy, flip, nav-first, nav-prev, nav-next, nav-last, takeback, flag, info, clock, send, alert, wifi-off, exit, refresh, edit, moon, sun, board, cube, theme, shuffle, stopwatch.

---

## 4. 1280×800 layout coordinates

Origin is the top-left of the stage. All values are CSS px at 1:1; the browser may scale the whole stage uniformly, the desktop build uses them directly.

### 4.1 Top bar — `x 0..1280, y 0..52`

| Element | Position |
|---|---|
| Bar | `x=0, y=0, w=1280, h=52`, background `--bar`, 1 px bottom border |
| Brand button | starts `x=24`, 28×28 mark + 9 px gap + wordmark, vertically centered |
| Primary nav (PLAY, LOCAL) | starts 24 px after brand; links 32 px high, 10 px horizontal padding, 12 px 600 uppercase, 0.075em |
| Relay chip | right cluster, 30 px high, 10 px horizontal padding, dot 7 px + label; 4 px right margin |
| Sound button | 34×34 |
| Settings button | 34×34; 24 px to stage right edge |
| Right cluster | relay chip → sound → settings, 6 px gaps |

Active nav: `--accent-text`. Top bar stays visible on every screen. When a modal, system overlay, toast or settings flyout is open, those layers mount above the screen area (modal/system cover the top bar too; settings flyout starts below the top bar; toasts sit above everything at the bottom).

### 4.2 Content band (shared by hub and game)

| Column | x range | width | y range | height |
|---|---|---|---|---|
| Left rail | 48..312 | 264 | 68..628 | 560 |
| Center | 336..896 | 560 | 68..628 | 560 |
| Right rail | 920..1232 | 312 | 68..628 | 560 |
| Gutters | 312..336 and 896..920 | 24 | — | — |
| Outer margins | 0..48 and 1232..1280 | 48 | — | — |

Screen coordinates below the 52 px top bar start at y=52; a 16 px top padding gives the band top y=68.

### 4.3 Play hub (`#screen-home`)

```
x=48                     x=312  x=336                         x=896  x=920                   x=1232
┌──────────────────────┐       ┌────────────────────────────────┐       ┌──────────────────────┐  y=68
│ Relay card  (≈184)   │       │                                │       │  (112px top pad)     │
├──────────────────────┤       │  PLAY                          │       │  [Local table   62]  │  y=180
│ How a table works    │       │  Choose your table.            │       │  [Host a game   62]  │  y=252
│ (flex: fills rest)   │       │  Real chess with a friend…     │       │  [Join with code 62] │  y=324
│                      │       │                                │       │                      │
│                      │       │        watermark mark          │       │  Private by default… │
├──────────────────────┤       │  ────────────────────────────  │       │  Takeback note…      │
│ C-hess V1 tags (≈92) │       │  Local · Codes · Authoritative │       │                      │
└──────────────────────┘       └────────────────────────────────┘       └──────────────────────┘  y=628
```

- **Home grid:** `padding: 16px 48px 0; grid-template-columns: 264px 560px 312px; column-gap: 24px; align-items: start`. Left column fixed height 560; hero 560×560; right column `padding-top: 112px`.
- **Relay card:** title "Relay" + status chip; address well 36 px high (mono 13.5, copy icon button 27×27); description; "Change address" secondary button 32 px high. Offline: red-tinted chip, red-tinted copy and offline description.
- **How a table works:** title 13.5/600; 3 steps, each 23 px numbered circle + 12.5/600 title + 12/400 description, 12 px gap.
- **Scope card:** label "C-hess V1" + non-interactive tags: No accounts, No ratings, No engine, No lobby list.
- **Hero:** overline "PLAY" 11/600 accent; title; 2–3 lines of copy max-width 322; optional body copy; large watermark mark 452×452 at right −58 / bottom −34, opacity .055; bottom fact row separated by a 1 px top border.
- **Mode buttons:** 3 × 62 px high, 10 px gap, `--panel-2`, icon well 36×36, title 15/600, subtitle 12/400 muted, trailing chevron 17 px. Hover raises surface and border.
- **Notes:** 12.5/1.58 muted; strong lead in `--text`.

### 4.4 Game table (`#screen-game`)

```
x=48                          x=312  x=336                          x=896  x=920                    x=1232
┌───────────────────────────┐       ┌──────────────────────────────────┐       ┌────────────────────────┐  y=68
│ Game info card (auto)     │       │                                  │       │ Captured by top   24px │
│                           │       │                                  │       │ ┌────────────────────┐ │  4
├───────────────────────────┤       │                                  │       │ │ Clock top     62px │ │
│                           │       │          BOARD  560×560          │       │ └────────────────────┘ │  4
│ Chat room                 │       │          64 squares × 70px       │       │ ● White · You    26px  │  4
│ flex: 1                   │       │                                  │       │ ┌────────────────────┐ │
│                           │       │                                  │       │ │ Move panel  rest   │ │
│                           │       │                                  │       │ └────────────────────┘ │  4
│                           │       │                                  │       │ ● Black · Opp.   26px  │  4
│                           │       │                                  │       │ ┌────────────────────┐ │
│                           │       │                                  │       │ │ Clock bottom  62px │ │
├───────────────────────────┤       │                                  │       │ └────────────────────┘ │  4
│ input / quick bar         │       │                                  │       │ Captured by bottom 24  │
└───────────────────────────┘       └──────────────────────────────────┘       └────────────────────────┘  y=628
```

**Left rail** — 264×560, flex column, 12 px gap.

- **Info card:** `padding 12px 14px`; 34 px icon well; title 13.5/600 ("1+0 • Casual • Bullet" online, "Casual • Local table" local); sub 11.5 muted ("right now" / "just now"); two player rows 12.5 (filled dot for White, outlined for Black + "White · You", etc.); after game over a 1 px divider + reason line 12/1.45.
- **Chat card:** flex 1, min-height 0, `--panel` card, overflow hidden. Header 38 px with title 12.5/600 and 34×18 switch; message list flex 1 with 8 px gaps, author 10.5/600 (accent for You), text 12.5/1.45; quick-chat bar 5 equal columns × 30 px high, 10.5/600 uppercase tracking; input row padding 8, input 32 px high, send button 32×32. Local games replace the chat body with a centered "Local table" note and no inputs.

**Center board** — `#board` at `(336, 68)`, 560×560, 8×8 of 70 px, radius 4. Squares are plain grid cells; pieces are 60×60 SVGs (`viewBox 0 0 64 64`). Overlays inside the board, bottom → top:

| z | Layer | Geometry |
|---|---|---|
| 0 | square fill | theme light/dark |
| 1 | state overlay `::before` | full square; last → selected → check → drag-over order of dominance |
| 2 | piece | 60×60 centered, drop-shadow `0 1.5px 0 rgba(0,0,0,.22)` |
| 3 | legal dot / capture ring / coordinates | dot 18 px centered; ring 58 px with 6 px border; coord 10 px at right edge |
| 4 | check badge | 20 px circle, top-left 4 px, `#7c1616`, white border + "!" |
| 5 | annotation SVG | 560×560 viewBox, circles r=27 stroke 5.5, arrows stroke 9.5 + 25×26 px head; green `--annot`; 0.9/0.86 opacity (preview 0.72/0.70) |
| 6 | promotion shade | full board, `rgba(8,8,7,.48)` |
| 7 | promotion column | 70×280 px aligned to destination file; top for White, bottom for Black |

Coordinates are HTML spans on the square, not extra board margin. Promotion column order: Queen, Knight, Rook, Bishop (top-to-bottom), each 70×70 button with a 58 px piece; first button auto-focused. Keyboard cursor uses an inset double ring (focus colour + white inner ring) on the cursor square when the board has `:focus-visible`.

**Right rail** — 312×560, flex column, 4 px gaps.

| Row | Height | Notes |
|---|---|---|
| Captured by top / material diff | 24 | Monochrome piece silhouettes 20×20 with −4 px overlap (`--capture-fill`/`--capture-stroke`/`--capture-detail`; light glyphs in Dark, dark ink glyphs in Light) so White- and Black-piece captures stay legible on the rail ground; missing-piece derivation from current preview position vs. start position; "+N" mono 11.5/600 accent only when positive |
| Top clock | 62 | 38 px mono time at left; 10/600 uppercase meta at right ("1+0 · Bullet", "Final", "Casual") |
| Top player strip | 26 | 8 px presence dot + bold role ("White"/"Black") + "· You/Opponent" muted |
| Move panel | flex (312) | See below |
| Bottom player strip | 26 | Mirrors top with bottom-board colour |
| Bottom clock | 62 | Mirrors top |
| Captured by bottom | 24 | Mirrors top material row |

**Vertical budget (rail-relative y):** top material `0..24`; top clock `28..90`; top player strip `94..120`; move panel `124..436`; bottom player strip `440..466`; bottom clock `470..532`; bottom material `536..560` (stage coordinates +68: `604..628`). Fixed rows total 224 px + 6 gaps × 4 px = 248 px, leaving 312 px for the move panel, which is `flex: 1 1 0; min-height: 0`; the rail never exceeds its 560 px box and the bottom material row ends exactly at the rail/stage band bottom, never beyond it. The rail uses `flex: none` on all six fixed rows so long SAN lists, chat, hints, draw banners, rematch asks or two-line reasons only shrink the move-panel body. Material rows are `24 px` high with `20 px` glyphs, leaving 2 px top and bottom inside the row. A worst-case 15-piece capture set occupies 244 px + 7 px margin + `+39` diff inside the 296 px inner row width; `.captures-list` is `flex: 1; min-width: 0; overflow: hidden` so it can never push the rail wider than 312 px.

Clocks: default `--panel`, 3 px transparent top rail; active = `--panel-2` + `--lime` top rail; low (<10 s) = `--low-bg` + `--low-border` top rail + light text and one decimal (`00:04.6`); local = `--:--` and "Casual"; game over = "Final", no active accent. At ≥10 s the display truncates to whole seconds (`01:00`, `00:39`); under 10 s it truncates to tenths (`00:04.6`).

**Move panel** — internal flex column, 312×~312.

- Toolbar 34 px: flip (31×28) + 1 px separator + first / previous / next / last (31×28, 18 px glyphs) + right status ("Live" with accent dot, "Preview 5/33" in accent with info glyph, "White/Black to move" in local games, or "Final").
- Body flex: move list, hint, empty state, preview, or result.
- Footer (`padding 6px 8px 7px`, 1 px top border): claim banner 28 px, pending line 22 px, then either action strip or offer banner. Offer-sent banner: 44 px min. Offer-received banner: icon+copy row then 2 equal buttons, ≈81 px total. In preview mode the footer is not rendered.
- Move rows: flex/grid `30px 1fr 1fr`, height 27 px; move number mono 11.5 right aligned with 8 px right padding; two SAN cells mono 12.5/500, 10 px horizontal padding. Current cell background `--move-current-bg`, text `--move-current-text`, 2 px right cursor in `--move-cursor`; future moves use `--dim`; auto-scroll centers the current cell in the 7 px scrollbar gutter.
- Start hint: padding 18px 15px 12px; 30 px info circle; two-line copy 13/500–600; green strip 28 px high at the bottom of the body with a fill layer driven by remaining first-move seconds (20 s). Text: "N seconds to play the first move" / "Waiting for White's first move…".
- Empty moves (fresh local / pending promotion): centered info icon + bold line + helper.
- Action strip: 3 equal buttons 36 px high, 8 px gap, `--panel-2`, 1 px border; curved takeback, ½ (mono 21), flag. Online takeback is marked muted with a 5 px lock dot and explains itself with a toast when clicked. Local takeback enables only after a move.
- Result block: 11px 13px 10px padding, centered; optional preview bar; score 22 px mono; italic reason 12 px; rematch area; actions pinned to bottom by `margin-top: auto`. Local actions: "New local game" + "Leave table". Online default: 42 px Rematch primary, 38 px New opponent secondary, 26 px Leave table ghost. Incoming rematch: tinted panel with "Opponent wants a rematch" and equal Decline/Accept buttons + Leave table ghost. Rematch sent: primary becomes non-interactive with spinner + "Waiting for opponent".

### 4.5 Modals, system overlay, toasts

| Layer | Geometry |
|---|---|
| Modal scrim (`#modal-root`) | inset 0, `rgba(8,8,7,.68)`, grid center, padding 24 |
| Modal card | width 480 default; 452 `.mid` (host side, join, relay); 430 `.narrow` (confirm); max-height 730; header ~50 px with 16/600 title and 30×30 close; body padding 18, gap 14; footer padding 0 18 18 |
| Host side cards | 3 columns in a 444 px content width → each ~141×112, 10 px gap |
| Room code card | well `--bg` with 1 px border; label 10.5/600 uppercase; code 40/600 mono; 36 px copy button |
| Join code boxes | 6 columns, 8 px gap, each ~64×56 (mid card), mono 24/600 centered, 1.5 px border → lime on focus; inline error below |
| Confirm dialog | header, body text 13/1.55, actions right-aligned, secondary 36 px + danger 36 px, min-width 96 |
| System card (`.system-card`) | width 432, padding 24 24 20, centered; 48 px icon circle, 18/600 title, 13/1.56 body, stacked full-width actions with 8 px gap |
| Toast | bottom 22 px, centered, `#f0ede8` on dark / `#24221f` on light, 12.5/500, padding 8×14, radius 4 |

### 4.6 Settings flyout

- Anchored right: `top: 52px; right: 0; bottom: 0; width: 336px`; `--panel`, 1 px left border, left-directed shadow; slides in 200 ms from +18 px.
- Header 49 px: optional 32×32 lime back chevron, 15/600 title, 32×32 close.
- Scroll body padding 7px 0 18px; home rows 54 px minimum, subpages use 18 px side padding.
- Home rows: icon well 30×30 (2×2 theme swatch, 24 px king, moon/sun), title 13.5/600, sub 11.5 muted, meta 12 muted at right, chevron 17. Divider 1 px; switch rows 52 px min with 34×18 switch; footer note 11.5.
- Board page: 3-column grid, 10×9 px gaps; each swatch ~94×66 px (aspect 1.42:1), radius 3, 2 px transparent border → lime when selected; green check disc 17 px at top-right; name 10.5 px under the swatch. 12 presets by default, "Show more" reveals 6 more (18 total); coordinates switch repeated below.
- Piece set page: two stacked rows (`Papercut`, `Classic`) with an 8-piece preview strip (R N B Q K B N R, 28 px each) and meta row. Selected row becomes solid `--green` with white text and "· Selected".
- Theme page: two 58 px option rows (`Dark` default, `Light`) with 32 px icon circle, title/sub, check on the selected row.

---

## 5. Component and interaction reference

### 5.1 Board interaction

**Live-state definition:** the live position is `moveHistory.length`. `viewPly` selects which snapshot is displayed. The board is interactive only when `viewPly === livePly`, the game is active, no promotion overlay/modal/system/settings layer is blocking, and it is the local side to move (local mode) or the user's colour's turn (online).

- **Click-to-move:** left `pointerdown` clears all annotations. If a piece is selected and the pressed square is a legal destination, the move executes immediately (or opens promotion). Otherwise pressing an own piece selects it: blue overlay on origin, dot/ring on legal destinations, square keyboard cursor moves there. Pressing the same selected piece again (without dragging) deselects. Pressing an empty/opponent square that is not a legal target clears the selection. Clicking a legal destination for a selected piece is handled before any drag starts.
- **Drag-and-drop:** pressing an own piece also arms a drag. After ≥4 px pointer travel the source piece dims and a 64 px ghost follows the pointer; legal hover target gets a white overlay. Drop on a legal target executes; drop on the origin keeps selection; drop elsewhere deselects and snaps back. Ghost and overlays live above the board (`#drag-layer`, z 55) and use stage-local coordinates so browser scaling is exact.
- **Promotion:** any pawn move onto the last rank with a promotion flag opens the overlay instead of moving. Four buttons (Q, N, R, B) render in the destination file; the first is focused. Choosing one completes the move; pressing Escape, clicking the shade/outside the column, or clicking the board cancels and returns focus to the board. Promotion while flipped aligns the column to the flipped file and places it at the bottom for Black.
- **Right-click annotations:** context menu is suppressed. Right `pointerdown` starts a gesture: release on the same square toggles a green circle on that square; release on another square adds a green arrow from origin to target (duplicate arrows are ignored, reverse arrows are separate). Multiple arrows/circles persist; the live preview follows the pointer across squares. Any left `pointerdown` on the board clears all annotations; a move also clears them. Annotations are display-layer only and are allowed in preview and game-over positions.
- **Flip:** swaps `orientation`; board, coordinates, annotations, clocks, captured rows and player strips all mirror. Selection/legal hints are cleared.
- **Keyboard:** the board is one focusable grid (`role="grid"`, rows with `display: contents`, 64 `gridcell` children, `aria-activedescendant`). Arrow keys move the cursor in display coordinates; Enter/Space selects, switches selection, moves to a legal target or opens promotion. Escape cancels promotion/selection. Squares are labelled `"e4, White pawn"`, checked king adds `", in check"`, selected adds `", selected"`.

### 5.2 History navigation / preview

- Four toolbar buttons plus direct move-cell buttons jump to any ply: first (0), previous (−1), next (+1), last (live). Disabled controls carry `aria-disabled="true"` and reduced opacity.
- Moving away from live enters **preview mode**: board and captured rows show that ply's snapshot; current move cell highlights that ply; future SAN cells dim; the move panel shows "Viewing move X of Y" with a green-tinted "Return to live" button; the footer actions are hidden. The live clock keeps running.
- Incoming live moves while previewing update the move list/live cache without changing `viewPly`; "Return to live" jumps to the newest ply and returns focus to the board.
- If the game ends while previewing, the result block keeps the preview bar above the score; navigation still works and the board remains non-interactive.
- Snapshots are stored per ply (board array, side to move, last move, check square) in the prototype; in raylib, re-simulate up to `viewPly` from the initial position or keep a snapshot ring.

### 5.3 Clocks, capture/material, and timing

- Online games are 1+0 casual bullet, 60 s each, no increment. Only the side to move ticks. Clocks pause while the prototype's settings flyout, resign/leave confirmation, or system overlay is open; in the raylib online client clocks follow the host protocol (see §8.2) and should not pause for local overlays.
- Low-time state begins at `< 10 s`, switches to one decimal and deep red. At 0 the opponent wins by timeout (`0-1` / `1-0`, reason `"White ran out of time • Black is victorious"`). Timeout is suppressed once a result exists.
- First-move hint timer is a separate 20 s countdown, shown only at ply 0 of a fresh online game. When it reaches 0 the strip reads "Make your first move"; it does not abort the game in the prototype.
- Captured lists and material differential are derived from the **previewed** position relative to the game's starting counts (works for FEN-loaded games too). Missing opposing pieces are grouped Q, R, B, N, P; the side with more captured value shows `+N` in mono accent.

### 5.4 Draw flows

- **Offer (online):** ½ button → `drawOffer = "sent"`. Footer action strip is replaced by a "Draw offer sent / Waiting for opponent to respond…" banner. In normal flow the scripted opponent declines after 1.5 s, a toast says "Opponent declined the draw offer.", and the action strip returns. Demo state `game-draw-sent` holds the waiting view.
- **Incoming offer:** `drawOffer = "received"` renders "Opponent offers a draw" with Decline and Accept buttons. Accept ends the game `½–½`, reason "Draw agreed • Game drawn". Decline clears the offer, returns the action strip and shows the toast "Draw declined." Demo state `game-draw-received`.
- **Claim draw:** when the engine reports threefold repetition or half-move clock ≥ 100, a 28 px banner appears above the action strip: `½` + "Threefold repetition" or "Fifty-move rule" + right-aligned "Claim draw". Clicking it ends the game `½–½` with "Draw claimed • Threefold repetition" (or "Fifty-move rule"). Demo state `game-claim` repeats the knight shuffle four times (`Nf3 Nf6 Ng1 Ng8` ×2) and is genuinely claimable from the move history.
- **Local table:** ½ immediately agrees a draw ("Draw agreed • Game drawn"); claim banner appears if the local position qualifies. Local games never show "offer sent".

### 5.5 Resignation, rematch, leave, return

- **Resign:** flag button opens the confirm dialog (default focus "Keep playing"). Copy: "Resign this game? Your opponent will be awarded the win. This can't be undone." Online resigns the user's colour; local resigns the side to move (title "Resign for White/Black?"). Confirm ends the game with `"<Side> resigned • <Other> is victorious"` and focuses Rematch in the result block.
- **Game-over panel:** score, italic reason, actions as in §4.4. No analysis-board button.
- **Rematch offer (online):** primary becomes disabled with spinner + "Waiting for opponent"; after 1.45 s the scripted opponent accepts (held in demo state `over-rematch-wait`). Accept starts a fresh 1+0 game in the same room with **colours swapped**, clocks reset to 01:00, board orientation set to the new user colour, chat and annotations cleared, and a toast "Rematch on — colors swapped. You play White/Black." If the user is now Black, the start hint shows "Opponent moves first" and the scripted White opening arrives after 1.1 s.
- **Incoming rematch:** demo `over-rematch-in` shows "Opponent wants a rematch" with Decline / Accept and Leave table. Decline returns the normal result actions and toasts "Rematch declined." Accept performs the same swap.
- **New opponent:** closes the game, returns to the Play hub and immediately opens Host → side choice (so a host can create a new room). Focus lands on the selected White side option.
- **Leave table:** from a game-over result returns to Play hub with focus on Local table. From an in-progress game, the Play nav / Local nav ask for confirmation first ("Leave this table?"); local games with no moves leave without confirmation. In-progress local games use "Leave local table?" / "Start a new local table?" copy.
- **Return:** "Return to live" returns from a history preview. Leaving discards the table; a new table is started from Play or Local. No hidden "resume last online game" feature is implied.

### 5.6 Chat (prototype addition; backend not yet implemented)

- Online chat card header switch toggles chat on/off (`role="switch"`). Off: messages replaced by "Chat is turned off…", quick buttons and input disabled.
- Quick-chat presets: `GG → "Good game!"`, `WP → "Well played!"`, `TY → "Thank you!"`, `GTG → "Good game, gotta go!"`, `BYE → "Bye!"`. Free text up to 160 characters, trimmed and whitespace-collapsed. Enter or the send button appends a message, clears the draft, scrolls to the newest message and plays a soft notification tone. Empty messages are ignored.
- Messages show a small author line (`You` in accent, `Opponent` in muted) above the text (plain lines, no bubbles).
- The first quick message in a game triggers one scripted opponent reply after ~0.95 s (e.g., GG → "Good game!", TY → "You too!", WP → "Thanks!", GTG → "GG, take care!", BYE → "Bye!"). Free text gets no automatic reply. Draft text and focus survive re-renders caused by incoming moves/replies.
- Local games show a static "One board, two players." note instead of chat.

### 5.7 Relay address, host flow, join flow

**Relay modal:** title "Relay address", lead "Both players connect to this relay to create or join private rooms.", label "Host and port", input prefilled from settings, placeholder `127.0.0.1:4747`, helper "Default: 127.0.0.1:4747. Stored locally on this computer." Enter saves. Validation: non-empty `host:port` where host matches `[A-Za-z0-9][A-Za-z0-9.-]*` and port is 1–65535. Invalid values keep the modal open, mark the input, show an inline error with alert icon and explanatory remedy, and focus the input. Save updates the top bar chip, Play relay card, persisted settings and toasts "Relay address saved." The default address is a **placeholder**, not a live service.

**Host flow:**

1. **Choose side** modal (title "Host a game", width 452): lead copy; three radio-style cards — White ("First move", white king piece), Random ("Decided on open", shuffle glyph), Black ("Second move", black king piece). Selected card gets `--green-soft`, 1 px lime border plus inset ring and a green check disc; `role="radiogroup"`/`role="radio"` with `aria-checked`. Note: "Random is decided when the room opens. The host's game is authoritative." Footer Cancel ghost + Create room primary.
2. **Creating:** pressed card disabled, primary disabled with spinner "Opening room…", focus on modal card (not on a button) to prevent accidental cancel by a second Enter; lasts ~720 ms. If relay is offline → error step.
3. **Room ready** (waiting): **Room code** label + `K7M2QX` in 40 px mono with wide tracking; hint "Share this code with your opponent. The game starts when they join."; Copy code primary button (clipboard API with legacy fallback; success changes icon/label to "Copied!" for 1.7 s and toasts "Room code K7M2QX copied."; failure toasts manual-copy guidance). Two meta wells: "Your side" (You play White/Black; Random resolves to White in the prototype) and "Relay" (`host:port`, mono). Spinner line "Waiting for opponent…" with `role="status"`. Footer single secondary "Cancel room" → closes the modal, clears timers, restores focus to the Host trigger and toasts "Room K7M2QX closed." Waiting is held until a relay join event or a demo-state change.
4. **Relay error:** red-tinted panel with alert icon, title "Couldn't reach the relay", body naming the code and address and telling the user to check the relay. Actions: Try again primary (re-enters creating, 780 ms, then succeeds, marks relay online and moves to Room ready), Change relay address secondary (switches to the relay modal), Cancel ghost.

**Join flow:** modal "Join with code" (width 452) with lead copy, label "Room code", six segmented inputs (56 px high, mono 24/600 uppercase). Typing an alphanumeric advances and selects the next box; letters are uppercased; non-alphanumerics are rejected; Backspace on an empty box clears/focuses the previous; arrows move; paste fills from the box (or from the start when six characters are pasted) and focuses the first empty/last box. Blur validation: if at least one character exists and the code is incomplete, the inline error "Enter all 6 characters." appears under the group. Join (or Enter) with missing characters behaves the same, marks empty boxes, shows the alert icon and focuses the first empty box. Cancel ghost closes.

| Code entered | Connecting result |
|---|---|
| Not complete | Inline validation error, stays in entry |
| `K7M2QX` | 950 ms "Connecting to room K7M2QX" (spinner, relay address line, Cancel) → game table as **Black**, room `K7M2QX`, start-of-game hint "You play the Black pieces / Opponent moves first." Chat seeds one opponent message: "Welcome — good luck!" Toast "Joined room K7M2QX. You play Black." |
| `FULL42` | Error state: "Room is full" — "Room FULL42 already has two players. Ask the host for a new room code." |
| `GONE99` | Error state: "Room code expired" — "Room GONE99 is no longer open. Ask the host to create a new room." |
| Any other six characters (e.g., `Q4T9ZP`) | Error state: "Room not found" — "We couldn't find a room with code … Check the six characters and try again." |

Connecting state: spinner 26 px, title "Connecting to room CODE", body "Asking the relay at <address> to pair this client with the host.", Cancel secondary; focus sits on the modal card during connecting, so a double Enter cannot abort by accident. Cancel returns to entry with the code preserved and Join focused. Error state: six disabled boxes showing the code, error panel (alert icon, title, body), buttons Back to Play (ghost/secondary) and Try another code (primary, default focus; clears boxes and returns to entry).

### 5.8 Settings flyout behavior

- Gear toggles the flyout. Opening: page = overview, first row (or close if empty) is focused. Closing paths: close X, Escape, gear again, or any click outside the flyout (board click closes without moving; chat-input click refocuses the input after closing; other action clicks continue to their action). Focus returns to the gear on explicit close/Escape.
- Selecting a setting re-renders and restores focus to the equivalent control via stable `data-focus-key` anchors; Back returns to overview and focuses the row for the page just left.
- Every option applies immediately: board theme recolors the live board and previews; piece set swaps the SVG finish on board, captured pieces, promotion overlay and previews; theme swaps stage tokens (surface, text, flyout, modals, toasts), never board colours; sound toggles Web Audio feedback; coordinates add/remove the 10 px labels on the board and persists.
- "Show more" toggles 12 ↔ 18 board presets and updates `aria-expanded` and the button label "Show more"/"Show fewer".
- The selected states are conveyed by green fill/border, check disc/icon and `aria-pressed`/`aria-checked`, not color alone.

### 5.9 Connection and relay states

| State | Trigger / demo | Copy and actions |
|---|---|---|
| Connection lost | `sys-disconnect` | Title "Connection lost"; body names relay address and says clock is paused. Reconnect primary (spinner "Reconnecting…" 950 ms, focus on card; on success relay online, overlay closes, game unfreezes, toast "Reconnected — game resumed.", focus board) + Leave table secondary. |
| Opponent left | `sys-opponent-left` | Title "Opponent left the table"; body "The relay lost your opponent's connection. The game is paused until they come back." Leave table primary + Keep waiting secondary. Opponent's presence dot turns amber. |
| Waiting for opponent | Keep waiting | Title "Waiting for opponent"; spinner icon; body "The game is paused. It resumes as soon as your opponent reconnects to the relay." Leave table primary. |
| Relay unreachable | `sys-relay-error` (home behind is offline) | Title "Relay unreachable"; body names address and offers checking/changing it. Try again primary → updating spinner → success clears overlay, sets relay online, toasts "Relay is reachable again.", focus Local table. Change relay address secondary → opens relay modal. Cancel ghost dismisses. Top bar chip and Play relay card show Offline until reconnect. |
| Host relay error | `host-error` / host flow when relay offline | Inside Host modal; see §5.7. |

System overlays use a dimmed full-stage scrim and a 432 px centered card. Focus is moved into the dialog; Tab/Shift+Tab cycle inside while a modal or system overlay is open. Escape dismisses relay-error (cancel), confirmations, host/join/relay modals, and cancels promotion, but does not dismiss disconnect/opponent-left dialogs.

---

## 6. State model and transitions

### 6.1 High-level state

```
S.screen        "home" | "game"
G.mode          "online" | "local"
G.userColor     "w" | "b" (online) | null (local)
G.orientation   bottom colour: "w" | "b"
G.viewPly       0..livePly  (livePly = engine.moveHistory.length)
G.result        null | { base, score, winner, reason }
G.drawOffer     null | "sent" | "received"
G.rematch       null | "sent" | "received"
G.pending       bool (online: move sent / waiting for opponent's reply)
G.promotion     null | { from, to, color }
G.selected      null | square index
G.legalMoves    Move[] for the selected square
G.annotations   [{type:"circle", sq} | {type:"arrow", from, to}]
G.clocks        { w: seconds, b: seconds }
G.freeze        bool (pauses prototype clock/scripts; set by held demo snapshots)
G.showStartHint bool, G.firstMoveLeft 0..20
G.chatOpen      bool, G.chat [{who:"you"|"opponent", text}]
S.settingsOpen, S.settingsPage "home"|"board"|"pieces"|"theme", S.showAllBoards
S.modal         null | "host" | "join" | "relay" | "resign" | "leave"
S.host          {step:"side"|"creating"|"waiting"|"error", side:"white"|"random"|"black", code}
S.join          {code[6], status:"entry"|"connecting"|"error", errorType, inlineError}
S.system        null | {type:"disconnected"|"opponent-left"|"opponent-waiting"|"relay-error", busy}
S.relayAddress, S.relayOnline, S.relayDraft, S.relayError
S.theme "dark"|"light", S.boardTheme, S.pieceSet, S.sound, S.coordinates
```

### 6.2 Game phases

```
                 ┌──────────── result exists (frozen board, result block) ────────────┐
                 │                                                                      │
start game ──▶ ACTIVE (live) ──move──▶ ACTIVE (pending) ──scripted reply──▶ ACTIVE (live)
                 │  ▲                      │
                 │  └── opponent timer ───┘
                 ├─ nav first/prev/goto ─▶ PREVIEW (viewPly < livePly; board read-only; live clock continues)
                 │        └─ next/last/Return to live ─▶ ACTIVE (live)
                 ├─ ½ offer ─▶ OFFER_SENT (footer banner; scripted decline → ACTIVE)
                 ├─ incoming offer ─▶ OFFER_RECEIVED (Accept → result; Decline → ACTIVE)
                 ├─ claim banner ─▶ result (Draw claimed)
                 ├─ flag ─▶ confirm resign ─▶ result (Resignation)
                 ├─ timeout ─▶ result (Timeout)
                 ├─ checkmate/stalemate/insufficient material ─▶ result
                 ├─ disconnect ─▶ SYSTEM overlay (clock paused; Reconnect → previous live/preview state)
                 └─ opponent left ─▶ SYSTEM overlay (Keep waiting → waiting; Leave → Home)
result ──▶ rematch sent / rematch received / accepted (new game, swapped colours) / New opponent (Home + Host modal) / Leave (Home)
```

Legal move generation, SAN, check/mate/stalemate, insufficient material, repetition count and draw claim are local in the prototype. In production the host is authoritative and the guest mirrors validated events.

### 6.3 Demo-state switcher (outside the stage)

`#demo-bar` is a 34 px dark pill above the stage: "DEMO STATE" label, previous/next icon buttons, and a grouped `<select>` (36 states). Selecting a demo resets transient state, cancels all timers, closes modals/settings/system overlays, clears toasts, then constructs the real state used by the flows — never a static screenshot. User visual preferences (theme, board, pieces, sound, coordinates, relay address) are preserved across demo switches; relay status resets to online unless the demo is `sys-relay-error`.

| Group | IDs, in order |
|---|---|
| Play & tables | `play` (initial), `host-side`, `host-waiting`, `host-error`, `join-code`, `join-connecting`, `join-notfound`, `join-full`, `join-expired`, `local-fresh`, `local-active` |
| Game | `game-start`, `game-active`, `game-selected`, `game-pending`, `game-low`, `game-check`, `game-promotion`, `game-annotations`, `game-draw-sent`, `game-draw-received`, `game-claim`, `game-chat` |
| Settings flyout | `settings-home`, `settings-board`, `settings-pieces`, `settings-theme` |
| Game over | `over-mate`, `over-resign`, `over-timeout`, `over-draw`, `over-rematch-wait`, `over-rematch-in` |
| Connection & relay | `sys-disconnect`, `sys-opponent-left`, `sys-relay-error` |

What each demo constructs:

| ID | Screen and state |
|---|---|
| `play` | Home; relay online; default settings. |
| `host-side` / `host-waiting` / `host-error` | Home dimmed by Host modal at side choice (White selected), Room ready with `K7M2QX`, or Relay error. |
| `join-code` / `join-connecting` / `join-notfound` / `join-full` / `join-expired` | Home + Join modal: empty entry, connecting `K7M2QX`, or error with codes `Q4T9ZP`, `FULL42`, `GONE99`. |
| `local-fresh` | Fresh Local table: untimed `--:--` clocks, empty move panel "White to move", takeback muted until the first move. |
| `local-active` | Local table after `1.e4 e5 2.Nf3 Nc6 3.Bb5 a6`; untimed clocks; takeback active; chat replaced by local note. |
| `game-start` | Fresh online game, user White, 01:00 each, hint at 20 s, live scripted opponent enabled. |
| `game-active` | Opera Game after 14…Qe6, user White to move, clocks 00:47 / 00:39 (39.2 s), seeded chat, clocks running. |
| `game-selected` | Same position, Bishop g5 selected, legal dots/capture ring shown, clock/freeze held. |
| `game-pending` | Same position + `15.Bxd7+`, user clock 46.2 s, Black to move, Black in check, "Move sent — waiting for opponent", held. |
| `game-low` | Midgame with White clock 7.4 s, running; turns red with tenths and can flag naturally. |
| `game-check` | Opera Game after `11.Bxb5+`, Black king e8 checked, held; view at ply 21. |
| `game-promotion` | FEN `1r5k/P4ppp/8/8/8/8/6PP/1R4K1 w - - 0 42`, clocks 42.0 / 39.5, promotion overlay open for a7–a8; White to choose. |
| `game-annotations` | Midgame + arrows b5→d7, d1→d8, b3→b8 and circles d7, f6; held. |
| `game-draw-sent` / `game-draw-received` | Midgame + draw banner sent / incoming offer. Held. |
| `game-claim` | Fresh game after `1.Nf3 Nf6 2.Ng1 Ng8 3.Nf3 Nf6 4.Ng1 Ng8`; threefold claim banner available. Held. |
| `game-chat` | Midgame with three messages; chat active. Held. |
| `settings-home` / `-board` / `-pieces` / `-theme` | Midgame behind the open flyout at the named page; clock paused. |
| `over-mate` | Full Opera Game to `17.Rd8#`; result `1-0`, "Checkmate • White is victorious", clocks 45.2 / 38.6, held. |
| `over-resign` | Midgame result `0-1`, "White resigned • Black is victorious". |
| `over-timeout` | Midgame result `0-1`, "White ran out of time • Black is victorious", White clock 00:00.0 low-red. |
| `over-draw` | Midgame result `½–½`, "Draw agreed • Game drawn". |
| `over-rematch-wait` / `over-rematch-in` | Checkmate result with rematch sent (disabled spinner) or incoming ask (Decline / Accept). Held. |
| `sys-disconnect` / `sys-opponent-left` | Midgame + respective system dialog, held. |
| `sys-relay-error` | Home with relay offline + Relay unreachable dialog. |

Held states set `G.freeze = true` so clocks and scripted responses wait for review. A real user move in a held game unfreezes it and continues the normal flow.

Flow transitions keep the switcher in sync with the nearest matching state via a small `syncDemoTag` helper (e.g., Host create → `host-waiting`, Join submit → `join-connecting` then `join-*`, successful join/rematch → `game-start`, game end → matching `over-*` when the user is White, leaving to Play → `play`). This keeps the select label meaningful when the reviewer drives the flows by clicking; it never alters the state machine.

---

## 7. Content, sample data and assets

### 7.1 Sample game — Opera Game (Paris Opera House, 1858)

White: Paul Morphy. Black: Duke Karl & Count Isouard. Result 1-0.

```
1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7
8. Nc3 c6 9. Bg5 b5 10. Nxb5 cxb5 11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7
14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8#
```

The default midgame state sits after `14…Qe6` (28 plies): White to move, Black up material but facing the forced finish. The full game ends in checkmate, which drives the game-over demo. Positions are generated by the engine from the SAN list; no pre-baked board strings are used.

Other demo data:

- Claim sequence: `Nf3 Nf6 Ng1 Ng8 Nf3 Nf6 Ng1 Ng8`.
- Promotion FEN: `1r5k/P4ppp/8/8/8/8/6PP/1R4K1 w - - 0 42`.
- Default room code / success join code: `K7M2QX`.
- Error demo codes: `FULL42` (full), `GONE99` (expired), `Q4T9ZP` and any other six characters (not found).
- Default relay placeholder: `127.0.0.1:4747`.
- Quick chat: GG/WP/TY/GTG/BYE as listed in §5.6.
- Opening book for the scripted opponent: White `e2e4 d2d4 g1f3 c2c4`; Black replies keyed to White's first move (e.g., `e2e4 → e7e5 c7c5 e7e6 c7c6 d7d6`) then general legal opening moves, then random legal moves.

### 7.2 Assets

| Asset | Prototype implementation | Desktop requirement |
|---|---|---|
| UI font | IBM Plex Sans 400/500/600, local `.woff2` (latin subset) | Bundle IBM Plex Sans TTF/OTF; SIL OFL 1.1 |
| Numeric/code font | IBM Plex Mono 400/500/600, local `.woff2` | Bundle IBM Plex Mono TTF/OTF; SIL OFL 1.1 |
| Brand mark | Original inline SVG (32×32 rounded square + C arc + chevron) | Rasterize at 1×/2× (28 px bar, ~450 px watermark) or draw vector |
| UI icons | 36 original inline SVG symbols, 24×24 stroke family | Export SVG/PNG atlas at 1×/2×; keep 18–21 px optical size |
| Piece sets | `Papercut` (outlined ivory white pieces, solid near-black black pieces) and `Classic` (solid ivory + thin outline, charcoal black), both drawn from the same six original symbol geometries with different fills/strokes | Ship real piece art. The C project already has **Papercut** by Nikolay Anzarov (CC BY 4.0) — keep attribution in the project's asset/licence records. Source a second open-source set (or commission one) for `Classic`; do not rely on the prototype's finish-only variation as final art. |
| Sound | No audio files. Optional Web Audio clicks: move, capture, check, end, notify | Ship 4–5 short WAV/OGG files mapped to the same events. Sound toggle defaults on. |
| Captured-piece glyphs | Same six piece symbols rendered with the capture palette (`--capture-fill`/`--capture-stroke`/`--capture-detail`) at 20×20 px in the right-rail material rows; ignores piece colour so black captured pieces do not disappear into the dark ground | In raylib, draw captured pieces with a monochrome tint (light `#d9d6cf` in Dark, dark `#54504a` in Light) or pre-render silhouette atlases; never draw near-black captured glyphs directly on `--bg`. |
| Board textures | Code-drawn squares and overlays | Code-drawn with the token table in §3.3. Do not ship 18 image sets. |
| Photos / stock imagery | None | None |
| Attribution in UI | None | None by default; keep licence records in the repository/assets sidecar. |

No Lichess assets are used or required. Lichess is referenced only as behavioural/layout inspiration.

### 7.3 Why two prototype piece sets look close

The prototype defines six base silhouettes (K, Q, R, B, N, P) and renders 12 colour variants; the picker's two sets change finish: `Papercut` uses 2.8 px dark outlines on ivory white pieces and solid near-black black pieces; `Classic` uses ivory white fill with a 1.25 px warm outline and charcoal black pieces. This is sufficient to exercise the picker, live board updates and asset slot. For raylib, ship two genuinely distinct licensed vector/raster sets behind the same `piece_set` enum.

---

## 8. Backend additions required in C-hess (C11 protocol)

Current protocol (per NOTES): room create/join, moves, draw offer/accept/decline, draw claim, resign, rematch (colors swap), disconnect/peer-left. The following additions are needed for this UI to be real. Message names are proposals; wire format can follow the existing protocol style.

### 8.1 Quick chat and chat

- `CHAT_SEND { kind: "quick"|"text", id?: "gg"|"wp"|"ty"|"gtg"|"bye", text?: string }` forwarded relay → peer or host → guest; never authoritative to game state.
- Presets resolved from IDs on both ends; free text trimmed to 160 bytes/graphemes, sanitised for control characters, rate-limited (suggest 2 messages/s, burst 5) and dropped silently or answered with a non-fatal error when the peer's chat toggle is off.
- Client keeps a per-game toggle; messages are not persisted in saves. UI clamps long text, wraps and scrolls; incoming message scrolls to bottom unless the user has scrolled up (prototype always scrolls).
- Reliable ordering is not required beyond transport order; chat must not block move delivery.

### 8.2 Clocks

- Game mode for V1 online: base 60 000 ms, increment 0. Clock state should travel with game/room snapshots: `clock: { base_ms, inc_ms, remaining_ms[2], last_move_ms, running: 0|1, flagged: 0|1 }`.
- Host is authoritative: it starts the clock when the game starts, switches running colour on each move, applies increment, detects flag fall, and broadcasts `CLOCK_UPDATE` (remaining, running, timestamp) or includes authoritative clock data in `MOVE_APPLIED`. Guest interpolates locally from its monotonic clock and never decides a flag on its own; it may send `FLAG_NOTICE` for the host to confirm.
- End-of-game `TIMEOUT` result uses the same result event as checkmate/resign with reason code so UI can print `"<Side> ran out of time • <Other> is victorious"`.
- Reconnect resync: snapshot includes remaining and running; guest adjusts its local offset. During a connection loss the prototype pauses the visible clock; the real protocol must specify whether the clock continues (recommended: it continues while the connection is down unless the server/host applies a pause policy; decide in the C protocol and show the policy in the UI copy).
- First-move display: separately track a 20 s first-move hint timer if desired; it must not silently conflict with the 60 s clock. Prototype shows it as guidance only.
- Low-time threshold: `< 10 000 ms`; display decimal tenths only under 10 s.

### 8.3 Themes and piece sets

- Extend settings serialization (config file / persisted prefs) with `theme` (`DARK`, `LIGHT`), `board_theme` (18 IDs from §3.3 or index), `piece_set` (`PAPERCUT`, `CLASSIC`), `sound` (bool), `coordinates` (bool), `relay_address` (string `host:port`).
- Board themes are data tables (light, dark, last, coordinate colours); raylib should compute overlays with alpha blending at draw time.
- Piece assets need a consistent naming convention, e.g. `assets/pieces/<set_id>/{w,b}{K,Q,R,B,N,P}.png` at 120×120 or 128×128 (2× for 60–64 px draw size), plus optional SVG sources. Avoid regenerating textures at runtime.
- Settings changes apply instantly to the live board and persist; they are local-only and never sent to the opponent.

### 8.4 Annotations

- Client-local only; no protocol fields. Data: small array (suggest max 32 items) of `{ type: CIRCLE, sq }` or `{ type: ARROW, from, to }` in 0x88 or 0..63 square indices.
- Input: right mouse press on a square starts a gesture; release on same square toggles circle; release elsewhere adds arrow (deduplicate exact arrow). Right-drag shows live preview. Any left press on the board clears all annotations before acting. Starting a new game or moving clears them; browsing history keeps them (they stay attached to squares, not plies).
- Rendering: draw after pieces, before promotion overlay; circle radius 0.39 × square, stroke ≈ 0.08 × square; arrow line ≈ 0.135 × square, head ≈ 0.36 × square long; alpha ≈ 0.86–0.90; colour `#63b84a` (light `#3f8f2c`). Flip board via the same square→screen mapping as pieces.
- `Esc` does not clear annotations (left click does), matching Lichess-like behavior.

### 8.5 History navigation preview

- The client needs full move history and enough state to display any earlier ply: either re-simulate from the start position and move list, or keep a ring of snapshots `{board, turn, castling, ep, last_move, check_square}` per ply. Recommended: store move list + initial FEN; re-simulate on demand into a scratch position; cache the latest few snapshots.
- UI state `view_ply` is separate from live ply. Board, last-move highlights, check badge, captured pieces, material differential, and move-list highlight follow `view_ply`. Clocks and result follow the live state.
- While `view_ply < live_ply`: block selection/drag/promotion and hide game actions; show preview bar + "Return to live". Incoming events update live state and move list without moving `view_ply`; if live was displayed, follow the new live ply automatically.
- Game-over browsing must keep the result block reachable ("Final"), with preview bar above the score.

### 8.6 Full draw and rematch state machine

- Draw events: `DRAW_OFFER`, `DRAW_ACCEPT`, `DRAW_DECLINE`, `DRAW_CLAIM { basis: THREEFOLD|FIFTY }`. Host validates a claim against its authoritative position (repetition history or half-move clock ≥ 100) and emits `GAME_OVER { result: DRAW, reason: DRAW_CLAIMED, basis }`. Offers are cleared on any move or game end; the sender sees "Draw offer sent" until accept/decline/end. Cancel-offer may be omitted in V1 (prototype does not offer it).
- Rematch: `REMATCH_OFFER`, `REMATCH_ACCEPT`, `REMATCH_DECLINE`. Only valid after `GAME_OVER`. On accept both clients start a new game in the same room with colours swapped and clocks reset; host remains authoritative and its colour choice swaps deterministically. The offerer sees a disabled spinner button; the receiver sees Decline/Accept. A decline returns both to the normal result actions. "New opponent" leaves the room and opens Host-side selection.

### 8.7 Rooms, errors and disconnect

- Distinct join failure codes surfaced to the UI: `ROOM_NOT_FOUND`, `ROOM_FULL`, `ROOM_EXPIRED`, plus transport-level `RELAY_UNREACHABLE` with timeout. Room codes are six chars from an unambiguous uppercase alphanumeric alphabet (suggest `ABCDEFGHJKLMNPQRSTUVWXYZ23456789`); normalize input to uppercase. Expiry policy must be explicit (e.g., host-cancel, timeout before first join, host disconnect in waiting room); the prototype treats `GONE99` as expired and gives the host a Cancel action that returns `ROOM_CLOSED`.
- `PEER_LEFT`/disconnect: pause or continue clocks according to the agreed policy, send `presence` for the opponent dot, and expose `RECONNECT`/resume or leave. UI states in §5.9 map directly to events: connection lost (local transport error), opponent left, waiting for opponent, relay unreachable, host open-room error with retry/change relay/cancel.
- Adding relay address persistence and an explicit "host:port" validator matches the prototype; C implementation should use the same default placeholder `127.0.0.1:4747` until the real relay endpoint is configured.

### 8.8 Suggested C data shapes (illustrative)

```c
typedef enum { THEME_DARK, THEME_LIGHT } AppTheme;
typedef enum { PIECE_PAPERCUT, PIECE_CLASSIC } PieceSet;
typedef enum { CLOCK_IDLE, CLOCK_RUNNING, CLOCK_FLAGGED } ClockRun;

typedef struct {
    uint32_t base_ms, inc_ms;
    uint32_t remaining_ms[2];
    int running;        // 0 white, 1 black, -1 none
    bool flagged;
} ChessClock;

typedef enum { ANNOT_CIRCLE, ANNOT_ARROW } AnnotKind;
typedef struct { AnnotKind kind; uint8_t from, to; } BoardAnnotation;

typedef enum {
    RES_NONE, RES_WHITE_WIN, RES_BLACK_WIN, RES_DRAW
} GameResult;
typedef enum {
    REASON_NONE, REASON_CHECKMATE, REASON_RESIGNATION, REASON_TIMEOUT,
    REASON_STALEMATE, REASON_AGREEMENT, REASON_CLAIM_THREEFOLD,
    REASON_CLAIM_FIFTY, REASON_INSUFFICIENT, REASON_ABORTED
} ResultReason;

typedef struct {
    uint64_t id;
    uint8_t from, to, promotion; // promotion: 0 none, 'q'/'r'/'b'/'n'
} ChessMove;
```

**Rendering order in raylib:** stage background → top bar → left rail → board squares (theme) → state overlays → pieces → legal dots/rings/check badge/coords → annotations → promotion shade/column → right rail (material, clocks, strips, moves/result) → drag ghost → settings flyout → modal/system layer scrim/card → toast. Use 1:1 coordinates from §4; draw fonts at the pixel sizes in §3.4; compute UI hit rectangles from the same constants.

---

## 9. Keyboard, focus and accessibility notes

- Every interactive control is a native button/input or has an accessible role (`role="switch"`, `radiogroup`/`radio`). Visible `:focus-visible` ring: 2 px `--focus`, offset 2 px; board/modals offset 3 px.
- Modal layers: focus enters the dialog on open; Tab/Shift+Tab cycle within the active modal or system dialog; Escape closes modals/settings/relay-error/promotion and cancels selection, but not system dialogs that require a decision. Focus returns to the trigger (or its re-rendered equivalent) on close. While `creating`/`connecting`/reconnecting, focus rests on the card itself to prevent accidental double-activation.
- Board: fully playable with arrow keys + Enter/Space; `aria-activedescendant` tracks the cursor square; square labels include colour, piece, check and selection states. Screen-reader status announcements use `#sr-status` (`aria-live="polite"`).
- Status is never color-only: active clock uses lime rail + weight, low clock uses red + decimals, selected/checked pieces use overlays + badge, locked online takeback uses reduced color + lock dot + tooltip/toast, rematch waiting uses spinner + text, selected settings use check + border/fill + `aria-pressed`/`aria-checked`.
- Reduced motion: all animations/transitions collapse to ~0 ms; spinners stop rotating and remain as a static ring plus loading text.
- Fixed 1280×800 desktop stage; page-level scaling preserves pointer mapping. Not a mobile layout by design (the real target is a 1280×800 raylib window).

---

## 10. Deliberate deviations and known prototype limits

1. **Desktop type scale:** 12.5–13.5 px chrome and 10–12 px captions follow the supplied reference notes and Lichess desktop density instead of a 16 px web-body baseline. Clock, codes and titles carry display scale.
2. **Custom modal layer instead of native `<dialog>`:** the prototype's stage is CSS-transformed and scaled in the browser, and the external Demo state switcher must remain usable while a state is forced. The custom layer implements dialog roles, scrim, focus entry/trap/return and Escape behavior. Native dialogs would land in the top layer outside the scaled stage.
3. **Simulated relay/opponent/clocks:** described in §1. No claim is made that a relay connection, clipboard copy or Web Audio context succeeded unless the browser actually returns success; copy failure shows manual guidance, audio absence silently falls back.
4. **Prototype piece sets share geometry:** `Papercut` vs `Classic` is a finish-level difference. The raylib build must ship two genuinely distinct licensed sets (Papercut already exists in the C project; source the second).
5. **Prototype chat is not in the C protocol yet:** all chat behavior is specified as a desired addition in §8.1.
6. **Settings persistence is browser-local:** `localStorage` may be unavailable in sandboxed previews; the UI then works in memory and discloses that state in the flyout note ("when storage is available").
7. **No engine/analysis/account features:** intentionally absent; `New opponent` routes to Host-side selection, not matchmaking.
