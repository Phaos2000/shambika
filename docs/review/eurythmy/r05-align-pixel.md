# r05: pixel faceplate, alignment and spacing of labels, values, captions and text baselines

Sources: D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp (drawHeader 656-736,
drawModPage 941-1078, drawMultiPage 1083-1282, drawSeqPage 1298-1429, textField 1703-1721,
drawDialog 1736-1795), D:\000 software projects\eureka-vst\plugin\source\PixelGfx.cpp (band, button, vfd, text).
PNGs: C:\Users\<user>\AppData\Local\Temp\snaps\*-{1x,1h5x,2x}.png. All coordinates are 1x canvas pixels,
measured per pixel from the 1x PNGs and checked against the 2x PNGs. Nearest-neighbour scaling means every
1x offset appears as 1.5x / 2x the same offset at the other sizes, so all findings apply to all sizes.
Section frames and the column grid are left to r01 / r02 and are not repeated here.

| Id | Theme | Page | Size | Finding | Severity |
|---|---|---|---|---|---|
| R05-1 | pixel | seq (PATTERN) | all | Velocity bar sits on the knob's right-hand tick ring | medium |
| R05-2 | pixel | multi, mod, header | all | Text inset inside black display windows varies from 2 to 15 px; description window bevel 3 px at bottom | medium |
| R05-3 | pixel | seq (RHYTHM) | all | Rhythm cells and numbers off-centre in their black window (6/10 px horizontally, 8/14 px vertically) | low |
| R05-4 | pixel | header | all | Refines R02-03: proposed right-display move would break the shared 5 px vfd inset | low |
| R05-5 | pixel | save dialog | all | Field captions sit 1 px below the field value baseline | low |
| R05-6 | pixel | header vs all pages | all | Header boxes put the title band at the bottom; every page section puts it at the top | low |

## R05-1 (pixel, seq PATTERN, all sizes) Velocity bar covers the knob tick ring. Severity: medium
- seq-1x step 1: knob centre x 29, tick ring radius 16 (kKnobR + 3). The bar is drawn at cx + 15 .. cx + 16
  (x 44-45, y 346-371) and covers the right-hand ticks at (45, 356) and (44, 364); the matching left ticks at
  (13, 356) and (14, 364) are visible, so the ring reads lopsided. The bar touches the knob shadow (x 40-43)
  with 0 px clearance. The unfilled part of the bar is D1 (101418), the plate colour, so only the lit part is
  visible and the bar has no declared extent.
- Why: a value indicator overlaps a neighbouring element's scale; every other indicator on the plate keeps
  clear of the ticks, and the step block is no longer symmetric about its knob.
- Fix: PixelFaceplateView.cpp lines 1405-1407, move the bar to cx + 18 (clear of the ring at cx + 16 and of
  the next knob's ticks near cx + 22) and draw its empty part in D2 so the track is visible; line 1410, start
  the tie bar at stepX(i - 1) + 21 so it keeps the same gap.

## R05-2 (pixel, multi / mod / header, all sizes) Text inset inside black windows is not one value. Severity: medium
Measured gap from the black fill edge to the text or vfd field (left / right, top / bottom):

| Window | Left / right | Top / bottom |
|---|---|---|
| Main display (header) | 5 / 4 | 9 / 9 |
| Right display (header) | 5 / 4 | 9 / 9 |
| Multi voice cards | 5 / 6 | 6 / 5 |
| Multi key ranges | 6 / 7 | 5 / 5 |
| Mod notes | 15 / 16 | 15 / 16 |
| Mod matrix text | 8 (highlight inset 3) | 3 / 3 to highlight |
| Multi allocation box (black x 92-149, vfd 94-146; y 245-270 vs 250-265) | 2 / 3 | 5 / 5 |
| Multi description (black from kLeft + 2, vfd at kLeft + 5) | 3 / 2 | 2 at top |

- The allocation box (2 / 3) and description (3 / 2, 2 at top) crowd the edge while the displays and cards
  use 5. The description window also has a 3 px D2 bottom bevel (y 387-389, then BLK at 390) where every other
  well has 1 px; cause: the fill height `bottom - 5 - (y2 + 68)` at line 1230 should be `bottom - 3 - (y2 + 68)`.
- Why: like goes with like; the same kind of element (text in a black display) uses six different margins
  on one plate, and two of them nearly touch the bevel.
- Fix: declare `kTextInset = 5` next to the row constants (lines 28-47) and use it for every vfd/text inside a
  black fill. Allocation box (line 1208): 8 columns (every value fits: "per part", "cyclic", "poly",
  "unison -", "(off)") at kLeft + 87, giving 5 / 6. Description (lines 1230-1233): fill height
  `bottom - 3 - (y2 + 68)`, vfd at kLeft + 7, top y2 + 73, 22 columns. Mod notes may stay centred (it is a
  free text block centred in its window), but its centring should be stated in the comment.

## R05-3 (pixel, seq RHYTHM, all sizes) Cells and numbers off-centre in their window. Severity: low
- Black window x 328-627, y 126-172. Cells span x 334-617: 6 px clear on the left, 10 on the right, because
  the last cell keeps its trailing 4 px gap (cx1 = next - 4). Vertically, cells y 134-147 and numbers
  y 152-158 leave 8 px above and 14 below.
- Why: the block is visibly pushed up and left in a window that has no other content.
- Fix: PixelFaceplateView.cpp lines 1329-1340: cellsX = x + 10 and drop the gap after the last cell (or
  cellsX = x + 8, cellsW = w - 12) for 8 / 8; move cells to y + 25 and numbers to y + 43 for 11 / 11.

## R05-4 (pixel, header, all sizes) Refinement of R02-03. Severity: low
- Today both displays sit 8 / 7 from the well edge and 5 / 4 from the black fill (main vfd x 131 in fill
  from 126; right vfd x 395 in fill from 390). R02-03's proposed right-display position (well 392, vfd 397)
  gives 4 / 5 from the well against the main display's 8 / 7 if the fill is not moved with it.
- Fix: whatever R02-03 adopts, move the fill with the well (drawHeader / buildPlate lines 315-341) and keep the
  vfd at fill + 5 in both displays (kTextInset from R05-2).

## R05-5 (pixel, save dialog, all sizes) Field caption 1 px below the field value. Severity: low
- save-dialog-1x, NAME row: field well y 106-125, value text y 112-118 (4 above / 5 below inside the black);
  caption "NAME" text y 113-119 in its highlight band 111-121. Same 1 px drop on AUTHOR / COMMENT / EXTRA TAGS.
  The TAGS caption (text 141-147) does match the button labels (141-147), so the dialog has two baselines.
- Code: textField (lines 1703-1721) draws the caption at y + 7 (text7) and the value at y + 6 (text5).
- Fix: draw the caption at y + 6, or the value at y + 7 with the field 21 high; one baseline per row.

## R05-6 (pixel, header vs pages, all sizes) Title band at the bottom in the header, at the top on pages. Severity: low
- Header boxes PART / PAGE / PROGRAM / SETUP: box y 58-103, title band 92-103 (bandY = by + 23, drawHeader
  lines 675-734). Every page section has its title band at y .. y + 11 and the label band at the bottom.
- Why: the same element (a box title) changes position by region. This may be a deliberate hardware
  reference (legends under button groups); if so, state it in a comment at line 675 so it is a declared rule,
  otherwise move the band to the top of the box.

## Checked and not reported
- Section titles: text 114-120 in fill 112-122 (2 / 2); knob label band 164-174, text 166-172 (2 / 2).
- Main and right vfd vertically centred (9 / 9).
- Mod PAGE box: LED + button block 274-300 centred on knob centre 287. Multi voice card: block 170-196
  centred on knob 183.
- Mod matrix highlight: 3 px above and below the text, inset 3 both sides.
- Mod notes vfd centred; mod maker's print centred in row 3.
- Save dialog TAGS caption baseline equals tag-button label baseline.
- Dropped as unverified or covered elsewhere: presets library / details insets and action button x positions
  (P9), extras caption case and colour (P7), options popup captions, list text insets across pages.
