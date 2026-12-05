// Redraws the current synth page rows 0-2 with the toolkit and diffs it against the real snapshot.
'use strict';
const P = require('./pl.js'), path = require('path');
const base = P.decode(path.join(P.REPO, 'docs/review/panel-layout/current/hardware/synth-1x.png'));
const im = P.crop(base, 0, 0, base.w, base.h);
P.fill(im, 2, 150, 1084, 380, P.INK[2]);
const colX = c => 64 + 64 * c, rowY = r => 224 + 128 * r;
const sec = (t, c, n, r) => { const x0 = colX(c) - 24, x1 = colX(c + n - 1) + 24, y = rowY(r) - 32; P.fill(im, x0, y, x1 - x0, 1, P.INK[8]); P.text(im, t, x0, y - 10, P.INK[8]); };
const rows = [
  [['OSC 1', 0, ['SHAPE', 'PARAM', 'RANGE', 'TUNE']], ['OSC 2', 4, ['SHAPE', 'PARAM', 'RANGE', 'TUNE']], ['MIXER', 8, ['BALANCE', 'XMOD', 'AMOUNT', 'SUB', 'SUB LVL', 'NOISE', 'FUZZ', 'CRUSH']]],
  [['FILTER', 0, ['CUTOFF', 'RESO', 'MODE', 'ENV 2', 'LFO 2']], ['VOICE LFO', 5, ['SHAPE', 'RATE']], ['ENV 1', 7, ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE']], ['LFO 1', 11, ['SHAPE', 'RATE', 'SYNC']]],
  [['ENV 2', 0, ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE']], ['LFO 2', 4, ['SHAPE', 'RATE', 'SYNC']], ['ENV 3', 7, ['ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE']], ['LFO 3', 11, ['SHAPE', 'RATE', 'SYNC']], ['OUT', 14, ['GAIN'], 2]]];
rows.forEach((row, r) => row.forEach(([t, c, ks, span]) => { sec(t, c, span || ks.length, r); ks.forEach((k, i) => { P.blit(im, P.crop(base, colX(c + i) - 24, rowY(r) - 24, 48, 48), colX(c + i) - 24, rowY(r) - 24); P.text(im, k, colX(c + i), rowY(r) + 32, P.INK[8], { centre: true }); }); }));
let diff = 0; for (let i = 0; i < im.d.length; i += 4) if (im.d[i] !== base.d[i] || im.d[i + 1] !== base.d[i + 1]) diff++;
console.log('differing pixels:', diff);
P.encode(im, path.join(__dirname, 'out', 'selftest.png'));
