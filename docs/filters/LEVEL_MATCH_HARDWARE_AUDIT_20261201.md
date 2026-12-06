# LEVEL MATCH hardware / firmware audit — 2026-12-01

Production HEAD: 93637d3 plus existing local changes. No production DSP, hidden 4P, saved state, defaults, or installed binary changes in this audit.

## Original hardware evidence

- Official Ambika SMR4 v04 and SVF v05 schematics inspected: https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SMR-v04.pdf and https://pichenettes.github.io/mutable-instruments-diy-archive/static/schematics/Ambika-SVF-v05.pdf.
- Designer's Ambika technical notes: https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/technotes/ . SVF has an exponential VCA linearized by firmware. SMR4 uses a linear OTA VCA. No firmware resonance-level equalization between cards was found.
- Designer's related Shruthi SMR4 mkII analysis, pages 9–10: https://pichenettes.github.io/mutable-instruments-diy-archive/static/documents/smr4mkII_analysis.pdf . Resonance VCA also receives AC-coupled input feedforward to mitigate the ladder loudness loss; the designer notes frequency-dependent self-oscillation issues with Darlington buffers in earlier experiments. Ambika explicitly uses OTA-C-Darlington stages instead of the Shruthi op-amp integrators. Shambika includes the feedforward, but its simple idealized stages do not model that buffer behavior explicitly. No quantitative physical correction justified yet.
- Original voicecard/voicecard.cc and voicecard/resources/lookup_tables.py downloaded and exactly match local copies after CRLF normalization. The cutoff and resonance conversion in original voicecard/voice.cc was compared to plugin/engine/voice_card.cc; matching relevant equations. Firmware adds note pitch before cutoff saturation; actual PWM CV must not be confused with patch cutoff.
- Prior docs/filters/FILTER_ACCURACY_AUDIT.md reports model-derived self-oscillation levels 2.82 versus 0.44 V RMS (SVF versus SMR4); neither is measured hardware. Keep original modeled path unchanged unless independent hardware evidence proves a correction.

## Official audio comparison

https://pichenettes.github.io/mutable-instruments-diy-archive/static/audio/ambika_filters.mp3
Downloaded unchanged, SHA256 3DA22A4E9459F4239F4AB754753FF849DEC83B14489B75DBA94B1C2F8B6DF7B0. Mono 48 kHz, 103.7468 seconds. Official order SMR4, SVF LP, SVF BP, SVF HP, 4P.
Analysis did not normalize the audio. Approximate first two sections 0–19.8 and 20.8–40.65 seconds: SMR4 -14.478 dBFS RMS, -14.285 K-weighted dBFS; SVF LP -14.921 dBFS RMS, -14.558 K-weighted dBFS. Difference +0.443 dB RMS / +0.273 dB K-weighted. Approximate paired phrase RMS differences +3.79,+2.48,-0.32,-2.07,-2.33,-0.94,+1.07,+1.70 dB.
Unknown patch settings, gain staging, normalization/mastering, calibration, and resonance values. This is a musical comparison, not a controlled full-resonance measurement. No numeric hardware correction inferred from it.

## Experimental candidate A — REJECTED

Isolated copy only: candidate-tree/plugin/engine/ambika_filters.h. Production header SHA256 1BD91EC34280077D163CD932CBBBAD34C29F7C410619AA5A2A20D881B43AF832.
Signed bilinear gain by actual smoothed cutoff CV and resonance, caps +7.5 dB SMR4P / +5.5 dB SMR2P, attenuation allowed. Fit used 756 original single-note comparisons (378 per card), asymmetric robust error and smoothness regularization. CV mapping verified with six active voices; effective cutoff differs from visible cutoff because of note tracking. Caps are experimental engineering choices, not hardware constants.

Original matrix: 504 matched inputs / 2520 renders. Old LEVEL MATCH newly reaches full scale in 32 six-voice SMR configurations; prototype 0. SMR2P single-note K-weighted worst positive error 7.96 -> 6.00 dB, cases above +3 dB 66 -> 6. At full resonance SMR4P median goes from -0.57 to -7.07 dB vs SVF; excessive undercompensation.
Independent holdout: 189 matched input configurations / 945 renders per version, unseen cutoffs 24/72/112, resonance steps 8/24/44/52/60 among others, note/velocity variation and triangle waveform. Old 30 newly full-scale configurations, prototype 13 (7 SMR4P, 6 SMR2P). Worst positive single-note SMR2P K-weighted discrepancy 15.62 -> 8.08 dB. Six-voice peak 2.794 -> 1.322 (SMR4P), 2.097 -> 1.235 (SMR2P). Overall match generally worse at high resonance. Rejected, not installed.
2079 corresponding OFF metric rows match exactly at printed precision, not a bit-exact waveform proof. No non-finite render reported. No physical unit or Renoise acceptance of the candidate.

## Next design constraints

- Preserve OFF behavior, old host parameter IDs, other EXTRA defaults and hidden 4P. Do not enable LEVEL MATCH by default before acceptance.
- Keep genuine filter spectral differences and natural resonance dynamics. Relative cutoff to input pitch/spectrum may be more useful than absolute cutoff alone; validate beyond a single patch and avoid unsafe extrapolation.
- High resonance matching to the present SVF level by positive SMR gains alone conflicts with six-voice headroom. Evaluate a common target with explicit headroom (including possible modest attenuation of SVF only within optional LEVEL MATCH, not hardware mode), compare against a no-SVF-change approach; do not adopt reference attenuation without user review. No limiter or automatic gain riding assumed.
- Test steady notes, sustained/changing notes, low and high cutoff, silence/self-oscillation, oscillator waveforms, different patches, velocity, 1/6 voices, sample rates and oversampling, actual host and installed binary. Retain raw matrices and require independent holdout acceptance, not just median or training success.
- Real hardware measurement still missing: controlled single voice, identical signal/gain and cutoff/resonance settings, dry oscillator-off and oscillator-on recordings. Official demo is not enough to conclude the existing circuit model is wrong.

Evidence folder: plugin/build/cpu-10-four-voice/hardware-level-audit-20261201 (official MP3, firmware downloads, section analysis, CV probe, raw data, fit scripts, isolated candidate, old and new render CSVs, candidate-evaluation.txt).
Additional upstream checks: voicecard/voice.cc exact after CRLF normalization: True; common/patch.h exact after CRLF normalization: True
