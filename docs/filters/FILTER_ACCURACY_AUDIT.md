# Ambika filter card models: accuracy audit against the schematics

Date: 2026-11-28. Branch `ambika-parity`. Audit fixes: commit 8417afb. Options added after the audit (in-tune whistle switch, 4x setting): commit a3f77ed. Nothing is pushed.

No hardware was available (decision Q33). "Most probable real card" in this document means: derived from the schematics, the datasheets and the part tolerances. Nothing here was measured on a unit.

Scope: this 2026-11-28 accuracy audit covers the three Ambika cards (SVF, Ambika 4P and SMR4). It does not establish Shruthi 4PM parity. The later dedicated 4PM reconstruction and its bounded software validation are recorded in [SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md](SHAMBIKA_4P_4PM_HARDWARE_PARITY_20261203.md); musical MP3 feature fits remain separate from fixed-input transfer evidence.

## 1. Verdict

- Every constant in the three models was re-derived from the schematics and the firmware. Largest disagreement between code and derivation: 0.29 % (5 cents for the one frequency constant that differs). Section 2.
- The built models reproduce their own laws: 109 measurements, none disagrees. Everything linear (response, cutoff law, onset of self-oscillation, VCA law, smoothing) is within 0.15 % and 1 cent, except the top octave of the 4P and SMR4. Sections 3 and 5.
- Against a real card the largest error is not the model but the spread between cards: where the cutoff sits (several semitones), where self-oscillation starts (about 5 of 63 patch steps either way) and the output level (about 1.5 dB). Section 4.
- Behaviour at high resonance and drive (level and pitch of the self-oscillation, distortion) follows the limiters the schematics show. It is plausible and cannot be checked without a unit. Section 6.
- The audit found and fixed five errors in the models (section 7) and eight in the design document (section 9). Three earlier doubts are settled (section 8).

How close to a real card, by aspect:

| Aspect | Model against the schematic | Against a real card, most probable | Confidence |
|---|---|---|---|
| Response at low resonance | within 0.15 % | the same shape; small differences between the four stages of a ladder | high |
| Cutoff scale (24 steps per octave) | exact on the SVF, bends in the top octave on the ladders | set by the owner's trimmer | high |
| Cutoff position | 12.7 Hz (SVF, 4P) and 16.2 Hz (SMR4) at cutoff 0 | SVF and 4P about 3 semitones higher, SMR4 the same; wide spread | medium |
| Onset of self-oscillation | resonance 45 (SVF), 39 (4P), 53 (SMR4) of 63 | within about 5 steps | medium |
| VCA law and output level | within 0.04 % | SVF within 3 % at half level; ladders within 1.5 dB | high |
| Control smoothing | within 0.12 % | within the 5 % capacitors | high |
| Level of the self-oscillation | 2.82, 1.12 and 0.44 V rms | set by 3.6 V Zener diodes (SVF, 4P) and by the feedback amplifier (SMR4): right order, not exact | medium |
| Pitch of the self-oscillation against the cutoff | 9 cents flat, 66 sharp, 75 flat | direction and size plausible, value unknown | low |
| Distortion when driven hard | from the schematic's limiters | unknown | low |

## 2. Constants: schematic against code

Device figures are datasheet typical values at 25 C: V2164 33 mV per dB, LM13700 transconductance 19.2 per volt times the bias current. The complete table (46 derivations) is in `D:\000 software projects\eureka-vst\docs\filters\tools\audit-results.md`, part A, written by `D:\000 software projects\eureka-vst\docs\filters\tools\audit.js`. The constants that set the sound:

| Card | Item | Derivation | Derived | Code | Code against derived |
|---|---|---|---|---|---|
| SVF | cutoff at cutoff 0 | 21.92 kHz cell, 2.136 V into the V2164 | 12.70 Hz | 12.70 Hz | -0.7 cents |
| SVF | resonance feedback | R18 33k / R19 15k, less the fixed 33k / 330k | 2.2 g - 0.1 | 2.2 g - 0.1 | 0.00 % |
| SVF | resonance exponent | 5 V x 5k / 20k x 1.515 per V | 1.894 | 1.894 | 0.00 % |
| SVF | self-oscillation from resonance byte | 255 x log10(22) / exponent | 180.7 | 180.7 | 0.00 % |
| SVF | VCA exponent | firmware table, 470R into the 5k pin | 1.154 | 1.154 | -0.01 % |
| SVF | output clip | 6.5 V rail / (47k / 33k) | 4.564 V | 4.560 V | -0.08 % |
| 4P | cutoff at cutoff 0 | 4.7 V x 10k / 22k into the cells | 12.70 Hz | 12.70 Hz | -0.7 cents |
| 4P | loop gain at full resonance | 470R / 10.47k x 19.2 x 5 V / 22k x 33k | 6.464 | 6.470 | 0.09 % |
| 4P | self-oscillation from resonance byte | 255 x 4 / loop gain | 157.8 | 157.7 | -0.09 % |
| 4P | loudness feedforward | (220R / 22.22k) / feedback divider, above 32.6 Hz | 0.2206 | 0.2200 | -0.25 % |
| 4P | output gain over the SVF | LM13700, 470R / 33.47k, 33k | 1.159 | 1.160 | 0.13 % |
| 4P | output soft-clip scale | 52 mV / (470R / 33.47k) | 3.709 V | 3.700 V | -0.24 % |
| SMR4 | cutoff at cutoff 0 | 14.24 uA x exp(-68.9 mV / 26 mV) / 4 stages | 16.25 Hz | 16.20 Hz | -5.0 cents |
| SMR4 | stage input scale | 52 mV / 0.02107 | 2.472 V | 2.464 V | -0.29 % |
| SMR4 | loop gain at full resonance | 1k / 11k x 19.2 x 5 V / 18k x 10k | 4.848 | 4.840 | -0.18 % |
| SMR4 | self-oscillation from resonance byte | 255 x 4 / loop gain | 210.4 | 210.7 | 0.18 % |
| SMR4 | loudness feedforward | (220R / 10.22k) / feedback divider, above 70.8 Hz | 0.2368 | 0.2370 | 0.09 % |
| SMR4 | output gain over the SVF | LM13700, 220R / 10.22k, 18k | 1.184 | 1.185 | 0.09 % |
| SMR4 | output soft-clip scale | 52 mV / (220R / 10.22k) | 2.420 V | 2.415 V | -0.19 % |

All six control smoothing corners agree within 0.12 % (SVF 156 and 370 Hz, 4P 159 and 723 Hz, SMR4 329 and 723 Hz for cutoff and level; resonance 424, 723 and 723 Hz).

The firmware author's tables use a rounded V2164 constant (30 dB per volt). With it the SVF and 4P would sit at 13.69 Hz, 8 cents from the note A. The datasheet figure (33 mV per dB) is used here because it is what the part does.

## 3. The built model against its laws

Measured with `D:\000 software projects\eureka-vst\plugin\build\win\Release\ambika_filter_bench.exe audit` as shipped (2x, two solver steps). Complete table (109 measurements): the same file, part B. Result: no measurement disagrees with its law.

| Measurement | SVF | 4P | SMR4 |
|---|---|---|---|
| Cutoff against the law, values 72 to 168 | 0.0 cents | within 0.6 cents | within 0.9 cents |
| Cutoff against the law, value 216 | 0.0 cents | -5.8 cents | -8.0 cents |
| Cutoff against the law, value 240 | 0.0 cents | -16.9 cents | -39.7 cents |
| Self-oscillation from resonance byte (cutoff 72 / 120 / 216) | 181 / 181 / 180 | 158 / 158 / 157 | 211 / 211 / 208 |
| Low-pass gain with resonance off, 0.125 to 4 times the cutoff | within 0.01 % | within 0.05 % | within 0.08 % |
| Gain at the cutoff, resonance byte 64 and 128 | within 0.01 % | within 0.03 % | within 0.10 % |
| VCA gain, six levels | within 0.01 % | within 0.03 % | within 0.04 % |
| Peak of a full-level sine | 2.016 V | 2.152 V | 1.970 V |
| Self-oscillation level, resonance byte 252 | 2.82 V rms | 1.12 V rms | 0.44 V rms |
| Self-oscillation pitch against the cutoff (72 / 120 / 168) | -10.4 / -8.6 / -6.7 cents | +67.6 / +66.2 / +63.7 cents | -75.3 / -75.2 / -73.7 cents |
| Gain across the feedforward corner, 8 to 500 Hz | n/a | within 0.07 % | within 0.13 % |
| Two-pole tap, 1 and 4 times the cutoff | n/a | n/a | within 0.14 % |
| Modes 0, 1, 2, 3 | low-pass, band-pass, high-pass, low-pass, within 0.01 % | n/a | n/a |

The pitch of the self-oscillation is not an error of the model: the limiters in each loop shift it, the same at every cutoff. It is the behaviour the user was asked about (section 10).

## 4. Range of real cards, and where the cutoff sits

The cards have a trimmer for the cutoff scale and none for its position. The position comes from a 4.7 V reference diode and the part constants, so it differs from card to card. 20000 random units, with resistors 1 %, capacitors 5 %, 5 V rail 3 %, inside of the case 25 to 40 C, V2164 constant 2 % and control pin 15 %, LM13700 gain 15 % (3 % within one package), reference diode 5 %:

| Card | Item | Model | Median unit | 9 units in 10 | Note |
|---|---|---|---|---|---|
| SVF | cutoff at cutoff 0 | 12.7 Hz | 15.4 Hz | 10.0 to 23.1 Hz | +3.3 semitones (-4.2 to +10.3) |
| 4P | cutoff at cutoff 0 | 12.7 Hz | 15.4 Hz | 10.0 to 23.0 Hz | +3.3 semitones (-4.1 to +10.3) |
| SMR4 | cutoff at cutoff 0 | 16.2 Hz | 16.3 Hz | 14.0 to 18.7 Hz | +0.0 semitones (-2.5 to +2.4) |
| SVF | self-oscillation from resonance (0 to 63) | 45.2 | 46.4 | 41.7 to 52.2 | |
| 4P | self-oscillation from resonance (0 to 63) | 39.4 | 40.5 | 35.4 to 47.1 | |
| SMR4 | self-oscillation from resonance (0 to 63) | 52.6 | 54.3 | 47.4 to 63.2 | 3.6 % of units never oscillate |
| SVF | gain at the cutoff, resonance off | 0.476 | 0.476 | 0.469 to 0.483 | |
| SVF | VCA gain at half level | 0.449 | 0.459 | 0.447 to 0.470 | |
| 4P | output level against the model | 0 dB | -0.2 dB | -1.5 to +0.9 dB | |
| SMR4 | output level against the model | 0 dB | -0.2 dB | -1.5 to +0.9 dB | |

Reading:

- SVF and 4P sit higher than the model on most real cards. The V2164 control constant grows with temperature, and the inside of a case is warmer than the 25 C of the datasheet; the same control voltage then attenuates less. The scale trimmer takes out the change of slope, not the change of position.
- SMR4: its exponential converter is a matched transistor pair, where temperature cancels to first order. Its position is the most certain of the three.
- SMR4 self-oscillation has a thin margin: the model starts at resonance 53 of 63, and about 1 simulated unit in 28 never gets there.
- One more effect could push every card higher still. A 4.7 V reference diode is specified at 5 mA (BZX79C4V7) or 20 mA (1N5230B), and the cards give it 1.5 mA (SVF, 4P) or 0.3 mA (SMR4); such a diode drops less at a smaller current. Assuming 0.2 to 0.5 V less (SVF, 4P) and 0.5 to 0.9 V less (SMR4), the median unit sits 12.5 semitones higher on the SVF and 4P and 4.0 on the SMR4. These drops are an estimate without a datasheet figure for those currents, so this is a hypothesis and is kept out of the table.

Open question for the user (posted through the parent session): keep the schematic value, move the SVF and 4P up 3 semitones, or add a cutoff trim per card. The default until answered is to keep the schematic value.

## 5. Numerical limits of the model

| Limit | Where | Size at 2x | Size at 4x |
|---|---|---|---|
| The ladder solver bends the cutoff in the top octave | 4P, SMR4, above about 6 kHz | 4P -5.8 cents at 6.5 kHz, -16.9 at 13 kHz; SMR4 -8.0 at 8.3 kHz, -39.7 at 16.6 kHz | whistle within 3.4 cents at 4 kHz and 9.9 at 10 kHz of a 16x reference |
| Highest cutoff the ladder solver reaches | 4P, SMR4 | 17.5 kHz: cutoff values above 250 (4P) and 241 (SMR4) are held there | 34.9 kHz: above the end of the control (20.1 kHz on the 4P, 25.6 kHz on the SMR4) |
| Self-oscillation starts early near the top | all cards, cutoff value 216 | 1 byte (SVF, 4P), 3 bytes (SMR4) | not measured |
| Aliasing of a loud resonant sound | all cards | -106 dB or lower | -109 dB or lower |
| The soft Zener clamp of the 4P is applied once per solver step | 4P at self-oscillation | whistle offset +10.6 cents at 25 Hz, +6.7 at 800 Hz (resonance byte 210); level 1.121 V rms | level 1.106 V rms |
| SVF Zener clamp acts on the solver's state, not the capacitor voltage | SVF at self-oscillation | level and pitch of the whistle; not separable without a reference | the same |

The SVF solver is exact in frequency (trapezoidal, pre-warped), so its cutoff does not bend.

## 6. Not modelled, and assumptions

| Item | Card | What the model does | Effect | Basis |
|---|---|---|---|---|
| Second integrator clip | SVF | hard clip at 6.5 V | only at extreme drive | assumption (rail of the op-amp) |
| Capacitor C19 | SVF | 68 nF (the build page), 33 nF is drawn | cutoff smoothing 156 Hz instead of 322 Hz | build page |
| VCA at level 0 | SVF | exactly shut | the hardware leaks at about -93 dB | datasheet |
| Even-order distortion of the stage buffers | SMR4 | a small term (0.02) tuned by ear | colour of the distortion | inference, no source |
| Bias pins of the four stages tied together | SMR4 | four equal stages | real stages differ by the LM13700 spread, the poles spread slightly | schematic, not modelled |
| Thermal modulation in the 4-Pole Mission "wobbly" flavour | 4P | 0.052 | an addition, not Ambika behaviour | inference |
| 470 ohm and 560 pF shunts at the V2164 inputs | SVF, 4P | left out | above the audio band | schematic |
| Op-amp bandwidth, 4.7 uF coupling capacitors | all | left out | below 2 Hz and above 100 kHz | schematic |
| Ripple of the 39.2 kHz control signals | all | left out (smoothed value only) | inaudible sidebands | schematic |
| VCA table steps | SVF | the firmware's own table | none: the same as the hardware | firmware |
| Part tolerances | all | one nominal card | section 4 | datasheets |

## 7. What the audit changed in the models

All in commit 8417afb; each has a check in `D:\000 software projects\eureka-vst\plugin\tests\engine_test.cc` and a row in the audit table.

| Change | Before | After | Verified by |
|---|---|---|---|
| Output stage of the 4P and SMR4 | linear, same gain as the SVF | LM13700 soft clip at 3.70 V and 2.42 V; gain 1.16 and 1.185 over the SVF | VCA gain rows and full-level peak, within 0.04 % |
| SVF VCA law | linear, 339 Hz | gain to the power 1.154 (firmware table, 470 ohm into the pin), 370 Hz; output clips at 4.56 V | six gain levels within 0.01 % |
| V2164 constant | 30 dB per volt in places (13.75 Hz, exponent 1.875) | 33 mV per dB everywhere: 12.7 Hz, exponent 1.894, self-oscillation from byte 181 | cutoff law exact, onset 181 |
| SMR4 cutoff position | the SVF's | 16.2 Hz from its own converter (4.7 V / 330k, transistor pair, four stages) | cutoff law within 0.9 cents |
| Loudness feedforward of the ladders | direct coupled | through 220 nF: 32.6 Hz (4P), 70.8 Hz (SMR4) | gain at 8, 33, 71 and 500 Hz within 0.13 % |

Audible result at the same patch: the 4P is 1.3 dB and the SMR4 1.5 dB louder, and both round off a loud signal instead of passing it straight; the SVF and 4P are 1.4 semitones darker (13.75 Hz became 12.7 Hz) and the SMR4 2.8 semitones brighter (13.75 Hz became 16.2 Hz); SVF self-oscillation starts about half a patch step earlier; quiet SVF notes are slightly quieter (the power law).

## 8. Settled

| Doubt | Answer | Source |
|---|---|---|
| Order of the SVF mode switch | firmware modes 0, 1, 2, 3 are low-pass, band-pass, high-pass, low-pass | `voicecard\voicecard.cc` line 129 and the multiplexer wiring on the schematic |
| V2164 constant: 30 dB per volt or 33 mV per dB | 33 mV per dB (datasheet); the 30 is the firmware author's rounding in a table script | `voicecard\resources\lookup_tables.py` lines 128 to 152 |
| Do the control current sources behave as assumed | yes: op-amp and PNP transistor, voltage over 22k (4P) or 18k (SMR4), smoothed at 723 Hz | schematics, re-read |

A preliminary finding (number 4 of the first audit pass, about the SVF band-pass feed) was wrong and is withdrawn; the code was right.

## 9. Corrections to the design document

`D:\000 software projects\eureka-vst\docs\filters\FILTER_BUILD_DESIGN.md` says, and should say:

| It says | Correct |
|---|---|
| SVF VCA "linear overall" | gain to the power 1.154 |
| SVF VCA smoothing 339 Hz | 370 Hz |
| 4P VCA "gain 2.0" | 1.65 (1.16 over the SVF) |
| SMR4 VCA "gain about 2.1" | 1.69 (1.185 over the SVF) |
| SMR4 scale trimmer "about 10.9k" | about 10.4k |
| "VCA law linear on all three" | linear on the ladders up to the soft clip, power 1.154 on the SVF |
| "f0 = 13.7 Hz on every card" | 12.7 Hz on the SVF and 4P, 16.2 Hz on the SMR4 |
| the mode switch order is inferred; no derivation of the SMR4 position | confirmed (section 8); derived (section 2) |

## 10. The two options added after the audit

Both were decided by the user in the Review window (Q73 and Q74) and are in commit a3f77ed.

In-tune whistle. Off by default, so the circuit behaviour stays. With it on, the 4P and SMR4 whistle at the cutoff setting instead of 66 cents above or 75 below it:

| Whistle against the cutoff | 4P | SMR4 |
|---|---|---|
| Switch off | 0 from the onset to resonance byte 201, then rising to about +70 cents at full resonance | about -7 cents per 4 resonance bytes, -81 at full resonance |
| Switch on, 2x, cutoff values 24 to 240 | within 0.3 cents | within 0.3 cents |
| Switch on, 4x, cutoff values 24 to 252 | within 0.3 cents | within 0.3 cents |
| Switch on, 2x, cutoff value 252 | 26 cents flat at the onset, 0 from resonance byte 234 | 470 to 570 cents flat (the 2x solver cannot reach it; 4x is within 0.1 cents) |
| Just below the table's first resonance column, high cutoff, 2x | up to 5 cents | up to 13 cents (31 at cutoff 240, resonance byte 201) |
| Level | unchanged | unchanged |

It works by a table of the measured offset over resonance and cutoff (`D:\000 software projects\eureka-vst\plugin\engine\ambika_whistle_table.h`, written by `ambika_filter_bench whistle-table`; to be regenerated after any change to the 4P or SMR4 model). It leaves the SVF, resonance below the onset, and the 4-Pole Mission flavours other than "liquid" alone. Name: `Engine::SetTunedWhistle(bool)` in `D:\000 software projects\eureka-vst\plugin\engine\engine.h`; it reaches `VoiceFilter::SetTunedWhistle` and the gate `TunedWhistleEnabled()` in `D:\000 software projects\eureka-vst\plugin\engine\ambika_filters.h`. It is heard only while the additions are on. Nothing in the plug-in switches it on yet.

4x quality setting. 2x stays the default. Name: plug-in setting "oversampling" (2 or 4), kept per user in eureka.settings; `AmbikaAudioProcessor::oversampling()` and `setOversampling(int)` in `D:\000 software projects\eureka-vst\plugin\source\PluginProcessor.h`; `Engine::SetOversampling(int)`. It applies at once, keeps held notes, the patch, the cards and the voice outputs, and the latency is 18 samples at 48 kHz at both settings. The OPTIONS popup still has to offer it.

| One voice, whole analog path, share of one processor core | 1x | 2x (default) | 4x |
|---|---|---|---|
| SVF | 0.31 % | 0.35 % | 0.43 % |
| 4P | 0.40 % | 0.63 % | 1.00 % |
| SMR4 | 0.67 % | 1.17 % | 2.24 % |
| Six SMR4 voices | 4.0 % | 7.0 % | 13.4 % |

What 4x buys: the ladder solver reaches the whole cutoff range, the top-octave bend falls to a few cents, aliasing falls by 3 to 9 dB from an already inaudible level. Same level as 2x (rms equal to four digits on all three cards). Full table: `D:\000 software projects\eureka-vst\docs\filters\tools\bench-results.txt`.

## 11. Open

| Question | Default until answered | Where |
|---|---|---|
| Cutoff position: schematic value, most probable real card, or a trim per card | schematic value | section 4 |
| SVF loudness of very resonant sounds (up to 15 dB over the old filter) | keep the circuit behaviour; the user dismissed the question on 2026-11-28 (Review Q77, relayed by the parent session) | `D:\000 software projects\eureka-vst\docs\filters\FILTER_COMPARISON.md`, section 6 |
| Level of the self-oscillation on the SVF and 4P: the 3.6 V Zener knee is the datasheet value at 5 mA, but the integrator feeds the diodes microamps, where such a diode conducts well below 3.6 V. A real SVF probably whistles 1 to 4 dB below the model's 2.82 V rms (estimate from the parent session's read-only audit, not re-derived here); the 4P uses the same clamp constants | keep the model as it is | same place; `D:\000 software projects\eureka-vst\plugin\engine\ambika_filters.h` lines 415 and 482 |

Follow-ups outside this task: the filter response display (`D:\000 software projects\eureka-vst\plugin\engine\preview.cc`) draws the SVF law for every card and assumes 2x; `D:\000 software projects\eureka-vst\plugin\source\Controls.cpp` and `Controls.h` are not compiled and refer to the removed filter.

## 12. Sources

- Schematics: Voicecard-SVF-v05, Voicecard-4P-v01, Voicecard-SMR-v04 (renders in `D:\000 software projects\eureka-vst\docs\filters\refs\png\`).
- Firmware: `voicecard\voicecard.cc`, `voicecard\resources\lookup_tables.py` (Mutable Instruments Ambika, as in the repository).
- Datasheets: V2164 (33 mV per dB, 5k control pin), LM13700 (19.2 per volt), MCP4822 (1 mV per code), BZX79C4V7 and 1N5230B (4.7 V at 5 mA and 20 mA).
- Assembly page of the SMR4 card: https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/smr4
- Reference notes: `D:\000 software projects\TECH-WIKI\electronics\AMBIKA_FILTER_CARD_REFERENCES_20261128.md`.
