/* C-hess prototype — application state, rendering and interaction. */
(function () {
  "use strict";

  const DATA = window.CHESS_DATA;
  const ChessGame = window.ChessGame;
  const QUICK_CHAT = DATA.QUICK_CHAT;
  const BOARD_THEMES = DATA.BOARD_THEMES;
  const PIECE_SETS = DATA.PIECE_SETS;
  const THEME_BY_ID = {};
  BOARD_THEMES.forEach((t) => { THEME_BY_ID[t.id] = t; });
  const FILES = "abcdefgh";
  const SETTINGS_KEY = "chess.settings.v1";
  const PIECE_NAMES = { p: "pawn", n: "knight", b: "bishop", r: "rook", q: "queen", k: "king" };
  const PIECE_VALUES = { p: 1, n: 3, b: 3, r: 5, q: 9 };
  const START_COUNTS = { w: { p: 8, n: 2, b: 2, r: 2, q: 1 }, b: { p: 8, n: 2, b: 2, r: 2, q: 1 } };

  let G = null;
  let drag = null;
  let annotDrag = null;
  let audioCtx = null;
  let toastSeq = 0;
  let lastTick = performance.now();
  let lastModalFocus = null;
  let lastModalTrigger = null;
  let pendingFocusKey = null;
  let pendingModalFocus = null;
  const timers = { opponent: null, rematch: null, draw: null, reply: null, host: null, join: null, system: null, copy: null, toast: null };

  const S = {
    screen: "home",
    demo: "play",
    theme: "dark",
    boardTheme: "brown",
    pieceSet: "papercut",
    sound: true,
    coordinates: true,
    relayAddress: DATA.RELAY_DEFAULT,
    relayOnline: true,
    settingsOpen: false,
    settingsPage: "home",
    showAllBoards: false,
    modal: null,
    confirm: null,
    host: { step: "side", side: "white", code: DATA.ROOM_CODE, copied: false },
    join: { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" },
    relayDraft: "",
    relayError: "",
    system: null,
    chatDraft: "",
    _scale: 1
  };

  /* ---------- Small helpers ---------- */
  function $(sel, root) { return (root || document).querySelector(sel); }
  function $$(sel, root) { return Array.prototype.slice.call((root || document).querySelectorAll(sel)); }
  function esc(value) {
    return String(value).replace(/[&<>"']/g, (ch) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[ch]));
  }
  function other(color) { return color === "w" ? "b" : "w"; }
  function sideName(color) { return color === "w" ? "White" : "Black"; }
  function sqName(sq) { return FILES[sq & 7] + String(8 - (sq >> 3)); }
  function sqIndex(name) { return (8 - Number(name[1])) * 8 + FILES.indexOf(name[0]); }
  function pad2(n) { return String(n).padStart(2, "0"); }
  function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)); }

  function icon(name, size, extraClass) {
    const px = size || 18;
    return '<svg class="od-icon' + (extraClass ? " " + extraClass : "") + '" style="--od-icon-size:' + px + 'px" viewBox="0 0 24 24" aria-hidden="true" focusable="false"><use href="#i-' + name + '"></use></svg>';
  }

  function pieceSvg(code, extraClass, setId, capture) {
    const set = setId || S.pieceSet;
    const color = code[0] === "w" ? "light" : "dark";
    const st = DATA.PIECE_STYLES[set][color];
    const style = capture
      ? "--fill:var(--capture-fill);--stroke:var(--capture-stroke);--sw:1.15;--detail:var(--capture-detail)"
      : "--fill:" + st.fill + ";--stroke:" + st.stroke + ";--sw:" + st.sw + ";--detail:" + st.detail;
    const kindClass = capture ? "piece-capture" : "piece-" + color;
    return '<svg class="piece ' + kindClass + (extraClass ? " " + extraClass : "") + '" style="' + style + '" viewBox="0 0 64 64" aria-hidden="true" focusable="false"><use href="#p-' + code[1] + '"></use></svg>';
  }

  function setSr(text) {
    const el = $("#sr-status");
    if (el) el.textContent = text;
  }

  function showToast(text) {
    const root = $("#toast-root");
    if (!root) return;
    const seq = ++toastSeq;
    root.innerHTML = '<div class="toast">' + esc(text) + "</div>";
    if (timers.toast) { clearTimeout(timers.toast); timers.toast = null; }
    timers.toast = setTimeout(() => {
      timers.toast = null;
      if (seq === toastSeq && root) root.innerHTML = "";
    }, 2900);
  }

  function syncDemoTag(id) {
    if (DATA.DEMO_ORDER.indexOf(id) < 0) return;
    S.demo = id;
    const sel = $("#demo-select");
    if (sel && sel.value !== id) sel.value = id;
  }

  function clearTimer(name) {
    if (timers[name]) { clearTimeout(timers[name]); timers[name] = null; }
  }
  function clearAllTimers() {
    Object.keys(timers).forEach((key) => { if (timers[key]) { clearTimeout(timers[key]); timers[key] = null; } });
  }
  function clearGameTimers() {
    ["opponent", "rematch", "draw", "reply"].forEach(clearTimer);
  }

  /* ---------- Sound (small Web Audio clicks, no external files) ---------- */
  function playSound(kind) {
    if (!S.sound) return;
    try {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (!AC) return;
      if (!audioCtx) audioCtx = new AC();
      if (audioCtx.state === "suspended") audioCtx.resume().catch(() => {});
      const now = audioCtx.currentTime;
      const tone = (freq, start, dur, type, vol, slideTo) => {
        const osc = audioCtx.createOscillator();
        const gain = audioCtx.createGain();
        osc.type = type || "sine";
        osc.frequency.setValueAtTime(freq, now + start);
        if (slideTo) osc.frequency.exponentialRampToValueAtTime(slideTo, now + start + dur);
        gain.gain.setValueAtTime(0.0001, now + start);
        gain.gain.exponentialRampToValueAtTime(vol, now + start + 0.008);
        gain.gain.exponentialRampToValueAtTime(0.0001, now + start + dur);
        osc.connect(gain);
        gain.connect(audioCtx.destination);
        osc.start(now + start);
        osc.stop(now + start + dur + 0.02);
      };
      if (kind === "move") tone(430, 0, 0.07, "triangle", 0.045, 300);
      else if (kind === "capture") { tone(250, 0, 0.08, "triangle", 0.055, 170); tone(150, 0.025, 0.09, "sine", 0.04); }
      else if (kind === "check") { tone(660, 0, 0.07, "triangle", 0.045); tone(880, 0.08, 0.1, "triangle", 0.045); }
      else if (kind === "end") { tone(392, 0, 0.13, "triangle", 0.045); tone(494, 0.1, 0.14, "triangle", 0.04); tone(659, 0.21, 0.24, "triangle", 0.04); }
      else if (kind === "notify") tone(720, 0, 0.08, "sine", 0.035);
    } catch (err) { /* Audio is optional. */ }
  }

  async function copyText(text) {
    try {
      if (navigator.clipboard && window.isSecureContext) {
        await navigator.clipboard.writeText(text);
        return true;
      }
    } catch (err) { /* fall through to legacy copy */ }
    try {
      const ta = document.createElement("textarea");
      ta.value = text;
      ta.setAttribute("readonly", "");
      ta.style.position = "fixed";
      ta.style.opacity = "0";
      document.body.appendChild(ta);
      ta.select();
      const ok = document.execCommand("copy");
      document.body.removeChild(ta);
      return ok;
    } catch (err) { return false; }
  }

  /* ---------- Settings persistence ---------- */
  function loadSettings() {
    try {
      const raw = localStorage.getItem(SETTINGS_KEY);
      if (!raw) return;
      const o = JSON.parse(raw);
      if (o.theme === "light" || o.theme === "dark") S.theme = o.theme;
      if (o.boardTheme && THEME_BY_ID[o.boardTheme]) S.boardTheme = o.boardTheme;
      if (o.pieceSet && PIECE_SETS.some((p) => p.id === o.pieceSet)) S.pieceSet = o.pieceSet;
      if (typeof o.sound === "boolean") S.sound = o.sound;
      if (typeof o.coordinates === "boolean") S.coordinates = o.coordinates;
      if (typeof o.relayAddress === "string" && o.relayAddress.trim()) S.relayAddress = o.relayAddress.trim();
    } catch (err) { /* storage unavailable: in-memory defaults apply */ }
  }
  function saveSettings() {
    try {
      localStorage.setItem(SETTINGS_KEY, JSON.stringify({
        theme: S.theme, boardTheme: S.boardTheme, pieceSet: S.pieceSet,
        sound: S.sound, coordinates: S.coordinates, relayAddress: S.relayAddress
      }));
    } catch (err) { /* in-memory only */ }
  }

  /* ---------- Top bar ---------- */
  function renderTopbar() {
    const playActive = S.screen === "home" || (S.screen === "game" && G && G.mode === "online");
    const localActive = S.screen === "game" && G && G.mode === "local";
    $$(".topnav-link").forEach((btn) => {
      const active = btn.dataset.nav === "play" ? !!playActive : !!localActive;
      btn.classList.toggle("is-active", active);
      if (active) btn.setAttribute("aria-current", "page"); else btn.removeAttribute("aria-current");
    });
    const chip = $("#relay-chip");
    chip.classList.toggle("offline", !S.relayOnline);
    $("#relay-chip-text").textContent = S.relayOnline ? "Relay online" : "Relay offline";
    chip.setAttribute("aria-label", "Relay " + (S.relayOnline ? "online" : "offline") + " at " + S.relayAddress + ". Change relay address.");
    const sb = $("#sound-btn");
    sb.innerHTML = icon(S.sound ? "sound-on" : "sound-off", 19);
    sb.setAttribute("aria-pressed", String(S.sound));
    sb.setAttribute("aria-label", S.sound ? "Sound on" : "Sound off");
    sb.title = S.sound ? "Sound on" : "Sound off";
    const gb = $("#settings-btn");
    gb.innerHTML = icon("gear", 19);
    gb.setAttribute("aria-expanded", String(S.settingsOpen));
    gb.classList.toggle("is-active", S.settingsOpen);
    gb.title = "Settings";
  }

  /* ---------- Play hub ---------- */
  function modeButton(action, iconName, title, sub) {
    return '<button type="button" class="mode-btn" data-action="' + action + '">' +
      '<span class="mode-icon">' + icon(iconName, 21) + "</span>" +
      '<span class="mode-text"><span class="mode-title">' + title + '</span><span class="mode-sub">' + sub + "</span></span>" +
      '<span class="mode-chevron">' + icon("chevron-right", 17) + "</span></button>";
  }

  function renderHome() {
    const el = $("#screen-home");
    const online = S.relayOnline;
    el.innerHTML =
      '<div class="home-grid">' +
        '<aside class="home-left" aria-label="Relay and table information">' +
          '<section class="card relay-card" aria-label="Relay">' +
            '<div class="relay-head"><span class="relay-title">Relay</span>' +
              '<span class="status-chip' + (online ? "" : " offline") + '"><span class="dot" aria-hidden="true"></span>' + (online ? "Online" : "Offline") + "</span></div>" +
            '<div class="relay-address"><code title="' + esc(S.relayAddress) + '">' + esc(S.relayAddress) + "</code>" +
              '<button type="button" class="relay-copy" data-action="relay-copy" aria-label="Copy relay address" title="Copy relay address">' + icon("copy", 15) + "</button></div>" +
            (online
              ? '<p class="relay-desc">Both players connect here. It pairs them; it does not run the game.</p>'
              : '<p class="relay-offline-copy">C-hess can\'t reach the relay. Check that it is running, or change the address.</p>') +
            '<button type="button" class="btn btn-secondary" data-action="open-relay">' + icon("edit", 15) + "Change address</button>" +
          "</section>" +
          '<section class="card how-card" aria-label="How a table works">' +
            '<h2 class="how-title">How a table works</h2>' +
            '<ol class="how-steps">' +
              '<li><span class="step-num">1</span><div class="step-copy"><strong>Open a room</strong><span>Choose a side. The relay returns a private six-character code.</span></div></li>' +
              '<li><span class="step-num">2</span><div class="step-copy"><strong>Share the code</strong><span>Your opponent enters it from Play → Join with code.</span></div></li>' +
              '<li><span class="step-num">3</span><div class="step-copy"><strong>The relay pairs you</strong><span>Moves pass through the relay. The host\'s game is authoritative.</span></div></li>' +
            "</ol>" +
          "</section>" +
          '<section class="card scope-card" aria-label="C-hess V1 scope">' +
            '<p class="scope-label">C-hess V1</p>' +
            '<div class="scope-tags"><span class="scope-tag">No accounts</span><span class="scope-tag">No ratings</span><span class="scope-tag">No engine</span><span class="scope-tag">No lobby list</span></div>' +
          "</section>" +
        "</aside>" +
        '<section class="home-hero" aria-labelledby="home-title">' +
          '<p class="hero-overline">Play</p>' +
          '<h1 class="hero-title" id="home-title">Choose your table.</h1>' +
          '<p class="hero-copy">Real chess with a friend — across the desk or through a private room code. No account, no matchmaking pool, no waiting room.</p>' +
          '<svg class="hero-watermark" viewBox="0 0 32 32" aria-hidden="true" focusable="false">' +
            '<rect x="2" y="2" width="28" height="28" rx="7" fill="currentColor"/>' +
            '<path d="M21.2 10.7a7.7 7.7 0 1 0 0 10.6" fill="none" stroke="var(--panel)" stroke-width="3.3" stroke-linecap="round"/>' +
            '<path d="M21.6 14.2 24.8 16l-3.2 1.8z" fill="var(--panel)"/>' +
          "</svg>" +
          '<div class="hero-facts"><span class="hero-fact">Local hot-seat</span><span class="hero-fact">Private room codes</span><span class="hero-fact">Host-authoritative games</span></div>' +
        "</section>" +
        '<aside class="home-right" aria-label="Start a table">' +
          '<div class="mode-stack">' +
            modeButton("home-local", "local-users", "Local table", "Two players, one keyboard or mouse") +
            modeButton("home-host", "key", "Host a game", "Create a private room and share a code") +
            modeButton("home-join", "enter", "Join with code", "Enter the 6-character room code") +
          "</div>" +
          '<p class="home-note"><strong>Private by default.</strong> No matchmaking pool and no accounts. The host\'s game is authoritative; the relay only pairs both clients.</p>' +
          '<p class="home-note">Takeback is for local tables. Draws, resignations and rematches work online.</p>' +
        "</aside>" +
      "</div>";
  }

  /* ---------- Settings flyout ---------- */
  function miniSwatch(theme) {
    return '<span class="mini-swatch" aria-hidden="true"><span style="background:' + theme.light + '"></span><span style="background:' + theme.dark + '"></span><span style="background:' + theme.dark + '"></span><span style="background:' + theme.light + '"></span></span>';
  }
  function flyoutHead(title, hasBack) {
    return '<div class="flyout-head' + (hasBack ? "" : " no-back") + '">' +
      (hasBack ? '<button type="button" class="flyout-back" data-action="settings-back" aria-label="Back to settings" data-focus-key="flyout:back">' + icon("chevron-left", 20) + "</button>" : "") +
      '<h2 class="flyout-title">' + esc(title) + "</h2>" +
      '<button type="button" class="flyout-close" data-action="close-settings" aria-label="Close settings">' + icon("close", 18) + "</button></div>";
  }

  function settingsHomeHtml() {
    const theme = THEME_BY_ID[S.boardTheme] || BOARD_THEMES[0];
    const set = PIECE_SETS.find((p) => p.id === S.pieceSet) || PIECE_SETS[0];
    return flyoutHead("Settings", false) +
      '<div class="flyout-scroll">' +
        '<div class="set-list">' +
          '<button type="button" class="set-row" data-action="settings-page" data-page="board" data-focus-key="settings:row:board">' +
            '<span class="set-row-icon">' + miniSwatch(theme) + '</span>' +
            '<span class="set-row-text"><span class="set-row-title">Board</span><span class="set-row-sub">Board theme and coordinates</span></span>' +
            '<span class="set-row-meta">' + esc(theme.name) + '</span><span class="set-chevron">' + icon("chevron-right", 17) + "</span></button>" +
          '<button type="button" class="set-row" data-action="settings-page" data-page="pieces" data-focus-key="settings:row:pieces">' +
            '<span class="set-row-icon"><span class="mini-pieces">' + pieceSvg("wk") + '</span></span>' +
            '<span class="set-row-text"><span class="set-row-title">Piece set</span><span class="set-row-sub">Piece artwork on the board</span></span>' +
            '<span class="set-row-meta">' + esc(set.name) + '</span><span class="set-chevron">' + icon("chevron-right", 17) + "</span></button>" +
          '<button type="button" class="set-row" data-action="settings-page" data-page="theme" data-focus-key="settings:row:theme">' +
            '<span class="set-row-icon">' + icon(S.theme === "light" ? "sun" : "moon", 17) + '</span>' +
            '<span class="set-row-text"><span class="set-row-title">Theme</span><span class="set-row-sub">Interface around the board</span></span>' +
            '<span class="set-row-meta">' + (S.theme === "light" ? "Light" : "Dark") + '</span><span class="set-chevron">' + icon("chevron-right", 17) + "</span></button>" +
        "</div>" +
        '<div class="flyout-divider"></div>' +
        '<div class="set-list">' +
          '<button type="button" class="set-toggle" data-action="toggle-sound" role="switch" aria-checked="' + S.sound + '" data-focus-key="settings:toggle:sound">' +
            '<span class="set-toggle-text"><span class="set-row-title">Sound</span><span class="set-row-sub">Move and capture clicks</span></span>' +
            '<span class="switch" aria-checked="' + S.sound + '" aria-hidden="true" style="pointer-events:none"></span></button>' +
          '<button type="button" class="set-toggle" data-action="toggle-coords" role="switch" aria-checked="' + S.coordinates + '" data-focus-key="settings:toggle:coordinates">' +
            '<span class="set-toggle-text"><span class="set-row-title">Coordinates</span><span class="set-row-sub">Files and ranks on the board edge</span></span>' +
            '<span class="switch" aria-checked="' + S.coordinates + '" aria-hidden="true" style="pointer-events:none"></span></button>' +
        "</div>" +
        '<div class="flyout-section"><p class="flyout-note">Changes apply instantly and are remembered on this computer when storage is available.</p></div>' +
      "</div>";
  }

  function settingsBoardHtml() {
    const list = S.showAllBoards ? BOARD_THEMES : BOARD_THEMES.slice(0, 12);
    const grid = list.map((t) => {
      const sel = t.id === S.boardTheme;
      return '<button type="button" class="board-opt' + (sel ? " selected" : "") + '" data-action="set-board" data-theme-id="' + t.id + '" data-focus-key="board:' + t.id + '" aria-pressed="' + sel + '" aria-label="' + esc(t.name) + ' board theme' + (sel ? ", selected" : "") + '">' +
        '<span class="board-swatch" aria-hidden="true">' +
          '<span style="background:' + t.light + '"></span><span style="background:' + t.dark + '"></span>' +
          '<span style="background:' + t.dark + '"></span><span style="background:' + t.light + ';position:relative"><span style="position:absolute;inset:0;background:' + t.last + '"></span></span>' +
          (sel ? '<span class="board-check">' + icon("check", 12) + "</span>" : "") +
        "</span>" +
        '<span class="board-name">' + esc(t.name) + "</span></button>";
    }).join("");
    return flyoutHead("Board", true) +
      '<div class="flyout-scroll"><div class="flyout-section">' +
        '<p class="flyout-intro">Choose a board theme. It applies to the board immediately.</p>' +
        '<div class="board-grid">' + grid + "</div>" +
        '<button type="button" class="board-expand" data-action="toggle-more-boards" data-focus-key="board:more" aria-expanded="' + S.showAllBoards + '">' + (S.showAllBoards ? "Show fewer" : "Show more") + icon(S.showAllBoards ? "chevron-up" : "chevron-down", 15) + "</button>" +
        '<div class="board-page-toggles">' +
          '<button type="button" class="set-toggle" data-action="toggle-coords" role="switch" aria-checked="' + S.coordinates + '" data-focus-key="settings:toggle:coordinates">' +
            '<span class="set-toggle-text"><span class="set-row-title">Coordinates</span><span class="set-row-sub">Files and ranks on the board edge</span></span>' +
            '<span class="switch" aria-checked="' + S.coordinates + '" aria-hidden="true" style="pointer-events:none"></span></button>' +
        "</div>" +
      "</div></div>";
  }

  function settingsPiecesHtml() {
    const order = ["r", "n", "b", "q", "k", "b", "n", "r"];
    const rows = PIECE_SETS.map((set) => {
      const sel = set.id === S.pieceSet;
      const preview = order.map((t) => pieceSvg("w" + t, "", set.id)).join("");
      return '<button type="button" class="piece-set-row' + (sel ? " selected" : "") + '" data-action="set-pieces" data-set-id="' + set.id + '" data-focus-key="pieces:' + set.id + '" aria-pressed="' + sel + '">' +
        '<span class="piece-set-preview" aria-hidden="true">' + preview + "</span>" +
        '<span class="piece-set-meta"><span class="piece-set-name">' + esc(set.name) + (sel ? " · Selected" : "") + '</span><span class="piece-set-note">' + esc(set.note) + "</span></span></button>";
    }).join("");
    return flyoutHead("Piece set", true) +
      '<div class="flyout-scroll"><div class="flyout-section">' +
        '<p class="flyout-intro">Piece artwork is drawn as vectors and updates on the board, captured pieces and previews.</p>' +
        '<div class="piece-set-list">' + rows + "</div>" +
        '<p class="flyout-note">Both sets apply instantly. The choice is remembered with your other table settings.</p>' +
      "</div></div>";
  }

  function settingsThemeHtml() {
    const options = [
      { id: "dark", name: "Dark", sub: "Default · low-glare charcoal", icon: "moon" },
      { id: "light", name: "Light", sub: "Neutral paper and ink", icon: "sun" }
    ];
    const rows = options.map((o) => {
      const sel = S.theme === o.id;
      return '<button type="button" class="theme-option' + (sel ? " selected" : "") + '" data-action="set-theme" data-theme="' + o.id + '" data-focus-key="theme:' + o.id + '" aria-pressed="' + sel + '">' +
        '<span class="theme-option-icon">' + icon(o.icon, 18) + '</span>' +
        '<span class="theme-option-text"><span class="theme-option-title">' + o.name + '</span><span class="theme-option-sub">' + o.sub + "</span></span>" +
        (sel ? '<span class="theme-option-check">' + icon("check", 18) + "</span>" : "") + "</button>";
    }).join("");
    return flyoutHead("Theme", true) +
      '<div class="flyout-scroll"><div class="flyout-section">' +
        '<p class="flyout-intro">Device theme changes the interface around the board. Board colors stay independent.</p>' +
        '<div class="theme-options">' + rows + "</div>" +
        '<p class="flyout-note">Dark is the default for C-hess. Your choice is remembered on this computer.</p>' +
      "</div></div>";
  }

  function renderSettings() {
    const el = $("#settings-flyout");
    if (!S.settingsOpen) { el.hidden = true; el.innerHTML = ""; return; }
    el.hidden = false;
    let html = "";
    if (S.settingsPage === "board") html = settingsBoardHtml();
    else if (S.settingsPage === "pieces") html = settingsPiecesHtml();
    else if (S.settingsPage === "theme") html = settingsThemeHtml();
    else html = settingsHomeHtml();
    el.innerHTML = html;
    if (pendingFocusKey) {
      const key = pendingFocusKey;
      pendingFocusKey = null;
      const target = key === "flyout:first"
        ? el.querySelector(".flyout-back, .set-row, .board-opt, .theme-option, .piece-set-row, .set-toggle, .flyout-close")
        : el.querySelector('[data-focus-key="' + key + '"]');
      if (target) target.focus({ preventScroll: true });
    }
  }

  /* ---------- Modal content (host, join, relay, confirmations) ---------- */
  function sideOptionHtml(id, name, sub, kind) {
    const sel = S.host.side === id;
    const visual = kind === "shuffle"
      ? '<span class="side-random-icon">' + icon("shuffle", 32) + "</span>"
      : pieceSvg(kind);
    return '<button type="button" class="side-option' + (sel ? " selected" : "") + '" role="radio" aria-checked="' + sel + '" data-action="host-side" data-side="' + id + '" data-focus-key="host-side:' + id + '"' + (S.host.step === "creating" ? " disabled" : "") + ">" +
      visual +
      '<span class="side-option-name">' + name + '</span><span class="side-option-sub">' + sub + "</span>" +
      '<span class="side-check" aria-hidden="true">' + icon("check", 12) + "</span></button>";
  }

  function hostModalHtml() {
    const h = S.host;
    const title = h.step === "waiting" ? "Room ready" : h.step === "error" ? "Relay error" : "Host a game";
    let body = "";
    if (h.step === "side" || h.step === "creating") {
      body = '<div class="modal-body">' +
          '<p class="modal-lead">Pick the side you want to play. C-hess gives you a private six-character code to share with your opponent.</p>' +
          '<div class="side-options" role="radiogroup" aria-label="Choose your side">' +
            sideOptionHtml("white", "White", "First move", "wk") +
            sideOptionHtml("random", "Random", "Decided on open", "shuffle") +
            sideOptionHtml("black", "Black", "Second move", "bk") +
          "</div>" +
          '<p class="host-note">Random is decided when the room opens. The host\'s game is authoritative.</p>' +
        "</div>" +
        '<div class="modal-foot">' +
          '<button type="button" class="btn btn-ghost" data-action="close-modal">Cancel</button>' +
          '<button type="button" class="btn btn-primary" data-action="host-create"' + (h.step === "creating" ? " disabled" : " data-autofocus") + ">" +
            (h.step === "creating" ? '<span class="spinner" aria-hidden="true"></span>Opening room…' : "Create room") + "</button>" +
        "</div>";
    } else if (h.step === "waiting") {
      const sideText = h.side === "black" ? "You play Black" : "You play White";
      body = '<div class="modal-body">' +
          '<div class="room-card">' +
            '<span class="room-label">Room code</span>' +
            '<span class="room-code" id="room-code">' + esc(h.code) + "</span>" +
            '<p class="room-hint">Share this code with your opponent. The game starts when they join.</p>' +
            '<div class="room-actions"><button type="button" class="btn btn-primary" data-action="host-copy" data-autofocus>' + icon("copy", 16) + "<span>Copy code</span></button></div>" +
          "</div>" +
          '<div class="room-meta">' +
            '<div class="room-meta-item"><span class="room-meta-label">Your side</span><span class="room-meta-value">' + sideText + "</span></div>" +
            '<div class="room-meta-item"><span class="room-meta-label">Relay</span><span class="room-meta-value mono">' + esc(S.relayAddress) + "</span></div>" +
          "</div>" +
          '<div class="waiting-line" role="status"><span class="spinner" aria-hidden="true"></span><span>Waiting for opponent…</span></div>' +
        "</div>" +
        '<div class="modal-foot"><button type="button" class="btn btn-secondary" data-action="host-cancel">Cancel room</button></div>';
    } else {
      body = '<div class="modal-body">' +
          '<div class="error-panel" role="alert"><span class="error-panel-icon">' + icon("alert", 20) + "</span>" +
            '<div class="error-panel-copy"><p class="error-panel-title">Couldn\'t reach the relay</p>' +
            '<p class="error-panel-text">C-hess couldn\'t open room <code>' + esc(h.code) + "</code> at <code>" + esc(S.relayAddress) + "</code>. Check that the relay is running, then try again.</p></div></div>" +
          '<div class="host-error-actions">' +
            '<button type="button" class="btn btn-primary btn-block" data-action="host-retry" data-autofocus>' + icon("refresh", 16) + "Try again</button>" +
            '<button type="button" class="btn btn-secondary btn-block" data-action="host-change-relay">' + icon("edit", 16) + "Change relay address</button>" +
          "</div>" +
        "</div>" +
        '<div class="modal-foot"><button type="button" class="btn btn-ghost" data-action="close-modal">Cancel</button></div>';
    }
    return '<div class="modal-card' + (h.step === "waiting" ? "" : " mid") + '" role="dialog" aria-modal="true" aria-labelledby="modal-title">' +
      '<div class="modal-head"><h2 class="modal-title" id="modal-title">' + title + '</h2><button type="button" class="modal-close" data-action="close-modal" aria-label="Close">' + icon("close", 18) + "</button></div>" +
      body + "</div>";
  }

  function joinModalHtml() {
    const j = S.join;
    if (j.status === "connecting") {
      const code = j.code.join("");
      return '<div class="modal-card mid" role="dialog" aria-modal="true" aria-labelledby="modal-title">' +
        '<div class="modal-head"><h2 class="modal-title" id="modal-title">Join with code</h2><button type="button" class="modal-close" data-action="close-modal" aria-label="Close">' + icon("close", 18) + "</button></div>" +
        '<div class="modal-body"><div class="connecting-box">' +
          '<span class="spinner lg" aria-hidden="true"></span>' +
          '<h3 class="connecting-title">Connecting to room <span class="connecting-code">' + esc(code) + "</span></h3>" +
          '<p class="connecting-text">Asking the relay at <code class="mono">' + esc(S.relayAddress) + "</code> to pair this client with the host.</p>" +
        "</div></div>" +
        '<div class="modal-foot"><button type="button" class="btn btn-secondary" data-action="join-cancel">Cancel</button></div></div>';
    }
    if (j.status === "error") {
      const code = j.code.join("");
      const copy = {
        "not-found": { title: "Room not found", text: "We couldn't find a room with code <code>" + esc(code) + "</code>. Check the six characters and try again." },
        "full": { title: "Room is full", text: "Room <code>" + esc(code) + "</code> already has two players. Ask the host for a new room code." },
        "expired": { title: "Room code expired", text: "Room <code>" + esc(code) + "</code> is no longer open. Ask the host to create a new room." }
      }[j.errorType] || { title: "Couldn't join room", text: "The relay couldn't pair this client with that room. Try the code again." };
      const boxes = j.code.map((ch, i) => '<input class="code-input" type="text" value="' + esc(ch) + '" disabled aria-label="Code character ' + (i + 1) + '">').join("");
      return '<div class="modal-card mid" role="dialog" aria-modal="true" aria-labelledby="modal-title">' +
        '<div class="modal-head"><h2 class="modal-title" id="modal-title">Couldn\'t join room</h2><button type="button" class="modal-close" data-action="close-modal" aria-label="Close">' + icon("close", 18) + "</button></div>" +
        '<div class="modal-body">' +
          '<div class="field"><span class="field-label">Room code</span><div class="join-inputs">' + boxes + "</div></div>" +
          '<div class="error-panel" role="alert"><span class="error-panel-icon">' + icon("alert", 20) + "</span>" +
            '<div class="error-panel-copy"><p class="error-panel-title">' + copy.title + '</p><p class="error-panel-text">' + copy.text + "</p></div></div>" +
          '<div class="join-error-actions">' +
            '<button type="button" class="btn btn-secondary" data-action="join-back-home">Back to Play</button>' +
            '<button type="button" class="btn btn-primary" data-action="join-try-again" data-autofocus>Try another code</button>' +
          "</div>" +
        "</div></div>";
    }
    const firstEmpty = j.code.findIndex((c) => !c);
    const focusIdx = firstEmpty >= 0 ? firstEmpty : -1;
    const boxes = j.code.map((ch, i) => '<input class="code-input" type="text" inputmode="text" autocomplete="off" autocapitalize="characters" spellcheck="false" maxlength="1" data-join-input="' + i + '" value="' + esc(ch) + '" aria-label="Room code character ' + (i + 1) + ' of 6"' + (i === focusIdx ? ' data-autofocus' : "") + ">").join("");
    return '<div class="modal-card mid" role="dialog" aria-modal="true" aria-labelledby="modal-title">' +
      '<div class="modal-head"><h2 class="modal-title" id="modal-title">Join with code</h2><button type="button" class="modal-close" data-action="close-modal" aria-label="Close">' + icon("close", 18) + "</button></div>" +
      '<div class="modal-body">' +
        '<p class="modal-lead">Enter the six-character code the host shared with you. Letters and numbers both work.</p>' +
        '<div class="field"><span class="field-label" id="join-code-label">Room code</span>' +
          '<div class="join-inputs" role="group" aria-labelledby="join-code-label">' + boxes + "</div>" +
          '<p class="field-error" id="join-inline-error" role="alert" hidden></p>' +
        "</div>" +
      "</div>" +
      '<div class="modal-foot">' +
        '<button type="button" class="btn btn-ghost" data-action="close-modal">Cancel</button>' +
        '<button type="button" class="btn btn-primary" data-action="join-submit"' + (firstEmpty < 0 ? " data-autofocus" : "") + ">Join table</button>" +
      "</div></div>";
  }

  function relayModalHtml() {
    return '<div class="modal-card mid" role="dialog" aria-modal="true" aria-labelledby="modal-title">' +
      '<div class="modal-head"><h2 class="modal-title" id="modal-title">Relay address</h2><button type="button" class="modal-close" data-action="close-modal" aria-label="Close">' + icon("close", 18) + "</button></div>" +
      '<div class="modal-body">' +
        '<p class="modal-lead">Both players connect to this relay to create or join private rooms.</p>' +
        '<div class="field"><label class="field-label" for="relay-input">Host and port</label>' +
          '<input class="text-input mono" id="relay-input" type="text" value="' + esc(S.relayDraft) + '" placeholder="127.0.0.1:4747" autocomplete="off" spellcheck="false" aria-describedby="relay-helper relay-error" data-autofocus>' +
          '<span class="field-helper" id="relay-helper">Default: 127.0.0.1:4747. Stored locally on this computer.</span>' +
          '<p class="field-error" id="relay-error" role="alert"' + (S.relayError ? "" : " hidden") + ">" + (S.relayError ? icon("alert", 14) + "<span>" + esc(S.relayError) + "</span>" : "") + "</p>" +
        "</div>" +
      "</div>" +
      '<div class="modal-foot"><button type="button" class="btn btn-ghost" data-action="close-modal">Cancel</button><button type="button" class="btn btn-primary" data-action="save-relay">Save address</button></div></div>';
  }

  function confirmModalHtml() {
    const c = S.confirm || { kind: "leave", next: "home" };
    let title, text, confirmLabel, cancelLabel;
    if (c.kind === "resign") {
      const who = G ? (G.mode === "local" ? sideName(G.engine.turn) : sideName(G.userColor)) : "";
      title = G && G.mode === "local" ? "Resign for " + who + "?" : "Resign this game?";
      text = "Your opponent will be awarded the win. This can't be undone.";
      confirmLabel = "Resign";
      cancelLabel = "Keep playing";
    } else if (c.next === "local") {
      title = "Start a new local table?";
      text = "The current local game and its moves will be discarded.";
      confirmLabel = "Start new game";
      cancelLabel = "Stay";
    } else if (G && G.mode === "local") {
      title = "Leave local table?";
      text = "The current local game and its moves will be discarded.";
      confirmLabel = "Leave table";
      cancelLabel = "Stay";
    } else {
      title = "Leave this table?";
      text = "The game is still in progress. If you leave now, your opponent will be awarded the win.";
      confirmLabel = "Leave table";
      cancelLabel = "Stay";
    }
    return '<div class="modal-card narrow" role="dialog" aria-modal="true" aria-labelledby="modal-title">' +
      '<div class="modal-head"><h2 class="modal-title" id="modal-title">' + esc(title) + '</h2><button type="button" class="modal-close" data-action="close-modal" aria-label="Close">' + icon("close", 18) + "</button></div>" +
      '<div class="confirm-body"><p class="confirm-text">' + esc(text) + "</p></div>" +
      '<div class="confirm-actions"><button type="button" class="btn btn-secondary" data-action="close-modal" data-autofocus>' + cancelLabel + '</button><button type="button" class="btn btn-danger" data-action="confirm-' + c.kind + '">' + confirmLabel + "</button></div></div>";
  }

  function renderModal() {
    const root = $("#modal-root");
    if (!S.modal) { root.hidden = true; root.innerHTML = ""; return; }
    root.hidden = false;
    let html = "";
    if (S.modal === "host") html = hostModalHtml();
    else if (S.modal === "join") html = joinModalHtml();
    else if (S.modal === "relay") html = relayModalHtml();
    else html = confirmModalHtml();
    root.innerHTML = html;
    let target = null;
    if (pendingModalFocus) {
      const sel = pendingModalFocus;
      pendingModalFocus = null;
      target = root.querySelector(sel);
    }
    if (!target) {
      const auto = root.querySelector("[data-autofocus]");
      if (auto && !auto.disabled) target = auto;
    }
    if (!target) {
      target = root.querySelector(".modal-card");
      if (target) target.setAttribute("tabindex", "-1");
    }
    if (target) target.focus({ preventScroll: true });
  }

  /* ---------- System overlay ---------- */
  function renderSystem() {
    const root = $("#system-root");
    if (!S.system) { root.hidden = true; root.innerHTML = ""; return; }
    root.hidden = false;
    const sy = S.system;
    let title = "", body = "", actions = "";
    if (sy.type === "disconnected") {
      title = "Connection lost";
      body = "C-hess can't reach the relay at <code>" + esc(S.relayAddress) + "</code>. Your clock is paused while the connection is down.";
      actions = sy.busy
        ? '<button type="button" class="btn btn-primary" disabled><span class="spinner" aria-hidden="true"></span>Reconnecting…</button><button type="button" class="btn btn-secondary" data-action="sys-leave">Leave table</button>'
        : '<button type="button" class="btn btn-primary" data-action="sys-reconnect" data-autofocus>' + icon("refresh", 16) + 'Reconnect</button><button type="button" class="btn btn-secondary" data-action="sys-leave">Leave table</button>';
    } else if (sy.type === "opponent-left") {
      title = "Opponent left the table";
      body = "The relay lost your opponent's connection. The game is paused until they come back.";
      actions = '<button type="button" class="btn btn-primary" data-action="sys-leave" data-autofocus>Leave table</button><button type="button" class="btn btn-secondary" data-action="sys-wait">Keep waiting</button>';
    } else if (sy.type === "opponent-waiting") {
      title = "Waiting for opponent";
      body = "The game is paused. It resumes as soon as your opponent reconnects to the relay.";
      actions = '<button type="button" class="btn btn-primary" data-action="sys-leave" data-autofocus>Leave table</button>';
    } else {
      title = "Relay unreachable";
      body = "C-hess can't reach <code>" + esc(S.relayAddress) + "</code>. Check that the relay is running, or change its address and try again.";
      actions = sy.busy
        ? '<button type="button" class="btn btn-primary" disabled><span class="spinner" aria-hidden="true"></span>Trying again…</button>'
        : '<button type="button" class="btn btn-primary" data-action="sys-reconnect" data-autofocus>' + icon("refresh", 16) + 'Try again</button><button type="button" class="btn btn-secondary" data-action="sys-change-relay">Change relay address</button><button type="button" class="btn btn-ghost" data-action="sys-dismiss">Cancel</button>';
    }
    const visual = sy.type === "opponent-waiting"
      ? '<span class="spinner lg" aria-hidden="true"></span>'
      : icon(sy.type === "disconnected" ? "wifi-off" : "alert", 22);
    root.innerHTML = '<div class="system-card" role="dialog" aria-modal="true" aria-labelledby="sys-title">' +
      '<div class="system-icon">' + visual + "</div><h2 id=\"sys-title\">" + title + "</h2><p>" + body + "</p>" +
      '<div class="system-actions">' + actions + "</div></div>";
    const active = document.activeElement;
    if (!root.contains(active)) {
      let target = null;
      if (sy.busy) {
        target = root.querySelector(".system-card");
        if (target) target.setAttribute("tabindex", "-1");
      } else {
        target = root.querySelector("[data-autofocus]:not([disabled])") || root.querySelector("button:not([disabled])");
      }
      if (target) target.focus({ preventScroll: true });
    }
  }

  /* ---------- Game model ---------- */
  function countPieces(board) {
    const c = { w: { p: 0, n: 0, b: 0, r: 0, q: 0, k: 0 }, b: { p: 0, n: 0, b: 0, r: 0, q: 0, k: 0 } };
    board.forEach((p) => { if (p) c[p[0]][p[1]]++; });
    return c;
  }

  function buildGame(opts) {
    const o = opts || {};
    const engine = new ChessGame(o.fen || undefined);
    const startCounts = countPieces(engine.board);
    const snapshots = [engine.snapshot()];
    if (o.moves && o.moves.length) {
      for (const san of o.moves) {
        const mv = engine.moveFromSAN(san);
        if (!mv) throw new Error("Could not parse sample move: " + san);
        engine.makeMove(mv);
        snapshots.push(engine.snapshot());
      }
    }
    const live = engine.moveHistory.length;
    const mode = o.mode === "local" ? "local" : "online";
    const userColor = mode === "local" ? null : (o.userColor === "b" ? "b" : "w");
    const clocks = o.clocks || {};
    return {
      mode: mode,
      userColor: userColor,
      roomCode: o.roomCode || null,
      engine: engine,
      snapshots: snapshots,
      startCounts: startCounts,
      orientation: mode === "local" ? (o.orientation === "b" ? "b" : "w") : userColor,
      viewPly: o.viewPly !== undefined ? clamp(o.viewPly, 0, live) : live,
      selected: null,
      legalMoves: [],
      promotion: null,
      annotations: [],
      clocks: {
        w: typeof clocks.w === "number" ? clocks.w : 60,
        b: typeof clocks.b === "number" ? clocks.b : 60
      },
      pending: !!o.pending,
      drawOffer: null,
      rematch: null,
      result: null,
      freeze: !!o.freeze,
      showStartHint: live === 0 && mode === "online" && o.showStartHint !== false,
      firstMoveLeft: typeof o.firstMoveLeft === "number" ? o.firstMoveLeft : 20,
      chatOpen: o.chatOpen !== false,
      chat: Array.isArray(o.chat) ? o.chat.slice() : [],
      cursor: 52,
      quickReplied: false
    };
  }

  function midgameGame(extra) {
    const base = {
      mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE,
      moves: DATA.SAMPLE_PGN.moves.slice(0, 28),
      clocks: { w: 47, b: 39.2 },
      freeze: false,
      chat: [{ who: "you", text: "Good luck!" }, { who: "opponent", text: "Have a good game." }]
    };
    return buildGame(Object.assign(base, extra || {}));
  }

  function pushSnapshot() {
    if (!G) return;
    G.snapshots.push(G.engine.snapshot());
  }
  function liveCount() { return G ? G.engine.moveHistory.length : 0; }
  function isLive() { return !!G && G.viewPly === G.engine.moveHistory.length; }
  function currentSnap() {
    if (!G) return null;
    return G.snapshots[clamp(G.viewPly, 0, G.snapshots.length - 1)];
  }
  function recordAutoMove(san) {
    if (!G) return null;
    const mv = G.engine.moveFromSAN(san);
    if (!mv) return null;
    const rec = G.engine.makeMove(mv);
    G.snapshots.push(G.engine.snapshot());
    G.viewPly = G.snapshots.length - 1;
    return rec;
  }

  function gameOverResult(base, score, winner) {
    let reason = base;
    if (base === "Checkmate") reason = "Checkmate • " + sideName(winner) + " is victorious";
    else if (base === "Resignation") reason = sideName(other(winner)) + " resigned • " + sideName(winner) + " is victorious";
    else if (base === "Timeout") reason = sideName(other(winner)) + " ran out of time • " + sideName(winner) + " is victorious";
    else if (base === "Stalemate") reason = "Stalemate • Game drawn";
    else if (base === "Draw agreed") reason = "Draw agreed • Game drawn";
    else if (base === "Draw claimed") reason = "Draw claimed • Draw";
    else if (base === "Insufficient material") reason = "Insufficient material • Game drawn";
    return { base: base, score: score, winner: winner, reason: reason };
  }

  function playerInfo(color) {
    if (!G) return { role: sideName(color), name: "", presence: "local", isYou: false };
    if (G.mode === "local") {
      return { role: sideName(color), name: color === "w" ? "Player 1" : "Player 2", presence: "local", isYou: false };
    }
    const isYou = color === G.userColor;
    let presence = "online";
    if (S.system && S.system.type === "opponent-left" && !isYou) presence = "away";
    if (S.system && S.system.type === "disconnected") presence = "away";
    return { role: sideName(color), name: isYou ? "You" : "Opponent", presence: presence, isYou: isYou };
  }

  /* ---------- Clocks and material ---------- */
  function formatClock(color) {
    if (!G) return "--:--";
    if (G.mode === "local") return "--:--";
    const t = Math.max(0, G.clocks[color] || 0);
    if (t < 10) {
      const tenths = Math.floor((t + 1e-6) * 10) / 10;
      const whole = Math.floor(tenths);
      return "00:" + pad2(whole) + "." + Math.floor((tenths - whole) * 10 + 0.0001);
    }
    const total = Math.floor(t + 1e-9);
    return pad2(Math.floor(total / 60)) + ":" + pad2(total % 60);
  }

  function clockSpeech(t) {
    const total = Math.max(0, Math.floor(t + 1e-9));
    const m = Math.floor(total / 60), s = total % 60;
    return (m ? m + (m === 1 ? " minute " : " minutes ") : "") + s + (s === 1 ? " second" : " seconds");
  }

  function clockMetaText(color) {
    if (G.mode === "local") return "Casual";
    if (G.result) return "Final";
    return "1+0 · Bullet";
  }

  function clocksPaused() {
    if (!G || S.screen !== "game" || G.mode !== "online" || G.result) return true;
    if (G.freeze) return true;
    if (S.settingsOpen) return true;
    if (S.modal === "resign" || S.modal === "leave") return true;
    if (S.system && S.system.type !== "relay-error") return true;
    return false;
  }

  function updateClocksUI() {
    if (!G || S.screen !== "game") return;
    const bottomColor = G.orientation, topColor = other(bottomColor);
    [["top", topColor], ["bottom", bottomColor]].forEach(([position, color]) => {
      const el = document.getElementById("clock-" + position);
      if (!el) return;
      el.dataset.color = color;
      const timeEl = el.querySelector(".clock-time");
      const text = formatClock(color);
      if (timeEl && timeEl.textContent !== text) timeEl.textContent = text;
      const metaEl = el.querySelector(".clock-meta");
      const meta = clockMetaText(color);
      if (metaEl && metaEl.textContent !== meta) metaEl.textContent = meta;
      const active = G.mode === "online" && !G.result && G.engine.turn === color;
      const low = G.mode === "online" && G.clocks[color] < 10;
      el.classList.toggle("active", active);
      el.classList.toggle("low", low);
      el.classList.toggle("local", G.mode === "local");
      el.setAttribute("aria-label", sideName(color) + " clock, " + (G.mode === "local" ? "untimed local game" : clockSpeech(G.clocks[color])));
    });
    const hint = document.getElementById("hint-strip");
    if (hint) {
      const pct = clamp((G.firstMoveLeft / 20) * 100, 0, 100);
      const fill = hint.querySelector(".hint-strip-fill");
      if (fill) fill.style.width = pct + "%";
      const textEl = hint.querySelector(".hint-strip-text");
      if (textEl) {
        let label;
        if (G.engine.turn === G.userColor) {
          const n = Math.ceil(G.firstMoveLeft);
          label = n > 0 ? n + " second" + (n === 1 ? "" : "s") + " to play the first move" : "Make your first move";
        } else {
          label = "Waiting for " + sideName(G.engine.turn) + "'s first move…";
        }
        if (textEl.textContent !== label) textEl.textContent = label;
      }
    }
  }

  function materialAtView() {
    const empty = { w: { list: [], score: 0 }, b: { list: [], score: 0 } };
    if (!G) return empty;
    const snap = currentSnap();
    const now = countPieces(snap.board);
    const order = ["q", "r", "b", "n", "p"];
    const capturedBy = { w: { list: [], score: 0 }, b: { list: [], score: 0 } };
    ["w", "b"].forEach((color) => {
      const victim = other(color);
      order.forEach((type) => {
        const missing = Math.max(0, (G.startCounts[victim][type] || 0) - (now[victim][type] || 0));
        for (let i = 0; i < missing; i++) capturedBy[color].list.push(victim + type);
        capturedBy[color].score += missing * (PIECE_VALUES[type] || 0);
      });
    });
    return capturedBy;
  }

  function capturesHtml(color) {
    const cap = materialAtView();
    const own = cap[color];
    const diff = own.score - cap[other(color)].score;
    const pieces = own.list.map((code) => pieceSvg(code, "piece-capture", null, true)).join("");
    return '<div class="captures-list" aria-label="Pieces captured by ' + sideName(color) + '">' +
      (pieces || '<span class="captures-empty">No captures yet</span>') + "</div>" +
      (diff > 0 ? '<span class="material-diff" title="Material advantage">+' + diff + "</span>" : "");
  }

  /* ---------- Game rendering ---------- */
  function renderGame() {
    if (!G) return;
    const chatWasFocused = !!(document.activeElement && document.activeElement.id === "chat-input");
    renderLeftPanel();
    renderBoard();
    renderRightPanel();
    updateClocksUI();
    if (chatWasFocused) {
      const inp = $("#chat-input");
      if (inp) { inp.focus({ preventScroll: true }); try { inp.setSelectionRange(inp.value.length, inp.value.length); } catch (err) { /* noop */ } }
    }
  }

  function scrollChat() {
    const cm = $("#chat-messages");
    if (cm) cm.scrollTop = cm.scrollHeight;
  }

  function renderLeftPanel() {
    const rail = $("#left-rail");
    if (!rail) return;
    if (!G) { rail.innerHTML = ""; return; }
    const youW = G.mode === "local" ? "Player 1" : (G.userColor === "w" ? "You" : "Opponent");
    const youB = G.mode === "local" ? "Player 2" : (G.userColor === "b" ? "You" : "Opponent");
    const infoHtml = '<section class="info-card" aria-label="Game information">' +
      '<div class="info-head"><span class="info-icon">' + icon(G.mode === "local" ? "local-users" : "stopwatch", 19) + "</span>" +
        '<span class="info-titles"><span class="info-title">' + (G.mode === "local" ? "Casual • Local table" : "1+0 • Casual • Bullet") + '</span><span class="info-sub">' + (G.result ? "just now" : "right now") + "</span></span></div>" +
      '<div class="info-players">' +
        '<div class="info-player"><span class="info-dot w" aria-hidden="true"></span><span><strong>White</strong> · ' + youW + "</span></div>" +
        '<div class="info-player"><span class="info-dot b" aria-hidden="true"></span><span><strong>Black</strong> · ' + youB + "</span></div>" +
      "</div>" +
      (G.result ? '<div class="info-result">' + esc(G.result.reason) + "</div>" : "") +
    "</section>";

    let chatHtml;
    if (G.mode === "local") {
      chatHtml = '<div class="chat-head"><span class="chat-title">Local table</span></div>' +
        '<div class="chat-local"><span class="chat-local-icon">' + icon("local-users", 20) + "</span>" +
        '<p class="chat-local-title">One board, two players.</p>' +
        '<p class="chat-local-text">Pass the mouse or keyboard between moves. Chat and clocks are off in local games; takeback is available in the action row after the first move.</p></div>';
    } else {
      const msgs = G.chat.map((m) =>
        '<div class="chat-msg ' + (m.who === "you" ? "you" : "opponent") + '"><span class="chat-who">' + (m.who === "you" ? "You" : "Opponent") + '</span><span class="chat-text">' + esc(m.text) + "</span></div>"
      ).join("");
      const off = !G.chatOpen;
      chatHtml = '<div class="chat-head"><span class="chat-title">Chat room</span>' +
          '<button type="button" class="switch" role="switch" aria-checked="' + (!off) + '" aria-label="Chat enabled" data-action="toggle-chat"></button></div>' +
        '<div class="chat-messages" id="chat-messages" tabindex="0" aria-label="Chat messages">' +
          (off ? '<div class="chat-off">Chat is turned off. Turn it on to send a message.</div>' : (msgs || '<div class="chat-empty">No messages yet. Use a quick message or type below.</div>')) +
        "</div>" +
        '<div class="chat-quick" role="group" aria-label="Quick messages">' +
          QUICK_CHAT.map((q) => '<button type="button" class="quick-btn" data-action="quick-chat" data-text="' + esc(q.text) + '" title="' + esc(q.text) + '"' + (off ? " disabled" : "") + ">" + q.label + "</button>").join("") +
        "</div>" +
        '<div class="chat-input-row">' +
          '<input type="text" class="chat-input" id="chat-input" placeholder="Type a message…" aria-label="Chat message" maxlength="160" autocomplete="off" value="' + esc(S.chatDraft) + '"' + (off ? " disabled" : "") + ">" +
          '<button type="button" class="chat-send" data-action="send-chat" aria-label="Send message"' + (off ? " disabled" : "") + ">" + icon("send", 17) + "</button>" +
        "</div>";
    }
    rail.innerHTML = infoHtml + '<section class="chat-card" aria-label="Chat room">' + chatHtml + "</section>";
    scrollChat();
  }

  function annotationSvgHtml(bottom) {
    const items = (G.annotations || []).slice();
    const preview = annotDrag && annotDrag.moved ? annotDrag : null;
    if (preview) items.push({ type: preview.from === preview.to ? "circle" : "arrow", from: preview.from, to: preview.to, preview: true });
    const center = (sq) => {
      const r = sq >> 3, c = sq & 7;
      const dc = bottom === "w" ? c : 7 - c;
      const dr = bottom === "w" ? r : 7 - r;
      return { x: dc * 70 + 35, y: dr * 70 + 35 };
    };
    let svg = '<svg class="annot-svg" viewBox="0 0 560 560" aria-hidden="true" focusable="false">';
    items.filter((it) => it.type === "circle").forEach((it) => {
      const p = center(it.sq);
      svg += '<circle cx="' + p.x + '" cy="' + p.y + '" r="27" style="fill:none;stroke:var(--annot)" stroke-width="5.5" opacity="' + (it.preview ? ".72" : ".9") + '"/>';
    });
    items.filter((it) => it.type === "arrow").forEach((it) => {
      const a = center(it.from), b = center(it.to);
      const dx = b.x - a.x, dy = b.y - a.y;
      const len = Math.hypot(dx, dy);
      if (len < 10) return;
      const ux = dx / len, uy = dy / len;
      const sx = a.x + ux * 9, sy = a.y + uy * 9;
      const tipX = b.x - ux * 4, tipY = b.y - uy * 4;
      const bx = tipX - ux * 25, by = tipY - uy * 25;
      const px = -uy, py = ux;
      const head = tipX + "," + tipY + " " + (bx + px * 13) + "," + (by + py * 13) + " " + (bx - px * 13) + "," + (by - py * 13);
      svg += '<g style="opacity:' + (it.preview ? ".7" : ".86") + ';fill:var(--annot);stroke:var(--annot)">' +
        '<line x1="' + sx + '" y1="' + sy + '" x2="' + bx + '" y2="' + by + '" style="stroke:var(--annot)" stroke-width="9.5" stroke-linecap="round"/>' +
        '<polygon points="' + head + '" style="fill:var(--annot);stroke:none"/></g>';
    });
    svg += "</svg>";
    return svg;
  }

  function renderBoard() {
    const boardEl = $("#board");
    if (!boardEl || !G) return;
    const snap = currentSnap();
    const bottom = G.orientation;
    const live = isLive();
    const theme = THEME_BY_ID[S.boardTheme] || BOARD_THEMES[0];
    boardEl.style.setProperty("--sq-light", theme.light);
    boardEl.style.setProperty("--sq-dark", theme.dark);
    boardEl.style.setProperty("--sq-last", theme.last);
    boardEl.style.setProperty("--coord-on-light", theme.coordLight);
    boardEl.style.setProperty("--coord-on-dark", theme.coordDark);
    const myTurn = G.mode === "local" || (G.engine.turn === G.userColor);
    const interactive = live && !G.result && !G.promotion && !S.system && !S.modal && !S.settingsOpen && myTurn;
    boardEl.dataset.interactive = interactive ? "true" : "false";
    boardEl.setAttribute("aria-label", "Chess board. " + sideName(snap.turn) + " to move." + (snap.checkSq !== null ? " Check." : "") + (G.result ? " Game over." : ""));
    const cursorName = sqName(G.cursor);
    boardEl.setAttribute("aria-activedescendant", "sq-" + cursorName);

    const targetSquares = {};
    (G.legalMoves || []).forEach((m) => {
      const prev = targetSquares[m.to];
      const cap = !!snap.board[m.to] || (m.flags || "").includes("e");
      targetSquares[m.to] = (prev === "capture" || cap) ? "capture" : "legal";
    });

    let html = "";
    for (let dr = 0; dr < 8; dr++) {
      html += '<div class="board-row" role="row" style="display:contents">';
      for (let dc = 0; dc < 8; dc++) {
        const r = bottom === "w" ? dr : 7 - dr;
        const c = bottom === "w" ? dc : 7 - dc;
        const idx = r * 8 + c;
        const piece = snap.board[idx];
        const name = FILES[c] + String(8 - r);
        const classes = ["sq", ((r + c) % 2 === 0) ? "light" : "dark"];
        if (snap.lastMove && (snap.lastMove.from === idx || snap.lastMove.to === idx)) classes.push("last");
        if (G.selected === idx) classes.push("selected");
        if (snap.checkSq === idx) classes.push("check");
        if (targetSquares[idx]) classes.push(targetSquares[idx]);
        if (G.cursor === idx) classes.push("kbd-cursor");
        const label = name + (piece ? ", " + sideName(piece[0]) + " " + PIECE_NAMES[piece[1]] : ", empty") + (snap.checkSq === idx ? ", in check" : "") + (G.selected === idx ? ", selected" : "");
        html += '<div class="' + classes.join(" ") + '" role="gridcell" data-sq="' + idx + '" data-name="' + name + '" id="sq-' + name + '" aria-label="' + esc(label) + '"' + (G.selected === idx ? ' aria-selected="true"' : "") + ">";
        if (piece) html += pieceSvg(piece);
        if (snap.checkSq === idx) html += '<span class="check-badge" aria-hidden="true">!</span>';
        if (targetSquares[idx]) html += '<span class="legal-dot" aria-hidden="true"></span>';
        if (S.coordinates) {
          if (dr === 7) html += '<span class="coord coord-file" aria-hidden="true">' + FILES[c] + "</span>";
          if (dc === 7) html += '<span class="coord coord-rank" aria-hidden="true">' + String(8 - r) + "</span>";
        }
        html += "</div>";
      }
      html += "</div>";
    }
    html += annotationSvgHtml(bottom);

    if (G.promotion) {
      const to = G.promotion.to;
      const tc = to & 7;
      const dc = bottom === "w" ? tc : 7 - tc;
      const top = G.promotion.color === "w";
      html += '<div class="promotion-shade" aria-hidden="true"></div>' +
        '<div class="promotion-col ' + (top ? "top" : "bottom") + '" role="group" aria-label="Choose promotion piece" style="left:' + (dc * 70) + 'px">' +
        ["q", "n", "r", "b"].map((t) =>
          '<button type="button" class="promo-btn" data-action="promote" data-piece="' + t + '" aria-label="Promote to ' + PIECE_NAMES[t] + '"' + (t === "q" ? ' data-autofocus="true"' : "") + ">" + pieceSvg(G.promotion.color + t) + "</button>"
        ).join("") + "</div>";
    }
    boardEl.innerHTML = html;
    if (G.promotion) {
      const btn = boardEl.querySelector(".promo-btn");
      if (btn) btn.focus({ preventScroll: true });
    }
  }

  /* ---------- Right panel ---------- */
  function moveCellHtml(san, ply) {
    const classes = ["move-cell"];
    if (ply === G.viewPly) classes.push("current");
    else if (ply > G.viewPly) classes.push("future");
    const moveNo = Math.ceil(ply / 2);
    return '<button type="button" class="' + classes.join(" ") + '" data-action="goto-ply" data-ply="' + ply + '" aria-label="Move ' + moveNo + ", " + (ply % 2 ? "White" : "Black") + ", " + esc(san) + '"' + (ply === G.viewPly ? ' aria-current="true"' : "") + ">" + esc(san) + "</button>";
  }

  function movesListHtml() {
    const sans = G.engine.moveHistory.map((rec) => rec.san);
    let rows = "";
    for (let i = 0; i < sans.length; i += 2) {
      const whitePly = i + 1, blackPly = i + 2;
      rows += '<div class="move-row"><span class="move-num">' + (i / 2 + 1) + ".</span>" + moveCellHtml(sans[i], whitePly) +
        (blackPly <= sans.length ? moveCellHtml(sans[blackPly - 1], blackPly) : '<span class="move-cell empty" aria-hidden="true"></span>') + "</div>";
    }
    return '<div class="moves-scroll" id="moves-scroll" tabindex="0" aria-label="Move list">' + rows + "</div>";
  }

  function navBtnHtml(nav, label, disabled) {
    return '<button type="button" class="tool-btn' + (disabled ? " is-disabled" : "") + '" data-action="nav-' + nav + '" data-nav="' + nav + '" aria-label="' + label + '" title="' + label + '"' + (disabled ? ' aria-disabled="true"' : "") + ">" + icon("nav-" + nav, 18) + "</button>";
  }

  function toolbarHtml(live) {
    const total = G.engine.moveHistory.length;
    let state = "Live";
    if (G.result) state = "Final";
    else if (!live) state = "Preview " + G.viewPly + "/" + total;
    else if (G.mode === "local") state = sideName(G.engine.turn) + " to move";
    return '<div class="mp-toolbar">' +
      '<div class="toolbar-group">' +
        '<button type="button" class="tool-btn" data-action="flip" aria-label="Flip board" title="Flip board">' + icon("flip", 18) + "</button>" +
        '<span class="toolbar-spacer" aria-hidden="true"></span>' +
        navBtnHtml("first", "First move", G.viewPly <= 0) +
        navBtnHtml("prev", "Previous move", G.viewPly <= 0) +
        navBtnHtml("next", "Next move", G.viewPly >= total) +
        navBtnHtml("last", "Last move", G.viewPly >= total) +
      "</div>" +
      '<span class="mp-state' + (!live ? " preview" : "") + '">' + (!live ? icon("info", 12) : '<span class="dot" aria-hidden="true"></span>') + state + "</span></div>";
  }

  function startHintHtml() {
    const yourTurn = G.engine.turn === G.userColor;
    const yours = sideName(G.userColor);
    const seconds = Math.ceil(G.firstMoveLeft);
    const stripText = yourTurn
      ? (seconds > 0 ? seconds + " second" + (seconds === 1 ? "" : "s") + " to play the first move" : "Make your first move")
      : "Waiting for " + sideName(G.engine.turn) + "'s first move…";
    return '<div class="start-hint">' +
      '<div class="hint-main"><span class="hint-icon">' + icon("info", 17) + "</span>" +
        '<div class="hint-copy"><span>You play the ' + yours + ' pieces</span><strong>' + (yourTurn ? "It's your turn!" : "Opponent moves first.") + "</strong></div></div>" +
      '<div class="hint-strip" id="hint-strip"><span class="hint-strip-fill" style="width:' + clamp((G.firstMoveLeft / 20) * 100, 0, 100) + '%"></span><span class="hint-strip-text">' + stripText + "</span></div>" +
      "</div>";
  }

  function emptyMovesHtml() {
    let title = "Make a move on the board.";
    let text = "Click a piece or drag it to a highlighted square.";
    if (G.promotion) {
      title = sideName(G.promotion.color) + " to move.";
      text = "Promotion pending — choose a piece on the board.";
    } else if (G.mode === "local") {
      title = sideName(G.engine.turn) + " to move.";
      text = "Click or drag a piece. Takeback becomes available after the first move.";
    }
    return '<div class="empty-moves"><span class="hint-icon">' + icon("info", 17) + "</span><div><strong>" + title + "</strong><br>" + text + "</div></div>";
  }

  function previewBarHtml() {
    return '<div class="preview-bar"><span class="preview-text">Viewing move ' + G.viewPly + " of " + G.engine.moveHistory.length + '</span><button type="button" class="preview-btn" data-action="return-live">Return to live</button></div>';
  }

  function resultBlockHtml(live) {
    const r = G.result;
    let inner = "";
    if (!live) inner += previewBarHtml();
    inner += '<div class="result-score">' + esc(r.score) + '</div><div class="result-reason">' + esc(r.reason) + "</div>";
    if (G.mode === "local") {
      inner += '<div class="result-actions"><button type="button" class="btn btn-primary btn-rematch" data-action="rematch">New local game</button>' +
        '<button type="button" class="btn btn-secondary" data-action="leave-table">Leave table</button></div>';
    } else if (G.rematch === "received") {
      inner += '<div class="rematch-ask"><span class="rematch-ask-title">Opponent wants a rematch</span>' +
        '<div class="rematch-ask-actions"><button type="button" class="btn btn-secondary" data-action="rematch-decline">Decline</button><button type="button" class="btn btn-primary" data-action="rematch-accept">Accept</button></div></div>' +
        '<div class="result-actions"><button type="button" class="btn btn-ghost result-leave" data-action="leave-table">Leave table</button></div>';
    } else {
      const waiting = G.rematch === "sent";
      inner += '<div class="result-actions">' +
        '<button type="button" class="btn btn-primary btn-rematch' + (waiting ? " is-disabled" : "") + '" data-action="rematch"' + (waiting ? ' aria-disabled="true"' : "") + ">" +
          (waiting ? '<span class="spinner" aria-hidden="true"></span>Waiting for opponent' : "Rematch") + "</button>" +
        '<button type="button" class="btn btn-secondary" data-action="new-opponent">New opponent</button>' +
        '<button type="button" class="btn btn-ghost result-leave" data-action="leave-table">Leave table</button></div>';
    }
    return '<div class="result-block">' + inner + "</div>";
  }

  function claimBannerHtml() {
    const reason = G.engine.drawClaimReason();
    if (!reason) return "";
    const label = reason === "threefold repetition" ? "Threefold repetition" : "Fifty-move rule";
    return '<button type="button" class="claim-banner" data-action="claim-draw" title="Claim a draw by ' + esc(reason) + '">' +
      '<span class="claim-half" aria-hidden="true">½</span><span>' + label + "</span><strong>Claim draw</strong></button>";
  }

  function offerBannerHtml(kind) {
    if (kind === "sent") {
      return '<div class="offer-banner"><span class="offer-icon" aria-hidden="true">½</span><div class="offer-copy">' +
        '<span class="offer-title">Draw offer sent</span><span class="offer-sub"><span class="spinner sm" aria-hidden="true"></span>Waiting for opponent to respond…</span></div></div>';
    }
    return '<div class="offer-banner received">' +
      '<div class="offer-top"><span class="offer-icon" aria-hidden="true">½</span><div class="offer-copy"><span class="offer-title">Opponent offers a draw</span><span class="offer-sub">Accept or decline the offer.</span></div></div>' +
      '<div class="offer-actions"><button type="button" class="btn btn-secondary" data-action="decline-draw">Decline</button><button type="button" class="btn btn-primary" data-action="accept-draw">Accept</button></div></div>';
  }

  function actionsRowHtml() {
    const local = G.mode === "local";
    const canTakeback = local && G.engine.moveHistory.length > 0;
    const takebackMuted = !canTakeback;
    const takebackTitle = local ? (canTakeback ? "Take back last move" : "No moves to take back") : "Takeback is available in local tables only";
    return '<div class="actions-row">' +
      '<button type="button" class="action-btn' + (takebackMuted ? " muted" : "") + '" data-action="takeback" aria-label="Take back move' + (local ? "" : " (local tables only)") + '" title="' + takebackTitle + '"' + (!canTakeback ? ' aria-disabled="true"' : "") + ">" + icon("takeback", 21) + (!local ? '<span class="lock-dot" aria-hidden="true"></span>' : "") + "</button>" +
      '<button type="button" class="action-btn" data-action="draw" aria-label="' + (local ? "Agree to a draw" : "Offer a draw") + '" title="' + (local ? "Agree to a draw" : "Offer a draw") + '"><span class="half" aria-hidden="true">½</span></button>' +
      '<button type="button" class="action-btn" data-action="resign" aria-label="Resign" title="Resign">' + icon("flag", 20) + "</button>" +
    "</div>";
  }

  function movePanelHtml(live) {
    let body = "";
    let footer = "";
    const total = G.engine.moveHistory.length;
    if (G.result) {
      body = resultBlockHtml(live);
    } else if (!live) {
      body = previewBarHtml() + movesListHtml();
    } else if (G.showStartHint && total === 0) {
      body = startHintHtml();
    } else if (total === 0) {
      body = emptyMovesHtml();
    } else {
      body = movesListHtml();
    }

    if (!G.result && live) {
      const parts = [];
      if (G.engine.canClaimDraw()) parts.push(claimBannerHtml());
      if (G.pending && !(G.showStartHint && total === 0)) parts.push('<div class="status-line" role="status"><span class="spinner sm" aria-hidden="true"></span>Move sent — waiting for opponent</div>');
      if (G.drawOffer === "sent" || G.drawOffer === "received") parts.push(offerBannerHtml(G.drawOffer));
      else parts.push(actionsRowHtml());
      footer = '<div class="mp-footer">' + parts.join("") + "</div>";
    }
    return '<div class="move-panel">' + toolbarHtml(live) + '<div class="mp-body">' + body + "</div>" + footer + "</div>";
  }

  function playerStripHtml(color) {
    const p = playerInfo(color);
    return '<div class="player-strip"><span class="presence ' + p.presence + '" aria-hidden="true"></span>' +
      '<span class="player-role">' + p.role + '</span><span class="player-name">· ' + p.name + "</span></div>";
  }

  function clockHtml(position, color) {
    return '<div class="clock' + (G.mode === "local" ? " local" : "") + '" id="clock-' + position + '" data-color="' + color + '" aria-label="' + position + ' clock">' +
      '<span class="clock-time">' + formatClock(color) + '</span><span class="clock-meta">' + clockMetaText(color) + "</span></div>";
  }

  function renderRightPanel() {
    const rail = $("#right-rail");
    if (!rail || !G) return;
    const topColor = other(G.orientation), bottomColor = G.orientation;
    const live = isLive();
    rail.innerHTML =
      '<div class="rp-material top" data-captures="' + topColor + '">' + capturesHtml(topColor) + "</div>" +
      clockHtml("top", topColor) +
      playerStripHtml(topColor) +
      movePanelHtml(live) +
      playerStripHtml(bottomColor) +
      clockHtml("bottom", bottomColor) +
      '<div class="rp-material bottom" data-captures="' + bottomColor + '">' + capturesHtml(bottomColor) + "</div>";
    updateClocksUI();
    const scroller = rail.querySelector("#moves-scroll");
    const cur = scroller ? scroller.querySelector(".move-cell.current") : null;
    if (scroller && cur && scroller.scrollHeight > scroller.clientHeight) {
      const scale = S._scale || 1;
      const sRect = scroller.getBoundingClientRect();
      const cRect = cur.getBoundingClientRect();
      const target = scroller.scrollTop + (cRect.top - sRect.top) / scale - (scroller.clientHeight - cRect.height / scale) / 2;
      scroller.scrollTop = Math.max(0, target);
    }
  }

  /* ---------- Main render dispatcher ---------- */
  function render() {
    const stage = $("#stage");
    stage.dataset.theme = S.theme;
    stage.dataset.screen = S.screen;
    renderTopbar();
    const homeEl = $("#screen-home"), gameEl = $("#screen-game");
    homeEl.hidden = S.screen !== "home";
    gameEl.hidden = S.screen !== "game";
    if (S.screen === "home") {
      renderHome();
      $("#left-rail").innerHTML = "";
      $("#right-rail").innerHTML = "";
      $("#board").innerHTML = "";
      const layer = $("#drag-layer");
      if (layer) layer.innerHTML = "";
    } else if (G) {
      renderGame();
    }
    renderSettings();
    renderModal();
    renderSystem();
    const sel = $("#demo-select");
    if (sel && sel.value !== S.demo) sel.value = S.demo;
  }

  /* ---------- Lifecycle helpers ---------- */
  let runToken = 0;

  function clearToast() {
    clearTimer("toast");
    const root = $("#toast-root");
    if (root) root.innerHTML = "";
  }
  function focusBoard() {
    const b = $("#board");
    if (b) b.focus({ preventScroll: true });
  }
  function focusHomePrimary() {
    const b = $("#screen-home [data-action=\"home-local\"]");
    if (b) b.focus({ preventScroll: true });
  }
  function focusIfConnected(el) {
    if (el && document.contains(el) && el.offsetParent !== null) { el.focus({ preventScroll: true }); return true; }
    return false;
  }
  function restoreModalFocus() {
    const target = lastModalFocus;
    const trigger = lastModalTrigger;
    lastModalFocus = null;
    lastModalTrigger = null;
    if (focusIfConnected(target)) return;
    if (trigger) {
      const screenSel = S.screen === "game" ? "#screen-game" : "#screen-home";
      const screen = $(screenSel);
      const again = (screen && screen.querySelector('[data-action="' + trigger + '"]')) || document.querySelector("#stage [data-action=\"" + trigger + "\"]");
      if (focusIfConnected(again)) return;
    }
    const fb = $("#screen-home:not([hidden]) [data-action=\"home-local\"]") || $("#board") || $("#settings-btn");
    if (fb) fb.focus({ preventScroll: true });
  }
  function clearDragGhost() {
    const layer = $("#drag-layer");
    if (layer) layer.innerHTML = "";
    const boardEl = $("#board");
    if (boardEl) {
      $$(".drag-over", boardEl).forEach((el) => el.classList.remove("drag-over"));
      $$(".dragging-source", boardEl).forEach((el) => el.classList.remove("dragging-source"));
    }
  }

  function goHome() {
    runToken++;
    clearAllTimers();
    clearToast();
    drag = null; annotDrag = null; clearDragGhost();
    G = null;
    S.screen = "home"; S.modal = null; S.confirm = null; S.system = null;
    S.settingsOpen = false; S.settingsPage = "home"; S.showAllBoards = false;
    S.relayOnline = true; S.relayDraft = ""; S.relayError = ""; S.chatDraft = "";
    S.host = { step: "side", side: "white", code: DATA.ROOM_CODE, copied: false };
    S.join = { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" };
    lastModalFocus = null; lastModalTrigger = null; pendingFocusKey = null; pendingModalFocus = null;
    syncDemoTag("play");
    render();
  }

  function startOnlineGame(opts) {
    const o = opts || {};
    runToken++;
    clearAllTimers();
    clearToast();
    drag = null; annotDrag = null; clearDragGhost();
    S.modal = null; S.confirm = null; S.system = null; S.settingsOpen = false; S.settingsPage = "home";
    S.screen = "game"; S.chatDraft = ""; S.relayDraft = ""; S.relayError = "";
    lastModalFocus = null; lastModalTrigger = null; pendingFocusKey = null; pendingModalFocus = null;
    G = buildGame(Object.assign({ mode: "online" }, o));
    if (o.fresh && G.engine.turn !== G.userColor) {
      G.pending = true;
      if (!G.freeze) scheduleOpponentReply(1100);
    }
    syncDemoTag("game-start");
    render();
  }

  function startLocalGame(opts) {
    const o = opts || {};
    runToken++;
    clearAllTimers();
    clearToast();
    drag = null; annotDrag = null; clearDragGhost();
    S.modal = null; S.confirm = null; S.system = null; S.settingsOpen = false; S.settingsPage = "home";
    S.screen = "game"; S.chatDraft = ""; S.relayDraft = ""; S.relayError = "";
    S.join = { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" };
    lastModalFocus = null; lastModalTrigger = null; pendingFocusKey = null; pendingModalFocus = null;
    G = buildGame({
      mode: "local", moves: o.moves || [], fen: o.fen || null,
      freeze: true, showStartHint: false, orientation: "w"
    });
    syncDemoTag((o.moves && o.moves.length) ? "local-active" : "local-fresh");
    render();
  }

  function finishGame(result) {
    if (!G) return;
    runToken++;
    clearGameTimers();
    G.result = Object.assign({}, result);
    G.pending = false; G.drawOffer = null; G.rematch = null;
    G.promotion = null; G.selected = null; G.legalMoves = [];
    G.freeze = true;
    if (G.viewPly > G.engine.moveHistory.length) G.viewPly = G.engine.moveHistory.length;
    if (G.mode === "online") {
      if (result.base === "Draw agreed" || result.base === "Draw claimed") syncDemoTag("over-draw");
      else if (result.base === "Checkmate" && G.userColor === "w") syncDemoTag("over-mate");
      else if (result.base === "Resignation" && G.userColor === "w") syncDemoTag("over-resign");
      else if (result.base === "Timeout" && G.userColor === "w") syncDemoTag("over-timeout");
    }
    setSr(G.result.reason + ". Game over.");
    playSound("end");
    render();
  }

  function finishIfEngineOver(moverColor) {
    if (!G) return true;
    if (G.engine.isCheckmate()) { finishGame(gameOverResult("Checkmate", moverColor === "w" ? "1-0" : "0-1", moverColor)); return true; }
    if (G.engine.isStalemate()) { finishGame(gameOverResult("Stalemate", "½–½", null)); return true; }
    if (G.engine.isInsufficientMaterial()) { finishGame(gameOverResult("Insufficient material", "½–½", null)); return true; }
    return false;
  }

  function playMoveSound(rec) {
    if (!rec) return;
    if ((rec.san || "").includes("+") || (rec.san || "").includes("#")) playSound("check");
    else if (rec.captured) playSound("capture");
    else playSound("move");
  }

  /* ---------- Moving pieces and scripted opponent ---------- */
  function performHumanMove(from, to, promo) {
    if (!G || !isLive() || G.result) return;
    const turn = G.engine.turn;
    if (G.mode === "online" && turn !== G.userColor) return;
    const cands = G.engine.generateMoves({ legal: true, from: from }).filter((m) => m.to === to);
    const move = promo ? cands.find((m) => m.promotion === promo) : (cands.find((m) => !m.promotion) || cands[0]);
    if (!move) {
      G.selected = null; G.legalMoves = []; G.promotion = null;
      renderBoard();
      return;
    }
    G.freeze = false;
    G.selected = null; G.legalMoves = []; G.promotion = null;
    G.annotations = [];
    const oldLive = G.engine.moveHistory.length;
    const wasLive = G.viewPly === oldLive;
    const rec = G.engine.makeMove(move);
    pushSnapshot();
    if (wasLive) G.viewPly = G.engine.moveHistory.length;
    G.cursor = to;
    if (G.mode === "online") { G.pending = true; G.drawOffer = null; }
    else { G.pending = false; G.drawOffer = null; }
    playMoveSound(rec);
    if (finishIfEngineOver(turn)) return;
    renderGame();
    setSr(rec.san + ". " + sideName(G.engine.turn) + " to move." + (G.engine.inCheck(G.engine.turn) ? " Check." : ""));
    if (G.mode === "online") scheduleOpponentReply(1050);
  }

  function uciOf(move) {
    return sqName(move.from) + sqName(move.to) + (move.promotion || "");
  }

  function chooseOpponentMove(legal) {
    const book = DATA.OPENING_BOOK;
    const oppColor = G.engine.turn;
    const history = G.engine.moveHistory;
    if (history.length === 0) {
      const found = legal.find((m) => book.whiteOpenings.indexOf(uciOf(m)) >= 0);
      if (found) return found;
    }
    if (oppColor === "b" && history.length === 1) {
      const lastUci = uciOf(history[0].move);
      const replies = book.blackReplies[lastUci];
      if (replies) {
        for (const r of replies) {
          const found = legal.find((m) => uciOf(m) === r);
          if (found) return found;
        }
      }
    }
    if (history.length <= 7) {
      const list = oppColor === "w" ? book.whiteGeneral : book.blackGeneral;
      const avail = list.map((u) => legal.find((m) => uciOf(m) === u)).filter(Boolean);
      if (avail.length) return avail[Math.floor(Math.random() * avail.length)];
    }
    return legal[Math.floor(Math.random() * legal.length)];
  }

  function scheduleOpponentReply(delay) {
    if (!G || G.mode !== "online" || G.result) return;
    clearTimer("opponent");
    const tok = runToken;
    const gameRef = G;
    timers.opponent = setTimeout(() => {
      timers.opponent = null;
      if (tok !== runToken || S.screen !== "game" || G !== gameRef || !G || G.result) return;
      if (G.freeze) return;
      if (G.engine.turn === G.userColor) return;
      const legal = G.engine.generateMoves({ legal: true });
      if (!legal.length) return;
      const chosen = chooseOpponentMove(legal);
      const oldLive = G.engine.moveHistory.length;
      const wasLive = G.viewPly === oldLive;
      const rec = G.engine.makeMove(chosen);
      pushSnapshot();
      if (wasLive) G.viewPly = G.engine.moveHistory.length;
      G.pending = false;
      if (wasLive) G.cursor = rec.move.to;
      playMoveSound(rec);
      const mover = rec.turn;
      if (finishIfEngineOver(mover)) return;
      renderGame();
      setSr("Opponent played " + rec.san + ". " + sideName(G.engine.turn) + " to move." + (G.engine.inCheck(G.engine.turn) ? " Check." : ""));
    }, delay);
  }

  /* ---------- Chat ---------- */
  function addChat(who, text) {
    if (!G) return;
    G.chat.push({ who: who, text: text });
    if (G.chat.length > 80) G.chat.shift();
  }

  function refreshLeftPanel() {
    if (!G) return;
    const active = document.activeElement;
    const wasInput = !!(active && active.id === "chat-input");
    const selStart = wasInput ? active.selectionStart : null;
    const selEnd = wasInput ? active.selectionEnd : null;
    renderLeftPanel();
    if (wasInput) {
      const inp = $("#chat-input");
      if (inp) {
        inp.focus({ preventScroll: true });
        try { inp.setSelectionRange(selStart, selEnd); } catch (err) { /* noop */ }
      }
    }
  }

  function sendChat(text, fromQuick) {
    if (!G || S.screen !== "game" || G.mode !== "online" || !G.chatOpen) return;
    const clean = String(text || "").replace(/\s+/g, " ").trim().slice(0, 160);
    if (!clean) return;
    addChat("you", clean);
    S.chatDraft = "";
    refreshLeftPanel();
    playSound("notify");
    if (fromQuick && !G.quickReplied) {
      G.quickReplied = true;
      const tok = runToken;
      const gameRef = G;
      clearTimer("reply");
      timers.reply = setTimeout(() => {
        timers.reply = null;
        if (tok !== runToken || !G || G !== gameRef || S.screen !== "game" || G.mode !== "online" || !G.chatOpen) return;
        let reply = "Good game!";
        if (clean === "Thank you!") reply = "You too!";
        else if (clean === "Bye!") reply = "Bye!";
        else if (clean === "Well played!") reply = "Thanks!";
        else if (clean === "Good game, gotta go!") reply = "GG, take care!";
        addChat("opponent", reply);
        refreshLeftPanel();
        scrollChat();
        playSound("notify");
      }, 950);
    }
  }

  /* ---------- Settings, modal and navigation actions ---------- */
  function openSettings(page) {
    S.settingsOpen = true;
    S.settingsPage = page || "home";
    pendingFocusKey = "flyout:first";
    render();
  }
  function closeSettings(restoreFocus) {
    if (!S.settingsOpen) return;
    S.settingsOpen = false; S.settingsPage = "home"; pendingFocusKey = null;
    render();
    if (restoreFocus) {
      const gb = $("#settings-btn");
      if (gb) gb.focus({ preventScroll: true });
    }
  }

  function openHostModal(trigger) {
    lastModalFocus = document.activeElement;
    lastModalTrigger = trigger || "home-host";
    S.modal = "host"; S.confirm = null;
    S.host = { step: "side", side: "white", code: DATA.ROOM_CODE, copied: false };
    pendingModalFocus = '[data-focus-key="host-side:white"]';
    syncDemoTag("host-side");
    render();
  }
  function openJoinModal(trigger) {
    lastModalFocus = document.activeElement;
    lastModalTrigger = trigger || "home-join";
    S.modal = "join"; S.confirm = null;
    S.join = { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" };
    pendingModalFocus = null;
    syncDemoTag("join-code");
    render();
  }
  function openRelayModal(keepTrigger) {
    if (!keepTrigger) {
      lastModalFocus = document.activeElement;
      const activeAction = document.activeElement && document.activeElement.dataset ? document.activeElement.dataset.action : null;
      lastModalTrigger = activeAction || "open-relay";
    }
    S.modal = "relay"; S.confirm = null;
    S.relayDraft = S.relayAddress; S.relayError = "";
    pendingModalFocus = null;
    render();
  }
  function closeModal(opts) {
    if (!S.modal) return;
    const restore = !opts || opts.restoreFocus !== false;
    clearTimer("host"); clearTimer("join");
    const wasHomeFlow = S.screen === "home" && (S.modal === "host" || S.modal === "join" || S.modal === "relay");
    S.modal = null; S.confirm = null; S.relayDraft = ""; S.relayError = ""; S.join.inlineError = "";
    pendingModalFocus = null;
    if (wasHomeFlow) syncDemoTag("play");
    render();
    if (restore) restoreModalFocus(); else { lastModalFocus = null; lastModalTrigger = null; }
  }
  function requestLeave(next) {
    if (!G || G.result) {
      if (next === "local") startLocalGame({}); else goHome();
      return;
    }
    if (G.mode === "local" && G.engine.moveHistory.length === 0) {
      if (next === "local") startLocalGame({}); else goHome();
      return;
    }
    lastModalFocus = document.activeElement;
    lastModalTrigger = next === "local" ? null : "nav-play";
    S.confirm = { kind: "leave", next: next || "home" };
    S.modal = "leave"; pendingModalFocus = null;
    render();
  }

  function openConfirm(kind, next) {
    lastModalFocus = document.activeElement;
    lastModalTrigger = kind === "resign" ? "resign" : null;
    S.confirm = { kind: kind, next: next || null };
    S.modal = kind; pendingModalFocus = null;
    render();
  }

  /* ---------- Join flow ---------- */
  function joinInputAt(i) { return $('#modal-root [data-join-input="' + i + '"]'); }
  function hideJoinInlineError() {
    const err = $("#join-inline-error");
    if (err) { err.hidden = true; err.innerHTML = ""; }
    $$("#modal-root .code-input").forEach((inp) => inp.classList.remove("invalid"));
  }
  function showJoinInlineError(text, focusFirst) {
    const err = $("#join-inline-error");
    if (err) {
      err.innerHTML = icon("alert", 14) + "<span>" + esc(text) + "</span>";
      err.hidden = false;
    }
    const inputs = $$("#modal-root [data-join-input]");
    let firstEmpty = null;
    inputs.forEach((inp) => {
      const empty = !S.join.code[Number(inp.dataset.joinInput)];
      inp.classList.toggle("invalid", empty);
      if (empty && firstEmpty === null) firstEmpty = inp;
    });
    if (focusFirst && firstEmpty) firstEmpty.focus({ preventScroll: true });
  }
  function handleJoinInput(input) {
    const pos = Number(input.dataset.joinInput);
    const letters = input.value.replace(/[^a-zA-Z0-9]/g, "").toUpperCase();
    input.classList.remove("invalid");
    hideJoinInlineError();
    S.join.inlineError = "";
    if (!letters.length) { S.join.code[pos] = ""; input.value = ""; return; }
    let i = pos;
    for (const ch of letters) {
      if (i > 5) break;
      S.join.code[i] = ch;
      const box = joinInputAt(i);
      if (box) box.value = ch;
      i++;
    }
    const nextIdx = Math.min(5, i);
    const nextBox = joinInputAt(nextIdx);
    if (nextBox) { nextBox.focus({ preventScroll: true }); nextBox.select(); }
    if (i >= 6) { const last = joinInputAt(5); if (last) { last.focus({ preventScroll: true }); last.select(); } }
  }
  function submitJoin() {
    if (S.modal !== "join" || S.join.status !== "entry") return;
    if (S.join.code.some((c) => !c)) {
      S.join.inlineError = "Enter all 6 characters.";
      showJoinInlineError(S.join.inlineError, true);
      return;
    }
    const code = S.join.code.join("").toUpperCase();
    S.join.inlineError = "";
    S.join.status = "connecting";
    pendingModalFocus = null;
    syncDemoTag("join-connecting");
    renderModal();
    const tok = runToken;
    clearTimer("join");
    timers.join = setTimeout(() => {
      timers.join = null;
      if (tok !== runToken || S.modal !== "join" || S.join.status !== "connecting") return;
      resolveJoin(code);
    }, 950);
  }

  function resolveJoin(code) {
    if (code === DATA.DEMO_CODE) {
      S.modal = null; pendingModalFocus = null;
      startOnlineGame({
        userColor: "b", roomCode: code, fresh: true, freeze: false, showStartHint: true,
        firstMoveLeft: 20, clocks: { w: 60, b: 60 }, chat: [{ who: "opponent", text: "Welcome — good luck!" }]
      });
      S.join = { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" };
      showToast("Joined room " + code + ". You play Black.");
      playSound("notify");
      setSr("Joined room " + code + ". You play Black. White moves first.");
      focusBoard();
      return;
    }
    let errType = "not-found";
    if (code === "FULL42") errType = "full";
    else if (code === "GONE99") errType = "expired";
    S.join.status = "error"; S.join.errorType = errType;
    pendingModalFocus = '[data-action="join-try-again"]';
    syncDemoTag(errType === "full" ? "join-full" : errType === "expired" ? "join-expired" : "join-notfound");
    renderModal();
  }

  function saveRelayAddress() {
    const input = $("#relay-input");
    const value = (input ? input.value : S.relayDraft).trim();
    let error = "";
    if (!value) error = "Enter the relay address, for example 127.0.0.1:4747.";
    else {
      const m = value.match(/^([A-Za-z0-9][A-Za-z0-9.\-]*):(\d{1,5})$/);
      if (!m) error = "Use a host and port, like 127.0.0.1:4747.";
      else {
        const port = Number(m[2]);
        if (!(port >= 1 && port <= 65535)) error = "The port must be between 1 and 65535.";
      }
    }
    if (error) {
      S.relayDraft = value; S.relayError = error;
      if (input) { input.classList.add("invalid"); input.setAttribute("aria-invalid", "true"); }
      const errEl = $("#relay-error");
      if (errEl) { errEl.innerHTML = icon("alert", 14) + "<span>" + esc(error) + "</span>"; errEl.hidden = false; }
      if (input) input.focus({ preventScroll: true });
      return;
    }
    S.relayAddress = value; S.relayDraft = ""; S.relayError = "";
    S.relayOnline = true;
    saveSettings();
    const target = lastModalFocus, trigger = lastModalTrigger;
    lastModalFocus = null; lastModalTrigger = null;
    S.modal = null; pendingModalFocus = null;
    if (S.screen === "home") syncDemoTag("play");
    render();
    showToast("Relay address saved.");
    if (focusIfConnected(target)) return;
    let again = null;
    if (trigger) {
      const screen = $(S.screen === "game" ? "#screen-game" : "#screen-home");
      again = (screen && screen.querySelector('[data-action="' + trigger + '"]')) || document.querySelector('#stage [data-action="' + trigger + '"]');
    }
    if (!focusIfConnected(again)) {
      const chip = $("#relay-chip");
      if (chip) chip.focus({ preventScroll: true });
    }
  }

  /* ---------- Game actions ---------- */
  function flipBoard() {
    if (!G) return;
    G.orientation = other(G.orientation);
    G.selected = null; G.legalMoves = []; G.promotion = null;
    renderGame();
    const b = $("#right-rail [data-action=\"flip\"]");
    if (b) b.focus({ preventScroll: true });
    setSr("Board flipped. " + playerInfo(G.orientation).name + " at the bottom.");
  }

  function gotoPly(ply, navId) {
    if (!G) return;
    const total = G.engine.moveHistory.length;
    const target = clamp(ply, 0, total);
    G.viewPly = target;
    G.selected = null; G.legalMoves = []; G.promotion = null;
    renderGame();
    if (navId) {
      const btn = $('#right-rail [data-nav="' + navId + '"]');
      if (btn && btn.getAttribute("aria-disabled") !== "true") btn.focus({ preventScroll: true });
      else {
        const fb = $("#right-rail .move-cell.current") || $('#right-rail [data-action="return-live"]') || $("#right-rail .preview-btn");
        if (fb) fb.focus({ preventScroll: true });
      }
    } else {
      const cur = $("#right-rail .move-cell.current");
      if (cur) cur.focus({ preventScroll: true });
    }
    setSr(target === total ? "Live position." : "Viewing move " + target + " of " + total + ".");
  }

  function returnToLive() {
    if (!G) return;
    G.viewPly = G.engine.moveHistory.length;
    G.selected = null; G.legalMoves = []; G.promotion = null;
    renderGame();
    focusBoard();
    setSr("Live position.");
  }

  function claimDraw() {
    if (!G || G.result || !isLive()) return;
    const reason = G.engine.drawClaimReason();
    if (!reason) return;
    const label = reason === "threefold repetition" ? "Threefold repetition" : "Fifty-move rule";
    finishGame({ base: "Draw claimed", score: "½–½", winner: null, reason: "Draw claimed • " + label });
    const rb = $('#right-rail [data-action="rematch"]');
    if (rb) rb.focus({ preventScroll: true });
  }

  function takeback() {
    if (!G || G.result) return;
    if (G.mode !== "local") { showToast("Takeback is only available in local tables in V1."); return; }
    if (G.engine.moveHistory.length === 0) { showToast("No moves to take back yet."); return; }
    if (G.viewPly !== G.engine.moveHistory.length) G.viewPly = G.engine.moveHistory.length;
    G.engine.undo();
    G.snapshots.pop();
    G.viewPly = G.engine.moveHistory.length;
    G.selected = null; G.legalMoves = []; G.promotion = null;
    G.annotations = []; G.drawOffer = null;
    playSound("move");
    renderGame();
    focusBoard();
    setSr("Move taken back. " + sideName(G.engine.turn) + " to move.");
  }

  function offerOrAgreeDraw() {
    if (!G || G.result || !isLive()) return;
    if (G.drawOffer) return;
    if (G.mode === "local") {
      finishGame(gameOverResult("Draw agreed", "½–½", null));
      return;
    }
    G.freeze = false;
    G.drawOffer = "sent";
    G.pending = false;
    renderGame();
    focusBoard();
    playSound("notify");
    setSr("Draw offer sent. Waiting for opponent.");
    const tok = runToken;
    const gameRef = G;
    clearTimer("draw");
    timers.draw = setTimeout(() => {
      timers.draw = null;
      if (tok !== runToken || !G || G !== gameRef || S.screen !== "game" || G.result || G.drawOffer !== "sent") return;
      G.drawOffer = null;
      renderGame();
      showToast("Opponent declined the draw offer.");
      playSound("notify");
      setSr("Opponent declined the draw offer.");
    }, 1500);
  }

  function acceptDraw() {
    if (!G || G.result || G.drawOffer !== "received") return;
    finishGame(gameOverResult("Draw agreed", "½–½", null));
    const rb = $('#right-rail [data-action="rematch"]');
    if (rb) rb.focus({ preventScroll: true });
  }

  function declineDraw() {
    if (!G || G.drawOffer !== "received") return;
    G.drawOffer = null;
    renderGame();
    focusBoard();
    setSr("Draw offer declined.");
    showToast("Draw declined.");
    playSound("notify");
  }

  function confirmResign() {
    if (!G || G.result) { closeModal(); return; }
    const loser = G.mode === "local" ? G.engine.turn : G.userColor;
    const winner = other(loser);
    S.modal = null; S.confirm = null; pendingModalFocus = null;
    finishGame(gameOverResult("Resignation", winner === "w" ? "1-0" : "0-1", winner));
    const rb = $('#right-rail [data-action="rematch"]');
    if (rb) rb.focus({ preventScroll: true });
  }

  function confirmLeave() {
    const next = S.confirm && S.confirm.next ? S.confirm.next : "home";
    S.modal = null; S.confirm = null; pendingModalFocus = null;
    if (next === "local") { startLocalGame({}); focusBoard(); }
    else { goHome(); focusHomePrimary(); }
  }

  function acceptRematch() {
    if (!G || !G.result || !G.userColor) return;
    const nextColor = other(G.userColor);
    const room = G.roomCode || DATA.ROOM_CODE;
    startOnlineGame({
      userColor: nextColor, roomCode: room, fresh: true, freeze: false,
      showStartHint: true, firstMoveLeft: 20, clocks: { w: 60, b: 60 }, chat: []
    });
    showToast("Rematch on — colors swapped. You play " + sideName(nextColor) + ".");
    playSound("notify");
    focusBoard();
  }

  function requestRematch() {
    if (!G || !G.result || G.rematch) return;
    if (G.mode === "local") { startLocalGame({}); focusBoard(); return; }
    G.rematch = "sent";
    G.freeze = false;
    renderGame();
    const btn = $('#right-rail [data-action="rematch"]');
    if (btn) btn.focus({ preventScroll: true });
    setSr("Rematch offered. Waiting for opponent.");
    const tok = runToken;
    const gameRef = G;
    clearTimer("rematch");
    timers.rematch = setTimeout(() => {
      timers.rematch = null;
      if (tok !== runToken || !G || G !== gameRef || S.screen !== "game" || !G.result || G.rematch !== "sent") return;
      acceptRematch();
    }, 1450);
  }

  function declineRematch() {
    if (!G || G.rematch !== "received") return;
    G.rematch = null;
    renderGame();
    const rb = $('#right-rail [data-action="rematch"]');
    if (rb) rb.focus({ preventScroll: true });
    setSr("Rematch declined.");
    showToast("Rematch declined.");
    playSound("notify");
  }

  function newOpponent() {
    runToken++;
    clearAllTimers();
    clearToast();
    drag = null; annotDrag = null; clearDragGhost();
    G = null; S.screen = "home"; S.confirm = null; S.system = null;
    S.settingsOpen = false; S.settingsPage = "home"; S.chatDraft = "";
    S.modal = "host";
    S.host = { step: "side", side: "white", code: DATA.ROOM_CODE, copied: false };
    lastModalFocus = null;
    lastModalTrigger = null;
    pendingFocusKey = null;
    pendingModalFocus = '[data-focus-key="host-side:white"]';
    syncDemoTag("host-side");
    render();
  }

  function leaveTableFromOver() {
    goHome();
    focusHomePrimary();
  }

  /* ---------- System overlay actions ---------- */
  function systemReconnect() {
    if (!S.system || S.system.busy) return;
    if (S.system.type !== "disconnected" && S.system.type !== "relay-error") return;
    const wasDisconnected = S.system.type === "disconnected";
    S.system.busy = true;
    renderSystem();
    const tok = runToken;
    clearTimer("system");
    timers.system = setTimeout(() => {
      timers.system = null;
      if (tok !== runToken || !S.system || !S.system.busy) return;
      S.relayOnline = true;
      S.system = null;
      if (G && S.screen === "game") {
        G.freeze = false;
        syncDemoTag("game-active");
      } else {
        syncDemoTag("play");
      }
      render();
      showToast(wasDisconnected && G ? "Reconnected — game resumed." : "Relay is reachable again.");
      playSound("notify");
      if (G && S.screen === "game") focusBoard(); else focusHomePrimary();
    }, 950);
  }

  function systemLeave() {
    goHome();
    showToast("Left the table.");
    focusHomePrimary();
  }

  function tick() {
    const now = performance.now();
    const dt = Math.min(0.3, Math.max(0, (now - lastTick) / 1000));
    lastTick = now;
    if (!G || S.screen !== "game" || G.mode !== "online" || G.result) return;
    if (clocksPaused()) { updateClocksUI(); return; }
    const turn = G.engine.turn;
    if (G.clocks[turn] > 0) G.clocks[turn] = Math.max(0, G.clocks[turn] - dt);
    if (G.showStartHint && G.engine.moveHistory.length === 0 && G.firstMoveLeft > 0) {
      G.firstMoveLeft = Math.max(0, G.firstMoveLeft - dt);
    }
    updateClocksUI();
    if (G.clocks[turn] <= 0 && !G.result) {
      const loser = turn, winner = other(turn);
      G.clocks[loser] = 0;
      finishGame(gameOverResult("Timeout", winner === "w" ? "1-0" : "0-1", winner));
    }
  }

  function fitStage() {
    const stage = $("#stage"), viewport = $("#viewport"), bar = $("#demo-bar");
    if (!stage || !viewport) return;
    const barH = bar ? bar.offsetHeight : 0;
    const availW = Math.max(280, window.innerWidth - 20);
    const availH = Math.max(260, window.innerHeight - barH - 30);
    const scale = Math.max(0.2, Math.min(availW / 1280, availH / 800, 1));
    S._scale = scale;
    viewport.style.width = Math.round(1280 * scale) + "px";
    viewport.style.height = Math.round(800 * scale) + "px";
    stage.style.transform = "scale(" + scale + ")";
  }

  /* ---------- Demo states ---------- */
  function applyDemo(id) {
    clearAllTimers();
    runToken++;
    clearToast();
    drag = null; annotDrag = null; clearDragGhost();
    const demoId = DATA.DEMO_ORDER.indexOf(id) >= 0 ? id : "play";
    S.demo = demoId;
    S.screen = "home"; G = null; S.modal = null; S.confirm = null; S.system = null;
    S.settingsOpen = false; S.settingsPage = "home"; S.showAllBoards = false;
    S.relayOnline = true; S.relayDraft = ""; S.relayError = ""; S.chatDraft = "";
    S.host = { step: "side", side: "white", code: DATA.ROOM_CODE, copied: false };
    S.join = { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" };
    lastModalFocus = null; lastModalTrigger = null; pendingFocusKey = null; pendingModalFocus = null;

    const P = DATA.SAMPLE_PGN.moves;
    const seedChat = [{ who: "you", text: "Good luck!" }, { who: "opponent", text: "Have a good game." }];

    switch (demoId) {
      case "play":
        break;
      case "host-side":
        S.modal = "host"; S.host.step = "side"; S.host.side = "white";
        pendingModalFocus = '[data-focus-key="host-side:white"]';
        break;
      case "host-waiting":
        S.modal = "host"; S.host.step = "waiting"; S.host.side = "white";
        pendingModalFocus = '[data-action="host-copy"]';
        break;
      case "host-error":
        S.modal = "host"; S.host.step = "error";
        pendingModalFocus = '[data-action="host-retry"]';
        break;
      case "join-code":
        S.modal = "join"; pendingModalFocus = null;
        break;
      case "join-connecting":
        S.modal = "join"; S.join = { code: DATA.ROOM_CODE.split(""), status: "connecting", errorType: null, inlineError: "" };
        pendingModalFocus = null;
        break;
      case "join-notfound":
        S.modal = "join"; S.join = { code: "Q4T9ZP".split(""), status: "error", errorType: "not-found", inlineError: "" };
        pendingModalFocus = '[data-action="join-try-again"]';
        break;
      case "join-full":
        S.modal = "join"; S.join = { code: "FULL42".split(""), status: "error", errorType: "full", inlineError: "" };
        pendingModalFocus = '[data-action="join-try-again"]';
        break;
      case "join-expired":
        S.modal = "join"; S.join = { code: "GONE99".split(""), status: "error", errorType: "expired", inlineError: "" };
        pendingModalFocus = '[data-action="join-try-again"]';
        break;
      case "local-fresh":
        S.screen = "game";
        G = buildGame({ mode: "local", freeze: true, showStartHint: false });
        break;
      case "local-active":
        S.screen = "game";
        G = buildGame({ mode: "local", moves: ["e4", "e5", "Nf3", "Nc6", "Bb5", "a6"], freeze: true, showStartHint: false });
        break;
      case "game-start":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, clocks: { w: 60, b: 60 }, freeze: false, showStartHint: true, firstMoveLeft: 20 });
        G.pending = false;
        break;
      case "game-active":
        S.screen = "game";
        G = midgameGame({ freeze: false });
        break;
      case "game-selected":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        G.selected = sqIndex("g5");
        G.legalMoves = G.engine.generateMoves({ legal: true, from: G.selected });
        break;
      case "game-pending":
        S.screen = "game";
        G = midgameGame({ freeze: true, clocks: { w: 46.2, b: 39.2 } });
        recordAutoMove("Bxd7+");
        G.pending = true; G.freeze = true; G.viewPly = liveCount();
        break;
      case "game-low":
        S.screen = "game";
        G = midgameGame({ freeze: false, clocks: { w: 7.4, b: 38.6 } });
        break;
      case "game-check":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, moves: P.slice(0, 21), clocks: { w: 55.2, b: 57.6 }, freeze: true });
        break;
      case "game-promotion":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, fen: DATA.PROMOTION_FEN, clocks: { w: 42, b: 39.5 }, freeze: true, showStartHint: false });
        G.selected = sqIndex("a7");
        G.legalMoves = G.engine.generateMoves({ legal: true, from: G.selected });
        G.promotion = { from: G.selected, to: sqIndex("a8"), color: "w" };
        break;
      case "game-annotations":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        G.annotations = [
          { type: "arrow", from: sqIndex("b5"), to: sqIndex("d7") },
          { type: "arrow", from: sqIndex("d1"), to: sqIndex("d8") },
          { type: "arrow", from: sqIndex("b3"), to: sqIndex("b8") },
          { type: "circle", sq: sqIndex("d7") },
          { type: "circle", sq: sqIndex("f6") }
        ];
        break;
      case "game-draw-sent":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        G.drawOffer = "sent";
        break;
      case "game-draw-received":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        G.drawOffer = "received";
        break;
      case "game-claim":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, moves: DATA.CLAIM_SEQUENCE, clocks: { w: 54.2, b: 53.9 }, freeze: true });
        break;
      case "game-chat":
        S.screen = "game";
        G = midgameGame({ freeze: true, chat: [{ who: "you", text: "Good luck!" }, { who: "opponent", text: "Good luck to you too." }, { who: "opponent", text: "Nice opening so far." }] });
        break;
      case "settings-home":
      case "settings-board":
      case "settings-pieces":
      case "settings-theme":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        S.settingsOpen = true;
        S.settingsPage = demoId.slice("settings-".length);
        break;
      case "over-mate":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, moves: P, clocks: { w: 45.2, b: 38.6 }, freeze: true, chat: seedChat.slice() });
        G.result = gameOverResult("Checkmate", "1-0", "w");
        break;
      case "over-resign":
        S.screen = "game";
        G = midgameGame({ freeze: true, chat: seedChat.slice() });
        G.result = gameOverResult("Resignation", "0-1", "b");
        break;
      case "over-timeout":
        S.screen = "game";
        G = midgameGame({ freeze: true, clocks: { w: 0, b: 38.6 }, chat: seedChat.slice() });
        G.result = gameOverResult("Timeout", "0-1", "b");
        break;
      case "over-draw":
        S.screen = "game";
        G = midgameGame({ freeze: true, chat: seedChat.slice() });
        G.result = { base: "Draw agreed", score: "½–½", winner: null, reason: "Draw agreed • Game drawn" };
        break;
      case "over-rematch-wait":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, moves: P, clocks: { w: 45.2, b: 38.6 }, freeze: true, chat: seedChat.slice() });
        G.result = gameOverResult("Checkmate", "1-0", "w");
        G.rematch = "sent";
        break;
      case "over-rematch-in":
        S.screen = "game";
        G = buildGame({ mode: "online", userColor: "w", roomCode: DATA.ROOM_CODE, moves: P, clocks: { w: 45.2, b: 38.6 }, freeze: true, chat: seedChat.slice() });
        G.result = gameOverResult("Checkmate", "1-0", "w");
        G.rematch = "received";
        break;
      case "sys-disconnect":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        S.system = { type: "disconnected", busy: false };
        break;
      case "sys-opponent-left":
        S.screen = "game";
        G = midgameGame({ freeze: true });
        S.system = { type: "opponent-left", busy: false };
        break;
      case "sys-relay-error":
        S.screen = "home"; S.relayOnline = false;
        S.system = { type: "relay-error", busy: false };
        break;
      default:
        break;
    }
    render();
  }

  function stepDemo(dir) {
    const order = DATA.DEMO_ORDER;
    let idx = order.indexOf(S.demo);
    if (idx < 0) idx = 0;
    idx = (idx + dir + order.length) % order.length;
    applyDemo(order[idx]);
  }

  /* ---------- Action dispatch ---------- */
  function handleAction(action, el, e) {
    switch (action) {
      case "nav-play":
        if (S.screen === "game" && G && !G.result && !(G.mode === "local" && G.engine.moveHistory.length === 0)) {
          requestLeave("home");
        } else {
          goHome();
          focusHomePrimary();
        }
        break;
      case "nav-local":
        if (S.screen === "game" && G && !G.result && (G.mode === "online" || G.engine.moveHistory.length > 0)) {
          requestLeave("local");
        } else {
          startLocalGame({});
          focusBoard();
        }
        break;
      case "home-local":
        startLocalGame({});
        focusBoard();
        break;
      case "home-host":
        openHostModal("home-host");
        break;
      case "home-join":
        openJoinModal("home-join");
        break;
      case "relay-copy":
        copyText(S.relayAddress).then((ok) => showToast(ok ? "Relay address copied." : "Copy failed — select the address and copy it manually."));
        break;
      case "open-relay":
        openRelayModal(false);
        break;
      case "toggle-sound":
        pendingFocusKey = el.dataset.focusKey || null;
        S.sound = !S.sound;
        saveSettings();
        if (S.sound) playSound("notify");
        render();
        break;
      case "toggle-settings":
        if (S.settingsOpen) closeSettings(true);
        else openSettings("home");
        break;
      case "close-settings":
        closeSettings(true);
        break;
      case "settings-back": {
        const prev = S.settingsPage;
        S.settingsPage = "home";
        pendingFocusKey = (prev === "board" || prev === "pieces" || prev === "theme") ? "settings:row:" + prev : "flyout:first";
        render();
        break;
      }
      case "settings-page":
        S.settingsPage = el.dataset.page || "home";
        S.showAllBoards = false;
        pendingFocusKey = "flyout:first";
        render();
        break;
      case "toggle-coords":
        pendingFocusKey = el.dataset.focusKey || null;
        S.coordinates = !S.coordinates;
        saveSettings();
        render();
        break;
      case "set-board":
        if (el.dataset.themeId && THEME_BY_ID[el.dataset.themeId]) {
          S.boardTheme = el.dataset.themeId;
          saveSettings();
          pendingFocusKey = "board:" + S.boardTheme;
          render();
        }
        break;
      case "toggle-more-boards":
        S.showAllBoards = !S.showAllBoards;
        pendingFocusKey = "board:more";
        render();
        break;
      case "set-pieces":
        if (el.dataset.setId && PIECE_SETS.some((p) => p.id === el.dataset.setId)) {
          S.pieceSet = el.dataset.setId;
          saveSettings();
          pendingFocusKey = "pieces:" + S.pieceSet;
          render();
        }
        break;
      case "set-theme":
        if (el.dataset.theme === "light" || el.dataset.theme === "dark") {
          S.theme = el.dataset.theme;
          saveSettings();
          pendingFocusKey = "theme:" + S.theme;
          render();
        }
        break;
      case "close-modal":
        if (S.modal === "join") clearTimer("join");
        clearTimer("host");
        closeModal();
        break;
      case "host-side":
        if (S.host.step === "creating") return;
        S.host.side = el.dataset.side || "white";
        pendingModalFocus = '[data-focus-key="host-side:' + S.host.side + '"]';
        renderModal();
        break;
      case "host-create": {
        if (S.host.step === "creating" || S.host.step === "waiting") return;
        S.host.step = "creating"; S.host.copied = false;
        pendingModalFocus = null;
        clearTimer("host");
        renderModal();
        const tok = runToken;
        timers.host = setTimeout(() => {
          timers.host = null;
          if (tok !== runToken || S.modal !== "host" || S.host.step !== "creating") return;
          if (S.relayOnline) {
            S.host.step = "waiting";
            pendingModalFocus = '[data-action="host-copy"]';
            syncDemoTag("host-waiting");
            renderModal();
          } else {
            S.host.step = "error";
            pendingModalFocus = '[data-action="host-retry"]';
            syncDemoTag("host-error");
            renderModal();
          }
        }, 720);
        break;
      }
      case "host-copy": {
        if (S.host.step !== "waiting") return;
        const code = S.host.code;
        copyText(code).then((ok) => {
          if (!ok) { showToast("Copy failed — select the code and copy it manually."); return; }
          if (S.modal !== "host" || S.host.step !== "waiting") return;
          showToast("Room code " + code + " copied.");
          const current = el;
          if (current && current.isConnected) {
            current.classList.add("copied");
            current.innerHTML = icon("check", 16) + "<span>Copied!</span>";
            clearTimer("copy");
            timers.copy = setTimeout(() => {
              timers.copy = null;
              if (current.isConnected) {
                current.classList.remove("copied");
                current.innerHTML = icon("copy", 16) + "<span>Copy code</span>";
              }
            }, 1700);
          }
        });
        break;
      }
      case "host-cancel": {
        const wasWaiting = S.host.step === "waiting";
        clearTimer("host");
        syncDemoTag("play");
        closeModal();
        if (wasWaiting) showToast("Room " + DATA.ROOM_CODE + " closed.");
        break;
      }
      case "host-retry": {
        if (S.host.step === "creating") return;
        S.host.step = "creating"; S.host.copied = false;
        pendingModalFocus = null;
        clearTimer("host");
        renderModal();
        const tok = runToken;
        timers.host = setTimeout(() => {
          timers.host = null;
          if (tok !== runToken || S.modal !== "host" || S.host.step !== "creating") return;
          S.relayOnline = true;
          S.host.step = "waiting";
          pendingModalFocus = '[data-action="host-copy"]';
          syncDemoTag("host-waiting");
          render();
        }, 780);
        break;
      }
      case "host-change-relay":
        clearTimer("host");
        openRelayModal(true);
        break;
      case "join-submit":
        submitJoin();
        break;
      case "join-try-again":
        clearTimer("join");
        S.join = { code: ["", "", "", "", "", ""], status: "entry", errorType: null, inlineError: "" };
        pendingModalFocus = null;
        syncDemoTag("join-code");
        renderModal();
        break;
      case "join-cancel":
        if (S.join.status === "connecting") {
          clearTimer("join");
          S.join.status = "entry"; S.join.errorType = null; S.join.inlineError = "";
          pendingModalFocus = '[data-action="join-submit"]';
          syncDemoTag("join-code");
          renderModal();
        } else {
          closeModal();
        }
        break;
      case "join-back-home":
        closeModal();
        break;
      case "save-relay":
        saveRelayAddress();
        break;
      case "confirm-resign":
        confirmResign();
        break;
      case "confirm-leave":
        confirmLeave();
        break;
      case "promote":
        if (!G || !G.promotion) return;
        {
          const p = G.promotion;
          const pieceType = el.dataset.piece || "q";
          G.promotion = null;
          performHumanMove(p.from, p.to, pieceType);
          if (G && S.screen === "game") focusBoard();
        }
        break;
      case "flip":
        flipBoard();
        break;
      case "nav-first":
        if (G && G.viewPly > 0) gotoPly(0, "first");
        break;
      case "nav-prev":
        if (G && G.viewPly > 0) gotoPly(G.viewPly - 1, "prev");
        break;
      case "nav-next":
        if (G && G.viewPly < G.engine.moveHistory.length) gotoPly(G.viewPly + 1, "next");
        break;
      case "nav-last":
        if (G && G.viewPly < G.engine.moveHistory.length) gotoPly(G.engine.moveHistory.length, "last");
        break;
      case "goto-ply":
        if (G) gotoPly(Number(el.dataset.ply), null);
        break;
      case "return-live":
        returnToLive();
        break;
      case "toggle-chat":
        if (!G || G.mode !== "online") return;
        G.chatOpen = !G.chatOpen;
        renderLeftPanel();
        scrollChat();
        {
          const sw = $('#left-rail [data-action="toggle-chat"]');
          if (sw) sw.focus({ preventScroll: true });
        }
        setSr(G.chatOpen ? "Chat turned on." : "Chat turned off.");
        break;
      case "quick-chat":
        if (!G || !G.chatOpen) return;
        {
          const text = el.dataset.text || "";
          sendChat(text, true);
          const match = $$("#left-rail .quick-btn").find((b) => b.dataset.text === text);
          if (match) match.focus({ preventScroll: true });
        }
        break;
      case "send-chat":
        if (!G || !G.chatOpen) return;
        sendChat(S.chatDraft, false);
        {
          const inp = $("#chat-input");
          if (inp) inp.focus({ preventScroll: true });
        }
        break;
      case "claim-draw":
        claimDraw();
        break;
      case "takeback":
        takeback();
        break;
      case "draw":
        offerOrAgreeDraw();
        break;
      case "accept-draw":
        acceptDraw();
        break;
      case "decline-draw":
        declineDraw();
        break;
      case "resign":
        if (G && !G.result) openConfirm("resign", null);
        break;
      case "rematch":
        requestRematch();
        break;
      case "rematch-accept":
        if (G && G.result && G.rematch === "received") acceptRematch();
        break;
      case "rematch-decline":
        declineRematch();
        break;
      case "new-opponent":
        newOpponent();
        break;
      case "leave-table":
        leaveTableFromOver();
        break;
      case "sys-reconnect":
        systemReconnect();
        break;
      case "sys-leave":
        systemLeave();
        break;
      case "sys-wait":
        S.system = { type: "opponent-waiting", busy: false };
        renderSystem();
        break;
      case "sys-change-relay":
        S.system = null;
        render();
        openRelayModal(true);
        break;
      case "sys-dismiss":
        S.system = null;
        syncDemoTag("play");
        render();
        focusHomePrimary();
        break;
      default:
        break;
    }
  }

  /* ---------- Board pointer and keyboard interaction ---------- */
  function squareFromClient(clientX, clientY) {
    const boardEl = $("#board");
    if (!boardEl || !G) return null;
    const r = boardEl.getBoundingClientRect();
    if (!r.width || !r.height) return null;
    if (clientX < r.left || clientX >= r.right || clientY < r.top || clientY >= r.bottom) return null;
    const x = ((clientX - r.left) / r.width) * 560;
    const y = ((clientY - r.top) / r.height) * 560;
    const dc = Math.floor(x / 70), dr = Math.floor(y / 70);
    if (dc < 0 || dc > 7 || dr < 0 || dr > 7) return null;
    const bottom = G.orientation;
    const c = bottom === "w" ? dc : 7 - dc;
    const row = bottom === "w" ? dr : 7 - dr;
    return row * 8 + c;
  }

  function updateDragGhost(clientX, clientY, piece) {
    const layer = $("#drag-layer");
    const stageEl = $("#stage");
    if (!layer || !stageEl) return;
    let ghost = document.getElementById("drag-ghost");
    if (!ghost) {
      ghost = document.createElement("div");
      ghost.id = "drag-ghost";
      ghost.className = "drag-ghost";
      layer.appendChild(ghost);
    }
    ghost.innerHTML = pieceSvg(piece);
    const sr = stageEl.getBoundingClientRect();
    const sc = S._scale || 1;
    ghost.style.left = ((clientX - sr.left) / sc) + "px";
    ghost.style.top = ((clientY - sr.top) / sc) + "px";
  }

  function onBoardPointerDown(e) {
    if (!G || S.screen !== "game") return;
    if (S.modal || S.system) return;
    if (S.settingsOpen) { closeSettings(false); return; }
    const sq = squareFromClient(e.clientX, e.clientY);
    if (sq === null) return;

    if (G.promotion) {
      if (e.button === 0 && !(e.target.closest && e.target.closest(".promo-btn"))) {
        G.promotion = null; G.selected = null; G.legalMoves = [];
        renderBoard();
        focusBoard();
      }
      return;
    }

    if (e.button === 2) {
      e.preventDefault();
      annotDrag = { from: sq, to: sq, moved: false, pointerId: e.pointerId };
      renderBoard();
      return;
    }
    if (e.button !== 0) return;

    const hadAnnotations = G.annotations.length > 0;
    if (hadAnnotations) G.annotations = [];

    if (!isLive() || G.result) {
      if (hadAnnotations) renderBoard();
      return;
    }
    const turn = G.engine.turn;
    if (G.mode === "online" && turn !== G.userColor) {
      if (hadAnnotations) renderBoard();
      return;
    }
    const snap = currentSnap();

    if (G.selected !== null) {
      const target = G.legalMoves.find((m) => m.to === sq);
      if (target) {
        e.preventDefault();
        if (target.promotion) {
          G.promotion = { from: G.selected, to: sq, color: turn };
          G.legalMoves = G.legalMoves.filter((m) => m.to === sq);
          renderBoard();
          return;
        }
        performHumanMove(G.selected, sq, null);
        return;
      }
    }

    const piece = snap.board[sq];
    if (piece && piece[0] === turn) {
      e.preventDefault();
      const alreadySelected = G.selected === sq;
      G.selected = sq;
      G.legalMoves = G.engine.generateMoves({ legal: true, from: sq });
      G.cursor = sq;
      renderBoard();
      focusBoard();
      drag = {
        from: sq, piece: piece, startX: e.clientX, startY: e.clientY,
        moved: false, hover: null, pointerId: e.pointerId, toggleOff: alreadySelected
      };
      return;
    }

    if (G.selected !== null || hadAnnotations) {
      G.selected = null; G.legalMoves = [];
      renderBoard();
    }
  }

  function onWindowPointerMove(e) {
    if (annotDrag && e.pointerId === annotDrag.pointerId) {
      if (!G) { annotDrag = null; return; }
      let sq = squareFromClient(e.clientX, e.clientY);
      if (sq === null) sq = annotDrag.from;
      if (sq !== annotDrag.to) {
        annotDrag.to = sq;
        annotDrag.moved = sq !== annotDrag.from;
        renderBoard();
      }
      return;
    }
    if (!drag || e.pointerId !== drag.pointerId) return;
    const dx = e.clientX - drag.startX, dy = e.clientY - drag.startY;
    if (!drag.moved && Math.hypot(dx, dy) >= 4) {
      drag.moved = true;
      const src = $('#board .sq[data-sq="' + drag.from + '"]');
      if (src) src.classList.add("dragging-source");
    }
    if (!drag.moved) return;
    updateDragGhost(e.clientX, e.clientY, drag.piece);
    const boardEl = $("#board");
    const sq = squareFromClient(e.clientX, e.clientY);
    if (sq !== drag.hover) {
      if (drag.hover !== null && boardEl) {
        const prev = boardEl.querySelector('.sq[data-sq="' + drag.hover + '"]');
        if (prev) prev.classList.remove("drag-over");
      }
      drag.hover = sq;
      if (sq !== null && G && G.legalMoves.some((m) => m.to === sq) && boardEl) {
        const next = boardEl.querySelector('.sq[data-sq="' + sq + '"]');
        if (next) next.classList.add("drag-over");
      }
    }
  }

  function onWindowPointerUp(e) {
    if (annotDrag && e.pointerId === annotDrag.pointerId) {
      const ad = annotDrag;
      annotDrag = null;
      if (!G) return;
      const upSq = squareFromClient(e.clientX, e.clientY);
      if (upSq !== null) ad.to = upSq;
      if (ad.from === ad.to) {
        const existing = G.annotations.findIndex((a) => a.type === "circle" && a.sq === ad.from);
        if (existing >= 0) G.annotations.splice(existing, 1);
        else G.annotations.push({ type: "circle", sq: ad.from });
      } else if (!G.annotations.some((a) => a.type === "arrow" && a.from === ad.from && a.to === ad.to)) {
        G.annotations.push({ type: "arrow", from: ad.from, to: ad.to });
      }
      renderBoard();
      setSr(G.annotations.length ? "Board annotation added." : "Board annotations cleared.");
      return;
    }
    if (!drag || e.pointerId !== drag.pointerId) return;
    const bd = drag;
    drag = null;
    clearDragGhost();
    if (!G || S.screen !== "game") return;

    if (!bd.moved) {
      if (bd.toggleOff && G.selected === bd.from) {
        G.selected = null; G.legalMoves = [];
        renderBoard();
      }
      return;
    }

    const targetSq = squareFromClient(e.clientX, e.clientY);
    if (targetSq === null || targetSq === bd.from) {
      if (targetSq === null) { G.selected = null; G.legalMoves = []; renderBoard(); }
      return;
    }
    const target = G.legalMoves.find((m) => m.to === targetSq);
    if (!target) {
      G.selected = null; G.legalMoves = [];
      renderBoard();
      return;
    }
    if (target.promotion) {
      G.promotion = { from: bd.from, to: targetSq, color: G.engine.turn };
      G.legalMoves = G.legalMoves.filter((m) => m.to === targetSq);
      renderBoard();
      return;
    }
    performHumanMove(bd.from, targetSq, null);
  }

  function boardInteractive() {
    if (!G || !isLive() || G.result || G.promotion) return false;
    if (G.mode === "online" && G.engine.turn !== G.userColor) return false;
    return true;
  }

  function handleBoardKeyActivate() {
    if (!boardInteractive()) return;
    const sq = G.cursor;
    const snap = currentSnap();
    const piece = snap.board[sq];
    if (G.selected !== null && G.selected !== sq) {
      const target = G.legalMoves.find((m) => m.to === sq);
      if (target) {
        if (target.promotion) {
          G.promotion = { from: G.selected, to: sq, color: G.engine.turn };
          G.legalMoves = G.legalMoves.filter((m) => m.to === sq);
          renderBoard();
          return;
        }
        performHumanMove(G.selected, sq, null);
        return;
      }
    }
    if (piece && piece[0] === G.engine.turn) {
      if (G.selected === sq) {
        G.selected = null; G.legalMoves = [];
      } else {
        G.annotations = [];
        G.selected = sq;
        G.legalMoves = G.engine.generateMoves({ legal: true, from: sq });
      }
      renderBoard();
      return;
    }
    if (G.selected !== null) {
      G.selected = null; G.legalMoves = [];
      renderBoard();
    }
  }

  function onBoardKeyDown(e) {
    if (e.target !== e.currentTarget) return;
    if (!G || S.screen !== "game" || S.modal || S.system || S.settingsOpen) return;
    const key = e.key;
    if (key === "Enter" || key === " " || key === "Spacebar") {
      e.preventDefault();
      handleBoardKeyActivate();
      return;
    }
    if (["ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown"].indexOf(key) < 0) return;
    e.preventDefault();
    const bottom = G.orientation;
    const r = G.cursor >> 3, c = G.cursor & 7;
    let dc = bottom === "w" ? c : 7 - c;
    let dr = bottom === "w" ? r : 7 - r;
    if (key === "ArrowLeft") dc = Math.max(0, dc - 1);
    else if (key === "ArrowRight") dc = Math.min(7, dc + 1);
    else if (key === "ArrowUp") dr = Math.max(0, dr - 1);
    else if (key === "ArrowDown") dr = Math.min(7, dr + 1);
    const nc = bottom === "w" ? dc : 7 - dc;
    const nr = bottom === "w" ? dr : 7 - dr;
    const nextIdx = nr * 8 + nc;
    if (nextIdx !== G.cursor) {
      G.cursor = nextIdx;
      renderBoard();
    }
  }

  /* ---------- DOM event wiring ---------- */
  function onStageClick(e) {
    const target = e.target;
    const actionEl = target && target.closest ? target.closest("[data-action]") : null;
    if (S.settingsOpen && target.closest && !target.closest("#settings-flyout") && !target.closest("#settings-btn")) {
      const wasChat = target.id === "chat-input";
      closeSettings(false);
      if (wasChat) {
        const inp = $("#chat-input");
        if (inp) { inp.focus({ preventScroll: true }); try { inp.setSelectionRange(inp.value.length, inp.value.length); } catch (err) { /* noop */ } }
        return;
      }
      if (!actionEl) return;
    }
    if (!actionEl) return;
    handleAction(actionEl.dataset.action, actionEl, e);
  }

  function onStageInput(e) {
    const t = e.target;
    if (!t) return;
    if (t.id === "chat-input") { S.chatDraft = t.value; return; }
    if (t.matches && t.matches("[data-join-input]")) { handleJoinInput(t); return; }
    if (t.id === "relay-input") { S.relayDraft = t.value; return; }
  }

  function onStageKeydown(e) {
    const t = e.target;
    if (t && t.id === "chat-input" && e.key === "Enter") {
      e.preventDefault();
      if (G && G.mode === "online" && G.chatOpen) {
        const value = t.value;
        sendChat(value, false);
        const inp = $("#chat-input");
        if (inp) inp.focus({ preventScroll: true });
      }
    }
  }

  function onModalKeydown(e) {
    const t = e.target;
    if (!t) return;
    if (t.matches && t.matches("[data-join-input]")) {
      const pos = Number(t.dataset.joinInput);
      if (e.key === "Backspace") {
        if (!t.value && pos > 0) {
          e.preventDefault();
          S.join.code[pos - 1] = "";
          const prev = joinInputAt(pos - 1);
          if (prev) { prev.value = ""; prev.focus({ preventScroll: true }); }
          hideJoinInlineError();
        } else {
          S.join.code[pos] = "";
        }
      } else if (e.key === "ArrowLeft" && pos > 0) {
        e.preventDefault();
        const prev = joinInputAt(pos - 1);
        if (prev) { prev.focus({ preventScroll: true }); prev.select(); }
      } else if (e.key === "ArrowRight" && pos < 5) {
        e.preventDefault();
        const next = joinInputAt(pos + 1);
        if (next) { next.focus({ preventScroll: true }); next.select(); }
      } else if (e.key === "Enter") {
        e.preventDefault();
        submitJoin();
      }
    } else if (t.id === "relay-input" && e.key === "Enter") {
      e.preventDefault();
      const btn = $('#modal-root [data-action="save-relay"]');
      if (btn) btn.click();
    }
  }

  function onModalPaste(e) {
    const t = e.target;
    if (!t || !t.matches || !t.matches("[data-join-input]")) return;
    e.preventDefault();
    const dt = e.clipboardData || window.clipboardData;
    const raw = dt ? dt.getData("text") : "";
    const letters = String(raw || "").replace(/[^a-zA-Z0-9]/g, "").toUpperCase().slice(0, 6);
    if (!letters) return;
    const targetPos = Number(t.dataset.joinInput);
    const start = letters.length === 6 ? 0 : targetPos;
    for (let i = 0; i < letters.length && start + i < 6; i++) S.join.code[start + i] = letters[i];
    for (let i = 0; i < 6; i++) {
      const box = joinInputAt(i);
      if (box) box.value = S.join.code[i];
    }
    hideJoinInlineError();
    const firstEmpty = S.join.code.findIndex((c) => !c);
    const focusIdx = firstEmpty >= 0 ? firstEmpty : 5;
    const box = joinInputAt(focusIdx);
    if (box) { box.focus({ preventScroll: true }); box.select(); }
  }

  function onModalFocusOut(e) {
    const t = e.target;
    if (!t || !t.matches || !t.matches("[data-join-input]")) return;
    setTimeout(() => {
      if (S.modal !== "join" || S.join.status !== "entry") return;
      const active = document.activeElement;
      if (active && active.matches && active.matches("[data-join-input]")) return;
      const any = S.join.code.some((c) => !!c);
      const complete = S.join.code.every((c) => !!c);
      if (any && !complete) {
        S.join.inlineError = "Enter all 6 characters.";
        showJoinInlineError(S.join.inlineError, false);
      }
    }, 0);
  }

  function trapFocus(e) {
    let container = null;
    if (S.modal) container = $("#modal-root");
    else if (S.system) container = $("#system-root");
    if (!container || container.hidden) return;
    const nodes = $$('button:not([disabled]), input:not([disabled]), [href], [tabindex]:not([tabindex="-1"])', container).filter((n) => !n.hidden && n.offsetParent !== null);
    if (!nodes.length) { e.preventDefault(); return; }
    const first = nodes[0], last = nodes[nodes.length - 1];
    const active = document.activeElement;
    if (!container.contains(active)) { e.preventDefault(); first.focus({ preventScroll: true }); return; }
    if (nodes.indexOf(active) < 0) {
      e.preventDefault();
      (e.shiftKey ? last : first).focus({ preventScroll: true });
      return;
    }
    if (e.shiftKey) {
      if (active === first) { e.preventDefault(); last.focus({ preventScroll: true }); }
    } else if (active === last) {
      e.preventDefault(); first.focus({ preventScroll: true });
    }
  }

  function onGlobalKeydown(e) {
    if (e.key === "Escape") {
      if (G && G.promotion && S.screen === "game" && !S.modal && !S.system) {
        G.promotion = null; G.selected = null; G.legalMoves = [];
        renderBoard(); focusBoard();
        e.preventDefault();
        return;
      }
      if (S.modal) {
        e.preventDefault();
        closeModal();
        return;
      }
      if (S.settingsOpen) {
        e.preventDefault();
        closeSettings(true);
        return;
      }
      if (S.system && S.system.type === "relay-error" && !S.system.busy) {
        S.system = null;
        render();
        focusHomePrimary();
        e.preventDefault();
        return;
      }
      if (S.screen === "game" && G && G.selected !== null && !drag) {
        G.selected = null; G.legalMoves = [];
        renderBoard();
        e.preventDefault();
      }
      return;
    }
    if (e.key === "Tab") trapFocus(e);
  }

  function populateDemoSelect() {
    const sel = $("#demo-select");
    if (!sel) return;
    sel.innerHTML = DATA.DEMO_STATES.map((group) =>
      '<optgroup label="' + esc(group.group) + '">' +
      group.items.map((item) => '<option value="' + item.id + '">' + esc(item.label) + "</option>").join("") +
      "</optgroup>"
    ).join("");
  }

  function init() {
    loadSettings();
    populateDemoSelect();

    const stage = $("#stage");
    stage.addEventListener("click", onStageClick);
    stage.addEventListener("input", onStageInput);
    stage.addEventListener("keydown", onStageKeydown);

    const boardEl = $("#board");
    boardEl.addEventListener("pointerdown", onBoardPointerDown);
    boardEl.addEventListener("contextmenu", (e) => e.preventDefault());
    boardEl.addEventListener("keydown", onBoardKeyDown);

    window.addEventListener("pointermove", onWindowPointerMove);
    window.addEventListener("pointerup", onWindowPointerUp);
    window.addEventListener("pointercancel", onWindowPointerUp);
    window.addEventListener("resize", fitStage);
    document.addEventListener("keydown", onGlobalKeydown);

    const modal = $("#modal-root");
    modal.addEventListener("keydown", onModalKeydown);
    modal.addEventListener("paste", onModalPaste);
    modal.addEventListener("focusout", onModalFocusOut);

    const sel = $("#demo-select");
    if (sel) sel.addEventListener("change", () => applyDemo(sel.value));
    const prev = $("#demo-prev"), next = $("#demo-next");
    if (prev) prev.addEventListener("click", () => stepDemo(-1));
    if (next) next.addEventListener("click", () => stepDemo(1));

    fitStage();
    applyDemo("play");
    fitStage();
    lastTick = performance.now();
    setInterval(tick, 100);
    if (document.fonts && document.fonts.ready) {
      document.fonts.ready.then(fitStage).catch(() => {});
    }
  }

  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", init);
  else init();
})();
