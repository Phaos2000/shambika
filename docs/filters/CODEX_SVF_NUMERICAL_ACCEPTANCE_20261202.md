# SVF numerical acceptance and remaining release gates — 2026-12-02

## Result and decision

Retain fixed 16x SVF core as isolated candidate. Numerical accuracy improves at high resonance, but uncontrolled callback tails and unknown physical waveform prevent unconditional release acceptance. Do not install or merge. No production edits, no presets accessed, no SMR4 or 4P tuning.

## Near-onset tests

Both baseline and candidate pass 98 linear ring-up/down cases: seven cutoff bytes (48,120,192,216,250,254,255), seven resonance bytes (176,179,180,181,182,184,188), 2x/4x output. Seeded small internal state, no diode clamp, 40 nominal oscillation cycles; compare log radius growth/cycle with trapezoidal linear eigenvalue magnitude. Both first growing byte R181 across tested CVs. Maximum between-variant growth delta 0.00075983 log amplitude/cycle, pitch delta 0.00317 cents in this small-signal regime. This is model onset, not measured hardware onset.

## Nonlinear transient comparison

Both builds pass finite-output 126 stages each (18 combinations of OS/mode/drive, seven stages). Held DAC input: silence, weak sine with impulse at stage start, or stronger saw. Stages: ordinary CV48/R128, CV120/R179, CV216/R181, sweep 216→255/R181→252, CV254/R252, sweep down to low cutoff/resonance, VCA shutdown.
Driven stages 0–1 max RMS difference 0.00313 dB; stage 2 0.08459 dB; stages 3–5 up to 0.30054 dB. High resonance phase divergence is significant (min correlation -0.128); not exact nonlinear waveform parity.
Stage 6 weak-sine LP residual at 2x: 8x RMS 0.000085162 V, peak 0.005417 V; 16x RMS 0.00148749 V, peak 0.102083 V (24.84 dB RMS difference). This is a real transient difference; not automatically a defect or hardware improvement.

Fresh four-rate reference run (504 stages); 8x and 16x CSV measurements independently exactly match both isolated builds across all 126 rows per rate. For the weak-sine LP shutdown example, 32x RMS 0.00277463 V, peak 0.194048 V; 64x RMS 0.00384211 V, peak 0.272115 V. Thus 16x is closer to higher-rate model for this particular residual, but physical correctness unknown. Relative to 64x RMS: 16x closer on 99/126 stages overall (72/72 at stages 2–5); 8x closer on 27/126, including 14/18 initial stages and 7/18 shutdown stages. Absolute RMS distance only, not waveform similarity or hardware validation.

## Realtime callback tails

Three alternating baseline/candidate repetitions, eight mixed-card cases per build per repetition, 44.1k/2x and 48k/4x, 64-frame blocks, main/direct, ordinary/stress, six active voices. Each case three seconds rendered audio. Thread pinned to logical processor; normal priority, QueryThreadCycleTime around render, wall-clock timing includes cycle-query overhead. No controlled OS scheduling or DAW load. Both builds 51,804 blocks. Baseline 23 misses (0/9/14 by repeat), candidate 65 (2/0/63). Max candidate case median 21.27%, p99 328.12%; baseline 16.03%, 37.85%. Worst wall stalls ~169.66x deadline in candidate and 44.53x in baseline. Candidate worst wall stall had only 2.63x median thread cycles; many other misses also show large wall/CPU-cycle disparities. This supports scheduling/interrupt effects, but cannot establish cause for every miss or prove no intrinsic overhead problem. No hard realtime acceptance. Repeat in controlled DAW session with stable power/load and preferably ETW/DPC evidence, or use controlled offline thread CPU profiling.

## Evidence and preservation

Isolated directory plugin/build/cpu-10-four-voice/svf-engine-integration-20261202: both variants onset_probe.cc, tail_probe.cc, onset.csv, transient.csv/bin, tail-cpu-0..2.csv, tail-details-0..2.csv, logs; baseline transient_reference.cc and reference-transient.csv/bin. Parent onset-comparison.csv, transient-comparison.csv, tail-comparison.csv, tail-overrun-comparison.csv, reference-transient-rms-distance.csv, acceptance-comparison.log. Comparator docs/filters/tools/codex_svf_acceptance_compare_20261202.mjs.
Production filter, SRC, engine and installed VST3 hashes unchanged. Production CMakeLists.txt changed concurrently from D7C87DEE... to 055CB56E...; no production CMake write by this task. Only isolated copies and new docs/tools changed here; preserve concurrent edits.

## Next gate

Physical SVF captures (diode limiting, self-oscillation onset, driven response and ring-down/release at high CV), SMR4 stability captures and calibrated DAC/card output per original hardware review. Numerical evidence favors 16x for suppressing the identified numerical aliases, but no claim that its changed nonlinear amplitude/phase matches real hardware. Stop speculative retuning; retain separate candidate and evidence. 
