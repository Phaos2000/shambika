# Ambika filter cards: measurements wanted from owners

Shambika models the three native Ambika voice cards (SVF, 4P and SMR4) from their schematics. Controlled software tests establish nominal circuit and numerical behavior, not calibrated hardware accuracy. These measurements are intended to separate model error from component tolerances and unit-to-unit variation.

Use the SVF's native low-, band- and high-pass modes (hardware mode code 3 is another low-pass selection, not a separate notch response), the Ambika 4P's fixed low-pass mode, and both SMR4 hardware jumper positions. Shruthi cards or pole-mixing modes are not substitutes for these measurements.

All values are front-panel values: cutoff 0-127, resonance 0-63, envelope sustain 0-127, Osc Mix 0-63.

## Setup (all tests)

- Record one voice card's own output (the per-voice jack if your unit has one, otherwise the main output with only that voice playing) into an audio interface at **96 kHz, 24-bit**. Use a line input with no processing, and leave about 12 dB of headroom. Keep the same interface gain and routing throughout a comparison. For converter images, record the interface's gain and frequency response if known; 192 kHz is also useful if available.
- Record the card type and revision (printed on the PCB, for example "SVF v05"), SMR4 jumper position if relevant, cutoff (V/oct) trimmer setting if known, firmware version, temperature and warm-up time (at least 15 minutes). Do not change a trimmer during a run. Record supply voltages if already known. Distinguish individual cards with anonymous IDs only.
- For absolute level measurement, establish the interface input's voltage-to-dBFS calibration at the settings used, with a known RMS line-level sine or an already verified calibration. Record the reference frequency, voltage and measured digital RMS. If unavailable, report dBFS and same-gain relative dB only, not absolute card voltages. Do not normalize recorded files; retain the raw data and note any clipped takes.
- Each test has a patch file (below). Send it to the Ambika as SysEx; it loads into the current part. Then change only what the test lists. Voice: one, with the part in MONO. Play at velocity 127, with no pitch bend, modulation wheel or other controllers. Disable any additional firmware-specific filter modulation.
- Play **E4** (MIDI note 64) unless a test says otherwise. Stock cutoff is keyboard-tracked; at MIDI 64 with no cutoff modulation the nominal PWM byte is twice the front-panel cutoff (before any clipping). Record MIDI note numbers; other notes shift the effective cutoff.
- Keep the patch and settings with each take, and record at least 2 seconds with no note playing (closed VCA) at the same settings. For self-oscillation also obtain a held-note, oscillator-off baseline below onset, so the VCA remains open.
- Repeat each diagnostic across at least two independent stable takes when possible. Different cards and temperatures provide evidence of tolerances; they should not be averaged into a single target without preserving their separate measurements.

### Patch files

The existing SysEx fixtures are under `plugin/tests/data/hardware-test-patches/`. Use the listed files as starting patches; the additional sweeps require the manual setting changes specified below.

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

Each test lists what to set, what to record and what to measure. Treat numerical predictions as nominal-model expectations, not observed hardware ranges or proof of a match.

### T1. Cell cutoff anchor and cutoff scale

Set: `T1.syx`. Hold E4. Record 10 s or longer at each cutoff: **0, 12, 24, 36, 48, 60, 72, 84, 96**, plus a high-cutoff reference at **127** with the same noise source, mixer level, note and interface gain. Repeat with lower input level if distortion or noise-floor contamination is evident. On the SVF, repeat in BP and HP at several middle cutoffs; on SMR4, record both jumper settings in separate runs.

Measure: the complete small-signal transfer magnitude, not an assumed -3 dB corner taken directly from the output noise spectrum. Ideally obtain a known input spectrum or a synchronized input reference (only on an existing safe, accessible test rig). For a line-output-only capture, compare averaged power spectra with the same source and fit their ratio to the squared magnitude of the two complete card transfers (test and high-cutoff reference). The reference is not an ideal flat input. Use enough data and window resolution for the lowest frequencies, estimate measurement uncertainty, and exclude bins at the noise floor. If the source cannot be constrained, mark the fitted cutoff provisional.

Fit the nominal transfer function for each card and mode including the input/output coupling capacitors, VCA/output stage, held DAC input and measurement-chain response where known. Fit the card's cell frequency anchor and actual V/oct scale rather than forcing the nominal Zener/trim values. With calibrated input and output it is also possible to test absolute gain; without it, report relative gain only.

Model: at 12 semitones per octave, the nominal **cell** frequency at effective PWM zero is about **12.7 Hz (SVF and 4P) or 16.2 Hz (SMR4)**. With E4 and panel cutoff 60 it is **406 Hz (SVF, 4P) or 518 Hz (SMR4)**. These are the integrator/cell frequencies, not the output -3 dB corners. For illustration, at resonance zero and ignoring the coupling/output poles, the SVF LP has nominal damping 2.1 and reaches -3 dB at about 0.601 times the cell frequency; four cascaded ladder stages reach it at about 0.435 times; two stages at about 0.644 times. Coupling poles, resonance and any source/measurement response alter the observed spectrum further.

Acceptance: assess the fitted octave spacing (nominally one octave per 12 panel steps), the shape/residual of the full transfer for each mode, and the fitted anchor separately. Report both the nominal-model discrepancy and the discrepancy after fitting only anchor, scale and gain. A displaced anchor or scale alone may reflect ordinary trim/reference tolerance; persistent shape errors outside estimated measurement uncertainty warrant further circuit investigation. Do not retune all cards from one unit.

### T2. Self-oscillation: onset, level, pitch and ringdown

Set: `T2.syx`. Hold E4 throughout each sweep with both oscillators off. Begin at resonance 0 (rather than 40, which can already be near 4P onset). Use a coarse ascending sweep, then bracket each observed transition with **single resonance steps** on both ascending and descending sweeps; include 63. Record at least 10 s per near-onset step, longer at low cutoff or near marginal stability if the envelope has not settled. Repeat at cutoff **30, 60, 90, 120**. For the SVF test each native mode at representative points; for SMR4 measure both taps.

Measure: onset and cessation separately. Record the time-dependent tone envelope, steady pitch, RMS/peak level (in dBFS; volts only with calibration), and harmonic spectrum. Save the full transitions, rather than only the last settled segment. When possible use a brief, repeatable small oscillator excitation, then switch to oscillator-off while keeping the note and VCA open; record decay or growth at adjacent resonance settings. Note any discontinuity caused by the parameter change. This separates a long startup/decay time from actual hysteresis or a different onset. Report ambiguous steps as a bracket, not a precise threshold.

Model: nominal small-signal onset occurs when SVF damping crosses zero or the four-stage ladder feedback reaches loop gain 4. Using nominal values and the firmware's four PWM bytes per panel resonance step, the expected thresholds are near panel resonance 46 (SVF), 40 (4P) and 53 (SMR4). These are idealized thresholds, not measured card values. The actual limiter, device loading, component tolerances and noise affect stable amplitude and startup; untouched analog self-oscillation need not track exactly the nominal cell frequency. RESO TUNE is an optional software correction and must not be used as a stock hardware reference.

Acceptance: compare the onset/cessation brackets, ringdown or growth rates, steady fundamental, harmonic ratios and levels against the model and the card's T1 fitted scale/anchor. Look for consistent errors across cutoff and repeated units. Do not demand a cutoff-independent whistle level or a tuned pitch: both are nonlinear properties of the specific circuit. A stable amplitude discrepancy alone cannot identify the limiter independently of loop gain or device loading.

### T3. Distortion against input level

The card has no drive control: the level into the filter is set by the mixer. Set: `T3.syx`. Play **A2** (110 Hz). Record 3 s at Osc Mix **55, 47, 31, 15 and 0** (rising level, 0 is full).

Measure: the level of the 2nd, 3rd and 5th harmonics relative to the fundamental.

Model: the digital-to-analog converter tops out at ±2.04 V. The modeled 4P and SMR4 OTA/VCA signal paths round off gently (a tanh curve), and the SVF stays nearly clean until its clamp (about 4.3 V inside the card). At full level the SVF should stay below about -50 dB of 3rd harmonic, and the 4P and SMR4 should reach roughly -30 to -25 dB of 3rd harmonic.

Report the fundamental transfer, harmonic levels in dBc, and the onset of compression over the drive sweep, with a low-drive baseline for the stock oscillator/DAC's own harmonic content. Repeat at several cutoffs and resonances below onset. A driven 4P limiter, SVF clamp or SMR4 OTA/Darlington load may generate different even/odd harmonics; the current SMR4 even-order term is empirical. The example harmonic levels above are predictions, not acceptance limits or actual measured specifications.

### T4. SVF high-pass at full resonance (SVF only)

Set: `T4.syx` (no input). Hold E4. Record 3 s at cutoff **115, 120, 125 and 127**. Then load `T4b.syx` (saw, cutoff 127), hold E4 and record 3 s.

Measure: the whistle's pitch and level, and any tones below it that are not harmonics of the note, and possible causes.

Model: nominal cell frequencies near **9.7 kHz at cutoff 115 and 19.5 kHz at cutoff 127** (before the actual nonlinear whistle offset and per-unit scale/anchor differences).

Acceptance: identify the oscillator-off whistle and compare its pitch and spectrum with the T1/T2 fits. Compare the saw-driven case separately. A subharmonic or unexpected line may arise from the source DAC, physical nonlinear mixing or the recording chain; it is not automatically a digital alias or a model failure. Compare against controlled software renders with the same source and the held-DAC response.

### T5. Converter images and the output stage

Set: `T5.syx`. Play **E7** (MIDI note 100, 2.64 kHz) and then **E8** (MIDI 112, 5.27 kHz); record 5 s each. Then load `T5b.syx` (noise, SVF high-pass at cutoff 0), hold E4 and record 10 s.

Measure: the level of the mirror tone at **39.2 kHz minus the note** (36.6 kHz and 33.9 kHz) relative to the note, and, from the noise recording, the level at 20 kHz relative to 1 kHz.

Model: the card's converter holds each value for one 39.2 kHz period. This gives a mirror tone about **16.2 dB below** a 5.27 kHz note for an ideal sample-and-hold before the card's filter, and potentially less after it. The SVF's output amplifier (47k with 100 pF) rolls off **1.3 dB at 20 kHz**, the 4P 0.7 dB and the SMR4 0.2 dB. The converter hold adds about **4 dB** at 20 kHz, so the SVF noise recording should be about 5.3 dB down at 20 kHz.

Compare the image ratio against the full card transfer, stock oscillator spectrum and interface response. The image is expected from the physical held DAC; it is not itself baseband fold-back. Do not infer extra filtering solely from a missing or weak image unless the calibrated recording chain can resolve it above its noise floor. Treat the stated roll-off as a nominal illustrative prediction.

### T6. Amplifier (VCA) law

Set: `T6.syx`. Hold E4. Set ENV 3 sustain to each of **127, 96, 64, 32, 16 and 8**, and record 2 s each.

Measure: the RMS level at each sustain value.

Model: the SVF cell itself is exponential in control voltage, but stock firmware applies its 256-entry VCA DAC linearization table before the cell. The panel sustain value is therefore not a direct logarithmic-cell control voltage. The nominal 4P and SMR4 bias-current law is approximately linear in the firmware's VCA level byte, with signal-dependent OTA saturation. Sustain also passes through the firmware envelope and multiplicative VCA modulation; compare using the actual derived VCA byte.

Measure the steady gain relative to the same card's full-level take and envelope transitions separately. Test whether the observed curve agrees with the nominal firmware plus VCA law, not a straight line assumed from the panel knob. If absolute calibration is available, report output volts RMS in addition to relative gain.

### T7. SMR4 two-pole jumper (SMR4 only)

Set: `T7.syx`. Hold E4. Record 10 s with the jumper in the 4-pole position, then 10 s in the 2-pole position. Follow the manufacturer's safe procedure for changing the jumper with power off; allow warm-up before the second run and keep interface gain, patch and trim unchanged. Repeat the high-cutoff reference as in T1.

Measure: the slope above the cutoff (dB per octave), and the level difference in the passband.

Model: about **24 dB/octave in the 4-pole position and 12 dB/octave in the 2-pole position**, with the same passband level.

Acceptance: measure local stopband slopes over a band sufficiently above the fitted cell cutoff and above the noise floor, while accounting for the held DAC and interface/output poles. Compare the relative passband gain and full tap transfer, and repeat under modest resonance. The same fitted cell cutoff should describe both taps of the same SMR4 circuit; the slopes describe the selected output stages rather than different cutoff laws.

## Results form

Copy the form for each anonymously identified card and measurement run. Keep raw WAV files (96 kHz, 24-bit or documented higher-rate equivalent) and patch/setting records privately. Share recordings only with permission via an agreed private channel; do not commit recordings or personal information to the public repository. File names can use the anonymous card ID, test and setting, for example `SVF01_T2_res46_up.wav`.

```
Anonymous card ID / card type and revision:
SMR4 jumper position / native mode:
Cutoff trimmer setting (if known):
Room temperature / warm-up time:
Audio interface/input route and fixed gain:
Sample rate, bit depth / measured frequency response if known:
Voltage calibration tone frequency, RMS voltage and RMS dBFS (or unavailable):
Ambika firmware version:

T1 fitted cell frequency, nominal-anchor error, octave slope and uncertainty:
T2 onset/cessation brackets (up/down) at each cutoff, settling/growth/decay times:
T2 steady tone frequency, RMS/peak dBFS, harmonic ratios, volts only if calibrated:
T3 distortion at full level: H2 ___ dBc, H3 ___ dBc, H5 ___ dBc
T4 SVF HP whistle: cutoff 115 = ___ Hz, cutoff 127 = ___ Hz, other tones: yes / no
T5 mirror tone: E7 ___ dB, E8 ___ dB; noise level at 20 kHz: ___ dB
T6 VCA: levels at sustain 127/96/64/32/16/8 = ___
T7 SMR4 slopes: 4-pole ___ dB/oct, 2-pole ___ dB/oct
Anything else you noticed:
```
