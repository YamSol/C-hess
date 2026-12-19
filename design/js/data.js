/* C-hess prototype — content, themes and demo definitions. */
(function () {
  "use strict";

  const BOARD_THEMES = [
    { id: "brown", name: "Brown", light: "#f0d9b5", dark: "#b58863", last: "rgba(155,199,0,.42)", coordLight: "rgba(56,38,18,.72)", coordDark: "rgba(255,255,255,.86)" },
    { id: "green", name: "Green", light: "#eeeed2", dark: "#769656", last: "rgba(255,235,59,.46)", coordLight: "rgba(46,58,26,.70)", coordDark: "rgba(255,255,255,.86)" },
    { id: "blue", name: "Blue", light: "#dee3e6", dark: "#8ca2ad", last: "rgba(155,199,0,.40)", coordLight: "rgba(24,36,46,.68)", coordDark: "rgba(18,30,40,.72)" },
    { id: "purple", name: "Purple", light: "#e8e0ef", dark: "#916fb0", last: "rgba(180,210,95,.44)", coordLight: "rgba(44,26,60,.68)", coordDark: "rgba(255,255,255,.86)" },
    { id: "grey", name: "Grey", light: "#e7e7e7", dark: "#9a9a9a", last: "rgba(170,204,70,.46)", coordLight: "rgba(34,34,34,.68)", coordDark: "rgba(20,20,20,.68)" },
    { id: "paper", name: "Paper", light: "#f2efe8", dark: "#c7bfb1", last: "rgba(160,196,80,.50)", coordLight: "rgba(50,44,34,.68)", coordDark: "rgba(40,34,26,.70)" },
    { id: "wood", name: "Wood", light: "#e2c08d", dark: "#9a6838", last: "rgba(170,205,80,.46)", coordLight: "rgba(58,36,14,.72)", coordDark: "rgba(255,246,228,.88)" },
    { id: "olive", name: "Olive", light: "#e8e5c8", dark: "#85874e", last: "rgba(200,220,95,.45)", coordLight: "rgba(46,44,18,.70)", coordDark: "rgba(255,255,235,.86)" },
    { id: "rose", name: "Rose", light: "#f1dfe4", dark: "#b37b8e", last: "rgba(190,215,95,.46)", coordLight: "rgba(70,34,46,.68)", coordDark: "rgba(255,255,255,.86)" },
    { id: "slate", name: "Slate", light: "#dfe4ea", dark: "#68788b", last: "rgba(155,199,0,.42)", coordLight: "rgba(28,38,50,.68)", coordDark: "rgba(255,255,255,.88)" },
    { id: "sand", name: "Sand", light: "#f3e3c3", dark: "#bd9460", last: "rgba(140,184,75,.46)", coordLight: "rgba(62,42,18,.72)", coordDark: "rgba(255,250,236,.88)" },
    { id: "night", name: "Night", light: "#aeb7c4", dark: "#4f5d6e", last: "rgba(155,199,0,.42)", coordLight: "rgba(22,28,36,.72)", coordDark: "rgba(240,244,250,.88)" },
    { id: "aqua", name: "Aqua", light: "#d9ecec", dark: "#6f9fa3", last: "rgba(170,205,80,.46)", coordLight: "rgba(18,42,46,.70)", coordDark: "rgba(12,34,38,.74)" },
    { id: "coral", name: "Coral", light: "#f4e1dc", dark: "#c47a6b", last: "rgba(180,210,85,.46)", coordLight: "rgba(66,30,24,.70)", coordDark: "rgba(255,250,246,.90)" },
    { id: "ink", name: "Ink", light: "#cfd3d8", dark: "#555b63", last: "rgba(155,199,0,.42)", coordLight: "rgba(24,26,30,.72)", coordDark: "rgba(255,255,255,.86)" },
    { id: "moss", name: "Moss", light: "#e3ead5", dark: "#7a9163", last: "rgba(180,205,90,.46)", coordLight: "rgba(34,46,24,.70)", coordDark: "rgba(255,255,240,.86)" },
    { id: "lavender", name: "Lavender", light: "#e8e2f2", dark: "#8780ae", last: "rgba(190,210,95,.46)", coordLight: "rgba(38,30,64,.68)", coordDark: "rgba(255,255,255,.86)" },
    { id: "wine", name: "Wine", light: "#efdcdc", dark: "#98595d", last: "rgba(195,210,95,.46)", coordLight: "rgba(58,22,26,.70)", coordDark: "rgba(255,240,240,.88)" }
  ];

  const PIECE_SETS = [
    { id: "papercut", name: "Papercut", note: "Outlined ivory · solid black" },
    { id: "classic", name: "Classic", note: "Solid ivory · solid black" }
  ];

  const PIECE_STYLES = {
    papercut: {
      light: { fill: "#f7f2e8", stroke: "#171614", sw: 2.8, detail: "#171614" },
      dark: { fill: "#151412", stroke: "#151412", sw: 2.4, detail: "rgba(247,242,232,.86)" }
    },
    classic: {
      light: { fill: "#fffaf0", stroke: "#7a6a56", sw: 1.25, detail: "#7a6a56" },
      dark: { fill: "#24221f", stroke: "#0e0d0c", sw: 1.25, detail: "rgba(255,250,240,.55)" }
    }
  };

  const QUICK_CHAT = [
    { id: "gg", label: "GG", text: "Good game!" },
    { id: "wp", label: "WP", text: "Well played!" },
    { id: "ty", label: "TY", text: "Thank you!" },
    { id: "gtg", label: "GTG", text: "Good game, gotta go!" },
    { id: "bye", label: "BYE", text: "Bye!" }
  ];

  const SAMPLE_PGN = {
    title: "Opera Game",
    white: "Paul Morphy",
    black: "Duke Karl & Count Isouard",
    event: "Paris Opera House, 1858",
    result: "1-0",
    moves: [
      "e4", "e5", "Nf3", "d6", "d4", "Bg4", "dxe5", "Bxf3", "Qxf3", "dxe5",
      "Bc4", "Nf6", "Qb3", "Qe7", "Nc3", "c6", "Bg5", "b5", "Nxb5", "cxb5",
      "Bxb5+", "Nbd7", "O-O-O", "Rd8", "Rxd7", "Rxd7", "Rd1", "Qe6",
      "Bxd7+", "Nxd7", "Qb8+", "Nxb8", "Rd8#"
    ]
  };

  const CLAIM_SEQUENCE = ["Nf3", "Nf6", "Ng1", "Ng8", "Nf3", "Nf6", "Ng1", "Ng8"];

  const PROMOTION_FEN = "1r5k/P4ppp/8/8/8/8/6PP/1R4K1 w - - 0 42";
  const ROOM_CODE = "K7M2QX";
  const RELAY_DEFAULT = "127.0.0.1:4747";
  const DEMO_CODE = "K7M2QX";

  const DEMO_STATES = [
    {
      group: "Play & tables",
      items: [
        { id: "play", label: "Play hub" },
        { id: "host-side", label: "Host · choose side" },
        { id: "host-waiting", label: "Host · room code and waiting" },
        { id: "host-error", label: "Host · relay error" },
        { id: "join-code", label: "Join · enter code" },
        { id: "join-connecting", label: "Join · connecting" },
        { id: "join-notfound", label: "Join · room not found" },
        { id: "join-full", label: "Join · room full" },
        { id: "join-expired", label: "Join · room expired" },
        { id: "local-fresh", label: "Local table · new game" },
        { id: "local-active", label: "Local table · takeback available" }
      ]
    },
    {
      group: "Game",
      items: [
        { id: "game-start", label: "Start of game · first-move hint" },
        { id: "game-active", label: "Active game · midgame" },
        { id: "game-selected", label: "Selected piece · legal moves" },
        { id: "game-pending", label: "Move pending · waiting for opponent" },
        { id: "game-low", label: "Low clock · under 10 seconds" },
        { id: "game-check", label: "Check · 11.Bxb5+" },
        { id: "game-promotion", label: "Promotion overlay" },
        { id: "game-annotations", label: "Annotations · arrows and circles" },
        { id: "game-draw-sent", label: "Draw offer sent · waiting" },
        { id: "game-draw-received", label: "Opponent offers a draw" },
        { id: "game-claim", label: "Claim draw available" },
        { id: "game-chat", label: "Chat active · quick messages" }
      ]
    },
    {
      group: "Settings flyout",
      items: [
        { id: "settings-home", label: "Settings · overview" },
        { id: "settings-board", label: "Settings · board presets" },
        { id: "settings-pieces", label: "Settings · piece sets" },
        { id: "settings-theme", label: "Settings · theme" }
      ]
    },
    {
      group: "Game over",
      items: [
        { id: "over-mate", label: "Checkmate · 1–0 win" },
        { id: "over-resign", label: "Resignation · 0–1 loss" },
        { id: "over-timeout", label: "Timeout · 0–1 loss" },
        { id: "over-draw", label: "Draw agreed · ½–½" },
        { id: "over-rematch-wait", label: "Rematch offered · waiting" },
        { id: "over-rematch-in", label: "Opponent offers a rematch" }
      ]
    },
    {
      group: "Connection & relay",
      items: [
        { id: "sys-disconnect", label: "Connection lost" },
        { id: "sys-opponent-left", label: "Opponent left the table" },
        { id: "sys-relay-error", label: "Relay unreachable" }
      ]
    }
  ];

  const DEMO_ORDER = DEMO_STATES.reduce((all, group) => all.concat(group.items.map((i) => i.id)), []);

  const OPENING_BOOK = {
    blackReplies: {
      e2e4: ["e7e5", "c7c5", "e7e6", "c7c6", "d7d6"],
      d2d4: ["g8f6", "d7d5", "e7e6", "d7d6"],
      g1f3: ["g8f6", "d7d5", "c7c5"],
      c2c4: ["e7e5", "g8f6", "c7c5", "e7e6"],
      b1c3: ["d7d5", "g8f6", "e7e5"],
      g2g3: ["d7d5", "g8f6", "e7e5"]
    },
    whiteOpenings: ["e2e4", "d2d4", "g1f3", "c2c4"],
    blackGeneral: ["e7e5", "c7c5", "g8f6", "e7e6", "d7d5", "d7d6", "b8c6"],
    whiteGeneral: ["e2e4", "d2d4", "g1f3", "c2c4", "b1c3", "g2g3"]
  };

  window.CHESS_DATA = {
    BOARD_THEMES,
    PIECE_SETS,
    PIECE_STYLES,
    QUICK_CHAT,
    SAMPLE_PGN,
    CLAIM_SEQUENCE,
    PROMOTION_FEN,
    ROOM_CODE,
    RELAY_DEFAULT,
    DEMO_CODE,
    DEMO_STATES,
    DEMO_ORDER,
    OPENING_BOOK
  };
})();
