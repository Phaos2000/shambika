# Fit to MZD's full Shruthi recording set (2026-12-06, cloud)
Recordings: MZD's 4PM Liquid (15 modes), Polivoks LP/BP (+OD), SVF LP/BP/HP, Yellow Magic LP; five takes each. Not in the repository (public repo, volunteer's files).
Method: `docs/filters/tools/mzd-full/gap.py` (takes 1-3: whistle pitch and level at cutoff 100/80/60/40 and resonance 63/59/55/51, open saw level; levels relative to the LP4 open saw of the same session, so recording gain cancels). Points where both hardware and model are silent are skipped. Level accuracy = 10^(-|dB|/20).

## 4PM Liquid, worst error over the measured points
| Mode | Before | After |
|---|---|---|
| LP4 | 0.31 dB (96.5 %), 1.9 c | unchanged |
| LP3, LP1, HP1, HP2, HP3, NOTCH, PHASER | no whistle at all (hardware: 1668 Hz at cutoff 80, resonance 63) | whistle within about 20 cents; level 1.8-9 dB worst (see below) |
| LP2 | 5.04 dB (56 %) | 0.35 dB (96.1 %) |
| BP2 | 5.39 dB (54 %) | 0.66 dB (92.7 %) |
| HP2+LP1 | 2.18 dB (78 %) | 0.29 dB (96.7 %) |
| PHASER+LP1 | 3.15 dB (70 %) | 0.45 dB (95.0 %) |
| BP4 | 2.23 dB (77 %, open saw only; whistle 0.24 dB) | unchanged |
| HP3+LP1 | 0.57 dB (93.6 %) | unchanged |
| NOTCH+LP1 | 13.9 dB: hardware notch removes the whistle fundamental (H3 dominates); model's notch is shallow | open |

Changes: (1) the SLP first cell (C21 path) pole ratio 22 -> 5 and a cell gain of 1.03 (`AMBIKA_4PM_FAST_RATIO`, `AMBIKA_4PM_FAST_GAIN`): with 22 the 3-cell loop never reached onset. Ratio 5 reads as C21 plus about 34 pF stray; the gain is fitted. Ratio near 5.5-8 would put pitch exact but then the loop stays below onset, so this is a compromise: pitch -12 to -23 cents, whistle level -1.8 to +5.8 dB. (2) Output trims of the four mixes above (uniform offsets, whistle and saw agree).

## Not fitted, and why
- SVF, Polivoks, Yellow Magic: Shruthi boards, not Ambika cards. phaos decided (2026-12-06) the plug-in keeps the Ambika cards only, so these takes are not used. (Measured once: the Shruthi SVF whistles about 480 cents above the Ambika SVF card and only at resonance 63.)

## Open
- NOTCH+LP1 notch depth; HP3 open-saw level (9 dB); the SLP-mode whistle level (mean +1 to +2.7 dB in LP3/LP1/NOTCH).
- Takes 4/5 (sweeps) not yet used for the non-LP4 modes.

Tests: engine_test (4PM linear-response reference now carries the fitted ratio, gain and trims) and note_level_test (LP3 resonance-63 spread limit 8 dB: the whistle stops at low cutoff, as on the card) pass.
AVX2 batch path carries the same gain; ambika_analog_batch_test passes on an AVX2 Linux build.
