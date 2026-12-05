# r16 - pixel EXTRAS page, OPTIONS popup (7 rows), colours popup

Reviewer r16, read-only. Measured on the 1x PNGs in C:\Users\<user>\AppData\Local\Temp\snaps
(extras-1x, extras-mixed-1x, options-1x, synth-1x; 1.5x and 2x checked by eye, same layout scaled),
by reading single pixel rows and columns. Code: D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp
(constants 29-47, buttonRow 52-72, drawExtrasPage 1447-1545, drawOptionsPopup 1884-1982, drawColoursPopup 2041-2149).
Not repeated: R02-11 (column 2 at 323, frame end 327), P6, P7 (caption case/ink), R04-11 (master drawn as a row),
N1 (one EXTRAS home, settled), R10 L3 (colours popup CPU), R14-3 (INIT popup placement).

| id | theme | page | sizes | finding | severity |
|---|---|---|---|---|---|
| R16-1 | pixel | OPTIONS popup, EXTRAS page | all | Button edges wander row to row: buttonRow sizes buttons by label | medium |
| R16-2 | pixel | OPTIONS popup | all | Popup is 7 rows; rows still not the hardware OPTIONS rows (refines R04-1) | medium |
| R16-3 | pixel | OPTIONS popup | all | Popup top cuts the PROGRAM and SETUP bands (confirms P8) | medium |
| R16-4 | pixel | OPTIONS and colours popups | all | Inner margins 5 top / 7 bottom / 8 right | low |
| R16-5 | pixel | EXTRAS page | all | Three left edges (14/16/18) and three right edges in one box | low |
| R16-6 | pixel | colours popup | all | No snapshot: cannot be verified; code shows the R16-1 and R16-4 causes | low |

Counts: high 0, medium 3, low 3.

## R16-1 Button edges wander row to row (medium)

- Measured, options-1x.png, row y = popRowY(r) + 2, button borders (black) inclusive:
  - theme PIXEL|PANEL, oversamp 2X|4X, jumper 4-POLE|2-POLE: 431-502 | 505-576 (72 / 72), seam 503-504.
  - voices SPLIT 1/2|ALL ON 1, colours DEFAULT|CHOOSE: 431-505 | 508-575/576 (75 / 69), seam 506-507.
  - size 1X|1.5X|2X|3X: 431-462 | 465-505 | 508-540 | 543-575; cards SVF|4P|SMR4: 432-478 | 481-520 | 523-575.
  - So in one 148 px column the two-button seam sits at two places 3 px apart, the left edge at 431 or 432
    and the right edge at 575 or 576.
- Measured, extras-1x.png y 130: every ON body 163-229 (67 px), every OFF body 236-308 (73 px); right column
  476-542 / 549-621. A two-way switch drawn with unequal halves.
- Cause: buttonRow (lines 52-72) gives each button `width7 (label) + 8` plus an even share, then centres the
  remainder with `(room % n) / 2`, so widths and edges follow label lengths.
- Why: the popup is one caption column and one choice column; like choices (two-way, three-way, four-way)
  must share edges, or the column reads as ragged. On EXTRAS, ON and OFF are the same kind of thing at
  different widths.
- Fix: add `equalRow (int x, int w, int n)` next to buttonRow: cell = (w - 4 - 4 * (n - 1)) / n, the 1 px
  remainder (if any) given to the last cell, no centring. Use it in drawOptionsPopup's `row` lambda (line 1896),
  drawColoursPopup rows 0 and 8, and drawExtrasPage line 1492. With kPopButtonW = 144 (kPopW = 216,
  kPopX = 586 - 216 = 370) the inner 140 px divides exactly: 2 x 68, 3 x 44, 4 x 32 with 4 px gaps, and the
  two-button seam lands on the four-button middle seam. Keep buttonRow for action rows (header, EXTRAS bottom
  buttons, dialogs).

## R16-2 OPTIONS rows still differ from the hardware OPTIONS page (medium, refines R04-1)

- R04-1 reported no theme or oversampling row; both are now present (options-2x.png rows 0 and 2). What is
  left: pixel has 7 rows (theme, size, oversamp, voices, cards, jumper, colours), hardware `optionsPage`
  (HardwarePanelView.cpp 1001-1039) has 4 sections (THEME, SIZE, OVERSAMPLING, SMR4 JUMPER). Pixel size offers
  1X 1.5X 2X 3X (line 1913), hardware 1X 1.5X 2X (line 1008). Voices, cards and colours exist only in pixel.
- The comment at line 1907, "The same rows, in the same order, as the hardware OPTIONS page", is false.
- Why: one function (plug-in options) is grouped two ways; the comment hides it.
- Fix: either add VOICES, CARDS and COLOURS sections to hardware optionsPage row 1 (cols 0-1, 3-5, 7-8, the
  same columns as row 0) and a 3X key if the panel can reach it, or reword line 1907 to name the four shared
  rows and state which rows are pixel-only. R04-13 (colours separated from theme/size by four sound rows)
  is still open in the current order: confirms R04-13.

## R16-3 Popup top cuts the header bands (medium, confirms P8)

- Measured: synth-1x.png x 495: SETUP band 5a1008 at y 92-103. options-1x.png x 495: band 92-95, then the
  popup's black surround at 96 and its well from 97. Only 4 of the band's 12 rows show; at 2x the words
  "PROGRAM" and "SETUP" are cut through (options-2x.png y 194).
- Fix: as P8, kPopY = 106 (line 43): surround at 105, one clear row under the band end 103 + the frame line.
  The colours popup follows (same kPopY). Height then ends at 106 + 166 = 272 (or 270 with R16-4).

## R16-4 Popup inner margins unequal (low)

- Measured options-1x.png x 450: well top bevel y 97, clear 98-102 (5), first button border 103. Last button
  border 254, clear 255-261 (7), well bottom 262. Right: last button border 576, clear 577-584 (8), well edge
  585. Caption text starts 374, 7 px inside the well.
- Cause: `h = 12 + rows * kPopRowH` (lines 1886 and 2043) with the first row at y + 7 (line 45) leaves 2 more
  below than above; kPopButtonW = kPopW - 72 ends the buttons 8 px from the right edge.
- Why: a box with one margin on top and others on the sides and bottom is not one proportion.
- Fix: declare `kPopPad = 5`; `h = 10 + rows * kPopRowH` in both popups (bottom clear 5);
  kPopButtonW = kPopW - 64 - kPopPad - 2 (right clear 5). With R16-1's kPopW 216 that is 145; keep 144 for the
  exact 2/3/4 split and accept right clear 6, or widen kPopW to 217.

## R16-5 EXTRAS: three left edges and three right edges in one box (low)

- Measured extras-1x.png: description well left edge x 14 (y 280), bottom buttons left border x 16 (y 312),
  row labels start x 18 (2x x 35), row hit areas start 14. Right: left-column OFF ends 308 (border 309), bottom
  SAVE AS DEFAULT ends 310 (border 311); right-column OFF ends 621, description well right edge 625.
- Code: well `canvas.well (kLeft + 4, descY, w - 8, descH)` (line 1519); bottom `buttonRow (kLeft + 4, 300, ...)`
  (line 1527); rows `buttonRow (x + 150, colW - 154, ...)` (line 1492), labels at x + 8.
- Why: the description well and the action row are stacked under the two columns but share neither column's
  edges, so the page has three left margins and the stacks step by 2-4 px.
- Fix: line 1527 `buttonRow (kLeft + 4, colW - 4, labels)` so the action row ends where the left column's OFF
  ends (both `x + colW - 4`); line 1519 `canvas.well (kLeft + 6, descY, w - 12, descH)` with text at kLeft + 12,
  so the well spans 16-623, the same left edge as the action row and within 1 px of the right-column OFF.
  If R02-11's column widths {310, 304} are taken, derive both from those widths, not from 300.

## R16-6 Colours popup has no snapshot (low)

- C:\Users\<user>\AppData\Local\Temp\snaps has no colours PNG and plugin\tests\editor_snapshot.cpp has no
  colours case, so nothing here could be checked against pixels.
- Code-only (not verified in a PNG, so not scored separately): rows 0 (DISPLAY|LED) and 8 (SHUFFLE|RESET) use
  buttonRow (lines 2069 and 2139), so they get R16-1's unequal halves; rows 4-7 swatches are full width
  (line 2132); h uses the same `12 + rows * kPopRowH` (line 2043), so R16-4's 5 / 7 margins apply.
- Fix: add a `colours` snapshot (showColours with a fixed seed, all three sizes) to editor_snapshot.cpp, then
  apply R16-1 and R16-4 to this popup too.

## Checked and fine

- EXTRAS row pitch 22 = kPopRowH, the same as the popup rows; ON/OFF lit convention (dark, white letters)
  matches the OPTIONS popup and header keys; focused row ink VON in extras-mixed; summary "9 OF 10" / "7 OF 10"
  right-aligned in the band.
- Already fixed items in BRIEF (EXTRAS toggle-back): the EXTRAS key is lit on the page (extras-2x.png).
