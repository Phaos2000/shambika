# UI release regression — December 1, 2026

Added independent --release-layout mode to tests/ui_test.cpp. Retains legacy strict grid, inset, centering and exhaustive interaction audit without modifying its existing checks. Release gate checks reported window bounds, ink containment, two-base-pixel plate insets with rounding tolerance, closing-line metadata and comparable renderer size groups. No production UI geometry, DSP or settings changes.

Registered four enabled CTest targets: ambika_ui_release_layout, ambika_ui_selector_fit, ambika_ui_yam, ambika_ui_extras. Build ambika_ui_test and ambika_editor_snapshot before running CTest. Run UI-only via ctest --test-dir build/parameter-readouts -C Release -L ui --output-on-failure from plugin.

Verified 84 closed-page/scale states (40 Panel, 44 Pixel), 12108 bounds, 4052 ink rectangles, 292 size groups, zero failures. Existing rendered selector audit: 590 choices. YAM and EXTRAS targeted interactions passed. All 11 enabled CTest tests passed in 77 seconds, including UI targets twice. Full exhaustive click audit remains disabled and its 3426 prior strict flags are unresolved; the new gate is not exhaustive, does not validate every pixel or every popup/gesture, and does not replace visual/manual acceptance. No deliberate fault-injection test performed.

Backup: %TEMP%/Shambika-ui-release-20261201-194825-952. Raw evidence: plugin/build/cpu-10-four-voice/ui-release-20261201. Installed VST3 SHA256 unchanged: FB2CE44BCA1A9E74C8453B9546C064CBBD20338EFF037997A16A555ADF01ECBE. No rebuild/install of production VST3 or commit/push in this round.
