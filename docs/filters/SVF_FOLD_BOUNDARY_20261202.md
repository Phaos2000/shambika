# SVF numerical fold boundary and higher-rate candidate — 2026-12-02

## Scope
Hardware accuracy is the criterion. SVF LP/BP/HP only. No production filter/limiter edits; no SMR4 or separate 4P card changes. The previously verified host SRC update was installed with Renoise closed before the study, and actual installed SRC, program and standard host checks passed (zero failures). See HOST_SRC_ACCURACY_20261202.md.

Independent starting point: CODEX_FILTER_ACCURACY_REVIEW.md, section 6C, original CV255/R252 13.5516kHz fold. Codex identified the step-dependent state clamp and the lack of a physically calibrated diode/current/capacitance curve. The purpose is to quantify a numerical candidate and actual risk; increased solver rate alone is not evidence of physical equivalence.

## Method
New isolated directory plugin/build/cpu-10-four-voice/svf-fold-boundary-20261202. The CMake private-access header generation is copied from Codex and uses current unmodified production source. Same DAC code, control and noise cadence as the 2x/4x paths; at 8x instrumented output also compared sample by sample to unmodified VoiceFilter::Process. At finer rates adjust inner count, core rate, smoothing and existing decimator without changing cutoff target, damping law, Zener clamp, output stages or control cadence. Identical fixed DAC codes 128 and (selected)124. Warmup 0.45s, measurement 65536 samples at 8x, proportionally larger at finer rates, 4-term Blackman-Harris FFT, interpolated peaks. Track candidate aliases of carrier harmonics 2..63 above core Nyquist that fold into 100..19000Hz; exclude neighborhoods of genuine carrier harmonics. Peaks are local measurements, not proof of every alias identity. Synthetic detector check: injected -60dBFS coherent line measured -60.000dBFS, clean control -185.744dBFS. The -300 sentinel means no candidate in the searched orders/band, not an alias-free result. No claim about folds of higher orders or below threshold. Raw output normalization is DAC volts, not final host dBFS.

## Results
624 cases: 240 paired 8x/16x cases over every CV216..255 at R240/252 and all three modes, 2x scheduling. 144 selected cases CV216/240/248/252/254/255, 4x scheduling, R252, modes LP/BP/HP, DAC128/124, ratios 8/16/32/64. All finite; 276 instrumented 8x runs exactly matched production (max absolute difference zero).
- Worst primary order-linked fold candidate at CV254 R252 HP: 16,769.123Hz, -49.436dBFS, predicted from 17th harmonic of 19,440.868Hz. LP nearly identical; BP -50.79dBFS. This is stronger than the original CV255 anchor.
- At 16x, strongest candidate in the same CV254/R252/HP case -82.167dBFS (33rd order, different fold frequency). CV255/R252/LP -53.117 -> -82.006dBFS strongest candidate. The anchor agrees with Codex's original measurement within 0.003dB.
- 143 -> 15 cases with strongest candidate above -80dBFS; 21 -> 0 above -60dBFS. Some low-level order-linked suspects increase, so not uniform suppression at all settings.
- 8x -> 16x free oscillation pitch -0.860 to -2.033 cents, RMS -0.169 to -0.211dB. This is real carrier/level change from the step-dependent model, not purely removal of aliases.
- Selected 4x scheduling DAC128: worst candidate at 8x -49.436, 16x -80.743, 32x -103.046dBFS. The 64x search found no matching candidates in its tested order range, not proof of no aliasing.

## Driven comparison
672 paired renders using the real filter/decimator and newly installed host SRC at 48kHz. CV72/144/192/216/240/254/255, R0/128/224/252, LP/BP/HP, 2x/4x, held 8-bit sine 440/8000Hz and 0.3/1.8V peaks, 0.25s warmup and 0.25s analysis. All finite. Compare 8x against 16x:
- Normal R0/128: max absolute RMS difference 0.1629dB, max fundamental line change 0.17759dB.
- Higher R224/252: max absolute RMS difference 0.31486dB; max line change 1.07174dB (weak 440Hz HP component, CV255 R224, old amplitude 0.001508 vs 0.001706). Do not conflate small overall RMS error with exact harmonic transfer.
- Isolated wall time (including input synthesis, host converter and measurement) mean ratio about 1.40; not a controlled six-voice plugin CPU measurement. No production optimization claim.

## Decision
Do not automatically raise the production SVF core rate or calibrate a new limiter using the old one as hardware truth. The 16x experiment quantitatively suppresses established numerical foldback but its amplitude, pitch and spectral changes remain coupled to the existing nonphysical, sample-rate-dependent clamp. The user prioritizes accuracy, not subjective preference. Preserve this candidate for comparison with a calibrated analog/current-based reference. No physical Ambika measurements available. Further useful work requires diode identification / charge and current measurements, or an independently justified nominal circuit model, then convergence, all-mode/stress/normal-patch, SIMD and CPU gates. Do not add a cleaner-sounding filter by default or call a quieter artifact proof of physical accuracy.

## Reproduction
From plugin directory:
cmake -S build/cpu-10-four-voice/svf-fold-boundary-20261202 -B build/cpu-10-four-voice/svf-fold-boundary-20261202/build -G "Visual Studio 18 2026" -A x64
cmake --build build/cpu-10-four-voice/svf-fold-boundary-20261202/build --config Release --target review_render
Run review_render.exe without arguments for sweep.csv and with argument driven for driven.csv, redirect stdout to ASCII CSV and stderr to diagnostics. Run node summarize.mjs in the study directory. Windows PowerShell decorates stderr with NativeCommandError; both processes exited 0 and data counts/diagnostics verified.
Production filter SHA256 E67A616910DB59BE222A62FADC5BC1B3B85855218288D81EA5674036E3B66020. Installed VST3 SHA256 B77082C9C63B8CE57D4759BC35EF87EA76695147826D63ACED492D75FF191CCC. Settings SHA256 38D5535694071EB846751FD0E4E9D13AC3B5FC7AD1301DED13C8BE0A49037937. No new source changes outside isolated study and docs; no push/commit. Manual Renoise audition not performed.
