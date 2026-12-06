# SVF / SMR4 schematic accuracy — 2026-12-01

Scope: SVF LP/BP/HP, SMR4 12 and 24 dB/octave hardware jumper settings only. User explicitly deferred the separate 4P voicecard; no changes to its model, UI or availability. No hardware unit or calibrated hardware recordings available.

## Sources and concrete corrections
Official Ambika SVF v05 and SMR v04 schematic renders under docs/filters/refs/png/crops; official voicecard build documentation https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/ and technical notes https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/technotes/; related svf_analysis.txt; original voicecard/voicecard.cc ISR and voicecard/resources.cc lut_res_vca_linearization.

1. SVF output polarity: the HP summing op amp inverts the input, each of the two V2164 integrators inverts again, and the output VCA op amp inverts. Relative to the LP output, BP/LP = -s, HP/LP = s^2 with s=j*f/fc. Existing mathematical SVF returned +BP. Corrected just the BP tap, in scalar and SSE paths, before output coupling/VCA. LP, HP, mode 3 alias, filter integrator states and mode numbering are unchanged. This affects relative phase (e.g. layering voices), not isolated BP magnitude.
2. SVF VCA: use the original firmware's actual 256 integer DAC codes rather than reconstructing the ideal smooth curve. MCP4822 double gain = 1 mV/code; 470 ohm series into nominal 5k control impedance; 33 mV/dB -> 0.66 V per amplitude decade. Use code * (0.001/0.660) * (5000/5470) in decades before the existing RC. Byte 0 remains digitally shut (physical leakage below noise). Max correction to old attenuation law ~0.01674 dB. Actual unit component variation is not removed by using the correct table.

No changes to SMR4, optional LEVEL MATCH / RESO TUNE, cutoff calibration, parameter IDs, settings, or hidden 4P. The 68 nF SVF cutoff smoothing remains the official recommended value.

## Independent compiled measurements
Added ambika_svf_smr_schematic and ambika_svf_smr_reference to CTest; both exclude 4P. Deliberate pre-fix baseline run of first test failed 280 of 304 cases (256 DAC codes and 24 BP phase cases). Corrected: 304/304 pass. Max DAC attenuation error 4.93e-7 decades (float precision); max complex BP ratio error 1.5e-6, HP 3.3e-6; both SMR4 taps retain max relative complex ratio error 0.0072665. Phase checks at CV96/144/192/216, R0/64/128, 2x and 4x.

Nominal small-signal circuit magnitude at 2x: 153 points up to 8 kHz, low/mid resonance; all within 0.5 dB, actual worst absolute dB error: SVF LP 0.11129, BP 0.10206, HP 0.09284; SMR4 2-pole 0.04994, 4-pole jumper 0.03805. Reference uses continuous-time idealized circuit transfer functions with nominal front-end and output coupling and the feedforward. Not a calibrated hardware measurement.

Nonlinear numerical convergence: direct core calls at 8x and 32x native (no output decimator, same nominal model, full resonance, zero input). CV120/168/216/240. SVF LP differs by 1.60–2.40 cents and 0.145–0.393 dB RMS. SMR4 differences 0.026/0.403/5.306/15.015 cents; 2-pole RMS max 0.231 dB and 4-pole RMS max 0.318 dB. Last point is near 16 kHz. These are differences between numerical resolutions, not measured model-to-hardware errors. Do not justify a global CPU increase for these small high-frequency errors. Convergence comparison is informational; magnitude checks are the reference test's pass/fail criteria.

Existing targeted tests passed: engine, sample-exact batch, fold, schematic and note-level (5/5, 61.20s). New reference gate and full suite verified separately before install.

## Limitations / next investigation
The SVF Zener current-voltage curve at actual microamp current and LM13700 Darlington buffer behavior remain the principal physical uncertainties at high resonance / drive. Existing nominal clip/asymmetry choices are not proven hardware calibration; no speculative changes were made. Published musical demo lacks controlled patch settings and gain staging. Preserve accepted LEVEL MATCH correction, RESO TUNE and schematic cutoff anchor until calibrated evidence supports change. The numerical audit does not prove physical accuracy. No new dedicated installed-host filter-phase test; the phase and magnitude checks run against the linked production DSP, with actual installed bundle separately verified using host tests.

## Evidence and backup
plugin/build/cpu-10-four-voice/svf-smr-accuracy-20261201: baseline-parity.txt, corrected-parity.txt, reference.txt, corrected-targeted.txt, final-build.txt, ctest-full.txt.
Source backup: %TEMP%/Shambika-svf-smr-accuracy-20261201-233628-400.

## Final release verification
16/16 enabled CTest tests passed in 93.34 seconds. Legacy exhaustive UI test remains disabled. Installed at 23:45 ET with Renoise closed; two-file manifest matches staged; standard and MIDI program installed-host tests passed, zero failures. SHA256 F62234EEE675FCC829AD9890A85EC915A692C5A26468ACF8FCA98C909925FF3E. Previous bundle and personal settings backed up to D:\000 software projects\eureka-vst\plugin\build\cpu-10-four-voice\installed-backup-svf-smr-20261201-234556-052. Settings unchanged during install. No commit/push. Renoise audition not yet performed.
