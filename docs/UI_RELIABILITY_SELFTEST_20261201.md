# UI reliability verification — December 1, 2026

Added two independent CTest targets, ambika_ui_layout_selftest and ambika_ui_release_interactions, to tests/ui_test.cpp and CMakeLists.txt. No production source changes in this round.

Fault detection: synthetic layout records at 1x in each theme, exactly one expected failure per case for out-of-window bounds, text ink overflow, insufficient plate inset, missing table closing line, and inconsistent renderer size class. 10/10 detected. Expected FAIL lines in selftest output are deliberately injected and restored out of the real failure accumulator; missing or unexpected detections fail the test. This verifies the diagnostic predicates, not fault injection into actual renderer output.

Actual synthetic mouse input on live editor components: 8/8 theme/zoom states pass oscillator selector open/close, rapid double-click with no patch edits, open-popup recorded geometry checks, cutoff default reset in one balanced parameter gesture, no collateral parameter changes. These checks are targeted; menu entry selection, other knobs and every page's popup interactions are not exhaustively covered. Legacy strict audit and full click test remain disabled, not falsely passed.

All 13 enabled CTest tests pass (76.77 seconds), six UI tests in 23.92 seconds. Installed binary unchanged, SHA256 FB2CE44BCA1A9E74C8453B9546C064CBBD20338EFF037997A16A555ADF01ECBE. No production rebuild/install or commit/push. Backups verified: %TEMP%/Shambika-ui-reliability-20261201-204047-936. Evidence: plugin/build/cpu-10-four-voice/ui-reliability-20261201.
