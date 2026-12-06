# Ambika filter card models: comparison with the published recording, cost and accuracy

Date: 2026-11-28. Branch `ambika-parity`, commits cc38f08 (card models), a6b2016 (card per voice), 7a8eb59 (benchmark), ccdf3c6 (render tool), 8417afb (accuracy audit fixes), a3f77ed (in-tune whistle switch, 4x setting). Nothing is pushed. No hardware was available (decision Q33): everything here rests on published material only. The accuracy figures in sections 1, 4 and 5 are those of the audit: `D:\000 software projects\eureka-vst\docs\filters\FILTER_ACCURACY_AUDIT.md`.

## 1. Summary

- All three voice cards Mutable Instruments made for the Ambika are modelled: SVF, 4P, SMR-4. Third-party cards (TubeOhm SMR4-Plus, P4, SVF, Ladder) are not; the user decided on 2026-11-28 to leave those for later.
- Against the laws derived from the schematic the built models are within 0.14 % in level (low-pass response, resonant gain, VCA), exact in cutoff on the SVF and under 1 cent flat on the ladders up to cutoff value 168 (1.6 kHz on the 4P, 2.1 kHz on the SMR4), and start to self-oscillate within one resonance byte of the derived value (three on the SMR4 near the top of the cutoff range). Above that the ladders run flat: 6 to 8 cents at cutoff value 216, 17 (4P) and 40 (SMR4) cents at 240.
- Against the one official recording, each card's model gives spectral slopes in the same order and range as the matching section of the recording (table in section 3). The recording cannot prove more than that: its settings are unknown and move during every section.
- Behaviour at high resonance and drive (limiting, distortion, pitch of the self-oscillation) follows the schematic but cannot be checked without a unit.

## 2. The recording

`D:\000 software projects\eureka-vst\docs\filters\refs\audio\ambika_filters.mp3` (from the Mutable Instruments voice cards page; order given there: SMR4, SVF low-pass, SVF band-pass, SVF high-pass, 4P). Decoded: 48 kHz, mono, 103.78 s.

| Section | Time | Card |
|---|---|---|
| 1 | 0.5 to 20.0 s | SMR4 |
| 2 | 21.0 to 40.5 s | SVF low-pass |
| 3 | 43.0 to 61.0 s | SVF band-pass |
| 4 | 63.0 to 82.5 s | SVF high-pass |
| 5 | 83.5 to 103.5 s | 4P |

Content of every section: the same sequenced, polyphonic line in G (D1, G1, D2, G2, D3, G3, B3, C4, D4), swung sixteenth notes, every note a fast filter-envelope pluck (the spectral centre falls from 1 to 8 kHz to a few hundred Hz in about 100 ms), with knobs moved while it plays. There are no held notes and no plain sweeps.

Consequence: fitting the response of a single note is not possible (several notes always overlap and the filter moves within every analysis frame; a pitch detector returns sub-harmonics of the chords). Only a statistical, like-for-like comparison is possible.

## 3. Method and result

Method: render the same kind of material through each card model (a fixed polyphonic line over the same nine notes with envelope plucks, 20 s, 130 steps) over a grid of settings (cutoff 40 and 60, envelope amount 30 and 50, decay 40, resonance 8, 24, 40 and 56: sixteen renders per card), then run one statistic over the recording's section and over the pooled renders:

- 43 ms frames, third-octave bands from 125 Hz, frames quieter than 28 dB below the loudest frame dropped;
- "fall": straight-line slope of the band levels above the loudest band, fitted between 10 and 40 dB below it, kept when the fit is good (r squared above 0.9); in dB per octave;
- "rise": the same below the loudest band;
- "resonance peak": loudest band minus the band one octave below it.

A sawtooth falls 3 dB per octave in band levels, so the expected "fall" is about -27 for a 4-pole low-pass, -15 for a 2-pole low-pass, -9 for the band-pass and -3 for the high-pass. Envelope motion within the frame, overlapping notes and (for the recording) MP3 coding make the 4-pole figures read shallower than the ideal.

Fall slope, dB per octave (lower quartile / median / upper quartile):

| Card | Recording | Model, all sixteen settings pooled | Model at resonance 8 | 24 | 40 | 56 |
|---|---|---|---|---|---|---|
| SMR4 | -22.1 / -19.4 / -15.7 | -20.4 / -16.0 / -10.9 | -13.0 | -15.3 | -17.3 | -19.8 |
| SVF low-pass | -15.7 / -13.6 / -11.4 | -20.1 / -16.2 / -13.7 | -13.6 | -16.9 | -20.1 | -18.5 |
| SVF band-pass | -10.7 / -9.6 / -8.8 | -11.9 / -9.9 / -8.9 | -8.8 | -9.9 | -11.4 | -10.3 |
| SVF high-pass | -5.1 / -4.2 / -3.6 | -6.5 / -5.0 / -4.2 | -6.7 | -4.9 | -4.9 | -4.8 |
| 4P | -22.3 / -19.3 / -15.8 | -23.2 / -19.4 / -14.8 | -16.3 | -19.4 | -21.6 | -23.2 |

(The single-resonance columns give the median only. All model figures in this section are from the run made after the audit fixes and the two options, commit a3f77ed, at the default 2x with the whistle switch off: `D:\000 software projects\eureka-vst\docs\filters\tools\grid-results.txt`. Against the run before the audit the pooled medians moved by 0.3 dB per octave or less on the SVF and 4P, and by 1.1 on the SMR4, whose cutoff now sits about 4 semitones higher at the same setting.)

Resonance peak, dB (median / upper tenth), and rise slope of the high-pass:

| Card | Recording | Model pooled |
|---|---|---|
| SMR4 | 5.9 / 15.1 | 3.8 / 17.6 |
| SVF low-pass | 7.2 / 15.3 | 8.6 / 21.3 |
| SVF band-pass | 8.4 / 18.7 | 9.1 / 22.4 |
| SVF high-pass | 9.7 / 19.7; rise +9.4 dB per octave | 8.9 / 20.5; rise +13.0 dB per octave |
| 4P | 5.4 / 12.7 | 8.1 / 21.7 |

Reading:

- The five configurations separate in the model the same way they do in the recording: 4-pole cards near -19, SVF low-pass in the mid teens, band-pass near -10, high-pass near -4 to -5. Medians agree within 0.1 dB per octave for the 4P, 0.3 for the band-pass, 0.8 for the high-pass, 2.6 for the SVF low-pass and 3.4 for the SMR4.
- SVF low-pass: the recording (-13.6) matches the model at low resonance (-13.6 at resonance 8). At resonance 24 and above the model reads steeper, as a resonant 2-pole does just above its peak. The recording therefore looks like it was mostly played with little resonance in that section; this cannot be confirmed.
- SMR4: the model matches the recording at high resonance (-19.8 at resonance 56 against -19.4) and reads shallower below it, so its spread reaches shallower values than the recording (upper quartile -10.9 against -15.7). With the cutoff where the schematic puts it, the filter is more open at these settings than the recording shows; whether that is the setting grid or the model cannot be told from this recording.
- 4P and SMR4 in the recording differ from each other only slightly: same slope statistics, the 4P 3 to 4 dB stronger from 6 to 16 kHz in the long-term spectrum ("edgier" in Mutable's words). A 3 dB long-term difference is within what knob movement between two takes produces, so it neither confirms nor contradicts the models. The models' own long-term spectra were compared only before the audit fixes (the two differed by 1 to 3 dB in that range, the 4P stronger only in the top band) and not again since; the audit raised the SMR4's cutoff by about 4 semitones against the 4P's, so that figure no longer holds as written.
- Before the audit fixes the model renders were darker on average than the recording between 400 Hz and 4 kHz (the recording's envelope stays open longer than "decay 40" does); not measured again. That is a property of the chosen settings, and the fall statistic is taken relative to each frame's own loudest band, so it is little affected.

Limits: the model renders were not MP3-coded; note choice and timing are similar but not identical; the recording's waveform, envelope and knob positions are unknown.

## 4. Accuracy in three layers

1. Model against the schematic's equations (measured, high confidence). Stand-alone tests at 78.4 kHz with two solver steps:

| Card | Level at 1x / 2x / 4x the cutoff, resonance off | Cutoff against the law at cutoff value 168 / 216 / 240 | Self-oscillation starts at resonance byte (derived) | Self-oscillation pitch at full resonance against the cutoff law, whistle switch off |
|---|---|---|---|---|
| SVF | -6.4 / -14.3 / -24.7 dB | exact | 181 of 255 (181) | 7 to 10 cents flat |
| 4P | -12.0 / -28.0 / -49.2 dB | -0.6 / -5.8 / -16.9 cents | 158 (158) | 64 to 68 cents sharp |
| SMR4 | -12.0 / -28.0 / -49.1 dB (2-pole option: -14.0 / -24.6 dB at 2x / 4x) | -0.9 / -8.0 / -39.7 cents | 211 (211) | 74 to 75 cents flat |

   Solver error at the default 2x rate, against a 16x reference: self-oscillation pitch within 7 cents up to 4 kHz and 8 to 24 cents at 10 kHz; aliasing -106 dB or lower. With the in-tune whistle switch on (an addition, off by default) the 4P and SMR4 whistle within 0.3 cents of the cutoff law.

2. Schematic read correctly (medium confidence). Component values were read by eye from renders of the published PDFs (no text layer) and cross-checked against Emilie Gillet's analysis documents and Tyler Coy's Ripples model (same 33k cell as the 4P). The order of the SVF mode switch (4052) against the firmware's mode numbers was inferred at first and is now confirmed from the firmware (modes 0, 1, 2, 3 are low-pass, band-pass, high-pass, low-pass). Still inferred, not confirmed:
   - SVF capacitor C19: 33 nF as drawn, 68 nF as the build page recommends (68 nF used);
   - which switch position is the "ms" flavour and the sign of the "wobbly" term, and the names of the fifteen 4-Pole Mission modes (these concern the marked addition on the 4P card, not Ambika behaviour).

3. Non-linear behaviour and real hardware (low confidence, no number). The Zener clamps and saturating stages come from the schematic; the small even-order term standing in for the SMR4's Darlington buffers is tuned by ear. The pitch drift at full resonance (table above) comes from these limiters and is nearly the same at every cutoff; real units very likely drift, by an unknown amount. The user decided (Review Q73) that the drift stays the default and that a switch, off by default, puts the whistle of the 4P and SMR4 in tune. Real cards also differ from each other, and the model is one card with every part at its rated value: simulated from the part tolerances, 9 units in 10 have their cutoff between 4 semitones below and 10 above the model on the SVF and 4P, and within 2.5 semitones on the SMR4 (audit document, section 4).

## 5. Cost (Q37)

Whole analog path of one voice (converter, filter, VCA) as a share of one processor core on this machine; 1x is the firmware's own 39.2 kHz. Full table: `D:\000 software projects\eureka-vst\docs\filters\tools\bench-results.txt`; tool: `D:\000 software projects\eureka-vst\plugin\build\win\Release\ambika_filter_bench.exe`.

| Card | 1x | 2x (default) | 4x |
|---|---|---|---|
| SVF, one voice | 0.31 % | 0.35 % | 0.43 % |
| 4P, one voice | 0.40 % | 0.63 % | 1.00 % |
| SMR4, one voice | 0.67 % | 1.17 % | 2.24 % |
| Six SMR4 voices | 4.0 % | 7.0 % | 13.4 % |

| 4P and SMR4 | 1x | 2x (default) | 4x |
|---|---|---|---|
| Highest cutoff the model reaches | 8.7 kHz | 17.5 kHz | 34.9 kHz (the control ends at 20.1 kHz on the 4P, 25.6 kHz on the SMR4) |
| Aliasing, loud resonant sound | 4P -98 dB, SMR4 -57 dB | -106 dB or lower | -111 dB or lower |
| Self-oscillation pitch error at 4 kHz | 7 to 19 cents | 3 to 7 cents | 2 to 3.4 cents |
| Self-oscillation pitch error at 10 kHz | 41 cents (4P), 4.9 semitones (SMR4) | 15 to 24 cents | 0 to 10 cents |

Decided by the user (Review Q74, earlier Q37): 2x stays the default and 4x is a quality setting. It is the per-user plug-in setting "oversampling" (2 or 4); it applies at once and keeps the latency. The OPTIONS popup still has to offer it.

## 6. Change against the old filter

The old filter was tuned by ear. With the SVF card model, the factory programs render 0.35 dB louder in the median, but the six most resonant programs (64, 44, 127, 110, 118, 50) are 11.7 to 15.6 dB louder, with a highest peak of 1.30 (full scale is 1.0). This follows the circuit: the SVF card has no level compensation and self-oscillates at 2.82 V rms against 1.44 V rms for a full-scale sine from the oscillator (2.04 V peak; a full-scale sawtooth is 1.18 V rms). Whether to tame it was put to the user, who dismissed the question on 2026-11-28 (Review Q77, relayed by the parent session): the level stays as the model gives it. The loudness figures of this section were measured before the audit fixes (commit 8417afb) and were not measured again; the audit moved the SVF cutoff down 1.4 semitones and made quiet SVF notes slightly quieter, and the 2.82 V rms is the audit's measurement.

Open item (not changed, no hardware to settle it): the 2.82 V rms is probably too high. The level is set by the pair of 3.6 V Zener diodes across the band-pass capacitor, modelled as transparent up to 3.6 V with a soft ceiling at 4.3 V (`ZenerClamp(…, 3.6f, 0.7f)` at `D:\000 software projects\eureka-vst\plugin\engine\ambika_filters.h` line 415). 3.6 V is the datasheet voltage at 5 mA. The integrator feeds the diodes far less (a read-only audit by the parent session puts it at about 2 uA at 400 Hz and about 100 uA near 20 kHz; not re-derived here), and a low-voltage Zener conducts softly well below its rated voltage at such currents. That audit's estimate for a real card is 1.8 to 2.5 V rms at mid cutoffs, 1 to 4 dB below the model, and lower still at low cutoffs. A fix would be a softer knee near 2.5 to 3 V that scales with the cutoff, with 4.3 V kept as the ceiling, followed by re-measuring programs 64, 44, 127, 110, 118 and 50. The 4P model uses the same clamp constants on its first stage (line 482 of the same file), so its whistle level (1.12 V rms) and the sharp pitch offset that the clamp causes are open to the same doubt; a change there also means regenerating the in-tune whistle table.

## 7. Things to know when rendering

- The cutoff follows the keyboard fully: firmware cutoff byte = 2 x (patch cutoff + note - 64) plus modulation, 24 steps per octave, 12.7 Hz at zero on the SVF and 4P and 16.2 Hz on the SMR4. Patch cutoff 100 on G2 (note 43) is therefore byte 158: 1.2 kHz on the SVF and 4P and 1.6 kHz on the SMR4, not the 4.1 or 5.2 kHz that byte 200 would give. A first test render looked "too dark" for exactly this reason.
- Patch resonance 0 to 63 is multiplied by four on its way to the card.

## 8. How to repeat

- Render tool (in the plug-in build): `D:\000 software projects\eureka-vst\plugin\build\win\Release\ambika_filter_render.exe <out.f32> [key=value ...]`, source `D:\000 software projects\eureka-vst\plugin\tests\filter_render.cc` (arguments listed at the top of the file).
- MP3 decoder (built from the JUCE copy in the repository, nothing downloaded): source in `D:\000 software projects\eureka-vst\docs\filters\tools\mp3tool\`.
- Analysis scripts (node): `D:\000 software projects\eureka-vst\docs\filters\tools\` (`slopes.js` is the statistic, `grid.js` runs the whole comparison, `grid-results.txt` is its output).
