# r02: pixel faceplate grid and proportion

Reviewer angle 2. All coordinates are canvas pixels (640 x 400, the 1x snapshot) unless marked
"1.5x". Measured by decoding C:\Users\<user>\AppData\Local\Temp\snaps\*.png pixel by pixel
and checked against D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp.
Snapshots use header style 5 (frames drawn in LED_OFF red); style 0 draws no section frames, so
the frame findings (R02-01, R02-02) apply to styles 1-9 only.

Declared grid (PixelFaceplateView.cpp lines 28-38): kLeft 10, kRight 630, kGap 6, kPitch 38,
kRowY {112, 184, 256, 328}, kRowH 64. sectionFrame (line 491) draws `frame (x-1, y-1, w+2, h+1)`:
left edge x-1, right edge x+w, top edge y-1, bottom edge y+h-1 (on the box's own last row).

| id | theme | page | size | finding | severity |
|---|---|---|---|---|---|
| R02-01 | pixel | all | all | Two different gaps between sections | high |
| R02-02 | pixel | all | 1.5x | Right frame lines 2 px, left 1 px | medium |
| R02-03 | pixel | header (all pages) | all | Top well row on its own grid | medium |
| R02-04 | pixel | header | all | PROGRAM/SETUP off the pitch (confirms P3) | medium |
| R02-05 | pixel | synth | all | SCOPE starts at 320, every other right half at 326 | medium |
| R02-06 | pixel | mod | all | Row 2 boxes off row 3 (confirms P4, fix needs NOTES change) | medium |
| R02-07 | pixel | multi | all | Two six-column grids, uneven card widths (confirms P5) | medium |
| R02-08 | pixel | seq | all | Step knobs off the columns above (refines P13) | medium |
| R02-09 | pixel | presets, mod | all | 6 px gaps where the rest are 7 | low |
| R02-10 | pixel | presets | all | Column seam 397/404 matches nothing | low |
| R02-11 | pixel | extras | all | Column 2 at 323; frame ends 327 (refines P6) | low |
| R02-12 | pixel | header | all | OUT knob 1 px above its label band | low |
| R02-13 | pixel | multi | all | Voice-card knob 6 px above, 8 px below | low |

## R02-01 Two different gaps between sections (high)

- Measured (synth-1x.png): OSC 1 right frame at x 162, OSC 2 left frame at x 167: clear gap
  163-166 = **4 px**. OSC 1 bottom frame at y 175, FILTER top frame at y 183: clear gap 176-182 =
  **7 px**. Same 4 / 7 on every page (mod, multi, seq, presets, extras measured; header boxes
  124/129 horizontally, 103/111 vertically).
- Why: the comment at line 28 says "sections are kGap apart", but vertically they are 8 apart
  (kRowY step 72 = kRowH 64 + 8, an undeclared number repeated as literal `+ 8` / `- 8` in
  drawModPage, drawMultiPage, drawPresetsPage, drawModList). With the frame's bottom edge drawn
  inside the box and its right edge outside, the visible gaps become 4 and 7: the panel has two
  gutters, not one.
- Fix (one gutter, 5 px clear everywhere; combine with R02-02):
  1. sectionFrame: `canvas.frame (x - 1, y - 1, w + 1, h + 1, ...)` (right edge on x + w - 1, like
     the bottom edge) gives 5 px clear horizontally.
  2. Vertically: kRowH = 66, kLabelDy = 54, kKnobDy = 32 (knob centred between the header band,
     ending y + 11, and the label band) with kRowY unchanged: bottom frame y + 65, next top
     y + 71, clear 5. Last frame row becomes 393, bottom margin 394-398 = 5, equal to the gutter.
     Header boxes: boxH 48 (frame 57-105, clear 106-110 = 5 to row 0).
  3. Declare `kRowGap = kRowY[1] - kRowY[0] - kRowH` and replace the literal 8s / 7s listed above
     with it.

## R02-02 At 1.5x every right frame line is 2 px and every left one 1 px (medium)

- Measured (synth-1h5x.png, scanline y 210): OSC 1 right frame at output x 243-244 (2 px),
  OSC 2 left frame at x 251 (1 px); panel left frame x 14 (1 px), right frame x 945-946 (2 px).
  Bottom / top frames (canvas y 175 / 183, both odd) are 1 px.
- Why: the 1.5x scaler (PixelGfx.cpp line 641, nearest neighbour) makes even source columns 2 px
  wide and odd ones 1 px. Left edges sit at x - 1 (odd, as every x is even), right edges at x + w
  (even), so the two sides of every box differ in weight and the box looks heavier on the right.
- Fix: the R02-01 frame change (`w + 1`) puts the right edge on x + w - 1, odd like the left
  edge, so all four sides are 1 px at 1.5x. Any box with an odd x stays mixed: the multi page
  voice cards at x 427 and 531 and part boxes at 241, 399, 557 (see R02-07).

## R02-03 The top well row is on its own grid (medium)

- Measured (synth-1x.png, y 46-60): logo well x 10-113, display well 122-377, right display well
  386-629; gaps 114-121 and 378-385 = **8 px**. The control boxes directly below have frames at
  9/124, 129/320, 325/480, 485/586, 591/630. None of the well edges 113, 122, 377, 386 lines up
  with a box edge, and the well gutter (8) differs from kGap (6).
- Code: buildPlate lines 317-340 (`c.well (kLeft, 8, 104, 42)`, `c.well (122, 8, 256, 42)`,
  `c.well (386, 8, kRight - 386, 42)`), display text at drawDisplay line 800 (x 131) and
  drawHeader (x 395).
- Fix: logo well `kLeft, kPartBoxW` (10-123, edge under PART); main display at `kPageBoxX` (130)
  width 256 (130-385, fill 134-381, vfd x 139: 40 columns = 239 px, 139-377); right display at
  392 width 238 (fill 396-625, vfd x 397: 38 columns = 227 px, 397-623). The outer seams then
  match PART/PAGE and the gutter is kGap; the 385/392 seam is set by the 40-column text and
  should be declared as such.

## R02-04 PROGRAM and SETUP off the pitch (medium, confirms P3)

- Measured (synth-1x.png y 57-60): PROGRAM frames 325/480, SETUP 485/586. PROGRAM width 154 is
  not a multiple of kPitch; 480 and 486 match no MIXER knob column below (MIXER boundaries
  326 + 38k: 364, 402, 440, 478, 516, 554, 592).
- Fix (drawHeader lines 707-730): PROGRAM `buttonRow (326, 4 * kPitch, ...)`,
  `sectionBand/sectionFrame (326, bandY, 4 * kPitch)` (326-477, edge on 478); SETUP at
  326 + 4 * kPitch + kGap = 484, width 592 - kGap - 484 = 102. OUT at 592 is already
  326 + 7 * kPitch, with its knob at 611 on MIXER's eighth column.

## R02-05 SCOPE starts at 320; every other right-half section at 326 (medium)

- Measured (synth-1x.png): row 0 OSC 2 / MIXER frames at x 320 / 325; row 3 PART / SCOPE frames
  at x 314 / 319 (y 360). The right half thus begins at 326 in row 0, the header (PROGRAM) and
  the seq page (RHYTHM), but at 320 in synth row 3. SCOPE is 310 wide, MIXER 304.
- Code: drawSynthPage lines 886-890 (`sw = kRight - 320`, well and frame at 320). The comment at
  lines 35-37 says 320 is where "mixer, scope, rhythm" start; only the scope does.
- Fix: `const int sx = 326, sw = kRight - sx;` (304, same as MIXER), scope inner at sx + 4.
  Cost: a 12 px gap after PART (frames 314 / 325). The alternative (keep 320) leaves the scope
  6 px left of MIXER directly above; column alignment is the rule, so 326. Correct the comment.

## R02-06 MOD row 2 boxes off the MODIFIER boxes (medium, confirms P4)

- Measured (mod-1-8-1x.png): row 2 frames at x 86, 91, 206, 211 (PAGE 10-85, SLOT 92-205,
  NOTES 212-629); row 3 MODIFIER frames at 124, 129, 244, 249 (10-123, 130-243, 250-363, 370-483).
  Row 2 also matches nothing in the header (PART 10-123, PAGE 130-319).
- Fix as P4: drawModPage lines 1009-1033: PAGE width `3 * kPitch`, `slotX = kLeft + 3 * kPitch + kGap`
  (130), notesX = 250. Refinement: NOTES becomes 380 wide (fill 252-627 = 376 px), so the 64-column
  vfd (383 px, line 1054) no longer fits: use 62 columns (371 px, x 254) and rewrap the note text.

## R02-07 MULTI: two six-column grids and uneven card widths (medium, confirms P5)

- Measured (multi-1x.png): voice-card frames 108 / 113 (cards at x 10, 114, 218, 322, 427, 531,
  widths 98, 98, 98, 99, 98, 99); bottom part boxes at x 162, 241, 320, 399, 478, 557 (width 73,
  frames 235 / 240 at y 316-330). No edge of one grid meets the other except 320.
- Why: lines 1091-1092 and 1270-1271 divide 626 and 474 by 6 with integer division, so the cards
  differ by 1 px and three x positions are odd (R02-02 at 1.5x).
- Fix: cards `x = kLeft + v * 104`, w 98 (last card 100, ending at 629), all x even; then decide
  one grid for the part boxes (P5). Part boxes at pitch 79 always give odd x for parts 2, 4, 6.

## R02-08 SEQ step knobs drift off the columns above (medium, refines P13)

- Measured (seq-1x.png y 197-199): step 9 LED at x 337-340, knob centre 339. stepX (line 1346,
  pitch 620 / 16 = 38.75) gives centres 29, 68, 106, 145, 184, 223, 261, 300, 339, 378, 416, 455,
  494, 533, 571, 610. The columns above on the same page and on synth: 29, 67, 105, 143 (LENGTH /
  OSC 1) ... 345, 383, ... 611 (RHYTHM / MIXER). Off by up to 6 px (step 9: 339 vs 345).
- Fix: `stepX (i) = i < 8 ? kLeft + kPitch / 2 + i * kPitch : 326 + kPitch / 2 + (i - 8) * kPitch`:
  steps 1-8 at 29-295 (exactly the synth PART row columns), steps 9-16 at 345-611 (exactly MIXER /
  RHYTHM), on kPitch, matching the display's 1-8 / 9-16 halves; the 50 px between steps 8 and 9
  marks the half. The tie bar (line 1415) already uses stepX, so it follows.

## R02-09 Gaps of 6 px where the rest are 7 (low)

- Measured: presets-1x.png SEARCH bottom frame 144 / LIBRARY top 151 (clear 6); TAGS 215 /
  DETAILS 222 (clear 6); mod-1-8-1x.png matrix bottom 248 / row 2 top 255 (clear 6). Elsewhere 7.
- Code: drawPresetsPage `libY = top + 40` with search h 33, `detailsY = top + tagsH + 7`;
  drawModPage / drawModList `matrixH = kRowY[2] - kRowY[0] - 8 + 1`.
- Fix: libY = top + 33 + kRowGap, detailsY = top + tagsH + kRowGap, matrixH = kRowY[2] - kRowY[0] - kRowGap
  (kRowGap from R02-01).

## R02-10 PRESETS column seam matches nothing (low)

- Measured (presets-1x.png y 140-156): left column frames end at 398, right column frame at 403
  (leftW 388: 10-397, right 404-629). No other page or the header above has an edge at 397/404
  (header: 479/486; panel half: 319/326).
- Fix: leftW = 310 (seam 320 / 326, the panel half used by header, synth and seq), right column
  304 wide (5 tag buttons per row instead of 4). Cost: the library's tag column at kLeft + 192
  must shrink from 30 to 17 characters (6 px each) to end inside 310.

## R02-11 EXTRAS column 2 at 323; frame ends at 327 (low, refines P6)

- Measured / code: colW = (620 - 6) / 2 = 307 puts column 2 at x 323, 3 px left of the 326 half
  line; extras frame bottom at y 327 (extras-1x.png y 327), not 324 as P6 says: 64 px above the
  page bottom 391.
- Fix: column x = {kLeft, 326}, widths {310, 304} (line 1468), buttons keep `x + 150` and
  `colW - 154` per column. P6 stands with the corrected number.

## R02-12 OUT knob cramped in its header box (low)

- Measured (synth-1x.png x 590-631, y 56-104): OUT knob art y 62-90, label band starts 92: 1 px
  clear below, 4 above (box top 58). Page rows have 6 above and 6 below (synth y 124-129 and
  158-163).
- Code: drawHeader line 733, `knob (611, by + 7, ...)`, boxH 46.
- Fix: at the current boxH 46, centre the art: knob at by + 5 (art 60-88: 2 px above, 3 below).
  The 6 / 6 of the page rows needs boxH 52 (art 29 + 12 clear + band 11).

## R02-13 MULTI voice-card knob not centred (low)

- Measured (multi-1x.png x 15-50): knob art y 170-197; well bottom 163 gives 6 px clear above,
  label band at 206 gives 8 below. Page rows: 6 / 6.
- Code: drawMultiPage line 1115, `knob (x + 22, cardY + 71, ...)`, band at cardY + 94.
- Fix: knob centre cardY + 72 (art 171-198, 7 / 7).

## Checked and not reported

- Synth rows 0-3, seq row 0, header PART/PAGE: box edges sit on the pitch-plus-gap grid
  (10 / 162 | 168 / 320 | 326 / 630; 10 / 124 | 130 / 320). FILTER / VOICE LFO / ENVELOPE 1
  (10-199, 206-275, 282-547) match ENVELOPE 2 / 3 below (10-275, 282-547): the earlier hole fix
  is in place.
- Left / right panel margins 9 px clear each side; top 7 and bottom 7 clear plus the plate's edge
  line: symmetric.
- Save dialog 56-583 x 86-313: centred on the canvas (centre 319.5, 199.5).
- Presets tag buttons: 3 px inside the TAGS box on both sides.
- Init popup position: no snapshot of it, so not reported.
