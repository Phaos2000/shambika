# Shambika 4PM (Shruthi 4-Pole Mission) circuit fit to the VOL recordings, 2026-12-05

Status: isolated candidate, not promoted. Default off; enabled only with environment variable `AMBIKA_4PM_FIT=1`.
Work folder: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\` (source copy in `src\plugin`, pristine engine in `engine-orig\`, patch `4pm-fit.patch`).
Nothing in `D:\000 software projects\eureka-vst\plugin\` was changed. No install, commit or push.

## 1. Baseline reproduced

Renderer settings as in `D:\000 software projects\eureka-vst\work\4pm-vol-hardware-20261204\README.md`: `AMBIKA_PAIR_LAW=0`, card=1 4pm=1 polemix=0 flavour=0 (LP4 Liquid), velocity 127, shape=0 shape2=0, 3 s (6 s for the resonance cases), 48 kHz. Open saw: shape=1 cutoff 127 resonance 0. Measurement: the last 1 s, Hann-windowed FFT peak (same estimator as the hardware `measure.py`). Script: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\render_table.py`.

The existing renderer and this build with the switch off give identical numbers (`base64.txt`, `off64.txt`); the whistle-to-saw values 8.05/8.14/8.27/8.40 dB match the README exactly.

Note 64 (primary), switch off. Errors are model minus hardware, levels relative to cutoff 80 or resonance 63:

| cutoff | HW dB | model dB | error | HW H2 / H3 dBc | model H2 / H3 dBc |
|---:|---:|---:|---:|---:|---:|
| 40 | -4.93 | -0.22 | +4.71 | -55.3 / -55.6 | -127 / -32.5 |
| 60 | -2.08 | -0.12 | +1.96 | -53.0 / -56.9 | -128 / -30.6 |
| 80 | 0 | 0 | 0 | -53.4 / -59.3 | -130 / -28.3 |
| 100 | +1.48 | +0.13 | -1.36 | -55.9 / -54.5 | -131 / -25.7 |

| resonance | HW dB | model dB | error | HW cents | model cents | pitch error |
|---:|---:|---:|---:|---:|---:|---:|
| 59 | -0.55 | +0.03 | +0.58 | -23.8 | -17.1 | +6.7 |
| 55 | -1.28 | +0.07 | +1.35 | -44.5 | -35.9 | +8.5 |
| 51 | -3.21 | +0.10 | +3.31 | -68.8 | -56.9 | +11.9 |
| 47 | -7.49 | +0.13 | +7.62 | -82.3 | -80.5 | +1.9 |

Note 76 (sensitivity) gives the same relative errors within 0.1 dB (`base76.txt`).

## 2. Circuit causes found

### 2a. Firmware resonance scaling (explains the resonance-amplitude dependence)
Shruthi firmware, 4-Pole Mission board, flavour bit 0 clear (Liquid and Wobbly): `resonance = U8U8MulShift8(resonance, 92)` before the resonance PWM. Resonance 63/59/55/51/47 (byte 252/236/220/204/188) becomes PWM code 90/84/79/73/67, so the loop gain is k = 16 * code / 255 = 5.65/5.27/4.96/4.58/4.20, only just above the LP4 oscillation threshold of 4. The engine used k = 16 * byte / 255 = 15.8 at resonance 63, four times too much, which is why its amplitude did not change with resonance and its H3 was 25-30 dB too high. With the firmware scaling the amplitude falls steeply towards resonance 47, as in the hardware.
For MS and Whacky (bit 0 set) the firmware keeps the full resonance and instead squares the inverted VCA gain (`gain = ~gain; gain = U8U8MulShift8(gain, gain); gain = ~gain`). The candidate keeps the full resonance for MS/Whacky but does NOT yet model that VCA gain transform: flagged, untested against hardware (no MS/Whacky recordings).

### 2b. Soft 2.4 V Zener pair across C22 (explains pitch versus resonance and most of the amplitude curve)
Netlist (`D:\000 software projects\eureka-vst\work\shambika-spice-reference-20261203\package\dsp-validation\verified-netlists.txt`): two 1N5221B (2.4 V) in series, back to back, from CAP_IN to LP1 through 4053 Y0, directly across C22 = 220 pF in Liquid. A 2.4 V Zener breaks down by band-to-band tunnelling, which has no sharp knee: I = A * Vr * exp(-B / Vr). Anchored to the datasheet point VZ = 2.4 V at IZT = 20 mA, with the partner diode's forward junction (IS 85.8 pA, N 1.1) and RS = (2.4 V - Vj) / 20 mA in series. Because the current already flows at well under 1 V, the oscillation amplitude is set by a conductance that competes with the cell drive current 2 pi f C22 Vpeak. At low cutoff the cell current is small, so the same leakage costs more level: this is the circuit mechanism of the level-versus-cutoff slope. The leakage also lowers the effective loop gain near threshold, which pulls the pitch down as resonance falls, matching the hardware within 2-3 cents for resonance 59-51.

Rejected alternatives (standalone loop model `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\sim\loop4pm.cc`, fitter `sim\fit.py`, all runs in `sim\fit_log.jsonl`):
- Pure tanh limiting, no Zener: level flat with cutoff (0 of the 6.42 dB slope).
- KiCad 1N5221B SPICE law (breakdown N = 3): only +1.09 dB slope; its 388 pF junction capacitance raises the threshold so resonance 47 stops oscillating.
- Linear conductance across C22: 1/f slope, far too steep at low cutoff, and no circuit element justifies it.
- Junction capacitance: anything above about 100 pF detunes the pitch-versus-resonance curve and kills resonance 47; the best fits use 0-35 pF.

### 2c. Fitted circuit parameters (all inside part tolerances unless noted)
| parameter | value | justification |
|---|---|---|
| tunnelling exponent B | 4.0 V | free shape parameter of the tunnelling law; 2-10 V tried, 4 best |
| junction voltage at 20 mA, Vj | 2.2 V (RS = 10 ohm) | VZ 2.4 V +-5 % anchor kept exactly |
| loop-gain scale | 0.96 | 7805 rail +-4 %, R23/R30/R31 1-5 %, OTA thermal voltage; 1.00 makes resonance 47 5.5 dB too loud |
| VZ mismatch between the two Zeners | 0.02 V on the negative side | inside +-5 % VZ tolerance (up to 0.24 V); the only source of even harmonics in the loop |
| junction capacitance | 0 | see above |

Datasheet check of the fitted law (single 1N5221B): dynamic impedance at 0.25 mA = 514 ohm (limit 1200, passes); at 20 mA = 49 ohm (limit 30, fails by 1.6x); reverse current at 1 V = 1.0 mA (limit 100 uA, fails by 10x). So the fitted leakage is softer than an in-specification 1N5221B can be. Either the real parts are outside their datasheet maximums at the very low currents involved (the limits are rarely tested there), or part of the loss comes from another element in parallel with C22 (4053 off-channel leakage and protection diodes, the D2/D3 1N4148 branch through 4053 Y1, OTA output impedance). The recordings cannot tell these apart. This is the main reason the candidate is not ready to promote.

## 3. Implementation (behind `AMBIKA_4PM_FIT=1`, default off)
Files (copy only): `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\src\plugin\engine\ambika_filters.h` and `ambika_filters_avx2.cc`; diff in `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\4pm-fit.patch`.
- `FourPmFitEnabled()` reads the environment once.
- `LoopGain4P()` returns the firmware-scaled loop gain (times 0.96) for the 4PM when enabled, otherwise the unchanged `k_`. Used by the scalar `Process4P` and by the AVX2 `ProcessMissionSixImpl` lane packing.
- `BuildFitInverse()` tabulates the implicit (backward-Euler) step of the fitted pair current on 220 pF, y + (h / C22) I(y) = x, from 0 to 12 V at 1/256 V, one table per polarity (VZ mismatch), cached per step size like the existing `PairInverse`. `FitLimit()` replaces the Liquid/Wobbly `ZenerClamp` on the first cell. The AVX2 path calls the same `FitLimit` lane by lane, so scalar and AVX2 stay identical.
- MS/Whacky keep the existing soft silicon-diode clamp.

## 4. Results with the switch on
Files `fit64b.txt` and `fit76b.txt` in the work folder (final build). Errors are model minus hardware; "was" is the switch-off value.

Note 64, level and harmonics versus cutoff (resonance 63):

| cutoff | HW dB | model dB | error (was) | HW H2 / H3 dBc | model H2 / H3 dBc |
|---:|---:|---:|---:|---:|---:|
| 40 | -4.93 | -2.20 | +2.73 (+4.71) | -55.3 / -55.6 | -51.4 / -48.0 |
| 60 | -2.08 | -1.07 | +1.01 (+1.96) | -53.0 / -56.9 | -52.4 / -48.6 |
| 80 | 0 | 0 | 0 | -53.4 / -59.3 | -53.5 / -49.4 |
| 100 | +1.48 | +1.04 | -0.45 (-1.36) | -55.9 / -54.5 | -54.9 / -50.9 |

Note 64, resonance sweep (cutoff 80):

| resonance | HW dB | model dB | error (was) | HW cents | model cents | pitch error (was) |
|---:|---:|---:|---:|---:|---:|---:|
| 59 | -0.55 | -0.19 | +0.36 (+0.58) | -23.8 | -21.9 | +1.9 (+6.7) |
| 55 | -1.28 | -0.43 | +0.85 (+1.35) | -44.5 | -42.5 | +1.9 (+8.5) |
| 51 | -3.21 | -1.01 | +2.19 (+3.31) | -68.8 | -70.8 | -2.0 (+11.9) |
| 47 | -7.49 | -6.28 | +1.21 (+7.62) | -82.3 | -98.4 | -16.0 (+1.9) |

Note 76 (sensitivity) agrees within 0.5 dB and 1.5 cents: cutoff errors +2.79/+1.03/0/-0.51 dB, resonance errors +0.36/+0.84/+2.17/+0.69 dB, pitch errors +1.8/+1.8/-2.1/-14.6 cents, H2 -52.0..-56.0 dBc, H3 -48.3..-50.2 dBc (H3 at cutoff 100 is above the analysis band).

H2 now matches the hardware (-51..-55 against -53..-56 dBc; previously about -130). H3 improved from -26..-33 to -48..-51 dBc but is still 7-10 dB above the hardware. Whistle to open saw: model -7.47/-6.34/-5.27/-4.23 dB against hardware -1.27/+1.58/+3.66/+5.15 (previously +8.05..+8.40).

## 5. Test suites
Switch off (full ctest, 49 runnable tests, `ctest-off.log`): all engine and DSP tests pass, including the scalar-equals-AVX2 batch test. Four UI tests timed out at 120 s while other builds loaded the machine; rerun alone with a 600 s limit they all pass (`ctest-off-ui-rerun.log`). Two UI tests are disabled in the project itself.
Switch on (`ctest-on.log`, final build `ctest-on2.log`; final build switch off `ctest-off2.log` passes both engine tests): everything passes except one engine assertion, `filter: 4PM self-oscillation onset brackets bytes 63-65 near cutoff`. That test encodes the old assumption that the oscillation threshold sits at resonance byte 64 (k = 16 * 64 / 255 = 4). With the firmware scaling the threshold moves to about byte 178 (resonance parameter 44-45), which agrees with the hardware still oscillating weakly at resonance 47. The test would need to move its bracket, not the model. `ambika_analog_batch_test` (scalar equals AVX2) passes with the switch on.

## 6. Remaining gaps
1. Level versus cutoff: the model now gives about half of the hardware slope (+3.3 dB of +6.4 dB from cutoff 40 to 100); about 2.7 dB missing at cutoff 40 and 1 dB at 60. No tested circuit law closes it without breaking pitch versus resonance.
2. Fitted leakage exceeds the 1N5221B datasheet maximums (section 2c).
3. H3 is 7-11 dB higher than the hardware at resonance 63 (about -48 to -51 dBc against -54 to -59); falls correctly with resonance.
4. Resonance 47 sits too close to the threshold: about 15-17 cents too flat and very sensitive to the 0.96 loop-gain scale.
5. Absolute whistle-to-saw level: the model went from 3-9 dB too loud to 6-9 dB too quiet. This depends on the output VCA, the mixer and capture gain and was not fitted.
6. Absolute cutoff calibration (model about 940 cents off at note 64) is a separate CV question, not touched.
7. MS/Whacky VCA gain transform is not implemented.

## 7. Recordings that would settle the gaps
Same unit, note 64, same gain, LP4:
- Liquid and MS at cutoff 40/60/80/100, resonance 63, back to back: if the Liquid amplitudes sit close to MS, a silicon diode branch is in the loop, not only the Zeners.
- Liquid resonance sweep 63 down to 40 in single steps at cutoff 40 and at cutoff 100: locates the threshold (separates loop-gain tolerance from leakage) and shows whether the leakage share scales as 1/f.
- The same at a second board temperature (warm-up after 30 min): tunnelling leakage rises with temperature, a linear leak does not.
- Optionally a multimeter reading of the 7805 rail and the two Zeners' voltage at a few microamps on the bench, if anyone has the board apart.

## 8. Promotion
Not ready to promote as a default. The firmware resonance scaling (2a) is a firmware fact and could be promoted on its own, together with an updated onset test. The tunnelling-law limiter is a good behavioural fit, but its parameters are outside the datasheet and the level-versus-cutoff gap remains; keep it as an opt-in study until one of the recordings above settles it.

## 9. Source verification (parent, 2026-12-05)
Section 2a confirmed against the Shruthi firmware, github.com/pichenettes/shruthi-1 commit 56bfe78a27cd7430ab4531439d4efc2834353b17, `shruthi/shruthi.cc` lines 179-195: for `FILTER_BOARD_4PM`, when `(filter_2_mode_ & 1) == 0` the firmware applies `resonance = U8U8MulShift8(resonance, 92)`; otherwise (resonance overdrive) resonance is unscaled and the VCA gain is reshaped as `gain = ~gain; gain = U8U8MulShift8(gain, gain); gain = ~gain;` (that is 255 - (255-g)^2/256). That else branch is the MS/Whacky VCA transform listed as gap 7. Local copy of the firmware sources: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\shruthi-src\`.

## 10. Firmware-only candidate, `AMBIKA_4PM_FIRMWARE=1` (filter-4pm-fit2)
Only the two firmware facts from section 9, nothing fitted: Liquid/Wobbly loop gain k = 16 * ((byte * 92) >> 8) / 255; MS/Whacky keep k = 16 * byte / 255 and the VCA level byte goes through `255 - ((255 - g)^2 >> 8)` before the existing 4PM VCA law. No tunnelling-law limiter, no 0.96 scale, no Zener mismatch; the existing `ZenerClamp` stays. Default off. If `AMBIKA_4PM_FIT=1` is also set, the fit takes over the loop gain (it already contains the scaling).
Code (work copy only): `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\src\plugin\engine\ambika_filters.h`: `FourPmFirmwareEnabled()`, `FourPmFirmwareResonanceCode()`, `FourPmOverdriveVca()`, `LoopGain4P()`, `Overdrive4PM()`, `VcaTarget()`, `SetExtras()` (recomputes the VCA target when the flavour changes), member `firmware_4pm_`. The AVX2 path (`ProcessMissionSixImpl`) already takes `LoopGain4P()` and `vca_gain_` from each voice, so scalar and AVX2 are identical; `ambika_analog_batch_test` (scalar equals AVX2) passes with the switch on.
Patch: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\4pm-firmware.patch` (against `plugin\`, paths `a/plugin/...`). It holds both switches, because they share `LoopGain4P()`, plus the onset-test change; it supersedes `4pm-fit.patch`. A firmware-only promotion drops the `fit_4pm_` branch, the `FitInverse`/`FitLimit` code and the `FitLimit` lines in `Process4P` and `ProcessMissionSixImpl`; that reduced form was not built separately.

### 10a. Against the VOL recordings (note 64; `fw64.txt`, switch off `off64c.txt`, full fit `fit64b.txt`)
Errors are model minus hardware.

| case | switch off | firmware only | full fit |
|---|---:|---:|---:|
| level error, cutoff 40 | +4.71 dB | +4.93 dB | +2.73 dB |
| level error, cutoff 60 | +1.96 dB | +2.09 dB | +1.01 dB |
| level error, cutoff 100 | -1.36 dB | -1.51 dB | -0.45 dB |
| amplitude error, resonance 59 | +0.58 dB | -0.60 dB | +0.36 dB |
| amplitude error, resonance 55 | +1.35 dB | -1.13 dB | +0.85 dB |
| amplitude error, resonance 51 | +3.31 dB | -1.42 dB | +2.19 dB |
| amplitude error, resonance 47 | +7.62 dB | -1.72 dB | +1.21 dB |
| pitch error, resonance 59 | +6.7 cents | +24.2 cents | +1.9 cents |
| pitch error, resonance 55 | +8.5 cents | +45.1 cents | +1.9 cents |
| pitch error, resonance 51 | +11.9 cents | +69.8 cents | -2.0 cents |
| pitch error, resonance 47 | +1.9 cents | +83.5 cents | -16.0 cents |
| H2, resonance 63 (HW -53..-56 dBc) | about -130 dBc | about -111 dBc | -51..-55 dBc |
| H3, resonance 63 (HW -54..-59 dBc) | -26..-33 dBc | -36.6 dBc | -48..-51 dBc |
| whistle to open saw (HW -1.27..+5.15 dB) | +8.05..+8.40 dB | +5.47..+5.50 dB | -7.47..-4.23 dB |

Note 76 gives the same errors within 0.1 dB and 0.1 cent (`fw76.txt`).
Reading: the firmware scaling alone fixes the resonance-amplitude curve (now slightly too steep instead of flat) and improves H3 by about 8 dB, but it does nothing for the level-versus-cutoff slope, and the pitch no longer falls as resonance drops: near threshold the clean loop oscillates exactly at its pole frequency. The switch-off model only matched pitch because its far-too-high gain drove the clamp hard. The pitch fall in the hardware needs the loss across C22 (section 2b); the firmware switch exposes that missing mechanism rather than causing it.

### 10b. What it does to ordinary 4PM patches (`patches.txt`; note 48, saw, velocity 127, LP4)
- Self-oscillation onset (Liquid/Wobbly): from resonance parameter 16 (byte 64) to about 45 (byte 179). Patches at resonance 16-44, which scream today, no longer self-oscillate; from 48 up they oscillate, about 10 dB (at 48) to 2.6 dB (at 63) quieter than today.
- Liquid saw level, cutoff 60: resonance 8 -5.7 dB, 16 -5.2, 24 -8.5, 32 -7.5, 40 -6.5, 48 -9.6, 56 -4.9, 63 -2.4 dB. Cutoff 90: resonance 8 +2.7, 16 +1.6, 24-44 -12.5 to -15.0 (the whistle is gone), 48 -10.6, 56 -5.0, 63 -2.7 dB. Resonance 0 unchanged. Most of the drop at 24-44 is the missing whistle, not a duller passband.
- MS/Whacky (resonance unchanged): louder at every velocity, +2.2 dB at velocity 127 to +3.1 dB at velocity 32 (cutoff 80, resonance 32), because the overdrive VCA curve lifts every level below full scale.
- 4P (Ambika board) and the other cards: unchanged.

### 10c. Test suites (`ctest-fw-off.log`, `ctest-fw-on.log`)
Switch off: 49 of 49 runnable tests pass (2 UI tests disabled in the project).
Switch on: 48 of 49. The onset test passes with its updated bracket: bytes 178 and 181 give the same PWM codes 63 and 65, so the same loop gains 3.95 and 4.08 as the old bytes 63 and 65 (tail 3.3e-6 V below, 0.576 V at 384.0 Hz above). One other assertion fails: `filter: 4PM all 15 modes x 4 flavours match published linear responses and 10p switched cell`, worst error 77.17 %. Cause: the test drives the VCA at level 0.3 and expects the linear VCA law for all flavours; for MS/Whacky the firmware transform turns byte 77 into byte 132, so the VCA gain is (132/255 - 0.018) / (0.3 - 0.018) = 1.772 times larger, exactly the 77.17 % reported. The filter response itself is unchanged. As instructed, I did not change that test; if adopted, its expected amplitude for MS/Whacky must be multiplied by that VCA ratio (or the test run at level 1.0, where the transform is the identity).

### 10d. Recommendation for the firmware-only switch as default
Promote, on two conditions. Both changes are source-verified firmware behaviour (section 9) and the hardware agrees on the main point: it still oscillates weakly at resonance 47 with a steep amplitude fall, which the current default cannot do, and the resonance-amplitude error drops from +7.6 dB to -1.7 dB at resonance 47. The conditions:
1. Accept that existing 4PM patches change audibly: no self-oscillation from resonance 16 to 44 on Liquid/Wobbly, and MS/Whacky 2-3 dB louder. This is the hardware behaviour, but it is a default-on sound change the user should hear about before release.
2. Update the transfer-response test (10c) together with the onset test.
Also flag: pitch versus resonance gets worse (up to 84 cents sharp at resonance 47) until a loss across C22 is added. If that regression is not acceptable on its own, ship the firmware switch together with the section 3 limiter, whose remaining gaps are listed in section 6, rather than without it.

## 11. Refit against the second VOL session (filter-4pm-fit3, 2026-12-05)

### 11a. Inputs, rebase and the key correction
- Recordings: `D:\000 software projects\eureka-vst\work\4pm-vol-hardware-20261205\` (checked against its `sha256.txt`). Takes 1 and 4 are byte-identical to the 2026-12-04 files; take 2 (cutoff 80, resonance 63 stepped down to 0) and take 3 (saw, velocity 127) are new.
- Rebase: `D:\000 software projects\eureka-vst\plugin\engine` and `plugin\tests` have not changed since the candidate copy was taken (newest engine file 2026-12-04 14:56, already in the base). The section 10 patch still applies cleanly, and the new patch below does too (dry run on a fresh copy of the three plugin files).
- Take 3 is MIDI 64 as stated: the fundamental measures 329.63 Hz (expected 329.63). Fundamental -12.99 dBFS, RMS -14.05 dBFS, H2 -6.07 dBc, H3 -9.76 dBc. Yesterday's saw measured 659 Hz, so it was MIDI 76, not 64.
- Take 2 at resonance 63 does **not** match yesterday's take 1 at cutoff 80: 1130.8 Hz against 2416.7 Hz (-1315 cents). Cutoff tracks the key at one cutoff code per semitone (`cutoff += pitch_value_ - 8192` in the Shruthi/Ambika voice code; the system octave setting moves only the oscillator). So yesterday's resonance and cutoff takes were played on the same key as yesterday's saw, MIDI 76, and all of yesterday's absolute pitch comparisons at note 64 were one octave off. The remaining 115 cents beyond 12 semitones shows up identically in every model (the current default gives -257 cents at note 76 against -372 at note 64), so either the hardware key tracking is about 110 % or the cutoff knob was one code off between sessions. Flagged, not fitted.
- Level does match within capture tolerance: the fundamental is 0.71 dB louder today; H2 -51.5 against -53.4 dBc, H3 -56.4 against -59.3 dBc. At the same frequency yesterday's RMS was 2.04 dB lower, which points to a capture-gain difference between the sessions, so cross-session level anchors are given both ways below.

### 11b. Hardware take 2 (cutoff 80, note 64)
Plateaus at 0.5-4.2, 5.4-8.9, 10.1-13.4, 14.4-17.2 and 18.7-21.1 s. The resonance values 63/59/55/51/47 are inferred from the evenly spaced pitch steps (about -23.7 cents per step); the panel value was not recorded.

| Resonance | f (Hz) | Fund. (dBFS) | RMS (dBFS) | Level re 63 (dB) | Pitch re 63 (cents) | H2 (dBc) | H3 (dBc) |
|---|---|---|---|---|---|---|---|
| 63 | 1130.80 | -9.59 | -12.60 | 0 | 0 | -51.5 | -56.4 |
| 59 | 1115.49 | -10.08 | -13.09 | -0.49 | -23.6 | -53.7 | -57.1 |
| 55 | 1101.86 | -10.73 | -13.74 | -1.14 | -44.9 | -56.7 | -57.9 |
| 51 | 1085.22 | -12.28 | -15.29 | -2.69 | -71.2 | -63.0 | -59.9 |
| 47 | 1070.54 | -19.54 | -22.55 | -9.95 | -94.8 | -73.5 | -73.3 |

Cessation: at about 21.3 s the tone falls to -74 dB within about 0.2 s while the knob moves quickly towards 0, so the exact stopping value is not isolated. The hardware still oscillates at 47; extrapolating amplitude squared from 51 to 47 puts the threshold at about 46.1. Hardware cessation therefore lies between 46 and 47.

### 11c. Candidates against take 2 (note 64, cutoff 80)
Level and pitch errors are model minus hardware, relative to resonance 63, at resonance 59/55/51/47. The onset is the lowest resonance value that self-oscillates in a scan from 40 to 50.

| Candidate | Onset | Level error (dB) | Pitch error (cents) | Absolute pitch at 63 | H2 / H3 (dBc) | Whistle-to-saw error |
|---|---|---|---|---|---|---|
| Current default | 16 | +0.52 / +1.21 / +2.78 / +10.08 | +6.5 / +8.9 / +14.3 / +14.3 | 1402 Hz, +372 c | about -155 / -26..-28 | +6.81 dB |
| `AMBIKA_4PM_FIRMWARE=1` | 45 (44 silent) | -0.67 / -1.27 / -1.94 / +0.74 | +24.0 / +45.6 / +72.2 / +95.9 | 1218.3 Hz, +129 c | about -157 / -36.6..-55.4 | +4.03 dB |
| `AMBIKA_4PM_FIT=1`, scale 0.96 (section 3) | 47 (46 silent) | +0.30 / +0.71 / +1.67 / +3.67 | +1.7 / +2.4 / +0.4 / -3.6 | 1290.6 Hz, +229 c | -53.5..-97.2 / -49.4..-71.3 | -6.73 dB |
| `AMBIKA_4PM_FIT=1`, scale 0.955 (11e) | 47 (46 silent) | +0.30 / +0.70 / +1.62 / +0.08 | +1.6 / +2.2 / +0.1 / -2.2 | 1289.4 Hz, +227 c | -53.5..-60.2 (47: -125) / -49.6..-78.3 | -6.74 dB |

- Onset: the firmware candidate's predicted 45 is confirmed in the renders (44 silent). The hardware stops between 46 and 47, so the firmware scaling alone is 1-2 steps low; the fit is on the edge.
- The firmware candidate holds the pitch flat while the hardware falls by 95 cents. The octave correction does not change the pitch-regression conclusion of section 10d; with the correct key it is slightly larger (up to +96 cents at 47, previously 84). The fit reproduces the pitch fall within 4 cents.
- Only the fit produces the hardware's second harmonic (H2 within about 3 dB from 63 to 51); the other two have none (symmetric clamp).
- Absolute pitch at note 64 is sharp in every candidate. Part of it is the 115-cent tracking or knob discrepancy in 11a; it is not fitted.

### 11d. Level versus cutoff (take 1, note 76) and the saw anchor
Level errors relative to cutoff 80, at cutoff 40 / 60 / 100:

| Candidate | Level error (dB) | f at 40/60/80/100 (Hz) | H2 / H3 (dBc) |
|---|---|---|---|
| Hardware | (reference) | 246.2 / 771.8 / 2416.7 / 7548.3 | -53..-56 / -54.5..-59.3 |
| Current default | +4.69 / +1.95 / -1.43 | 278 / 883 / 2804 / 8894 | -146..-152 / -27..-31 |
| Firmware | +4.94 / +2.09 / -1.58 | 241.7 / 767.5 / 2436.7 / 7737.7 | -129 / -36.6 |
| Fit 0.96 | +2.79 / +1.03 / -0.51 | 256.6 / 813.5 / 2578.9 / 8175 | -52..-56 / -48..-50 |
| Fit 0.955 | +2.79 / +1.03 / -0.51 | 256.3 / 812.7 / 2576.4 / 8167.8 | -52..-56 / -48.5..-50.4 |

Saw anchor (whistle RMS minus saw RMS, same key):
- Same session (take 2 at 63 against take 3, note 64): hardware +1.45 dB. Models: default +8.26, firmware +5.48, fit 0.96 -5.28, fit 0.955 -5.29.
- Take 1 against yesterday's saw is not usable directly (the saw was velocity 64). Anchored through today's saw at the same frequency (yesterday's RMS at 1130.8 Hz interpolated to -14.64 dBFS), the hardware whistle-to-saw is -2.15 / +0.70 / +2.78 / +4.27 dB at cutoff 40 / 60 / 80 / 100; assuming instead identical capture gain it is -4.19 / -1.34 / +0.74 / +2.23 dB. The models at note 76 give: default +8.09..+8.39, firmware +5.38..+5.49, fit 0.96 -6.79 / -5.70 / -4.65 / -3.67.
- So the default whistle is about 6-7 dB too loud against the saw, the firmware about 3-4 dB too loud, and the fit about 7 dB too quiet. None is circuit-justified to correct here: the whistle level depends on the limiter's clamp voltage and the output VCA, and fitting it would be a gain fit.

### 11e. Refit of the loop-gain scale
Only one parameter was refitted: `kFit4pmKScale`, the loop-gain tolerance that section 3 introduced at 0.96. The resonance-47 point is the cessation edge, and the simulator (`D:\000 software projects\eureka-vst\work\4pm-fit-20261205\sim\fit11.py`) gives:

| Scale | Level error at 59/55/51/47 (dB) | Pitch error (cents) | Edge |
|---|---|---|---|
| 0.97 | 47: +6.22 | - | 46 oscillates (too early) |
| 0.96 | +0.30 / +0.71 / +1.67 / +3.75 | within 4 | 47 oscillates, 46 silent |
| 0.955 | +0.30 / +0.70 / +1.62 / +0.18 | +1.7 / +2.2 / +0.1 / -2.4 | 47 oscillates, 46 silent |
| 0.95 | - | - | 47 dies (too late) |

0.955 (-4.5 %) is within the tolerance budget already used to justify 0.96: the 7805 rail (±4 %), R23/R30/R31 (1-5 %) and the OTA thermal voltage (section 2). It is fragile, though: the 47 level is on a steep slope, and 0.95 already silences 47. It sets only how close to the edge resonance 47 sits; a real unit's value is anywhere in that tolerance band. The Zener-pair constants are unchanged, so the section 6 datasheet flags still stand: reverse current at 1 V is 1.0 mA (1N5221B limit 100 uA) and the dynamic impedance at 20 mA is 49 ohm (limit 30 ohm).

Renders with 0.955 (`AMBIKA_4PM_FIT=1`): they match the simulator. Level error at 47 drops from +3.67 to +0.08 dB; every other figure moves by at most 0.2 dB or 0.3 cents. One regression: at resonance 47 the second harmonic disappears (-125 dBc against hardware -73.5 and -97.2 at 0.96), because the oscillation is now so small that it no longer reaches the asymmetric part of the Zener pair. H2 from 63 to 51 is unchanged. The whistle-to-saw error stays at -6.7 dB.

### 11f. Slow versus fast cutoff sweep
The slow sweep (take 4, 48.8 s) was more useful: 1854 stable frames over 47 cutoff codes, median 21 frames per code, 44 codes with at least 3 frames, level spread within a code 0.03 dB. The fast sweep gave 952 frames over 23 codes, median 13 per code, spread 0.05 dB, and skips half the codes. Use the slow speed for future sweeps.

### 11g. Tests
Build of the three targets with scale 0.955: OK. With `AMBIKA_4PM_FIT=1`, `ambika_engine_test` fails only the known check "4PM self-oscillation onset brackets bytes 63-65" (it keys on the firmware switch; see 11h). With both switches off, `ambika_engine_test` passes. `ambika_analog_batch_test` hit the 900 s ctest timeout in both runs because the machine was fully loaded by other work (every printed case had passed); rerun alone with fit on and a 3600 s timeout, it passed in 1506 s. Fit-off code is unchanged by the scale edit.

### 11h. Recommendation
Promote both together, as `AMBIKA_4PM_FIT` (which already contains the firmware scaling) with scale 0.955, rather than the firmware switch alone. Neither should be promoted without the user hearing it first.
- The firmware scaling is a source-verified firmware fact and belongs in any 4PM default. On its own, however, it gets the onset 1-2 steps early (45 against 46-47), holds pitch flat where the hardware falls by 95 cents (+96 cents error at 47, confirmed with the correct key), makes no H2, and leaves the whistle about 4 dB loud against the saw. Promoting it alone fixes the default's worst error (resonance 16-44 self-oscillation, +10 dB at 47) but adds an audible pitch regression.
- The fit, at 0.955, matches the hardware's level versus resonance within 1.7 dB, pitch within 2.2 cents, H2/H3 from 63 to 51 within about 3 dB, the cessation edge (47 oscillates, 46 does not) and level versus cutoff within 2.8 dB (the best of the three). Its costs, all flagged rather than fitted: the Zener-pair law is outside the 1N5221B datasheet (reverse current 10x, dynamic impedance 1.6x; section 2), the whistle is about 6.7 dB quiet against the saw, absolute pitch is about 1 semitone sharper than the firmware candidate at note 64 (part of the unexplained 115-cent tracking offset), resonance 47 depends on a loop-gain scale with only 0.5 % margin, and H2 vanishes right at 47.
- If the datasheet violation is not acceptable, the fallback is the firmware switch alone with the pitch regression and the 4 dB loud whistle written down as known errors. "Neither" is the worst option: the current default is the furthest from the hardware on onset (16), level at 47 (+10 dB) and whistle level (+6.8 dB).
- Either promotion must update the onset test (it keys on the firmware switch and expects bytes 63-65) and the MS/Whacky transfer-response test (section 10c).

### 11i. Files
- Patch (both candidates, scale 0.955, against the current `plugin\`): `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\4pm-candidates-s11.patch`.
- Analysis: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\an11\` (`hw11.py` and `hw11.json` hardware medians, `frames.py`, `decay.py`, `sweeps.py`, `render11.py`, results `s11-off.txt`, `s11-fw.txt`, `s11-fit.txt`, `s11-fit955.txt`, renders in `renders\`).
- Simulator: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\sim\fit11.py`.
- Logs: `D:\000 software projects\eureka-vst\work\4pm-fit-20261205\build-s11.log`, `ctest-s11-fit-on.log`, `ctest-s11-off.log`, `ctest-s11-batch-fit-on.log`.

## 12. Exact-match candidate, `AMBIKA_4PM_EXACT=1` (filter-4pm-exact, 2026-12-05)
Goal: close the whistle-to-saw level gap (-6.7 dB in section 11) from physical causes, not an output gain, while keeping onset, pitch and harmonics; then re-check everything else. The candidate is opt-in; the default sound and `plugin\` are unchanged.

### 12a. Physical causes found
1. **Shruthi oscillator level.** The Shruthi oscillator reaches the filter as a 0/5 V PWM signal (±2.5 V around its centre); the Ambika voice card uses an MCP4822 DAC at ±2.048 V. The plugin's filter input was scaled for the Ambika. Scaling the input by 2.5/2.048 = 1.2207 (+1.73 dB) makes the saw hotter by exactly what the hardware saw is. Because the whistle amplitude is set by the Zener limiter, not by the input, this moves the whistle-to-saw ratio by about 1.7 dB (measured: switching only this off leaves the candidate at +1.45 to +2.0 dB error, file `an12\s12-exact-osc0.txt`).
2. **Junction capacitance of the 1N5221B pair across C22 (220 pF).** The two back-to-back Zeners are a forward junction in series with a reverse junction; the reverse one's depletion capacitance (Cj0, Vj 0.75 V, M 0.33, FC 0.5) plus the forward one's diffusion charge (transit time 50.1 ns) add to C22 in an amplitude-dependent way. This slows cell 1 more at large swing, so the loop needs more gain to oscillate and the whistle level falls towards the onset in the hardware's shape. The previous fit had no capacitance and compensated with a too-strong tunnelling law that limited the whistle too early, which is where most of the -6.7 dB came from.
3. **Tunnelling law back inside the datasheet.** With the capacitance doing the shaping, the tunnelling constant drops from 4 to 11.5 (weaker conduction below the knee). Reverse current at 1 V is now about 17 uA (1N5221B limit 100 uA; was 1.0 mA) and dynamic impedance at 20 mA about 28 ohm including 10 ohm series resistance (limit 30 ohm; was 49 ohm). The section 6 datasheet flags are closed.

The firmware scaling (resonance x 92 >> 8) is kept. Loop-gain scale 1.5079 against the firmware code (k = 1.5079 x 16 x code / 255) puts the onset between resonance 46 and 47 (onset k = kth(a) / (16 x 66.5 / 255) with a = 1 + (Cj/2) / 220 pF).

Caveat: Cj0 = 1500 pF is an effective value, several times what a small-signal Zener of this class is usually quoted at; I found no datasheet figure to confirm or refute it. It may be absorbing other loading at that node (layout, the OTA output capacitance, the following stage). Treat it as a fitted value with a physical form, not a measured part value.

### 12b. Implementation
In `D:\000 software projects\eureka-vst\work\4pm-exact-20261205\src\plugin\engine\ambika_filters.h` only (scratch copy):
- switches: `AMBIKA_4PM_EXACT=1` turns the candidate on; `AMBIKA_4PM_EXACT_OSC=0` turns off only the Shruthi input scale; `AMBIKA_4PM_EXACT_TB`, `AMBIKA_4PM_EXACT_CJ` (pF), `AMBIKA_4PM_EXACT_KSCALE` override 11.5 / 1500 / 1.5079 for experiments;
- the pair limiter's inverse table takes the tunnelling constant; 16 limiter tables are built over the range of total capacitance and interpolated per sample from a 1/256 V capacitance table;
- cell 1's integration step is multiplied by 220 pF / (220 pF + Cpair(v));
- exact mode runs on the scalar path only (the AVX2 batch path is skipped for it), so it costs more CPU than the fit; not yet measured.

### 12c. Errors against VOL take 2 (note 64, cutoff 80; candidate `an12\s12-exactC.txt`, default `an12\s12-off.txt`)
Whistle level relative to the same-session saw (dB, model minus hardware):

| Resonance | Whistle/saw RMS | Whistle/saw fundamental | Level vs res 63 | Pitch vs res 63 (cents) |
|---:|---:|---:|---:|---:|
| 63 | -0.22 | -0.44 | 0.00 | 0.0 |
| 59 | +0.03 | -0.19 | +0.25 | -13.8 |
| 55 | +0.21 | 0.00 | +0.43 | -22.1 |
| 51 | +0.05 | -0.16 | +0.27 | -16.4 |
| 47 | +0.35 | +0.14 | +0.57 | +0.3 |

The level target (within about 0.5 dB) is met at all five resonances. Default for comparison: whistle +6.8 dB loud against the saw, onset at resonance 16. Section 11 fit: -6.7 dB.

Other errors, all remaining:

| Item | Hardware | Candidate | Section 11 fit | Default |
|---|---|---|---|---|
| Onset | 47 oscillates, 46 silent | same (45 renders at about -70 dBFS) | same | 16 |
| Relative pitch fall 63 to 47 | -94.8 cents | -94.5 cents; worst point -22 cents at 55 | within 2.2 cents | flat |
| H2 at res 63 (dBc) | -51.5 | -60.0 | about -52 | none |
| H3 at res 63 (dBc) | -56.4 | -40.5 (16 dB too strong) | -49.6 | -36.6 (firmware-only) |
| Absolute pitch, take 2, note 64 | 1130.8 Hz | 932.4 Hz, -334 cents | +227 cents | +372 cents |
| Absolute pitch, take 1, note 76, cutoff 80 | 2416.7 Hz | 1853.8 Hz, about -459 cents | +111 cents | |
| Level vs cutoff, take 1 (rel. cutoff 80, cutoff 40/60/100) | see 11d | +3.51 / +1.39 / -0.88 dB | 2.79 / 1.03 / -0.51 | |
| Saw H2..H6 (dBc) | -6.07 -9.77 -12.22 -14.3 -15.9 | -6.36 -10.1 -12.78 -14.97 -16.83 | | -6.24 -9.87 -12.4 -14.42 -16.07 |

- **H3:** the louder whistle now drives the output VCA's tanh harder, so the third harmonic rises. The hardware's VCA is evidently cleaner at this level, or its whistle is shaped differently before it; not resolved.
- **Absolute pitch:** the capacitance lowers the whistle by about 560 cents, so absolute pitch swings from sharp to flat. The 115-cent offset between sessions is not explained either; absolute pitch remains the largest open error, and closing it needs the cutoff calibration retuned for exact mode (the cutoff-to-frequency map, not the resonance path). Not done here, because it would also move the saw tone and needs its own check.
- **Saw spectrum:** up to 0.9 dB more roll-off at H6 than the default (cell 1 is slightly slower even at saw amplitude).
- **Decay after resonance is lowered:** not re-measured; the offline renderer cannot step resonance during a note.
- **Margin at 47:** the onset is still on a steep slope; tunnelling 12.4 / Cj 1382 pF / scale 1.446 puts 47 at -1.4 dB and 10.5 / 1650 / 1.5673 at -1.1 dB, so the fitted point is a compromise between level at 63 and level at 47.

### 12d. Tests (`ctest-exact-off.log`, `ctest-exact-on.log`)
Switch off: all 8 tests pass (engine 34.6 s, analog batch 526 s, note level 79 s). The default is unchanged.
Switch on (`AMBIKA_4PM_EXACT=1`): 7 of 8 pass; `ambika_analog_batch_test` (953 s, the batch path skips exact mode), `ambika_note_level_test` (436 s, slower because exact runs scalar), filter fold and the SVF/SMR tests all pass. `ambika_engine_test` fails two checks:
- "4PM all 15 modes x 4 flavours match published linear responses and 10p switched cell": worst case 70.99 % off. This is real, not a test artefact. At small signal both Zener junctions sit at 0 V, so the pair adds Cj0/2 = 750 pF to C22's 220 pF and cell 1 runs about 4.4 times slower than the published linear response assumes; together with the 1.22 input scale this breaks the linear-response check. At saw and whistle amplitudes the pair is biased and its capacitance is much smaller, which is why the saw spectrum moves by under 1 dB. Quiet inputs (low velocity, low oscillator level, external audio) will sound darker than the default 4PM.
- "4PM self-oscillation onset brackets bytes 63-65 near cutoff": the probe finds no oscillation above byte 65 and a ringing at 179 Hz against a 384 Hz cutoff. Expected: the onset moved to resonance 46/47 and the pitch fell.

### 12e. Recommendation
The whistle-to-saw gap is closed (within 0.35 dB RMS at 63-47) from physical causes, and the Zener law is back inside the datasheet. Do not promote yet: H3 is 16 dB too strong, absolute pitch is now about 3.3-4.6 semitones flat, and the small-signal response is far from the published linear one (cell 1 about 4.4 times slower when the pair is unbiased), all audible. The 1500 pF effective capacitance is the common cause of the pitch and small-signal errors, so the most likely next physical step is to find what else loads that node rather than keep the large Zener capacitance. Listen to the paired files first. If the user accepts the level and character, the next step is a cutoff-calibration retune for exact mode (absolute pitch) and a look at the VCA drive (H3), then promotion with the user's explicit yes.

Test limits that must change on promotion:
- `ambika_engine_test` "4PM self-oscillation onset brackets bytes 63-65" (crossing within 2 Hz of 384 Hz): moves to bytes about 184/188 (resonance 46/47), and its pitch tolerance must follow the new absolute pitch.
- The MS/Whacky transfer-response check from section 10c, if exact replaces the fit.
- The linear-response check ("4PM all 15 modes x 4 flavours match published linear responses"): either its reference must include the pair capacitance, or the capacitance law must be revised so small-signal behaviour stays near the published response (see 12d). The batch and note-level tests need no change.

### 12f. Files
- Listening set (16-bit, 48 kHz, one common gain 2.7994 = -1 dBFS at the loudest peak): `D:\000 software projects\eureka-vst\work\4pm-exact-20261205\listen\` (`res63/59/55/51/47/45`, `saw`, `sweep_take1`, each `_default` and `_candidate`; `README.txt`).
- Patches: `D:\000 software projects\eureka-vst\work\4pm-exact-20261205\4pm-exact-cumulative.patch` (against the current `plugin\`, includes the section 11 changes) and `4pm-exact-incremental-over-s11.patch`.
- Simulator and fit log: `D:\000 software projects\eureka-vst\work\4pm-exact-20261205\sim\fit13.py`, `fit13.jsonl`.
- Analysis: `D:\000 software projects\eureka-vst\work\4pm-exact-20261205\an12\` (`render12.py`, results `s12-off.txt`, `s12-exact.txt`, `s12-exactB.txt`, `s12-exactC.txt`, `s12-exact-osc0.txt`).
- Build and logs: `D:\000 software projects\eureka-vst\work\4pm-exact-20261205\build\`, `build.log`, `ctest-exact-off.log`, `ctest-exact-on.log`.

## 13. Exact candidate, second pass: no added capacitance, soft Zener leakage (filter-4pm-exact2, 2026-12-05)
Work folder: `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\` (scratch copy of section 12; `D:\000 software projects\eureka-vst\plugin\` is not touched). The candidate stays opt-in: with no switches the plug-in is unchanged.

### 13a. What changed and why
Section 12 needed an effective 1500 pF across the Zener pair and a loop-gain scale of 1.5079. Both are gone:
- **No added capacitance.** With the datasheet junction capacitance (about 388 pF at 0 V for a 1N5221B) the circuit simulator fits worse (cost 11.7) than with none (cost 0.73), so Cj is 0 and the capacitance tables are no longer built. This removes the cause of section 12's pitch error (whistle 3.3-4.6 semitones flat) and of the small-signal error.
- **Soft sub-breakdown conduction.** Each 1N5221B (2.4 V) now conducts its tunnelling current (unchanged: tb 11.5, tvj 2.2, anchored at 2.4 V / 20 mA) plus a soft pre-breakdown branch I = I1 (Vr / 1 V)^m with I1 = 5.4 uA, m = 4.465. Low-voltage Zeners break down by tunnelling and have a very soft knee, so measurable current well below VZ is expected. At 1 V reverse the pair passes about 22 uA in total, inside the datasheet's 100 uA maximum reverse leakage at 1 V. The negative half leaks 1.537 times more than the positive half (part-to-part difference of the two diodes); this replaces section 12's 20 mV VZ offset (now 0) and is what sets H2.
- **Loop gain scale 0.960** (was 1.5079). This places firmware resonance code 67 (resonance 47) just above the self-oscillation threshold and code 66 (resonance 46) just below it, as on the hardware. A 4 % shortfall in loop gain is within ordinary resistor and OTA-transconductance tolerance; it is still a fitted value.
- **Input level.** The Shruthi oscillator path is modelled as the PWM DAC scale 2.5 V / 2.048 V times the init patch's oscillator mix 0.5 (mix 32 of 63), times a fitted residual of 0.931 (-0.62 dB). Section 12 needed a -4.3 dB residual in the simulator; the remaining unexplained part is now 0.6 dB.
- **Optional pitch trim** (`AMBIKA_4PM_EXACT_TRIM=1`, off by default even within the candidate): shifts the cutoff frequency by -228.2 cents at cutoff byte 160 with a slope of -0.3815 cents per byte. See 13c.

Switches (scratch copy only): `AMBIKA_4PM_EXACT=1` turns the candidate on. Experiment overrides: `AMBIKA_4PM_EXACT_I1` (A), `_M`, `_ASYM`, `_DV` (V), `_INFIT`, `_KSCALE`, `_CJ` (pF; above 0 brings back section 12's capacitance path), `_TB`, `_TRIM`, `_TRIM_C`, `_TRIM_S`. Exact mode still runs on the scalar path only; the AVX2 batch path skips it.

### 13b. Errors against VOL takes (model minus hardware)
Results: `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\an13\s13-final.txt` (candidate), `s13-final-trim.txt` (candidate with trim), `s13-default.txt` (shipping default). Take 2 is note 64, cutoff 80; levels are relative to resonance 63 of the same render; whistle/saw compares each plateau with the take 3 saw.

Take 2, resonance plateaus:

| Resonance | Whistle/saw RMS (dB): candidate / with trim / default | Level vs res 63 (dB): candidate / trim | Pitch vs res 63 (cents): candidate / trim | H2 dBc: hw / candidate | H3 dBc: hw / candidate |
|---:|---|---|---|---|---|
| 63 | +0.12 / -0.11 / +6.81 | 0.00 / 0.00 | 0.0 / 0.0 | -51.5 / -51.2 | -56.4 / -56.6 |
| 59 | +0.11 / -0.11 / +7.33 | -0.01 / 0.00 | +0.5 / +0.4 | -53.7 / -53.1 | -57.1 / -59.0 |
| 55 | +0.14 / -0.08 / +8.02 | +0.02 / +0.03 | +0.7 / +0.6 | -56.7 / -55.7 | -57.9 / -61.2 |
| 51 | +0.28 / +0.07 / +9.60 | +0.17 / +0.18 | 0.0 / -0.4 | -63.0 / -61.6 | -59.9 / -64.0 |
| 47 | +0.15 / -0.01 / +16.89 | +0.03 / +0.10 | -1.9 / -2.8 | -73.5 / -90.3 | -73.2 / -75.4 |

All whistle/saw errors are within 0.35 dB in both trim states (worst +0.28 dB at 51). Section 12 was -0.22..+0.35 dB with H3 16 dB too strong.

Other items:

| Item | Hardware | Candidate | With trim | Section 12 | Default |
|---|---|---|---|---|---|
| Onset | 47 oscillates, 46 silent | same | same | same | oscillates at every scanned value (42-50) |
| H2 / H3 at res 63 (dBc) | -51.5 / -56.4 | -51.2 / -56.6 | -51.2 / -56.0 | -60.0 / -40.5 | none / -28.3 |
| Absolute pitch, take 2 (res 63) | 1130.8 Hz | 1290.2 Hz, +228.2 cents | 1131.5 Hz, +1.1 cents | -334 cents | +372 cents |
| Absolute pitch, take 1, note 76, cutoff 40/60/80/100 | 246.2 / 771.8 / 2416.7 / 7548.3 Hz | +77.5 / +92.9 / +107.2 / +123.6 cents | -128.8 / -128.3 / -128.8 / -127.6 cents | about -459 at 80 | +210 / +233 / +257 / +284 |
| Take 1 level vs cutoff 80 (dB), cutoff 40/60/100 | -4.93 / -2.08 / +1.49 | +0.48 / -0.04 / +0.11 | +0.47 / -0.06 / +0.19 | +3.51 / +1.39 / -0.88 | +4.69 / +1.95 / -1.43 |
| Saw roll-off error, H2..H10 (dB) | | -0.10 ... worst -0.15 (H9); H6 -0.07 | worst -0.31 (H9); H6 -0.14 | H6 about -0.9 | worst -0.24; H6 -0.16 |

Onset robustness: in the plug-in, code 67 starts to oscillate between loop-gain scales 0.950 and 0.952, code 66 between 0.964 and 0.966. At 0.960 the margin is +0.9 % in loop gain above the resonance-47 threshold and 0.4 % below the resonance-46 threshold. 90 s renders at resonance 46 stay at the numerical noise floor (-130 dBFS, no growth over 90 s) with trim on and off; 45 sits at -138 dBFS. The hardware itself is near threshold at 47 (its plateau is 10 dB below 63), so a small margin is what the recording shows; but a 0.4 % loop-gain change (component drift on real units, or a later change to the cutoff law) would move the onset by one firmware code. I could not widen it without losing the level at 47: the 47 level depends steeply on the margin.

### 13c. Absolute pitch and the session offset
The whistle sits about 99 cents above the cell frequency, set by the loop gain alone; the cutoff map itself is the shipping one. Without trim the candidate is +228 cents sharp on take 2 and +78..+124 cents sharp on take 1. The take 1 error grows with cutoff at 0.3815 cents per cutoff byte (the hardware cutoff law is 0.38 cents per byte shallower than the model's). Extrapolated to cutoff byte 160, take 1 is +98.8 cents against take 2's +228.2, so the two sessions differ by about 129 cents (the brief's estimate was 115). The firmware's key tracking is exact, so this is a session or hardware effect: temperature drift of the exponential converter, a moved cutoff knob, or a setting that was not as noted. One offset cannot match both sessions. The trim is anchored to take 2 (the longer, cleaner reference) and leaves take 1 at a constant -128 cents, with the slope corrected (take 1 spread across cutoff 40-100 is 1.2 cents). Without a third session I cannot say which session is right, so the trim stays off by default.

### 13d. Tests
Final build (input residual 0.931), logs in `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\`:
- **Switch off** (`ctest-exact-off.log`): all 8 tests pass. The default is unchanged.
- **Switch on** (`AMBIKA_4PM_EXACT=1`, `ctest-exact-on.log`): 6 of 8 pass (analog batch, filter fold, SVF/SMR schematic and reference, wave sequence, sample-rate accuracy). Two fail, all expected:
  - `ambika_engine_test`, "4PM all 15 modes x 4 flavours match published linear responses": worst 43.24 %. This is the flat input scale only (1 - 0.568 = 0.432). Re-run with the scale set to unity (`AMBIKA_4PM_EXACT_INFIT=1.6384`, log `tmp\engine_exact_g1.log`): worst 0.11 %, check passes. Section 12's 70.99 % shape error from the added capacitance is gone; quiet signals are no longer darker.
  - `ambika_engine_test`, "4PM self-oscillation onset brackets bytes 63-65": nothing oscillates at byte 65 because the onset is now at bytes 184-188 (resonance 46/47), as on the hardware.
  - `ambika_note_level_test`: 5 settings fail the 4.5 dB note-to-note spread limit, all 4PM Liquid at resonance 63 (pole mixes 0, 2, 7, 8, 14; spread 5.3-5.8 dB, quietest at note 24, loudest at 84; the default has 0.2-0.4 dB). This is the hardware's whistle level following cutoff (13f).
- **Switch on with trim** (`ctest-exact-on-trim.log`): the same 2 tests fail with the same checks; the linear-response check is worse (75.01 %) because the trim also moves the 384 Hz anchor by about -180 cents, and the note-level spread is 5.6-5.9 dB.
- Earlier run with residual 0.944 (`ctest-exact-off-infit0944.log`, `ctest-exact-on-infit0944.log`): same pattern.

### 13e. CPU
`ambika_filter_bench cpu-4pm` (6 voices, 2x oversampled filter path, 400 blocks of 128 samples = 1.306 s of audio; each figure the median of 5 timings), run 3 times interleaved off / on / on with trim; log `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\tmp\cpu13.log`. The machine was shared with other test runs during the timing, so absolute figures are inflated; the ratios are the useful part.

| Case (6 voices) | Default (3 runs, ms) | Candidate | Candidate with trim | Candidate / default (medians) |
|---|---|---|---|---|
| 4PM Liquid LP4 | 277 / 271 / 247 | 1810 / 1380 / 1368 | 1455 / 1299 / 1344 | about 5.1x |
| 4PM Whacky phaser (soft flavour, not exact) | 609 / 549 / 595 | 1957 / 1719 / 1872 | 1895 / 1767 / 2162 | about 3.1x |
| Ambika 4P (reference) | 111 / 112 / 131 | 116 / 120 / 134 | 120 / 115 / 120 | 1.0x |

Per voice, the Liquid 4PM goes from about 3.5 % to about 17.6 % of one core (median, under the shared load). The cost has two parts: exact mode is scalar-only (the AVX2 four-voice batch path is skipped whenever the switch is on, which is also why the Whacky flavour, which does not use the exact law, slows by about 3x), and the exact pair inverse uses a power law per table point (table build only; per sample it is an interpolated lookup like the fit). The trim costs nothing measurable (one exp2 per coefficient update). Bringing exact mode into the AVX2 batch path is the obvious next CPU step before promotion; it needs the per-sample sign-selected inverse table (positive/negative half) in the batch kernel.

### 13f. Trade-offs that remain
- **Overall level.** The candidate's 4PM input is 0.57 times the default's (Shruthi DAC scale times mix 0.5 times 0.931): the saw through the open filter is 4.8 dB quieter than the default 4PM (listening set: -17.8 against -13.0 dBFS RMS), and the whistle is about 12 dB quieter than the default's. This is the hardware ratio, but users of the current 4PM will hear the card get quieter.
- **Key-tracked whistle level.** At resonance 63 the whistle now rises with cutoff (take 1: -4.9 dB from cutoff 80 to 40, +1.5 dB to 100; the model is within 0.5 dB of that). Across notes 24-84 that is a 5.3-5.8 dB spread for the Liquid flavour (Wobbly shows the same but is not spread-checked), which fails the note-level test's 4.5 dB limit (13d). It follows the hardware, but it is a change from the default's flat 0.2-2.6 dB.
- **Take 1 absolute level** against the take 3 saw is about 1.9 dB off (model whistle/saw +2.8 dB at cutoff 80, hardware +0.75 dB), while take 2 matches within 0.3 dB. Together with the 129-cent pitch offset this points to take 1 being recorded in a different state; I did not fit to it.
- **Resonance 47 harmonics.** H2 at 47 is -90 dBc against -73.5 on the hardware (H3 is close); at 63-51 H2 is within 1.4 dB. The asymmetric leakage that produces H2 does too little near threshold.
- **Take 1 harmonics at low cutoff.** At cutoff 40, H2 is -51.2 against -55.3 dBc and H3 -51.9 against -55.6 dBc (4 dB too strong).
- **Unexplained input residual** of -0.62 dB (0.931). The fit with trim off wants 0.944; 0.931 is a compromise so both trim states stay within 0.35 dB.
- **Fitted, not measured:** I1, m, the 1.537 asymmetry and the 0.960 loop-gain scale. The 22 uA at 1 V is within the datasheet maximum but no datasheet gives a typical curve. The datasheet junction capacitance is not used, because the fit is worse with it; the model therefore ignores that capacitance.
- **Decay after resonance is lowered** is not re-measured (the offline renderer cannot step resonance during a note).

### 13g. Recommendation
The candidate now meets the main targets from physical forms without the effective 1500 pF: whistle/saw within 0.35 dB at 63-47, onset at 47/46, H2 and H3 at resonance 63 within 0.3 dB, saw roll-off within 0.15 dB, take 1 level-versus-cutoff within 0.5 dB, small-signal response equal to the published linear response once the input scale is divided out. I recommend it as the next 4PM default **after listening**, with the trim left off until a third recording settles the session offset (then either promote the trim or retune the cutoff map, which also moves the saw tone). Promotion needs the user's explicit yes and the test changes below. The three audible changes to judge are the 4.8 dB lower card level, the key-tracked whistle level, and the absolute pitch (+228 cents on take 2 without trim).

Test limits that change on promotion:
- `ambika_engine_test` "4PM all 15 modes x 4 flavours match published linear responses": divide out the exact-mode input scale (2.5/2.048 x 0.5 x 0.931 = 0.568). With the scale removed (`AMBIKA_4PM_EXACT_INFIT=1.6384`) the worst case is 0.11 % and the check passes; as is, it fails at 43.24 %, which is exactly 1 - 0.568 (the input scale, not a shape error). With trim on, the 384 Hz anchor also moves by the trim, so the reference must use the trimmed frequency.
- `ambika_engine_test` "4PM self-oscillation onset brackets bytes 63-65 near cutoff": move to bytes 184 / 188 (resonance 46 / 47, firmware codes 66 / 67) and to the whistle pitch, about 99 cents above the cell frequency (about 406 Hz at the 384 Hz anchor without trim).
- `ambika_note_level_test` spread limit 4.5 dB: raise to about 6.5 dB for 4PM Liquid at resonance 63 in exact mode (or exempt them), because the hardware's whistle level follows cutoff.
- The MS/Whacky transfer-response check from section 10c, if exact replaces the fit (exact leaves the soft flavours on the old limiter).

### 13h. Files
- Patches: `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\patch\4pm-exact2-cumulative.patch` (against the current `D:\000 software projects\eureka-vst\plugin\`, `engine\ambika_filters.h` and `engine\ambika_filters_avx2.cc` only, includes sections 11-13; `git apply --check` passes) and `4pm-exact2-incremental-over-s12.patch`. The live plug-in's `engine.h`, `part.cc`, `part.h` and `parameters.cc` have since changed in other work; the patch does not touch them.
- Build: `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\build\Release\` (0 warnings, `build.log`).
- Tests: `ctest-exact-off.log`, `ctest-exact-on.log`, `ctest-exact-on-trim.log` in the work folder; earlier run with input residual 0.944: `ctest-exact-off-infit0944.log`, `ctest-exact-on-infit0944.log`; unscaled linear check: `tmp\engine_exact_g1.log`.
- Analysis: `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\an13\` (`render13.py`, `hw11.json`, results `s13-*.txt`); onset renders `renders\onset\`; circuit simulator and fit `sim\chain4pm.cc`, `sim\fit2.py`, `sim\fit2.jsonl` (`sim\fit13.*` are the section 12 files).
- Listening set: `D:\000 software projects\eureka-vst\work\4pm-exact2-20261205\listen\` (16-bit, 48 kHz; `res63/59/55/51/47/45`, `saw`, `sweep_take1`, each `_default`, `_candidate` (with trim) and `_hardware`, plus `res47_to_end_hardware`; `README.txt` lists every file's level). Model files share one gain (2.7994, -1 dBFS at the loudest peak); hardware files share one gain (0.6462) chosen so the hardware saw RMS equals the candidate saw RMS.


## 14. Exact candidate, third pass: AVX2 batch path, physical cutoff law, output-VCA offset (filter-4pm-exact3, 2026-12-05)
Work folder: `D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\`. Still opt-in (`AMBIKA_4PM_EXACT=1`); with the switch off the plug-in is unchanged (14e). Every section 13 match is kept or improved (14b).

### 14a. What changed and why
1. **Exact mode in the AVX2 batch path** (`engine\ambika_filters_avx2.cc`). Section 13 skipped the batch path whenever the switch was on. Both Mission kernels (uniform and mixed-lane) now run the exact law: the Shruthi input gain, and the sign-selected pair inverse (`ExactPairLimit8`: one gather from the positive or negative table per lane; both tables sit in the same static array, so one gather with a per-lane offset serves both signs). Each kernel is a separate template instance (`exact = true/false`), so the default instance compiles to the same code as before. A batch is only formed from voices with the same switch state. Result: bit-identical to the scalar path (`ambika_analog_batch_test`, 858,480,000 sample-exact comparisons, switch off and on).
2. **Absolute pitch from the V2164 control law** (`FourPmExactCellHz`, default on, `AMBIKA_4PM_EXACT_VCA=0` turns it off). Each 4PM cell is a V2164 VCA driving a 33k / 220p integrator, so at 0 dB VCA gain the cell sits at its unity-gain frequency f_u = 1 / (2 pi 33k 220p) = 21.92 kHz, which is byte 260.04 on the shipping map 12 x 2^(c/24) Hz. The V2164 control law is -33 mV/dB at 25 C and proportional to absolute temperature. The cutoff map becomes hz = f_u x 2^(s (c - 260.04) / 24 + dB / 6.0206), s = 298.15 / (298.15 + dT):
   - **The 0.38 cents/byte shallower slope** is the PTAT temperature coefficient: dT = +2.29 K above the 25 C trim temperature gives (1 - s) x 50 cents = 0.3815 cents/byte, the take 1 slope. The same slope would follow from a 0.76 % error of the F_CV scale trimmer R4 (5k + 22k); one recording cannot separate the two.
   - **The +228-cent offset** is a control-voltage offset of -1.336 dB (about -44 mV at the V2164 control pins), within the range of the F_CV offset trimmer R3 (5k + 22k). It is anchored to take 2, the longer and cleaner reference. Numerically the law equals the section 13 trim, so take 2 and take 1 errors are unchanged (14b).
   - **The 129-cent session offset is not explained by this and is not fitted.** One alternative reading: a single fixed offset of -137.4 cents with take 1 at +2.3 K and take 2 at -5.4 K (7.7 K between sessions). Take 2's slope was never measured (it is one cutoff), so this cannot be checked. Take 1 stays at a constant -128.6 cents.
   - **Saw tone.** The law also lowers the open-filter cutoff by about 264 cents (to about 16 kHz). The saw roll-off error is worst -0.31 dB (H9) and -0.14 dB at H6, against -0.15 / -0.07 dB without the law; I count that as unchanged (both within the 0.35 dB band).
3. **Output VCA offset** (`FourPmExactVcaOfs`, `AMBIKA_4PM_EXACT_VOS`, default -0.35 mV) and **asymmetry 1.30** (was 1.537). The output VCA is the LM13700 behind the 10k/1k divider, modelled as tanh(v / 2VT). An input offset makes it slightly even: tanh(v/2VT + d) - tanh(d) (the DC is removed). This is the only even-harmonic source that does not vanish at the oscillation threshold. Every limiter-side asymmetry (ASYM, MNEG, DV) scales with the Zener leakage, which goes to zero at threshold, so H2 at resonance 47 could not be raised from the loop (best tried: 29.6 dB fall from 63 to 47 against the hardware's 22 dB). The OTA offset gives H2 about d u / 2 relative to the fundamental at every level. -0.35 mV is inside the LM13700 datasheet range (0.4 mV typical, 4 mV maximum); its sign adds in phase with the leakage asymmetry, so the asymmetry is lowered to 1.30 to keep resonances 63-51. The offset sits outside the loop: levels, pitch, onset and H3 do not move (checked: all identical to 0.01 dB with VOS 0 / 0.5 / 1 / 2 / 4 mV).

### 14b. Errors against VOL takes (model minus hardware)
Results: `D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\an14\s14-final.txt` (runs `exact3` = candidate defaults, `s13law` = section 13 law without trim, `default` = shipping model). Take 2 is note 64, cutoff 80.

Take 2, resonance plateaus (candidate):

| Resonance | Whistle/saw RMS (dB) exact3 / s13 | Level vs res 63 (dB) | Pitch vs res 63 (cents) | Absolute pitch (cents) | H2 dBc: hw / exact3 / s13 | H3 dBc: hw / exact3 |
|---:|---|---:|---:|---:|---|---|
| 63 | +0.03 / +0.12 | 0.00 | 0.0 | +0.7 | -51.5 / -53.5 / -51.2 | -56.4 / -56.3 |
| 59 | +0.02 / +0.11 | -0.01 | +0.4 | +1.1 | -53.7 / -54.9 / -53.1 | -57.1 / -58.8 |
| 55 | +0.05 / +0.14 | +0.02 | +0.6 | +1.3 | -56.7 / -56.9 / -55.7 | -57.9 / -61.2 |
| 51 | +0.20 / +0.28 | +0.17 | -0.3 | +0.4 | -63.0 / -61.0 / -61.6 | -59.9 / -64.2 |
| 47 | +0.06 / +0.15 | +0.03 | -2.5 | -1.7 | -73.5 / -74.7 / -90.3 | -73.2 / -75.7 |

H2 error at 63/59/55/51/47: -2.0 / -1.2 / -0.2 / +2.0 / -1.2 dB (section 13: +0.3 / +0.6 / +1.0 / +1.4 / -16.8 dB). Largest H2 error falls from 16.8 to 2.0 dB; the price is about 2 dB at 63 and 51.

Other items:

| Item | Hardware | exact3 | Section 13 (with trim) | Default |
|---|---|---|---|---|
| Onset | 47 oscillates, 46 silent | same; 90 s at 46: -130 dBFS, no growth | same | oscillates at 42-50 |
| Absolute pitch take 2 (res 63) | 1130.8 Hz | 1131.3 Hz, +0.7 cents | +1.1 cents | +372 cents |
| Absolute pitch take 1, cutoff 40/60/80/100 | 246.2 / 771.8 / 2416.7 / 7548.3 Hz | -128.9 / -128.6 / -129.3 / -128.2 cents | -128.8 / -128.3 / -128.8 / -127.6 | +210 / +233 / +257 / +284 |
| Take 1 level vs cutoff 80, cutoff 40/60/100 (dB) | -4.93 / -2.08 / +1.49 | error +0.48 / -0.05 / +0.14 | +0.47 / -0.06 / +0.19 | +4.69 / +1.95 / -1.43 |
| Take 1 H2 at cutoff 40/60/80/100 (dBc) | -55.3 / -53.0 / -53.4 / -55.9 | -54.1 / -53.6 / -53.7 / -56.4 | -51.2 / -51.1 / -52.0 / -57.1 | none |
| Take 1 H3 at cutoff 40/60/80/100 (dBc) | -55.6 / -56.9 / -59.3 / -54.5 | -51.8 / -54.5 / -59.0 / -57.6 | -51.9 / -54.7 / -59.2 / n/a | -31 / -29 / -27 / n/a |
| Saw roll-off error H2..H10 | | worst -0.31 (H9) | worst -0.31 (H9) | worst -0.24 |

Goal 4 status: H2 at 47 fixed (-74.7 against -73.5); take 1 H2 at cutoff 40 now 1.2 dB strong (was 4.0). **Take 1 H3 at cutoff 40 stays 3.8 dB too strong.** No tested parameter moves it without breaking take 2 (MNEG, DV and VOS leave H3 unchanged; it follows the loop-gain/limiter shape at low cutoff). Like the take 1 absolute level (model whistle/saw +2.7 dB against +0.75 at cutoff 80, unchanged from section 13) it may be part of take 1's different session state; I did not fit it.

### 14c. Onset margin
Measured in the plug-in with the exact3 defaults (20 s renders, loop-gain scale `AMBIKA_4PM_EXACT_KSCALE` scanned): resonance 47 stops oscillating between 0.950 and 0.951, resonance 46 starts between 0.965 and 0.966. At the default 0.960 the margins are +1.0 % above the 47 threshold and 0.5-0.6 % below the 46 threshold, as in section 13. The window between the two firmware codes (67/66) is only 1.5 % wide, set by the code quantisation (code = byte x 92 >> 8); the hardware sits in the same window. Moving to the centre (about 0.958) costs about 1 dB of the resonance-47 level, which depends steeply on the margin. No physical parameter widens the window: anything that adds small-signal leakage (lower MNEG, an offset) raises the gain needed at 47 and shrinks the 46 margin; the output-VCA offset is outside the loop and does not affect it. Kept at 0.960 and documented: a 0.5 % loop-gain drift (component tolerance on a real card) moves the onset by one code, which the hardware is likely to do too.

### 14d. CPU
`ambika_filter_bench cpu-4pm` (6 voices, 2x oversampled filter path; each figure the bench's own median of 5 timings of 400 blocks of 128 samples). Three builds interleaved in alternating order: `base` = unmodified engine (`D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\build-base\`, engine files from `engine-base-snapshot\`), `off` and `on` = this candidate with the switch off and on. 16 rounds over two runs (logs `logs\cpu-bench-3way-b.txt`, `logs\cpu-bench-3way-c.txt`); the machine was shared with the test run, so absolute figures carry about +/-5 % noise.

| Case (6 voices) | base (median ms) | off | on | off / base | on / base |
|---|---:|---:|---:|---:|---:|
| 4PM Liquid LP4 (exact law) | 233.8 | 233.8 | 295.5 | 1.000 | 1.26 |
| 4PM Whacky phaser (soft flavour: exact input gain and VCA only) | 591.7 | 596.2 | 621.1 | 1.008 | 1.05 |
| Ambika 4P (reference, untouched) | 108.7 | 107.1 | 107.6 | 0.985 | 0.99 |

Exact mode now costs 1.26x the default per 4PM Liquid voice (section 13: about 5.1x), inside the 1.3x target; one earlier 7-round run gave 1.31x and another 1.26x, so the true figure is about 1.25-1.3x. The extra cost is the per-sample gather of the pair inverse. The output-VCA offset costs nothing measurable (`logs\cpu-bench-vos.txt`: 291.6 ms with, 291.5 ms without). With the switch off, the default is within noise of the unmodified engine; a first version without the template split was 2-4 % slower with the switch off, which is why the kernels are now separate instances.

### 14e. Tests
Full suite (`ctest`, 8 tests, Release, final build), run twice on the final sources including the test edits of 14g:
- Switch off: 8/8 pass (`ctest-r3-exact-off.log`). The default plug-in is unchanged; the edited tests take their old branches.
- Switch on (`AMBIKA_4PM_EXACT=1`): 8/8 pass (`ctest-r3-exact-on.log`; status `tests_r3_status.txt`).
- Batch path: `ambika_analog_batch_test` compares the AVX2 batch output with the scalar path sample by sample; 858,480,000 comparisons, identical with the switch off and on (well inside the 1e-6 requirement).
- Before the test edits, the switch-on suite gave 6/8 (`ctest-exact-on-r2.log`; section 13 law: `ctest-exact-on-s13.log`, same failures). The failures were expected behaviour of the exact model checked against default-model numbers: the engine linear-response check (worst 75 %, because exact mode has the 0.568 input gain and the law cutoff), the onset check (byte 65 silent, because exact onset is at the hardware's 47/46, i.e. bytes 188/184), and the note-level spread for 4P mix liquid resonance 63 (5.5-5.8 dB against the 4.5 dB limit; the whistle level follows cutoff, as on the hardware).
- Onset correction to section 13g: in exact mode the whistle just above onset rings at the cell frequency of the law (byte 120: cell 339.56 Hz, measured 341.0 Hz), not 99 cents above it. It builds slowly near onset, so the check needs a 10 s probe.

### 14f. Trade-offs that remain
- All section 13 trade-offs that concern the default stay: card level 4.8 dB lower, whistle level follows cutoff (note-level spread above 4.5 dB), take 1 recorded in a different state (129 cents, 1.9 dB level).
- **The absolute pitch law is on by default in exact mode** (section 13's trim was off). It is anchored to take 2; take 1 is -128.6 cents flat. If a third recording settles which session is right, only `AMBIKA_4PM_EXACT_VCA_DB` changes (and `_VCA_DT` if the slope differs).
- **H2 is about 2 dB off at resonance 63 (weaker) and 51 (stronger)**, the cost of fixing 47. The previous law matched 63-51 within 1.4 dB but missed 47 by 16.8 dB.
- **Take 1 H3 at low cutoff** 3.8 dB too strong, unexplained (14b).
- **Fitted, not measured:** the -0.35 mV offset and the 1.30 asymmetry (in addition to section 13's I1, m and loop-gain scale). The offset value and its sign are plausible for an LM13700 but are card-specific.

### 14g. Recommendation
The exact candidate is now affordable (1.26x per voice, no cost with the switch off) and matches take 2 within 0.2 dB in level, 2.5 cents in pitch (absolute and relative) and 2 dB in H2/H3 at every resonance plateau, with onset at 47/46 and the saw unchanged. I recommend it as the next 4PM default **after listening** (`D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\listen\`), with the user's explicit yes. Audible things to judge are the same as section 13 plus the absolute pitch, which is now right for take 2 by default.

Test limits that change on promotion:
These edits are in the work copy and in the patch. They are conditional on `FourPmExactEnabled()`, so they serve both "exact opt-in" (this patch) and "exact as default" with no further change:
1. `plugin\tests\engine_test.cc`, Mission linear-response check: expected amplitude = input amplitude x `FourPmExactInputGain()` (0.5682) x |pole-mix response| at the law cell frequency `FourPmExactCellHz(cutoff)` (339.56 Hz at byte 120) instead of `FourPoleMissionCutoffToHz`. Result with exact: worst error 0.12 % (default: 0.11 %).
2. `plugin\tests\engine_test.cc`, Mission onset check: bytes 184 (must stay silent) and 188 (must oscillate) instead of 63/65; whistle expected at the cell frequency of byte 120 within 1 % instead of 384 Hz within 2 Hz; probe length 480,000 samples (10 s) instead of 72,000. `MeasureMissionRingdown` gains reference-frequency and length arguments. Result: byte 184 tail 3.7e-6 V, byte 188 tail 0.243 V at 341.0 Hz. The check names are unchanged.
3. `plugin\tests\note_level_test.cc`: spread limit 6.5 dB (instead of 4.5 dB) only for card 1 (4P), flavour 0 (Liquid), resonance 63 with exact on. Measured spreads 5.5-5.8 dB.
No change is needed in the batch, fold, SVF or other tests; MS and Whacky pass unchanged.

To make exact the default, one line changes: in `plugin\engine\ambika_filters.h` (line 273 of the patched file), the default of `FourPmEnvDouble("AMBIKA_4PM_EXACT", ...)` goes from 0.0 to 1.0. Keeping the old model behind the switch is then trivial: `AMBIKA_4PM_EXACT=0` restores it, because both kernel instances stay compiled and the scalar path keeps both branches. The test edits above need nothing more.

### 14h. Files
- Patch: `D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\filter-4pm-exact3.patch` (cumulative, sections 11-14, 898 lines, sha256 a091add96dc34e9e5a02a781f575ed0e56f45d6e62e78d3424fb169bed38918b), against the current `D:\000 software projects\eureka-vst\plugin\`. It touches `engine\ambika_filters.h`, `engine\ambika_filters_avx2.cc` (CRLF), `tests\engine_test.cc` (LF, as the live file) and `tests\note_level_test.cc` (CRLF). `git apply --check` passes from `D:\000 software projects\eureka-vst\`. Applying it to copies of the live files gives byte-identical results for three files; `engine_test.cc` comes out CRLF under git's `core.autocrlf=true` with identical content. The patched files are also in `patched-files\plugin\` for direct copying. The previous engine-only patch is kept as `filter-4pm-exact3-20261205-engine-only.patch`.
- Build: `D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\build\Release\`; baseline for CPU: `build-base\Release\ambika_filter_bench.exe`.
- Tests: final `ctest-r3-exact-off.log`, `ctest-r3-exact-on.log`, `tests_r3_status.txt`; before the test edits `ctest-exact-off.log`, `ctest-exact-on.log`, `ctest-exact-on-r2.log`, `ctest-exact-on-s13.log` (switch on with `VCA=0 VOS=0 ASYM=1.537`), `tests_status.txt`; batch bit-identity: `logs\batch-off.log`, `logs\batch-on.log`.
- Analysis: `an14\render14.py`, `an14\quick14.py` (5 s check of the main numbers), `an14\s14-final.txt`, scan outputs `an14\s14-cand.txt`; onset renders `renders\onset\`.
- Listening set: `D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\listen\`, same files and gains as exact2 (model 2.7994, hardware 0.6462; `README.txt` lists every level). `_candidate` is exact3 with its defaults; compare with exact2's `_candidate` (section 13 law with trim) for the H2 change.
- Unit logs for the edited engine test: `logs\engine-exact1-edit12.log`, `logs\engine-exact0-edit12.log`.
- Overrides (environment): `AMBIKA_4PM_EXACT_VCA` (0 = shipping cutoff map), `_VCA_DT` (K, default 2.29), `_VCA_DB` (dB, default -1.336), `_VOS` (mV, default -0.35), `_ASYM` (default 1.30), `_MNEG` (negative-side exponent, default = `_M`), plus section 13's `_I1`, `_M`, `_DV`, `_INFIT`, `_KSCALE`, `_TB`, `_CJ`, `_OSC`.

### 14i. New VOL take 1 (LP4 Liquid, resonance 63, cutoff 100-80-60-40, received 2026-12-06)
File: `D:\000 software projects\eureka-vst\work\4pm-vol-hardware-20261206\raw\4pm_lp4_liquid_take1_reso63_cutoff_100-80-60-40.wav` (16-bit, 44.1 kHz, 17.3 s; a different recording from the earlier take 1). Scripts `an14\newtake1.py` (hardware) and `an14\newtake1_model.py` (model renders in `renders\newtake1\`). The played note is not stated; the model was rendered at note 64 as in take 2.

| Cutoff | Hardware pitch | RMS | H2 / H3 dBc | exact3 pitch (note 64) | Hardware minus model |
|---:|---:|---:|---|---:|---:|
| 100 | 3846.7 Hz | -9.7 dB | -53.6 / -54 | 3538.1 Hz | +144.8 cents |
| 80 | 1236.3 Hz | -11.6 dB | -52.5 / -57.0 | 1131.3 Hz | +153.7 cents |
| 60 | 396.7 Hz | -14.1 dB | -53.5 / -56.3 | 361.0 Hz | +163.1 cents |
| 40 | 127.0 Hz | -17.9 dB | -58.2 / -57.4 | 115.1 Hz | +170.9 cents |

- **Pitch:** at the same setting as take 2 (cutoff 80, resonance 63) the new take sits +154.6 cents above take 2. The earlier take 1 was the other way (model +129 cents above hardware, at note 76). Key tracking is about 98.8 cents per note, so +155 cents is not a whole number of semitones and cannot be a different note alone. The slope is about 0.22 cents/byte shallower than the model (about 0.6 cents/byte shallower than nominal), which under the temperature reading is dT of about +3.6 K.
- **Level relative to cutoff 80:** hardware +1.9 / -2.5 / -6.3 dB at cutoff 100/60/40; model +2.0 / -2.25 / -4.7 dB; earlier take 1 +1.49 / -2.08 / -4.93 dB. Matches within 0.25 dB at 100 and 60; at 40 the new take falls 1.6 dB further than the model and 1.4 dB further than the earlier take 1.
- **H2/H3:** hardware H2 -52.5 to -58.2 dBc and H3 -54 to -57.4 dBc, in the same range as the earlier take 1 (14b). Model harmonics were not measured at this take's pitch, so the take 1 H3 question (14b) stays open.
- **Conclusion:** it does not settle the 129-cent take 1 offset. It adds a third session value (about +155 cents against take 2 if played at note 64), so the absolute cutoff of this card appears to move by roughly 1.5 semitones between sessions; a single anchored offset (`_VCA_DB`) is the most the data supports. Nothing was refitted. Knowing the played note and the room/warm-up time would make this recording usable as a second anchor.

## 15. Refit to VOL's second LP4 Liquid session (2026-12-06, cloud)
Recordings: VOL's five takes received 2026-12-06 (kept off the repository; the repository is public and the recordings are VOL's). All analysis was done in a cloud container; nothing ran on the user's machine.

### 15a. The five takes are one session, not the first one
| Take | Content | Result |
|---|---|---|
| 1 | resonance 63, cutoff 100/80/60/40 | 3846.7 / 1236.3 / 396.66 / 126.97 Hz, RMS -9.74 / -11.60 / -14.09 / -17.92 dBFS |
| 2 | cutoff 80, resonance 63 stepped down by 4 | plateaus 63/59/55/51 at 1235.9 / 1218.6 / 1203.6 / 1185.6 Hz, level re 63: 0 / -0.59 / -1.41 / -3.61 dB, pitch re 63: 0 / -24.4 / -46.0 / -72.1 cents |
| 3 | open saw, note 64 (329.63 Hz), velocity 127 | RMS -14.15 dBFS (first session -14.05) |
| 4 | resonance 63, cutoff swept 100 to 40 and back, 10 s each | every cutoff code is a separate plateau: 61 codes down, 61 up, same values both ways within 0.05 % and 0.05 dB |
| 5 | cutoff 80, resonance swept 0 to 63 in 10 s | whistle appears at resonance 50 (its pitch matches take 2's resonance-50 step), full level at 63 |

Takes 1, 2, 4 and 5 agree on 1236 Hz at cutoff 80 / resonance 63, so they share one card state. The first session's take 2 had 1130.8 Hz at the same setting: this session is +154.6 cents higher (the "new take 1" figure of 14i), with the same pitch-versus-resonance shape.

**Take 2 caveat.** After resonance 51 the knob runs down in single steps about 0.17 s apart (50, 49, 48, then 47 for about 40 ms) and the whistle collapses within about 0.15 s, so there is no held resonance-47 plateau. The pitch steps there (-9.5 / -4.0 / -4.0 / -6 cents) follow the firmware code steps 73/71/70/69/67 (2:1:1:2), a direct confirmation of the 92/256 scaling. This is probably the take 2 that VOL said had the end of the steps off; a corrected take with a held 47 (and 46) would pin the onset.

### 15b. What changed
Defaults in `plugin/engine/ambika_filters.h` (exact mode, Liquid/Wobbly):
| Value | Was (first session) | Now | Fitted to |
|---|---:|---:|---|
| `_VCA_DT` (K) | 2.29 | 3.21 | take 4 pitch slope |
| `_VCA_DB` (dB) | -1.336 | -0.623 | take 4 absolute pitch |
| `_I1` (A) | 5.4e-6 | 2.31e-6 | take 2 levels, take 4 levels |
| `_M` | 4.465 | 3.47 | same |
| `_KSCALE` | 0.960 | 0.9533 | same |
ASYM, VOS, INFIT, TB and the rest are unchanged. Leakage per diode at 1 V is now 2.3 uA (was 5.4 uA): further inside the 1N5221B 100 uA limit. A warmer die (dT 3.2 K against 2.3 K) and a shallower soft-leakage exponent are the physical reading: the card ran warmer in this session. The loop-gain change (-0.7 %) is inside the tolerance band of section 14c.
Joint fit: Nelder-Mead over M, I1, KSCALE on take 2 (63-51), six take 4 codes and the whistle-to-saw ratio, then DT/DB on all 61 take 4 codes.

### 15c. Errors against this session (model minus hardware, note 64)
| Item | Before (first-session defaults) | After |
|---|---|---|
| Absolute pitch, take 4, 61 codes 40-100 | -144 to -169 cents (hardware higher), slope 0.42 cents/code | worst 0.6 cents |
| Absolute pitch, take 1 at 100/80/60/40 | -144 / -154 / -162 / -169 cents | -0.2 / -0.3 / -0.8 / -1.4 cents |
| Level vs cutoff 80, at 100/90/70/60/50/40 | -0.14 / -0.06 / -0.04 / -0.23 / -0.70 / -1.62 dB (hw-model) | -0.16 / -0.17 / +0.23 / +0.31 / +0.14 / -0.48 dB (rms 0.21 over 61 codes) |
| Level vs resonance 63, at 59/55/51 | +0.09 / +0.28 / +1.08 dB | -0.08 / -0.12 / +0.21 dB |
| Pitch vs resonance 63, at 59/55/51 | +1.2 / +1.7 / +0.7 cents | +1.5 / +2.5 / +2.3 cents |
| Whistle-to-saw (hardware +2.56 dB) | -0.92 dB | -0.55 dB |
| Take 5 onset, rising sweep (time of -10 dB / -3 dB re final level; hardware 11.78 / 12.36 s) | 11.78 / 12.12 s | 11.82 / 12.30 s |
| H2 / H3 at resonance 63, cutoff 80 (hardware -52.6 / -57.1 dBc) | -53.5 / -56.7 | -53.1 / -59.4 |
| H2 / H3 at resonance 51 (hardware -66.6 / -62.8) | -61.0 / -64.2 | -61.4 / -64.6 |
| H2 / H3 at cutoff 40 (hardware -58.1 / -57.3) | -54.5 / -51.2 | -54.1 / -52.1 |
Take 5 timing assumes the sweep ran from 4.1 s to 14.1 s (the hardware reaches the resonance-63 pitch at 14.1 s); the -10 to -3 dB interval (hardware 0.58 s, now 0.48 s, was 0.34 s) does not depend on that alignment.
Resonance 47 now holds a weak whistle about 18 dB below resonance 63 (first session hardware: 10 dB); 46 stays silent. Steps 50/49/48 of take 2 are too short to be steady and were only checked by eye: the model is 1.5-5 dB louder there, the direction expected for a still-decaying hardware level.

### 15d. Remaining gaps
- H2 falls faster with resonance on the hardware (14 dB from 63 to 51) than in the model (8 dB). VOS, ASYM and MNEG scans (`ASYM` 0.9-1.7, `VOS` -0.5 to +0.3 mV, `MNEG` 3.9-4.3) trade one point against another without fixing the slope; left at the section 14 values. All of it is 55 dB or more below the fundamental.
- H3 at cutoff 40 stays about 5 dB strong (same as section 14b).
- Session-to-session drift is real: +155 cents and about 0.7 dB at resonance 51 between VOL's two sessions on the same card. The model now follows the newer, fuller session; the first session sits inside what one card does between warm-ups.

### 15e. Tests
- Engine suite (8 tests, Linux, Release): all pass. `AMBIKA_4PM_EXACT=0` (old model) also passes engine and note-level tests.
- One limit moved: `engine_test.cc`, onset check, exact mode only: the oscillation above onset (byte 188) must exceed 0.03 V instead of 0.1 V. It measures 0.078 V at 374.0 Hz (expected 373.2 Hz); below onset (byte 184) is 3.1e-6 V. The weaker whistle near onset is the hardware behaviour this refit adds.
- `tests/filter_render.cc` gains `resonance_to` and `sweep_start` for sweeps like take 5.

### 15f. Recordings that would help next
- A held resonance 47 and 46 at cutoff 80 (corrected take 2): pins the onset and the loop gain, now the least certain value.
- The same take 1 / take 4 after 30 minutes of warm-up: shows whether the 155-cent drift is temperature (the slope moves with it) or a trimmer/knob offset.

## 16. Second pass: harmonics, near-onset fade, linear leak across C22 (2026-12-06, cloud)
Goal: match VOL's second session as closely as the model allows, including H2/H3 and the whistle's fade near onset.

### 16a. New targets
- Take 4 harmonics per cutoff code (61 plateaus): hardware H2 -52.5 to -58.2 dBc and H3 -54.8 to -57.6 dBc, nearly flat with cutoff. Section 15 had both falling too fast at high cutoff and rising too fast at low cutoff (H3 +5.2 dB at cutoff 40, H2 -2.6 dB at 95).
- Take 2 steps 50/49/48: each held about 0.15 s, but flat within 0.03 dB, so close to steady: -5.37 / -6.93 / -10.0 dB under resonance 63. Then 47 appears for about 40 ms and decays: below the edge.
- Take 3 open saw, H1-H12: model within 0.25 dB at every harmonic before and after (no change needed).

### 16b. Mechanism added
`AMBIKA_4PM_EXACT_GLEAK` (nS, default 25.4): a linear conductance in parallel with C22, folded into the same implicit-step table as the Zener pair (no CPU cost; AVX2 and scalar share the table). Its loss grows as 1/f, so at low cutoff the loop has less excess gain: lower level and less distortion, which is what the hardware shows. Without it the best 6-parameter refit (`opt4.py`) is 3x worse (cost 12.2 against 4.1). Physically about 39 Mohm: board/flux leakage or 4053 off-channel paths; the value is fitted, not measured.
**Prediction, not yet checked:** at note 64, resonance 63, the whistle stops below cutoff about 25-30 (cutoff 30 still whistles at -37 dBFS, cutoff 20 is silent). The first model whistled to the bottom. A resonance-63 take at cutoff 40 down to 10 settles it; `AMBIKA_4PM_EXACT_GLEAK=0` restores the old behaviour.

### 16c. Values (all exact-mode defaults)
| | Section 15 | Now |
|---|---:|---:|
| `_M` / `_I1` | 3.47 / 2.31 uA | 4.52 / 6.16 uA (12.3 uA total at 1 V, inside the 100 uA limit) |
| `_TB` | 11.5 V | 10.58 V |
| `_ASYM` / `_VOS` | 1.30 / -0.35 mV | 1.50 / +0.033 mV |
| `_KSCALE` | 0.9533 | 0.9451 |
| `_GLEAK` | none | 25.4 nS |
| `_INFIT` | 0.931 | 0.792 (input residual; sets whistle-to-saw) |
| `_VCA_DT` / `_VCA_DB` | 3.21 K / -0.623 dB | 3.36 K / -0.638 dB |

### 16d. Before / after (model minus hardware; level accuracy = 10^(-|dB|/20))
| Measure | First-session defaults | Section 15 | Now |
|---|---|---|---|
| Pitch vs cutoff, 61 codes, worst | 169 cents | 0.6 cents | 2.5 cents |
| Level vs cutoff, 61 codes, worst (rms) | 1.62 dB = 83.0 % (0.53) | 0.48 dB = 94.6 % (0.21) | 0.17 dB = 98.0 % (0.09) |
| Level vs resonance 59-48, worst | 5.05 dB = 55.9 % | 3.30 dB = 68.4 % | 0.49 dB = 94.5 % |
| Level vs resonance 59-51 only, worst | 1.09 dB = 88.2 % | 0.21 dB = 97.6 % | 0.34 dB = 96.2 % |
| Pitch vs resonance, worst | 2.3 cents | 2.5 cents | 1.5 cents |
| Whistle-to-saw | -1.08 dB | -0.54 dB | 0.00 dB |
| H2, worst over cutoff and resonance | 5.6 dB | 5.1 dB | 0.7 dB |
| H3, worst | 6.2 dB | 5.2 dB | 3.3 dB |
| Edge (48 whistles, 47 does not) | 46/47 | 46/47 | 47/48, as take 2 |
Take 5 rising sweep (alignment assumed, ±0.2 s): hardware -30 / -10 / -3 dB at 11.72 / 11.78 / 12.36 s; now 11.98 / 12.02 / 12.28 s (section 15: 11.78 / 11.82 / 12.30). The edge moved up one step to match take 2, so the whistle now appears about 1.5 steps later in the rising sweep than the hardware; the hardware's build-up from noise is faster than the model's.

### 16e. What limits further gains
- H3 at resonance 55/51 (-3.2 dB) and cutoff 90 (-3.3 dB): no parameter in the model moves H3 there without breaking level or H2. It probably needs a second nonlinearity (cell OTA or output VCA shape), which no current take isolates.
- Pitch curvature of about 2.5 cents at the ends of the cutoff range comes from the leak's phase shift; below hearing threshold, but it is the price of the level fit.
- Take 2 steps 50-48 last only 0.15 s, and take 5's start time is estimated. Held steps (16f) would tighten the edge and the build-up rate.
- One card, one session. The first session differed by 155 cents and about 1 dB near onset, so anything finer than that is the card's own drift.

### 16f. Tests
Engine suite 8/8 pass (exact on); old model (`AMBIKA_4PM_EXACT=0`) passes. Onset check in exact mode now probes cutoff byte 160 (cutoff 80, as take 2) with the bracket bytes 188/192 (47 silent, 48 whistles), and reads the fundamental at the measured whistle pitch (the leak pulls it about 5 Hz from the cell frequency, which cancelled the fixed-frequency correlation).
