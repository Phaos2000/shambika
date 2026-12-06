// slopes.js <file.f32> <rate> <from s> <to s> [label]: statistics of the
// spectral envelope per 43 ms frame, in third-octave bands:
//   fall  slope above the loudest band, fitted between 10 and 40 dB below it
//   rise  slope below the loudest band, same range
//   prom  loudest band minus the band one octave below it (resonance)
// plus the long-term band spectrum of the section.
const d = require('./dsp.js');
const [path, rateArg, fromArg, toArg, label] = process.argv.slice(2);
const rate = Number(rateArg), x = d.load(path);
const from = Math.floor(Number(fromArg) * rate), to = Math.min(x.length, Math.floor(Number(toArg) * rate));
const n = 2048, hop = 480;
const centres = [];
for (let f = 125; f < 0.4 * rate && f < 17000; f *= Math.pow(2, 1 / 3)) centres.push(f);
const edges = centres.map((f) => [f / Math.pow(2, 1 / 6), f * Math.pow(2, 1 / 6)]);
const bands = (mag) => centres.map((f, b) => {
  let p = 0;
  const lo = Math.max(1, Math.ceil(edges[b][0] * n / rate)), hi = Math.min(mag.length - 1, Math.floor(edges[b][1] * n / rate));
  for (let i = lo; i <= hi; ++i) p += mag[i] * mag[i];
  return 10 * Math.log10(p + 1e-14);
});
const fit = (idx, level) => {  // least squares, dB per octave, and r squared
  const m = idx.length;
  let sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
  for (const b of idx) { const o = b / 3, y = level[b]; sx += o; sy += y; sxx += o * o; sxy += o * y; syy += y * y; }
  const slope = (m * sxy - sx * sy) / (m * sxx - sx * sx);
  const r = (m * sxy - sx * sy) / Math.sqrt((m * sxx - sx * sx) * (m * syy - sy * sy));
  return { slope, r2: r * r };
};
const fall = [], rise = [], prom = [], peakHz = [];
const longTerm = new Float64Array(centres.length);
let frames = 0, loudest = -200;
for (let s = from; s + n < to; s += hop) loudest = Math.max(loudest, d.db(d.rms(x, s, n)));
for (let s = from; s + n < to; s += hop) {
  if (d.db(d.rms(x, s, n)) < loudest - 28) continue;
  const level = bands(d.spectrum(x, s, n));
  ++frames;
  for (let b = 0; b < level.length; ++b) longTerm[b] += Math.pow(10, level[b] / 10);
  let pk = 0;
  for (let b = 1; b < level.length; ++b) if (level[b] > level[pk]) pk = b;
  peakHz.push(centres[pk]);
  const side = (dir) => {
    const idx = [];
    for (let b = pk + dir; b >= 0 && b < level.length; b += dir) {
      const drop = level[pk] - level[b];
      if (drop > 40 || level[b] < loudest - 75) break;
      if (drop >= 10) idx.push(b);
    }
    if (idx.length < 4) return;
    const f = fit(idx, level);
    if (f.r2 > 0.9) (dir > 0 ? fall : rise).push(f.slope);
  };
  side(1); side(-1);
  if (pk >= 6) prom.push(level[pk] - level[pk - 3]);
}
const q = (a, p) => { if (!a.length) return NaN; const s = Array.from(a).sort((u, v) => u - v); return s[Math.min(s.length - 1, Math.floor(p * s.length))]; };
const f1 = (v) => (isNaN(v) ? '   -' : v.toFixed(1).padStart(6));
if (process.env.JSON) { console.log(JSON.stringify({ frames, fall, rise, prom, peakHz })); process.exit(0); }
console.log(`${(label || path).padEnd(22)} frames ${String(frames).padStart(5)} | fall n ${String(fall.length).padStart(4)} q25 ${f1(q(fall, 0.25))} med ${f1(q(fall, 0.5))} q75 ${f1(q(fall, 0.75))} | rise n ${String(rise.length).padStart(4)} med ${f1(q(rise, 0.5))} q75 ${f1(q(rise, 0.75))} | prom med ${f1(q(prom, 0.5))} q90 ${f1(q(prom, 0.9))} | peak Hz med ${q(peakHz, 0.5).toFixed(0)}`);
if (process.env.LTAS) {
  let top = -1e9;
  const lt = Array.from(longTerm, (p) => 10 * Math.log10(p / Math.max(1, frames) + 1e-14));
  for (const v of lt) top = Math.max(top, v);
  console.log('  long-term bands (dB re loudest): ' + lt.map((v, b) => `${centres[b] < 1000 ? centres[b].toFixed(0) : (centres[b] / 1000).toFixed(1) + 'k'}:${(v - top).toFixed(0)}`).join(' '));
}
