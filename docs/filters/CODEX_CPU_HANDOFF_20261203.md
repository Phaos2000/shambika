# Shambika CPU optimization handoff — 2026-12-03

## Mission
Keep attacking CPU relentlessly: halve filter CPU at minimum (more whenever possible), and aggressively optimize the whole plugin. Work directly on the Windows repo D:\000 software projects\eureka-vst (branch ambika-parity, starting HEAD 93637d3). The working tree contains substantial legitimate unrelated edits, including untracked files. DO NOT reset, stash, clean, or blindly replace files. Physical hardware parity/measurements are paused. Preserve DSP circuit equations, tuned constants, optional filter modes, latency, oversampling, automatable parameters, routing, real-time/offline behavior and older-CPU compatibility. Prefer sample-bit-exact optimizations; do not silently trade sound quality for CPU. No commits/push/install have been performed.

Read docs/filters/CPU_REDUCTION_GOAL.md, CODEX_FILTER_CPU_BASELINE_20261203.md and CODEX_CPU_OPTIMIZATION_CONTINUATION_20261203.md first. The latter has exact benchmark descriptions, artifact paths, and list of integrated files.

## Fully integrated in the canonical source
1. Runtime guarded AVX2 six-voice SVF and SMR4 with separate AVX2 TU; CPUID OSXSAVE, XCR0 and AVX2 checks; ordinary SSE/scalar fallback. 720/720 exact hashes.
2. AVX2 SRC 8 taps, preserves original four-lane accumulation ordering; combined initial cycle saving 21.5% vs frozen baseline on 90 paired runs.
3. True plain LP4 4P six-voice AVX2 solver, exact inverting equations; remaining extra modes and partially occupied banks retain scalar fallback. 55.5% end-to-end render savings vs pre-4P optimized build, 144/144 exact.
4. Settled pan gains reused; stereo SRC shares identical history convolution only when full tap window proven identical; disconnected direct bus advances without convolution; 7.23% additional cycle saving on 180/180 exact paired render cases.
5. Register-resident six-voice analog solver over held-DAC output spans (2x/4x), maintains per-output noise and filter states. Integrated after 216/216 exact full-render paired comparisons over 72 cells, combined span/pan improvement 14.61% vs pre-span 4P engine, zero cells >5% slower. 28,224,000 analog sample-exact comparisons and 90 SRC tone cases passed.

Canonical engine tests: 8/8 with AVX2 enabled AND 8/8 with AMBIKA_ENABLE_AVX2_BATCH=OFF, including note-level, schematic/reference, wave sequence and analog/SRC tests. Logs in work/cpu-avx2-integration-20261203/final-engine-ctest.log and final-noavx-ctest.log. Backups in original, before-4p, before-pan-stereo, before-span (only intended files). No installed VST3/standalone replaced.

Isolated analog six-voice savings vs frozen starting source, geometric mean:
SVF LP 31.9%, BP 37.0%, HP 32.3%, SMR4 12dB 38.6%, 24dB 40.6%, plain 4P 67.2%. Overall analog path 42.9%; steady controls 55.9%; simultaneously moving cutoff/resonance/VCA with tuned whistle and level match enabled 26.0%. 288/288 paired analog hash comparisons. Single voice ratio ~0.984. Dynamic CV work remains the main gap; 50% whole-plugin target NOT accepted yet. Sporadic wall deadline misses under uncontrolled workstation load mean sustained stress gate remains pending.

## First action: finish the coefficient candidate
A separate exact experiment in plugin/build/cpu-10-four-voice/cpu-coeff-dependencies-20261203 is already compiled, never merged. Desktop Commander launched PowerShell PID 16060 (no need to rely on that session in Codex). It runs analog_batch, SRC, then 96 cells x3 comparing current span source vs dependency-cached coefficients. Original control is cpu-avx2-span-six-20261203. Inspect candidate analog-batch.log, src-accuracy.log, perf-results/comparison.csv and summary.csv; dynamic=0 steady, 1 both cutoff/res, 2 cutoff only, 3 resonance only. Includes 1/6 voices, 2x/4x, all six card paths, enabled whistle/match during modulation. Test exact 288/288 and per-cell cycle ratio <=1.05, check whether performance is worthwhile. Candidate only changes engine/ambika_filters.h: split Slew result and only recompute cutoff hz/tan or damping/loop gain when relevant; retain full setter refreshes; tuned ladder whistle depends on BOTH cutoff and resonance; SMR level match depends on both, SVF/4P match on resonance. If worthwhile, clean indentation, verify canonical header hash equals span snapshot pre-change, back up to work/cpu-avx2-integration-20261203/before-coeff, copy only header, touch timestamp, rerun canonical tests. If regression/weak gain, discard candidate only, not unrelated changes.

## Next: honest full matrix, then plugin callback and stress
Frozen baseline 240 cells SVF LP/BP/HP, SMR4 12/24, 2x/4x, 44.1/48/96 kHz, 64/256 blocks, normal/stress, main/direct. Add 4P's 48 cells as separately tracked extension. Baseline geomean 5.921% deadline; analog share 62.73%, SRC 23.74%, digital 8.65%, mix 4.41%, push .47%. Original regression requires <=50% geomean, no cell >5% slower, worst p99 down >=30%, 3x30s stress without misses. Use pinned same-core QueryThreadCycleTime paired/interleaved timing (alternating A/B order, 3 repeats, no concurrent compilation/testing), also record wall median/p99 and misses. No co-running benchmarks. Do not claim acceptance from unrelated historical unpaired timing.
- Harness: plugin/build/cpu-10-four-voice/cpu-avx2-span-six-20261203/paired_bench.cc. EXE args: cell_index repeat output.csv. 0..239 baseline cards; 240..287 plain 4P. Exact audio hash in CSV, median_cycles, p99_pct, overruns. Candidate exe in span/build/Release/paired_bench.exe includes all integrated changes. If coefficient integrated, build its paired_bench target instead.
- Frozen control exe: plugin/build/cpu-10-four-voice/cpu-candidate-fixed-loop-20261203/matched-baseline/build/Release/paired_bench.exe. For 4P compare cpu-avx2-4p-20261203/matched-control/build/Release/paired_bench.exe (pre-4P optimized control; clearly distinguish reference). Record raw CSV for each 288x3 pair, aggregate median of each cell ratio and geomean; check all exact. Extend 30-second stress harness (paired_bench/realtime_repeat) for worst cases, controlled machine, retain exact hashes and report misses honestly.
- Build actual VST3/Standalone and host test, NEVER overwrite installed plugin:
  cmake -S plugin -B work/cpu-avx2-integration-20261203/build-host -G "Visual Studio 18 2026" -A x64 -DAMBIKA_BUILD_PLUGIN=ON -DBUILD_TESTING=ON -DAMBIKA_TEST_ISOLATED_PATHS=ON "-DAMBIKA_TEST_DATA_ROOT=D:/000 software projects/eureka-vst/work/cpu-avx2-integration-20261203/test-root"
  cmake --build work/cpu-avx2-integration-20261203/build-host --config Release --target AmbikaPlugin_VST3 AmbikaPlugin_Standalone ambika_plugin_host_test --parallel 2
  ctest --test-dir work/cpu-avx2-integration-20261203/build-host -C Release -R "ambika_vst3_" --output-on-failure
  Also run ambika_plugin_host_test and appropriate wave-sequence/preset tests as needed. COPY_PLUGIN_AFTER_BUILD FALSE. Existing test accepts --src-check (measures 18 six-voice cases; excludes 4P currently), --instance-stress, --offline-program-check, --soak seconds. Build in isolation, respect user's settings, no install.

## Whole-plugin and remaining filter attack points
- Host processor captureRenderParameters (PluginProcessor.cpp:978) captures atomic parameter arrays every block and checks renderParameterEpoch transaction. Do NOT bypass epoch checks, prepared/offline host frame merge or sample-offset automation. applyParameters (1035) iterates six part parameter arrays, calls GetParameter and toEngineValue for each even unchanged. Candidate: preallocate parallel appliedRawValues in constructor next to appliedValues (line 316); in loop (~1106), skip conversion only if applied[i] != INT_MIN AND raw[i] == cachedRaw[i]; otherwise update cached raw, perform original conversion and application; keep prepareToPlay applied INT_MIN invalidation intact. No locks/allocations in callback. Profile actual VST3 host 0/1/6 voices, 64/256/512 blocks, changed/unchanged automation; compare before/after exact audio, migration, preset/program, offline tests. Do not merge without measurable improvement and regressions passing. Later consider equivalent raw-array diff fast path, only with robust invalidation.
- Filter: extend SIMD batching to partial polyphony/mixed cards, 4P extras liquid/MS pole mix and soft clamp carefully, keep wobble/whacky exact scalar until independently optimized; profile one voice so no regressions; identify dynamic coefficient library exp2/tan/whistle and VCA costs. Avoid global /arch:AVX2, FMA changes or fast-math; preserve order and circuit tuning. Optimize SRC, digital generator, mixing, idle voice and GUI paint after profiling. Batch state across oversampling further only if exact and measured.
- Use git diff and SHA guards, preserve dirty tree. Copy-Item retains timestamps: explicitly touch replaced files before incremental MSBuild to avoid stale object linkage. On this workstation use CMake MSVC Visual Studio 18 2026; Python alias is nonfunctional, PowerShell/.NET is available. Avoid high build parallelism (4 for engine, 1-2 JUCE). Work artifacts are already in the repository; do not duplicate via ChatGPT library.

Continue autonomous optimization, not just recommendations. At each checkpoint update docs/filters/CODEX_CPU_OPTIMIZATION_CONTINUATION_20261203.md and keep the raw matched benchmarks. User requests lowest feasible CPU with no loss of model accuracy.

## Status at handoff
work/cpu-avx2-integration-20261203/final-engine-ctest.log:  | Total Test time (real) =  84.35 sec
work/cpu-avx2-integration-20261203/final-noavx-ctest.log:  | Total Test time (real) =  67.47 sec
plugin/build/cpu-10-four-voice/cpu-coeff-dependencies-20261203/analog-batch.log: PASS os=4 case=7 (silent hold and reactivation exercised) | PASS: 28224000 sample-exact comparisons
plugin/build/cpu-10-four-voice/cpu-coeff-dependencies-20261203/src-accuracy.log: 4x 96000Hz impulse 44 expected 44.064, streaming 24481 exact 1, silence 1 | SRC: 90 tone cases, max passband error 0.000dB, max stopband -93.265dBFS, max upsample image -93.316dBFS, 0 failures
Coefficient comparison rows at handoff: 288, exact 288
Coefficient summary complete: 96 cells; >5% slower 
1, 0: cycle ratio 1.00060202748849
6, 0: cycle ratio 0.998104783115102
1, 1: cycle ratio 1.00762324986119
6, 1: cycle ratio 1.01495355826259
1, 2: cycle ratio 0.978783112580413
6, 2: cycle ratio 0.947207074425501
1, 3: cycle ratio 0.906590748964334
6, 3: cycle ratio 0.846396809019282