# r12 - pixel MOD page and its source / destination lists (all sizes)

Reviewer angle: the pixel faceplate MOD page (matrix 1-8 and 9-14, SLOT, PAGE, NOTES,
MODIFIER boxes) and the source / destination list popups, 1x / 1.5x / 2x, as one whole.
Evidence: `C:\Users\<user>\AppData\Local\Temp\snaps\mod-*.png` and
`D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp` drawModPage
(941-1078), drawModList (1802-1847), showMatrixPage (2162-2171), display grouping (757-785).
Coordinates are 1x canvas pixels (2x PNG / 2).

Already covered elsewhere and not repeated: P4 / R02-06 (row 2 boxes off the grid), R02-09
(6 px gap), R05-2 / R07-11 (NOTES inset), R07-2 (121 px right of the bar), R07-3 / R07-4
(list right hole, list bottom margin), R07-9 / N6 (PAGE box), R08-8 (zero padding), R04-8
("mod n" naming), P10 (maker's print at 560 instead of 592), H5 / H6 (hardware lists).

| id | theme | page | sizes | finding | severity |
|---|---|---|---|---|---|
| R12-1 | pixel | mod matrix | all | AMOUNT column left-aligned: signed numbers' digits do not line up | medium |
| R12-2 | pixel | mod matrix | all | 66 px gutter between AMOUNT and the bar against 8 px between the other columns (refines R07-2) | medium |
| R12-3 | pixel | mod matrix 9-14 | all | Six rows top-anchored: 5 px above, 33 px below in the same window | low |
| R12-4 | pixel | mod (display) | all | After a matrix page switch the display shows eight identical "amt" cells with no slot number | low |
| R12-5 | pixel | mod lists | all | Selected-entry highlight overhangs its group rule by 3 px left, 0 px right | low |
| R12-6 | pixel | mod lists (snapshot) | all | List snapshots show slot 01's list under a SLOT 14 box and a lit 9-14 key | low |

## R12-1 AMOUNT column left-aligned (medium)
- Measured (`mod-9-16-2x.png`, `mod-1-8-2x.png`): every amount starts at 2x x 452 (1x 226,
  line 967). "0" sits under the sign of "+63" / "+16" / "-25"; the units digit of "+63" is at
  1x 238, of "0" at 226. Numbers of one column do not share a digit column. The header display,
  for the same values, right-aligns (`paddedLeft`, line 780), so the page uses two rules for
  one kind of value.
- Why: like goes with like; a numeric column reads as one only when its units align.
- Fix: line 967: `const auto a = valueText (amount).toUpperCase(); canvas.text5 (a, 243 - Canvas::width5 (a), y, ink);`
  (right edge 242, the end of the widest value "+63" at 226; `width5` is PixelGfx.h line 109).

## R12-2 Gutter before the amount bar (medium, refines R07-2)
- Measured (`mod-1-8-1x.png`, lines 965-978): column starts 22 / 42 / 134 / 226; the widest
  source and destination (14 chars, `substring (0, 14)`) end at 125 and 217, so the clear gap
  between text columns is 8 px. The widest amount ends at 243 and the bar starts at 310
  (`400 - 15 * 6`): 66 px clear. R07-2's fix (bar 328..617) widens this gap to 84 px; it fixes
  the right margin by moving the hole to the middle.
- Why: one row, four columns at an 8 px gap and a fifth at 66; the bar reads detached from
  the value it shows.
- Fix: size the bar from the space after the amount column (244..625 = 382 px): segment pitch
  11, width 10, centre `c = 434`: centre mark `fill (c, y - 1, 2, 9)`, right segments
  `c + 3 + s * 11`, left `c - 11 - s * 11`; spans 258..611, 14 px clear on both sides (after
  the amount text and before the fill edge). Drop or right-align "X MOD WHEEL" as R07-2 says.

## R12-3 Matrix 9-14: empty bottom third (low)
- Measured (`mod-9-16-2x.png`): rows at 1x y 133..203 (6 rows), fill 128..243. Text 5 px
  below the fill top, 33 px of empty fill below the last row (2x 430..486). On 1-8 the block
  is 5 / 5. The loop (line 950) runs `i < 8` and skips slots 15-16 by `continue`.
- Why: unequal vertical margins inside one window, and the two halves of one matrix have
  different proportions.
- Fix: lines 950-954: `const int rows = std::min (8, 14 - first);` loop `i < rows`,
  `y = matrixY + 21 + (8 - rows) * 7 + i * 14` (19 / 19 on 9-14, 5 / 5 unchanged on 1-8).

## R12-4 Display shows eight anonymous "amt" cells (low)
- Measured (`mod-1-8-2x.png` display line 2: "amt 0 : amt 0 : amt 0 : amt 0"). Cause: matrix
  row knobs have no section (lines 984-989, `k.section` empty); `showMatrixPage` sets
  `focus = {}` (line 2168), and the display (line 759) then groups every knob whose section
  is empty, i.e. the eight row knobs, all named "amt" with no slot number. After a click on a
  row the same display shows the SLOT box (src / dst / amt), so the display's grouping changes
  with how the user got there.
- Why: grouping by function; one display, one grouping per page state, and cells that cannot
  be told apart carry no information.
- Fix: line 2168: replace `focus = {};` with
  `focusParameter ("mod" + juce::String (selectedSlot + 1) + "_amount");` (as selectSlot does,
  line 2221), so the display always shows the selected slot's SOURCE / DEST / AMOUNT.

## R12-5 List highlight off its rule (low)
- Measured (`mod-list-source-2x.png`, `mod-list-destination-2x.png`): group rule x..x+77
  (ENVELOPES / OSCILLATORS 22..99, line 1829 `pitchX - 8`); selected fill x-3..x+77 (19..99,
  line 1837 `x - 3`, width `pitchX - 5`). 3 px overhang on the left, none on the right. In
  the matrix the same highlight is inset 3 / 3 inside its fill (17..622 in 14..625).
- Why: the same selection bar has symmetric margins in the matrix and asymmetric ones in the
  list that covers it.
- Fix: lines 1837 and 1843: `x - 3, ..., pitchX - 2` (19..102, 3 px past the rule on both
  sides), or `x, ..., pitchX - 8` (flush with the rule) with the check mark at `x + 2`.

## R12-6 List snapshots show an impossible page state (low, evidence)
- Measured (`mod-list-source-*.png`, `mod-list-destination-*.png`): band "SLOT 01 SOURCE /
  DESTINATION" over a SLOT 14 box, NOTES for slot 14 and the 9-14 key lit. `showList`
  (PixelFaceplateView.h line 60) sets only `listId`; the test (`editor_snapshot.cpp` 225-229)
  calls `selectSlot (13)` first. In use every path to a list sets `selectedSlot` first
  (lines 1003-1004, 1029-1030), so the plate never looks like this, but every reviewer of the
  list reads a page whose title and SLOT box disagree.
- Fix: PixelFaceplateView.h line 60: in `showList`, set
  `selectedSlot = engineId.substring (3).getIntValue() - 1; matrixPage = selectedSlot / 8;`
  before `openList`.

Checked and fine: amount bar symmetric about its centre (310..504, centre 406-407, 1 px gaps
both sides); matrix rows 5 / 5 in the fill on 1-8; list head rule to first entry spacing equal
in every group; list row pitch 14 = matrix row pitch; MODIFIER boxes on the 120 px box pitch
(10 / 130 / 250 / 370); all three sizes integer-scaled with no per-size drift on this page.
