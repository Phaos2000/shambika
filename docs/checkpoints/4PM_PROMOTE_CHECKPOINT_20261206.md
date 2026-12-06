# Exact 4PM promotion - checkpoint (paused 2026-12-06 by phaos)

## Done
- Backup of the four files before promotion: `D:\000 software projects\eureka-vst\work\4pm-promote-20261206\backup-plugin-before\` (SHA256SUMS.txt).
- `D:\000 software projects\eureka-vst\work\4pm-exact3-20261205\filter-4pm-exact3.patch` applied to `plugin\` (git apply, clean). `plugin\tests\engine_test.cc` also keeps another session's newer CC 121 test.
- `plugin\engine\ambika_filters.h` line 273: `AMBIKA_4PM_EXACT` default now 1.0 (exact on); `AMBIKA_4PM_EXACT=0` restores the old model. Comment at line 220 marks it promoted.
- Item 28: exact mode already applies the firmware resonance x92/256 scaling (LoopGain4P). `AMBIKA_4PM_FIRMWARE` left opt-in: it only adds the MS/Whacky overdrive VCA reshape, with no recordings to check it against.
- Nothing committed or installed.

## Not done
- Full build + suite (`build_and_gate.cmd` here) was stopped at phaos's pause. The partial run showed:
  - `error C1060: compiler is out of heap space` on JUCE units (machine memory; rerun with `--parallel 1` or with fewer other processes open);
  - `plugin\tests\preset_test.cpp(726)` and `(805)`: `PresetManager::loadScoped` / `saveMultiTo` are private. Not from this patch: another session is changing PresetManager. Check with that session before treating it as a failure.
- Rerun: `cmd /d /c "D:\000 software projects\eureka-vst\work\4pm-promote-20261206\build_and_gate.cmd"` at BelowNormal; logs ctest-exact-default.log and ctest-exact-off.log.

## New LP4 Liquid takes 2-5 (VOL, private link removed)
- All five takes are on D: in `raw` (SHA256SUMS.txt there); the zip copy is in `zip-20261206` (sha256 5171531d...). The browser save landed late (13:47) after all.
- The zip is 8,311,586 bytes, sha256 5171531dd1e30a044ac274664f69fa930b5e84188abeb6a6e4240f1709d5eb72. The in-app browser saved it to `C:\Users\<user>\Downloads` about 10 minutes late with no visible prompt; the C: originals stay there until phaos approves deleting them.
- Local-receiver hand-off does not work (Proton CSP blocks localhost, popups blocked, Chrome private-network blocking). Receivers `tools\recv.js`, `tools\recv2.js` are stopped and unused.
- Next step: analyse takes 2 to 5 for fit coverage (pitch drift vs take 2, cutoff-40 level gap), then decide what, if anything, to ask VOL for.

## Item 27 (unhide the 4P card?)
- Hidden by `plugin\source\PageModel.h` `k4PHidden = true` ("whistle is still rough"); preset_test.cpp checks that it is hidden.
- Only LP4 Liquid is matched to recordings. LP3, Wobbly, MS, Whacky are unchecked, and the card's absolute pitch moved about 1.5 semitones between VOL's sessions (take 1 vs take 2). Recommendation: unhide after VOL's 4PM LP3 Liquid set confirms LP3; flipping it is one constant plus the preset_test expectations.

## Cloud refit to takes 1-5 (2026-12-06, done)
All five takes analysed and fitted in the cloud; details in `docs/filters/SHAMBIKA_4PM_VOL_FIT_20261205.md` section 15. Exact-mode defaults moved (_VCA_DT 3.21, _VCA_DB -0.623, _I1 2.31e-6, _M 3.47, _KSCALE 0.9533); pitch within 0.6 cents over cutoff 40-100, levels within 0.5 dB. Engine onset limit relaxed for exact mode (0.03 V). Take 2 has no held resonance-47 step: probably the take VOL wants to replace.
