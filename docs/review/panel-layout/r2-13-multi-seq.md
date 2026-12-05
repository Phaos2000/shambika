# r2-13: MULTI and SEQ as tables, round 2 (cross-examination)

Reviewer 13, read-only. Nothing under D:\000 software projects\eureka-vst\plugin\ was touched, nothing built, nothing committed. Read for this round: BRIEF.md, BRIEF-R2.md and all thirteen round-1 files in D:\000 software projects\eureka-vst\docs\review\panel-layout\. Not opened: the folder D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\. Nothing here was drawn; every number is arithmetic at 1x, pixel ranges inclusive.

Inks by number as in the brief: 2 plate, 3 window fill, 5 knob and key body, 6 dark grey, 7 mid grey, 8 lettering white.

## 1. The other proposals, each with its strongest flaw

"1024" = does it fit the user's 1024 px screen at 1x. "M58" = does it keep the sprites, display, fonts, logo and the 16 inks.

| File | Grid and frame | Strongest flaw, in numbers | M58 | 1024 |
|---|---|---|---|---|
| r1-01 grid | 64 px pitch; boxes inset 4 px, 8 px between boxes, 104 high; ink 6 outline | Reaches 1024 only by deleting the side margins: 4 px at the sides against 24 px top and bottom, corner screws moved, display widened to 632. An 8-letter key plate (51 px) is 1 to 2 px from its wall. | passes | only with 4 px margins |
| r1-02 outlining | 64 px pitch; shared walls at x 32 + 64k in ink 7; title notched into the top line; boxes 80 high, 48 px between rows | A module over three rows is y 176..512 = 336 px = exactly 14 rows of 24 with no room for column heads, and a notched title cannot carry heads. By its own count the top block needs 996 px where a 60 px grid has 960. | passes | no (1088) |
| r1-03 grouping | 64 px pitch; two blocks 80 px apart; outline in lettering white at knob centre +/- 24 | White outlines are as loud as the lettering (18 to 1; r1-02 drew this and rejected it). Knob disc 4 px from the line, 7-letter label 3 px. The 1024 variant leaves row 3's keys on a 54 px pitch under plates up to 45 px and was not checked. | passes | no |
| r1-04 width | 1008 x 608; 56 px pitch; boxes 16 px apart; outline in white | Page area y 152..472 = 320 px = 13 rows of 24: MOD's 14 slots plus heads do not fit. FILTER's fifth knob and VOICE LFO sit 24 px off the columns below. Display bezel cut from 16 to 8 px. Its 0.75x needs a third sprite set and a 4 x 5 letter set. | fails for 0.75x (redrawn sprites, new letters); bezel change is borderline | yes |
| r1-05 hierarchy | 64 px pitch; ink 4 plate under each module, ink 6 outline, 12 px bar; 8 px across, 32 down | The plate is 1.19 to 1 against the panel; on a screen with crushed blacks it is gone. Top block and row 3 keep rules, so the panel has two framing systems. Table rows of 16 px leave 5 px between two 11 px plates. | passes | no (plates would run x 4..1020 into the screws) |
| r1-06 type | 64 px pitch; strips 112 high with shared dividers in ink 6; white title tabs | Focus shown by lettering the label in the display's lime: a display colour used as print, which the round-2 brief says to reject. Tabs use a 7 px letter advance (a second spacing). Its small size needs new 36 px knob, 24 x 12 key, LED and logo sprites. | fails (lime focus, new sprites) | no at 1x |
| r1-07 vertical | 64 px pitch; boxes 104 high, 8 px between, 24 px between zones; ink 7 | Width left open: its own 60 px variant puts column centres on half pixels at 0.75x. 8 px between boxes is less than the 10 to 13 px of air inside one. 16 px text lines: same plate crowding as r1-05. | passes | no |
| r1-08 pages | 60 x 120 cell; 1024 x 672; 4 px between boxes; ink 6 walls, ink 4 band | Band at 1.19 to 1. SEQ keeps 16 unlabelled note knobs and leaves cells 8-15 of row 0 unassigned (a 480 x 116 px hole). Top margin 44, bottom 28. | passes | yes |
| r1-09 precedent | 64 px pitch; shared walls in ink 7; 15 px band in ink 4 | Its 1024 version has no side margin at all: walls on x 0 and 1023, bottom screws on the line at y 655, top-right screw touching the logo. Sparse pages stay bare. | passes | only with 0 px margins |
| r1-10 red team | 64 px pitch; ink 4 pad per module, 11 px band in ink 6, no lines | The pad is 1.19 to 1, so on a poor screen only the bands separate anything. Does not fill sparse pages. | passes | no (1088) |
| r1-11 MOD | 1088 panel; table x 40..792, 14 rows of 24; eight knobs beside it | Table ends at y 536, 30 px above row 3's title, on no line of the page. Selected row marked by a white 1 px outline 752 px long (about 1,550 white pixels, louder than the plate inside it). A click on a name opens a list at once. | passes | no (needs re-fitting; done in section 3.7) |
| r1-12 sparse pages | 60 px square unit; 1024 x 664; 4 px between frames; ink 6 outline and band; tables on display-coloured "glass" in the display's 10 x 14 letters; 30 px rows | 360 px of page holds 12 rows of 30, so MOD's 14 slots are cut into two tables of seven. MULTI's glass covers about 321,000 px (476 x 236 + 416 x 236 + 956 x 116) against the display's 49,920 (624 x 80): more than six times the display, which stops being the focal point. The touched cell is shown reversed in the display colour: the same "focus in lime" that r1-06 is rejected for. A 60 px column holds four 14 px letters. MODE and UNISON stay knobs; a part's key range is in two places 120 px apart; SEQ keeps 32 knobs. | grid and frame pass; glass tables are borderline (lime cursor, a table style the instrument does not have) | yes |

Two findings stand across the table:
- Only three grids fit 1024 with real margins: r1-04 (56 px), r1-08 and r1-12 (both 60 px). Every 64 px proposal reaches 1024 only by giving up the side margins.
- Every proposal that leans on ink 4 (r1-05, r1-08, r1-09, r1-10) leans on 1.19 to 1. Ink 6 (2.2 to 1) and ink 7 (4.8 to 1) are the only greys that can carry a frame.

## 2. Decisions

**Grid: r1-12's, with r1-08's table rule.** Panel 1024 x 664. Cell 60 px. Cell edges x = 32 + 60k (k = 0..16), knob centres 62 + 60c. Five bands of 120 px: top block y 32..152, page 152..272, 272..392, 392..512, row 3 512..632. Margins 32 px on all four sides; the screws (8..23 from each edge) stay. Reasons: it is the only grid two reviewers reached independently; all four margins are equal; 16 knob columns survive (row 0 and row 3 need 16); and the page area is 360 px = 15 x 24, which is one head line plus 14 rows, the count that both MOD (14 slots) and MULTI (6 voices + a break + 6 parts + a keyboard line) need. Cost: the display window narrows from 624 to 596 px (the 556 px of dots do not change), and neighbouring knob discs are 20 px apart instead of 24.

**Gutter: 4 px, across and down** (each frame drawn 2 px inside its cells). Reason: a three-band frame is then 356 px, which holds a 16 px band and exactly 14 rows of 24 with 1 px to spare top and bottom. With 8 px (r1-01, r1-07) the frame is 352 and the 14th row is lost; with r1-02's 48 px between rows nothing spans. The cost is that every boundary is two lines with 4 px between them; see worry 1.

**Outline, band or tint: outline plus band, no tint.** 1 px outline in ink 6, and the top 16 px inside it filled in ink 6. No ink 4 anywhere (1.19 to 1). Ink 6 rather than ink 7 for the outline because walls now come in pairs: ink 7 would double the 10,700 grey pixels r1-02 counted for single walls, and r1-02's own drawing found ink 6 the calmest at 1x. Its reason for ink 7 was a shrunk 0.75x picture, which is not offered (below). The band gives the outline its weight and gives tables their head line. If the walls vanish on the user's screen the fallback is one constant: ink 7.

**Title: in the band.** Lettering white, same 5 x 7 letters, left edge 6 px inside the left wall, 4 px of band above and 5 below. Not notched (cannot carry column heads), not above the box (r1-03: 3 px from its own box), not on a white tab (r1-06: 7,600 white pixels and a second letter spacing).

**Table rows: 24 px.** Text top at row top + 8. A frame of n bands holds 5n - 1 rows: 4, 9 or 14. 30 px (r1-12) holds 12 lines and splits MOD; 16 px (r1-05, r1-07) leaves 5 px between cursor plates and a 16 px drag target.

**0.75x: not offered.** The size is stored as a whole number of halves, 2 to 4 (HardwarePanelView.cpp:134 and 258), so 1.5 halves cannot be expressed, and six other places hard-code the three sizes. Shrinking the 1x picture drops one pixel row and column in four (r1-06 tested it: FILTER, CUTOFF, RESO are unreadable) or, if smoothed, makes greys outside the 16 inks. Drawing it properly needs a third sprite set and a 4 x 5 letter set, which the binding constraint rules out. And the reason it was planned is gone: at 1024 x 664 the 1x panel fits a 1024 x 728 screen with 64 px left for the host's title bar. Sizes offered: 1x, 1.5x (1536 x 996), 2x (2048 x 1328). The SIZE key and the stored size must never choose a size larger than the screen (r1-04's finding F2). Rule for all dimensions: even at 1x, so 1.5x lands on whole pixels; the only odd numbers are the 1 px lines and the 5 x 7 letters, which already have their own 1.5x forms.

## 3. The one design I would accept

### 3.1 Frame (every module on every page)

For a module on cells a..b and bands from top y = T to bottom y = B (B is the first row of the next band):
- left wall x0 = 34 + 60a; right wall x1 = 89 + 60b; top line y0 = T + 2; bottom line y1 = B - 3. (r1-12 writes the right edge as 90 + 60b, meaning the first pixel outside.)
- Outline 1 px, ink 6, square corners. Between two frames: 4 px of bare panel.
- Band: rows y0 + 1 .. y0 + 16, from x0 + 1 to x1 - 1, filled ink 6. Title in lettering white at x0 + 6 (= 40 + 60a), text rows y0 + 5 .. y0 + 11.
- Body of a control module: bare panel. Knob centre line T + 60, as in r1-12.
- Heights: 116, 236, 356 for one, two, three bands. Page frames run y 154..269, 154..389, 154..509; outer walls x 34 and 989.
- The display keeps its bezel and gets no frame. No module, no box: an unused cell is bare panel.

### 3.2 Table (one style for MOD, MULTI, SEQ, and the library and pick lists)

A table is the same frame with a different body.
- Body: x0 + 1 .. x1 - 1, y0 + 17 .. y1 - 1, filled ink 3 (the fill the library list already uses). No bevel lines; the frame is the edge. No lines between rows or columns.
- Rows: row k has its top at y0 + 18 + 24k. In a three-band page frame: 172 + 24k, k = 0..13, last row ends at y 507.
- Text: 5 x 7 panel letters, 6 px advance, lettering white, top at row top + 8. Not the display's letters, not the display's colours.
- Columns start on cell edges; a cell's text or first option box starts at edge + 8 (x = 40 + 60c), the same x as a title. Column heads are printed in the band at that x; the module title is the head of the first column.
- Splitting: a tall frame may be cut into two stacked tables by spending one row on the break: 1 px spare, bottom line, 4 px of panel, top line, 16 px band, 1 px spare = 24. Rows above and below stay on the same 24 px lines.
- Three kinds of cell, as in r1-13: option strip (up to 7 values, all printed in boxes of one width), value cell (more values: the current one printed), bar.
- Grey (ink 7) text has one meaning: not in effect. That covers the options not chosen, a cell that does not apply (printed "-"), a route with amount 0, a step past the end mark, and a control that an addition has switched off (as today).

### 3.3 Cursor and editing (settled with r1-11; one rule for all three tables)

Marks:
- The cursor is a white plate with dark letters, the panel's existing mark for "the control being edited" (`plateLabel`): from text left - 2 to text right + 2, row top + 6 .. row top + 16. There is exactly one on a page. This is r1-11's rule; I give up r1-13's cell frame and its "plate means chosen option".
- In an option strip the chosen option is lettering white and the others ink 7. When the cursor is on the strip, the chosen option sits on the plate.
- The row holding the cursor (a voice, a part, a route) is filled ink 5 across the body. This replaces r1-11's white outline round the row and r1-13's ink 5 fill; r1-11 gives up the outline.
- A cell with no text: an LED cell shows the LED on a 16 x 12 plate; a bar shows its number on a plate above the bar.
- The library list's selected line (a full white bar) is the same rule: a list is a one-column table.

Mouse:
- Option strip: a click on a box chooses it and moves the cursor there.
- Value cell: a press moves the cursor; dragging up or down steps one value per 10 px (the existing step drag; Shift = one octave on note cells). A second click on the cursor cell opens the pick list if the value has more than 7 names. A first click never opens a list (r1-11 gives this up).
- Bars drag along their own scale: amount and volume sideways, step bars up and down; a key-range bar by its ends (within 8 px) or by its middle (both ends).
- Wheel steps the cell under the pointer and moves the cursor to it. DATA steps the cursor cell.

Keys (r1-11's set): Left and Right move by cell, Up and Down by row (past the last row of one table into the first row of the next), Home and End to the first and last cell of the row, "+" or "=" and "-" step, Page Up and Page Down step by 8, Enter or Space opens the pick list (on a strip: next option), Delete or Backspace restores the default, 1 to 6 choose the part. The cursor skips "-" cells.

Shift + click or Shift + step on a voice cell applies the value to all six voices. The display keeps its two-line touch text.

### 3.4 MULTI (one page; MULTI 2/2 disappears)

Upper pair, rows k = 0..5 (tops y 172, 196, 220, 244, 268, 292), frames y 154..317:

VOICES, cells 0-11, x 34..749. Heads in the band (y 155..170) at the x below.

| Column | Cells | x | Content |
|---|---|---|---|
| VOICE | 0 | LED 40..47, number at 56 | LED sprite, orange while the voice sounds; number 1-6 |
| PART | 1-3 | 7 boxes of 24 at 100 + 24j (to 267) | strip OFF, 1, 2, 3, 4, 5, 6 |
| CARD | 4-5 | 3 boxes of 36 at 280 + 36j (to 387) | strip SVF, 4P, SMR4 |
| POLE MIX | 6 | text at 400, up to 8 letters | value cell: pole mix on 4P; 4-POLE or 2-POLE (the jumper) on SMR4; "-" on SVF |
| FLAVOUR | 7-9 | 4 boxes of 40 at 460 + 40j (to 619) | strip; "-" where the card has none |
| OUTPUT | 10-11 | 2 boxes of 48 at 640 and 688 (to 735) | strip MAIN, OWN |

ALLOCATION, cells 12-15, x 754..989. Title at 760.
- Row 0: MODE at 760; strip of 3 boxes of 56 at 812 + 56j (to 979): PER PART, CYCLIC, POLY.
- Row 1: UNISON at 760; strip of 6 boxes of 24 at 812 + 24j (to 955): 1 to 6.
- Rows 2-5: four printed lines, at most 37 letters each (x 760..981), saying in plain words what the chosen mode does with the PART column. Lettering white.

Break at row 6: spare y 316, line 317, panel 318..321, line 322, band 323..338, spare 339.

PARTS, cells 0-15, x 34..989, y 322..509. Rows k = 7..12 are parts 1 to 6 (tops y 340, 364, 388, 412, 436, 460); row 13 (y 484..507) is the keyboard line.

| Column | Cells | x | Content |
|---|---|---|---|
| PART | 0 | LED 40..47, number at 56 | LED green = the part being edited, orange while it sounds; a click on the row makes it the edited part |
| PROGRAM | 1-2 | text at 100, 16 letters (to 195) | print only |
| CH | 3 | text at 220 | value cell ALL, 1-16 |
| LOW | 4 | text at 280 | value cell, note name |
| HIGH | 5 | text at 340 | value cell, note name |
| KEYS | 6-14 | note n at x 400 + 4n .. 403 + 4n (to 911) | range bar in lettering white, rows top + 8 .. top + 15, from low to high; middle C at x 640 |
| VOLUME | 15 | number at 940 | value cell 0-127 |

- In the band over KEYS: octave names C-1 to C9 at x 400 + 48m. A 1 px ink 5 line at each of those x through rows 7 to 13.
- Keyboard line: y 491..500, each note 3 px of key and 1 px gap, naturals in lettering white, sharps in ink 6.
- Dropped from r1-13: the VOICES print column (the PART strip directly above says the same) and the volume bar (number only).
- Column starts are shared by the two tables: 40, 100, 280, 400.

Against r1-12's MULTI: same grid and frames; strips instead of one-word cells; MODE and UNISON as strips, not knobs; one keyboard at 4 px per note inside the part rows instead of a separate band at 7 px.

### 3.5 SEQ (one page; SEQ 2/2 disappears)

Label column: cells 0-2, text at x 40, values at x 100. Steps: 16 of 48 px starting on the cell edge x 212: step s (0..15) spans 212 + 48s .. 259 + 48s, centre 236 + 48s, ends at 979. Five steps equal four cells, so step edges meet cell edges at x 212, 452, 692, 932.

ARP AND PATTERN, cells 0-15, x 34..989, y 154..341, rows k = 0..6:

| Row | y | Label column | Steps |
|---|---|---|---|
| 0 settings | 172..195 | MODE at 40 with a strip of 3 x 56 at 100 + 56j; DIRECTION at 280 with a strip of 6 x 48 at 340 + 48j; OCTAVES at 640 with a strip of 4 x 24 at 700 + 24j; STEP at 820 with a value cell at 880 | none |
| 1 RHYTHM | 196..219 | RHYTHM at 40, value cell at 100 | print only: 8 x 8 white square for a hit, 2 x 2 ink 7 dot for a rest, centred on the step |
| 2 NOTE | 220..243 | NOTE at 40 | note name centred on the step |
| 3-5 VELOCITY | 244..315 | VELOCITY at 40 (row 3); LENGTH at 40, value at 100 (row 4) | bar 32 wide (220 + 48s .. 251 + 48s), foot at y 315, up to 56 high; number plate zone y 244..259 |
| 6 GATE | 316..339 | GATE at 40 | LED sprite at 232 + 48s, y 324..331: off, green (gate), orange (tie) |

Break at row 7: spare 340, line 341, panel 342..345, line 346, band 347..362, spare 363.

SEQUENCES, cells 0-15, y 346..509. The band carries the title at x 40 and the step numbers 1 to 16 centred on the steps; standing between the two tables, they number both.

| Row | y | Label column | Steps |
|---|---|---|---|
| 8-10 SEQ 1 | 364..435 | SEQ 1 at 40 (row 8); LENGTH at 40, value at 100 (row 9) | bars as VELOCITY, foot at y 435 |
| 11-13 SEQ 2 | 436..507 | SEQ 2 at 40 (row 11); LENGTH and value (row 12) | foot at y 507 |

- The three bar lanes are identical: 72 px, bars 32 wide and up to 56 high.
- End mark: a 2 px white line at x 210 + 48L and 211 + 48L (L = length), the height of its lane or, for the pattern, rows 1 to 6; it can be dragged; steps past it are ink 7.
- Playing step: its 48 px column filled ink 5 through the lanes.

Against r1-12's SEQ: no knobs. Its 16 unlabelled note knobs become printed note names, its eight stepped settings become strips, and the lengths are visible as end marks.

### 3.6 Rest of the panel (only what the tables depend on)

- Top block: PART on cells 0-2 (x 34..209), display on cells 3-12 (window 596 px, x 214..809), logo and controls on cells 13-15 (x 814..989; 174 px inside for the 162 px logo).
- Row 3: unchanged order, framed on y 514..629.
- Synth page: r1-01's placement moved onto the 60 px cells (the right-hand halves of rows 1 and 2 start at cell 8; output gain leaves the page for the top block, as r1-04 argues).
- Sparse pages: r1-12's row-key tables, in the table style of 3.2 (panel letters on ink 3, not glass).
- Key captions at most 8 letters; at most 7 in the first and last cell of a module.

### 3.7 MOD on the same grid (for r1-11 to confirm)

- Routes table: cells 0-11, x 34..749, y 154..509, rows k = 0..13 for the 14 slots. Heads: SLOT at 40, SOURCE at 100, DESTINATION at 220, AMOUNT at 340 (number), bar from x 400 at 2 px per step (to 653, zero at 526). The plain-words note shrinks to 13 letters from x 664, or goes.
- Right side, cells 12-15, x 754..989: band one frame with SLOT, SOURCE, DEST, AMOUNT knobs at x 782, 842, 902, 962, y 212; band two frame with the four modifier knobs at y 332; band three frame (y 394..509) is the modifier table, whose four rows are exactly what a one-band frame holds (tops y 412, 436, 460, 484).

## 4. What still worries me

1. Two walls 4 px apart at every boundary (wall, 4 px, wall; 7 px from each knob disc) have not been drawn at this pitch by anyone. If they read as one smudged double line, the fallback is one shared wall on the cell edge across (10 px from the discs) and 4 px kept down, which the table arithmetic survives.
2. Ink 6 walls are 2.2 to 1. They must be judged on the user's screen; the fallback is ink 7.
3. The display window loses 14 px each side. If that counts as changing the display, the top block does not fit 960 px and the whole 60 px grid falls; the next best is r1-04's 56 px grid with 20 px table rows.
4. No size smaller than 1x. 664 px leaves 64 px for a host's title bar and toolbar; a host with more than that cuts row 3, and there is nothing smaller to fall back to.
5. The 48 px step is the one measure on the page that is not the 60 px cell.
6. Ink 5 fill means "cursor row" in MULTI and MOD and "playing step" in SEQ.
7. MULTI and SEQ have no knobs at all. Arrow keys must reach the panel in every host (r1-10: decide this before building tables), and the drag feel of strips and cells has never been tried.
8. The whole panel redraws on any change. A table page is several hundred pieces of text, and the SEQ playing column moves at tempo: a fixed background layer has to exist first (r1-10).
9. Engine questions from round 1 are still open: what the PART column means in cyclic and poly modes, which rows the arp mode switches off, lengths 17 to 32 on 16 drawn steps, low above high.
10. POLE MIX still holds two different settings depending on the card.
11. Section names carry behaviour in the code (r1-10: lines 695-750) and tests do not compare pictures, so renamed sections and moved pop-ups can break silently.
12. A table's rows are 3 to 4 px off the knob lines (row centre y 208, knob line 212), which shows only on MOD, where knobs stand beside a table.
