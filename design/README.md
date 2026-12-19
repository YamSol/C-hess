# C-hess design prototype

This folder contains the **interactive design prototype** for the Lichess-style redesign of the C-hess desktop client. It was produced in **OpenDesign** from a frame-by-frame review of a Lichess reference recording, then simplified into a quiet desktop tool and checked in as a design target and engineering handoff.

> **This is not the shipping client.** The game is written in C11 with raylib under `src/`. This HTML/CSS/JS prototype exists so the visual system, layout, states, and interactions can be reviewed and then ported 1:1. Its opponent, clocks, relay, and chat are simulated; see [What is real vs. simulated](#what-is-real-vs-simulated).

![Design prototype — active game table](screenshots/game.png)

## Run it

No build step is required. From this folder:

```sh
python -m http.server 8080
# open http://localhost:8080/
```

Any static file server works. The stage is a fixed **1280×800** desktop layout that scales to fit the browser window; the **Demo state** bar sits above it and is not part of the product frame.

## What is in the prototype

- **Play hub:** a single centered column — `Play`, three action rows only (**Local table**, **Host a game**, **Join with code**), and one small relay line with inline edit. No hero, cards, descriptions, chips, or nav links.
- **Host flow:** compact 400 px dialog to choose White/Black → room dialog with the code, `Copy`, `Waiting for opponent…`, `Cancel`; distinct relay-error state.
- **Join flow:** `Join a game` dialog with six code boxes, paste/backspace/arrow support, connecting, and short inline errors (`Room not found.`, `Room is full.`, `Room has expired.`). Demo codes: `K7M2QX` joins successfully; `FULL42` and `GONE99` trigger errors.
- **Game table:** 560×560 board + 312 px right rail, centered as a two-column composition under a slim top bar (brand, room code, chat, gear). Click and drag moves, promotion column, selected/last-move/check states, legal dots and capture rings, right-click green arrows and circles, history browsing with preview/Return to live, local takeback, clocks with low-time state, move list, draw offer/claim flows, resign confirm, rematch with color swap.
- **Game over:** score + short reason + **Rematch** / **Leave**; incoming and outgoing rematch-waiting states.
- **Chat:** 300×360 overlay popover opened from the top-bar chat icon, with quick buttons (`GG`, `WP`, `TY`, `GTG`, `BYE`) and a compact input. Hidden in local games and not part of the layout.
- **Settings flyout:** single 320 px panel — Dark/Light theme, 18 board presets in a compact grid, Papercut/Classic finishes, Sound and Coordinates toggles. Changes apply immediately.
- **System states:** connection lost, opponent left the table, relay unreachable, each as a short title + one line + two actions.
- **Defaults:** coordinates off, no example annotations outside the annotations demo state, no captured-piece/material rows, no left rail.

Open the **Demo state** dropdown to jump directly to any of the 36 states used for review. All states are also reachable through the UI.

## What is real vs. simulated

| Real in the prototype | Simulated / limited |
|---|---|
| Chess rules engine (`js/engine.js`): legal movegen, castling, en passant, promotion, SAN, check/mate/stalemate, repetition, fifty-move rule, FEN, snapshots | Opponent moves (scripted from an opening book / Opera Game, not a remote peer) |
| Board interaction, annotations, promotion, history preview | Clocks (run in the browser; no host authority) |
| Draw/rematch/resign state machine in the UI | Relay connection, join success/failure, disconnect events |
| Theme/board/piece/sound/coordinates changes and UI state transitions | “Rematch” restarts a scripted game with swapped colors |
| Settings persistence via `localStorage` (`chess.settings.v2`) when available | Chat is local-only; no chat message exists in the C protocol yet |

The prototype uses **Papercut** and **Classic** as two finish-level variants of the same vector piece geometry. The shipped C client keeps Papercut and implements Classic with the distinct, Apache-2.0 **Chessnut** set by Alexis Luengas; it also adds a **Random** host-side option (White/Random/Black) requested after the prototype review.

Default relay in the prototype is `127.0.0.1:4747` (placeholder). The C client defaults to `127.0.0.1:7777` and reads `CHESS_RELAY`; hosting on a loopback relay starts an embedded relay inside the client executable.

## Files

| File | Purpose |
|---|---|
| `index.html` | Stage shell, top bar, SVG symbol library (icons + piece geometry), demo bar |
| `styles.css` | Design tokens (dark/light), top bar, centered hub, buttons, modals, settings panel, system dialogs, toasts |
| `game.css` | Two-column game grid, board, right rail, clocks, move panel, result block, chat popover, annotations, promotion |
| `js/engine.js` | Browser rules engine used to generate real positions and SAN |
| `js/data.js` | 18 board themes, piece finishes, quick-chat labels, Opera Game, claim sequence, demo states, opening book |
| `js/app.js` | State handling, rendering, board input (drag/click/keyboard), annotations, clocks, chat, settings, demo loading |
| `assets/fonts/` | Self-hosted IBM Plex Sans + IBM Plex Mono (400/500/600, Latin WOFF2) with OFL license texts |
| `DESIGN_SPEC.md` | Handoff: tokens, 1280×800 coordinates, component sizes, interactions, state model, required C backend additions |
| `screenshots/` | Clean 1280×800 stage captures for README/docs review |

The prototype loads no CDN, framework, or remote asset. All code and fonts are local.

## Screenshots

| | |
|---|---|
| ![Play hub](screenshots/home.png) | ![Active game table](screenshots/game.png) |
| Play hub | Active game table |
| ![Board annotations](screenshots/annotations.png) | ![Chat popover](screenshots/chat.png) |
| Right-click arrows and circles | Chat popover + quick messages |
| ![Board settings](screenshots/settings-board.png) | ![Game over](screenshots/game-over.png) |
| Settings → Board presets | Game-over result panel |

## Handoff for the C/raylib port

- Start with [DESIGN_SPEC.md](DESIGN_SPEC.md) for exact coordinates, tokens, state machines, and the list of backend additions.
- [../docs/design.md](../docs/design.md) explains the design rationale, the simplification pass, what is adopted from Lichess, the feature-gap table, and the port plan.
- [../docs/architecture.md](../docs/architecture.md) documents the C modules that the port plugs into (`src/app.c`, `src/ui/`, `online`, `relay`, `chess`, `protocol`).
- After each port milestone, update the screenshots above and replace the provisional raylib visuals documented in [../docs/design.md](../docs/design.md).

## Attribution and licenses

- UX and layout patterns are modeled on [Lichess.org](https://lichess.org) and [Chessground](https://github.com/lichess-org/chessground). No Lichess code, logo, wordmark, or asset is included. “C-hess” and its mark are original to this project.
- **IBM Plex Sans / IBM Plex Mono:** Copyright IBM Corp., SIL Open Font License 1.1 (`assets/fonts/OFL-IBMPlexSans.txt`, `OFL-IBMPlexMono.txt`); WOFF2 subsets from Fontsource.
- The gear icon path follows Google Material Icons “settings” (Apache 2.0); all other prototype glyphs are original.
- Prototype generated with OpenDesign; files checked in as the reference artifact for the raylib port.
