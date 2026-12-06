# Ambika 4P and Shruthi 4PM hardware parity — 2026-12-03

## Status and scope

This pass replaced the shared “4P plus extras” electrical assumption with separate Ambika 4P and Shruthi 4-Pole Mission parameter paths. The optional 4PM path now accounts for its distinct resonance network, input and feedforward levels, local rails and limiter, mode mixer, first-cell capacitor switch, cutoff self-modulation and VCA/output path. This remains a reduced-order nonlinear DSP reconstruction, not a transistor-level SPICE model or proof of parity with an assembled board.

The checkout was already substantially modified by concurrent work on branch `ambika-parity`. Changes here were confined to the filter model, its tests/render and benchmark utilities, and this report. No concurrent work was reverted, stashed, committed or installed. No hardware capture was made.

Evidence labels: **PRIMARY_SPEC** is the published schematic or design document; **SOURCE_CODE** is the project or upstream implementation; **MEASURED_SOFTWARE** is a controlled render/test result; **MEASURED_HARDWARE** is an actual board recording/measurement. Derived component ratios are identified as such. A schematic describes intended design, not the tolerances or modifications of the recorded unit.

## Independent circuit reconstruction

| Circuit | Schematic-supported path | Implemented distinctions |
|---|---|---|
| Ambika 4P | Four V2164/TL072 integrator cells, nominal 33 kΩ / 220 pF feedback time constants, 470 Ω / 560 pF input shunts, 3.6 V back-to-back Zeners on stage 1, and LP4-only output. The input is AC coupled by 4.7 µF into 33 kΩ. The LM13700 resonance OTA receives LP4 feedback through 10 kΩ / 470 Ω and an OSC feedforward branch through 220 nF and 22 kΩ / 220 Ω. The LM13700 also supplies the VCA. **PRIMARY_SPEC**, values read from `Ambika-4P-v01.pdf`. | Kept on its legacy LP4-only path when 4PM modes are disabled: Ambika feedforward, first-stage limiter, rails, level calibration and AVX2 eligibility remain separate from 4PM. |
| Shruthi 4PM | The Mission pole-mixing board adds a 4051-selected resistor summer, mode/flavour switching, ±5 V local supply and its own resonance and signal paths. The mode network sums LP taps with resistor weights; its feedback divider is 10 kΩ / 1 kΩ. Resonance feedforward is taken after the input mixer, through 220 nF and 100 kΩ / 1 kΩ. First-stage switching changes the integrating capacitance from 220 pF to 10 pF for the affected high-pass paths; the cell remains connected and runs about 22× faster. The cutoff modulation path uses LP1 and a 47 kΩ / 10 kΩ summing ratio with a 100 nF feedback capacitor. **PRIMARY_SPEC** plus resistor/capacitor derivation from `Shruthi-Analog-PoleMixing-v02.pdf` and `pole_mixing.pdf`. | Dedicated mission constants and mode resistors; 2.4 V Zener plus a diode-drop limiter (about 3.1 V), silicon-diode soft flavours (about 0.65 V), ±3.5 V modeled TL072 swing, first-cell 10 pF dynamics instead of a disconnected-stage approximation, and a 159 Hz LP1-to-cutoff state for wobbly/whacky. The LM13700 output path uses its mission VCA scaling and output coupling. Electrical junction and op-amp limits remain approximations. |
| Eureka Ripples original DSP | Historical upstream implementation at Git revision `6329a29`, `plugin/engine/ripples/ripples_core.h`; 33 kΩ / 220 pF cells, its own feedback/feedforward ratios and rails/clamps, and a `LinearResponse` formula. **SOURCE_CODE**. | Used as a separate analytical baseline. The Ambika 4P shares much of the four-cell shape; the 4PM is not represented by Ripples' parameter set or nonlinear feedback path. |

The 4PM transfer table uses resistor ratios from the board network (including LP4/LP3 = 22 kΩ / (22 kΩ + 46 kΩ), LP2/LP1 = 22 kΩ / (22 kΩ + 60 kΩ), and the corresponding mode-specific tap weights). The integer coefficients in the paper are normalized responses, not the board's absolute output gain. The mode/flavour switch no longer reuses the Ambika feedforward, feedback divider, Zener or output mixer.

### Component-derived control and level behavior

- The mission cutoff anchor is 12 Hz with the firmware's one-octave-per-24-control-step law: `12 * 2^(PWM/24)`. The model uses the schematic's cutoff CV summing scale and the published 12 Hz–19.5 kHz range as cross-checks. Unit trimmer setting and part tolerance can move the absolute anchor.
- The 4PM feedforward divider is 1 kΩ / (100 kΩ + 1 kΩ) = 0.00990 at the branch; the resonance input divider is 1 kΩ / 11 kΩ = 0.09091. The modeled ratios differ from Ambika 4P. The resistor/OTA relation gives an approximate mission loop gain of `16 * resonance`; this is a nominal model relation, not an assembled-unit measurement.
- The input coupling corner is approximately 3.39 Hz for 4PM versus 1.03 Hz for Ambika 4P. The Mission feedforward RC is approximately 7.16 Hz. The feedback-capacitance shelf and loading networks are included only to the degree represented by the schematic-derived reduced model.
- SFM low-pass is modeled at approximately 159 Hz. From the 47 kΩ input and 10 kΩ feedback ratio, its small-signal cutoff movement is about 1.07 octaves per volt. The actual nonlinear range depends on signal level and switching; this conversion is a component-derived estimate.
- The 4PM local +5/−5 V supply and TL072 headroom are reflected as approximate ±3.5 V internal/output limits. Zener knee plus one forward junction is estimated from nominal parts. Temperature, diode current, loading, TL072 slew/headroom and actual board supply are not measured.
- The LM13700 VCA/output path is separated from Ambika's; nominal VCA scaling, gain and output coupling are represented. The existing empirical level-match table remains on the Ambika 4P/SMR4 paths. 4PM no longer receives the old table: it added up to roughly 19 dB to some flavors, caused peaks above full scale in the rebuilt circuit, and has no matched hardware level dataset. This is a software level aid decision, not a claim about physical relative loudness.

## Controlled DSP validation

### Pole-mixing responses

`ambika_engine_test` compares all 15 modes × 4 flavours × 3 frequencies (0.5×, 1× and 2× cutoff), 180 cases total, with the published pole-mixing responses and the schematic-derived resistor weights. It models the switched 10 pF first cell in paths that select it. The largest magnitude error was 0.13% across this tested grid. This validates the static small-signal response against the published design; it does not validate every nonlinear transition or the as-built card.

The cutoff exponential interpolator used by the SFM path is tested against `exp2` with a maximum relative error below 0.1%. Every mission mode/flavour also goes through finite/bounded signal regression. The note-level spread gate excludes the self-modulating wobbly flavour because its output level depends on the patch waveform and resulting cutoff movement; its finite-output and peak gates remain active, and static pole response remains covered above.

### Aliasing, solver rate and CPU

The 4PM path targets a 627.2 kHz nonlinear core and forces at least two RK2 substeps per core sample, for about a 1.254 MHz state-update rate. Its switched 10 pF first cell uses the exact exponential state update over each substep; the remaining coupled stages use the two-stage RK2 solver. This produced a 0.13% worst transfer-magnitude error in the grid above. Ambika's existing 4P path and AVX2 batch path keep their prior integration configuration. In the selected 4PM alias stress set, the worst folded line was −80.4 dB for liquid LP4 at 2× and was absent at 4×; the other three stress cases showed no folded line at 2× or 4× relative to the 16× reference. This is a bounded test set, not an exhaustive alias guarantee.

The six-voice 2× software timing benchmark (5 runs × 400 blocks × 128 samples) measured Ambika 4P at 38.88 ms, 4PM liquid LP4 at 419.12 ms (10.78×), and 4PM whacky phaser at 576.95 ms (14.84×), for 1.306 seconds of audio per case. These are local wall-clock measurements, not cross-machine performance claims. The Mission path is scalar while the existing plain Ambika path remains AVX2. Further optimization must keep 4PM output equivalence and avoid colliding with the concurrent CPU optimization work.

### Eureka Ripples comparison

The first analytical comparison used loop gain 4.0157 (4PM resonance byte 64, historical Ripples control about 0.780). At cutoff, the four-stage LP4 denominator `1 + L*cell^4` reaches its oscillation boundary near loop gain 4. A response formula at or above this boundary is not a valid steady small-signal audio level anchor. A direct impulse-ringdown scan confirmed sustained oscillation in both models near that setting. The earlier loop-4 analytical comparison has therefore been superseded for audio parity.

The source-response regression now uses the stable matched setting: 4PM resonance byte 32 (loop gain 2.00784) and Ripples control 0.390. After matching LP4 magnitude at 384 Hz, the source-formula shape delta is at most 0.01 dB over 0.25×–4× cutoff. The engine test now enforces a 0.05 dB bound and verifies that the match stays below the loop's oscillation threshold.

A direct time-domain render was then built from the historical Ripples sources at Git revision `6329a29` (`ripples_core.h` blob `4bff0df3c1e1c57669e731a7c1596aa533930336`, AA filter blob `9340f1fd0b19fc59d1f47eb1689bdffa1dc2f8d7`, SOS blob `8f378bd99357cdceb2cf1b923f5d8c88507c8d4f`). The isolated MSVC harness in `work/shambika-parity-20261203/ripples-audio/` changes only Clang's 4-lane vector spelling to a standard C++ operator shim; filter equations and coefficients come from those historical files. Both cores received the same 48 kHz, 384 Hz sine in volts. At 5 mV peak, the historical core produced 0.0036763 V fundamental versus 0.0036739 V predicted by its `LinearResponse` formula (0.0056 dB difference). This checks the historical renderer at the stable match point.

Each 4PM flavour's output was level matched to Ripples at the 5 mV, 384 Hz reference, then both were driven with the same 500 mV peak sine at cutoff. The level-match gain is applied externally to the 4PM output, after its circuit model. These figures describe the two software models under one controlled probe; they are not hardware measurements or a target for tuning the distinct Mission circuit.

“Harmonic THD” sums harmonics 2–12. “Other residual” is the output RMS remaining after removing the fitted 384 Hz fundamental, divided by that fundamental's RMS; it includes harmonics beyond 12, sidebands, broadband energy and noise, so it is not a standardized THD figure.

| 4PM LP4 flavour | 4PM output gain for 5 mV match | 500 mV fundamental vs Ripples | 4PM harmonic THD, 2–12 | 4PM other residual | Ripples harmonic THD, 2–12 | Ripples other residual |
|---|---:|---:|---:|---:|---:|---:|
| Liquid | −27.560 dB | −6.390 dB | 19.064% | 19.087% | 0.020% | 0.144% |
| MS | −27.560 dB | −10.606 dB | 1.053% | 1.053% | 0.020% | 0.144% |
| Wobbly | −27.567 dB | −7.676 dB | 21.154% | 21.184% | 0.020% | 0.144% |
| Whacky | −27.567 dB | −10.923 dB | 11.880% | 11.881% | 0.020% | 0.144% |
An impulse-tail probe at 384 Hz cutoff checked the nonlinear self-oscillation transition. At 4PM byte 63 (loop 3.953), the 1.20–1.50 s tail RMS was 47 µV; at byte 65 (loop 4.078) it was 0.984 V and the zero-crossing estimate was within 2 Hz of cutoff. Historical Ripples at the loop-matched controls 0.768 and 0.792 decayed to 23 nV and sustained 0.736 V, respectively. Thus both models place onset between the tested controls 63 and 65, although their limit-cycle amplitudes differ. The production regression checks the 4PM quiet/sustained bracket and pitch. This is model stability evidence; a fixed-control hardware ringdown is still needed for circuit parity.

Audition files (2 s, mono 48 kHz float WAV) and raw float renders are in `work/shambika-parity-20261203/ripples-audio/`. The `*-500mV.wav` set uses the shared sine input and per-flavour low-level match; files are diagnostic listening references, not hardware captures.

## Hardware recordings and limits

The Audiofanzine 2019 hardware clip is titled “Shruthi-1 4-Pole Mission resonant band-rejection” (voicetrack, 59.53 seconds, 44.1 kHz stereo, 320 kbps; manifest SHA-256 `F316AD9D6F6938408E3FA5D7D8A2A3E71F835C411198FD8BDAD3968A5200AAF9`). We compared its 59.53-second mono downmix with one controlled Mission liquid Notch render (C4 saw, cutoff byte 96, resonance 48, 2 seconds, 44.1 kHz) using the same `slopes.js` one-third-octave method. The hardware clip produced 4,975 active frames, median peak band 157 Hz, median fall −8.50 dB/octave over 2,611 qualifying falls, and median prominence 15.58 dB over 889 qualifying peaks. The controlled render produced 180 active frames, median peak band 4,000 Hz, no qualifying fall fit and median prominence 25.17 dB. These figures differ, but the clip does not publish the played input, note sequence, cutoff/resonance trajectories or gain staging; this is a descriptive comparison, not a transfer-response comparison or model fit. No component values were tuned from it.

The previous Ambika 4P musical-spectrum study compared the official hardware MP3 with controlled model renders (hardware fall −19.30 dB/octave and prominence 5.35 dB; current model −19.27 and 7.91; one sampled candidate 5.66 dB prominence). Those moving musical-output statistics are not transfer functions and were not used to tune these circuit constants. Synchronous Rmmedia P4/SMR4 recordings provide another output-feature comparison, but do not establish identical electrical card inputs.

The controlled renderer's `4pm=1` selector was exercised with Ambika LP4 and Mission LP4 at the same oscillator/control settings. Both 0.25-second renders contained 12,000 finite samples; peaks were 0.15 and 0.29 full scale respectively, and their hashes differed. The engine response suite and note-level sweep exercise all 15 modes and four flavours. These are reproducible DSP probes, not replacements for calibrated recordings. The official board input boundary is an internal OSC net; its safe probe/load limits are not established. There is no board-level recording of identical voltage samples through both software models, no measurement of actual output volts or VCA calibration, and no confirmed unit revision/tolerances.

## Verification status

Windows x64 Release targets built: `ambika_engine_test`, `ambika_filter_bench`, `ambika_filter_render`, `ambika_note_level_test`, `ambika_analog_batch_test`, and `ambika_src_accuracy_test`. The final captured filter-focused CTest run passed **5/5** in 103.10 s: engine response/stability (16.47 s), source accuracy (0.57 s), analog batch (5.25 s), alias fold (3.81 s), and note level (76.94 s). It includes the stable Ripples shape assertion and the 4PM self-oscillation onset/pitch regression. Full output is retained at `work/shambika-parity-20261203/ctest-final.log`.

The note-level test keeps the existing empirical level table on Ambika 4P and does not impose a static pitch-spread target on SFM-modulated “wobbly” outputs. All configurations remain covered by finite and peak bounds; response and alias behavior have separate controlled checks. The current-source renderer and historical-source Ripples comparison harness both built and ran. The filter comparison WAVs are generated diagnostics; they are not captured hardware audio.

The working tree remains uncommitted and retains the unrelated concurrent dirty files. No plugin installation or hardware parity acceptance was performed. A calibrated fixed-control hardware input/output capture remains necessary to establish absolute level, nonlinear limiter shape, CV scale and unit/tolerance effects.
## Primary references

- Mutable Instruments, [Ambika voice cards](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/) and [Shruthi 4PM](https://pichenettes.github.io/mutable-instruments-diy-archive/shruthi/4pm).
- Mutable Instruments, [Pole Mixing document](https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/pole_mixing.pdf), source copy `docs/filters/refs/pdf/pole_mixing.pdf`.
- Local schematic revisions: `docs/filters/refs/pdf/Ambika-4P-v01.pdf`, `Shruthi-Analog-PoleMixing-v02.pdf`, and `docs/filters/refs/png/crops/` component-readable renders.
- TI, [LM13700 datasheet](https://www.ti.com/lit/ds/symlink/lm13700.pdf) and [TL07xx/TL072 datasheet](https://www.ti.com/lit/ds/symlink/tl072.pdf). The ±3.5 V swing used for the Mission TL072 path is a typical-output-headroom inference from the ±5 V rails, not a measured board limit.
- Original Ripples model in history: `git show 6329a29:plugin/engine/ripples/ripples_core.h`.
- Existing hardware study and capture limits: `docs/filters/refs/mutable-filter-audio-20261202/analysis/HARDWARE_PARITY_STUDY_20261202.md` and `HARDWARE_CAPTURE_PROTOCOL_20261202.md`.


Superseding 4PM electrical correction: see SHAMBIKA_4PM_NETLIST_CORRECTION_20261203.md; earlier 4PM absolute drive/level results used the external-input resistor rather than the internal OSC resistor.
