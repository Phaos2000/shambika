# Preset compatibility and theme parity — 2026-12-02

## Scope

Non-filter work in parallel with the independent Codex filter review. No filter-engine or oscillator algorithm edits; hidden 4P and NRPN remain deferred. Keep the installed filter-review baseline unchanged until integration is explicitly coordinated.

## Corrected behavior

- Direct hardware PATCH/PROGRAM imports use the same structural classification as library imports. Source aliases 0–6 are normalized to the selected destination part; an addressed PATCH is not a MULTI.
- Real hardware MULTIs require all six part objects. Incomplete, duplicated, mismatched or malformed dumps are refused before any state changes.
- RIFF declared length, chunk lengths, object size/type and SysEx framing, recognized commands, nibble encoding, and checksums are validated. A valid first message does not rescue a corrupt later message.
- Native PROGRAM/MULTI validation rejects malformed known parameter values and incompatible explicit versions, while retaining old missing-field defaults and ignoring obsolete parameter IDs. Oversized valid integer values clamp before narrowing. Native MULTI requires all six parts and a numeric routing object. Malformed PROGRAM/MULTI files do not appear as valid library entries.
- Both theme file choosers display the captured STOCK/YAM source and retain that choice and destination for the asynchronous callback.
- Panel OPTIONS gains global voice layout and filter-card selection consistent with Pixel. ALL ON 1 remains gated by EXTRAS routing; only SVF and SMR4 are offered while 4P is hidden.

## Verification before final Panel controls

- 128/128 embedded factory programs; 27,264 registered parameter values independently decoded against original files (integer values with floating normalization tolerance 0.0001).
- Seven addressed PATCH aliases, addressed PROGRAM, invalid alias and message combinations, malformed RIFF/SysEx, incomplete MULTI, and native malformed input tested; rejected files leave serialized state unchanged.
- Old six-part MULTI with missing YAM fields recalls neutral additions and restores its saved dirty baseline correctly.
- Both themes: actual click tests for PROGRAM RX and STOCK/YAM. Actual rendered OPTIONS screenshots inspected.
- Full CTest: 16/16 enabled passed (163.06 s); legacy exhaustive UI test disabled. See ctest-full.txt. New Panel controls require a separate final regression.
- Initial expanded-test compile ambiguity and exact-float assertion were corrected in the tests; no production tolerance change.

## Digital source audit

Original controller/common/voicecard sources unchanged. Build uses original oscillator, resource, allocator, envelope, and related firmware routines; inspected port differences in voice-card processing, arpeggiator and sequencer. No newly demonstrated stock-synthesis discrepancy in that inspection. This is not a full AVR bit-exact execution comparison or hardware measurement.

## Evidence

plugin/build/cpu-10-four-voice/import-parity-20261202 (build logs, preset-detailed.txt, ui-options.txt, snapshots, CTest logs). Source backups retained before this work. Final build/verification status appended below when available.

## Final release verification
Final Panel click tests passed: hardware split, EXTRAS-gated all-on-1, all SMR4 2/4-pole, all SVF, and both MIDI/import switches. Actual rendered screenshots of both final OPTIONS pages inspected. Final full CTest 16/16 enabled passed in 134.73s; legacy exhaustive UI test remains disabled. Independent Codex review completed and verified the protected original filter baseline; no filter source changes. Staged and installed host/program checks pass, zero failures. Installed 00:43 ET with Renoise closed. Binary SHA256 EF9EAA374F8675E2783F5272B66AB9AAF9AB8709F454C4ABAFD144E90CE8D703. Two-file manifest matched; prior bundle and settings backed up to D:\000 software projects\eureka-vst\plugin\build\cpu-10-four-voice\installed-backup-import-parity-20261202-004315-508. Personal settings hash unchanged. No commit/push. Manual Renoise and file-chooser interaction remain untested; no new full AVR parity proof.
