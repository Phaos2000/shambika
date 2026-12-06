# Realtime CPU baseline and first candidate - 2026-12-03

## Goal

Reduce warmed six-voice realtime CPU cost by at least 50%, preserving filter accuracy, preset behavior, latency reporting, and audio-thread safety. The existing SRC specialization is included in this baseline; the 50% target is measured from this complete baseline.

## Frozen baseline

The full baseline is the current `ambika-parity` working engine snapshot, including the unrelated working-tree state present when captured. No repository source was reset, stashed, or overwritten. The benchmark source and generated build are isolated under `plugin/build/cpu-10-four-voice/cpu-baseline-full-20261203`; `source-tree-sha256.txt` records all 740 copied source-file hashes. The source copy's engine-file hashes are also listed in `engine-source-sha256.txt`.

- Matrix: 240 cells = SVF LP/BP/HP and SMR4 12/24 dB; 2x/4x; 44.1/48/96 kHz; 64/256 frames; ordinary/stress patches; main/direct routes.
- Voices: six active voices in every measured cell.
- Repetitions: three independent passes per cell, with one second of host audio per pass and a quarter-second warm-up.
- Build: Release, Visual Studio 18 2026, MSVC 19.51, Windows SDK 10.0.26100.0, x64; render thread pinned to affinity mask 1.
- Load: workstation background load was not controlled. Baseline and candidate used the same machine and procedure; small per-cell changes are noisy.
- Raw results: `cpu-repeat-0.csv` through `cpu-repeat-2.csv`; cross-run per-cell medians: `baseline-summary.csv`.

The geometric mean of cross-run median block costs is **5.921% of the block deadline**. Maximum cross-run median is 14.805%; maximum per-cell median p99 across the three runs is 19.8%. No measured block exceeded its deadline. These short runs freeze a complete comparison baseline; the final acceptance still requires 30-second stress runs and controlled background load.

## Profile findings

A separate isolated copy adds stage timers around the engine's digital voicecard pass, analog filter batch, pan/mix, resampler pushes, and host-output resampling. Across the full matrix, the measured time split was:

| Stage | Share |
|---|---:|
| Analog filter processing | 62.73% |
| Host output resampling and pop | 23.74% |
| Digital voicecard processing | 8.65% |
| Pan and mix | 4.41% |
| Resampler pushes | 0.47% |

Analog filters account for about 72.9% of the measured SMR4 cases and 50.4-51.2% of SVF cases. This makes filter DSP the first optimization target; the profile itself changes no production code. Per-cell stage measurements are in `plugin/build/cpu-10-four-voice/cpu-profile-20261203/cpu-profile-repeat-0.csv` through `cpu-profile-repeat-2.csv`.

## First isolated candidate: rejected

The candidate replaced SIMD division in the SMR4 batch filter with reciprocal approximation plus one Newton refinement. It was built and measured separately under `plugin/build/cpu-10-four-voice/cpu-candidate-reciprocal-20261203`.

- It was **5.49% slower overall by geometric mean** across the 240 cells; 115 cells regressed by more than 5%, while 5 improved by more than 5%.
- It changed full-engine spectral output: maximum absolute sample difference in the review renders was 2.98e-8; maximum reported spectral dB difference was 0.348 dB. The 70 focused core checks remained exact, but that did not establish full-engine parity.
- No candidate code was copied into the working engine.

Raw candidate timings and the baseline comparison are in the candidate directory (`cpu-repeat-*.csv`, `comparison.csv`). The filter review artifacts are `core-check.csv`, `spectra.csv`, `engine-controls.csv`, and `converter-tones.csv` in the baseline and candidate directories.

## Next work

Keep filter equations and presets fixed. Use the analog-stage profile to select an optimization with an exact or tightly bounded arithmetic path, then compare isolated candidate timings against this baseline and run filter, preset, latency, and thread-safety regressions. The 50% acceptance matrix and 30-second stress requirements remain unchanged in `CPU_REDUCTION_GOAL.md`.

Profile limitation: stage timers were compiled only into the isolated profiling copy, not the frozen timing build or production engine. Treat the stage split as a hotspot guide; use the uninstrumented baseline and candidate CSVs for performance comparisons.
