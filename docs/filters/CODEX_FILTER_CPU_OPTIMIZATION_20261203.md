# Filter and SRC CPU optimization checkpoint — 2026-12-03

## Decision and change

The latest filter review left SVF/SMR4 circuit tuning unchanged pending calibrated physical captures. The open performance item was six-voice cost and latency for the longer host SRC kernel.

I changed only the SIMD convolution in `plugin/engine/resampler.cc`. Stereo and mono convolution now use separate SIMD loops, selected once before entering the tap loop. This removes the repeated `right != nullptr` branch from each vector iteration. Coefficient interpolation, multiply/add order, ring-buffer behavior, filter models, parameters, presets and latency reporting are unchanged. The sample results remain bit-identical in the SRC regression.

An earlier two-accumulator/unrolled SIMD experiment did not improve results and was rejected. Its source and timing outputs remain in the isolated evidence directory for comparison.

## Measurements

Three independent benchmark runs per version, each with three timed repetitions, compared the archived baseline with the candidate on the same machine and toolchain. The six-voice cases cover SMR4 12/24 dB taps, 2x/4x engine settings, host rates 44.1/48/96 kHz, ordinary and stress patches, and main mix or direct outputs. The CPU figure is render time as a percentage of the audio block deadline.

Across the 12 matched six-voice conditions, median block cost improved by 0.7–5.6% (median improvement 1.7%). Per-case p99 changes ranged from a 1.6% regression to an 8.3% improvement; most were within 2%. There was no consistent tail-latency regression, though this small focused matrix does not establish performance under a loaded DAW.

| Six-voice path | Median cost change, main mix | Median cost change, direct output |
|---|---:|---:|
| SMR4 12 dB, 4x, 44.1 kHz | -1.5% to -1.6% | -0.7% to -5.6% |
| SMR4 24 dB, 2x, 96 kHz | -1.8% to -2.1% | -3.8% to -4.6% |
| SMR4 24 dB, 4x, 48 kHz | -1.2% to -1.8% | -1.9% to -4.3% |

The SRC checks passed:

- 90 injected-tone cases across both engine rates and 44.1/48/96 kHz: exact channel/stream equality, finite output, passband error 0.000 dB to reported precision, worst stopband line -93.265 dBFS, worst upsample image -93.316 dBFS.
- 96 phased impulse cases: energy centroids within 0.1 output sample of expected fractional delay; engine latency declarations remained 71/71 samples at 44.1 kHz, 40/40 at 48 kHz, and 55/44 at 96 kHz for 2x/4x.
- Silence, reset, streaming chunk-size, ring-wrap, shared-kernel and reinitialization checks passed in the existing SRC regression.

## Reproduction and evidence

The clean comparison harness is `plugin/build/cpu-10-four-voice/cpu-optimization-20261203`. It builds a selective copy of the engine sources and does not install or modify the VST3. The tested candidate copy and working `plugin/engine/resampler.cc` have the same SHA-256: `A61B0E8FB8E7C0FABE0E1B59AA6656DF6B9A8D4CD6201A168F67914950D767BD`. The baseline copy matches the pre-change source hash `4D21FBB0DED4B7AA8991DE7F75477F4BF36CC97218AD5395795CFB8C8E76B39E` recorded in the Dec 2 realtime validation.

From the harness directory:

```powershell
cmake -S . -B build -G 'Visual Studio 18 2026' -A x64
cmake --build build --config Release --target realtime_repeat src_accuracy realtime_probe --parallel 8
.\build\Release\realtime_repeat.exe
.\build\Release\src_accuracy.exe
.\build\Release\realtime_probe.exe latency
```

The harness keeps baseline and candidate CSVs, logs, source copies and build files in that directory. The baseline is the archived three-run matrix at `plugin/build/cpu-10-four-voice/filter-realtime-validation-20261202/cpu-repeat-0.csv` through `cpu-repeat-2.csv`. Candidate outputs are `cpu-repeat-0.csv` through `cpu-repeat-2.csv`, `src-accuracy.log`, and `latency-run.log` in the new directory.

## Limits and next step

This optimization is a small SRC CPU reduction; the engine's filter processing remains the larger cost in the tested six-voice workloads. Timing was measured on an otherwise uncontrolled workstation with thread affinity, so small differences should be treated as directional. The audio regression is sample exact, and SRC output/latency behavior is preserved. No calibrated hardware comparison or filter-model change is part of this checkpoint.

Next, profile a full six-voice matrix that includes SVF and the highest-cost SMR4 paths across host rates and block sizes, then target the measured filter-side hot path. Keep circuit behavior fixed and require a matched realtime benchmark plus existing audio regressions for each candidate. Physical parity work resumes when calibrated card captures are available.
