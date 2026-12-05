# Shambika: work left at shutdown (2026-11-30)

Main branch: ambika-parity, last commit b5b8060 (MOD page slot click + one-click drop-down close). Not pushed.
Installed in C:\Program Files\Common Files\VST3\Shambika.vst3: the b5b8060 build.

## Paused child sessions (each on its own branch, not merged)
Each child writes its exact state to D:\000 software projects\eureka-vst\.inbox\incoming\<name>.md when it pauses.

1. preset-distortion (M118-M120). Session: Preset distortion and uneven filter level.
   - Goal: fix distortion on some notes of TESTSHIT.eurekapreset (also with the whacky flavour), and uneven level across keys in all filters.
   - Found so far: no NaN or runaway values; level varies 2-9 dB across notes. The bad notes are not yet pinned down. No fix yet.
   - Left: 1-semitone sweep, find the cause, fix, ctest test, commit, report.
2. preset-folder (M117). Branch claude/preset-folder-c7a923.
   - Goal: Documents\Shambika\Presets as the default (copy from Documents\eureka, never delete), PRESET FOLDER chooser in OPTIONS in both themes.
   - State: code and tests written; Release build was running.
   - Left: build, ctest, after snapshots, commit, report.
3. ui-round5 (M121-M124, Q139).
   - Popups: panel parts draw over the bottom of the OPTIONS and EXTRAS popups.
   - Pixel logo: bigger, in the current pixel font.
   - Panel label keys: subtle texture, slightly raised, press in while held.
   - EXTRAS MASTER becomes BYPASS ALL on the SET ALL row, in both themes (the user chose this in Q139).
   - State: mid-work.
4. round-4 (colours). Branch "colours".
   - Left: build, ctest, 1x and 2x snapshots in both themes, commit, report.
   - Held until 2026-12-04: six audit items and the brief leftovers.

## Parent steps after the children finish
5. Check each report and its pictures, and show them to the user in Review "Eureka".
6. Merge the branches into ambika-parity only when the user says so. Watch for overlaps: ui-round5, preset-folder and colours all touch HardwarePanelView and PixelFaceplateView.
7. Build, run ctest, install the whole bundle (including moduleinfo.json), and check both hashes.
8. The user tests it in Renoise, including the one-click drop-down close from b5b8060, which is not yet checked there.
9. Release:
   - Fill line 20 of D:\000 software projects\eureka-vst\mockups\release\shambika-notes-draft.md.
   - Make the release build and the zip.
   - Push only on a yes typed in session chat.

## Open Review items
- Q115 and Q117 were answered and acknowledged earlier, but are still listed as pending. Close them once checked.
