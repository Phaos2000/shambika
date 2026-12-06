# Live SVF/SMR4 regression and SRC revalidation — 2026-12-02

## Result

Current production source was rebuilt in an isolated console-only harness. No production filter or converter source was edited by this task; no VST3 was built or installed. The archive was left intact. No calibrated physical card was available, so the numerical conclusions are not hardware certification.

- Fresh baseline: 445 pre-SRC spectral groups identical to the independent review (CSV spectral values, not a claim of sample-exact raw arrays).
- Four native-byte fixtures identical; 70 isolated card cases exact instrumented/production equality; 90 end-to-end engine cases retain MIDI/CV/VCA/voice controls.
- 87 SRC injected-tone cases regenerated; tested passband points through 20 kHz meet 0.1 dB and tested above-host-Nyquist points meet -80 dBFS.
- 800 expanded production cases: all 40 cutoff bytes CV216–255, R252, DAC128/124, SVF LP/BP/HP and SMR4 12/24, production 2x/4x.
- 2,400 corresponding host spectra at 44.1/48/96 kHz. Full sweep retains raw, naive stride, decimator, host measurements and carrier summary.
- 21,168,000 fresh scalar/SIMD sample-exact comparisons pass.
- 24/24 live regression groups pass, including two full-engine SRC reflection/carrier assertions.
- Before/after source and installed-binary hashes equal; status comparison during build/render has no changes. New analysis files only.

## SRC findings

4x injected tones: 19.5 kHz at 44.1 kHz changes -4.23 to ~0 dB; 22.5 kHz at 44.1 kHz folds at -43.02 to -96.61 dBFS; 25 kHz at 48 kHz folds at -59.98 to -95.23 dBFS; 49 kHz at 96 kHz folds at -44.86 to -93.27 dBFS. At 44.1 kHz the 49 kHz probe instead rises from -133.17 to -126.55 dBFS (still very low). Improvements are not universal at every probe.

SMR4 12 dB, actual no-oscillator engine patch CV254/R252: host 48 kHz reflection near 23,861.49 Hz drops from -60.34 to -116.30 dBFS (2x) and -59.44 to -116.30 dBFS (4x). Genuine 24,138.51 Hz carrier at 96 kHz remains -24.33 dBFS to displayed precision for both modes. At 44.1 kHz the prior 21,394.12 Hz held-sine SMR4 mirrors are absent from retained peaks, not proven zero.

## Scope and limits

The previous SRC change was already present before this work. The present work measures it; does not claim authorship of the SRC change. The upstream SVF solver fold around 13.552 kHz remains in the raw model. Hardware-dependent tuning is unchanged. The full byte sweep is a production-path DC stress sweep, not a full high-rate reference or multi-resonance/multi-stimulus sweep. High-rate 8/16/32/64x references remain in the original regenerated matrix. Peak-rank output cannot prove an unretained line is absent. The sweep-carrier summary is descriptive; a peak near a folded frequency is not automatically attributable to the SRC when a pre-SRC same-frequency component exists. Physical component measurements, independent end-to-end latency and six-voice CPU benchmarking remain open.

## Reproduce

Project root: D:\000 software projects\eureka-vst (ambika-parity).
Archive: plugin/build/cpu-10-four-voice/codex-filter-accuracy-review-20261202.
Fresh isolated harness and data: plugin/build/cpu-10-four-voice/filter-regression-live-20261202.
The fresh harness copies the review CMakeLists and render code, expanding Spot to every CV216–255 for all five configurations; only production paths are swept. From the fresh directory:

    cmake -S . -B build -G 'Visual Studio 18 2026' -A x64
    cmake --build build --config Release --target review_render ambika_analog_batch_test --parallel 8
    .\build\Release\review_render.exe
    .\build\Release\review_render.exe spot
    .\build\production\Release\ambika_analog_batch_test.exe

From the project root:

    $base = '.\plugin\build\cpu-10-four-voice'
    node .\docs\filters\tools\codex_live_regression_20261202.mjs "$base\codex-filter-accuracy-review-20261202" "$base\filter-regression-live-20261202"

Use a separate fresh output directory if retaining existing evidence. The older stage regression script targets the archived SRC response, not the new converter. Review live-regression.log, scalar-simd.log, hashes-before.txt, hashes-after.txt, spot-check.csv, spot-spectra.csv, sweep-carrier-summary.csv, converter-tones.csv and engine-controls.csv.

## Decision

Keep the calibrated-hardware-dependent SVF/SMR4 tuning unchanged. Numerical SRC improvements are verified in the tested conditions. Priority next: latency and six-voice cost verification of the longer SRC kernel, followed by physical capture per section 7 of CODEX_FILTER_ACCURACY_REVIEW.md. No 4P work.
