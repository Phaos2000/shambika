// Small analysis helpers for raw mono float32 audio.
const fs = require('fs');

function load(path) {
  const b = fs.readFileSync(path);
  return new Float32Array(b.buffer, b.byteOffset, b.byteLength >> 2);
}

// In-place radix-2 FFT on separate real/imaginary arrays.
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; ++i) {
    let bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { let t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const ang = -2 * Math.PI / len, wr = Math.cos(ang), wi = Math.sin(ang);
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; ++k) {
        const a = i + k, b = a + len / 2;
        const xr = re[b] * cr - im[b] * ci, xi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi;
        const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
      }
    }
  }
}

// Hann-windowed magnitude spectrum (linear amplitude, a full-scale sine reads 1).
function spectrum(x, start, n) {
  const re = new Float64Array(n), im = new Float64Array(n);
  for (let i = 0; i < n; ++i) {
    const w = 0.5 - 0.5 * Math.cos(2 * Math.PI * i / n);
    re[i] = (start + i < x.length && start + i >= 0 ? x[start + i] : 0) * w;
  }
  fft(re, im);
  const mag = new Float64Array(n / 2);
  for (let i = 0; i < n / 2; ++i) mag[i] = Math.hypot(re[i], im[i]) * 4 / n;
  return mag;
}

function rms(x, start, n) {
  let s = 0;
  const end = Math.min(x.length, start + n);
  for (let i = Math.max(0, start); i < end; ++i) s += x[i] * x[i];
  return Math.sqrt(s / Math.max(1, end - Math.max(0, start)));
}

const db = (v) => 20 * Math.log10(Math.max(v, 1e-12));

// Fundamental by normalised autocorrelation between fmin and fmax.
function pitch(x, start, n, rate, fmin, fmax) {
  const lo = Math.floor(rate / fmax), hi = Math.ceil(rate / fmin);
  let best = 0, bestLag = 0, e0 = 0;
  for (let i = 0; i < n; ++i) e0 += x[start + i] * x[start + i];
  if (e0 < 1e-9) return 0;
  const r = new Float64Array(hi + 2);
  for (let lag = lo - 1; lag <= hi + 1; ++lag) {
    let s = 0;
    for (let i = 0; i + lag < n; ++i) s += x[start + i] * x[start + i + lag];
    r[lag] = s / e0;
  }
  for (let lag = lo; lag <= hi; ++lag) {
    // First strong peak: prefer the shortest lag within 0.93 of the best.
    if (r[lag] > r[lag - 1] && r[lag] >= r[lag + 1] && r[lag] > best * 1.07) { best = r[lag]; bestLag = lag; }
  }
  if (bestLag === 0 || best < 0.3) return 0;
  const a = r[bestLag - 1], b = r[bestLag], c = r[bestLag + 1];
  const frac = (a - c) / (2 * (a - 2 * b + c) || 1);
  return rate / (bestLag + frac);
}

// Peak magnitude near a frequency (+/- width bins), parabolic refinement.
function peakNear(mag, rate, n, freq, widthBins) {
  const centre = Math.round(freq * n / rate);
  let k = centre, m = 0;
  for (let i = Math.max(1, centre - widthBins); i <= Math.min(mag.length - 2, centre + widthBins); ++i)
    if (mag[i] > m) { m = mag[i]; k = i; }
  return { mag: m, freq: k * rate / n };
}

module.exports = { load, fft, spectrum, rms, db, pitch, peakNear };
