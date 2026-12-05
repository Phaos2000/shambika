# r20 - hardware panel: LIBRARY, EXTRAS and OPTIONS pages

Reviewer angle 20. Read-only review of `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp`
(`libraryPage` 1040-1076, `drawList` 1078-1123, `extrasPage` 962-998, `optionsPage` 1000-1038, `rescan` 305-318,
`key` 543-558) against the snapshots in `C:\Users\<user>\AppData\Local\Temp\hardware\`
(`library-*.png`, `extras-*.png`, `options-*.png`, written 2026-11-29 01:19). Pixel values were read from the
PNG files with a decoder, not estimated by eye. Coordinates are 1x unless stated; 2x is the 1x image doubled.

Grid used for checking (`HardwarePanelView.h` 65-66, `.cpp` 220-231): U = 16, column centre `colX(c) = 64 + 64c`,
key top `rowY(r) = 224 + 128r`, key 32 x 16, label plate = text width + 4, letter advance 6 (1.5x: U 24, advance 9,
plate = text + 6).

Not repeated here (already reported, checked and still true in this build): H5, H9, R03-7, R03-8 (library window
and ACTIONS), R06-3 (SAVE LED), R07-5, R07-6 (empty rows, TAGS rule one column short), R04-1, R04-6, R04-7
(OPTIONS contents, SIZE twice, DEFAULT under SET ALL), R08-4 (preset name case), N2-N5 (EXTRAS / LIBRARY naming
and toggle-back).

## Findings

### R20-1 (high) - LIBRARY list: every factory preset is listed twice, in two different orders
- Theme / page / size: hardware, library, all.
- What: `rescan()` lines 308-311 first appends `PresetManager::factoryPresets()` and then appends
  `audioProcessor.presets().scan()`. But `scan()` (`PresetManager.cpp` 163) itself starts from
  `factoryPresets()`, adds the user folder and sorts by name. The list therefore holds the 128 factory presets
  (`EurekaFactory.h` line 396) in bank order, followed by the same 128 again merged alphabetically with the user
  presets: at least 256 entries, 9 pages of 30.
- PNG evidence: `library-1x.png` page 1 reads JUNON, MOOF?, MOONRISE, BASIC, VIRGIN, FLO BASS ... (rows at
  y 326-485, x 56 / 296 / 536) - bank order, not the alphabetical order `scan()` returns and the pixel theme
  shows (`PixelFaceplateView.cpp` 2485 uses `presets.scan()` alone).
- Why: the same thing appears twice in one list, and the two themes order the same library differently. A list
  that is neither one order nor one copy cannot read as a whole.
- Fix: `HardwarePanelView.cpp` lines 307-311, replace both loops with `library = audioProcessor.presets().scan();`.

### R20-2 (high) - EXTRAS: label plates overlap, steal each other's clicks and overhang the rule (confirms H1 / R08-7, adds measurements)
- Theme / page / size: hardware, extras, all.
- What, 1x (`extras-1x.png`, plate row y 382-392): plates measured at x 54-74, 106-150, 158-226, 237-275, then
  one unbroken white band 289-546 (YAM SHAPES, VOICE ROUTING, OWN OUTPUTS, OUTPUT GAIN fused) and another
  551-680 (4P MODES, TUNED WHISTLE fused). Computed plates: YAM SHAPES 289-352, VOICE ROUTING 344-425,
  OWN OUTPUTS 414-483, OUTPUT GAIN 478-547, 4P MODES 551-602, TUNED WHISTLE 600-681. Overlaps 9, 12, 6 and 3 px;
  the later plate paints over the earlier, so the screen reads "YAM SHAPE", "VOICE ROUTI", "OWN OUTPUT:".
  1.5x (`extras-1h5x.png`, y 573): fused bands 433-819 and 826-1020; VOICE MODES (236-339) is 104 px on a 96 px pitch.
- New, click areas: `key()` line 552-553 sizes the click area to the plate (`w = max (KW, textWidth + 2 PAD)`),
  and `controlAt` (line 1163) tests the last-added control first. A click on the right-hand 9 px of the
  YAM SHAPES plate toggles VOICE ROUTING; likewise 12 px of VOICE ROUTING toggle OWN OUTPUTS and 6 px of
  OWN OUTPUTS toggle OUTPUT GAIN.
- New, rule: the ADDITIONS rule ends at x 664 (`colX(9) + HK`) but the TUNED WHISTLE plate runs to 680
  (1.5x: rule 996, plate 1020). It is the only plate on the panel that passes the end of its section rule.
- Why: the column pitch is 64; any plate wider than 60 breaks the one grid every other key row keeps.
- Fix: as H1 - labels of at most 9 characters (9 x 6 - 1 + 4 = 57 px at 1x, 9 x 9 - 1 + 6 = 86 px at 1.5x) in
  `Extras.cpp` lines 12-40 (third field): VOICE MODE, YAM, ROUTING, OWN OUTS, OUT GAIN, WHISTLE. Add
  `jassert (textWidth (label) + 2 * g.PAD <= 4 * g.U - g.PAD)` in `key()` so it cannot return.

### R20-3 (medium) - LIBRARY: nine pages of names and nothing says which page is showing
- Theme / page / size: hardware, library, all.
- What: `drawList` shows 30 names from `libraryTop`; UP / DOWN (lines 1063-1071) move by 30. Nothing on the
  page or the display gives the position or the total: the display's second line is the fixed word "preset"
  (line 622-624, seen at y 100-114 in `library-1x.png`), the window has no heading (R03-8), and UP / DOWN are
  drawn the same at the first and last page, where they do nothing. The keys pass no note, so touching them
  shows "library up" over an empty second line (lines 606-612). The mouse wheel over the window does nothing
  (`mouseWheelMove` line 1387 returns when the control has no parameter).
- Why: every other paged thing on this panel says where it is ("mod 2/2", "seq 2/2" on the display). The
  library, the longest list, is the one that does not.
- Fix: line 623, on `page_model::kPresets` write
  `"preset " + String (libraryTop + 1) + "-" + String (jmin (libraryTop + 30, size)) + " of " + String (size)`
  (at most 23 characters); give UP / DOWN the same text as their note (lines 1063, 1065); in `mouseWheelMove`
  step `libraryTop` by 10 when the pointer is inside the list window.

### R20-4 (medium) - a lit key disappears into the panel; on EXTRAS that is 11 of the 14 page keys
- Theme / page / size: hardware; library, extras, options (and every lit key elsewhere); all sizes.
- What: the pressed sprite (`resources\hardware\keydown_1x.png`, `keydown_1h5x.png`, drawn at line 548) is
  #131518 with a black edge. Measured on the ALL key, `library-1x.png` x 48-79, y 224-239: 420 px #131518,
  60 px #000000, 32 px panel colour. The panel is #0a0b0d: contrast 1.08 to 1. The raised key next to it
  (BASS, x 112-143) is #272a2e with a #474a50 edge, 1.37 to 1 plus the lit edge. #131518 is also the fill of
  the list window, so a pressed key and a recessed window are the same ink.
- Effect: on `extras-1x.png` the master key and all ten ADDITIONS keys are pressed, so rows 0-1 show eleven
  LEDs and eleven plates with no visible keys between them, beside three clearly drawn SET ALL keys. On
  `options-1x.png` the selected key of THEME, SIZE and OVERSAMPLING vanishes while its neighbours stand out.
- Why: the selected control is the one drawn weakest; a row of like keys reads as two unlike kinds.
- Fix: redraw the two `keydown` sprites with the raised key's #474a50 as a 1 px outline on all four sides
  around the #131518 face (same 32 x 16 and 48 x 24 boxes). No code change.

### R20-5 (medium) - the panel's two lists select in two different ways, and the library opens with nothing marked
- Theme / page / size: hardware, library versus the MOD source / destination list, all.
- What: MOD list (lines 1517-1523): the current value is always marked, with a full-width white bar plus a
  tick, and one click applies it. Library (lines 1103-1108): a white bar without a tick, `colW - U` = 224 px
  wide in a 240 px column, marks only a row the user has clicked; `rescan()` line 317 resets it to -1 on every
  page entry, tag press and part change. In `library-1x.png` the window holds 3029 px of grey text and no white
  pixel: the loaded preset ("Vox Choir*" on the display) is not marked, and LOAD (line 1058-1062) silently does
  nothing until a row is clicked.
- Why: like does not go with like - two lists in one theme, two meanings of the white bar (current value there,
  pending choice here), and a key that looks live but is dead.
- Fix: in `rescan()` after line 316 set `librarySelected` to the entry whose name equals
  `audioProcessor.presets().presetName (editedPart)` and `libraryTop` to its page (`index / 30 * 30`); draw the
  tick in `drawList` as line 1522 does; load on double click in `mouseDoubleClick` (line 1337).

### R20-6 (medium) - OPTIONS, SMR4 JUMPER: both LEDs dark for two different states, against the rule used on MULTI 2/2
- Theme / page / size: hardware, options, all.
- What: `options-1x.png`, LED row y 212: SMR4 JUMPER LEDs at x 701-706 and 765-770 are both #1c1f23 (off),
  while THEME, SIZE and OVERSAMPLING each show exactly one green LED (x 125-130, 253-258, 509-514). Line 1033:
  `on = smr4Cards > 0 && ...`, drawn `Led::Off` otherwise, so "no SMR4 card fitted" and "cards disagree" both
  look like this. On MULTI 2/2 the same jumper uses a different rule (line 954): a voice without an SMR4 card
  gets `Led::None`, no LED at all.
- Why: one setting, two LED rules on two pages; and a group of selector keys with nothing selected reads as
  broken next to three groups that always show one.
- Fix: line 1034, LED argument `smr4Cards == 0 ? Led::None : on ? Led::Green : Led::Off`, and when
  `smr4Cards == 0` pass the note "no smr4 card fitted" as line 955 does.

### R20-7 (low) - OPTIONS: two plates read "2X" in one row and mean different things
- Theme / page / size: hardware, options, all.
- What: `options-1x.png` plate row y 254: "2X" at x 377-391 (SIZE, window scale, line 1008) and "2X" at
  x 505-519 (OVERSAMPLING, line 1017), 128 px apart, identical lettering. Both are lit together whenever the
  window is at 2x.
- Why: identical plates on unlike controls (the same fault as N3's two EXTRAS plates).
- Fix: line 1017, plate `"OS " + String (factor) + "X"` (5 characters, 33 px, inside the 64 px pitch).

### R20-8 (low) - LIBRARY: grey ink means "factory preset" here and "fixed, cannot be turned" on knobs
- Theme / page / size: hardware, library, all.
- What: line 1112 draws factory names in `kGrey` (#7a7e85) and user names in `kLegend` (#f6f6f2). Elsewhere
  grey is the label of a knob that has no editable value (line 458) and the "not on the hardware" mark (H6).
  With R20-1 fixed, a default install still shows 128 grey names and no white one: the whole list reads as
  disabled (text contrast 4.5 to 1 against 16 to 1 for every other legend on the panel).
- Why: one ink, three meanings.
- Fix: line 1112, draw every name in `kLegend`; if the factory / user difference must show, prefix user presets
  with the tick glyph used at line 1522.

### R20-9 (low) - EXTRAS: SET ALL shows no state, and the page gives no summary the pixel theme gives
- Theme / page / size: hardware, extras, all.
- What: in `extras-1x.png` all eleven LEDs are green, yet ALL ON (x 237-275 plate, key at 240-271, y 224) is
  drawn raised with no LED, as is HARDWARE when everything is off (lines 993-996, `Led::None`). The pixel
  EXTRAS band prints `page_model::extrasSummary` ("HARDWARE", "ALL ON", "9 OF 10"; `PageModel.cpp` 85-95); the
  hardware display's second line says only "extras" (line 622-624).
- Why: the same page states its overall condition in one theme and not in the other.
- Fix: line 623, on `page_model::kExtras` write `"extras  " + extrasSummary (...).toLowerCase()` with the same
  arguments the pixel theme passes at `PixelFaceplateView.cpp` 1452-1453 (`audioProcessor.extrasMasterOn()`, `audioProcessor.extrasMask()`).

## Corrections to earlier findings (not counted)
- R03-7 gives the library window as x 40..752 with columns at 56, 282, 508 (column width 226). Measured in
  `library-1x.png`: frame x 40 (black) to 791 (#474a50), y 310 to 520; column text starts at x 56, 296, 536;
  column width 240 = 15 U (`x1 = colX(11) + HK` = 792, line 1081). The columns are therefore at 3.5 U, 18.5 U and
  33.5 U: on the half-unit grid but not on the key columns (64, 128, ...). R03-7's line pitch of 17 px and the
  unequal inner margins (16 above, 35 below the text) are confirmed: rows at y 326-332 ... 479-485.
- N7 notes two meanings of the orange LED (part sounding, second half of a page). `extrasPage` line 980 adds a
  third: an addition that is on while the master is off. Code only; the snapshots show the master on.

## Checked and holding
- OPTIONS section rules: 40-152, 232-408, 488-600, 680-792; the three gaps are all 80 px (one empty column).
- OPTIONS and EXTRAS LEDs sit 16 px above the key top on the column centres (x 61-66 for column 0, 125-130 ...).
- Library window top (y 310) equals the top of the ACTIONS title; its bottom (521) equals the bottom of the
  INIT / RESCAN plates; the 80 px gap to ACTIONS (792 to 872) equals the OPTIONS section gap.
- Library text contrast (#7a7e85 on #131518) is 4.5 to 1: legible; the objection in R20-8 is the meaning of the ink.
- TAGS plates all fit the pitch at both sizes (widest, STRINGS and TEXTURE, 46 px at 1x and 69 px at 1.5x).

## Counts
High 2 (R20-1, R20-2), medium 4 (R20-3 to R20-6), low 3 (R20-7 to R20-9). Total 9.
