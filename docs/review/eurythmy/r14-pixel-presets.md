# r14 - pixel faceplate PRESETS page, save dialog, INIT popup (all sizes)

Reviewer angle: the pixel PRESETS page (search, library list, tags, details, action row),
the save / save-multi dialog and the INIT popup, read as one whole. Already reported and not
repeated here: R02-09 (6 px gaps), R02-10 (column seam 397/404), R04-12 (PRESET box mixes
scopes), R05-5 (dialog caption baseline), R07-10 / P9 (action buttons not spread), P8 (popups
at y 97), R08-4 (name casing), N4 (page names).

Method: colour runs read along single pixel rows and columns of the 1x PNGs in
C:\Users\<user>\AppData\Local\Temp\snaps (presets-1x, save-dialog-1x, options-1x, synth-1x),
spot-checked at 1.5x and 2x (the canvas is scaled whole, so every number below scales by 1.5
and 2). Code: D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp,
drawPresetsPage 1550-1698, drawDialog 1736-1795, drawInitPopup 1863-1881.

| id | theme | page | sizes | finding | severity |
|----|-------|------|-------|---------|----------|
| R14-1 | pixel | save / rename / save-multi dialog | all | Content margin 8 px on the left, 16 px on the right (corrects r07's "8/8") | medium |
| R14-2 | pixel | save dialog | all | Dialog top at y 86 cuts through the header's title bands; right edge 584 leaves a 2 px sliver of the SETUP box | medium |
| R14-3 | pixel | presets (INIT popup) | all | INIT popup x 400-568 is tied to no box; OPTIONS popup is right-aligned to its box (refines P8) | medium |
| R14-4 | pixel | presets | all | DETAILS dot-matrix grid stops 30 px above the bottom of its well | medium |
| R14-5 | pixel | presets | all | Three dark text wells on one page, two text pitches (10 and 9) and two drawing styles | low |
| R14-6 | pixel | presets + save dialog | all | The same tag button is 52 px on a 56 pitch on the page, 56 px on a 60 pitch in the dialog | low |
| R14-7 | pixel | presets | all | Action row 352-391 (40 high) is off the declared row grid (kRowY[3] 328) | low |
| R14-8 | pixel | presets | all | Library scrollbar track: 1 px clear at the top, 5 at the bottom, 3 at the side | low |
| R14-9 | pixel | presets | all | SEARCH dot-matrix grid off-centre in its well (5 left / 8 right); DETAILS is centred (4 / 3) | low |
| R14-10 | pixel | save dialog | all | CANCEL / SAVE gap 8 px; every other button gap in the dialog and on the page is 4 | low |

## R14-1 Save dialog: left content margin 8, right 16 (medium)
- Measured (save-dialog-1x, rows y 145 and 295): dialog frame 55/56 .. 583/584, interior 57..582.
  Left content edge: captions, TAGS label and the "TAB: NEXT FIELD" hint at x 64 (glyphs from 66):
  8 px from the frame. Right content edge: NAME / EXTRA TAGS / AUTHOR / COMMENT wells, the last tag
  button (STRINGS / POLY) and the REPLACE button all end at 567/568: 16 px from the frame.
  r07 (line 144) records the field-column insets as "equal, 8/8"; they are not.
- Code: line 1740 `x0 = 56, w0 = 528, fx = 152, fw = 416`; captions at `fx - 88` = 64 (line 1712),
  hint at `x0 + 8` (line 1784); content right edge `fx + fw` = 568 vs `x0 + w0` = 584.
- Why: one frame, two margins; the dialog reads as shifted left. Same in the save-multi and rename
  variants (same constants).
- Fix: line 1740 `x0 = 60, w0 = 520, fx = x0 + 96, fw = 416` - dialog 60..580 (still centred on
  320), captions and hint at 68 (x0 + 8), content right edge 572 = x0 + w0 - 8. Tag pitch and
  field widths unchanged.

## R14-2 Save dialog overlaps the header band row (medium)
- Measured (save-dialog-1x / -2x): dialog 56..584 x 86..313. The header boxes run y 58..103 with
  their title bands at 92..103 (R05-6). The dialog's top edge at 86 cuts every header box just
  above its band: the PART band shows only x 10..55 ("PART" plus a stub), PAGE, PROGRAM and most of
  SETUP vanish, and SETUP's frame survives as a 2 px sliver at x 585..586 beside the dialog's right
  edge 584 (then the intact OUT box at 592..630).
- Code: line 1740 `y0 = 86`; header boxH 46 from y 58.
- Why: a modal panel either covers a region on the grid or stays clear of it; here it slices the
  header row 6 px above its band and 2 px short of a box edge, so fragments of three boxes read as
  broken parts of the dialog. r02 checked only that the dialog is centred on the canvas.
- Fix: line 1740 `y0 = kRowY[0]` (112): dialog 112..340, inside the page body (ends 52 px above
  the page bottom 392), header untouched and still showing which part is being saved. With R14-1
  the horizontal extent becomes 60..580. Applies to rename and save-multi (same function).

## R14-3 INIT popup belongs to no box (medium, refines P8)
- Measured: presets-1x row y 80: PROGRAM box 326..480, INIT key 451..478, SETUP box 486..586,
  OPTIONS key 488..535, EXTRAS key 540..583. options-1x row y 110: the OPTIONS popup well runs
  366..584/586, i.e. right-aligned to the SETUP box that owns the OPTIONS key.
  The INIT popup (code; no snapshot of it exists) is a well at 400..568 x 98..152: its centre 484
  is the PROGRAM / SETUP seam, it is not under INIT (centre 464), not aligned to PROGRAM (480)
  or SETUP (586), and it hangs under OPTIONS, the other box's key.
- Code: drawInitPopup 1866-1875, literals 399, 400, 408, 97, 98, 105, 127; the OPTIONS popup uses
  the declared kPopX / kPopY / kPopW / popRowY (lines 43-45).
- Why: two header popups, two placement rules; the INIT one floats across a box seam.
- Fix: declare it like OPTIONS: `constexpr int w = 168, x = 326 + 154 - w /* 312, right edge on
  PROGRAM */, y = kPopY;` buttons at `x + 8`, rows `popRowY (0)`, `popRowY (1)`, well height
  `12 + 2 * kPopRowH - 2`. P8's kPopY change then moves both popups together. Add an `init`
  case to plugin\tests\editor_snapshot.cpp so this popup is captured at all three sizes.

## R14-4 DETAILS dot-matrix grid stops short of its well (medium)
- Measured (presets-1x col x 412): DETAILS black interior 237..340; dot-matrix cell rows from 241
  on a 9 px pitch, last cell row 304..310, then 30 px (311..340) of plain black. The SEARCH well
  (row y 131) shows cells across its whole width, and blank lines inside DETAILS do show cells
  (row 286..292), so the grid simply ends where the text ends.
- Code: lines 1650-1664: `lines.removeRange (11, lines.size())` caps the text at 11 lines but
  never pads it; `canvas.vfd` draws cells only for lines given. 11 x 9 = 99 = 241..339 fills the
  well exactly.
- Why: the display glass changes height with the amount of text; in the empty state (the first
  view of the page) the lower quarter of the DETAILS display is a dead area unlike every other
  VFD on the faceplate.
- Fix: after line 1663 add `while (lines.size() < 11) lines.add ({});`.

## R14-5 Three text wells, two pitches and two dialects (low)
- Measured (presets-1x): LIBRARY rows at y 172, 182, 192 ... (pitch 10, plain 5 px text on black,
  no cell grid); DETAILS rows at 241, 250, 259 ... (pitch 9, dot-matrix cells); SEARCH one row of
  dot-matrix cells. LIBRARY and DETAILS sit side by side; their rows coincide nowhere.
- Code: line 1572 `y = libY + 18 + i * 10` with `canvas.text5`; lines 1558 and 1664 use `canvas.vfd`.
- Why: like is not with like: three identical black wells on one page, one of them a different
  display technology and rhythm.
- Fix: library on the VFD pitch: `y = libY + 18 + i * 9`, `kLibraryRows = 19` (line 26;
  170..340 fits the 166..340 interior), and draw a blank `canvas.vfd` row of cells behind each
  line before the text so the list shows the same glass. If cells behind inverted selection are
  unwanted, at least share the 9 px pitch.

## R14-6 Tag buttons: two sizes for one control (low)
- Measured: presets-1x row y 135: TAGS buttons start 407, 463, 519, 575 (pitch 56, 52 wide);
  save-dialog-1x row y 145: tag buttons start 152, 212, 272 ... (pitch 60, 56 wide). Same labels,
  same function (a tag on/off), 4 px different.
- Code: line 1617 `rightX + 3 + (i % 4) * 56, ..., 52`; line 1756 `fx + (i % 7) * 60, ..., 56`.
- Why: like goes with like.
- Fix: with R02-10 (right column 304 wide): five tags per row at `rightX + 4 + (i % 5) * 60`,
  width 56: 5 x 60 - 4 = 296, 4 px inside the box on both sides, identical to the dialog. Row count
  stays 4 for 16 tags (`i / 5`), tagsH unchanged.

## R14-7 Action row off the row grid (low)
- Measured: presets-1x col x 200: PRESET box frame 351..391 (band 352..363); synth-1x the
  bottom row frame 327..391. Switching between PRESET and any other page moves the bottom boxes'
  top edge by 24 px; the page is the only one whose last row is not kRowY[3].
- Code: line 1554 `actionY = kRowY[3] + 24`, box height 40.
- Why: the page grid is declared as kRowY / kRowH; this row uses neither.
- Fix: declare the short action row once: `constexpr int kActionRowH = 40, kActionY = kRowY[3] +
  kRowH - kActionRowH;` (both in the constants block at line 29-33), use it at line 1554, and use
  the same constants for the EXTRAS bottom buttons when P6 anchors them to the page bottom, so
  the two pages with an action row share one.

## R14-8 Library scrollbar insets 1 / 5 / 3 (low)
- Measured (presets-1x col x 392): interior 166..340; track (thumb 167..187, rest 188..335) runs
  167..335: 1 px clear at the top, 5 at the bottom; bar at x 391..392 with 3 px clear to the
  interior edge 395.
- Code: line 1591 `track = libH - 23, trackY = libY + 15`.
- Fix: `trackY = libY + 17`, keep `track = libH - 23` (169..337): 3 / 3 / 3.

## R14-9 SEARCH cells off-centre (low)
- Measured: presets-1x row y 131: SEARCH interior 12..395, cells 17..387: 5 px clear left, 8 right.
  DETAILS (row y 246): interior 406..627, cells 410..624: 4 / 3, centred. The library text also
  starts at 17 (row y 172), so moving SEARCH alone is enough.
- Code: line 1558 `canvas.vfd (kLeft + 7, ...)` vs line 1664 `rightX + 6`.
- Fix: line 1558 `kLeft + 8` (cells 18..388: 6 / 7), or with R14-5's list cells give the library
  the same start.

## R14-10 Dialog button gap 8 where all others are 4 (low)
- Measured (save-dialog-1x row y 295): CANCEL 416..487, REPLACE 496..567: 8 px apart. Tag buttons in
  the same dialog: 4 px apart (row y 145); PRESET action buttons: 4 px (42 wide on 46 pitch, line
  1671 ff.).
- Code: line 1786 `fx + fw - 152`, line 1789 `fx + fw - 72`.
- Fix: line 1786 `fx + fw - 148` (CANCEL 420..491, gap 4).

## Checked and not reported
- Dialog vertical rhythm: band 86..97, NAME well 106 (8 clear), tag block 136..175 with 10 px above
  and below, text fields on a 26 pitch (6 px gaps), buttons 288..305 with 7 px to the frame:
  consistent grouping (10 between groups, 6 within).
- Library name / tag columns: names truncate at 30 x 6 = 180 px (16..196), tags start at 202;
  tag text ends at most 382, clear of the scrollbar at 391.
- Selected-row highlight geometry: no snapshot with a selected row, so not reported.
