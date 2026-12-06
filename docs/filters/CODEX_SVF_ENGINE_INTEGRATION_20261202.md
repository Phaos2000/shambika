# Fixed 16x SVF core — isolated engine integration, 2026-12-02

## Decision
Candidate passes numerical, engine and schematic regression checks, but do not merge or install yet. Hardware-dependent nonlinear response remains uncalibrated; realtime tails need controlled repeat verification. No production tuning changes, no changes to SMR4 or separate 4P.

## Implementation
Two independent source copies under plugin/build/cpu-10-four-voice/svf-engine-integration-20261202/{baseline,candidate}. Only candidate ambika_filters.h differs in filter logic: ConfigureCoreRate selects 2*kCoreRate for SVF, existing kCoreRate for other cards; recomputes inner steps, step, decimator and smoothing on Init/SetCard, with existing state reset semantics. No runtime adaptive rate switching or parameter changes. Initial candidate compilation needed <algorithm> for std::max; fixed isolated copy. Build uses current firmware sources, console only.

## Results
- Both builds: engine_test 0 failures, analog_batch_test 21,168,000 sample-exact comparisons. Both signed SVF/SMR4 schematic tests pass 304 cases; both reference tests exit 0.
- 18 scenarios each (3 host rates, 2 output oversampling modes, all SVF/all SMR4/mixed), 7 stages including patch/mode and pitch bend changes, card changes, oversampling change, all sound off and retrigger. Exact 64 vs 257 host-block partition output per build. Controls and declared latency CSV byte-identical between builds. 2,998,272 expected unchanged SMR4 stereo direct-output samples bit-identical; switched voice prior SRC history excluded until reinit. 366 of 756 voice/stages identical, 390 changed.
- 54 steady normal-resonance SVF channel comparisons, best integer lag zero in every case, min correlation 0.9999977486, max relative RMS difference 0.002122, max absolute RMS delta 0.0002401 dB. No gain fitting. Not a complete nonlinear transient waveform acceptance.
- Full-engine silent oscillator stimulus CV254/R252, all SVF modes, 44.1/48/96k, 2x/4x: 18 matched pairs. Direct windowed projection at 16769.1246 Hz falls by 84.59–95.93 dB; representative LP 44.1k/2x -66.268 to -152.640 dBFS. Carrier scan 1 Hz grid, observed pitch change -2.049 cents, level delta -0.228 to -0.238 dB. These are finite-window projections at a known fold location, not overall noise or alias floor.
- 72 full-engine benchmark configurations per variant; warmed 6 voices, 64-frame host blocks, ordinary/stress, main/direct, all SVF/all SMR4/mixed, both modes and 3 host rates. Median matched-case ratio (upper middle) all SVF 1.366, mixed 1.147, all SMR4 1.001. Largest candidate case median 14.835% block deadline. Candidate 5 mixed-card deadline overruns; baseline 2 all-SVF overruns. Single logical CPU affinity, normal priority; no controlled DAW load or isolated scheduling, not a hard realtime guarantee.
- Production filter header, SRC, engine, CMake and installed VST3 hashes match before/after. Status diff shows unrelated new untracked plugin/source/MidiSlotMenu.h, not authored by this task; untouched. No presets accessed.

## Evidence
Isolated directory above: baseline and candidate integration_probe.cc, engine_fold_probe.cc, integration-audio.bin, integration-controls.csv, integration-cpu.csv, engine-fold.csv, build/test logs; parent comparison.log, steady-wave-comparison.csv, cpu-comparison.csv, engine-fold-comparison.csv, hashes-before/after.txt and status-before/after.txt. Comparator docs/filters/tools/codex_svf_engine_compare_20261202.mjs. Candidate source remains isolated. To rerun console targets use cmake --build build --config Release --target integration_probe engine_fold_probe ambika_engine_test ambika_analog_batch_test ambika_filter_bench, run executables from variant source directories (new evidence output directories recommended), then comparator.

## Remaining
Controlled mixed-card callback timing repeat, especially tail behavior; broader nonlinear modulation/near-onset and full transient comparison; physical capture per section 7 of CODEX_FILTER_ACCURACY_REVIEW.md. No production merge absent hardware-dependent acceptance. SMR4 physical stability threshold remains unknown.
