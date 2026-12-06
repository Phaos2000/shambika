# Shambika general audit before release (2026-11-29)

Status: done, except where marked open. Fixes are in commits 5c1e464 (presets and state), c84919a (hardware panel), b6126e1 (filter core rate) and the analog-path commit described under M31.

## M22: LFO tempo sync (user report)

- Part LFOs 1-3 do have tempo sync. RATE values 0-14 are synced divisions with names, from "1/1" to "1/96", and the rest are 0-127. They follow the host tempo (`D:\000 software projects\eureka-vst\plugin\source\PluginProcessor.cpp:426-439`) and the transport.
- The voice LFO is free-running only. That matches the hardware, where the patch voice LFO rate is 0-127.
- Labelling: the "SYNC" knob was the retrigger mode, not tempo sync. **Fixed (c84919a):** it is now labelled TRIG on both themes.
- Gap: the standalone app always runs at 120 BPM (see engine finding E1).

## M21: high-pass aliasing (user report)

Measured with `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\1345542a-fdf8-44ea-976e-a74d273b8ba9\scratchpad\m21\m21.cc`. It drives the SVF card alone through the 8-bit DAC and hold, and compares 2x and 4x against a 16x reference, which stands in for the analog card. Levels are relative to full scale.

| Case | 16x (reference) | 2x (shipped) | 4x |
|---|---|---|---|
| HP, res 255, cutoff 255, silence | Self-oscillation at 19.99 kHz, -6 dB. Nothing else above -93 dB. | Self-oscillation at 19.90 kHz, -8 dB, plus a ladder of folded lines at 18.7 kHz (-23 dB), 17.5 kHz (-37), 16.3 kHz (-45), 15.1 kHz (-51) and on down to 11.6 kHz (-63). | Self-oscillation, plus one folded line at 16.5 kHz (-37 dB) and lower ones from -59 dB. |
| HP, res 0, cutoff 255, saw 110 Hz | -46 dB of oscillator alias content | the same | the same |
| HP, res 200, cutoff 255, saw | ringing near 20 kHz | an extra line at 18.4 kHz (-34 dB) | clean |
| HP, res 255, cutoff 230 (whistle at 9.7 kHz) | clean | clean; the whistle is about 100 Hz sharp | clean |

Cause: at full resonance the damping is negative, so the filter whistles just under 20 kHz. On the real card that whistle is analog and mostly inaudible. In the model, the Zener clamp on s1 and the hard clip on s2 square the whistle off, which gives strong odd harmonics at 60, 100 and 140 kHz. At 2x (78.4 kHz) these fold back into the audible band as a descending ladder spaced about 1.19 kHz apart, the loudest at 18.7 kHz and -15 dB below the whistle. That is the aliasing the user hears, and the hardware does not do it. The oscillators' own aliasing that the open high-pass lets through is the same at every rate and matches the firmware, so it is hardware behaviour.

4x removes the top of the ladder, about 30 dB less folded energy, but leaves one line at -37 dB.

**Resolved by commit b6126e1.** The nonlinear cores now run at a fixed 313.6 kHz whatever the oversampling setting, followed by an 8th-order low-pass at 24 kHz. The folded ladder in the first case is now -52.5 dB on the SVF, -60.5 dB on the 4P and about -118 dB on the SMR4. The low-pass costs 0.2 dB at 20 kHz. The options considered were:
- **A.** Run the SVF clamp stage oversampled only when cutoff and resonance are both high.
- **B.** Soften the clamp so its harmonics fall faster. This changes the sound measured in FILTER_COMPARISON.md, so it needs the user's agreement.
- **C.** Use 4x for the SVF card only. This costs CPU (to be measured).
- **D.** Cap the SVF's internal cutoff at about 0.2 of the internal rate (15.7 kHz at 2x) when resonance is above 181. The whistle would sit lower, so this is also audible.

A test now fails if the folded lines come back.

## Engine against firmware (reviewer report, read from code, not yet re-verified)

| # | Finding | Kind | Plan |
|---|---|---|---|
| E1 | The standalone app has no tempo of its own: it is fixed at 120 BPM, and it ignores MIDI clock, start and stop. The hardware has an internal tempo of 40-240 BPM, a groove setting and a clock release setting. | Parity gap | **Not implemented; question for the user** (an internal BPM setting, following MIDI clock, or both). | (2026-12-06: groove and clock release now done, see D:\000 software projects\eureka-vst\plugin\source\PluginParameters.cpp lines 191-196)
| E2 | With a synced rate, the LFO keeps its old speed until a clock tick. The firmware does the same. With the host transport stopped, part LFOs freeze between notes. | Nit | List it. |
| E3 | Synced timing of two LFOs: the firmware resets the tick counter inside the loop, so a second synced LFO divides by 0. The port resets it once and treats 0 as 1. This change is not recorded in the decisions document. | Undeclared difference | **Recorded as a deliberate fix** (copying a division by zero is not useful). |
| E4 | Ragas (scale tables) and receiving NRPN are missing (decision Q19). | Parity gap | **Listed; question for the user** (now or later). |
| E5 | The idle-clock stop counts every allocated voice instead of only keys actually held. The release length is fixed at 96 ticks. | Nit | Listed. |
| E6 | Changing the sequencer mode releases held keys. The firmware keeps them. | Nit | Already known. List it. |

Found matching: the voice card code against `D:\000 software projects\eureka-vst\voicecard\voice.cc`, part setting defaults, the sequence length clamp, the arpeggiator divider, and the synced step on transport start.

## EXTRAS all off = hardware (reviewer report, from reading the code, not yet re-checked)

| # | Finding | Kind | Plan |
|---|---|---|---|
| X1 | The hardware-panel theme does not grey out or lock the controls of an addition that is switched off. You can still pick the YAM shapes, the pan destination, pan, gain, output, mode, unison, pole mix and flavour. The engine mutes them, so the sound is right but the panel is not. The pixel theme does this correctly (`D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp:501-527`). | UI parity gap | **Fixed (c84919a)**, with a snapshot test. |
| X2 | With YAM off, oscillator 1 set to yam_fmfb plays as "none" but still loses the sub-oscillator range transpose (`D:\000 software projects\eureka-vst\plugin\engine\voice_card.cc:382-383`). | Bug (minor) | **Fixed (5c1e464)**, with a test. |
| X3 | Switching VoiceRouting releases held notes, although it only changes the INIT ALL layout (`D:\000 software projects\eureka-vst\plugin\source\PluginProcessor.cpp:306-309`). | Nit | **Fixed (5c1e464).** |
| X4 | Loading a multi re-applies that multi's EXTRAS switches, silently. | Design note | List it for the user. |
| X5 | INIT ALL does not reset output gain, the per-voice outputs, or the pole mix and flavour. | Nit | **Narrowed and fixed (5c1e464):** INIT ALL now resets the output gain and each voice output. The filter card, 4P mode and flavour stay, because they stand for the installed hardware (an existing test expects this). Question for the user. |

Found correct: one gate per addition in the engine; with pan off the output is exactly centred; values that are switched off are clamped; the switches are saved in the plug-in state and old states are migrated; the defaults match the firmware's init_settings.

## State, presets and host parameters (reviewer report, from reading the code, not yet re-checked)

| # | Finding | Kind | Plan |
|---|---|---|---|
| S1 | Loading a .SEQ file does not set the part's polyphony mode. The firmware's sequence block includes byte 15 (polyphony mode), so on hardware a MONO .SEQ makes a POLY part MONO. The cause is that isSequenceField starts at PART_ARP_DIRECTION (`D:\000 software projects\eureka-vst\plugin\source\PresetManager.cpp:665-682`). | Parity gap | **Fixed (5c1e464)**, with a test. |
| S2 | Raga (part byte 4) is not imported and has no host parameter. | Parity gap | Same as E4. |
| S3 | Projects saved with state version 1-3 take the per-addition switches from the user's current default instead of all on, which is how those versions behaved (`D:\000 software projects\eureka-vst\plugin\source\PluginProcessor.cpp:556-571`). | Bug | **Fixed (5c1e464)**, with a test. |
| S4 | Oversampling (2x or 4x) is a per-user setting, not saved in the project. Renders and reported latency then differ between machines. | Nit | **Question for the user.** |
| S5 | writeState reads the preset name and path without a lock while the editor may write them. | Bug (low) | **Fixed (5c1e464).** |
| S6 | A preset load sets parameters one at a time, so one audio block can play half old and half new. | Nit | List it. |
| S7 | The VOICE ROUTING switch releases held notes for nothing. | Nit | **Fixed with X3.** |
| S8 | Old multis and old projects lay out the voices differently (a 1/2 split against all six voices on part 1). | Low | List it. |
| S9 | A multi import leaves parts that have no patch at their previous settings, and does not set the multi name. | Nit | **Fixed (5c1e464).** |
| S10 | Every parameter has version hint 1, including ones added later. This matters only for AU. | Nit | List it (Windows release only). |
| S11 | The bundle ID changed while the plug-in codes did not. On macOS an old copy can show up twice. | Nit | List it. |
| S12 | MIDI program change does nothing. The firmware loads programs. | Parity gap (low) | List it. |

Found correct: value round trips, repeated prepareToPlay calls, SysEx and RIFF parsing, key-range wrap, latency, denormals, bus layouts, defaults for missing parameters. The renamed host IDs break old automation lanes on purpose, and saved states are migrated.

## M51: checked against the schematic

Matches the schematic; nothing to change.

## M31: analog path, stage by stage

Each stage is checked against the schematic (`D:\000 software projects\eureka-vst\docs\filters\REFERENCES.md`, section 8). The model code is in `D:\000 software projects\eureka-vst\plugin\engine\analog.cc` and `D:\000 software projects\eureka-vst\plugin\engine\ambika_filters.h`.

| Stage | Schematic | Model | Verdict |
|---|---|---|---|
| Converter | MCP4822 at gain 2, 8-bit value × 16: 0-4.08 V, ±2.04 V after coupling | (sample - 128) × 2.04 V / 128, refreshed every `crush` samples | Matches |
| Converter hold | each value held for one 39.2 kHz period | held across the oversampled samples (a zero-order hold) | Matches |
| Control smoothing (cutoff, resonance, VCA) | RC values per card | `CardConstants` corners | Matches, within 0.12 % |
| Input coupling | 4.7 uF into 33k (SVF, 4P: 1.03 Hz); C21 4.7 uF into R26 10k (SMR4: 3.39 Hz) | was missing; an 8 Hz DC blocker sat at the very end | **Fixed:** modelled per card |
| Filter cores | integrator cells, 3.6 V Zener pair on the first integrator, rails | `ProcessSvf`, `Process4P`, `ProcessSmr4`, `ZenerClamp` | Matches (see FILTER_ACCURACY_AUDIT) |
| Loudness feedforward (4P, SMR4) | 220 nF from the converter into 22k + 220R / 10k + 220R | one-pole high-pass, 32.6 Hz / 70.8 Hz, fed before the input coupling | Matches |
| Coupling before the VCA | 4.7 uF into 33k (SVF, 4P: 1.03 Hz); 4.7 uF into 10k (SMR4: 3.39 Hz) | was missing | **Fixed:** modelled per card |
| VCA | V2164 (SVF, decibel-linear); LM13700 behind 33k/470R and 10k/220R (tanh input) | `vca_gain_`, `vca_scale_ × tanh` | Matches |
| Output amplifier | TL07x with 100 pF across 47k (SVF, 33.9 kHz), 33k (4P, 48.2 kHz), 18k (SMR4, 88.4 kHz) | was missing; the earlier accuracy audit wrongly put this pole above 100 kHz | **Fixed:** one-pole low-pass at the core rate; SVF -1.3 dB at 20 kHz |
| SVF output rail | op-amp swing | `HardClip` at 4.56 V (card units) | Matches |
| Mainboard mixing and output | not in the references | none | **Not checked** |

The 8 Hz DC blocker is removed. It cost 0.64 dB at 20 Hz, which the cards do not lose. After the coupling capacitors the model makes no DC, because the clamps and the tanh are symmetric. New engine tests cover DC blocking on each card and the SVF output pole.

**Explained (no fix needed):** the 0.9 dB the SVF seemed to lose at 20 kHz beyond the decimator is the converter hold, not the filter core. The filter holds its input over its core samples; in the engine that continues the DAC's 39.2 kHz hold, which the real card also has (about -4 dB at 20 kHz). The engine test feeds the filter at 78.4 kHz, so it sees a 78.4 kHz hold: sinc(20 / 78.4) = -0.95 dB. With the output pole (-1.30 dB) and the decimator (about -0.2 dB) that predicts -2.48 dB; the test measures -2.34 dB, so the core loses nothing (it is 0.14 dB better than the estimate, within the decimator figure). The test now checks the sum to 0.2 dB.

## M29b: non-linearities and how far to trust them

The hardware has no drive control. The filter is pushed harder only by the oscillator and mixer levels (the converter tops out at ±2.04 V), by resonance, and by the VCA's input divider.

| Card | Non-linearity in the schematic | In the model | Assumed or untested | Would it survive a measurement? |
|---|---|---|---|---|
| SVF, 4P | 3.6 V Zener pair on the first integrator | `ZenerClamp` (3.6 V, 0.7 V knee) | the knee shape; Zener tolerance (±5 %) and temperature | Self-oscillation level: likely within 2 dB. Knee shape: unknown. |
| SVF | op-amp rails | hard clip at 4.56 V | a perfectly hard clip; real TL074 rails are soft and asymmetric | The clip shape would not survive. It matters only far into self-oscillation. |
| SVF | V2164 cells (cutoff, resonance, VCA) | linear in the signal | cell distortion (0.01-0.1 % in the datasheet) | Survives, apart from a small distortion residue |
| SVF | resonance law above value 181 (negative damping) | the law fitted from the analysis document | onset value and level not measured | Uncertain (test T2) |
| 4P | LM13700 resonance OTA (with linearising diodes) | tanh at the divider's scale | the diode linearisation | Distortion at high resonance: uncertain |
| 4P, SMR4 | LM13700 VCA behind its divider | `S × tanh(v / S)` | bias-current dependence and offset | Odd harmonics: likely within a few dB. No even harmonics in the model: would not survive. |
| SMR4 | four LM13700 integrator cells, each with a tanh input | tanh per cell | the Darlington buffer, cell mismatch | Self-oscillation onset and level: uncertain (T2) |
| All | converter steps and hold | exact | none | Survives |
| All | DC offsets | none (perfectly symmetric) | real cards have offsets: even harmonics, thumps when the VCA moves | Would not survive |

The claims most likely to fail a measurement are the self-oscillation onset and level on every card, the SVF rail-clip shape, and the absence of even harmonics. The tests in `D:\000 software projects\eureka-vst\docs\filters\HARDWARE_TEST_PROTOCOL.md` are written to settle them.

## CPU (filter only)

Microseconds per second of audio per voice at 2x / 4x: SVF 5212 / 5807, 4P 19769 / 23053, SMR4 33880 / 44109. With 6 voices at 2x that is about 3 % (SVF), 12 % (4P) and 20 % (SMR4) of one core. The core-rate change roughly doubled what the ladders cost. The M31 output pole and couplings add three one-pole stages, which is small next to that (not re-measured).

## Checks

- UI at 1x, 1.5x and 2x, both themes: all pass (snapshots in `D:\000 software projects\eureka-vst\mockups\snapshots\audit-20261129`).
- Engine tests pass. Release build, ctest and pluginval: see below.

## The user's answers, carried out

- S4: the oversampling setting is saved in each project (state property `oversampling`; older projects keep the per-user default).
- E1: an internal BPM (host parameter `multi_bpm`, 40-240, default 120; knob BPM on the SEQ page in both themes). The host's tempo and transport win when the host gives them; with no host transport (the standalone app) incoming MIDI clock, start, continue, stop and song position win while clock ticks arrive. A .MUL multi's clock byte (40 and above) sets the BPM; below 40 means external clock on the hardware and leaves the BPM alone. Not done: the multi's groove template and amount, and the clock release setting (bytes 25-27). (2026-12-06: groove now done, see D:\000 software projects\eureka-vst\plugin\source\PluginParameters.cpp lines 191-196)
- E4: the 32 ragas of the hardware (part byte 4, host parameter `part_raga`, knob RAGA on the SEQ page in both themes). Notes a raga leaves out are not played; the others are retuned in 1/128 semitone steps as in the firmware. NRPN was declined and is not built.
- X5: INIT ALL resets each voice's 4P mode and flavour to LP4 / liquid and keeps the fitted card.

## Listed only (not fixed)

X4, S2, S4, S6, S8, S10, S11, S12, E2, E4, E5, E6.

## Still open

- Groove template and amount, and the clock release setting, from the multi (E1). (2026-12-06: done, see D:\000 software projects\eureka-vst\plugin\source\PluginParameters.cpp lines 191-196)

## Hardware test protocol

The protocol was rewritten in front-panel units, as the hardware shows them (cutoff 0-127 at one step per semitone, resonance 0-63, Osc Mix 0-63). The earlier text used the firmware's internal values (cutoff 0-255, resonance 160-255), named ENV 1 and ENV 2 where the hardware uses ENV 2 (to cutoff) and ENV 3 (the VCA), and asked for both oscillators at full level, which the Ambika's crossfading mixer cannot do; that step is dropped. The filter tests are played at E4, the note at which the key-tracked cutoff equals the panel value. T5's 5.27 kHz note is E8 (MIDI 112), not E7.

Patch files: `D:\000 software projects\eureka-vst\plugin\tests\data\hardware-test-patches` (T1-T7, T4b, T5b, written by make.js there, copied to `D:\000 software projects\eureka-vst\docs\filters\test-patches`). Each is INIT PATCH with the protocol's edits, as a patch dump to the current part. The preset test checks each file against the engine's INIT patch plus the same edits, that it encodes back to the same bytes, and that it loads into every patch parameter.
