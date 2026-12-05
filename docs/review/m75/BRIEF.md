# M75 adversarial UI attack - shared brief (read-only review)

You are one of 20 hostile reviewers of the Shambika editor (a JUCE plug-in) in D:\000 software projects\eureka-vst. Each reviewer has ONE angle (given in your prompt). Do NOT edit any project file. Do not build. Do not run git commands that change anything.

## What changed (uncommitted work on branch ambika-parity, under test)
- M71/M70: every list is a drop-down anchored at the cell that opened it, sized to fit, scrolls (wheel, scroll bar), keeps the current item visible. MOD SOURCE/DEST open from their matrix cells. Pixel card settings (jumper, pole mix, flavour) are a drop-down at the card key.
- M72: the separate SLOT box (a second editor for the selected mod slot) is removed; each slot is edited in its matrix row only.
- M73: arrow number fields: upper half adds 1, lower half subtracts 1; holding repeats (immediate step, 350 ms delay, then 120 ms accelerating to 30 ms); drag and wheel kept. Rules come from SRN-8 (D:\000 software projects\TECH-WIKI\project-knowledge\SRN8_GUI_ARROW_AND_TEMPO_SYNC_AUDIT_20261103.md and SRN8_PLUGIN_WIDE_BUTTON_GEOMETRY_AUDIT_20261105.md).
- M74: OPTIONS, EXTRAS and corner overlays are compact panels anchored to their button; close on a second click, Escape, or a click outside.
- M77/M78: part buttons lose the white outline; a pressed or selected button is never darker than its neighbours; the LED shows the selection.

## Sources
- Code: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp/.h (HPV, hardware theme, 1008x648 base grid), PixelFaceplateView.cpp/.h (PFV, pixel theme, 640x400 canvas), PixelGfx.cpp (pixel drawing primitives).
- `git diff` (read-only) shows the change under test.
- Snapshots of the new build: D:\000 software projects\eureka-vst\mockups\snapshots\m71\after\hardware\ and ...\after\pixel\ (names end -0h75x, -1x, -1h5x, -2x for the sizes). Before: ...\m71\before\. Open images with the Read tool; zoom by reading the 2x version.
- Agreed control rules: D:\000 software projects\eureka-vst\docs\review\20-control-types-review.md. Prior attack (do not just repeat its fixed items): D:\000 software projects\eureka-vst\docs\review\22-ui-attack.md.
- Eurythmy (design requirement): D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md - one grid, one proportion, like goes with like, parts grouped by function.
- User quotes: "the mod section have drop down for source and destination, not a separate window"; "the redundant controls here are exactly that"; "not sure the voice boxes need a white outline - no other button does, and the LED already tells us which one is active".

## Output
Write your findings to C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\89fc6982-dc8e-479a-9712-dbdcce7a2026\scratchpad\m75\<your id>.md as a table: id (e.g. A03-1), theme, severity (high / medium / low), what is wrong (plain words), evidence (file:line and/or snapshot name with pixel coordinates), rule broken (SRN-8, eurythmy, the spec, or a user quote), suggested fix (concrete). At most 8 findings, most severe first. Only report what you verified in the code or the pixels; mark a claim "unverified" if you could not. No padding. Your final reply: one line with the count of findings and the top one.
