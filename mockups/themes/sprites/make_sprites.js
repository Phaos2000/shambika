// Builds the hardware-style panel from separate indexed bitmaps (one 16-colour palette).
// Run: node make_sprites.js   (writes PNGs beside this file; no dependencies)
// Design mockup only; not plug-in code.
'use strict';
const fs = require('fs'), path = require('path'), zlib = require('zlib');
global.window = {};
require('../lcd.js');
const M = global.window.AmbikaMock;

// ---- Palette: index 0 is transparent in sprites. Every entry is used.
const PAL = [
  '#ff00ff', // 0 transparent key
  '#000000', // 1 outline, shadow, shaded side
  '#0a0b0d', // 2 plate
  '#131518', // 3 reflection band, shoulder; key held down
  '#1c1f23', // 4 reflection band, core
  '#272a2e', // 5 body of every knob and key (one plastic, one colour)
  '#474a50', // 6 lit edge
  '#7a7e85', // 7 brightest part of the lit rim
  '#f6f6f2', // 8 legend white
  '#ffffff', // 9 pointer line
  '#0b0f04', // 10 LCD background
  '#1b2607', // 11 LCD unlit dot
  '#b4e61e', // 12 LCD lit dot
  '#3cdc3c', // 13 LED green
  '#f09a1e', // 14 LED orange
  '#d83a2a', // 15 LED red
];
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
const dith = (x, y, frac) => frac * 16 > BAYER[(y & 3) * 4 + (x & 3)] + 0.5;

// ---- Indexed image
function img(w, h, fill) { return { w, h, d: new Uint8Array(w * h).fill(fill || 0) }; }
function set(im, x, y, c) { if (x >= 0 && y >= 0 && x < im.w && y < im.h) im.d[y * im.w + x] = c; }
function rect(im, x, y, w, h, c) { for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) set(im, x + i, y + j, c); }
function blit(dst, src, x, y, sy, sh) {
  sy = sy || 0; sh = sh || src.h;
  for (let j = 0; j < sh; j++) for (let i = 0; i < src.w; i++) {
    const c = src.d[(sy + j) * src.w + i];
    if (c) set(dst, x + i, y + j, c);
  }
}
function scale(src, n) {
  const o = img(src.w * n, src.h * n);
  for (let y = 0; y < o.h; y++) for (let x = 0; x < o.w; x++) o.d[y * o.w + x] = src.d[((y / n) | 0) * src.w + ((x / n) | 0)];
  return o;
}
// ---- PNG writer (8-bit palette, index 0 transparent when alpha is true)
const CRC = (() => { const t = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
function crc(buf) { let c = 0xFFFFFFFF; for (const b of buf) c = CRC[(c ^ b) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; }
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type), data]);
  const cr = Buffer.alloc(4); cr.writeUInt32BE(crc(td));
  return Buffer.concat([len, td, cr]);
}
function save(name, im, alpha) {
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(im.w, 0); ihdr.writeUInt32BE(im.h, 4); ihdr[8] = 8; ihdr[9] = 3;
  const plte = Buffer.from(PAL.flatMap(h => [1, 3, 5].map(i => parseInt(h.substr(i, 2), 16))));
  const raw = Buffer.alloc((im.w + 1) * im.h);
  for (let y = 0; y < im.h; y++) Buffer.from(im.d.buffer, y * im.w, im.w).copy(raw, y * (im.w + 1) + 1);
  const parts = [Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('PLTE', plte)];
  if (alpha) parts.push(chunk('tRNS', Buffer.from([0])));
  parts.push(chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0)));
  fs.writeFileSync(path.join(__dirname, name), Buffer.concat(parts));
}

// ---- Sizes. The theme is drawn at three fixed sizes (user decision): 1x, 1.5x and 2x.
//   1x    drawn here on a 16-pixel unit: straight lines 1 px, 5x7 legends, LCD dots 2 x 2.
//   1.5x  drawn again from the same rules on a 24-pixel unit (not a resample): straight lines 2 px,
//         8x10 legends, LCD dots 3 x 3. Everything curved (knobs, LEDs, screws, logo) is drawn on a grid of
//         2 x 2 pixel blocks, the same block as the 2 px lines, so its steps are as coarse as at 1x.
//   2x    every 1x bitmap with each pixel doubled (exact).
// Files: 1x beside this script, 1.5x in x1.5, 2x in x2.
const COLS = [2, 1, 2, 1, 2], ROWS = [2, 1, 1, 2, 1, 1, 2];   // 5x7 -> 8x10: strokes on the outer and middle lines are 2 px
function build(Z, dir) {
  const big = Z !== 1;
  const q = v => Math.round(v * Z);
  const T = big ? 2 : 1;                       // straight line thickness
  const CS = big ? 2 : 1, CZ = Z / CS;         // curved parts: block size in pixels, and scale in blocks
  const fin = im => CS === 1 ? im : scale(im, CS);
  const FW = big ? 8 : 5, FH = big ? 10 : 7, FA = FW + 1;   // legend glyph size and advance
  const out = (name, im, alpha) => save(path.join(dir, name), im, alpha);
  function glyph(code) {
    const g = M.glyph(code);
    if (!big) return g;
    const o = [];
    for (let r = 0; r < 7; r++) { const row = []; for (let c = 0; c < 5; c++) for (let i = 0; i < COLS[c]; i++) row.push(g[r][c]); for (let i = 0; i < ROWS[r]; i++) o.push(row); }
    return o;
  }
  function text(im, str, x, y, c, align) {
    const w = str.length * FA - 1;
    if (align === 'c') x -= w >> 1;
    for (let k = 0; k < str.length; k++) {
      const g = glyph(str.charCodeAt(k));
      for (let r = 0; r < FH; r++) for (let n = 0; n < FW; n++) if (g[r][n]) set(im, x + k * FA + n, y + r, c);
    }
  }

  const U = q(16);                    // one grid unit in pixels (4.445 mm)
  const W = 68 * U, H = 42 * U;       // 1088 x 672 at 1x

  // Plate: flat black acrylic. No reflection is drawn on it (bands and a glint were tried and dropped,
  // user decision). The gloss is carried by the hard lit and shadow edges of the knobs and keys.
  function plate() {
    const p = img(W, H, 2);
    rect(p, 0, 0, W, T, 6); rect(p, 0, 0, T, H, 6);                 // lit edge, top and left
    rect(p, 0, H - T, W, T, 1); rect(p, W - T, 0, T, H, 1);         // dark edge, bottom and right
    return p;
  }

  // Knob (sizes at 1x): 48 x 48 frame, disc 40 across centred in the frame. Shadow 2 px down, outline,
  // one body tone, a hard lit rim on the upper left, a hard black crescent on the lower right. No dither.
  // White pointer from the centre. The data knob is the same disc, so its circumference is the same.
  const KN = q(48), FRAMES = 31;
  function knobRaw(v, pointer) {            // in blocks
    const Z = CZ, KN = q(48) / CS, KC = (KN - 1) / 2, KR = 20 * Z;
    const k = img(KN, KN);
    const ang = (-135 + 270 * v) * Math.PI / 180, ux = Math.sin(ang), uy = -Math.cos(ang);
    for (let y = 0; y < KN; y++) for (let x = 0; x < KN; x++) {
      const dx = x - KC, dy = y - KC, d = Math.hypot(dx, dy);
      let col = 0;
      if (Math.hypot(dx, dy - 2 * Z) <= KR) col = 1;                // shadow
      if (d <= KR) {
        col = 1;
        if (d <= KR - 1) {
          const lit = (-dx - dy) / (d * 1.4142 || 1);               // 1 = upper left, -1 = lower right
          col = 5;
          if (d > KR - 2 && lit > 0.45) col = lit > 0.85 ? 7 : 6;   // lit rim
          if (Math.hypot(dx + 2.5 * Z, dy + 2.5 * Z) > KR - 1.5 * Z) col = 1;   // shaded side, hard edge
        }
        if (pointer) {
          const t = dx * ux + dy * uy, n = Math.abs(dx * uy - dy * ux);
          if (t >= 0 && t <= KR - 2 && n < 1.1 * Z) col = 9;
        }
      }
      k.d[y * KN + x] = col;
    }
    return k;
  }
  const knobFrame = (v, pointer) => fin(knobRaw(v, pointer));
  // Data knob (endless encoder). On the hardware it is a plain smooth black cylinder with a flat top:
  // no pointer, no grip, no dimple. Same disc as the other knobs; the only extra is the thin edge of the
  // flat top (lit upper left, dark lower right). The ring is centred on the visible face, which sits
  // 1.5 px (at 1x) up and left of the disc centre because the black crescent covers the lower right.
  function dataKnob() {
    const Z = CZ, KN = q(48) / CS, KC = (KN - 1) / 2, k = knobRaw(0, false), rTop = 14 * Z, FC = KC - 1.5 * Z;
    for (let y = 0; y < KN; y++) for (let x = 0; x < KN; x++) {
      const dx = x - FC, dy = y - FC, d = Math.hypot(dx, dy);
      if (Math.abs(d - rTop) < 0.55) k.d[y * KN + x] = (-dx - dy) > 0 ? 6 : 1;
    }
    return fin(k);
  }
  function knobStrip() {
    const s = img(KN, KN * FRAMES);
    for (let i = 0; i < FRAMES; i++) blit(s, knobFrame(i / (FRAMES - 1), true), 0, i * KN);
    return s;
  }

  // Key (1x): 32 x 16 flat rectangular cap in the knob body tone, with the same lit edge (top, left) and
  // black edge (bottom, right). Down: one line lower, darker face, no shadow.
  const KW = q(32), KH = q(16), KS = q(2);
  function key(down) {
    const k = img(KW, KH + KS), o = down ? T : 0;
    if (!down) rect(k, T, KS, KW - 2 * T, KH, 1);                    // shadow
    rect(k, 0, o, KW, KH, 1);
    rect(k, T, o + T, KW - 2 * T, KH - 2 * T, down ? 3 : 5);
    if (!down) { rect(k, T, T, KW - 2 * T, T, 6); rect(k, T, T, T, KH - 2 * T, 6); rect(k, T, T, q(8), T, 7); }
    return k;
  }

  // Logo: drawn on a 112 x 16 letter grid, enlarged 1.5 times per panel unit so it is the same share of
  // the panel at every size: 168 x 24 at 1x (3 px pen, 12 x 12 lotus quadrant), 252 x 36 at 1.5x (4 px pen,
  // 18 x 18 quadrant), and 336 x 48 at 2x by doubling.
  // Letter grid at 1x: cap top row 0, x-height row 7, baseline row 14.
  function logo() {
    const lz = big ? 1.125 : 1.5, P = big ? 2 : 3, MK = 16 * lz;   // at 1.5x in 2 px blocks: 126 x 18 blocks
    const l = img(112 * lz, MK);
    // Mark: light box, dark eight-petalled lotus seen from above (the plan of Shambhala), light centre.
    // Drawn by hand as one quadrant (top left) and mirrored both ways: 8 x 8 at 1x, 12 x 12 at 1.5x.
    rect(l, 0, 0, MK, MK, 8);
    const Q = big ? [
      '.........',
      '........#',
      '..##...##',
      '..###..##',
      '...###.##',
      '....##..#',
      '.........',
      '..###....',
      '.#####...',
    ] : [
      '............',
      '...........#',
      '..........##',
      '...##....###',
      '...###...###',
      '....###..###',
      '.....###.###',
      '......##..##',
      '...........#',
      '...####.....',
      '..######....',
      '.########...',
    ];
    const m = MK - 1;
    Q.forEach((row, y) => [...row].forEach((ch, x) => { if (ch === '#') for (const [px, py] of [[x, y], [m - x, y], [x, m - y], [m - x, m - y]]) set(l, px, py, 2); }));
    // Wordmark: built from whole-pixel bars and exact circle rings (bowls are circles, arches half circles, echoing the lotus), so every
    // letter has the same stroke, the same corner and mirror-symmetric bowls. Cap height = mark height,
    // x-height = half of it.
    const H = MK, xh = H / 2, W = xh, Wm = big ? 8 : 10, G = P, top = H - xh;
    const inRR = (px, py, x, y, w, h, rr) => {
      if (px < x || py < y || px >= x + w || py >= y + h) return false;
      if (rr <= 0) return true;
      const cx = Math.max(x + rr, Math.min(x + w - rr, px + 0.5)), cy = Math.max(y + rr, Math.min(y + h - rr, py + 0.5));
      return Math.hypot(px + 0.5 - cx, py + 0.5 - cy) <= rr;
    };
    const ring = (x, y, w, h, keep) => {
      const rr = Math.min(w, h) / 2;   // full round: a square box gives a circle, a tall one an arch on legs
      for (let py = Math.max(y, 0); py < Math.min(y + h, H); py++) for (let px = x; px < x + w; px++)
        if (inRR(px, py, x, y, w, h, rr) && !inRR(px, py, x + P, y + P, w - 2 * P, h - 2 * P, rr - P) && (!keep || keep(px, py))) set(l, px, py, 8);
    };
    const bar = (x, y, w, h) => rect(l, x, y, w, h, 8);
    const arch = (ax, w) => ring(ax, top, w, xh + w);
    let x = MK + xh;
    { // S: two equal rings, the lower one the upper turned half round (point symmetric); each terminal is a full quarter circle
      const a = (H + P) >> 1, m2 = x + W / 2, hk = Math.ceil(W / 2);
      ring(x, 0, W, a, (px, py) => px < m2 || py < hk);
      ring(x, H - a, W, a, (px, py) => px >= m2 || py >= H - hk); x += W + G;
    }
    bar(x, 0, P, H); arch(x, W); x += W + G;                                   // h
    const letterA = () => { ring(x, top, W, xh); bar(x + W - P, top, P, xh); x += W + G; };
    letterA();
    bar(x, top, P, xh); arch(x, Wm); arch(x + Wm - P, Wm); x += 2 * Wm - P + G; // m
    bar(x, 0, P, H); ring(x, top, W, xh); x += W + G;                          // b
    bar(x, top, P, xh); bar(x, top - 2 * P, P, P); x += P + G;                 // i
    { // k: stem and two 45 degree arms meeting at half x-height
      bar(x, 0, P, H); const ym = H - Math.floor(xh / 2), n = ym - top;
      for (let i = 0; i < n; i++) { bar(x + P + i, ym - 1 - i, P + 1, 1); if (ym + i < H) bar(x + P + i, ym + i, P + 1, 1); }
      x += 2 * P + n + G;
    }
    letterA();
    return fin(l);
  }

  // Legend plate for a key: white block, dark letters, PAD of white on every side of the text.
  // cx is the middle pixel of the text; y is the top row of the text.
  const PAD = q(2);
  function label(im, str, cx, y) {
    const tw = str.length * FA - 1, x0 = cx - (tw >> 1) - PAD;
    rect(im, x0, y - PAD, tw + 2 * PAD, FH + 2 * PAD, 8);
    text(im, str, x0 + PAD, y, 2);
  }

  // LED (1x): 8 x 8, flat colour, one specular pixel. No glow.
  const LD = q(8);
  function led(col) {
    const Z = CZ, N = LD / CS, l = img(N, N), c = (N - 1) / 2;
    for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
      const d = Math.hypot(x - c, y - c);
      if (d <= 3.9 * Z) l.d[y * N + x] = d > 3.9 * Z - 1 ? 1 : col;
    }
    rect(l, big ? 2 : 3, big ? 1 : 2, 1, 1, col === 4 ? 6 : 9);
    return fin(l);
  }

  const SC = q(16);
  function screw() {
    const Z = CZ, N = SC / CS, s = img(N, N), c = (N - 1) / 2, R = 7.6 * Z;
    for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
      const d = Math.hypot(x - c, y - c);
      if (d <= R) s.d[y * N + x] = d > R - 1.2 ? 1 : (d > R - 2.2 && x + y < 14 * Z ? 6 : 5);
    }
    rect(s, 4 * Z, N / 2 - 1, 8 * Z, 2, 1); rect(s, N / 2 - 1, 4 * Z, 2, 8 * Z, 1);
    return fin(s);
  }

  // LCD module (1x), recessed behind the plate: bezel 624 x 80 (39 x 5 units, knob columns 3 to 12),
  // glass 592 x 48 with a 16 px border all round, 40 x 2 characters of 5 x 8 dots, dot 2 x 2, character
  // pitch 14 x 22. At 1.5x: dot 3 x 3, pitch 21 x 32. Dark edges top and left, lit edges bottom and
  // right (a recess, the opposite of the knobs and keys).
  const DOT = big ? 3 : 2, CH_PX = 7 * DOT, CH_PY = big ? 32 : 22, BZ = U;
  const LCD_W = 39 * U, LCD_H = 5 * U, TX = (LCD_W - (39 * CH_PX + 5 * DOT)) / 2, TY = (LCD_H - (CH_PY + 8 * DOT)) / 2;
  function lcd(lines) {
    const l = img(LCD_W, LCD_H, 3);
    rect(l, 0, 0, LCD_W, T, 1); rect(l, 0, 0, T, LCD_H, 1);
    rect(l, 0, LCD_H - T, LCD_W, T, 6); rect(l, LCD_W - T, 0, T, LCD_H, 6);
    rect(l, BZ - T, BZ - T, LCD_W - 2 * BZ + 2 * T, LCD_H - 2 * BZ + 2 * T, 1);   // dark top and left of the glass
    rect(l, BZ, BZ, LCD_W - 2 * BZ + T, LCD_H - 2 * BZ + T, 6);                   // lit bottom and right
    rect(l, BZ, BZ, LCD_W - 2 * BZ, LCD_H - 2 * BZ, 10);
    for (let r = 0; r < 2; r++) for (let ch = 0; ch < 40; ch++) {
      const g = M.glyph(lines ? (lines[r].charCodeAt(ch) || 32) : 32);
      for (let y = 0; y < 8; y++) for (let x = 0; x < 5; x++)
        rect(l, TX + ch * CH_PX + x * DOT, TY + r * CH_PY + y * DOT, DOT, DOT, g[y][x] ? 12 : 11);
    }
    return l;
  }

  function font() {
    const s = img(96 * FA, FH + 1);
    for (let i = 0; i < 96; i++) text(s, String.fromCharCode(32 + i), i * FA, 0, 8);
    return s;
  }

  // ---- Build the separate bitmaps
  const S = {
    plate: plate(), knob: knobStrip(), knobData: dataKnob(),
    key: key(false), keyDown: key(true),
    ledOff: led(4), ledGreen: led(13), ledOrange: led(14), ledRed: led(15),
    screw: screw(), logo: logo(), lcd: lcd(null), font: font(),
  };
  // Check: the data knob covers exactly the same pixels as an ordinary knob (same circumference).
  for (let i = 0; i < KN * KN; i++) if (!S.knobData.d[i] !== !S.knob.d[i]) throw new Error('data knob outline differs from knob');
  const sw = img(16 * 16, 16); for (let i = 0; i < 16; i++) rect(sw, i * 16, 0, 16, 16, i);

  // ---- Compose the panel from the bitmaps
  const colX = i => (4 + 4 * i) * U, rowY = r => (14 + 8 * r) * U, LCD_CY = 6 * U;
  const RULE = 2 * U;                 // rule sits 2 units above a control row's centre line
  const HK = KN / 2;                  // half a knob frame: sections overhang their end columns by this
  const head = (p, title, x0, x1, y) => { rect(p, x0, y, x1 - x0, T, 8); text(p, title, x0, y - q(3) - FH, 8); };

  function panel() {
    const p = img(W, H); p.d.set(S.plate.d);
    const e = q(8), f = q(24);
    for (const [x, y] of [[e, e], [W / 2 - e, e], [W - f, e], [e, H - f], [W / 2 - e, H - f], [W - f, H - f]]) blit(p, S.screw, x, y);
    // Top band: three blocks of equal height (the LCD bezel). Left and right blocks are both three knob
    // columns wide and both one unit from the LCD (1x: 40..216, 232..856, 872..1048).
    const TOP = LCD_CY - LCD_H / 2, HEAD = TOP - q(8);
    blit(p, lcd(M.PAGES.osc.lines), colX(3) - HK, TOP);
    // Left block: PART. Two columns of three; each cell is LED, gap, key, gap, number plate.
    const PX = colX(0) - HK;
    head(p, 'PART', PX, colX(2) + HK, HEAD);
    for (let n = 0; n < 6; n++) {
      const x = PX + (n % 2) * 6 * U, y = LCD_CY + ((n / 2 | 0) - 1) * 2 * U;
      blit(p, n === 0 ? S.ledGreen : (n === 1 || n === 2 ? S.ledOrange : S.ledOff), x, y - LD / 2);
      blit(p, n === 0 ? S.keyDown : S.key, x + U, y - KH / 2);
      label(p, String(n + 1), x + q(60), y - (FH >> 1));
    }
    // Right block: the logo stands where a section title would, over the same rule; data knob on the
    // block's centre column.
    const RX = colX(13) - HK;
    rect(p, RX, HEAD, colX(15) + HK - RX, T, 8);
    blit(p, S.logo, RX, HEAD - q(4) - S.logo.h);
    blit(p, S.knobData, colX(14) - HK, LCD_CY - HK);
    text(p, 'DATA', colX(14), LCD_CY + 2 * U, 8, 'c');

    let seed = 7;
    for (const sec of SECTIONS) {
      const y = rowY(sec.row), n = sec.span || sec.k.length;
      head(p, sec.title, colX(sec.col) - HK, colX(sec.col + n - 1) + HK, y - RULE);
      sec.k.forEach((name, i) => {
        seed = (seed * 73 + 41) % 101;
        blit(p, S.knob, colX(sec.col + i) - HK, y - HK, Math.round(seed / 100 * (FRAMES - 1)) * KN, KN);
        text(p, name, colX(sec.col + i), y + 2 * U, 8, 'c');
      });
    }
    // Keys: LED, gap, key (top on the row centre line), legend plate on the same line as the knob legends.
    const y3 = rowY(3);
    for (const sec of KEYS) {
      head(p, sec.title, colX(sec.col) - HK, colX(sec.col + sec.k.length - 1) + HK, y3 - RULE);
      sec.k.forEach((name, i) => {
        const x = colX(sec.col + i), on = sec.col === 8 && i === 0;
        blit(p, on ? S.ledGreen : S.ledOff, x - LD / 2, y3 - U);
        blit(p, on ? S.keyDown : S.key, x - KW / 2, y3);
        label(p, name, x, y3 + 2 * U);
      });
    }
    return p;
  }

  // ---- Contact sheet of the separate bitmaps, enlarged 4 times
  function sheet() {
    const sh = img(q(560), q(80), 2); let cx = q(8);
    for (const fr of [0, 8, 15, 23, 30]) { blit(sh, S.knob, cx, q(8), fr * KN, KN); cx += q(56); }
    blit(sh, S.knobData, cx, q(8)); cx += q(56);
    for (const k of [S.key, S.keyDown]) { blit(sh, k, cx, q(8)); cx += q(40); }
    cx = q(8); for (const l of [S.ledOff, S.ledGreen, S.ledOrange, S.ledRed]) { blit(sh, l, cx, q(64)); cx += q(16); }
    blit(sh, S.screw, cx + q(8), q(60));
    blit(sh, S.logo, q(112), q(52));
    blit(sh, sw, q(296) + (big ? 40 : 0), q(60) + (big ? 4 : 0));
    return scale(sh, 4);
  }

  const files = {
    'plate.png': [S.plate, false], 'knob.png': [S.knob, true], 'knob-data.png': [S.knobData, true],
    'key.png': [S.key, true], 'key-down.png': [S.keyDown, true],
    'led-off.png': [S.ledOff, true], 'led-green.png': [S.ledGreen, true], 'led-orange.png': [S.ledOrange, true], 'led-red.png': [S.ledRed, true],
    'screw.png': [S.screw, true], 'logo.png': [S.logo, true], 'lcd.png': [S.lcd, false], 'font.png': [S.font, true],
    'palette.png': [sw, false], 'panel.png': [panel(), false], 'sheet.png': [sheet(), false],
  };
  for (const [name, [im, alpha]] of Object.entries(files)) out(name, im, alpha);
  console.log('ok ' + Z + 'x: ' + Object.keys(S).length + ' sprites, panel ' + W + 'x' + H);
  return files;
}

// Knob sections. The three envelope sections all start at column 0 or 7, so ATTACK lines up down the panel.
const SECTIONS = [
  { row: 0, col: 0, title: 'OSC 1', k: ['SHAPE', 'PARAM', 'RANGE', 'TUNE'] },
  { row: 0, col: 4, title: 'OSC 2', k: ['SHAPE', 'PARAM', 'RANGE', 'TUNE'] },
  { row: 0, col: 8, title: 'MIXER', k: ['BALANCE', 'XMOD', 'AMOUNT', 'SUB', 'SUB LVL', 'NOISE', 'FUZZ', 'CRUSH'] },
  { row: 1, col: 0, title: 'FILTER', k: ['CUTOFF', 'RESO', 'MODE', 'MODEL', 'VARIANT', 'ENV 2', 'LFO 2'] },
  { row: 1, col: 7, title: 'ENVELOPE 1 + LFO 1', k: ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE', 'SHAPE', 'RATE', 'SYNC'] },
  { row: 1, col: 14, title: 'VOICE LFO', k: ['SHAPE', 'RATE'] },
  { row: 2, col: 0, title: 'ENVELOPE 2 + LFO 2', k: ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE', 'SHAPE', 'RATE', 'SYNC'] },
  { row: 2, col: 7, title: 'ENVELOPE 3 + LFO 3', k: ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE', 'SHAPE', 'RATE', 'SYNC'] },
  { row: 2, col: 14, span: 2, title: 'OUT', k: ['VOLUME'] },
  { row: 3, col: 0, title: 'PART SETUP', k: ['VOICING', 'LEGATO', 'VOLUME', 'PAN', 'GLIDE', 'OCTAVE', 'TUNE', 'SPREAD'] },
];
// Key sections in knob row 3: one title per rule, as the knob sections.
const KEYS = [
  { col: 8, title: 'PAGE', k: ['SYNTH', 'MOD', 'SEQ', 'MULTI', 'EXTRAS', 'OPTIONS'] },
  { col: 14, title: 'PROGRAM', k: ['LIBRARY', 'SAVE'] },
];

for (const d of ['x1.5', 'x2', 'examples']) fs.mkdirSync(path.join(__dirname, d), { recursive: true });
const one = build(1, '.');
const half = build(1.5, 'x1.5');
for (const [name, [im, alpha]] of Object.entries(one)) if (name !== 'sheet.png') save(path.join('x2', name), scale(im, 2), alpha);
console.log('ok 2x: every 1x bitmap pixel-doubled');
// True-pixel examples: the same corner of the panel (logo, data knob, mixer) cut from the 1x and the 1.5x
// panel with no enlargement, small enough to be shown one pixel per pixel.
const crop = (im, x, y, w, h) => { const c = img(w, h); for (let r = 0; r < h; r++) c.d.set(im.d.subarray((y + r) * im.w + x, (y + r) * im.w + x + w), r * w); return c; };
save(path.join('examples', 'true-1x.png'), crop(one['panel.png'][0], 592, 0, 496, 288), false);
save(path.join('examples', 'true-1.5x.png'), crop(half['panel.png'][0], 888, 0, 744, 432), false);
console.log('ok examples: 496x288 and 744x432');
