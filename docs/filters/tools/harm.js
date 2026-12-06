// Harmonic amplitudes of a pitched note in a short frame: Hann window over
// a whole number of periods, direct transform at each multiple of f0.
const d = require('./dsp.js');

// Refines f0 near a guess by maximising the summed amplitude of the first
// harmonics, then returns { f0, db: [per harmonic, index 1..] }.
function measure(x, start, rate, guess, periods, top) {
  const amp = (f0, kMax, out) => {
    const n = Math.round(periods * rate / f0);
    let total = 0;
    for (let k = 1; k <= kMax; ++k) {
      const w = 2 * Math.PI * k * f0 / rate;
      let re = 0, im = 0;
      for (let i = 0; i < n; ++i) {
        const v = x[start + i] * (0.5 - 0.5 * Math.cos(2 * Math.PI * i / n));
        re += v * Math.cos(w * i); im -= v * Math.sin(w * i);
      }
      const a = Math.hypot(re, im) * 4 / n;
      total += a;
      if (out) out[k] = d.db(a);
    }
    return total;
  };
  let best = guess, bestSum = -1;
  for (let c = -40; c <= 40; c += 4) {
    const f = guess * Math.pow(2, c / 1200), s = amp(f, 8, null);
    if (s > bestSum) { bestSum = s; best = f; }
  }
  const kMax = Math.min(top, Math.floor(0.45 * rate / best));
  const out = new Float64Array(kMax + 1);
  amp(best, kMax, out);
  return { f0: best, db: out };
}

module.exports = { measure };

if (require.main === module) {
  const [path, rateArg, t, guess, periods, top] = process.argv.slice(2);
  const rate = Number(rateArg), x = d.load(path);
  const m = measure(x, Math.round(Number(t) * rate), rate, Number(guess), Number(periods || 4), Number(top || 60));
  let line = `t ${t} f0 ${m.f0.toFixed(2)}:`;
  for (let k = 1; k < m.db.length; ++k) line += ' ' + m.db[k].toFixed(0);
  console.log(line);
}
