# r07 - Empty space (both themes, every page)

Angle: unexplained holes, cramped areas, unequal margins inside sections.
Already covered by r01-r03 and not repeated here: R01-4 (hardware synth row 1 cols 14-15),
R02-10/11/12, R03-6/7 (MOD list window side margin, library line pitch). r03 explicitly
left the hardware sub-page holes and the MOD list bottom gap to this review.

Measurements: pixel theme in 640x400 canvas units (2x PNG divided by 2); hardware theme
at 1x (U = 16, colX(c) = (4+4c)U, rowY(r) = (14+8r)U, HK = 24).

Counts: 1 high, 5 medium, 5 low.

---

## R07-1 Hardware MOD 2/2 (modifiers): three-quarters of the page empty - HIGH
- Theme: hardware. Page: mod, sub-page 2/2 (`mod-modifiers`). Sizes: all.
- What: INPUT 1 / OPERATOR / INPUT 2 sections occupy cols 0-3 of rows 0-2
  (HardwarePanelView.cpp, modPage subPage 1, lines 866-876). Cols 4-15 of rows 0-2 are
  empty: a 768 x 384 px hole at 1x (x about 320..1088, y rowY(0)..rowY(2)+HK).
- Why: the page is grouped by control type (all IN 1 knobs, then all OP, then all IN 2)
  and squeezed to the left quarter, so the four modifiers are not readable as four units
  and the panel loses its proportion. The pixel theme groups the same data per modifier.
- Fix: four sections `MODIFIER 1..4`, each span 3 (IN 1 / OP / IN 2 on rows 0-2), at
  cols 0, 4, 8, 12 (`section(gr, "MODIFIER n", 4*n, 3, 0)`), leaving one empty gutter
  column between sections, the same gutter used on the synth page.

## R07-2 Pixel MOD matrix: amount bar leaves 121 px empty on the right - MEDIUM
- Theme: pixel. Page: mod 1/2 (`mod-1-8`, also 9-14). Sizes: 1x, 1.5x, 2x.
- What: matrix fill spans x 14..625 (PixelFaceplateView.cpp drawModPage, line 941 ff).
  Text starts at x 22 (left inset 8). The amount bar is centred at x 406
  (`canvas.fill(406, y-1, 2, 9)`, segments `409+s*6` / `400-s*6`, 5 wide), so it spans
  310..504. x 505..625 is empty on every row except slot 14, where "X MOD WHEEL" is drawn
  at x 522. Right inset 121 against a left inset of 8.
- Why: unequal margins inside one section; the row reads as left-heavy and the empty
  band has no function.
- Fix: segment pitch 9, width 8, centre at c = 472: right segments at `c+3+s*9`, left at
  `c-9-s*9`, spanning 328..617 (right inset 8, equal to the left). Drop the per-row
  "X MOD WHEEL" tag (NOTES already explains slot 14) or right-align it at 617.

## R07-3 MOD destination list: right-hand hole, both themes - MEDIUM
- Theme: both. Page: mod, list popup (`mod-list-destination`). Sizes: all.
- Pixel: drawModList (line 1802 ff) uses fixed `pitchX = 86`, `x0 = 22`. With 7 source
  groups the rules end at 615 (inset 8/10, fine). With 6 destination groups they end at
  530: x 531..625 empty (95 px; 2x PNG x 1060..1255).
- Hardware: groups at `colX(2*gi)` (line 1445 ff); 6 destination groups end at 792,
  cols 12-13 (x 800..920) empty inside the window that runs to colX(13)+HK+U.
- Why: the same list frame has balanced margins for one list and a 95 px / 2-column hole
  for the other; the window size is not derived from its contents.
- Fix: pixel line 1815 `pitchX = (kRight - kLeft - 16) / (int) groups.size()` (604/n,
  equal insets for any group count). Hardware: spread groups with
  `colX(gi * 14 / groups.size())`, or set x1 from the last group used.

## R07-4 MOD list window: bottom margin much larger than top - MEDIUM
- Theme: both. Page: mod list popups. Sizes: all.
- Hardware: window bottom y1 = rowY(2)+2U+FH+U (about 535); longest group's last entry at
  about y 403: 128 px empty below, against about U (16) above the first entry.
- Pixel: rows start at rowsY 133 (top inset 5 from the fill top 128); longest source group
  ends at about 223 against a fill bottom of 243: bottom inset 20 vs top 5.
- Why: unequal vertical margins inside one frame; the frame is sized for the page grid,
  not for the list.
- Fix: hardware drawModList: `y1 = rowY(0) + U + 2U * maxEntries + U`. Pixel: centre the
  block, `rowsY = 128 + (115 - (maxEntries*rowPitch - 2)) / 2`, or start at 128+5 and end
  the fill at last row + 5.

## R07-5 Hardware sub-pages with large unused areas - MEDIUM
- Theme: hardware. Pages: multi 2/2, seq 2/2, extras, options. Sizes: all.
- What (from HardwarePanelView.cpp page functions and the 1x PNGs):
  - multi 2/2: POLE MIX / FLAVOUR / SMR4 JUMPER at cols 0-5; cols 6-15 of rows 0-2 empty
    (640 x 384 px).
  - seq 2/2 (`seq-arp`): LENGTH cols 0-2, ARPEGGIATOR cols 4-8 on row 0; cols 9-15 empty
    (448 px wide), rows 1-2 empty.
  - extras: row 0 holds EXTRAS (col 0) and SET ALL (cols 2-4), cols 5-15 empty; ADDITIONS
    row 1 cols 0-9, cols 10-15 empty; row 2 entirely empty.
  - options: row 0 only (THEME 0-1, SIZE 3-5, OVERSAMPLING 7-8, SMR4 JUMPER 10-11);
    cols 12-15 and rows 1-2 empty.
- Why: every page shares one fixed panel size; these pages fill a top-left corner and
  leave the rest blank, so the panel does not read as one proportioned whole from page
  to page. Confirms r03's hand-off note.
- Fix: per page, distribute sections over the 16-column grid rather than packing left:
  multi 2/2 spans 4/4/4 at cols 0, 5, 10 (or move the three sections onto rows 0-1 of
  the 1/2 page's empty cols 13-15); seq 2/2 ARPEGGIATOR spans 8-10 cols; extras ADDITIONS
  wrapped to 5 keys x 2 rows at cols 0-9 rows 1-2 with SET ALL moved to row 0 cols 11-15;
  options sections at cols 0, 4, 8, 12 (span 3 each).

## R07-6 Hardware multi 1/2 and library: single empty grid cells at the right edge - MEDIUM
- Theme: hardware. Pages: multi 1/2, library. Sizes: all.
- What: multi 1/2 puts VOICES at cols 14-15 row 0 while rows 1-2 cols 13-15 are empty.
  Library: TAGS spans 15 (cols 0-14) so its rule ends at x 984 while every other row ends
  at 1048; ACTIONS row 2 has INIT/RESCAN at cols 13-14 and col 15 empty.
- Why: rows end at different x, so the right edge of the panel is ragged.
- Fix: library TAGS span 16; ACTIONS row 2 spread INIT/RESCAN to cols 13 and 15 or give
  ACTIONS span 2 (cols 14-15). Multi 1/2: move VOICES to rows 1-2 cols 13-15 below the
  part matrix's last column, or extend the part matrix to col 15.

## R07-7 Pixel MULTI description well: cramped and vertically off-centre - LOW
- Theme: pixel. Page: multi (`multi`, `multi-cards`). Sizes: all.
- What: well at (10, 292, 146, 99), fill 12..153 x 294..386. Text at
  `canvas.vfd(kLeft + 5, y2 + 70, lines, 23)` (lines 1229-1233): x 15..151 (insets 3 left,
  2 right), y 296.. (inset 2 top); with 9 lines the block ends at 375, bottom inset 11.
- Why: insets 3/2 horizontally and 2/11 vertically in one well; the NOTES well on the mod
  page centres its text (15/16), so like is not treated like like.
- Fix: lines 1231-1233: x = kLeft + 4 and `y = 294 + (93 - (n*9 - 2)) / 2`, wrap at 22
  columns (insets 6/6 horizontally, centred vertically).

## R07-8 Pixel SEQ RHYTHM cells: unequal insets - LOW
- Theme: pixel. Page: seq. Sizes: all.
- What: box x 326 w 304, fill 328..627 x y+14..y+60. `cellsX = x + 8`,
  `cellsW = w - 16`, `cx1 = ... - 4` (drawSeqPage about line 1321-1340): cells 334..618,
  insets 6 left / 9 right. Cells start at y+22 (top inset 8), numbers end at y+46
  (bottom inset about 14).
- Why: unequal margins inside one section.
- Fix: `cellsW = w - 12` (6/6); move cells to y+25 (11/11).

## R07-9 Pixel MOD PAGE box: empty label band and off-centre buttons - LOW
- Theme: pixel. Page: mod. Sizes: all.
- What: PAGE box at x 10 w 76 (lines 1010-1018). The label band at y 308..319 is drawn but
  carries no text; buttons at y 282..299 sit 14 px below the title band's content edge and
  8 px above the empty band.
- Why: an unexplained, function-less band; vertical margins 14/8 around the buttons.
- Fix: put a label in the band ("SLOTS 1-8 / 9-14") like every other section, or drop the
  band and centre the buttons (y = box content top + (content h - 18) / 2).

## R07-10 Pixel PRESETS action box: 67 px empty right of the buttons - LOW (confirms P9)
- Theme: pixel. Page: presets. Sizes: all.
- What: drawPresetsPage (line 1550 ff): buttons from kLeft+2 (12) to kLeft+232+88 = 330;
  the box ends at 397: 67 px empty right, 2 px left. READ ONLY at 336 fills part of it only
  for factory presets.
- Why: unequal margins inside one section. Confirms P9.
- Fix: as P9 - distribute the buttons across the box (pitch = (385 - 12) / n) and draw
  READ ONLY in the box's title band instead.

## R07-11 Pixel text wells: three different inset rules - LOW
- Theme: pixel. Pages: mod (NOTES), presets (DETAILS), multi (description).
- What: NOTES text centred (15 top / 16 bottom); DETAILS vfd at rightX+6 = 410 with fill
  from 406 (inset 4 left / 2 right); multi description 3 left / 2 right (R07-7).
- Why: three wells of the same kind use three inset rules.
- Fix: one helper constant `kWellInset = 6` in PixelFaceplateView.cpp used by all three
  vfd calls, with vertical centring as NOTES already does.

---

Checked and dropped: MIDI list right margin on the multi page (6/6 with a full 16-character
name; varies only with name length); extras rows left 6 / right 5 (content-driven, 1 px);
save dialog (insets on the field column are equal, 8/8, no unexplained hole).
