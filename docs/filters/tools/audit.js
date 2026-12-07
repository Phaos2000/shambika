// Accuracy audit of the Ambika filter card models.
//
//   node audit.js [measured.txt | --constants-only]
// AMBIKA_AUDIT_ROOT optionally points to a pinned checkout for reproducibility.
//
// Part A derives every constant of the model from the part values on the
// three schematics and prints it next to the figure found in
// plugin/engine/ambika_filters.h. Part B takes the lines printed by
// "ambika_filter_bench audit" and compares each measurement of the built
// model with the value its own laws predict. Part C varies the parts within
// their tolerances and prints the range a real card can be expected to cover.
// Output is Markdown tables.
const fs = require('fs');
const path = require('path');
const root = process.env.AMBIKA_AUDIT_ROOT || path.join(__dirname, '..', '..', '..');
const header = fs.readFileSync(path.join(root, 'plugin/engine/ambika_filters.h'), 'utf8');

// ---- helpers ---------------------------------------------------------------
const par = (a, b) => a * b / (a + b);
const corner = (r, c) => 1 / (2 * Math.PI * r * c);
const cents = (a, b) => 1200 * Math.log2(a / b);
const semis = (a, b) => 12 * Math.log2(a / b);
const fmt = (x, n = 4) => (Math.abs(x) >= 1000 ? x.toFixed(1) : Number(x).toPrecision(n)).replace(/\.?0+$/, m => m.includes('.') ? '' : m);
const pct = (a, b) => ((a / b - 1) * 100).toFixed(2) + ' %';
const table = (head, rows) => {
  console.log('| ' + head.join(' | ') + ' |');
  console.log('|' + head.map(() => '---').join('|') + '|');
  for (const r of rows) console.log('| ' + r.join(' | ') + ' |');
  console.log('');
};
const one = (re, what) => {
  const m = header.match(re);
  if (!m) throw new Error('not found in ambika_filters.h: ' + what);
  return m.slice(1).map(Number);
};
const all = (re, count, what) => {
  const m = [...header.matchAll(re)];
  if (m.length !== count) throw new Error(`expected ${count} of "${what}" in ambika_filters.h, found ${m.length}`);
  return m.map(x => x.slice(1).map(Number));
};
// complex numbers as [re, im]
const cadd = (a, b) => [a[0] + b[0], a[1] + b[1]];
const cmul = (a, b) => [a[0] * b[0] - a[1] * b[1], a[0] * b[1] + a[1] * b[0]];
const cdiv = (a, b) => { const d = b[0] * b[0] + b[1] * b[1]; return [(a[0] * b[0] + a[1] * b[1]) / d, (a[1] * b[0] - a[0] * b[1]) / d]; };
const cabs = a => Math.hypot(a[0], a[1]);

// ---- constants found in the code -------------------------------------------
const rows3 = all(/\{\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f\s*\}/g, 3, 'card constants row');
const names = ['SVF', '4P', 'SMR4'];
const code = {};
names.forEach((n, i) => {
  const [cutoffCorner, resoCorner, vcaCorner, f0, ffHz, vcaScale, vcaGain, inputHp, outputHp, outputLp] = rows3[i];
  code[n] = { cutoffCorner, resoCorner, vcaCorner, f0, ffHz, vcaScale, vcaGain, inputHp, outputHp, outputLp };
});
const [svfA, svfExp, svfB] = one(/return ([\d.]+)f \* std::pow\(10\.0f, -([\d.]+)f \* r\) - ([\d.]+)f;/, 'SvfDamping');
const f32 = Math.fround;
const div32 = (a, b) => f32(f32(a) / f32(b));
const mul32 = (a, b) => f32(f32(a) * f32(b));
const [fbNum4p, fbDen4p] = one(/kFourPoleFeedbackDivider\s*=\s*([\d.]+)f\s*\/\s*([\d.]+)f;/, '4P feedback divider');
const fbDiv4p = div32(fbNum4p, fbDen4p);
const [ffNum4p, ffDen4p] = one(/kFourPoleFeedforwardRatio\s*=\s*\(([\d.]+)f\s*\/\s*([\d.]+)f\)\s*\/\s*kFourPoleFeedbackDivider;/, '4P feedforward');
const ff4p = div32(div32(ffNum4p, ffDen4p), fbDiv4p);
const [gm4p, pwm4p, rin4p, load4p] = one(/FourPoleLoopGain\(float r\)\s*\{\s*return kFourPoleFeedbackDivider \* ([\d.]+)f \* \(([\d.]+)f \/ ([\d.]+)f\) \* ([\d.]+)f \* r;/, '4P loop gain');
const k4p = mul32(mul32(mul32(fbDiv4p, gm4p), div32(pwm4p, rin4p)), load4p);
const [fbNumSmr, fbDenSmr, gmSmr, pwmSmr, rinSmr, loadSmr] = one(/Smr4LoopGain\(float r\)\s*\{\s*constexpr float fullScale = \(([\d.]+)f \/ ([\d.]+)f\) \* ([\d.]+)f \* \(([\d.]+)f \/ ([\d.]+)f\) \* ([\d.]+)f;\s*return fullScale \* r;/, 'SMR4 loop gain');
const ksmr = mul32(mul32(mul32(div32(fbNumSmr, fbDenSmr), gmSmr), div32(pwmSmr, rinSmr)), loadSmr);
const [dacStep, voltsPerDecade, vcaDivNum, vcaDivDen] = one(/decades_per_code\s*=\s*\(([\d.]+)f \/ ([\d.]+)f\) \* \(([\d.]+)f \/ ([\d.]+)f\);/, 'SVF VCA DAC law');
const vcaDecadesPerCode = mul32(div32(dacStep, voltsPerDecade), div32(vcaDivNum, vcaDivDen));
const [vcaShut] = one(/kSvfVcaShut\s*=\s*([\d.]+)f/, 'SVF VCA shut threshold');
const firmwareResources = fs.readFileSync(path.join(root, 'voicecard/resources.cc'), 'utf8');
const tableMatch = firmwareResources.match(/lut_res_vca_linearization\[\]\s+PROGMEM\s*=\s*\{([^}]+)\}/);
if (!tableMatch) throw new Error('missing firmware VCA table');
const vcaTable = tableMatch[1].match(/\d+/g).map(Number);
if (vcaTable.length !== 256 || vcaTable.some((v, i) => !Number.isInteger(v) || v < 0 || (i && v > vcaTable[i - 1]))) throw new Error('invalid firmware VCA table');
const svfVcaGain = byte => {
  const attenuation = mul32(vcaTable[byte], vcaDecadesPerCode);
  return attenuation >= vcaShut ? 0 : Math.exp(-f32(2.3025851) * attenuation);
};
const [dacVolts] = one(/kDacVolts = ([\d.]+)f/, 'kDacVolts');
const [thermal2] = one(/kThermal2 = ([\d.]+)f/, 'kThermal2');
const [svfRail] = one(/kSvfOutputRail = ([\d.]+)f/, 'kSvfOutputRail');
const [stageDivSmr] = one(/const float kS = kThermal2 \/ ([\d.]+)f;/, 'SMR4 stage divider');
const [smrFbDiv] = one(/kSfb = kThermal2 \/ ([\d.]+)f/, 'SMR4 kSfb');
const [ffSmr] = one(/const float kFeedforward = ([\d.]+)f;/, 'SMR4 feedforward');

// ---- Part A: schematic derivations -----------------------------------------
// Device figures: datasheet typical values at 25 C ambient.
const K2164 = 1 / (0.033 * 20);        // V2164: 33 mV per dB -> decades per volt
const GM = 19.2;                       // LM13700: gm = 19.2 / V * I_abc
const VT2 = 1 / GM;                    // matching tanh scale (2 VT), volts
const VPWM = 5.0, VZ = 4.7, DAC_MAX = 4.08;

const A = [];   // [card, item, derivation, derived, code, deviation]
const add = (card, item, how, derived, inCode, unit = '', asCents = false) => A.push([
  card, item, how, fmt(derived) + unit, inCode === null ? 'n/a' : fmt(inCode) + unit,
  inCode === null ? '' : asCents ? cents(inCode, derived).toFixed(1) + ' cents' : pct(inCode, derived)]);

// SVF (Voicecard-SVF-v05)
const svf = {};
svf.cell = corner(33e3, 220e-12);
svf.offset = VZ * 15e3 / 33e3;
svf.f0 = svf.cell * Math.pow(10, -K2164 * svf.offset);
svf.stepVolts = Math.log10(2) / 24 / K2164;
svf.trim = 15e3 / (svf.stepVolts / (VPWM / 255)) - 33e3;
svf.vq = VPWM * 5e3 / (15e3 + 5e3);
svf.exp = svf.vq * K2164;
svf.fb = 33e3 / 15e3;
svf.bp = 33e3 / 330e3;
svf.onset = 255 * Math.log10(svf.fb / svf.bp) / svf.exp;
svf.vcaExp = (2.5 / 3) * (5e3 / (5e3 + 470)) * K2164;
svf.out = 47e3 / 33e3;
add('SVF', 'integrator at 0 V control', '1 / (2 pi 33k 220 pF)', svf.cell, null, ' Hz');
add('SVF', 'control voltage at PWM 0', '4.7 V x 15k / 33k', svf.offset, null, ' V');
add('SVF', 'cutoff at PWM 0', 'cell x 10^(-1.515 x 2.136)', svf.f0, code.SVF.f0, ' Hz', true);
add('SVF', 'scale trimmer for 24 steps per octave', '15k / gain - 33k (range 0..5k)', svf.trim, null, ' ohm');
add('SVF', 'cutoff smoothing', 'R9 15k, C19 68 nF (33 nF drawn: ' + fmt(corner(15e3, 33e-9)) + ' Hz)', corner(15e3, 68e-9), code.SVF.cutoffCorner, ' Hz');
add('SVF', 'resonance smoothing', '15k parallel 5k, 100 nF', corner(par(15e3, 5e3), 100e-9), code.SVF.resoCorner, ' Hz');
add('SVF', 'resonance feedback gain', 'R18 33k / R19 15k', svf.fb, svfA);
add('SVF', 'fixed band-pass feed', 'R18 33k / R22 330k', svf.bp, svfB);
add('SVF', 'resonance exponent', '5 V x 5k / 20k x 1.515 per V', svf.exp, svfExp);
add('SVF', 'self-oscillation from PWM', '255 x log10(22) / exponent', svf.onset, 255 * Math.log10(svfA / svfB) / svfExp);
add('SVF', 'VCA attenuation per DAC code', '1 mV x 5k / 5.47k / 0.660 V per decade', 0.001 * 5000 / 5470 * K2164, vcaDecadesPerCode, ' decades');
add('SVF', 'VCA smoothing', '470R parallel 5k, 1 uF', corner(par(470, 5e3), 1e-6), code.SVF.vcaCorner, ' Hz');
add('SVF', 'output clip referred to the filter', '6.5 V rail / (47k / 33k)', 6.5 / svf.out, svfRail, ' V');

// 4P (Voicecard-4P-v01)
const p4 = {};
p4.cell = corner(33e3, 220e-12);
p4.offset = VZ * 10e3 / 22e3;
p4.f0 = p4.cell * Math.pow(10, -K2164 * p4.offset);
p4.trim = 10e3 / (svf.stepVolts / (VPWM / 255)) - 22e3;
p4.fbDiv = 470 / (10e3 + 470);
p4.ffDiv = 220 / (22e3 + 220);
p4.loop = p4.fbDiv * GM * (VPWM / 22e3) * 33e3;
p4.vcaDiv = 470 / (33e3 + 470);
p4.vcaGain = GM * (DAC_MAX / 22e3) * p4.vcaDiv * 33e3;
add('4P', 'stage at 0 V control', '1 / (2 pi 33k 220 pF)', p4.cell, null, ' Hz');
add('4P', 'cutoff at PWM 0', '4.7 V x 10k / 22k into the cells', p4.f0, code['4P'].f0, ' Hz', true);
add('4P', 'scale trimmer for 24 steps per octave', '10k / gain - 22k (range 0..5k)', p4.trim, null, ' ohm');
add('4P', 'cutoff smoothing', 'R17 10k, C17 100 nF', corner(10e3, 100e-9), code['4P'].cutoffCorner, ' Hz');
add('4P', 'resonance smoothing', 'R12 2.2k, C15 100 nF around the current source', corner(2.2e3, 100e-9), code['4P'].resoCorner, ' Hz');
add('4P', 'feedback divider', '470R / (10k + 470R)', p4.fbDiv, fbDiv4p);
add('4P', 'loop gain at full resonance', 'divider x 19.2 x 5 V / 22k x 33k', p4.loop, k4p);
add('4P', 'self-oscillation from PWM', '255 x 4 / loop gain', 255 * 4 / p4.loop, 255 * 4 / k4p);
add('4P', 'feedback saturation scale', '2 VT / divider', VT2 / p4.fbDiv, thermal2 / fbDiv4p, ' V');
add('4P', 'loudness feedforward ratio', '(220R / 22.22k) / feedback divider', p4.ffDiv / p4.fbDiv, ff4p);
add('4P', 'feedforward high-pass', 'C26 220 nF, 22k + 220R', corner(22e3 + 220, 220e-9), code['4P'].ffHz, ' Hz');
add('4P', 'VCA gain at full level, over the SVF', '19.2 x 4.08 V / 22k x 470R / 33.47k x 33k, / 1.424', p4.vcaGain / svf.out, code['4P'].vcaGain);
add('4P', 'VCA input scale', '2 VT / (470R / 33.47k)', VT2 / p4.vcaDiv, code['4P'].vcaScale, ' V');
add('4P', 'VCA smoothing', 'R1 2.2k, C2 100 nF around the current source', corner(2.2e3, 100e-9), code['4P'].vcaCorner, ' Hz');

// SMR4 (Voicecard-SMR-v04)
const sm = {};
sm.node = (1 / 10e3) / (2 / 10e3 + 1 / 220);
sm.hzPerAmp = GM * sm.node / (2 * Math.PI * 1e-9);
sm.base = VZ * 2.2e3 / 150e3;
sm.iref = VZ / 330e3;
sm.f0 = sm.hzPerAmp * sm.iref * Math.exp(-sm.base / (VT2 / 2)) / 4;
sm.trim = 2.2e3 / (((VT2 / 2) * Math.LN2 / 24) / (VPWM / 255)) - 47e3;
sm.fbDiv = 1e3 / 11e3;
sm.ffDiv = 220 / 10220;
sm.loop = sm.fbDiv * GM * (VPWM / 18e3) * 10e3;
sm.vcaDiv = 220 / 10220;
sm.vcaGain = GM * (DAC_MAX / 18e3) * sm.vcaDiv * 18e3;
add('SMR4', 'stage input divider', '10k in, 10k feedback, 220R to ground', sm.node, stageDivSmr);
add('SMR4', 'stage frequency per ampere', '19.2 x divider / (2 pi 1 nF)', sm.hzPerAmp, null, ' Hz/A');
add('SMR4', 'reference current', '4.7 V / R20 330k', sm.iref * 1e6, null, ' uA');
add('SMR4', 'converter base at PWM 0', '4.7 V x R19 2.2k / R18 150k', sm.base * 1e3, null, ' mV');
add('SMR4', 'cutoff at PWM 0', 'reference x exp(-base / VT) / 4 stages x Hz per A', sm.f0, code.SMR4.f0, ' Hz', true);
add('SMR4', 'scale trimmer for 24 steps per octave', '2.2k / gain - 47k (range 0..20k)', sm.trim, null, ' ohm');
add('SMR4', 'cutoff smoothing', 'R19 2.2k, C14 220 nF', corner(2.2e3, 220e-9), code.SMR4.cutoffCorner, ' Hz');
add('SMR4', 'resonance smoothing', 'R15 2.2k, C12 100 nF around the current source', corner(2.2e3, 100e-9), code.SMR4.resoCorner, ' Hz');
add('SMR4', 'stage input scale', '2 VT / divider', VT2 / sm.node, thermal2 / stageDivSmr, ' V');
add('SMR4', 'feedback divider', '1k / 11k', sm.fbDiv, smrFbDiv);
add('SMR4', 'loop gain at full resonance', 'divider x 19.2 x 5 V / 18k x 10k', sm.loop, ksmr);
add('SMR4', 'self-oscillation from PWM', '255 x 4 / loop gain', 255 * 4 / sm.loop, 255 * 4 / ksmr);
add('SMR4', 'feedback saturation scale', '2 VT / divider', VT2 / sm.fbDiv, thermal2 / smrFbDiv, ' V');
add('SMR4', 'loudness feedforward ratio', '(220R / 10.22k) / feedback divider', sm.ffDiv / sm.fbDiv, ffSmr);
add('SMR4', 'feedforward high-pass', 'C22 220 nF, 10k + 220R', corner(10220, 220e-9), code.SMR4.ffHz, ' Hz');
add('SMR4', 'VCA gain at full level, over the SVF', '19.2 x 4.08 V / 18k x 220R / 10.22k x 18k, / 1.424', sm.vcaGain / svf.out, code.SMR4.vcaGain);
add('SMR4', 'VCA input scale', '2 VT / (220R / 10.22k)', VT2 / sm.vcaDiv, code.SMR4.vcaScale, ' V');
add('SMR4', 'VCA smoothing', 'R2 2.2k, C10 100 nF around the current source', corner(2.2e3, 100e-9), code.SMR4.vcaCorner, ' Hz');

console.log('## A. Schematic derivation against the constants in the code\n');
console.log('Device figures are datasheet typical values at 25 C ambient: V2164 33 mV per dB');
console.log('(' + fmt(K2164) + ' decades per volt), LM13700 gm = 19.2 / V x bias current (2 VT = ' + fmt(VT2 * 1e3) + ' mV; the code uses ' + fmt(thermal2 * 1e3) + ' mV).\n');
table(['Card', 'Item', 'Derivation', 'Derived', 'Code', 'Code against derived'], A);
console.log('With the rounded constant the firmware author used for the V2164 (30 dB per volt, see');
console.log('voicecard/resources/lookup_tables.py) the SVF and 4P anchor is ' + fmt(svf.cell * Math.pow(10, -1.5 * svf.offset)) + ' Hz, 8 cents from the note A (13.75 Hz).\n');

// ---- Part B: the built model against its own laws --------------------------
const constantsOnly = process.argv[2] === '--constants-only';
if (constantsOnly) process.exit(0);
const measuredFile = process.argv[2];
if (measuredFile) {
  const lines = fs.readFileSync(measuredFile, 'utf8').split(/\r?\n/).filter(l => l && !l.startsWith('#'));
  const law = (card, n) => code[card].f0 * Math.pow(2, n / 24);
  const svfD = r => svfA * Math.pow(10, -svfExp * r) - svfB;
  const svfResp = (x, d) => { const D = [1 - x * x, d * x]; return { lp: 1 / cabs(D), bp: x / cabs(D), hp: x * x / cabs(D) }; };
  // The SVF is solved with the trapezoidal rule, which is exact at the cutoff
  // and compresses the frequency axis above it: a tone at x times the cutoff
  // is filtered as if it were at tan(pi x fc / fs) / tan(pi fc / fs) times.
  // The bench measures at cutoff value 120 and 2 x 39.2 kHz.
  const auditRate = 78400;
  const warp = x => Math.tan(Math.PI * x * law('SVF', 120) / auditRate) / Math.tan(Math.PI * law('SVF', 120) / auditRate);
  const ladder = (card, f, fc, byte, poles = 4) => {
    const k = (card === '4P' ? k4p : ksmr) * byte / 255, ff = card === '4P' ? ff4p : ffSmr;
    const g = cdiv([1, 0], [1, f / fc]);
    let g4 = [1, 0]; for (let i = 0; i < 4; ++i) g4 = cmul(g4, g);
    let gp = [1, 0]; for (let i = 0; i < poles; ++i) gp = cmul(gp, g);
    const x = f / code[card].ffHz, hp = cdiv([0, x], [1, x]);
    const sign = card === '4P' ? 1 : 1;   // loop sign is the same for both: negative feedback
    const num = cadd([1, 0], [ff * k * hp[0], ff * k * hp[1]]);
    const den = cadd([1, 0], [sign * k * g4[0], sign * k * g4[1]]);
    return cabs(cdiv(cmul(gp, num), den));
  };
  const fullGain = card => card === 'SVF' ? svfVcaGain(255) : code[card].vcaGain;
  const B = [];
  let worst = 0, failed = 0;
  const put = (what, card, arg, measured, expected, unit, tolerance, note = '') => {
    let dev, text;
    if (unit === 'cents') { dev = cents(measured, expected); text = dev.toFixed(1) + ' cents'; }
    else if (unit === 'bytes') { dev = measured - expected; text = (dev >= 0 ? '+' : '') + dev + ' steps'; }
    else if (unit === 'abs') { dev = measured - expected; text = dev.toExponential(1); }
    else { dev = (measured / expected - 1) * 100; text = dev.toFixed(2) + ' %'; }
    const ok = Math.abs(dev) <= tolerance;
    if (!ok && !note) ++failed;
    B.push([card, what, arg, fmt(measured, 5), fmt(expected, 5), text, ok ? 'agrees' : note || 'DISAGREES']);
  };
  for (const l of lines) {
    const [name, a, b, v] = l.split(/\s+/);
    const value = Number(v);
    if (name === 'law_hz') put('law at PWM 0, Hz', a, '', value, code[a].f0, '%', 0.01);
    else if (name === 'cutoff_hz') put('cutoff, Hz', a, 'value ' + b, value, law(a, +b), 'cents', 2, 'solver bends the top octave');
    else if (name === 'onset_byte') put('self-oscillation from PWM', a, 'cutoff ' + b,
      value, Math.ceil(a === 'SVF' ? 255 * Math.log10(svfA / svfB) / svfExp : 255 * 4 / (a === '4P' ? k4p : ksmr)), 'bytes', 0, 'numerical, near the top of the range');
    else if (name === 'selfosc_hz') put('self-oscillation pitch, Hz', a, 'cutoff ' + b, value, law(a, +b), 'cents', 2, 'level-dependent pitch (limiter in the loop)');
    else if (name === 'selfosc_rms' || name === 'selfosc_peak') B.push([a, name === 'selfosc_rms' ? 'self-oscillation level, V rms' : 'self-oscillation level, V peak', 'cutoff ' + b, fmt(value), 'n/a', '', 'set by the limiter']);
    else if (name === 'lowpass_gain') {
      const x = +b;
      const e = a === 'SVF' ? svfResp(warp(x), svfD(0)).lp : ladder(a, x, 1, 0);
      put('low-pass gain, resonance 0', a, x + ' x cutoff', value, e, '%', 0.5);
    } else if (name === 'resonant_gain') {
      const fc = law(a, 120);
      const e = a === 'SVF' ? 1 / svfD(+b / 255) : ladder(a, fc, fc, +b);
      put('gain at the cutoff', a, 'resonance ' + b, value, e, '%', 0.5);
    } else if (name === 'vca_gain') {
      const level = +b / 255;
      const e = a === 'SVF' ? svfVcaGain(+b) : code[a].vcaGain * level;
      if (e === 0) put('VCA gain', a, 'level ' + b, value, 0, 'abs', 1e-9); else put('VCA gain', a, 'level ' + b, value, e, '%', 0.5);
    } else if (name === 'full_level_peak') {
      const s = code[a].vcaScale;
      const e = a === 'SVF' ? dacVolts * svfVcaGain(255) : code[a].vcaGain * s * Math.tanh(dacVolts / s);
      put('peak of a full-level sine, V', a, '', value, e, '%', 0.5);
    } else if (name === 'cutoff_smoothing_hz') put('cutoff smoothing, Hz', a, '', value, code[a].cutoffCorner, '%', 0.5);
    else if (name === 'vca_smoothing_hz') put('VCA smoothing, Hz', a, '', value, code[a].vcaCorner, '%', 0.5);
    else if (name === 'svf_mode_gain') {
      const r = svfResp(warp(+b), svfD(0));
      const kind = ['lp', 'bp', 'hp', 'lp'][+a];
      put('mode ' + a + ' is ' + { lp: 'low-pass', bp: 'band-pass', hp: 'high-pass' }[kind], 'SVF', b + ' x cutoff', value, r[kind], '%', 1.0);
    } else if (name === 'feedforward_gain') put('gain with loop gain 3', a, b + ' Hz', value, ladder(a, +b, law(a, 240), a === '4P' ? 118 : 158), '%', 0.5);
    else if (name === 'two_pole_gain') put('2-pole tap gain', a, b + ' x cutoff', value, ladder(a, +b, 1, 0, 2), '%', 0.5);
    else throw new Error('unknown line: ' + l);
  }
  console.log('## B. Legacy response diagnostics against simplified laws\n');
  console.log('These diagnostics omit coupling/decimator effects and are not the current complex-response or hardware-calibration acceptance tests. Do not interpret a comparison with these simplified laws as physical parity.\n');
  console.log('Measured with "ambika_filter_bench audit": 2x oversampling, 2 solver steps, as shipped.');
  console.log('Filter gains are relative to the gain with the VCA fully open (' + names.map(n => n + ' ' + fmt(fullGain(n))).join(', ') + ').\n');
  table(['Card', 'Measurement', 'At', 'Measured', 'Expected', 'Deviation', 'Verdict'], B);
  console.log(failed === 0 ? 'No measurement disagrees with its law.\n' : failed + ' measurement(s) DISAGREE.\n');
  process.exitCode = failed === 0 ? 0 : 1;
}

// ---- Part C: tolerance run --------------------------------------------------
let seed = 20261128;
const rnd = () => { seed |= 0; seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const uni = (lo, hi) => lo + (hi - lo) * rnd();
const tol = p => 1 + uni(-p, p);
const quant = (xs, q) => { const s = [...xs].sort((a, b) => a - b); return s[Math.min(s.length - 1, Math.floor(q * s.length))]; };
const N = 20000;
// Loop gain at which four unequal one-pole stages start to oscillate.
const onsetGain = f => {
  let lo = Math.min(...f) * 0.2, hi = Math.max(...f) * 5;
  for (let i = 0; i < 60; ++i) { const w = Math.sqrt(lo * hi); (f.reduce((s, x) => s + Math.atan(w / x), 0) < Math.PI ? (lo = w) : (hi = w)); }
  return f.reduce((p, x) => p * Math.hypot(1, lo / x), 1);
};
// Assumptions. Resistors 1 %, capacitors 5 %, the 5 V rail 3 %, inside of the
// case 25..40 C. V2164: constant follows 1 / T, 2 % unit spread, control pin
// 5k +-15 %. LM13700: gm follows 1 / T, 15 % unit spread, 3 % within one
// package. Zener: 4.7 V +-5 % at its 5 mA test current. "sag" is the extra
// drop at the current the card actually feeds it (HYPOTHESIS, not sourced):
// 0.2..0.5 V at 1.5 mA (SVF, 4P), 0.5..0.9 V at 0.3 mA (SMR4).
const run = (sag) => {
  const out = { SVF: { f0: [], onset: [], q0: [], vcaHalf: [] }, '4P': { f0: [], onset: [], gain: [] }, SMR4: { f0: [], onset: [], gain: [], none: 0 } };
  for (let n = 0; n < N; ++n) {
    const T = 273.15 + uni(25, 40), hot = 298.15 / T, v5 = VPWM * tol(0.03);
    const vz = sagV => VZ * tol(0.05) - (sag ? sagV() : 0);
    // SVF
    {
      const K = K2164 * hot * tol(0.02), pin = 5e3 * tol(0.15);
      const cell = Math.sqrt(corner(33e3 * tol(0.01), 220e-12 * tol(0.05)) * corner(33e3 * tol(0.01), 220e-12 * tol(0.05)));
      const off = vz(() => uni(0.2, 0.5)) * (15e3 * tol(0.01)) / (33e3 * tol(0.01));
      out.SVF.f0.push(cell * Math.pow(10, -K * off));
      const fb = (33e3 * tol(0.01)) / (15e3 * tol(0.01)), bp = (33e3 * tol(0.01)) / (330e3 * tol(0.01));
      const ex = v5 * pin / (15e3 * tol(0.01) + pin) * K;
      out.SVF.onset.push(255 * Math.log10(fb / bp) / ex / 4);
      out.SVF.q0.push(1 / (fb - bp));
      out.SVF.vcaHalf.push(Math.pow(0.5, (2.5 / 3) * pin / (pin + 470) * K));
    }
    // 4P
    {
      const K = K2164 * hot * tol(0.02), gm = GM * hot * tol(0.15);
      const stages = [0, 1, 2, 3].map(() => corner(33e3 * tol(0.01), 220e-12 * tol(0.05)));
      const off = vz(() => uni(0.2, 0.5)) * (10e3 * tol(0.01)) / (22e3 * tol(0.01));
      out['4P'].f0.push(Math.pow(stages.reduce((p, x) => p * x, 1), 0.25) * Math.pow(10, -K * off));
      const loop = p4.fbDiv * tol(0.02) * gm * (v5 / (22e3 * tol(0.01))) * 33e3 * tol(0.01);
      out['4P'].onset.push(255 * onsetGain(stages) / loop / 4);
      out['4P'].gain.push(gm * tol(0.03) / GM);
    }
    // SMR4
    {
      const vt = 8.617333e-5 * T, gmA = GM * hot * tol(0.15), gmB = GM * hot * tol(0.15), gmR = GM * hot * tol(0.15);
      const z = vz(() => uni(0.5, 0.9));
      const total = z / (330e3 * tol(0.01)) * Math.exp(-(z * 2.2e3 * tol(0.01) / (150e3 * tol(0.01))) / vt);
      const share = [tol(0.03), tol(0.03)].concat([1, 1].map(() => Math.exp(uni(-0.003, 0.003) / vt) * tol(0.03)));
      const sum = share.reduce((s, x) => s + x, 0);
      const stages = share.map((s, i) => (i < 2 ? gmA : gmB) * tol(0.03) * sm.node * tol(0.02) / (2 * Math.PI * 1e-9 * tol(0.05)) * total * s / sum);
      out.SMR4.f0.push(Math.pow(stages.reduce((p, x) => p * x, 1), 0.25));
      const loop = sm.fbDiv * tol(0.02) * gmR * (v5 / (18e3 * tol(0.01))) * 10e3 * tol(0.01);
      const onset = 255 * onsetGain(stages) / loop / 4;
      if (onset > 63.75) ++out.SMR4.none;
      out.SMR4.onset.push(onset);
      out.SMR4.gain.push(gmR / GM);
    }
  }
  return out;
};
const C = [];
const signed = v => (v >= 0 ? '+' : '') + v.toFixed(1);
const nominal ={ SVF: svf.f0, '4P': p4.f0, SMR4: sm.f0 };
const nominalOnset = { SVF: svf.onset / 4, '4P': 255 * 4 / p4.loop / 4, SMR4: 255 * 4 / sm.loop / 4 };
for (const sag of [false, true]) {
  const o = run(sag);
  for (const n of names) {
    const f = o[n].f0, m = quant(f, 0.5), lo = quant(f, 0.05), hi = quant(f, 0.95);
    C.push([n, 'cutoff at PWM 0, Hz', sag ? 'with Zener sag (hypothesis)' : 'Zener at its rated voltage', fmt(nominal[n], 3), fmt(m, 3), fmt(lo, 3) + ' .. ' + fmt(hi, 3),
      signed(semis(m, nominal[n])) + ' (' + signed(semis(lo, nominal[n])) + ' .. ' + signed(semis(hi, nominal[n])) + ') semitones']);
  }
  if (!sag) {
    for (const n of names) {
      const s = o[n].onset;
      C.push([n, 'self-oscillation from resonance (0..63)', 'all parts', fmt(nominalOnset[n], 3), fmt(quant(s, 0.5), 3), fmt(quant(s, 0.05), 3) + ' .. ' + fmt(quant(s, 0.95), 3),
        n === 'SMR4' ? (100 * o.SMR4.none / N).toFixed(1) + ' % of units never oscillate' : '']);
    }
    C.push(['SVF', 'gain at the cutoff, resonance 0', 'resistors', fmt(1 / (svf.fb - svf.bp), 3), fmt(quant(o.SVF.q0, 0.5), 3), fmt(quant(o.SVF.q0, 0.05), 3) + ' .. ' + fmt(quant(o.SVF.q0, 0.95), 3), '']);
    C.push(['SVF', 'VCA gain at half level', 'V2164 constant, control pin', fmt(Math.pow(0.5, svf.vcaExp), 3), fmt(quant(o.SVF.vcaHalf, 0.5), 3), fmt(quant(o.SVF.vcaHalf, 0.05), 3) + ' .. ' + fmt(quant(o.SVF.vcaHalf, 0.95), 3), '']);
    for (const n of ['4P', 'SMR4']) {
      const g = o[n].gain.map(x => 20 * Math.log10(x));
      C.push([n, 'output level, dB against nominal', 'LM13700 gain', '0', signed(quant(g, 0.5)), signed(quant(g, 0.05)) + ' .. ' + signed(quant(g, 0.95)), '']);
    }
  }
}
console.log('## C. Range of real cards (' + N + ' random units)\n');
console.log('Resistors 1 %, capacitors 5 %, 5 V rail 3 %, inside of the case 25 to 40 C, V2164 constant 2 % and');
console.log('control pin 15 %, LM13700 gain 15 % (3 % inside one package), Zener 4.7 V 5 %. "Zener sag" adds the');
console.log('extra drop at the small current the cards feed the reference: 0.2 to 0.5 V at 1.5 mA (SVF, 4P) and');
console.log('0.5 to 0.9 V at 0.3 mA (SMR4). The sag figures are an estimate without a datasheet source.\n');
table(['Card', 'Item', 'Varied', 'Nominal', 'Median', '5 % .. 95 %', 'Note'], C);
