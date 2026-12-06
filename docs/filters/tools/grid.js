// grid.js: the five sections of the reference recording against the same
// kind of material (polyphonic plucked line) rendered through each card
// model over a grid of settings, with the statistics of slopes.js.
const { execFileSync } = require('child_process');
const path = require('path');
const work = 'D:/000 software projects/eureka-vst/plugin/build/mp3tool';
const render = 'D:/000 software projects/eureka-vst/plugin/build/win/Release/ambika_filter_render.exe';
const slopes = path.join(__dirname, 'slopes.js');
const stats = (file, from, to) => JSON.parse(execFileSync('node', [slopes, file, '48000', String(from), String(to)],
  { env: { ...process.env, JSON: '1' }, maxBuffer: 1 << 26 }).toString());
const q = (a, p) => { if (!a.length) return NaN; const s = a.slice().sort((u, v) => u - v); return s[Math.min(s.length - 1, Math.floor(p * s.length))]; };
const f1 = (v) => (isNaN(v) ? '    -' : v.toFixed(1).padStart(6));
const line = (label, s) => console.log(`${label.padEnd(26)} fall n ${String(s.fall.length).padStart(5)} q25 ${f1(q(s.fall, 0.25))} med ${f1(q(s.fall, 0.5))} q75 ${f1(q(s.fall, 0.75))} | rise n ${String(s.rise.length).padStart(4)} med ${f1(q(s.rise, 0.5))} | prom med ${f1(q(s.prom, 0.5))} q90 ${f1(q(s.prom, 0.9))} | peak Hz ${q(s.peakHz, 0.5).toFixed(0)}`);
const sections = [
  { name: 'SMR4', from: 0.3, to: 20.3, args: ['card=2'] },
  { name: 'SVF low-pass', from: 20.8, to: 40.8, args: ['card=0', 'mode=0'] },
  { name: 'SVF band-pass', from: 42.8, to: 61.3, args: ['card=0', 'mode=1'] },
  { name: 'SVF high-pass', from: 62.8, to: 82.8, args: ['card=0', 'mode=2'] },
  { name: '4P', from: 83.3, to: 103.7, args: ['card=1'] },
];
const cutoffs = [40, 60], envs = [30, 50], resonances = [8, 24, 40, 56];
for (const sec of sections) {
  line(`REFERENCE ${sec.name}`, stats(path.join(work, 'ambika_filters.f32'), sec.from, sec.to));
  const pooled = { fall: [], rise: [], prom: [], peakHz: [] };
  for (const r of resonances) {
    const perRes = { fall: [], rise: [], prom: [], peakHz: [] };
    for (const c of cutoffs) for (const e of envs) {
      const out = path.join(work, 'm_grid.f32');
      execFileSync(render, [out, ...sec.args, 'seq=130', 'seconds=20', `cutoff=${c}`, `env=${e}`, 'decay=40', `resonance=${r}`]);
      const s = stats(out, 0, 20);
      for (const k of Object.keys(perRes)) { perRes[k].push(...s[k]); pooled[k].push(...s[k]); }
    }
    line(`  model resonance ${r}`, perRes);
  }
  line(`  MODEL pooled ${sec.name}`, pooled);
}
