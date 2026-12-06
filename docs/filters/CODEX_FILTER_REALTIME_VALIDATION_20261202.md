# SVF/SMR4 realtime validation and solver focus — 2026-12-02

## Result

Fresh isolated Release build on AMD Ryzen 5 PRO 5650U (6 cores/12 logical processors). Production filter, SRC, engine, CMake and installed VST3 hashes matched before/after. No installation, preset edits, production tuning or 4P work. Only evidence and analysis files added.

### Latency

96 impulse tests (16 input phases × 2 OS × 3 host rates), reset repeatability and engine declared integer latency passed. SRC output energy centroid within 0.1 output sample of expected fractional delay; peak within 0.51 sample. Declared host delays:
44.1 kHz: 71/71 (2x/4x); 48 kHz: 40/40; 96 kHz: 55/44. In ms: 1.610/1.610, 0.833/0.833, 0.573/0.458.
PluginProcessor.cpp calls setLatencySamples from engine in two paths (source inspection); DAW-level VST3 compensation not independently tested. This tests SRC group delay, not full synth note onset (analog dynamics and firmware block timing are distinct).

### Realtime

Pinned to logical processor mask 1, normal thread priority, warmed state, 64/256 frame blocks, 1/6 voices, ordinary and stress patches, SVF LP and both SMR4 taps, 44.1/48/96 kHz, 2x/4x; direct output tests for six voices at 64 frames. Active voice count and finite nonzero signal checked. Percentages are wall time / audio block deadline, not whole machine CPU.

Initial matrix: 180 cases, 124,404 timed blocks, 163 deadline overruns. Highest single-case median 28.59% (six SMR24 direct at 96k/2x); highest p99 239.96%. One-voice highest median 9.68%. Some large stalls coincided with other analysis activity; cannot assign cause from wall-time only.

Targeted repeat: three repeats of 12 cases, 3 s rendered audio per case, six voices at 64 frames (SMR12/44.1k/4x, SMR24/96k/2x, SMR24/48k/4x, ordinary/stress and main/direct), with no deliberate simultaneous analysis computation. 105,804 timed blocks, 2 deadline misses, both SMR24/48k/4x main. Maximum case median 12.74%; max case p99 20.33%; largest single block 291.07%. All other repeated case blocks met deadlines. Initial extreme tails did not reproduce consistently; scheduling/thermal/background load not controlled or proven. No guarantee for loaded DAW sessions. This is current performance, not controlled old/new CPU delta.

### SVF solver alias

Order-tracked survey of 480 raw SVF spectra (all modes, both output rates, CV216–255, two DC stimuli, R252) identified 1,296 frequency-coincident odd harmonic fold candidates; matches alone do not prove attribution. Strongest LP/HP candidate at CV254: 16,769.12 Hz, -49.45/-49.44 dBFS, 17th harmonic folded at native*8; CV250: 15,264.68 Hz, -53.03 dBFS LP, 19th harmonic; CV255: 13,551.59 Hz, -53.12 dBFS LP, 15th harmonic.
Fresh focused 8/16/32/64x reference runs for CV250,254,255, R252, DAC128, all SVF modes: 9 targeted cases, 36 reference groups passed; old-frequency peaks absent from retained ranks or at least 20 dB lower at higher rates. Frequency tracking and crossing of solver Nyquist support numerical attribution. Missing peak is not proof of zero amplitude.
CV255 LP strongest sub-19k line: -53.119 (8x), -82.037 (16x), -103.092 (32x), -119.774 dBFS (64x). Carrier 20,011.594 to 19,963.252 Hz (-4.187 cents), level +5.165 to +4.611 dBFS (-0.554 dB). Solver rate increases are not neutral; no production change. The current focus does not validate a physical diode I/V or capacitance model.

## Evidence

Build directory: plugin/build/cpu-10-four-voice/filter-realtime-validation-20261202.
Source: realtime_probe.cc, realtime_repeat.cc, solver_focus.cc, copied review_render.cc, CMakeLists.txt. Build logs: configure.log, build.log, followup-build.log. Results: latency.csv, cpu.csv, cpu-repeat-0.csv through cpu-repeat-2.csv, realtime.log, repeat.log, svf-fold-candidates.csv, svf-carriers.csv, svf-rate-convergence.csv, spot-spectra.csv, spot-check.csv, solver-focus-summary.csv, solver-focus-check.log, hashes-before.txt, hashes-after.txt, status-before.txt, status-after.txt.
Reusable scripts under docs/filters/tools: codex_svf_fold_order_tracking_20261202.mjs and codex_solver_focus_check_20261202.mjs. Rebuild console targets realtime_probe, realtime_repeat, solver_focus in the above isolated directory; run solver_focus.exe spot; execute the scripts against live sweep and focused evidence respectively. Do not overwrite archived baseline.

## Decision

Retain production models. SRC latency and normal realtime headroom are supported by tests; tail risk remains. The SVF solver defect is confirmed at adjacent bytes as well as CV255, but a correction needs a controlled candidate test (carrier fidelity, waveform, aliases, CPU, switching boundaries) and physical hardware capture before changing analog-model tuning. SMR4 hardware threshold remains unmeasured. Prioritize physical captures per section 7 of CODEX_FILTER_ACCURACY_REVIEW.md; no speculative changes.
