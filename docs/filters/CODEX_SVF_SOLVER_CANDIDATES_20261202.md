# SVF solver candidate comparison — 2026-12-02

## Decision
16x fixed nonlinear core rate is the preferred experimental candidate, not an approved production change. No component-dependent retuning. 32x improves convergence further but adds cost and changes existing nonlinear response more. The 64x reference is numerical, not a calibrated physical reference.

## Method and coverage
Isolated console build under plugin/build/cpu-10-four-voice/svf-solver-candidate-20261202. Clone instrumented VoiceFilter, leave production source unchanged. Keep DAC hold, input-rate noise, control smoothing, clamp law, VCA, output coupling, and existing Butterworth design; recompute rate-dependent solver and decimator coefficients for 8/16/32/64x. Both production output modes remain 2x/4x.
216 renders: 3 SVF modes, 2 output modes, 4 core rates, 9 conditions (DC128 at CV250/254/255 R252; weak held tone, held sine, stock saw at CV168/R128 and CV254/R252). Raw, decimated, and three host-rate spectra (648 host spectra). 8x controls exactly match production AnalogVoice. All candidate samples finite. 24 microbenchmark configurations with one/six voices, normal/stress, 2x/4x output, 8/16/32x cores. Scalar/SIMD equivalence exact in modulated 10,000-input-sample checks per configuration (six voice batch uses 4+2 lanes). Benchmark measures filter processing and control update only; not full VST3 workload. No adaptive rate switching implemented.

## Findings
Max change relative to 8x across tested cases:
- 16x: free oscillation pitch 2.033 cents, amplitude 0.1974 dB; normal driven carrier 0.01273 dB, RMS 0.01269 dB; stress driven carrier 0.82344 dB, RMS 0.24312 dB.
- 32x: free pitch 3.215 cents, amplitude 0.4026 dB; normal carrier 0.01583 dB, RMS 0.01578 dB; stress carrier 1.35596 dB, RMS 0.49106 dB.
- 64x: free pitch 4.187 cents, amplitude 0.5793 dB; normal carrier 0.01656 dB, stress carrier 1.72042 dB. The limiting law is rate-dependent; convergence of spectra does not establish analog accuracy.
- Maximum six-voice filter-only median load 8x 2.593%, 16x 3.950%, 32x 6.530% of realtime; matched-case multipliers 16x 1.465–1.632, 32x 2.399–2.943. Timing pinned to one logical processor; no controlled DAW benchmark. 
- CV254 LP/2x raw strongest sub-19k noncarrier line -49.452 dBFS (8x), -82.202 (16x), -101.028 (32x); 64x no retained peak in that band. Old fold locations absent from retained peaks for all 18 mode/OS/CV combinations at 16/32/64x.
- Independent direct Blackman-Harris weighted projection at 15,264.68 / 16,769.12 / 13,551.59 Hz, not limited by retained peak rank: 360 projections, 3 modes × 2 output modes × 3 CVs × 4 core rates × 5 stages (raw, internal, 3 hosts). Worst raw old-location projection -49.436 dBFS at 8x vs -131.761 at 16x; worst host -49.448 vs -129.670. 32x worst raw -130.947, host -129.525; 64x worst raw -129.850, host -124.706. These are finite-window projections at the old frequencies, not global alias floors; other folded harmonics remain. 
- Largest 16x stress carrier delta occurs for HP weak held drive, CV254/R252. No claim of exact waveform preservation: spectral carrier and RMS measured, not phase-aligned complete waveform error. 

## Evidence
candidate-spectra.csv, candidate-checks.csv, candidate-cpu.csv, candidate-free-summary.csv, candidate-driven-summary.csv, candidate-compare.log, candidate-direct-projection.csv, projection-spectra.csv, projection-checks.csv, candidate.log, projection.log, build logs, source svf_candidate.cc and svf_projection.cc, CMakeLists.txt. Reusable comparator docs/filters/tools/codex_svf_candidate_compare_20261202.mjs. First compile failed due to Windows 'small' macro collision in test-only source; renamed weakTone, rebuilt and all runs completed successfully. Projection executable skips benchmarks (inherited generic progress line is not evidence of a second benchmark).
 
## Remaining acceptance
Full-engine isolated integration of fixed 16x SVF-only core (including state/card changes, mixed SVF/SMR4 banks, direct outputs, latency and full callback CPU), low-frequency and transient phase/waveform comparison, expanded drive/modulation and near-threshold resonance tests. Fixed rate avoids adaptive switching discontinuities; do not assume the new core can be switched in place. Physical SVF diode I/V, capacitance and calibrated waveform captures still required before endorsing changed high-resonance sound. SMR4 and 4P outside this candidate. No production source, installed binary or personal preset modifications.
