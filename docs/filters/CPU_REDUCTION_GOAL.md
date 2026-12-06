# Shambika CPU reduction goal

## Goal

Cut Shambika's warmed six-voice realtime render cost by at least **50%** from the frozen pre-optimization baseline, across the representative filter and host-rate matrix, while preserving preset behavior and measured hardware-filter parity.

“Cost” means render time as a percentage of each host audio block's deadline, measured on the same machine, build configuration, affinity and load conditions for baseline and candidate.

## Acceptance criteria

1. On the complete matrix below, the geometric mean of six-voice median block cost is at most **50% of baseline**.
2. No individual matrix cell's median regresses by more than **5%** from baseline. The worst p99 block cost is reduced by at least **30%** and remains below **50% of the block deadline**.
3. Three 30-second repetitions per stress condition complete with no audio-block deadline misses. Record median, p95, p99, maximum and miss count.
4. Existing SRC and engine regressions pass. Require sample-exact output where the implementation is intended to preserve arithmetic; for algorithmic changes, publish quantified audio differences and show no degradation against available physical-card evidence. Do not relax accepted filter tolerances or change filter tuning to meet the CPU target.
5. Preset schemas, parameter IDs, reported latency, and realtime thread-safety remain unchanged. No allocation or blocking operation is introduced on the audio thread.

## Benchmark matrix

Use six active voices and measure the warmed engine under these dimensions:

- Filter paths: SVF LP, BP and HP; SMR4 12 dB and 24 dB.
- Engine rates: 2x and 4x.
- Host rates: 44.1, 48 and 96 kHz.
- Host blocks: 64 and 256 frames.
- Patch activity: ordinary and high-resonance stress patches.
- Routing: main stereo mix; direct voice outputs for the stress paths.

Run matched baseline and candidate builds, pin the render thread consistently, keep background load controlled, and retain the raw block timings. Include a one-voice reference to identify changes whose benefit appears only under polyphony.

## Frozen starting evidence

The baseline for the currently completed focused SRC work is the Dec 2 pre-change source (`resampler.cc` SHA-256 `4D21FBB0DED4B7AA8991DE7F75477F4BF36CC97218AD5395795CFB8C8E76B39E`) and its three-run six-voice SMR4 timing set in `plugin/build/cpu-10-four-voice/filter-realtime-validation-20261202/cpu-repeat-0.csv` through `cpu-repeat-2.csv`.

The Dec 3 SRC specialization reduced median cost by 0.7–5.6% across its 12 focused cells while passing exact SRC stream/tone checks and latency validation. This is recorded in `docs/filters/CODEX_FILTER_CPU_OPTIMIZATION_20261203.md`; it is an initial gain, not completion of the 50% goal. Freeze a complete SVF/SMR4 matrix baseline before further production optimizations.

## Priority

Profile the six-voice engine first, separating voice-card DSP, analog filter processing, mixing, and host SRC. Optimize the dominant measured path in isolated candidates. Keep filter-model accuracy and hardware-parity evidence as hard constraints; only CPU behavior should be the objective of this work.

## Dec 3 baseline and candidate checkpoint

The full 240-cell six-voice baseline and stage profile are documented in `CODEX_FILTER_CPU_BASELINE_20261203.md`. The baseline geometric mean is 5.921% of each block deadline. Analog filter processing accounts for 62.73% of profiled time, so filter DSP is the first optimization target. The first isolated SMR4 reciprocal candidate regressed 5.49% overall and changed full-engine spectral output; it was rejected without modifying production source. The baseline's short runs freeze comparison data; final acceptance still requires controlled 30-second stress runs.

## Dec 3 continuation checkpoint

See CODEX_CPU_OPTIMIZATION_CONTINUATION_20261203.md for the current integrated exact AVX2 dispatch, six-voice plain 4P, SRC stereo sharing and register-resident oversampled solver, backed up and tested in isolated candidates. Direct analog geomean savings 42.9% overall, 55.9% steady, 26.0% simultaneously moving controls; plain 4P 67.2% filter reduction and 55.5% earlier end-to-end render reduction. Whole plugin acceptance remains open; retain the frozen baseline and exactness gates.
