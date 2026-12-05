# YAM filter controls, hardware imports and MIDI receive filtering — 2026-12-01

Completed and installed 22:48 ET. Upstream firmware: https://github.com/bjoeri/ambika, revision d110867de7da32a4ddfa905f0cc80106765bc346.

## Implementation
- YAM VELO (0–63) and KEY (-63–63), independently stored for all six parts, with firmware arithmetic and original pitch tracking retained. Internal patch offsets 106/107 avoid retired filter model fields 104/105. Zero is neutral; EXTRAS/YAM bypass preserves values.
- Both MOD themes expose the two controls only when YAM is effective. Existing stock layouts retained.
- OPTIONS IMPORT AS STOCK/YAM selects explicit hardware interpretation. YAM raw shapes 1,2,3 map to 39,38,40; 38–42 map to 1,41,42,43,44; 0 and 4–37 retain identity. Raw offsets 104/105 carry YAM velocity/key amounts. Original raw import bytes and source flag retained. Factory ROM remains stock.
- Legacy native PATCH and project fields missing the additions default to zero. Scoped and multi snapshot migration preserves old field ordering.
- OPTIONS PROGRAM RX OFF/ON controls program-change reception per project; queued requests invalidated when switched off. Notes, expressive controls, clock and bank CC0 behavior unchanged. NRPN deferred by user; no inert SysEx or parameter-CC controls added.
- README and plugin README updated.

## Verification
- All 43 YAM hardware shape mappings checked; 300 filter-CV arithmetic cases, including bypass.
- Synthetic raw YAM SysEx import, neutral stock interpretation, stored source flag, state recall, older native PATCH and scoped dirty baseline regression tests.
- Program RX raw/host blocking, queue cancellation, state recall and reenable tests.
- Pixel and Panel MOD and OPTIONS renders reviewed. Targeted UI test verifies control presence and retained values with YAM on/off. Full UI gates passed.
- Full enabled CTest suite 14/14 passed, 82.66 s. Legacy exhaustive UI test remains disabled.
- Installed bundle hash verified and both installed VST3 host runs (standard and program-check) passed, zero failures. 3428 parameters, 18 sample latency.
- Binary SHA256 D3AC02B08A899CD0DB07C1E5C9862BA5F8E6BC664BD286EC3514D3562D8B846C.
- moduleinfo SHA256 2915BAB6B3B3EE1589D7554C8B35A95D5F2C40EC9690F63DDBDA268F52BD92F7.
- Settings unchanged, SHA256 38D5535694071EB846751FD0E4E9D13AC3B5FC7AD1301DED13C8BE0A49037937.

## Evidence / recovery
- plugin/build/cpu-10-four-voice/yam-rx-20261201/ (test logs and rendered screenshots).
- plugin/build/cpu-10-four-voice/installed-backup-yam-rx-20261201-224808-428/ (prior bundle and personal settings, manifest verified).
- TEMP/Shambika-yam-rx-20261201-223359-275 (14 source files backed up before edit; editor_snapshot.cpp and README changes not included in this specific backup).
- No commit/push performed.

## Remaining verification / scope
No physical YAM export or hardware audio comparison was available; import tests use firmware-derived fixtures. No dedicated installed-host YAM audio render, new-knob mouse-drag or option-click test. Multi migration implemented but no dedicated legacy multi fixture; full existing preset tests pass. Actual Renoise audition remains pending. No changes to physical filter models or hidden 4P in this phase.
