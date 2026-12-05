# r01: synth row 1 (FILTER, VOICE LFO, ENVELOPE 1 + LFO 1), both themes

Sources: PixelFaceplateView.cpp drawSynthPage (lines 803-891), constants lines 28-38;
HardwarePanelView.cpp synthPage (787-837), HardwarePanelView.h Geometry (colX/rowY).
PNGs: C:\Users\<user>\AppData\Local\Temp\snaps\synth-{1x,1h5x,2x}.png and
C:\Users\<user>\AppData\Local\Temp\hardware\synth-{1x,1h5x,2x}.png.
All pixel-theme coordinates are 1x canvas pixels (2x PNG halved).

## Measured layout (pixel theme, 1x)

| Row | Sections (x from-to) | Knob centres |
|---|---|---|
| 0 | OSC 1 10-162, OSC 2 168-320, MIXER 326-630 | 29 67 105 143 / 187 225 263 301 / 345 383 ... 611 |
| 1 | FILTER 10-200, VOICE LFO 206-276 (pitch 35), ENV 1 282-548, empty 554-630 | 29 67 105 143 181 / 223 258 / 301 339 ... 529 |
| 2 | ENV 2 10-276, ENV 3 282-548, empty 554-630 | 29 67 105 143 181 219 257 / 301 ... 529 |
| 3 | PART 10-314, SCOPE 320-630 | 29 ... 295 |

Verified already-fixed: the FILTER hole is closed (VOICE LFO right edge 276 = ENV 2 right edge 276;
ENV 1 left edge 282 = ENV 3 left edge 282). Maker's print is centred on x 592 = centre of the
554-630 column (rule 560-624, 6 px each side). Hardware row 1 has no hole after FILTER (FILTER
cols 0-4, VOICE LFO 5-6, ENV 1 7-13; every knob sits on colX).

## Findings

### R01-1 (pixel, synth, all sizes) VOICE LFO knobs off the column grid of the row below; second pitch on one page. Severity: medium
- VOICE LFO knob centres x 223 and 258 (pitch 35); directly below, ENV 2 LFO RATE and SYNC sit at
  x 219 and 257 (pitch 38). Offsets 4 px and 1 px. 2x PNG: VOICE LFO knobs at about 444/516,
  ENV 2 RATE/SYNC at 438/514. Every other knob on rows 1-2 lies on the 38 pitch.
- Why it breaks the rule: one declared pitch (kPitch 38) is replaced by an undeclared 35 in one box,
  so two vertically adjacent knob pairs almost but not quite line up, which reads as an error.
- Fix (preferred): make row 1's left part one 7-cell section 10-276 on kPitch, exactly the width
  and columns of ENV 2 below, with two titles, as ENVELOPE n + LFO n already joins two functions in
  one box: draw FILTER band from x 10 and a VOICE LFO title at x 200 (cell 6 left edge,
  10 + 5 * kPitch), separated by a 1 px divider at x 199. Knobs at 29 ... 257, i.e. drop
  kVoiceLfoPitch (PixelFaceplateView.cpp line 866) and the separate row() at line 867; draw the
  FILTER row with all seven specs and a second sectionBand title. Alternative with two boxes kept:
  leave the 206-276 box but place the knobs at 219 and 257 (x + 13 and x + 51) so they sit on the
  ENV 2 columns; the in-box margins become 13 / 19 instead of 17 / 18.

### R01-2 (pixel, synth, all sizes) Row 1-2 columns drift 6 px against row 0 (MIXER) and row 3. Severity: medium
- Row 0 MIXER knobs 345, 383, 421, 459, 497, 535 vs ENV 1 / ENV 3 knobs 339, 377, 415, 453, 491, 529
  directly below: all six off by 6 px (= kGap). FILTER LFO 2 at 181 vs OSC 2 SHAPE at 187 above:
  6 px. Only OSC 1 columns (29-143) and OSC 2 TUNE / ENV ATK (301) coincide.
  Box edges: row 1-2 boundary 276/282 matches nothing in rows 0 or 3 (162/168, 320/326, 314/320).
  Hardware, by contrast, puts every knob of every row on one colX grid (2x: MIXER BALANCE x 1152 =
  ENV 1 DECAY x 1152).
- Why it breaks the rule: each section adds its own kGap, so the pitch grid is restarted per row;
  the panel has no single column grid, which the hardware theme has.
- Fix: declare one column function in PixelFaceplateView.cpp next to kPitch, e.g.
  colX(c) = kLeft + kPitch / 2 + kPitch * c + kGap * gapsBefore(c), with the section breaks placed
  only where every row breaks (rows 0-3 share no break today), or adopt the hardware's 16-column
  grid at 38.75 px (620 / 16; P13 already uses this pitch for steps) with sections separated by
  their bands instead of a 6 px gap. Lower-cost partial fix: move ENV 1 / ENV 3 to x 288 (ending 554,
  maker's column 560-630, centre 595) so their knobs 2-7 sit at 345 ... 535 under MIXER; this costs
  ENV 1 ATK 307 vs OSC 2 TUNE 301 and a 12 px gap after ENV 2, so it is only worth it with R01-1's
  single 7-cell section. Needs a design decision; do not patch piecemeal.

### R01-3 (pixel, synth, all sizes) Maker's print sits 3-4 px above the centre of rows 1-2. Severity: low
- Code: mid = (kRowY[1] + kRowY[2] + kRowH) / 2 = 252; lines at y 232, 242, 252 (7 px glyphs,
  text7c y = top), rule at y 264. Ink block 232-264, centre 248. The frames of rows 1-2 span
  183-319 (sectionFrame draws from y - 1), centre 251. 2x PNG: lines at about 470/492/512, rule 528
  (1x 235-264).
- Why: the comment and the U3 fix declare it centred over rows 1-2; it is centred on its first
  text line, not on the block.
- Fix: PixelFaceplateView.cpp lines 873-876: centre the block, e.g. tops at mid - 16, mid - 6,
  mid + 4 and the rule at mid + 16 (block 236-268, centre 252).

### R01-4 (hardware, synth, all sizes) Row 1 columns 14-15 empty; pixel fills the same cell with the maker's print. Severity: low
- HardwarePanelView.cpp synthPage: row 1 uses cols 0-13 (FILTER 0-4, VOICE LFO 5-6, ENV 1 7-13);
  cols 14-15 have nothing. 2x PNG: empty area x about 1840-2096, y 600-800, the only empty
  two-column cell on the page (row 2 has OUT at 14-15, rows 0 and 3 run to col 15).
  The pixel theme uses the same cell (554-630) for the maker's print; the hardware draws no print
  at all (no "POLYSYNTH" in HardwarePanelView.cpp).
- Why: like goes with like across the two themes of one page; one theme declares the cell, the
  other leaves an unexplained hole.
- Fix: in synthPage after the ENV loop, draw the three-line print (6 PART / HYBRID / POLYSYNTH,
  ink[kLegend], centred on (colX(14) + colX(15)) / 2, vertically centred between rowY(1) and
  rowY(2)) with a rule of width colX(15) - colX(14) + 2 * HK, or move OUT (section line 835) up to
  row 1 and put the print in row 2; either keeps row 1 full. Coordinate with H4 (OUT).

## Checked and found consistent
- Pixel row 1 box tops, heights and label bands: all y 184, kRowH 64, label band 236.
- Pixel FILTER knob columns 29-181 equal ENV 2's first five (29-181) and PART's first five.
- Pixel ENV 1 (282-548) equals ENV 3 (282-548) in x, width and knob columns.
- Hardware heading lines: gaps between FILTER / VOICE LFO / ENV 1 equal the OSC 1 / OSC 2 gap
  (4U - 2HK); VOICE LFO knobs (cols 5-6) align with ENV 2 RATE/SYNC below.
- VOICE LFO labels fit their 35 px cells at 1x, 1.5x and 2x (no touching), so R01-1 is grid, not legibility.
