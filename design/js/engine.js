/* C-hess prototype — compact chess rules engine.
   Board indexing: 0..63, index = row * 8 + col; row 0 is rank 8, row 7 is rank 1; col 0 is file a. */
(function () {
  "use strict";

  const FILES = "abcdefgh";
  const PROMO = ["q", "r", "b", "n"];
  const KNIGHT_DELTAS = [[-2, -1], [-2, 1], [-1, -2], [-1, 2], [1, -2], [1, 2], [2, -1], [2, 1]];
  const KING_DELTAS = [[-1, -1], [-1, 0], [-1, 1], [0, -1], [0, 1], [1, -1], [1, 0], [1, 1]];
  const BISHOP_DIRS = [[-1, -1], [-1, 1], [1, -1], [1, 1]];
  const ROOK_DIRS = [[-1, 0], [1, 0], [0, -1], [0, 1]];
  const START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

  const rowOf = (sq) => sq >> 3;
  const colOf = (sq) => sq & 7;
  const idx = (row, col) => row * 8 + col;
  const inside = (row, col) => row >= 0 && row < 8 && col >= 0 && col < 8;
  const other = (color) => (color === "w" ? "b" : "w");
  const squareName = (sq) => FILES[colOf(sq)] + String(8 - rowOf(sq));
  const squareIndex = (name) => idx(8 - Number(name[1]), FILES.indexOf(name[0]));

  class ChessGame {
    constructor(fen) {
      this.board = new Array(64).fill(null);
      this.turn = "w";
      this.castling = { wK: false, wQ: false, bK: false, bQ: false };
      this.ep = null;
      this.halfmove = 0;
      this.fullmove = 1;
      this.moveHistory = [];
      this.sans = [];
      this.initialKey = "";
      this._loadFEN(fen || START_FEN);
      this.initialKey = this.positionKey();
    }

    static fromFEN(fen) { return new ChessGame(fen); }
    static fromStart() { return new ChessGame(); }
    static get START_FEN() { return START_FEN; }
    static squareName(sq) { return squareName(sq); }
    static squareIndex(name) { return squareIndex(name); }
    static other(color) { return other(color); }

    _loadFEN(fen) {
      const parts = String(fen).trim().split(/\s+/);
      const rows = parts[0].split("/");
      if (rows.length !== 8) throw new Error("Invalid FEN: " + fen);
      this.board = new Array(64).fill(null);
      for (let r = 0; r < 8; r++) {
        let c = 0;
        for (const ch of rows[r]) {
          if (/\d/.test(ch)) { c += Number(ch); }
          else {
            const color = ch === ch.toUpperCase() ? "w" : "b";
            this.board[idx(r, c)] = color + ch.toLowerCase();
            c++;
          }
        }
      }
      this.turn = parts[1] === "b" ? "b" : "w";
      const cast = parts[2] || "-";
      this.castling = {
        wK: cast.includes("K"), wQ: cast.includes("Q"),
        bK: cast.includes("k"), bQ: cast.includes("q")
      };
      this.ep = parts[3] && parts[3] !== "-" ? squareIndex(parts[3]) : null;
      this.halfmove = parts[4] ? Number(parts[4]) : 0;
      this.fullmove = parts[5] ? Number(parts[5]) : 1;
    }

    clone() {
      const c = new ChessGame(this.toFEN());
      c.moveHistory = this.moveHistory.slice();
      c.sans = this.sans.slice();
      c.initialKey = this.initialKey;
      return c;
    }

    toFEN() {
      let placement = "";
      for (let r = 0; r < 8; r++) {
        let empty = 0;
        for (let c = 0; c < 8; c++) {
          const p = this.board[idx(r, c)];
          if (!p) { empty++; continue; }
          if (empty) { placement += empty; empty = 0; }
          placement += p[0] === "w" ? p[1].toUpperCase() : p[1];
        }
        if (empty) placement += empty;
        if (r < 7) placement += "/";
      }
      const cast = (this.castling.wK ? "K" : "") + (this.castling.wQ ? "Q" : "") + (this.castling.bK ? "k" : "") + (this.castling.bQ ? "q" : "");
      return placement + " " + this.turn + " " + (cast || "-") + " " + (this.ep === null ? "-" : squareName(this.ep)) + " " + this.halfmove + " " + this.fullmove;
    }

    positionKey() {
      return this.board.map((p) => p || ".").join("") + " " + this.turn + " " +
        (this.castling.wK ? "K" : "") + (this.castling.wQ ? "Q" : "") +
        (this.castling.bK ? "k" : "") + (this.castling.bQ ? "q" : "") +
        " " + (this.ep === null ? "-" : squareName(this.ep));
    }

    kingSquare(color) {
      const king = color + "k";
      for (let i = 0; i < 64; i++) if (this.board[i] === king) return i;
      return -1;
    }

    isSquareAttacked(board, sq, byColor) {
      const r = rowOf(sq), c = colOf(sq);
      // Pawns
      const pawnRow = byColor === "w" ? r + 1 : r - 1;
      if (pawnRow >= 0 && pawnRow < 8) {
        const pawn = byColor + "p";
        if (c > 0 && board[idx(pawnRow, c - 1)] === pawn) return true;
        if (c < 7 && board[idx(pawnRow, c + 1)] === pawn) return true;
      }
      // Knights
      const knight = byColor + "n";
      for (const [dr, dc] of KNIGHT_DELTAS) {
        const rr = r + dr, cc = c + dc;
        if (inside(rr, cc) && board[idx(rr, cc)] === knight) return true;
      }
      // King
      const king = byColor + "k";
      for (const [dr, dc] of KING_DELTAS) {
        const rr = r + dr, cc = c + dc;
        if (inside(rr, cc) && board[idx(rr, cc)] === king) return true;
      }
      // Sliding pieces
      for (const [dr, dc] of BISHOP_DIRS) {
        let rr = r + dr, cc = c + dc;
        while (inside(rr, cc)) {
          const p = board[idx(rr, cc)];
          if (p) {
            if (p[0] === byColor && (p[1] === "b" || p[1] === "q")) return true;
            break;
          }
          rr += dr; cc += dc;
        }
      }
      for (const [dr, dc] of ROOK_DIRS) {
        let rr = r + dr, cc = c + dc;
        while (inside(rr, cc)) {
          const p = board[idx(rr, cc)];
          if (p) {
            if (p[0] === byColor && (p[1] === "r" || p[1] === "q")) return true;
            break;
          }
          rr += dr; cc += dc;
        }
      }
      return false;
    }

    inCheck(color) {
      const colorToCheck = color || this.turn;
      const ksq = this.kingSquare(colorToCheck);
      if (ksq < 0) return false;
      return this.isSquareAttacked(this.board, ksq, other(colorToCheck));
    }

    _pseudoMoves(fromSq) {
      const moves = [];
      const board = this.board;
      const us = this.turn;
      const them = other(us);
      const push = (from, to, extra) => {
        const m = { from, to, piece: board[from] };
        if (board[to]) m.captured = board[to];
        if (extra) Object.assign(m, extra);
        moves.push(m);
      };
      const starts = fromSq === null || fromSq === undefined ? Array.from({ length: 64 }, (_, i) => i) : [fromSq];
      for (const from of starts) {
        const p = board[from];
        if (!p || p[0] !== us) continue;
        const r = rowOf(from), c = colOf(from), type = p[1];
        if (type === "p") {
          const dir = us === "w" ? -1 : 1;
          const startRow = us === "w" ? 6 : 1;
          const promoRow = us === "w" ? 0 : 7;
          const one = idx(r + dir, c);
          if (inside(r + dir, c) && !board[one]) {
            if (r + dir === promoRow) {
              for (const pr of PROMO) push(from, one, { promotion: pr, flags: "p" });
            } else {
              push(from, one);
              if (r === startRow && !board[idx(r + 2 * dir, c)]) push(from, idx(r + 2 * dir, c), { flags: "d" });
            }
          }
          for (const dc of [-1, 1]) {
            const rr = r + dir, cc = c + dc;
            if (!inside(rr, cc)) continue;
            const target = idx(rr, cc);
            if (board[target] && board[target][0] === them) {
              if (rr === promoRow) {
                for (const pr of PROMO) push(from, target, { promotion: pr, flags: "p" });
              } else {
                push(from, target);
              }
            } else if (this.ep !== null && target === this.ep) {
              const capSq = idx(r, cc);
              if (board[capSq] === them + "p") push(from, target, { captured: board[capSq], flags: "e" });
            }
          }
        } else if (type === "n" || type === "k") {
          const deltas = type === "n" ? KNIGHT_DELTAS : KING_DELTAS;
          for (const [dr, dc] of deltas) {
            const rr = r + dr, cc = c + dc;
            if (!inside(rr, cc)) continue;
            const target = idx(rr, cc);
            if (!board[target] || board[target][0] === them) push(from, target);
          }
          if (type === "k") {
            const homeRow = us === "w" ? 7 : 0;
            if (from === idx(homeRow, 4) && !this.isSquareAttacked(board, from, them)) {
              const enemy = them;
              if (this.castling[us + "K"] && board[idx(homeRow, 7)] === us + "r" &&
                  !board[idx(homeRow, 5)] && !board[idx(homeRow, 6)] &&
                  !this.isSquareAttacked(board, idx(homeRow, 5), enemy) &&
                  !this.isSquareAttacked(board, idx(homeRow, 6), enemy)) {
                push(from, idx(homeRow, 6), { flags: "k" });
              }
              if (this.castling[us + "Q"] && board[idx(homeRow, 0)] === us + "r" &&
                  !board[idx(homeRow, 1)] && !board[idx(homeRow, 2)] && !board[idx(homeRow, 3)] &&
                  !this.isSquareAttacked(board, idx(homeRow, 3), enemy) &&
                  !this.isSquareAttacked(board, idx(homeRow, 2), enemy)) {
                push(from, idx(homeRow, 2), { flags: "q" });
              }
            }
          }
        } else {
          const dirs = type === "b" ? BISHOP_DIRS : type === "r" ? ROOK_DIRS : BISHOP_DIRS.concat(ROOK_DIRS);
          for (const [dr, dc] of dirs) {
            let rr = r + dr, cc = c + dc;
            while (inside(rr, cc)) {
              const target = idx(rr, cc);
              if (!board[target]) {
                push(from, target);
              } else {
                if (board[target][0] === them) push(from, target);
                break;
              }
              rr += dr; cc += dc;
            }
          }
        }
      }
      return moves;
    }

    _apply(move) {
      const us = this.turn;
      const rec = {
        move,
        turn: this.turn,
        castling: { ...this.castling },
        ep: this.ep,
        halfmove: this.halfmove,
        fullmove: this.fullmove,
        captured: move.captured || null,
        capturedSq: null,
        rookFrom: null,
        rookTo: null,
        promotion: move.promotion || null
      };
      const piece = this.board[move.from];
      this.board[move.from] = null;
      const flags = move.flags || "";
      if (flags.includes("e")) {
        const capSq = idx(rowOf(move.from), colOf(move.to));
        rec.capturedSq = capSq;
        rec.captured = this.board[capSq];
        this.board[capSq] = null;
      } else if (this.board[move.to]) {
        rec.capturedSq = move.to;
        rec.captured = this.board[move.to];
      }
      if (flags.includes("k")) {
        const homeRow = us === "w" ? 7 : 0;
        rec.rookFrom = idx(homeRow, 7); rec.rookTo = idx(homeRow, 5);
        this.board[rec.rookTo] = this.board[rec.rookFrom];
        this.board[rec.rookFrom] = null;
      } else if (flags.includes("q")) {
        const homeRow = us === "w" ? 7 : 0;
        rec.rookFrom = idx(homeRow, 0); rec.rookTo = idx(homeRow, 3);
        this.board[rec.rookTo] = this.board[rec.rookFrom];
        this.board[rec.rookFrom] = null;
      }
      this.board[move.to] = move.promotion ? us + move.promotion : piece;
      // Castling rights
      const type = piece[1];
      if (type === "k") { this.castling[us + "K"] = false; this.castling[us + "Q"] = false; }
      if (type === "r") {
        if (move.from === (us === "w" ? 63 : 7)) this.castling[us + "K"] = false;
        if (move.from === (us === "w" ? 56 : 0)) this.castling[us + "Q"] = false;
      }
      if (rec.captured && rec.captured[1] === "r") {
        const opp = other(us);
        if (move.to === (opp === "w" ? 63 : 7)) this.castling[opp + "K"] = false;
        if (move.to === (opp === "w" ? 56 : 0)) this.castling[opp + "Q"] = false;
      }
      // En passant target
      this.ep = flags.includes("d") ? idx((rowOf(move.from) + rowOf(move.to)) / 2, colOf(move.from)) : null;
      // Halfmove + fullmove
      if (type === "p" || rec.captured) this.halfmove = 0; else this.halfmove++;
      if (us === "b") this.fullmove++;
      this.turn = other(us);
      return rec;
    }

    _revert(rec) {
      const move = rec.move;
      const us = rec.turn;
      this.turn = rec.turn;
      this.castling = { ...rec.castling };
      this.ep = rec.ep;
      this.halfmove = rec.halfmove;
      this.fullmove = rec.fullmove;
      if (rec.rookFrom !== null) {
        this.board[rec.rookFrom] = this.board[rec.rookTo];
        this.board[rec.rookTo] = null;
      }
      const moved = this.board[move.to];
      this.board[move.from] = rec.promotion ? us + "p" : (move.piece || moved);
      this.board[move.to] = null;
      if (rec.capturedSq !== null && rec.captured) this.board[rec.capturedSq] = rec.captured;
    }

    generateMoves(opts) {
      const options = opts || {};
      const legal = options.legal !== false;
      const from = options.from === undefined ? null : options.from;
      const pseudo = this._pseudoMoves(from);
      if (!legal) return pseudo;
      const color = this.turn;
      const out = [];
      for (const m of pseudo) {
        const rec = this._apply(m);
        const bad = this.inCheck(color);
        this._revert(rec);
        if (!bad) out.push(m);
      }
      return out;
    }

    _sanBase(move, legalMoves) {
      const flags = move.flags || "";
      if (flags.includes("k")) return "O-O";
      if (flags.includes("q")) return "O-O-O";
      const type = move.piece[1];
      if (type === "p") {
        let san = "";
        if (move.captured) san += FILES[colOf(move.from)] + "x";
        san += squareName(move.to);
        if (move.promotion) san += "=" + move.promotion.toUpperCase();
        return san;
      }
      let san = type.toUpperCase();
      const others = legalMoves.filter((m) => m !== move && m.piece === move.piece && m.to === move.to);
      if (others.length) {
        const sameFile = others.some((m) => colOf(m.from) === colOf(move.from));
        const sameRank = others.some((m) => rowOf(m.from) === rowOf(move.from));
        if (!sameFile) san += FILES[colOf(move.from)];
        else if (!sameRank) san += String(8 - rowOf(move.from));
        else san += squareName(move.from);
      }
      if (move.captured) san += "x";
      san += squareName(move.to);
      return san;
    }

    moveToSAN(move) {
      const legal = this.generateMoves({ legal: true });
      const base = this._sanBase(move, legal);
      const rec = this._apply(move);
      const opp = this.turn;
      let suffix = "";
      if (this.inCheck(opp)) suffix = this.generateMoves({ legal: true }).length === 0 ? "#" : "+";
      this._revert(rec);
      return base + suffix;
    }

    makeMove(move) {
      const legal = this.generateMoves({ legal: true });
      const chosen = legal.find((m) => m.from === move.from && m.to === move.to &&
        (move.promotion ? m.promotion === move.promotion : true)) || move;
      const base = this._sanBase(chosen, legal);
      const rec = this._apply(chosen);
      const opp = this.turn;
      let suffix = "";
      if (this.inCheck(opp)) suffix = this.generateMoves({ legal: true }).length === 0 ? "#" : "+";
      rec.san = base + suffix;
      rec.key = this.positionKey();
      this.moveHistory.push(rec);
      this.sans.push(rec.san);
      return rec;
    }

    undo() {
      const rec = this.moveHistory.pop();
      if (!rec) return null;
      this.sans.pop();
      this._revert(rec);
      return rec;
    }

    moveFromSAN(san) {
      const clean = String(san).replace(/[!?+#]/g, "").trim();
      const legal = this.generateMoves({ legal: true });
      if (clean === "O-O-O") return legal.find((m) => (m.flags || "").includes("q")) || null;
      if (clean === "O-O") return legal.find((m) => (m.flags || "").includes("k")) || null;
      let promo = null;
      let core = clean;
      const promoMatch = core.match(/=([QRBN])$/);
      if (promoMatch) { promo = promoMatch[1].toLowerCase(); core = core.slice(0, -2); }
      const targetMatch = core.match(/([a-h][1-8])$/);
      if (!targetMatch) return null;
      const to = squareIndex(targetMatch[1]);
      const head = core.slice(0, -2);
      let cands = [];
      const pieceMatch = head.replace(/x$/, "").match(/^([KQRBN])([a-h]?)([1-8]?)$/);
      if (pieceMatch) {
        const type = pieceMatch[1].toLowerCase();
        const fromFile = pieceMatch[2] ? FILES.indexOf(pieceMatch[2]) : null;
        const fromRank = pieceMatch[3] ? Number(pieceMatch[3]) : null;
        cands = legal.filter((m) => m.piece[1] === type && m.to === to &&
          (fromFile === null || colOf(m.from) === fromFile) &&
          (fromRank === null || 8 - rowOf(m.from) === fromRank));
      } else if (head === "" || /^[a-h]x?$/.test(head)) {
        const cap = head.length >= 2 || (head.length === 1 && core.includes("x"));
        const fromFile = /^[a-h]/.test(head) ? FILES.indexOf(head[0]) : null;
        cands = legal.filter((m) => m.piece[1] === "p" && m.to === to &&
          (fromFile === null || colOf(m.from) === fromFile) &&
          (cap ? !!m.captured : !m.captured));
      }
      if (promo) cands = cands.filter((m) => m.promotion === promo);
      return cands[0] || null;
    }

    hasLegalMoves() { return this.generateMoves({ legal: true }).length > 0; }

    isCheckmate() { return this.inCheck(this.turn) && !this.hasLegalMoves(); }
    isStalemate() { return !this.inCheck(this.turn) && !this.hasLegalMoves(); }

    isInsufficientMaterial() {
      const pieces = [];
      for (let i = 0; i < 64; i++) if (this.board[i]) pieces.push(this.board[i]);
      if (pieces.some((p) => p[1] === "p" || p[1] === "r" || p[1] === "q")) return false;
      const minors = pieces.filter((p) => p[1] === "b" || p[1] === "n");
      if (minors.length <= 1) return true;
      if (minors.length === 2 && minors[0][1] === "b" && minors[1][1] === "b") {
        // Same-colored bishops can never mate. Determine bishop square colors from the board.
        const bishopSquares = [];
        for (let i = 0; i < 64; i++) if (this.board[i] && this.board[i][1] === "b") bishopSquares.push(i);
        if (bishopSquares.length === 2) {
          const colorA = (rowOf(bishopSquares[0]) + colOf(bishopSquares[0])) & 1;
          const colorB = (rowOf(bishopSquares[1]) + colOf(bishopSquares[1])) & 1;
          return colorA === colorB;
        }
      }
      return false;
    }

    repetitionCount() {
      const keys = [this.initialKey];
      for (const rec of this.moveHistory) keys.push(rec.key);
      const current = this.positionKey();
      let count = 0;
      for (const k of keys) if (k === current) count++;
      return count;
    }

    drawClaimReason() {
      if (this.repetitionCount() >= 3) return "threefold repetition";
      if (this.halfmove >= 100) return "fifty-move rule";
      return null;
    }

    canClaimDraw() { return this.drawClaimReason() !== null; }

    snapshot() {
      const checkSq = this.inCheck(this.turn) ? this.kingSquare(this.turn) : null;
      const last = this.moveHistory.length ? this.moveHistory[this.moveHistory.length - 1].move : null;
      return {
        board: this.board.slice(),
        turn: this.turn,
        lastMove: last ? { from: last.from, to: last.to, flags: last.flags || "" } : null,
        checkSq,
        ply: this.moveHistory.length
      };
    }
  }

  window.ChessGame = ChessGame;
})();
