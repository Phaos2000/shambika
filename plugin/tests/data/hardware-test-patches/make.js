// Writes the Ambika SysEx patch dumps used by docs/filters/HARDWARE_TEST_PROTOCOL.md.
// Each is the controller's INIT patch with the protocol's edits. Run with
// `node make.js` in this folder; preset_test checks the files against the
// engine's INIT patch and the same edits.
'use strict';
const fs = require('fs');
const path = require('path');

// INIT patch (init_patch in controller/part.cc), 112 bytes.
const INIT = [
  1, 0, 0, 0,  2, 32, 244, 12,             // osc 1 saw; osc 2 square, range -12, detune 12
  32, 0, 31, 0, 0, 0, 0, 0,                // mixer: balance 32, sum, 31, sub square 1, levels 0
  96, 0, 0,  0, 0, 0,  24, 0,              // filter 1, filter 2, ENV 2 and LFO 2 to cutoff
  0, 40, 20, 60, 0, 39, 0, 0,              // ENV/LFO 1
  0, 40, 0, 40, 0, 47, 0, 0,               // ENV/LFO 2
  0, 40, 100, 40, 0, 63, 0, 0,             // ENV/LFO 3 (the VCA envelope)
  0, 72,                                   // voice LFO
  0, 0, 0,  0, 1, 0,  3, 2, 0,  3, 3, 0,  4, 0, 0,  4, 1, 0,  5, 6, 0,
  6, 12, 0,  11, 12, 0,  12, 6, 0,  2, 18, 63,  14, 18, 16,  16, 4, 32,  6, 4, 16,
  3, 4, 0,  4, 5, 0,  5, 11, 0,  11, 12, 0,  // modifiers
  0, 0, 0, 0, 0, 0, 0, 0,                  // padding
];
if (INIT.length !== 112) throw new Error('INIT is ' + INIT.length + ' bytes');

// Byte addresses.
const OSC1_SHAPE = 0, OSC1_PARAM = 1, OSC2_SHAPE = 4, MIX_BALANCE = 8;
const CUTOFF = 16, RESONANCE = 17, MODE = 18, ENV2_TO_CUTOFF = 22;
const ENV3_ATTACK = 40, ENV3_DECAY = 41, ENV3_SUSTAIN = 42, ENV3_RELEASE = 43;
const VIBRATO_AMOUNT = 50 + 13 * 3 + 2;
const NONE = 0, SAW = 1, SINE = 4, NOISE = 19, LP = 0, HP = 2;

// Common to every test: osc 2 off, osc 1 at full level, no ENV 2 to cutoff,
// VCA envelope A0 D0 S127 R0, no vibrato.
const common = {
  [OSC2_SHAPE]: NONE, [MIX_BALANCE]: 0, [ENV2_TO_CUTOFF]: 0,
  [ENV3_ATTACK]: 0, [ENV3_DECAY]: 0, [ENV3_SUSTAIN]: 127, [ENV3_RELEASE]: 0,
  [VIBRATO_AMOUNT]: 0,
};
const tests = {
  T1: { [OSC1_SHAPE]: NOISE, [OSC1_PARAM]: 63, [MODE]: LP, [CUTOFF]: 0, [RESONANCE]: 0 },
  T2: { [OSC1_SHAPE]: NONE, [MODE]: LP, [CUTOFF]: 60, [RESONANCE]: 40 },
  T3: { [OSC1_SHAPE]: SINE, [MODE]: LP, [CUTOFF]: 127, [RESONANCE]: 0, [MIX_BALANCE]: 55 },
  T4: { [OSC1_SHAPE]: NONE, [MODE]: HP, [CUTOFF]: 115, [RESONANCE]: 63 },
  T4b: { [OSC1_SHAPE]: SAW, [MODE]: HP, [CUTOFF]: 127, [RESONANCE]: 63 },
  T5: { [OSC1_SHAPE]: SINE, [MODE]: LP, [CUTOFF]: 127, [RESONANCE]: 0 },
  T5b: { [OSC1_SHAPE]: NOISE, [OSC1_PARAM]: 63, [MODE]: HP, [CUTOFF]: 0, [RESONANCE]: 0 },
  T6: { [OSC1_SHAPE]: SAW, [MODE]: LP, [CUTOFF]: 127, [RESONANCE]: 0 },
  T7: { [OSC1_SHAPE]: NOISE, [OSC1_PARAM]: 63, [MODE]: LP, [CUTOFF]: 60, [RESONANCE]: 0 },
};

// F0 00 21 02 00 04, command 1 (patch), argument 0 (current part), nibbles, checksum, F7.
function sysex(data) {
  const out = [0xf0, 0x00, 0x21, 0x02, 0x00, 0x04, 0x01, 0x00];
  let sum = 0;
  for (const b of data) { sum = (sum + b) & 0xff; out.push(b >> 4, b & 0x0f); }
  out.push(sum >> 4, sum & 0x0f, 0xf7);
  return Buffer.from(out);
}

for (const [name, edits] of Object.entries(tests)) {
  const data = INIT.slice();
  for (const [a, v] of Object.entries({ ...common, ...edits })) data[+a] = v;
  fs.writeFileSync(path.join(__dirname, name + '.syx'), sysex(data));
}
console.log('wrote ' + Object.keys(tests).join(', '));
