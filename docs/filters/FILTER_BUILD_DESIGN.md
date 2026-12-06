# Ambika filter cards: build design (filter-build session)

Date: 2026-11-28. Planning document written before any code change. Builds on `FILTER_MODELS_RESEARCH.md` and `REFERENCES.md` in this folder.

**Status update (2026-12-03):** This is the original design snapshot. The current 4PM electrical reconstruction is separate from Ambika 4P; its component paths, solver, test results and limits are documented in [SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md](SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md). The old “first-cell-off” simplification and final “4PM modes” build-order item below are superseded.

Labels: **READ** = read from the schematic render in `refs\png\`; **DOC** = Emilie Gillet's analysis documents in `refs\txt\`; **SOURCE** = firmware in this repository; **DERIVED** = arithmetic on those values; **INFERENCE** = unconfirmed.

## 1. Summaries of the two analysis documents (`refs\txt\`)

### 1.1 svf_analysis (Shruthi SSM2164 SVF; the Ambika SVF card is the same circuit on +/-8 V)

- SSM2164 cell: `i_out = i_in * 10^(-1.5 * v_c)` (30 dB per volt, the datasheet's -33 mV/dB). (DOC)
- Integrator: `-(1/(R C s)) * 10^(-1.5 v_cv)`; cutoff `f = 10^(-1.5 v_cv) / (2 pi R C)`. (DOC)
- Summer: input through Ri, HP and LP fed back through Rg, band-pass fed back through the Q cell and Rq. Pass-band gain `G = Rg/Ri`. With Rg = 2 Rq: `Q = 0.5 * 10^(1.5 v_q)`. (DOC)
- CV scale: 5 V = 128 notes, so the range ratio is 2^(128/12) = 1625.5 and v_cv must swing 2.141 V; the scaling stage needs gain 0.4282, made from 15k / (33k + about 2k of the 5k trimmer). (DOC)
- Resonance CV: passive RC straight into the 2164 control pin, which is a 4.5k + 500 ohm divider (5k) inside the chip, so the pin sees `5k / (5k + R)` of the CV. (DOC)
- The Q cell can never close fully, so a fixed resistor R_O feeds a little band-pass back with the opposite sign: `1/Q = 2 * 10^(-1.5 v_q) - Rq/R_O` (general form `Rg * (g/Rq - 1/R_O)`). Self-oscillation is reached when this hits zero, before the CV reaches its maximum. (DOC)
- Self-oscillation would hit the op-amp rails; two head-to-head Zeners across the band-pass integrator capacitor limit it softly. (DOC)

### 1.2 pole_mixing (Shruthi 4-Pole Mission)

- One cell: `H = -1 / (1 + s)`, `s = R C 10^(1.5 v_c) p`, R = 33k, C = 220 pF, 22 Hz to 22 kHz for v_c from 2.0 V to 0 V. Each cell inverts. (DOC)
- Pole mixing: an inverting summer adds the four cell outputs with gains a, b, c, d: `H = a/(1+s) - b/(1+s)^2 + c/(1+s)^3 - d/(1+s)^4`. A switch can take the first cell out (its capacitor is replaced by a tiny one), which removes one pole and gives each resistor set a second response. (DOC)
- The 15 modes (table recovered from the garbled text and checked against the resistor sets on the schematic, section 2.4): (DOC + READ)

| Mode | Response | a b c d | First cell |
|---|---|---|---|
| lp4 | 1/(1+s)^4 | 0 0 0 1 | on |
| lp3 | 1/(1+s)^3 | 0 0 0 1 | off |
| lp2 | 1/(1+s)^2 | 0 1 0 0 | on |
| lp1 | 1/(1+s) | 0 1 0 0 | off |
| hp1 | s/(1+s) | 1 1 0 0 | off |
| hp2 | s^2/(1+s)^2 | 1 2 1 0 | off |
| hp3 | s^3/(1+s)^3 | 1 3 3 1 | off |
| bp2 | s/(1+s)^2 | 1 1 0 0 | on |
| bp4 | s^2/(1+s)^4 | 0 1 2 1 | on |
| notch | (s^3+s^2+s+1)/(1+s)^3 | 1 2 2 0 | off |
| phaser | (1-s)^3/(1+s)^3 | 1 3 6 4 | off |
| h2lp | s^2/(1+s)^3 | 1 2 1 0 | on |
| h3lp | s^3/(1+s)^4 | 1 3 3 1 | on |
| n+lp | notch/(1+s) | 1 2 2 0 | on |
| p+lp | phaser/(1+s) | 1 3 6 4 | on |

The document does not describe the four resonance flavours; those are on the schematic (section 2.4).

## 2. Per-card component tables

Common to all cards (SOURCE, `voicecard\voicecard.cc`): PWM carrier 39.2 kHz, 0..5 V; audio and VCA from an MCP4822 DAC at gain 2 (commands 0x9000 and 0x1000), value = 8-bit * 16, so the oscillator signal is 0..4.08 V, that is +/-2.04 V after the 4.7 uF coupling capacitor.

### 2.1 SVF card (Ambika-SVF-v05)

| Item | Parts | Value | Label |
|---|---|---|---|
| Cell | 33k, 220 pF, V2164 | 21.9 kHz at 0 V control | READ + DERIVED |
| Cutoff CV | 5k trimmer + R10 33k in, R9 15k feedback, C19 33 nF (68 nF recommended); R11 33k from a -4.7 V Zener reference | gain -0.4282 at about 2.0k trimmer; offset +2.136 V; corner 321 Hz (33 nF) or 156 Hz (68 nF) | READ + DERIVED |
| Cutoff range | v_cv = 2.136 V - 0.4282 * V_pwm | 13.7 Hz (PWM 0) to 22.3 kHz (PWM 255), 24 steps per octave | DERIVED |
| Resonance CV | R13 15k, C14 100 nF, into the 2164 pin (5k) | v_q = 1.25 V * res/255; corner 424 Hz (15k parallel 5k) | READ + DOC + DERIVED |
| Damping | Rg 33k, Rq R19 15k, R_O R22 330k | 1/Q = 2.2 * 10^(-1.5 v_q) - 0.1; Q = 0.48 at resonance 0; self-oscillation from PWM 183 (panel resonance 46 of 63) | DERIVED |
| Input gain | R20 33k / Rg 33k | 1 | READ |
| Limiter | 2 x 3.6 V Zener across the first (band-pass) integrator capacitor | clamps near +/-4.3 V | READ |
| Mode switch | 4052 X0..X3 = LP, HP, BP, LP | firmware codes 0,1,2,3 = LP, BP, HP, "notch"; code 3 plays LP | READ + SOURCE |
| VCA | V2164 cell, control through 470 ohm / 1 uF (339 Hz), firmware linearisation table | linear overall | READ + SOURCE |

Note: firmware mode codes are LP 0, BP 1, HP 2; the switch order above (X1 = HP, X2 = BP) is as drawn. The code keeps firmware code 1 = BP and 2 = HP (the documented behaviour of the instrument) and treats the X1/X2 order as a drawing detail to re-check on the render during the build.

### 2.2 4P card (Ambika-4P-v01)

| Item | Parts | Value | Label |
|---|---|---|---|
| Cell (x4) | 33k in, 33k feedback, V2164, TL072 + 220 pF | 21.9 kHz at 0 V, each cell inverting | READ |
| Cutoff CV | 5k trimmer R28 + R15 22k in, R17 10k feedback, C17 100 nF; R16 22k from -4.7 V Zener (D3, R14 2.2k) | gain -0.4282 at about 1.35k trimmer; offset +2.136 V; corner 159 Hz | READ + DERIVED |
| Cutoff range | as SVF | 13.7 Hz to 22.3 kHz nominal (the 4PM page says 12 Hz to 19.5 kHz: Zener tolerance) | DERIVED |
| Resonance current | R13 22k into op-amp + 2N3906, R12 2.2k / C15 100 nF | I_reso = V_pwm / 22k, 0..227 uA; smoothing about 723 Hz | READ + DERIVED |
| Feedback | LP4 through R21 10k / R20 470 ohm (0.0449) to the LM13700, output current into the first cell's input node | loop gain k = 0.0449 * 19.2 * I_reso * 33k, maximum 6.5; self-oscillation (k = 4) from PWM 157 (panel 39 of 63) | READ + DERIVED |
| Loudness compensation | OSC through C26 220 nF, R18 22k / R19 220 ohm (0.0099) to the other OTA input | input gain 1 + 0.22 k above 33 Hz | READ + DERIVED |
| OTA curve | LM13700, tanh(v / 52 mV) | feedback saturates once LP4 passes about 1.2 V | DERIVED |
| Limiter | 2 x 3.6 V Zener across the first integrator capacitor | about +/-4.3 V | READ |
| Mode lines | not connected | mode has no effect | READ |
| VCA | R4 33k / R5 470 ohm, LM13700, I_gain = V / 22k (R2), R3 33k + C4 100 pF | linear, gain 2.0 at full level, tanh knee at 3.7 V input | READ + DERIVED |

Against Coy's Ripples constants: cell 33k / 20 kHz same; feedback divider 22k/1k (0.0435) against 10k/470 (0.0449); feedforward 300k/1k against 22k/220; input 100k into 33k (x0.33) against 33k (x1); clip 10.6 V against the Zener pair at 4.3 V on the first cell only (the other op-amps on +/-8 V clip near 6.5 V).

### 2.3 SMR4 card (Ambika-SMR-v04)

| Item | Parts | Value | Label |
|---|---|---|---|
| Cell (x4) | 10k in, 10k feedback, 220 ohm to ground, LM13700 OTA, 1 nF, Darlington buffer with 4.7k to VEE | OTA input = 0.0211 * (v_in - v_out); f = 6.44e7 Hz/A * I_cutoff | READ + DOC |
| Cutoff CV | 20k trimmer R33 + R17 47k in, R19 2.2k feedback, C14 220 nF; R18 150k from V-REF (4.7 V Zener) | corner 329 Hz; scale 0.190 V for the full range at about 10.9k trimmer | READ + DERIVED |
| Expo converter | Q3/Q4 2N3906 pair, IC1C, R14 1k, R20 330k to V-REF | reference current 4.7 V / 330k = 14.2 uA; not temperature compensated | READ + DERIVED |
| Resonance current | R16 18k, R15 2.2k / C12 100 nF | 0..278 uA | READ |
| Feedback | LP4 through R31 10k / R32 1k (0.0909), OTA output into the first cell's input node (211 ohm) | k = 0.0909 * 19.2 * I_reso * 10k, maximum 4.8; self-oscillation from PWM 210 (panel 52 of 63) | READ + DERIVED |
| Loudness compensation | OSC through C22 220 nF, R29 10k / R30 220 ohm (0.0215) | input gain 1 + 0.24 k above 72 Hz | READ + DERIVED |
| Stage curve | tanh(0.0211 * (v_in - v_out) / 52 mV) | each stage saturates around 2.5 V difference: the +/-2 V oscillator already drives it | DERIVED |
| 2-pole jumper | tap "2P" after stage 2 | output from stage 2 instead of stage 4 (the feedback still comes from stage 4) | READ |
| VCA | R12 10k / R13 220 ohm, LM13700, I_gain = V / 18k, R11 18k + C10 100 pF | linear, gain about 2.1 | READ + DERIVED |
| Other nets | pin 14 LOG_VCA and pin 15 NEG_RESO are labels with no connection drawn | no effect modelled | READ |

### 2.4 Shruthi 4-Pole Mission additions (Shruthi-Analog-PoleMixing-v02), for the extras flag

- Mix resistor sets into an inverting summer (R10 22k), selected by a 4051: M0 LP4 68k; M1 LP2 82k; M2 LP1 100k + LP2 100k; M3 LP1 100k + LP2 49.9k + LP3 100k; M4 LP1 100k + LP2 33.2k + LP3 33.2k + LP4 100k; M5 LP2 100k + LP3 49.9k + LP4 100k; M6 LP1 100k + LP2 49.9k + LP3 49.9k; M7 LP1 100k + LP2 33.2k + LP3 16.5k + LP4 24.9k. These are exactly the a b c d rows of section 1.2 in units of 22k/100k. (READ)
- A 4053 gives three switches: SLP selects 10 pF instead of 220 pF in the first cell (the integrator stays active at about 22× its normal rate); SMS selects the silicon-diode or 2.4 V Zener limiter across that cell; SFM connects LP1 through R27 47 kΩ into the cutoff summer. (READ)
- Flavours (official page wording against the switches): liquid = neither; ms = SMS (soft limiting in the signal path); wobbly = SFM; whacky = both. (DOC + READ; which SMS position is the softer one is INFERENCE: the ordinary diode pair, clamping at about 0.6 V.)
- 4PM has its own input mixer/gain, post-mixer feedforward through C30 220 nF and R28 100k / R29 1k, resonance divider R30 10k / R31 1k, ±5 V rails, first-stage switch, limiter choices, cutoff-feedback switch and mode output summer. It shares the V2164/TL072 cell family with Ambika 4P, but the model must use the 4PM values and wiring; the former hybrid implementation is superseded by the Dec 3 report.

## 3. Software design

### 3.1 Shared CV front end (in `plugin\engine\analog.cc`)

One table of constants per card, plain struct, no allocation:

- cutoff smoothing corner (SVF 321 Hz, 4P 159 Hz, SMR4 329 Hz), resonance smoothing corner (424, 723, 723 Hz), VCA smoothing (339, 723, 723 Hz);
- cutoff law `f = f0 * 2^(cv/24)`, f0 = 13.7 Hz on every card when the V/Oct trimmer is set as the manual instructs (the trimmer sets the scale; the Zener reference sets the anchor). Per-card f0 constant kept separate so a later "trimmer" extra can move it;
- resonance law: SVF `1/Q = 2.2 * 10^(-1.875 * r) - 0.1`; 4P `k = 6.47 * r`; SMR4 `k = 4.84 * r` (r = smoothed PWM / 255);
- VCA law linear on all three.

The current code uses f0 = 12.66 Hz and a 106 Hz smoother on everything, so envelopes become slightly faster and the whole filter about 1.4 semitones higher. Existing reference renders will change; the baseline is re-recorded in the same commit and the change stated in the commit message.

### 3.2 SVF

Zero-delay-feedback state-variable filter as now, with: the damping law above (negative damping allowed, so it self-oscillates as the hardware does); the Zener pair as a soft clamp on the band-pass integrator state at 4.3 V (signal scale: +/-1 in the code = +/-2.04 V); mode 3 = LP. Runs at the existing 2x rate.

### 3.3 4P

The Ambika 4P LP4 path retains its Ambika component values and a four-stage RK2 model derived from the original Eureka Ripples structure. The 4PM extras flag selects a distinct Mission circuit path with its own resonance/feedforward constants, resistor-weighted output mixing and limiter/flavour behavior. Where the 10 pF capacitor is selected, the first integrator remains active at about 22× its normal rate; it is not an ideal bypass. See the Dec 3 parity report for measured response, solver and alias results.

### 3.4 SMR4

Four stages `dv/dt = w * tanh-shaped(0.0211 * (v_in - v_out) / 52 mV) / (0.0211/52 mV)` (unity small-signal gain, hardware saturation level), feedback and feedforward through a tanh OTA with the section 2.3 gains, same Runge-Kutta step as the 4P. Output from stage 4, or stage 2 when the 2-pole jumper option is set. A small even-order term per stage stands in for the Darlington buffer asymmetry (tuned by ear against the reference recording, marked as such in the code).

### 3.5 Card selector and storage

Per voice, as decided (Q34/Q38): `Engine::SetVoiceCard(voice, card)` with a "set all voices" action in the editor; six values saved with the multi (new plug-in state field; absent in old sessions = SVF for every voice, so old presets and sessions are unchanged). SMR4 2-pole option per voice next to it. Old patches with filter model 1..8 already load as model 0 = SVF (existing `TestRetiredFilterModels`); the test is extended to assert the card stays SVF.

### 3.6 Oversampling measurement (Q37)

A small benchmark in `plugin\tests` runs `AnalogVoice` alone for each card at 1x, 2x and 4x the 39.2 kHz native rate and prints microseconds per second of audio per voice, plus the self-oscillation pitch error and the level of aliasing products for a high resonant sweep at each rate. Numbers go to the user before the rate is fixed. Until then: SVF 2x (as now), 4P and SMR4 at 4x (two solver steps per 2x sample).

### 3.7 Tests

- firmware value to Hz: PWM 0, 128, 255 give 13.7 Hz, 552 Hz, 22.3 kHz within 1 %; 24 steps = one octave on every card;
- self-oscillation tuning: resonance 63, oscillators silent, cutoff set for C3 and C4: measured pitches one octave apart within 10 cents and within 20 cents of the target, per card;
- resonance onset: no sustained oscillation one step below the derived threshold, oscillation above it;
- small-signal responses: SVF modes against the closed forms of section 1.1; 4P LP4 and the 15 mixes against section 1.2 at k = 0; SMR4 LP4 and 2-pole slopes (24 and 12 dB per octave);
- no NaN or denormal stall at extreme settings; no allocation in `Process`.

### 3.8 Comparison with the reference recording

`refs\audio\ambika_filters.mp3` (order SMR4, SVF LP, SVF BP, SVF HP, 4P; settings unknown) decoded to WAV, segment spectrograms and long-term spectra against renders of our three cards with a saw and a cutoff sweep; written up as `FILTER_COMPARISON.md` in this folder with what matches and what does not. Shape and character only: levels and the exact patch cannot be matched.

## 4. Build order

1. Front end + unit tests, SVF re-parameterised, baseline re-recorded. Commit.
2. 4P core + tests. Commit.
3. SMR4 + tests + 2-pole option. Commit.
4. Card selector, state, editor control, "set all". Commit.
5. Benchmark; report numbers; ask about the rate.
6. 4PM modes and flavours behind the extras check. Commit.
7. Comparison write-up, TECH-WIKI findings.

## 5. Open points

- SVF 4052 order (X1 = HP, X2 = BP as drawn) against the firmware's BP = 1, HP = 2: re-check the select-line wiring on the render before coding the mode map.
- SVF C19: 33 nF (as drawn) or 68 nF (recommended on the build page). Plan: 68 nF, the recommended build.
- SMS flavour mapping is resolved from the official flavour wording and schematic switch positions: MS selects the ordinary silicon-diode limiter; wobbly selects SFM; whacky selects both. The absolute current/temperature-dependent clamp curve remains an approximation.

## 6. Draft code (prepared while `plugin\` was locked)

- `D:\000 software projects\eureka-vst\docs\filters\draft\ambika_filters.h`: header-only draft of the shared front end and the three card models (plus the 15 pole mixes and 4 flavours behind `FourPoleExtrasEnabled()`), written from sections 2 and 3. NOT YET COMPILED: no compiler was reachable outside the plug-in build (no g++, Visual Studio not found by vswhere).
- `D:\000 software projects\eureka-vst\docs\filters\draft\selftest.cc`: stand-alone check (self-oscillation pitch per card, resonance onset, slopes). Not yet run. First step after "clear": add it as a ctest target, run it, fix what it shows, then wire `VoiceFilter` into `AnalogVoice`.
- Known simplifications in the draft: `std::tanh` (replace with a fast approximation after the CPU measurement); Coy's 0.01 cell self-modulation term not yet included; solver cutoff ceiling `w*h <= 0.7` (limits the top cutoff at low oversampling: part of the Q37 measurement).

## 7. First stand-alone run of the draft (2026-11-28, MSVC 14.51, 78.4 kHz, 2 solver steps)

The draft now compiles (`cl /O2 /fp:fast`, via `vcvars64.bat` of `C:\Program Files\Microsoft Visual Studio\18\Community`) and `selftest.cc` gives:

| Card | Self-oscillation at resonance 63 against the cutoff law | Octave tracking (cutoff 96..192) | Oscillation starts (derived) | Level at fc / 2 fc / 4 fc, resonance 0 |
|---|---|---|---|---|
| SVF | -2 to -10 cents | within 8 cents | PWM 188 (183) | -6.4 / -14.3 / -24.7 dB |
| 4P | +64 to +68 cents | within 4 cents | PWM 160 (157) | -12.0 / -28.0 / -49.2 dB |
| SMR4 | -71 to -74 cents | within 4 cents | PWM 216 (210) | -12.0 / -28.0 / -49.1 dB; 2-pole -14.0 / -24.6 dB at 2 fc / 4 fc |

Reading: slopes, pass-band and onsets match the derivations. The constant pitch offsets at full resonance are produced by the modelled limiters, not by the solver (they do not change with cutoff): on the 4P the Zener pair across the first cell bleeds charge (phase lead, sharp); on the SMR4 the per-stage tanh slews (flat). At the onset of oscillation both sit on the cutoff law. Whether to keep that drift or correct it is a question for the user (no hardware measurement is available).

Self-oscillation level: SVF 2.9 V rms, 4P 1.0 V rms, SMR4 0.38 V rms (oscillator signal is 1.44 V rms at full scale).

Anchor changed to f0 = 13.75 Hz (inside the Zener tolerance of the derived 13.7 Hz): cutoff value 120 is then exactly 440 Hz, and every two cutoff steps are one tempered semitone from A.
