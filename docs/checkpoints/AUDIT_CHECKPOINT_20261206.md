# Checkpoint 2026-12-06: audit decisions paused for the day

Branch ambika-parity. Nothing pushed. Paused on phaos's word ("pause shambika work for today").

## Committed locally today
- d7bee50 Preset manager hardening and audit tests
- b289005 Preset test: concurrent saves wait until both programs are sampled
- 358cbe2 Docs: mark superseded parity notes (2026-12-06 decisions)

## Uncommitted, and why
These changes are mixed in shared files with work that has not been built, so none of them could be committed on its own today.

| Piece | State | Files |
|---|---|---|
| Wording, 4P shown again, library layout, save-name, OPTIONS closes EXTRAS (decide-ui) | Done and tested: editor_snapshot audits 0 failures, ui_test release-layout and release-interactions ALL CLEAR. preset_test not run. | parameters.cc, PageModel.h/.cpp, PluginParameters.cpp, PixelFaceplateView.cpp, HardwarePanelView.cpp, ThemePalette.h, Extras.cpp, preset_test.cpp (4P block near line 1572) |
| CC 121 reset, 1 MB preset cap, host-state safety check, saveMultiTo fix (decide-engine) | engine_test 310 passed, 0 failed. preset_test: two compile errors fixed in source but not rebuilt or run. | part.cc, AmbikaImport.h/.cpp, PluginProcessor.cpp, PresetManager.cpp, engine_test.cc, preset_test.cpp (lines 628-833, and the 8 MB test near 3567) |
| Copy, paste, swap and undo (decide-clipboard, item 33 "match hardware") | Written, never compiled. | new plugin\source\StorageClipboard.h; PluginProcessor.h (lines 16, 75, 312); HardwarePanelView.cpp (647, 3224, 3256-3267); PixelFaceplateView.cpp (~2408-2430, 3186, 3193, 4413); ui_test.cpp (CLIPBOARD TESTS block) |

Not ours, leave alone: CMakeLists.txt, engine.cc/.h, analog.*, resampler.*, dsp_cpu.*, *_avx2.cc (CPU thread); ambika_filters.h, ambika_whistle_table.h, filter_bench.cc, filter_render.cc, docs\filters\ (filter thread); note_level_test.cc. Also untracked and not to be committed: tools\ (VST3 SDK clone used for the validator, 47 passed / 0 failed).

## Copy, paste, swap and undo: progress
Firmware study: D:\000 software projects\eureka-vst\work\decide\clipboard-firmware.md.
Hardware model being copied: one clipboard per object type (PATCH, SEQUENCE = part bytes 8-79, PROGRAM, MULTI) plus one "previous" slot. SWAP = snapshot, copy, then load the previous clipboard. A snapshot is taken before paste, swap, INIT and loading a modified library item. VERSIONS keys: copy | swap | paste | << | >> | keep.

Done in source: the StorageClipboard class; processor ownership and accessor; VERSIONS box on the library page in both themes (ACTIONS moved to rows 1-2); snapshot hooks on INIT and library load; ui_test --clipboard tests.

Not done: first compile and fixes; snapshots of the library page in both themes; editor_snapshot --audit-pages; ui_test --release-layout, --release-interactions, --cli, --clipboard.

Known differences from hardware (to note in PARITY_DECISIONS once it works): no persistence across sessions; no hold-S8 shortcuts; no EXIT key; object type follows the library filter; << enters VERSIONS and steps back in one press.

## Resume order
1. decide-engine: run D:\000 software projects\eureka-vst\work\decide\build-engine\build.cmd (low priority), then preset_test plain and with AMBIKA_AUDIT=1, and engine_test. Expect the 8 MB audit test to report a clean refusal.
2. decide-clipboard: run D:\000 software projects\eureka-vst\work\decide\clip\build.ps1 (builds into work\decide\build-clip), fix compile errors, snapshot into work\decide\clip-snapshots, run the four ui_test modes and the page audit.
3. Commit locally in three groups, using partial staging where files are shared: (a) wording/4P/layout UI, (b) engine and preset fixes, (c) clipboard.
4. Report to phaos.

Ledger (work.js): decide-ui and decide-tidy done; decide-engine and decide-clipboard owe the steps above; parent self entry audit-decisions-20261206.

## Held for phaos at the PC
- 24: install the built plugin (copy the whole VST3 bundle including moduleinfo.json).
- 35: clean up the old C: items (needs phaos's per-folder approval).

## Routed elsewhere
- 28 (4PM resonance scaling): filter thread.
- 32 (expf choice): CPU thread.

## Update 2026-12-06 (cloud, Linux build)
- Everything builds. engine_test 310 passed; preset_test 0 failures, plain and with AMBIKA_AUDIT=1 (the 8 MB file is refused cleanly; the MIDI slot section no longer hangs); ui_test --release-layout and --release-interactions ALL CLEAR; ui_test --clipboard 69 checks, 0 failures; editor_snapshot --audit-pages 0 failures.
- Fixed: on the hardware theme the VERSIONS box was one grid row high and cut its second row of plates (<< >> KEEP) off; ACTIONS and VERSIONS now share rows 1-3 with five key rows on the 60 px pitch.
- preset_test: the case-only duplicate check only expects a refusal on case-insensitive file systems, and the read-only overwrite check is skipped when the account can write read-only files (root). Both still run on Windows.
- Clipboard declared differences recorded in docs/PARITY_DECISIONS.md.
- Still for phaos at the PC: item 24 (install) and item 35 (C: cleanup). A Windows build should rerun the four ui_test modes once.
