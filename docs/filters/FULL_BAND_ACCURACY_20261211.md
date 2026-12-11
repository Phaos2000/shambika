# Full-band filter accuracy (2026-12-11, cloud)

Goal (phaos, next version): filter accuracy across the whole audio band.

## What can be measured

No recording of a real Ambika SVF, 4P or SMR4 card exists (MZD's set is all
Shruthi boards; the online Ambika MP3s are lossy demos with unknown settings,
see CODEX_ONLINE_HARDWARE_FORENSICS_20261202.md). So this pass measures the
plug-in against its own circuit equations run at a 16x finer step
(1.25 MHz, one solver step, no decimator), with the same 39.2 kHz DAC hold.
That is the part of "accuracy" software alone can improve. Card-to-card
spread (cutoff position, onset, level) still needs a real card.

Tools: `plugin/tests/full_band_render.cc` (one card at any internal rate) and
`docs/filters/tools/full-band/` (`fullband.py linear`, `whistle.py`,
`spur.py`; set FULL_BAND_RENDER to the built renderer).

## Findings before the change

| Item | Result |
|---|---|
| Linear response, 20 Hz-19.5 kHz, all cards/modes, cutoff 0-240, resonance up to just below onset | worst 0.38 dB (SVF LP), 0.22 dB (4P, SMR4), all at the top of the band |
| Cause of the ladder error | the 24 kHz Butterworth decimator: -0.14 dB at 19.5 kHz, -0.21 dB at 20 kHz, on every card and setting |
| SVF residual | trapezoidal integrators at 313.6 kHz compress the frequency axis 1.3 % at 19.5 kHz: up to 0.23 dB on a steep skirt above 14 kHz |
| Whistle pitch (resonance 63) | within 0.75 cents of the reference up to cutoff 127 (SVF +0.75, 4P -0.28, SMR4 -0.18) |
| Whistle level near 20 kHz | -0.2 to -0.3 dB at 20 kHz, -1.7 dB at 23 kHz (decimator) |
| 4P whistle aliasing | non-harmonic lines up to -62 dBc at cutoff 120-127, resonance 59-63 (reference: -150 dBc). From the first-stage clamp at the 313.6 kHz core; two solver steps per core sample bring it to -93 dBc |
| SVF and SMR4 aliasing | -94 dBc or lower |

## Change

Decimator: 6th-order elliptic (3 biquads) instead of 8th-order Butterworth
(4 biquads). Flat within +/-0.003 dB to 20.5 kHz, at most -89 dB from
58.4 kHz (the Butterworth reached only -69 dB there). Numerators stay
symmetric, so the SSE/AVX2 paths are unchanged.

| Measure | Before | After |
|---|---|---|
| Linear worst, 4P | 0.22 dB | 0.075 dB |
| Linear worst, SMR4 / SMR4 2-pole | 0.22 / 0.23 dB | 0.083 / 0.085 dB |
| Linear worst, SVF LP / BP | 0.38 / 0.31 dB | 0.23 / 0.17 dB (the rest is the warping above) |
| Whistle level at 20 kHz (SVF, 4P) | -0.30 / -0.17 dB | -0.08 / +0.05 dB |
| Analog CPU per voice, scalar, cloud VM (SVF / 4P / SMR4) | 0.68 / 2.09 / 4.67 % | 0.65 / 2.02 / 4.56 % |

New ctest gate `ambika_full_band_accuracy` (100 Hz-19.5 kHz, ladders 0.10 dB,
SVF 0.30 dB): the old decimator fails it, the new one passes (worst 0.14 dB).
All 20 engine suites pass with the pair law on and off; the scalar/AVX2
batch test stays sample-exact.

## Not done (options)

- 4P whistle aliasing (-62 dBc at the top): two solver steps per core sample
  for the 4P while it whistles above about cutoff 112. Costs up to 2x 4P CPU
  in that range; against the CPU goal, so left for phaos.
- SVF warping above 14 kHz (0.23 dB): only a faster SVF core removes it.
- Do not lower the core rate: both residuals grow about 4x at half rate.
- Real gains beyond this need a recording of a real Ambika card
  (HARDWARE_TEST_PROTOCOL.md).
