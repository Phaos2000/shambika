# Ambika filter cards: measurements wanted from owners

Shambika models the three Ambika voice cards (SVF, 4P, SMR4) from their schematics. Some details can only be settled by measuring a real card. If you own an Ambika, each test below takes a few minutes. Send the results back with the form at the end.

All values are front-panel values: cutoff 0-127, resonance 0-63, envelope sustain 0-127, Osc Mix 0-63.

## Setup (all tests)

- Record one voice card's own output (the per-voice jack if your unit has one, otherwise the main output with only that voice playing) into an audio interface at **96 kHz, 24-bit**. Use a short, plain instrument cable, a line input with no processing, and leave about 12 dB of headroom (peaks near -12 dBFS at the loudest setting in the test).
- Before you record, write down: the card type and revision (printed on the PCB, for example "SVF v05"), where the cutoff (V/oct) trimmer is set if you know it, the room temperature, and how long the unit has been switched on (let it warm up for 15 minutes).
- Each test has a patch file (below). Send it to the Ambika as SysEx; it loads into the current part. Then change only what the test lists. Voice: one, with the part in MONO. Play at velocity 127, with no pitch bend or modulation wheel.
- Play **E4** (MIDI note 64) unless a test says otherwise. The cutoff follows the keyboard, and E4 is the note at which it sits exactly at the panel value.
- For every test, also record 2 seconds of silence (no note playing) at the same settings. That gives us the noise floor.

### Patch files

| File | Test | Contents |
|---|---|---|
| `T1.syx` | T1 | noise, LP, cutoff 0, resonance 0 |
| `T2.syx` | T2 | no oscillator, LP, cutoff 60, resonance 40 |
| `T3.syx` | T3 | sine, LP, cutoff 127, resonance 0, Osc Mix 55 |
| `T4.syx` | T4 | no oscillator, HP, cutoff 115, resonance 63 |
| `T4b.syx` | T4 | saw, HP, cutoff 127, resonance 63 |
| `T5.syx` | T5 | sine, LP, cutoff 127, resonance 0 |
| `T5b.syx` | T5 | noise, HP, cutoff 0, resonance 0 |
| `T6.syx` | T6 | saw, LP, cutoff 127, resonance 0 |
| `T7.syx` | T7 | noise, LP, cutoff 60, resonance 0 |

To set them by hand instead, start from INIT PATCH and set:

- Osc 2 shape: none. Osc Mix: 0 (oscillator 1 at full level). Sub, noise, fuzz and crush stay at 0.
- ENV 2 to cutoff: 0. ENV 3 (the VCA envelope): attack 0, decay 0, sustain 127, release 0.
- Modulation 14 (LFO 4 to oscillator coarse tune, the INIT vibrato): amount 0.
- Filter 2: leave as in INIT PATCH.
- Then the oscillator 1 shape, filter mode, cutoff, resonance and Osc Mix from the table. "Noise" is the oscillator 1 shape noise with parameter 63.

With oscillator 2 off, Osc Mix sets oscillator 1's level: 0 is full level, 15 about 76 %, 31 about 51 %, 47 about 26 %, 55 about 14 %.

## Tests

Each test lists what to set, what to record, what we measure, what the model predicts, and the result that confirms or disproves the model.

### T1. Cutoff at 0, and cutoff scale

Set: `T1.syx`. Hold E4. Record 10 s at each cutoff: **0, 12, 24, 36, 48, 60, 72, 84, 96**.

Measure: the -3 dB frequency of the noise spectrum at each value (we will do this from your files).

Model: one cutoff step per semitone (12 per octave). At cutoff 0 the cutoff is about **12.7 Hz on the SVF and 4P, 16.2 Hz on the SMR4**. At cutoff 60 it is **406 Hz (SVF, 4P) and 518 Hz (SMR4)**.

Confirms: each step of 12 is one octave (within ±5 %), and cutoff 60 is within a third of an octave of the figure above. Disproves: a different spacing (the trimmer then sets something we have not modelled), or a cutoff-0 point more than half an octave away (the reference voltage or the exponential converter differs from the schematic).

### T2. Self-oscillation: onset, level and pitch

Set: `T2.syx` (no input). Hold E4. Raise the resonance in steps of 2, from **40 to 62, then 63**, and hold each step for 3 s. Then, at resonance 63, record cutoff **30, 60, 90 and 120**.

Measure: the first resonance value with a steady tone, then the tone's level (dBFS, peak) and pitch at each cutoff.

Model: the SVF starts to whistle above resonance **45**. Its level is set by the clamp diodes on the first integrator (about ±4.3 V inside the card). The whistle sits near the cutoff frequency. The 4P and SMR4 onsets come from the modelled feedback gains, and the onset is the figure we know least about.

Confirms: the onset within ±2 resonance steps of the model, a level that stays within ±2 dB across cutoff 30-120, and a pitch within a semitone of T1's cutoff. Disproves: a much later or earlier onset, or a level that changes strongly with cutoff (that means a different limiting mechanism).

### T3. Distortion against input level

The card has no drive control: the level into the filter is set by the mixer. Set: `T3.syx`. Play **A2** (110 Hz). Record 3 s at Osc Mix **55, 47, 31, 15 and 0** (rising level, 0 is full).

Measure: the level of the 2nd, 3rd and 5th harmonics relative to the fundamental.

Model: the digital-to-analog converter tops out at ±2.04 V. The 4P and SMR4 output amplifiers round off gently (a tanh curve), and the SVF stays nearly clean until its clamp (about 4.3 V inside the card). At full level the SVF should stay below about -50 dB of 3rd harmonic, and the 4P and SMR4 should reach roughly -30 to -25 dB of 3rd harmonic.

Confirms: harmonics that grow smoothly with level, odd harmonics stronger than even ones, and figures within ±6 dB of the model's. Disproves: strong 2nd harmonic (an asymmetry we do not model), or hard clipping well below full level.

### T4. SVF high-pass at full resonance (SVF only)

Set: `T4.syx` (no input). Hold E4. Record 3 s at cutoff **115, 120, 125 and 127**. Then load `T4b.syx` (saw, cutoff 127), hold E4 and record 3 s.

Measure: the whistle's pitch and level, and any tones below it that are not harmonics of the note (aliasing).

Model: the whistle sits at **9.7 kHz at cutoff 115 and about 19.5 kHz at cutoff 127**. There are no extra tones below it.

Confirms: the pitches within a semitone, and nothing above the noise floor between 1 and 19 kHz apart from the whistle and the note's harmonics. Disproves: a lower whistle at 127 (a ceiling we have not modelled), or a clearly different level.

### T5. Converter images and the output stage

Set: `T5.syx`. Play **E7** (MIDI note 100, 2.64 kHz) and then **E8** (MIDI 112, 5.27 kHz); record 5 s each. Then load `T5b.syx` (noise, SVF high-pass at cutoff 0), hold E4 and record 10 s.

Measure: the level of the mirror tone at **39.2 kHz minus the note** (36.6 kHz and 33.9 kHz) relative to the note, and, from the noise recording, the level at 20 kHz relative to 1 kHz.

Model: the card's converter holds each value for one 39.2 kHz period. This gives a mirror tone about **17 dB below** a 5.27 kHz note before the card's filter, and less after it. The SVF's output amplifier (47k with 100 pF) rolls off **1.3 dB at 20 kHz**, the 4P 0.7 dB and the SMR4 0.2 dB. The converter hold adds about **4 dB** at 20 kHz, so the SVF noise recording should be about 5.3 dB down at 20 kHz.

Confirms: a mirror tone within ±4 dB, and a top-end roll-off within ±1 dB. Disproves: no mirror tone (the output stage filters harder than the schematic shows), or much more roll-off.

### T6. Amplifier (VCA) law

Set: `T6.syx`. Hold E4. Set ENV 3 sustain to each of **127, 96, 64, 32, 16 and 8**, and record 2 s each.

Measure: the RMS level at each sustain value.

Model: on the SVF card the amplifier is decibel-linear (equal steps of sustain give equal dB steps). On the 4P and SMR4 it is linear in level (halving sustain halves the level, -6 dB).

Confirms: SVF steps that are roughly equal in dB, and 4P/SMR4 levels within ±1.5 dB of a straight line. Disproves: the other law.

### T7. SMR4 two-pole jumper (SMR4 only)

Set: `T7.syx`. Hold E4. Record 10 s with the jumper in the 4-pole position, then 10 s in the 2-pole position.

Measure: the slope above the cutoff (dB per octave), and the level difference in the passband.

Model: about **24 dB/octave in the 4-pole position and 12 dB/octave in the 2-pole position**, with the same passband level.

Confirms: slopes within ±3 dB/octave. Disproves: a passband level change of more than 2 dB, or a different slope.

## Results form

Copy this form, fill it in, and attach the recordings (WAV, 96 kHz, 24-bit). File names: `<card>_T<test>_<setting>.wav`, for example `SVF_T2_res46.wav`.

```
Card and revision:
Cutoff trimmer setting (if known):
Room temperature / warm-up time:
Audio interface and input used:
Ambika firmware version:

T1 cutoff: cutoff 0 = ___ Hz, cutoff 60 = ___ Hz, steps of 12 = ___ octave
T2 self-oscillation: onset at resonance ___, level ___ dBFS, pitch at cutoff 60 = ___ Hz
T3 distortion at full level: H2 ___ dB, H3 ___ dB, H5 ___ dB
T4 SVF HP whistle: cutoff 115 = ___ Hz, cutoff 127 = ___ Hz, other tones: yes / no
T5 mirror tone: E7 ___ dB, E8 ___ dB; noise level at 20 kHz: ___ dB
T6 VCA: levels at sustain 127/96/64/32/16/8 = ___
T7 SMR4 slopes: 4-pole ___ dB/oct, 2-pole ___ dB/oct
Anything else you noticed:
```
