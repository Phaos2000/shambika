# Concurrent MIDI preset delivery / project recall render snapshots — 2026-12-02

## Defect
The processor previously loaded individual APVTS parameter atomics into the engine independently at the beginning of a block. A MIDI program delivery on the message thread or project recall could publish only part of a patch before the audio callback consumed it. The transaction lock from the previous recall-order fix did not protect audio-thread reads (intentionally, to avoid blocking the audio callback).

## Correction
In `PluginProcessor.h/.cpp`, allocate two audio-owned RenderParameterFrame objects up front. Capture all part values, routing, filter cards, voice outputs, extras, allocation, clock and gain into a scratch frame; publish only a complete capture. Existing programTransaction serializes the two covered bulk writers. A nested transaction depth and odd/even atomic epoch mark their writes; the reader rejects any capture that overlaps a transaction, using the prior complete frame instead, without acquiring the program lock or allocating in capture. Existing engine apply path consumes the accepted frame. The epoch has a release fence after the odd marker, release publication on completion, and acquire fence before final epoch check so an observed in-flight atomic payload write cannot silently validate the old generation.

## Proof
`plugin/tests/preset_test.cpp` holds a real MIDI delivery, then a real project recall, inside a resonance parameter listener while a second thread renders eight blocks. The cutoff is already changed, the bulk operation cannot finish until rendering completes, and a reference instance remains on the original patch. Baseline failed both phases (max error 0.103962243). Corrected candidate passes both with exact samples, reference energy 8.69707505. The extended fixture then loads the new state into the reference and compares the next eight blocks, confirming that the committed patch takes effect (reference energy 0.328998658, max error 0 in both phases). Complete strengthened preset test: OK (0 failures), exit 0.

Evidence and pre-edit copies: `plugin/build/cpu-10-four-voice/render-transaction-20261202/`, including `baseline.txt`, `fixed.txt`, `postcommit-check.txt`. Full release verification tracked separately in `release-build.txt` and `ctest.txt`.

## Scope / limitations
The transaction currently covers asynchronous MIDI program delivery and project-state replacement only. Other manual library mutators, arbitrary host automation, project oversampling changes and host callback locking require separate review. Not a complete realtime-safety or physical hardware proof. No change to filter algorithms, preset format, oscillator or firmware arithmetic. Offline timed program selection is a separate issue.

Final verification: 22/22 enabled CTest passed in 120.81 s; legacy exhaustive UI audit disabled. Installed 2026-12-02 02:52:45 ET; standard, MIDI program, SRC, instance, instance-stress and offline installed host checks passed. SHA256 E10700AAD227C8C08E19A35D8D0DF6861FA02C5A6ED666B50EF1888B2FF9B394. Backup D:\000 software projects\eureka-vst\plugin\build\cpu-10-four-voice\installed-backup-render-transaction-20261202-025234-903. Settings unchanged 38D5535694071EB846751FD0E4E9D13AC3B5FC7AD1301DED13C8BE0A49037937. No commit or push.
