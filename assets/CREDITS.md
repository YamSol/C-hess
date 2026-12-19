# Asset credits

All third-party assets are checked in with their license texts.

## Fonts

- **DM Serif Display** (Regular, Italic) — Copyright 2014-2018 Adobe, 2019 Google LLC.
  SIL Open Font License 1.1. Source: https://github.com/google/fonts/tree/main/ofl/dmserifdisplay
  Legacy retirement shell only; removed once the redesign port drops it.
- **IBM Plex Mono** (Regular, Medium, SemiBold) — Copyright 2017 IBM Corp.
  SIL Open Font License 1.1. Source: https://github.com/IBM/plex
- **IBM Plex Sans** (Regular, Medium, SemiBold) — Copyright 2017 IBM Corp.
  SIL Open Font License 1.1. Source: https://github.com/IBM/plex

License texts: `assets/fonts/OFL-DMSerifDisplay.txt`, `assets/fonts/OFL-IBMPlexMono.txt`,
`assets/fonts/OFL-IBMPlexSans.txt`.

## Pieces

- **Papercut** chess set — Nikolay Anzarov (https://nikoichu.itch.io/), CC BY 4.0.
  Source: https://github.com/lichess-org/lila/tree/master/public/piece/papercut
  The twelve SVGs were rasterized at 256x256 into `assets/pieces/{w,b}{K,Q,R,B,N,P}.png`.
  License: https://creativecommons.org/licenses/by/4.0/
- **Chessnut** chess set (“Classic” in the client) — Alexis Luengas, Apache License 2.0.
  Source: https://github.com/lichess-org/lila/tree/master/public/piece/chessnut
  Upstream project: https://github.com/LexLuengas/chessnut-pieces
  The twelve SVGs were rasterized at 256x256 into `assets/pieces/classic/{w,b}{K,Q,R,B,N,P}.png`.
  License text: `assets/pieces/classic/LICENSE-Apache-2.0.txt`.

## Design prototype

- **IBM Plex Sans** and **IBM Plex Mono** (Latin WOFF2 subsets, weights 400/500/600) —
  Copyright 2017 IBM Corp., SIL Open Font License 1.1. Used only by the interactive
  prototype under `design/` (not compiled into the C client). Source packages:
  Fontsource; license texts: `design/assets/fonts/OFL-IBMPlexSans.txt`,
  `design/assets/fonts/OFL-IBMPlexMono.txt`.
