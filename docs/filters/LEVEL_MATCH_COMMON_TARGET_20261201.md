# LEVEL MATCH common target — candidate B, Dec 1 2026

Status: isolated DSP candidate, quantitative headroom gates passed; listening and release regression pending. Not installed. Default unchanged.

Candidate B uses signed bilinear smoothed cutoff/resonance CV tables for SMR4P/2P; caps +4/+2.5 dB, lower bound -6 dB. SVF LP (mode 0 and LP alias 3) only: 0/-0.75/-2/-4.5/-9/-9/-9 dB at firmware resonance bytes 0/64/128/160/192/224/252. SVF BP/HP, hidden 4P, hardware OFF unchanged. Recalculate on SVF mode switch. No limiter, AGC, circuit calibration claim or new parameter. Bounds and SVF target are engineering choices, not hardware measurements.

## Verification
- Same old and B harness: 3024 training, 1134 previous holdout, 810 new independent stress renders per version, 9936 total. Stress: 44.1 kHz, 4x OS, clustered six-note voicing, novel cutoff/resonance/pitch/velocity settings. Training/holdout 48 kHz/2x.
- 2484 corresponding complete stereo OFF waveform hashes equal; additional 64 mode-test OFF hashes equal; 32 hidden 4P hashes (on and off) and 8 SVF BP/HP wet hashes equal. Mode switch LP->BP->LP correctly applies -9/0/-9 dB.
- 21,168,000 scalar/SIMD sample-exact comparisons at 1x/2x/4x passed.
- Full-scale cases with LEVEL MATCH on, old -> B: training 72->0, previous holdout 49->0, independent stress 49->0. Worst candidate peak 0.884 (approximately -1.07 dBFS). Old worst 2.794. No nonfinite audio in these tests. Not a universal clipping guarantee.
- Training one-note K-weighted relative MAE: SMR4P 2.86->1.85 dB, SMR2P 3.42->2.11. Previous holdout 6.62->6.23 and 4.69->4.02; stress 4.41->3.56 and 4.66->3.51. Candidate wet SVF LP is the reference; old wet SVF unchanged.
- Training full-res single-note median relative errors B SMR4P -1.67, SMR2P -0.83; six-note -1.85/-0.83 dB. Training single-note absolute K median rise zero->63: SVF +5.99 dB; SMR4P +2.43; SMR2P +3.31. Not monotonic for every note; real spectral behavior retained.
- Remaining limitations: holdout SMR2P worst positive difference +14.01 dB, SMR4P extreme negative -41.60 dB. Stopband differences and near-silence make uniform matching inappropriate; do not claim exact match across all patches. Hardware calibration still unavailable.
- Existing production note-level test encodes old gain curve and matching against hidden 4P; needs intentional revision to verify new specified behavior without changing hidden 4P, then full release and installed-host regression. No such production edits yet.

## Audition
Folder hardware-level-audit-20261201/audition: six 48kHz float WAV files, each 5.4 seconds. Each contains SVF LP, SMR4P, SMR2P in that order, 1.5-second C4 saw notes, cutoff 96, velocity 100, 0.3s gap. RESO 00/40/63 and old/B. LEVEL MATCH enabled, other extras off, no normalization. Verified round-trip float samples, lengths, finite, below full scale. User listening review required before adoption of substantial SVF attenuation or default changes.

Full raw CSVs, fit scripts, mode and batch tests, and source are in plugin/build/cpu-10-four-voice/hardware-level-audit-20261201. Candidate A retained in candidate-A-retained.
Candidate header SHA256: D8E89E26C431F30C28C6F85174469129CE896027BF363C581324D954A2A641E8
Production header SHA256: 1BD91EC34280077D163CD932CBBBAD34C29F7C410619AA5A2A20D881B43AF832
Installed binary SHA256: 0CD73C9960FC37A42FF6CA95ABA4A6A7B5151DAAA200D6C57C4C44D94FF3C7A7

## Release integration / audition build
Installed 2026-12-01 18:41:46 ET. All seven enabled CTest tests pass; ambika_ui_test remains disabled. Targeted eight EXTRAS checks and full snapshot suite pass; both LEVEL MATCH LCD descriptions visually inspected. Hosted held-note SMR4P boost and SVF LP attenuation verified, including bypass. Initial note-level test expected mode 3 to be LP; normal patch clamp maps it to HP; corrected regression, no DSP change. Production DSP matches verified candidate B ignoring comments and whitespace. Factory and personal settings unchanged; no commits or push. Installed full bundle verified; installed VST3 SHA256 C2E34E26517E7EC0E5F5B2D29C2E831F29343280C4DD153F31842D22FF05BAF3; backup D:\000 software projects\eureka-vst\plugin\build\cpu-10-four-voice\installed-backup-common-target-20261201-184145-784. Listening acceptance pending. Existing C4701 warning in PresetManager.cpp:1243 remains.
