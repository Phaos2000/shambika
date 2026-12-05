// Panel-layout review mockups: every hardware page redrawn on one grid with the real sprites,
// font, palette and LCD (cropped from today's renders). Design mockups only; not plug-in code.
// Usage: node mk.js            -> mockups\<page>-1x.png and <page>-0p75x.png
'use strict';
const P = require('./pl.js'), path = require('path');
const OUT = path.join(P.REPO, 'docs/review/panel-layout/mockups');
const CUR = path.join(P.REPO, 'docs/review/panel-layout/current/hardware');
const I = P.INK;

// ---------- the grid: 1008 x 648, 16 columns of 60, 5 rows of 120, 24 px margin all round
const W = 1008, H = 648, E = k => 24 + 60 * k, T = r => 24 + 120 * r;
const CX = c => E(c) + 30, CY = r => T(r) + 60;           // control line: column centre, row line
let im, STYLE = 'band';                                     // 'band' (4 px gutter, filled title band) or 'rule' (shared walls, open title over a rule)

function base() {
  im = P.canvas(W, H, I[2]);
  P.frame(im, 0, 0, W, H, I[6]);
  for (const [x, y] of [[4, 4], [496, 4], [988, 4], [4, 628], [496, 628], [988, 628]]) P.blit(im, P.S.screw, x, y);
}
// A module: columns c0..c0+n-1, rows r0..r0+m-1. Returns its inner box.
function mod(title, c0, n, r0, m = 1, opt = {}) {
  let x, y, w, h;
  if (STYLE === 'band') { x = E(c0) + 2; y = T(r0) + 2; w = 60 * n - 4; h = 120 * m - 4; }
  else { x = E(c0); y = T(r0); w = 60 * n + 1; h = 120 * m + 1; }
  if (opt.fill !== undefined) P.fill(im, x + 1, y + 1, w - 2, h - 2, I[opt.fill]);
  P.frame(im, x, y, w, h, I[7]);
  if (title !== null) {
    if (STYLE === 'band') P.fill(im, x + 1, y + 1, w - 2, 15, I[6]);
    else P.fill(im, x + 1, y + 16, w - 2, 1, I[7]);
    const parts = Array.isArray(title) ? title : [[title, c0]];
    for (const [t, c] of parts) P.text(im, t, Math.max(x, E(c) + 2) + 6, y + 5, I[8]);
  }
  return { x, y, w, h, top: y + 17 };
}
const label = (s, cx, y, ink = 8) => P.text(im, s, cx, y, I[ink], { centre: true });
function knob(c, r, name, v = 0.5) { P.knob(im, CX(c), CY(r), v); label(name, CX(c), CY(r) + 32); }
function plate(s, cx, y, inv = true) {            // the key caption plate: ink 8 block, ink 2 letters
  const w = P.textW(s) + 4, x = cx - Math.floor(w / 2);
  P.fill(im, x, y, w, 11, I[inv ? 8 : 3]); P.text(im, s, x + 2, y + 2, I[inv ? 2 : 8]);
}
function key(cx, cy, name, led = null, down = false) {
  if (led) P.blit(im, P.S['led' + led], cx - 4, cy - 16);
  P.blit(im, down ? P.S.keydown : P.S.key, cx - 16, cy);
  if (name) plate(name, cx, cy + 30);
}
const keyAt = (c, r, name, led, down) => key(CX(c), CY(r), name, led, down);

// ---------- tables: 24 px lines, ink 3 field, ink 6 rules, panel letters; one cursor = white plate
const LINE = 24;
function table(box, x0, x1, y0, cols, rows, opt = {}) {
  // cols: [{x, w, align}] absolute; rows: [[text|{t, ink, bar}]]
  const n = rows.length;
  P.fill(im, x0, y0, x1 - x0, n * LINE, I[3]);
  rows.forEach((row, i) => {
    const ty = y0 + i * LINE;
    if (opt.head && i === 0) P.fill(im, x0, ty, x1 - x0, LINE, I[4]);
    if (opt.sel === i) P.fill(im, x0, ty, x1 - x0, LINE, I[5]);
    if (i) P.fill(im, x0, ty, x1 - x0, 1, I[6]);
    row.forEach((cell, j) => {
      if (cell === null || cell === undefined) return;
      const col = cols[j], cl = typeof cell === 'object' ? cell : { t: cell };
      const ink = cl.ink !== undefined ? cl.ink : (opt.head && i === 0 ? 7 : 8);
      if (cl.bar !== undefined) { bar(col.x + 12, ty + 8, col.w - 24, cl.bar, cl.cur); return; }
      if (cl.cur) { const w = Math.min(col.w - 4, P.textW(cl.t) + 8); P.fill(im, col.x + 2, ty + 4, col.align === 'c' ? col.w - 4 : w, 16, I[8]); }
      const tx = col.align === 'c' ? col.x + col.w / 2 : col.x + 6;
      P.text(im, cl.t, Math.round(tx), ty + 9, I[cl.cur ? 2 : ink], { centre: col.align === 'c' });
    });
  });
  for (const c of cols.slice(1)) P.fill(im, c.x, y0, 1, n * LINE, I[6]);
}
function bar(x, y, w, v, cur) {   // bipolar amount bar: track, zero mark, fill from zero
  P.fill(im, x, y + 3, w, 1, I[6]);
  const z = x + (w >> 1); P.fill(im, z, y, 1, 8, I[7]);
  const e = Math.round(z + v * (w >> 1)); P.fill(im, Math.min(z, e), y + 1, Math.abs(e - z), 6, I[cur ? 8 : 7]);
}
const note = (s, x, y) => P.text(im, s, x, y, I[7]);

// ---------- fixed top block and bottom row
function lcd(page) {
  const src = P.decode(path.join(CUR, page + '-1x.png'));
  P.blit(im, P.crop(src, 232, 56, 624, 80), 178, T(0) + 20);
}
function top(page, curPart = 0) {
  // PART | display | DATA. The display keeps its 624 px; PART and DATA frames sit on grid lines E(0) and E(13), E(16).
  const sv = STYLE; let b;
  if (sv === 'band') { P.frame(im, 26, 26, 148, 116, I[7]); P.fill(im, 27, 27, 146, 15, I[6]); }
  else { P.frame(im, 24, 24, 150, 121, I[7]); P.fill(im, 25, 40, 148, 1, I[7]); }
  P.text(im, 'PART', 32, 29 + (sv === 'band' ? 0 : -0), I[8]);
  for (let p = 0; p < 6; p++) {
    const col = p >= 3 ? 1 : 0, row = p % 3, x = 34 + 66 * col, y = 52 + 30 * row;
    P.blit(im, P.S[p === curPart ? 'ledgreen' : 'ledoff'], x, y + 5);
    P.blit(im, P.S.key, x + 12, y);
    plate(String(p + 1), x + 54, y + 4);
  }
  lcd(page);
  if (sv === 'band') { P.frame(im, 806, 26, 176, 116, I[7]); }
  else { P.frame(im, 804, 24, 181, 121, I[7]); }
  P.blit(im, P.S.logo, 813, 34);
  P.blit(im, P.S.knobdata, CX(14) - 24, 78); label('DATA', CX(14), 130);
  key(CX(13), 92, 'SIZE'); key(CX(15), 92, 'VIEW', 'off');
}
function bottom(page) {
  mod('PART SETUP', 0, 8, 4);
  ['VOICING', 'LEGATO', 'VOLUME', 'PAN', 'GLIDE', 'OCTAVE', 'TUNE', 'SPREAD'].forEach((k, i) => knob(i, 4, k, [0, 0, 0.8, 0.5, 0.2, 0.5, 0.5, 0][i]));
  mod('PAGE', 8, 4, 4); mod('SETUP', 12, 2, 4); mod('PROGRAM', 14, 2, 4);
  ['SYNTH', 'MOD', 'SEQ', 'MULTI', 'OPTIONS', 'EXTRAS', 'LIBRARY', 'SAVE'].forEach((k, i) =>
    keyAt(8 + i, 4, k, i < 7 ? (k === page ? 'green' : 'off') : null));
}
function page(name, lcdPage, body, tag) {
  base(); top(lcdPage); body(); bottom(name.toUpperCase().replace(/-.*/, ''));
  const f = tag || name;
  P.encode(im, path.join(OUT, f + '-1x.png'));
  P.encode(P.scale(im, 0.75), path.join(OUT, f + '-0p75x.png'));
  console.log('wrote', f);
}

// ---------- pages
function synth() {
  // Left half = the sound path (oscillators, mixer, filter); right half = the modulators, one module per ENV/LFO pair.
  mod('OSC 1', 0, 4, 1); mod('OSC 2', 4, 4, 1);
  ['SHAPE', 'PARAM', 'RANGE', 'TUNE'].forEach((k, i) => { knob(i, 1, k, [0.1, 0.4, 0.5, 0.5][i]); knob(4 + i, 1, k, [0.2, 0.6, 0.5, 0.52][i]); });
  mod('MIXER', 0, 8, 2);
  ['BALANCE', 'XMOD', 'AMOUNT', 'SUB', 'SUB LVL', 'NOISE', 'FUZZ', 'CRUSH'].forEach((k, i) => knob(i, 2, k, [0.5, 0, 0.3, 0.1, 0.4, 0, 0.1, 0][i]));
  mod('FILTER', 0, 5, 3); mod('VOICE LFO', 5, 2, 3); mod('OUT', 7, 1, 3);
  ['CUTOFF', 'RESO', 'MODE', 'ENV 2', 'LFO 2'].forEach((k, i) => knob(i, 3, k, [0.7, 0.3, 0, 0.6, 0.5][i]));
  knob(5, 3, 'SHAPE', 0.2); knob(6, 3, 'RATE', 0.4); knob(7, 3, 'GAIN', 0.75);
  for (let n = 1; n <= 3; n++) {
    mod([['ENV ' + n, 8], ['LFO ' + n, 13]], 8, 8, n);
    ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE'].forEach((k, i) => knob(8 + i, n, k, [0.05, 0.4, 0.7, 0.3][i]));
    ['SHAPE', 'RATE', 'TRIG'].forEach((k, i) => knob(13 + i, n, k, [0.1, 0.5, 0][i]));
    P.fill(im, E(12) + 30, T(n) + 24, 1, 84, I[6]);       // a hairline in the spare column splits ENV from LFO
  }
}
const SRC = ['ENV 1', 'ENV 2', 'ENV 3', 'LFO 1', 'LFO 2', 'LFO 3', 'LFO 4', 'MOD 1', 'SEQ 1', 'VELO', 'AFTTCH', 'BENDER', 'MWHEEL', 'NOTE'];
const DST = ['PWM 1', 'PWM 2', 'OSC 1', 'OSC 2', 'OSC 1+2', 'CUTOFF', 'CUTOFF', 'VCA', 'MIX', 'CUTOFF', 'VIBRATO', 'OSC 1+2', 'VIBRATO', 'CUTOFF'];
const AMT = [0.3, 0, 0, 0.5, -0.2, 0.6, 0, 1, 0, 0.25, 0, 0.12, 0.4, 0.5];
function modPage() {
  const b = mod([['SLOT', 0], ['SOURCE', 1], ['DESTINATION', 4], ['AMOUNT', 7]], 0, 12, 1, 3);
  const cols = [{ x: E(0) + 2, w: 58, align: 'c' }, { x: E(1), w: 180 }, { x: E(4), w: 180 }, { x: E(7), w: 60 }, { x: E(8), w: E(12) - 2 - E(8) }];
  const rows = SRC.map((s, i) => {
    const on = AMT[i] !== 0, ink = on ? 8 : 7, cur = i === 5;
    return [{ t: String(i + 1), ink }, { t: s, ink, cur }, { t: DST[i], ink }, { t: (AMT[i] > 0 ? '+' : '') + Math.round(AMT[i] * 63), ink }, { bar: AMT[i], cur: i === 5 }];
  });
  table(b, b.x + 1, b.x + b.w - 1, b.top, cols, rows, { sel: 5 });
  // right: the selected slot's knobs, then the four modifiers as a table
  mod('SLOT 6', 12, 4, 1);
  knob(12, 1, 'SOURCE', 0.2); knob(13, 1, 'DEST', 0.3); knob(14, 1, 'AMOUNT', 0.8);
  keyAt(15, 1, 'LIST', 'off');
  const m = mod('MODIFIERS', 12, 4, 2, 2);
  const mc = [{ x: E(12) + 2, w: 58, align: 'c' }, { x: E(13), w: 60 }, { x: E(14), w: 60, align: 'c' }, { x: E(15), w: 58 }];
  table(m, m.x + 1, m.x + m.w - 1, m.top, mc, [
    ['', 'IN 1', 'OP', 'IN 2'], ['1', 'LFO 1', 'X', 'ENV 2'], ['2', 'SEQ 1', '+', 'SEQ 2'], ['3', { t: 'OFF', ink: 7 }, '', ''], ['4', { t: 'OFF', ink: 7 }, '', '']], { head: true });
  const ny = m.top + 5 * LINE + 10;
  note('CLICK A CELL, THEN TURN DATA,', m.x + 6, ny); note('DRAG OR WHEEL. ARROWS MOVE.', m.x + 6, ny + 12);
  note('GREY = AMOUNT 0, NOT IN USE.', m.x + 6, ny + 30);
  note('MODIFIER OUT = SOURCE MOD 1-4', m.x + 6, ny + 48);
}
function seq() {
  const a = mod('ARPEGGIATOR', 0, 10, 1);
  const ac = [0, 2, 4, 6, 8].map(c => ({ x: E(c) + (c ? 0 : 2), w: 120, align: 'c' }));
  table(a, a.x + 1, a.x + a.w - 1, a.top, ac, [['MODE', 'DIRECTION', 'OCTAVE', 'PATTERN', 'DIVIDER'], ['ON', { t: 'UP', cur: true }, '2', '3', '1/16']], { head: true });
  // pattern preview in the arp module: 16 dots on the column grid of the steps below
  for (let s = 0; s < 16; s++) { const on = [1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1][s]; }
  note('PATTERN 3:  X.XX.X.XX.X.XX.X', a.x + 6, a.top + 2 * LINE + 12);
  note('CLICK A VALUE, THEN DATA, DRAG OR WHEEL', a.x + 6, a.top + 3 * LINE + 6);
  const l = mod('LENGTH', 10, 6, 1);
  const lc = [10, 12, 14].map(c => ({ x: E(c), w: c === 14 ? 118 : 120, align: 'c' }));
  table(l, l.x + 1, l.x + l.w - 1, l.top, lc, [['SEQ 1', 'SEQ 2', 'NOTES'], ['16', '8', '12']], { head: true });
  note('STEPS PLAYED PER LANE', l.x + 6, l.top + 2 * LINE + 12);
  for (const [r, t, vals] of [[2, 'SEQUENCE 1', [0.9, 0.2, 0.5, 0.7, 0.1, 0.6, 0.3, 0.8, 0.4, 0.9, 0.2, 0.5, 0.7, 0.1, 0.6, 0.3]], [3, 'SEQUENCE 2', [0.2, 0.4, 0.6, 0.8, 1, 0.8, 0.6, 0.4, 0.2, 0, 0.2, 0.4, 0.6, 0.8, 1, 0.8]]]) {
    mod(t, 0, 16, r);
    vals.forEach((v, s) => { knob(s, r, String(s + 1), v); P.blit(im, P.S[r === 2 && s === 4 ? 'ledgreen' : (s < (r === 2 ? 16 : 8) ? 'ledoff' : 'ledoff')], CX(s) - 4, CY(r) - 35); });
  }
}
function multi() {
  const v = mod('VOICES', 0, 8, 1, 2);
  const vc = [{ x: E(0) + 2, w: 118 }].concat([2, 3, 4, 5, 6, 7].map(c => ({ x: E(c), w: c === 7 ? 58 : 60, align: 'c' })));
  table(v, v.x + 1, v.x + v.w - 1, v.top, vc, [
    ['', '1', '2', '3', '4', '5', '6'],
    ['PART', '1', '1', '1', '1', { t: '2', cur: true }, '2'],
    ['FILTER CARD', 'SVF', 'SVF', 'SVF', 'SVF', 'SMR4', 'SMR4'],
    ['OUTPUT', 'MIX', 'MIX', 'MIX', 'MIX', '3', '4'],
    ['POLE MIX', '', '', '', '', '4P', '4P'],
    ['FLAVOUR', '', '', '', '', 'CLEAN', 'DIRTY'],
    ['SMR4 JUMPER', { t: '-', ink: 7 }, { t: '-', ink: 7 }, { t: '-', ink: 7 }, { t: '-', ink: 7 }, '4P', '2P'],
  ], { head: true, sel: 1 });
  note('VOICE CARD SETTINGS, ONE COLUMN PER VOICE', v.x + 6, v.top + 7 * LINE + 9);
  const p = mod('PARTS', 8, 8, 1, 2);
  const pc = [{ x: E(8), w: 120 }].concat([10, 11, 12, 13, 14, 15].map(c => ({ x: E(c), w: c === 15 ? 58 : 60, align: 'c' })));
  table(p, p.x + 1, p.x + p.w - 1, p.top, pc, [
    ['', '1', '2', '3', '4', '5', '6'],
    ['MIDI CHANNEL', '1', '2', '3', 'ALL', '5', '6'],
    ['KEY LOW', 'C-1', 'C4', { t: '-', ink: 7 }, { t: '-', ink: 7 }, { t: '-', ink: 7 }, { t: '-', ink: 7 }],
    ['KEY HIGH', 'B3', 'G9', { t: '-', ink: 7 }, { t: '-', ink: 7 }, { t: '-', ink: 7 }, { t: '-', ink: 7 }],
    ['VOICES', '4', '2', { t: '0', ink: 7 }, { t: '0', ink: 7 }, { t: '0', ink: 7 }, { t: '0', ink: 7 }],
    ['ALLOCATION', 'POLY', '', '', '', '', ''],
    ['UNISON', 'OFF', '', '', '', '', ''],
  ], { head: true });
  note('VOICES COUNTS THE VOICE TABLE; NOT EDITED', p.x + 6, p.top + 7 * LINE + 9);
  // keyboard strip: 128 notes at 7 px, ranges as bars above it, one line per sounding part
  const k = mod('KEY RANGES', 0, 16, 3);
  const kx = E(0) + 2 + 28, ky = k.top + 56, NW = 7;
  P.fill(im, kx, ky, 128 * NW, 36, I[7]);
  for (let n = 0; n < 128; n++) {
    const m = n % 12, x = kx + n * NW;
    if ([1, 3, 6, 8, 10].includes(m)) P.fill(im, x, ky, NW, 22, I[3]);
    if (m === 0 || m === 5) P.fill(im, x, ky, 1, 36, I[5]);
    if (m === 0) P.text(im, 'C' + (n / 12 - 1 | 0), x + 2, ky + 26, I[3]);
  }
  const parts = [[1, 0, 59, false], [2, 60, 127, true]];
  parts.forEach(([pn, lo, hi, cur], i) => {
    const y = k.top + 8 + i * 22;
    P.fill(im, kx + lo * NW, y, (hi - lo + 1) * NW - 1, 14, I[cur ? 8 : 6]);
    P.text(im, 'PART ' + pn, kx + lo * NW + 4, y + 4, I[cur ? 2 : 8]);
  });
  P.text(im, '1', E(0) + 12, k.top + 12, I[7]); P.text(im, '2', E(0) + 12, k.top + 34, I[7]);
  note('DRAG A BAR END TO SET KEY LOW / HIGH', E(10), k.top + 12);
}
const TAGS = ['ALL', 'BASS', 'LEAD', 'PAD', 'KEYS', 'PLUCK', 'BRASS', 'STRINGS', 'VOCAL', 'BELL', 'DRUM', 'FX', 'TEXTURE', 'MONO', 'POLY'];
const NAMES = ['INIT PATCH', 'ROUND BASS', 'ACID LINE', 'WIDE PAD', 'GLASS KEYS', 'PLUCK TINE', 'SYNC LEAD', 'BRASS STAB', 'SLOW STRINGS', 'VOX FORMANT', 'BELL TREE', 'KICK 909', 'NOISE SWEEP', 'DUST TEXTURE'];
const NTAG = ['', 'BASS MONO', 'BASS MONO', 'PAD POLY', 'KEYS POLY', 'PLUCK', 'LEAD MONO', 'BRASS POLY', 'STRINGS PAD', 'VOCAL PAD', 'BELL', 'DRUM', 'FX', 'TEXTURE FX'];
function library() {
  const t = mod('TAGS', 0, 4, 1, 3);
  const tc = [{ x: E(0) + 2, w: 118 }, { x: E(2), w: 118 }];
  const tr = []; for (let i = 0; i < 8; i++) tr.push([TAGS[i] ? { t: TAGS[i], cur: i === 0 } : '', TAGS[i + 8] || '']);
  table(t, t.x + 1, t.x + t.w - 1, t.top, tc, tr);
  note('CLICK TAGS TO FILTER THE LIST', t.x + 6, t.top + 8 * LINE + 12);
  const l = mod([['#', 4], ['PRESET', 5], ['TAGS', 9], ['FILE', 12]], 4, 9, 1, 3);
  const lc = [{ x: E(4) + 2, w: 58, align: 'c' }, { x: E(5), w: 240 }, { x: E(9), w: 180 }, { x: E(12), w: 58 }];
  table(l, l.x + 1, l.x + l.w - 1, l.top, lc, NAMES.map((n, i) => [String(i + 1), { t: n, cur: i === 3 }, { t: NTAG[i], ink: 7 }, { t: i < 3 ? 'ROM' : 'USER', ink: 7 }]), { sel: 3 });
  mod('ACTIONS', 13, 3, 1, 3);
  keyAt(13, 1, 'LOAD'); keyAt(14, 1, 'UP'); keyAt(15, 1, 'DOWN');
  keyAt(13, 2, 'INIT'); keyAt(14, 2, 'RESCAN');
  const ax = E(13) + 8; note('LOAD = SELECTED', ax, T(3) + 26); note('INIT = DEFAULT PATCH', ax, T(3) + 42); note('RESCAN = RE-READ', ax, T(3) + 58); note('THE PRESET FOLDER', ax, T(3) + 70);
}
function listPage(title, lines) {
  // a full-width list: name | choices as key plates | explanation; group lines in ink 7
  const b = mod(title, 0, 16, 1, 3);
  let y = b.top;
  P.fill(im, b.x + 1, y, b.w - 2, 14 * LINE, I[3]);
  lines.forEach((ln, i) => {
    const ty = y + i * LINE;
    if (i) P.fill(im, b.x + 1, ty, b.w - 2, 1, I[6]);
    if (!ln) return;
    if (ln.group) { P.fill(im, b.x + 1, ty + 1, b.w - 2, LINE - 1, I[4]); P.text(im, ln.group, E(0) + 8, ty + 9, I[7]); return; }
    P.text(im, ln.name, E(0) + 8, ty + 9, I[ln.dim ? 7 : 8]);
    let x = E(3) + 6;
    for (const ch of ln.choices) {
      const on = ch === ln.on, w = Math.max(48, P.textW(ch) + 12);
      P.fill(im, x, ty + 4, w, 16, I[on ? 8 : 5]); P.text(im, ch, x + Math.floor((w - P.textW(ch)) / 2), ty + 9, I[on ? 2 : (ln.dim ? 7 : 8)]);
      x += w + 6;
    }
    note(ln.note || '', E(9) + 6, ty + 9);
  });
  P.fill(im, E(3), y, 1, 14 * LINE, I[6]); P.fill(im, E(9), y, 1, 14 * LINE, I[6]);
}
function options() {
  listPage('OPTIONS', [
    { group: 'VIEW' },
    { name: 'THEME', choices: ['PIXEL', 'PANEL'], on: 'PANEL', note: 'PIXEL FACEPLATE OR THIS HARDWARE PANEL' },
    { name: 'SIZE', choices: ['0.75X', '1X', '1.5X', '2X'], on: '1X', note: 'WINDOW SCALE; OPENS AT THE LARGEST THAT FITS' },
    null,
    { group: 'SOUND' },
    { name: 'OVERSAMPLING', choices: ['2X', '4X'], on: '2X', note: '4X COSTS MORE CPU, CLEANER AT HIGH NOTES' },
    { name: 'SMR4 JUMPER', choices: ['4-POLE', '2-POLE'], on: '4-POLE', note: 'DEFAULT FOR NEW SMR4 CARDS' },
    null, null, null, null, null, null, null,
  ]);
}
function extras() {
  const A = [['PAN', 'PER-PART PAN'], ['PAN MOD', 'PAN AS A MOD DESTINATION'], ['VOICING', 'EXTRA VOICE ALLOCATION MODES'], ['UNISON', 'UNISON VOICE STACKING'], ['YAM', 'YAMAHA-STYLE FILTER CARD'], ['ROUTING', 'FREE VOICE TO OUTPUT ROUTING'], ['OWN OUTS', 'ONE OUTPUT PAIR PER VOICE'], ['OUT GAIN', 'OUTPUT GAIN KNOB'], ['4P MODES', 'MORE 4-POLE FILTER MODES'], ['WHISTLE', 'SELF-OSCILLATION WHISTLE']];
  listPage('EXTRAS: PLUG-IN ADDITIONS, NOT ON THE HARDWARE', [
    { name: 'MASTER', choices: ['OFF', 'ON'], on: 'ON', note: 'OFF = BEHAVES EXACTLY LIKE AMBIKA' },
    { name: 'SET ALL', choices: ['HARDWARE', 'ALL ON', 'DEFAULT'], on: null, note: 'ONE CLICK FOR EVERY LINE BELOW' },
    { group: 'ADDITIONS' },
    ...A.map(([n, t], i) => ({ name: n, choices: ['OFF', 'ON'], on: i === 4 ? 'OFF' : 'ON', note: t, dim: i === 4 })),
    null,
  ]);
}
function save() {
  library();
  // the save dialog takes the page area over: one module, same frame, same table style
  STYLE === 'band' ? P.fill(im, E(0), T(1), 960, 360, I[2]) : P.fill(im, E(0), T(1), 961, 361, I[2]);
  const b = mod('SAVE PRESET', 0, 16, 1, 3);
  const nx = E(2), ny = b.top + 16;
  P.text(im, 'NAME', E(0) + 8, ny + 6, I[8]);
  const name = 'WIDE PAD 2      ';
  for (let i = 0; i < 16; i++) { const x = nx + i * 30; P.fill(im, x, ny, 28, 20, I[i === 9 ? 8 : 3]); P.text(im, name[i], x + 12, ny + 6, I[i === 9 ? 2 : 8]); }
  note('CLICK A LETTER, THEN DATA OR WHEEL; TYPE TO REPLACE', E(10) + 6, ny + 6);
  P.text(im, 'TAGS', E(0) + 8, ny + 50, I[8]);
  TAGS.slice(1).forEach((t, i) => { const x = nx + (i % 7) * 96, y = ny + 44 + (i / 7 | 0) * 24, on = t === 'PAD' || t === 'POLY'; P.fill(im, x, y, 90, 16, I[on ? 8 : 5]); P.text(im, t, x + 45, y + 5, I[on ? 2 : 8], { centre: true }); });
  P.text(im, 'FILE', E(0) + 8, ny + 128, I[8]); P.fill(im, nx, ny + 122, 480, 20, I[3]); P.text(im, 'USER\\WIDE PAD 2.PRS', nx + 6, ny + 128, I[7]);
  keyAt(13, 3, 'SAVE'); keyAt(15, 3, 'CANCEL');
}

const pages = { synth: ['synth', synth], mod: ['mod', modPage], seq: ['seq', seq], multi: ['multi', multi], library: ['library', library], options: ['options', options], extras: ['extras', extras], save: ['library', save] };
for (const [n, [lp, f]] of Object.entries(pages)) page(n, lp, f);
STYLE = 'rule'; page('synth', 'synth', synth, 'synth-alt-sharedwalls'); page('mod', 'mod', modPage, 'mod-alt-sharedwalls');
