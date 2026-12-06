// overview.js <file.f32> <rate> [step seconds]: level, pitch, centroid and
// the 95 % roll-off over time, to find the segments and what they play.
const d = require('./dsp.js');
const [path, rateArg, stepArg] = process.argv.slice(2);
const rate = Number(rateArg), step = Number(stepArg || 0.5);
const x = d.load(path);
console.log(`samples ${x.length}, seconds ${(x.length / rate).toFixed(2)}`);
const n = 4096;
console.log('time   level dB  pitch Hz  centroid Hz  rolloff95 Hz  peak Hz');
for (let t = 0; t * rate + n < x.length; t += step) {
  const s = Math.floor(t * rate);
  const level = d.db(d.rms(x, s, n));
  let line = t.toFixed(2).padStart(6) + level.toFixed(1).padStart(9);
  if (level > -60) {
    const f0 = d.pitch(x, s, n, rate, 30, 1200);
    const mag = d.spectrum(x, s, n);
    let num = 0, den = 0, total = 0, peak = 0, peakBin = 0;
    for (let i = 1; i < mag.length; ++i) {
      const p = mag[i] * mag[i];
      num += p * i; den += p; total += p;
      if (mag[i] > peak) { peak = mag[i]; peakBin = i; }
    }
    let acc = 0, roll = 0;
    for (let i = 1; i < mag.length; ++i) { acc += mag[i] * mag[i]; if (acc >= 0.95 * total) { roll = i; break; } }
    const hz = (b) => (b * rate / n).toFixed(0);
    line += f0.toFixed(1).padStart(10) + hz(num / den).padStart(13) + hz(roll).padStart(14) + hz(peakBin).padStart(9);
  }
  console.log(line);
}
