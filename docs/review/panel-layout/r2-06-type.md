# Round 2, reviewer 06: typography and labels

Cross-examination of the thirteen round-1 files in `D:\000 software projects\eureka-vst\docs\review\panel-layout\`, under the user's constraint M58 (keep the sprites, the display, the fonts, the logo, the 16 inks and the look; change only layout and controls) and the 1024 px width limit.

New measurements in this file were taken from `D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png`. Nothing under `D:\000 software projects\eureka-vst\plugin\` was touched.

## 0. What I withdraw from my own round 1

| Round-1 proposal of mine | Verdict | Replacement |
|---|---|---|
| Focus shown in the display's lime with an underline | Breaks M58: lime belongs to the display only | Keep today's white plate under the focused label; use the same plate as the cursor in tables |
| 0.75x drawn natively with new small sprites and letters | Breaks M58: new sprites and, in effect, a new font | 0.75x is not offered (section 2.6) |
| Module title as dark letters on a white tab | The white plate would gain a third meaning (key caption, focus, title) | White title on an 11 px band in ink 6 (`#474a50`) |
| Title letters spaced at 7 px instead of 6 | 7 px becomes 10.5 px at 1.5x | Normal spacing; the band does the work |
| Key captions as plain print without plates | Key plates are existing art | Plates stay |
| Outlined strip on the 16-column, 1088 px grid | Does not fit 1024 px without 0.75x | 15 columns (section 2.1) |

## 1. The other proposals, and where each one breaks

The yardstick I use throughout is the label plate, because it is the widest thing a wall can hit. Measured: a plate is the text width plus 4 px, and 11 px high. Seven characters make 45 px (the widest knob label when focused), eight make 51 px, nine make 57 px (today's widest key captions, on the EXTRAS page). A plate is centred on its control, so a 45 px plate covers centre -22 to +22 and a 57 px plate covers centre -28 to +28. Knob ink covers centre -20 to +19 across and centre -20 to +21 down.

| File | Strongest flaw, in pixels | M58 | 1024 px |
|---|---|---|---|
| r1-01-grid | Boxes inset 4 px put each wall 28 px from the knob centre: a 57 px key plate lands on the wall, a focused 45 px plate clears it by 5 px, and two walls 8 px apart read as one fat stripe (1 + 8 + 1). The 1024 version deletes the side margins: boxes run x 4 to 1019, so the sides have 4 px against 24 px top and bottom and the corner screws (x 8 to 23) sit inside the boxes. | Display widened to 228..859 alters the display art. 0.75x assumes a new 4x5 font. | Only by deleting margins |
| r1-02-outlining | The title is notched into the top wall, so the wall passes through the middle of the letters. Title and label stay the same size, ink and weight; in the sketch `D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\B-grey-lift.png` the titles still read as labels. Boxes are 80 px high with 48 px between rows, so over a third of the panel's row height is still unowned. | 0.75x needs 36 px knobs and a 4x5 font (new sprites, new font), or resampled walls of about `#5e6167` (not one of the 16 inks). | No: 1088 px, depends on 0.75x |
| r1-03-grouping | Outlines in white, the lettering's own ink, with the wall 24 px from the centre: a focused 45 px white plate ends 1 px from a white line and fuses with it. Lines at 18.2:1 compete with every legend. The title sits outside the box, so it floats again. | 0.75x assumes a 4x5 font. | The 1024 version leaves the row-3 keys at a 54 px pitch: 45 px plates 9 px apart, 57 px plates overlapping by 3 px |
| r1-04-width | A 56 px pitch: 51 px plates are 5 px apart and 57 px plates overlap by 1 px. The display is narrowed from 624 to 592 by shaving its surround from 16 to 8 px. The SIZE key is removed to make room for OUT GAIN. | The shaved surround changes the display art. 0.75x needs a hand-drawn 4x5 letter set, a third sprite set and 1 px display dots. | Yes (1008 px) |
| r1-05-hierarchy | The module is marked by a fill in ink 4, which is 1.19:1 against the panel: invisible on a dim or uncalibrated screen. By its own figures the knob body drops from 1.37:1 to 1.15:1 on that fill. Two title styles (filled bar for the sound path, open bar for the rest) are a second code to learn, and row 3 and the top block keep the old title and rule, so one page has three systems. | The fill changes the flat black panel the user likes. 0.75x assumes 4x5 titles. | No: plates would run x 4 to 1020 and meet the corner screws |
| r1-07-vertical | The gap between boxes (8 px) is smaller than the air inside a box (10 to 13 px), so by nearness a knob belongs to its neighbour's box more than to its own title; the author says so. Knob rows are 112 px apart but row 3 is 128 px below: two row pitches. Walls 28 px from the centre have the plate problem of r1-01. The title has no band, so it differs from a label only by position. | 0.75x uses a new 5 px font. | Only through 60 px cells (see r1-08) |
| r1-08-pages | 60 px cells with walls 2 and 3 px inside the cell edges leave 54 px between walls: an 8-character plate (51 px) clears by 1 to 2 px and a 9-character plate (57 px) overruns both walls. 60 is 3.75 units of 16, so the unit that every other distance is built from is abandoned. The band is ink 4 (1.19:1), in practice no band. | Display cut from 624 to 596 px (14 px off each side of the surround) alters the display art. 0.75x wants drawn "about 4x5" legends. Rule R9 changes the pixel theme, which is out of scope. | Yes |
| r1-09-precedent | Nothing moves, so module edges still fall at a different x on every row and row 1 keeps two empty cells: half of the diagnosed cause is left in place. The 1024 version subtracts 32 from every x: the outer walls land on x 0 and 1023, the panel's own edge, the corner screws sit inside the strips, the bottom pair crosses the line at y 655 and the top-right screw (x 1000..1015) touches the logo (ends x 1001). The band is ink 4 again. | 0.75x drawn with 5 px letters is a new font. | Only with 0 px margins |
| r1-10-redteam | Pads filled ink 4 with no lines: the pad edge is 1.19:1, so only the 11 px band in ink 6 is reliably visible and the 16 px channel between pads is the same 16 px the user already calls incoherent. At 1024 the side margins are 8 px against 38 px between rows, and the corner screws go. Its case against hairlines (a wall 1 px from a focused plate) is true of walls on the old rule ends (centre +23), not of walls on the cell line (centre +/-32, 9 px clear). | The fill changes the panel's look. 0.75x needs a 4x5 title. | Only with 8 px margins |
| r1-11-mod-matrix | Every route value can be edited two ways, in its table cell and on one of eight knobs beside the table, so there are two focus marks for one value. The amount bar's track is ink 5 (1.37:1), so the bar reads as a detached white stub. | The table itself is clean (the recessed window is existing art). 0.75x wants a 4x5 font. | Yes in its 15-column form (table x 40..728) |
| r1-12-sparse-pages | 30 px rows: 45 px at 1.5x, not a whole number of 8 px text lines, and 11 rows where 24 px rows give 14. The 60 px lattice and the display cut to 596 px, as r1-08. The rule that every page must fill all 48 places forces new explanatory wording written to fill space. | Tables drawn as "glass" in the display's three inks, with the touched cell reversed, put lime outside the display and add a second, imitation display. The logo is moved and described as 168 px wide (it measures 162). 0.75x: 30 px rows become 22.5 px. | Yes |
| r1-13-multi-seq | Its tables use their own vertical rhythm (modules of 144 px at y 192, 384, 576) instead of the knob rows' 128 px, so no line stays put when the page changes. The white plate means "the chosen value" here but "the focused control" on knob pages. Option strips of 24 px cells hold three characters with 3 px between plates; 40 px cells hold six characters with 1 px. Row 3 (16 controls) is not re-fitted to its 15 columns. | Clean. 0.75x wants drawn 4x5 letters. | Yes, and its grid (1024 px, 15 columns of 64 px) is the right one |

Summary of the cross-check: every one of the thirteen files assumes, for 0.75x, a new small font, new small sprites, or resampling that leaves the 16 inks. Three files alter the display's own art to gain width (r1-01, r1-04, r1-08, and r1-12 by following r1-08). Two rest module grouping on ink 4, which cannot be relied on to be seen (r1-05, r1-10).

## 2. Decisions

### 2.1 Grid: 15 columns of 64 px, panel 1024 x 672

Keep the 64 px pitch and the 16 px unit; drop one column. The panel is 1024 x 672 with 32 px side margins. Cell lines are at x = 32 + 64k (k = 0 to 15, that is 32 to 992) and knob centres at x = 64 + 64c (c = 0 to 14).

Reasons, all from the type and the fixed art:

- At 64 px a wall on the cell line clears a focused 7-character plate by 9 px on each side. At 60 px it is 4 to 5 px, at 56 px neighbouring 8-character plates are 5 px apart. The letters are fixed at 6 px per character by M58, so the pitch has to give, not the type.
- The display (624 px) and the logo (162 px) fit untouched: 960 - 624 = 336 px remain for the two side cells. At 60 px cells the display has to be cut; at 16 columns of 64 px there are no margins.
- The synth page has exactly 45 knobs above row 3 (counted on the screenshot: 16, 14 and 15). Fifteen columns by three rows is 45 cells, so the page fills with no empty cell. The three empty cells that make today's rows ragged disappear.
- The sequencer's 16 steps do not need a 16th knob column: r1-13 already draws them as 48 px table columns on this same panel.
- If a host window turns out to take a few pixels of the 1024, the side margins can drop from 32 to 24 px for a 1008 px panel without moving anything inside.

### 2.2 Gutter: none across (one shared wall on the cell line), 32 px of bare panel between rows

Across, the wall is a single 1 px line on the cell line, shared by the two modules. This is the only wall position that clears every plate (9 px beside 45 px, 3 px beside 57 px), and it puts a printed line exactly where today there is only a gap equal to the knob gap. Knob ink is then 11 px from the wall on one side and 12 px on the other; a 1 px difference at that distance is not visible.

Down, rows stay 128 px apart and each row is a strip 96 px high, leaving 32 px of bare panel between strips. Inside a strip nothing is more than 16 px from its neighbour, so the 32 px channel is twice any inner distance and the rows read as rows. Stacking strips with no channel (r1-08) would save height the panel does not need: 728 px are available and 672 are used.

### 2.3 Outline, band or tint: outline in ink 7 plus a title band in ink 6; no tint

- Outline: 1 px, ink 7 (`#7a7e85`, 4.83:1 on the panel). White lines (r1-03, r1-04) compete with the lettering. Ink 6 lines (2.22:1) are too close to vanishing at 1 px. Ink 7 is already used for disabled print, so no new colour.
- Band: 11 px, filled ink 6 (`#474a50`), directly under the top line of each module. White letters on ink 6 are 8.2:1. The band is the same height as a label plate, so bands and plates are one family of shapes.
- No tint behind modules: ink 4 is 1.19:1, it lowers knob contrast, and it changes the flat black panel.
- One title style for every module. No filled-versus-open distinction.

### 2.4 Title placement

White 5x7 letters, normal spacing, on the band; text top 2 px below the band's top (the same 2 px padding a plate has); text left edge 12 px inside the left wall. Twelve pixels is where the knob ink and a 7-character label begin, so title, knob and label share one left edge. The title is now the only white-on-grey text on the panel: it differs from a label by ground, position and alignment, with no new font.

A one-cell module (OUT) has room for 8 title characters; no title needs more than one cell allows.

### 2.5 Table rows: 24 px for editable tables, 16 px for pick lists

One text line is 8 px (7 px of letter plus 1 px). 24 px is three text lines: letters start 8 px down, and the 11 px cursor plate has 6 px above and 7 px below, so plates on adjacent rows are 13 px apart. 16 px is two text lines and suits lists that are only read and picked from (library names, source and destination lists). Reject 30 px (45 px at 1.5x, and fewer rows), 17 px and 32 px.

A table module spanning one, two or three strips (96, 224 or 352 px including the channels it swallows) holds 3, 8 or 14 rows of 24 px, or 5, 13 or 21 rows of 16 px, below its band.

### 2.6 0.75x: not offered

- The size is stored as a whole number of half-sizes clamped 2 to 4 (`D:\000 software projects\eureka-vst\plugin\source\ui\HardwarePanelView.cpp` lines 134 and 258); 0.75x would be 1.5 and cannot be expressed. At least six further places in that file assume exactly three sizes.
- A drawn 0.75x needs letters about 4x5 and 36 px knobs: a new font and new sprites, both ruled out by M58.
- A resampled 0.75x makes the 5x7 letters 3.75 x 5.25 px. In my round-1 tests (the files beginning `r06-` in `D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\`) nearest-neighbour scaling drops whole strokes and area averaging turns strokes 19 to 75 percent grey, so ENV reads as ENU, and the result is no longer in the 16 inks.

The need for 0.75x came from a 1088 px panel on a 1024 px screen. A 1024 px panel removes the need. Fit-to-screen then means: choose the largest of 1x, 1.5x and 2x (1024 x 672, 1536 x 1008, 2048 x 1344) that fits. If a smaller size must ship for screens narrower than 1024 px, it should be a plainly labelled resampled view of the 1x picture, and no layout decision may depend on it.

## 3. The one design I would accept

All positions are at 1x. Every edge is an even number, so every edge is whole at 1.5x.

### 3.1 Frame

- Panel 1024 x 672. Corner screws stay 8 px from the edges. The two middle screws are removed (the bottom one would touch a strip).
- Five strips, each x 32 to 991 and 96 px high, at y = 40 + 128s to 135 + 128s for s = 0 to 4: 40..135 (top strip), 168..263, 296..391, 424..519 (knob rows 0 to 2), 552..647 (row 3). Top margin 40 px, bottom margin 24 px.
- Each strip has a 1 px outline in ink 7 and 1 px walls in ink 7 from its top line to its bottom line at the module boundaries listed below.
- Inside each module, rows 1 to 11 below the top line are the band, filled ink 6, with the title in white at left wall + 12, text rows 3 to 9 below the top line.
- Control line of a strip: C = strip top + 48 (88, 216, 344, 472, 600). Knob ink C-20..C+21; label text rows C+32..C+38; focus plate rows C+30..C+40; bottom line C+47. Counted down a strip: line 1, band 11, air 16, knob 42, air 10, label 7, air 8, line 1 = 96.
- Keys use today's stack on the same line: light C-16..C-9, key C..C+17, caption plate C+30..C+40.
- Logo: unchanged art, in the top margin, right edge on the outer wall: x 830..991, y 12..35 (4 px above the top strip, as today).
- Frames and bands are painted only: no new components, so the hit areas and the tests' component lists are untouched (r1-10's condition).

### 3.2 Top strip (y 40..135)

| Cell | x | Contents |
|---|---|---|
| PART | 32..192 | Band "PART". Two columns of three: light at x 40 and 120, key at 56 and 136, number plate at 96 and 176 (column pitch 80, was 96). Key rows at y 60, 84, 108 (pitch 24, was 32). 7 px clear to each wall. |
| Display | 192..832 | No band. The display's surround, unchanged, at x 200..823, y 48..127: 7 px of panel on all four sides. |
| Panel controls | 832..991 | Band (title: see worry 8). SIZE, DATA, VIEW at x 864, 912, 960 (pitch 48), on control line 88, all three captions on one line. 15 px clear to each wall. |

The walls at 192 and 832 are on half-cell lines (32 + 32j).

### 3.3 Synth page (rows 0 to 2)

| Row | Modules (cells) | Walls at x |
|---|---|---|
| 0, y 168..263 | OSC 1 (0-3), OSC 2 (4-7), ENV 1 (8-11), LFO 1 (12-14) | 32, 288, 544, 800, 991 |
| 1, y 296..391 | MIXER (0-7), ENV 2 (8-11), LFO 2 (12-14) | 32, 544, 800, 991 |
| 2, y 424..519 | FILTER (0-4), VOICE LFO (5-6), OUT (7), ENV 3 (8-11), LFO 3 (12-14) | 32, 352, 480, 544, 800, 991 |

This is r1-08's arrangement on 64 px cells. The walls at 544 and 800 run through all three rows: left of 544 is the sound path read downward (oscillators, mixer, filter, output), right of it the three envelope and LFO pairs, numbered 1 to 3 downward (r1-03's grouping). No cell is empty.

### 3.4 Row 3 (y 552..647)

Eight knobs and eight keys must share fifteen cells. The captions decide how:

| Module | x | Controls |
|---|---|---|
| PART SETUP | 32..544 | 8 knobs, cells 0 to 7 |
| The four page keys with captions of 3 to 5 characters (plates 33, 21, 21, 33 px) | 544..736 | Pitch 48: centres 568, 616, 664, 712. Plates at least 15 px apart, 7 px from the walls. |
| The two keys with plates of 45 and 39 px | 736..864 | Pitch 64: centres 768, 832. 9 px from the wall. |
| The two keys with plates of 45 and 27 px | 864..991 | Pitch 64: centres 896, 960. 9 px from the wall. |

Rule: controls sit at 64 px; keys whose captions have five characters or fewer may sit at 48 px (three units). A 7-character caption at 48 px would leave 3 px between plates, so the rule is forced by the type. The same 48 px is used for SIZE, DATA, VIEW.

### 3.5 Other pages

One system: the same five strips; rows 0 to 2 are the page area. A module may span one to three strips downward and any whole number of cells across. Where values are discrete, the module is a table.

- MOD: r1-11's routes table in cells 0 to 10 (x 32..736), 14 rows of 24 px over three strips, and its four-knob-wide module in cells 11 to 14. I would drop the four knobs that duplicate table cells and keep the modifier knobs.
- SEQ: r1-13's step table across x 32..991: a name column to x 224, then 16 steps of 48 px (224..992). Every fourth step boundary is a cell line (224, 416, 608, 800, 992).
- MULTI: r1-13's voice and part tables with 24 px rows; keyboard strip 128 notes at 4 px = 512 px = eight cells.
- OPTIONS, EXTRAS, LIBRARY, save: one full-width table or list each (r1-08's rule R7). On and off are an option cell, not a row of keys. Explanatory print only where it tells the user something a label cannot; a page is not required to fill every cell.

### 3.6 Type by role

| Role | Spec |
|---|---|
| Module title | 5x7, white, on the ink 6 band; left wall + 12; one per module |
| Knob label | 5x7, white, centred under the knob, at most 7 characters |
| Focused knob label | Today's white plate with dark letters (45 px at most), unchanged |
| Key caption | Today's plate, unchanged; at most 7 characters at 64 px pitch, 5 at 48 px. With EXTRAS turned into a table no 8- or 9-character caption remains, so the width check at `HardwarePanelView.cpp` line 553 can drop from 62 px to 45 px |
| Table name, value, column head | 5x7, white; heads on the first row below the band |
| Table cursor | The white plate on the one cell that DATA, wheel, drag and arrow keys edit; one per page; no frame, no row fill |
| Option strip | Chosen option white, the others ink 7; the plate appears on the chosen option only while the cursor is on that cell |
| Ink 7 print | Always "not live": not chosen, switched off, zero amount, or explanation. Never a value in effect |
| Lime | Display only |

## 4. What still worries me

1. Zero slack in width: the panel is exactly 1024 px. The 1008 px fallback (24 px side margins) should be decided before drawing, not after.
2. The filled band is the one new shape on the panel. If the user reads it as a new style, drop the fill and keep a 1 px ink 7 line under the title at the same height; nothing else moves.
3. A band (ink 6, 11 px) and a disabled key plate (ink 7, 11 px) are close relatives. They differ in width and position, not in kind.
4. The white plate keeps two meanings (a key's caption, and the focused control). I would have removed one; M58 keeps both. The focused state has never been photographed, so the 9 px claim needs a mock with a focused knob next to a wall.
5. Two pitches for controls (64 and 48 px). Declared and forced by caption length, but it is a second number.
6. Row 3's walls at 736 and 864 do not continue the 800 wall above them; only 544 runs the full height. The top strip's walls (192, 832) align with nothing below.
7. PART keys move from a 32 px to a 24 px row pitch (6 px between keys) to make room for the band.
8. The right-hand top cell has no title today. It needs one word ("PANEL" is my suggestion) or a band with no text; and the logo is 162 px over a 160 px cell, so its left edge overhangs the wall at 832 by 2 px.
9. Margins are 40 px top, 24 px bottom, 32 px sides: three values, because the logo lives in the top margin.
10. ENV 1 and LFO 1 move to row 0 and MIXER to row 1. That changes positions users know, and r1-10 notes that module names carry VIEW behaviour and that tests list components by page; both need checking by whoever edits the code.
11. Inside a strip a label is 8 px from the bottom line but 10 px from its own knob.
12. Dropping 0.75x contradicts the brief's statement that it is being added. If another session has already built it, the resampled-view fallback in 2.6 is the only form compatible with M58.
