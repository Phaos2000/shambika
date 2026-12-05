# Actual VST3 thread migration / multi-instance stress — 2026-12-02

## Scope
Continued the interrupted project-recall release. Verified the earlier CTest process finished 21/21 enabled tests and the prior installer completed at 02:35:51 ET. Installed and candidate SHA256 both 9B4DEB6213715959CCBA23970252B09AB8FCB7C93E12EA4D24A5F85E90984227. No replacement performed by continuation; guarded install attempt aborted before writes because the prior process had already installed the new binary.

## Test design
Added --instance-stress in plugin/tests/plugin_host_test.cpp, registered ambika_vst3_instance_stress_test in plugin/CMakeLists.txt. Three independently instantiated VST3s at each of 44.1, 48, 96 kHz: fixed-thread reference, candidate alternating between two persistent audio worker threads, and distractor running twice the candidate block count on the other worker. Dispatch concurrently with the reference; barrier between epochs, no simultaneous calls to processBlock on one instance. Verify distinct thread IDs, 256 epochs x 16 blocks, variable 64/127/256/512 sample blocks, noise-heavy six-voice patch, differing note schedule for distractor, three quiescent restores alternating two saved cutoff states, finite/nonzero output and exact sample equality. This is accelerated stress, not a wall-clock endurance test.

## Results
- Installed VST3: 1,964,032 sample values per rate; 5,892,096 total, 765 thread migrations, nine recall pairs, max absolute error zero at all three rates, 0 failures; runtime 6.18 s. Reference energy 4341.95395 / 4541.26896 / 6405.95436. Settings SHA256 unchanged 38D5535694071EB846751FD0E4E9D13AC3B5FC7AD1301DED13C8BE0A49037937.
- Negative control: pre-RNG clock-parity binary from installed-backup-instance-rng-20261202-022224-869, SHA256 493FCC3EAE5BBB8C62FA895D8453654AE181D2527CE2053B167A52C95C6D897A. Failed at every rate; max absolute errors 0.254699677 / 0.246448755 / 0.246672779, expected exit 1. Test distinguishes broken and fixed behavior.
- Registered CTest targeted instance / instance stress / offline: 3/3 passed in 8.37 s. Build and installed plugin binary hashes identical; only host test and test registration changed. No DSP, filter, preset format, installed bundle, or settings change; no commit/push.
- Evidence and exact pre-edit test/CMake backups: plugin/build/cpu-10-four-voice/instance-stress-20261202; installed-stress.txt, pre-rng-baseline.txt, build.txt, registration-build.txt, ctest-targeted.txt.

## Limitations / next
This does not prove safe overlapping state recall and processing on the same instance, all host callback orderings, long-duration leak freedom, physical voicecard noise correlations, or deterministic offline MIDI program changes. The next substantive architecture task is bounded, deterministic program delivery during offline rendering without synchronous disk I/O or unsafe parameter-listener behavior in processBlock; do not claim it is solved. Manual Renoise checks and physical hardware validation remain outstanding. Separate filter investigation must not be overwritten.
