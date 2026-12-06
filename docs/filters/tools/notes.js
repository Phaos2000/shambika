// notes.js <file.f32> <rate> <from s> <to s>: finds note onsets by level
// jumps and prints, per note, pitch and the brightness track.
const d = require('./dsp.js');
const [path, rateArg, fromArg, toArg] = process.argv.slice(2);
const rate = Number(rateArg);
const x = d.load(path);
const from = Math.floor(Number(fromArg) * rate), to = Math.min(x.length, Math.floor(Number(toArg) * rate));
const hop = 240, win = 480;  // 5 ms hop
const env = [];
for (let s = from; s + win < to; s += hop) env.push(d.db(d.rms(x, s, win)));
// Onset: level rises by 6 dB within 15 ms, or leaves silence.
const onsets = [];
let last = -1e9;
for (let i = 3; i < env.length; ++i) {
  const rise = env[i] - Math.min(env[i - 1], env[i - 2], env[i - 3]);
  if (rise > 6 && env[i] > -45 && i - last > 12) { onsets.push(i); last = i; }
}
console.log('onset s  len ms  level  pitch Hz  note   centroid track (Hz, every 40 ms)');
const names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
for (let k = 0; k < onsets.length; ++k) {
  const s = from + onsets[k] * hop;
  const e = k + 1 < onsets.length ? from + onsets[k + 1] * hop : to;
  const n = 4096;
  const f0 = d.pitch(x, s + 960, Math.min(n, e - s - 960 > 2048 ? n : 2048), rate, 30, 1300);
  const midi = f0 > 0 ? 69 + 12 * Math.log2(f0 / 440) : 0;
  const name = f0 > 0 ? names[Math.round(midi) % 12] + (Math.floor(Math.round(midi) / 12) - 1) : '-';
  const track = [];
  for (let t = s; t + 2048 < e && track.length < 12; t += 1920) {
    const mag = d.spectrum(x, t, 2048);
    let num = 0, den = 0;
    for (let i = 1; i < mag.length; ++i) { num += mag[i] * mag[i] * i; den += mag[i] * mag[i]; }
    track.push(Math.round(num / den * rate / 2048));
  }
  console.log(`${(s / rate).toFixed(3).padStart(7)} ${Math.round((e - s) / rate * 1000).toString().padStart(6)} ${d.db(d.rms(x, s, Math.min(e - s, 9600))).toFixed(1).padStart(6)} ${f0.toFixed(1).padStart(8)}  ${name.padEnd(5)}  ${track.join(' ')}`);
}
