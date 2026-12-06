// Reproducible side-by-side measurements for the supplied B3 fatsweep pair.
// Uses only Node built-ins plus the local dsp.js FFT helper. Requires FFmpeg.
const fs = require('fs');
const path = require('path');
const { spectrum, rms, db } = require('./dsp');

const sampleRate = 44100;
const fftSize = 8192;
const hopSize = 1024;
const expectedFundamentalHz = 246.94165; // B3, A4 = 440 Hz
const [packageDir, outputDir] = process.argv.slice(2);

if (!packageDir || !outputDir) {
  console.error('Usage: node analyze_software_comparison.js <package-dir> <output-dir>');
  process.exit(2);
}

const pair = [
  {
    name: 'eureka_1_0_ripples_lp4',
    file: 'software-comparisons/plugin-eureka-1.0-fatsweep-b3-ripples-lp4.mp3',
  },
  {
    name: 'shambika_0_2_4_smr4_4pole',
    file: 'software-comparisons/plugin-shambika-0.2.4-fatsweep-b3-smr4.mp3',
  },
];

function decodeStereo(file) {
  const bytes = fs.readFileSync(file);
  if (bytes.length % 8 !== 0) throw new Error(`Unexpected stereo PCM length for ${file}`);
  const interleaved = new Float32Array(bytes.buffer, bytes.byteOffset, bytes.byteLength / 4);
  const left = new Float32Array(interleaved.length / 2);
  const right = new Float32Array(interleaved.length / 2);
  for (let i = 0; i < left.length; ++i) {
    left[i] = interleaved[i * 2];
    right[i] = interleaved[i * 2 + 1];
  }
  return { left, right };
}

function frameMetrics(signal, start) {
  const frameRms = rms(signal, start, fftSize);
  const framePeak = signal.subarray(start, start + fftSize).reduce((peak, value) => Math.max(peak, Math.abs(value)), 0);
  const mag = spectrum(signal, start, fftSize);
  let magnitudeSum = 0;
  let weightedFrequency = 0;
  let totalPower = 0;
  let cumulativePower = 0;
  let rolloff85 = 0;
  let harmonicPower = 0;
  let totalAudiblePower = 0;
  for (let bin = 1; bin < mag.length; ++bin) {
    const frequency = bin * sampleRate / fftSize;
    const magnitude = mag[bin];
    const power = magnitude * magnitude;
    magnitudeSum += magnitude;
    weightedFrequency += frequency * magnitude;
    totalPower += power;
    if (frequency >= 40 && frequency <= 10000) {
      totalAudiblePower += power;
      const nearestHarmonic = Math.round(frequency / expectedFundamentalHz);
      const harmonicFrequency = nearestHarmonic * expectedFundamentalHz;
      if (nearestHarmonic >= 1 && nearestHarmonic <= 32 && Math.abs(frequency - harmonicFrequency) <= 12) harmonicPower += power;
    }
  }
  for (let bin = 1; bin < mag.length; ++bin) {
    cumulativePower += mag[bin] * mag[bin];
    if (cumulativePower >= totalPower * 0.85) {
      rolloff85 = bin * sampleRate / fftSize;
      break;
    }
  }
  return {
    rmsDbfs: db(frameRms),
    peakDbfs: db(framePeak),
    spectralCentroidHz: magnitudeSum ? weightedFrequency / magnitudeSum : 0,
    rolloff85Hz: rolloff85,
    b3HarmonicPowerRatioDb: db(Math.sqrt(harmonicPower / Math.max(totalAudiblePower, 1e-20))),
  };
}

function percentile(values, fraction) {
  const sorted = values.slice().sort((a, b) => a - b);
  return sorted[Math.floor((sorted.length - 1) * fraction)];
}

fs.mkdirSync(outputDir, { recursive: true });
const frames = [];
const summaries = [];
for (const item of pair) {
  const sourcePath = path.join(packageDir, 'analysis', 'decoded', `${item.name}.f32`);
  const { left, right } = decodeStereo(sourcePath);
  const trackFrames = [];
  for (let start = 0; start + fftSize <= left.length; start += hopSize) {
    const leftMetrics = frameMetrics(left, start);
    const rightMetrics = frameMetrics(right, start);
    const row = {
      clip: item.name,
      timeSeconds: (start + fftSize / 2) / sampleRate,
      leftRmsDbfs: leftMetrics.rmsDbfs,
      rightRmsDbfs: rightMetrics.rmsDbfs,
      leftPeakDbfs: leftMetrics.peakDbfs,
      rightPeakDbfs: rightMetrics.peakDbfs,
      leftSpectralCentroidHz: leftMetrics.spectralCentroidHz,
      rightSpectralCentroidHz: rightMetrics.spectralCentroidHz,
      leftRolloff85Hz: leftMetrics.rolloff85Hz,
      rightRolloff85Hz: rightMetrics.rolloff85Hz,
      leftB3HarmonicPowerRatioDb: leftMetrics.b3HarmonicPowerRatioDb,
      rightB3HarmonicPowerRatioDb: rightMetrics.b3HarmonicPowerRatioDb,
    };
    frames.push(row);
    trackFrames.push(row);
  }
  const active = trackFrames.filter(row => row.leftRmsDbfs > -60 || row.rightRmsDbfs > -60);
  summaries.push({
    clip: item.name,
    durationSeconds: left.length / sampleRate,
    frameCount: trackFrames.length,
    activeFrameCount: active.length,
    medianLeftRmsDbfs: percentile(active.map(row => row.leftRmsDbfs), 0.5),
    medianLeftSpectralCentroidHz: percentile(active.map(row => row.leftSpectralCentroidHz), 0.5),
    medianLeftRolloff85Hz: percentile(active.map(row => row.leftRolloff85Hz), 0.5),
    medianLeftB3HarmonicPowerRatioDb: percentile(active.map(row => row.leftB3HarmonicPowerRatioDb), 0.5),
  });
}

const columns = Object.keys(frames[0]);
const escapeCsv = value => `"${String(value).replaceAll('"', '""')}"`;
fs.writeFileSync(path.join(outputDir, 'software-comparison-frame-metrics.csv'), [
  columns.join(','),
  ...frames.map(row => columns.map(column => escapeCsv(row[column])).join(',')),
].join('\n') + '\n');
fs.writeFileSync(path.join(outputDir, 'software-comparison-summary.json'), JSON.stringify({
  analysis: 'Sampled time-varying spectral descriptors of the user-supplied software render pair.',
  sampleRateHz: sampleRate,
  channelsAnalyzed: 'left and right separately',
  frameSizeSamples: fftSize,
  frameSizeMilliseconds: fftSize / sampleRate * 1000,
  hopSamples: hopSize,
  hopMilliseconds: hopSize / sampleRate * 1000,
  expectedB3FundamentalHz: expectedFundamentalHz,
  caveat: 'No parameter automation, render settings, gain matching or phase alignment were supplied. These are descriptive output statistics, not measured filter transfer functions or hardware results.',
  summaries,
}, null, 2) + '\n');
console.log(JSON.stringify(summaries, null, 2));
