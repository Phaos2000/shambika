# UI layout audit — drawing-layer correction (2026-12-01)

Goal: distinguish actual clipping from overbroad layout rules without altering either theme's design.

Source backup: %TEMP%\Shambika-layout-layers-20261201-193745-740.
Change: diagnostic LayoutItem.layer, assigned by the actual drawing sequence in both editors. Pixel frame content collection and strict UI audit group/frame/popup comparisons are layer-aware. No rendering coordinates, text, hit targets, audio, parameters or settings were changed. Existing strict rules and failure exit remain. Full click test remains disabled.

Evidence: plugin/build/cpu-10-four-voice/ui-layer-audit-20261201.
Previous strict layout-only count 3543, new count 3426 (Panel 2282->2250, Pixel 1261->1176). All 18 negative inset reports at 1x disappear: background frames previously included foreground dialog controls. No text-overflow reports. All 590 dropdown choices across 32 controls still pass measured ink clearance (minimum 2 base pixels). Full editor snapshot suite passes.

Image comparison: 91/91 Panel and 126/138 Pixel PNGs have identical decoded RGBA pixels versus previous audit. Remaining 12 Pixel images across zooms differ only in LCD focus text (three page states) and preset count display (31 vs 38). Before/after difference crops inspected: no visible geometry changes; these content differences were not controlled by the snapshot harness. No claim of full pixel identity. MOD/MULTI/EXTRAS/OPTIONS/SAVE representative images inspected. Panel table columns and large form panels are intentionally different sizes.

Remaining strict flags: Panel grid 1312, inset 764, group-size 131, centre 27, anchor 8, popup-width 8; Pixel grid 844, inset 191, group-size 24, centre 105, anchor 12. These are findings, not confirmed visual bugs. Next: define local section grids, semantic equal-size groups and appropriate panel vs list geometry requirements from actual layout design, retain hard containment/text clipping checks. Do not globally relax rules or modify original geometry just to reduce counts. Full exhaustive click test not run.

Installed binary unchanged (FB2CE44BCA1A9E74C8453B9546C064CBBD20338EFF037997A16A555ADF01ECBE). Metadata-only changes tested through rebuilt UI executables; production VST3 not rebuilt or installed this round. No commit/push.