# Round 2, reviewer 01: grid and measurement (cross-examination)

Read-only. Nothing under `D:\000 software projects\eureka-vst\plugin\` was touched, nothing was built or rendered in this round. I read all thirteen round-1 files in `D:\000 software projects\eureka-vst\docs\review\panel-layout\` and looked at three of the sketches in `D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\` (`B-grey-lift.png` from reviewer 02, `mock-28-ink4.png` from reviewer 05, `r08-mock-synth-A.png` from reviewer 08). All numbers are pixels at 1x. "Ink n" is entry n of the existing 16-ink palette: ink 2 #0a0b0d (the plate), ink 4 #1c1f23, ink 6 #474a50, ink 7 #7a7e85, ink 8 #f6f6f2 (legends).

Short answer: my own round-1 grid does not survive. The only grid that fits 1024 px, keeps every sprite and keeps a margin for the screws is the 60 x 120 cell that reviewers 08 and 12 reached independently. I adopt it, with one gutter of 4 px across and down, an outline and a 12 px title band both in ink 6, tables on 24 px lines, and no 0.75x size at all.

---

## 1. Breaking the proposals

### 1.1 The test every proposal has to pass

| Test | Number |
|---|---|
| Width | at most 1024. Today 1088. |
| Screws | 16 px sprites 8 px in from each corner (x and y 8..23). A side margin under about 26 px puts them on the content. |
| Display | bezel 624 wide today, the 40 characters need 556. |
| Fixed top block | PART (176) + display + right block (176). |
| Fixed bottom row | 8 knobs + 4 + 2 + 2 keys = 16 places. Synth row 0 also needs 16 (4 + 4 + 8). SEQ needs 16 steps. So 16 columns are not negotiable. |
| M58 | no new or redrawn sprites, no new font, no new colour use, display and logo kept. |
| The diagnosed fault | separation across (between modules) must equal separation down (between rows). Any design with rows further apart than modules keeps the stripes. |

### 1.2 One by one

| File | Fits 1024 at 1x | M58 | Strongest flaw, with numbers |
|---|---|---|---|
| r1-01 (mine) | Only by deleting the side margins: boxes x 4..1019. | Display widened 624 to 632: touches the display. | (a) 4 px side margins against 24 px top and bottom, and the corner screws (y 8..23) touch the box tops (y 24): 0 px. (b) 8 px between modules but 24 px between rows: a 1 : 3 ratio, so the stripes I measured in round 1 are still there. (c) No band, so a title is still the same type as a label. (d) Three holes scattered at row 1 cell 7, row 2 cell 7, row 1 cell 15. (e) Outline in ink 6 alone (2.2 : 1) with nothing else marking the module. Withdrawn. |
| r1-02 outlining | No: stays 1088. Its own section 4.1 shows the top block needing 996 px in 960 at a 60 px pitch and stops there. | Passes. | Shared wall (0 px between modules) but 48 px channels between rows: the worst across-to-down ratio of all. The sketch `B-grey-lift.png` reads as four ruled strips with compartments. The title notched into the top line removes the wall where the title is; for the logo that erases x 872..1047 of a line that runs 864..1056, so the right box has no top. Holes at row 1 cell 8 and row 2 cells 7-8. |
| r1-03 grouping | No: 1088. The 1024 variant was not checked against the top block or the bottom row. | Passes, but the outline is ink 8 (white), as loud as the lettering. | Walls at knob centre -24 and +23: 3 to 4 px from the knob's ink (-20..+19) and 3 px from a 7-letter label. Title stays above the box, in the gutter, so it belongs to no box. Three separations (16 px in a block, 80 px between blocks, 48 between rows). The 80 px block gap (x 536..616) meets none of the bottom row's seams (544, 800, 928). Its facts stand: ENV n and LFO n are one stored record; OUT GAIN is one global parameter. |
| r1-04 width | Yes: 1008 x 608, the only proposal that also leaves real height (120 px) for the host window. | 1x: bezel border cut from 16 to 8 px, SIZE key removed. Its 0.75x needs a third sprite set and a hand-drawn 4 x 5 font: rejected. | The lattice is not uniform: knob centres 48, 104, 160, 216, then 296 (a 24 px jump at every box boundary), so only rows cut 4 + 4 + 4 + 4 line up. FILTER 5 + VOICE LFO 3 puts its seam about 56 px off the seams above and below, MOD's 14 slots and the 16 steps get irregular pauses, MIXER has to be reordered into two fours and SETUP merged with PROGRAM to obey "four boxes a row". Knob ink 16 px apart, 7-letter labels 15 px apart, two 8-letter plates 5 px apart. Outline in white. |
| r1-05 hierarchy | No: 1088 (plates would run 4..1020 at 1024, the same fault as mine). | Arguable: every module body filled ink 4 turns most of the page from #0a0b0d to #1c1f23. That is the "overall look" changed. | The tint is 1.19 : 1: invisible on a dim or crushed screen, and where it does show it lowers the knob body's contrast from 1.37 to 1.15 (its own figure). 8 px across against 32 px down (1 : 4). Two kinds of title bar. The top block and bottom row are left unframed, against "each module". ENV n is separated from LFO n. A 184 x 96 px bare gap on row 2. Tables at 16 px lines. What its sketch `mock-28-ink4.png` does prove: a filled ink 6 bar 12 px high is a clear header, and two outlines a few pixels apart read as two boxes, not as one thick line. |
| r1-06 type | No: 1088, and it relies on a natively drawn 0.75x for the user's screen. | Fails three ways: new 36 px knob and 24 x 12 key sprites; focus shown in the display's lime (#b4e61e), which the round-2 brief rejects by name; the white plate moved from keys to 19 title tabs (about 7,600 px of white in new places). | Full-width strips x 32..1056, 112 px high, 16 px apart, with shared dividers: stripes by construction (0 px across, 16 down). What stands: a label under a control is at most 7 characters (41 px); and its picture `r06-scale075-row1.png`, which shows that shrinking the 1x picture to 0.75x makes the 5 x 7 lettering unreadable. |
| r1-07 vertical | No at 1088. Its 1024 note (60 px pitch, walls at centre +/-26, 36 px margins) does add up to 1024 but was not carried through. | 1x passes. Its 0.75x table assumes a 4 x 5 font: rejected. | The page area is 3 x 104 + 2 x 8 = 328 px, and one head line plus 14 MOD slots at 24 px is 360, so it is forced down to 16 px lines. Row centres 232, 344, 456, 584: three pitches of 112 and one of 128, off any single lattice. DATA knob centre 104 against display centre 96. What stands, and what I had wrong: the gutter must be the same across and down inside the page. |
| r1-08 pages | Yes: 1024 x 672, 60 x 120 cells. | 1x: display surround trimmed from 624 to 596 (characters untouched): needs the user's eye. Its 0.75x (45 px cell, 36 px sprite) is a redrawn sprite set: rejected. Rule R9 changes the pixel theme, which nobody complained about. | Title band in ink 4 (1.19 : 1): the same invisible tint as reviewer 05, so on a dim screen the title has no band and the module is an ink 6 hairline only. Three different margins (44 top, 34 sides, 32 bottom) because the logo is parked in the top margin, 10 px from the corner screw (logo ends x 989, screw starts x 1000). The spare column: x 934..989 bare for 356 px, so the page stops 60 px short of the top block and the bottom row, which is the "notch" its own finding 1.3 complains of. |
| r1-09 precedent | No: 1088. Its 1024 variant puts the outer walls on the window edge (x 0 and 1023) and the screws on the bottom line (y 655) and against the logo: it says so itself. | Passes. | Nothing moves, so module edges stay at seven different x. Shared walls with 32 px between rows: stripes. Band in ink 4 (1.19 : 1) again. Row box bottom at 655 on the bottom row runs through the screws at y 648..663. It keeps the blank cell (64 px) as a second kind of separation on sparse pages, which is today's two-conventions fault (16 and 80) renamed (0 and 64). |
| r1-10 red team | No: 1088. The 1024 variant has 8 px margins and loses the corner screws. | Passes (panels in existing greys are allowed by M58), but see the tint. | Modules are ink 4 pads with no outline. If the pad does not show (1.19 : 1) only the 11 px ink 6 band is left: a lid and no floor, which is reviewer 07's finding V1 again. 16 px across against 38 px down. The centre channel is 16 px on rows 0 and 3 and 80 px on rows 1 and 2. The bottom-middle screw (536..552, 648..664) touches both pads (they end at 656). Its warnings are the ones to carry into any build: the tests compare no pictures, pop-ups hang off row and column positions, the white plate under a focused knob has never been photographed, module names select the VIEW curve. |
| r1-11 MOD table | No as written: table 40..792 and knobs 808..1048 are 1088 coordinates. | 1x passes. Its 0.75x asks for a real 4 x 5 font: rejected. | It keeps the white rule and the 16 px break (the diagnosed fault) and adds the recessed list window as the module frame, a second frame style next to whatever the knob pages get. Table bottom y 536 is 30 px above the bottom row where knob pages leave 47. The content is right and re-fits the 60 px lattice (section 3.6): 24 px lines, cells in multiples of 8, the hardware's eight pots beside the table. |
| r1-12 sparse pages | Yes: 1024 x 664, the same lattice as reviewer 08 with equal margins. | Arguable to failing: "glass" tables. Every list and table is filled in the display's dark green (ink 10) with lime text (inks 11 and 12), and values are set in the display's 10 x 14 character. That spreads the display's colour and letter over half of MULTI, LIBRARY and EXTRAS. Lime for one focused label was rejected; this is far more lime. Also a new voice-level meter and a new save page with four new keys. | 30 px lines give 11 lines in the page, so MOD's 14 slots need two tables of seven. Says the two centre screws must go; they need not (they sit at y 8..23 and 640..655, the frames start at y 34 and end at 629). Three lines of new wording on OPTIONS. Its frame (ink 6 outline, 12 px filled ink 6 band, 4 px gutter, flat plate body) is the one I take. |
| r1-13 MULTI and SEQ | Only by using 15 columns of 64 px (content 40..984). | 1x passes. Its 0.75x asks for drawn 4 x 5 letters: rejected. | Fifteen columns cannot hold the bottom row (16 places) or synth row 0 (16 knobs); it leaves that to "the panel-wide grid". Steps at 48 px beside a 176 px label column is a second column pitch on one panel. Modules at a 192 px pitch (rules at y 192, 384, 576) are off the row lattice. Keeps the white rule and 16 px break. No knob at all on two pages. The cells themselves (option strips, the 4 px-per-note keyboard, 24 px lines) re-fit the 60 px lattice. |

### 1.3 Where round 1 "converged", attacked

1. **"A 1 px ink 7 outline."** Ink 7 was only ever drawn with shared walls (reviewer 02's sketches). Nobody drew two ink 7 walls a few pixels apart; at 4.8 : 1 that is a bright double line at every joint. Ink 7 is also the ink that already means "this control does nothing here". The case for ink 7 over ink 6 was survival at a shrunk 0.75x, and that size should not exist (1.3 point 5). The choice of ink is tied to the choice of wall: shared wall, ink 7; two walls and a gutter, ink 6.
2. **"Gutters from 4 to 32 px."** The range hides the real split. Reviewers 02, 05, 06, 09, 10 and I kept the rows further apart than the modules (0 to 16 px across, 16 to 48 down). Only 04, 07 (inside the page), 08 and 12 made the two equal. The measured fault was a ratio (24 px across, 47 down); only an equal gutter both ways removes it. A shared wall cannot be equal both ways without turning the whole panel into one ruled sheet.
3. **"Width: 64 pitch minus margins, 60 px cells, or 56 px pitch."** Two of the three fail. 64 px x 16 = 1024 leaves 0 to 8 px of margin and the screws land on the content (three reviewers, me included, admit it). 56 px needs a non-uniform lattice and squeezes 7-letter labels to 15 px apart. 60 px is the only one left, and it has a price nobody stated plainly: 1024 - 2 x 34 (margins) - 2 x 176 (side boxes) - 2 x 4 (gutters) = 596. The display's surround must lose 28 px. There is no 1024 px layout with margins that keeps the 624 px bezel.
4. **"Tables at 24 or 30 px."** 30 px gives 11 lines in a 360 px page: MOD's 14 slots do not fit one table. 16 px (reviewers 05 and 07) leaves no room for a cursor frame around a 7 px letter and an 8 px bar. 24 is the only value that puts a head and 14 slots in three rows of the lattice.
5. **"0.75x."** Every route is closed. Drawn natively it needs 36 px sprites and a 4 x 5 font (six reviewers ask for exactly that): new art, rejected. Shrunk from the 1x picture, the lettering breaks (`r06-scale075-row1.png`) and ink 6 lines vanish (reviewer 02). And the size variable cannot express it: `halves` is a whole number limited to 2..4 and the window size is `kWidth * halves / 2` (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp, lines 177 and 256 in today's working tree; the brief cites 134 and 258, the file has moved under the other session). Changing the unit to quarters would misread every stored setting. The only job 0.75x ever had was to fit the user's screen; a 1024 px 1x does that job.
6. **"Move ENV/LFO 1 and 3 so edges align; OUT relocated."** Moving them one or two cells (reviewers 02, 10 and I) leaves holes inside the page at cells 7 or 8. Only reviewer 08's placement has no hole inside a block (section 3.5).

---

## 2. Decisions

| Question | Decision | Reason |
|---|---|---|
| Column pitch | 60 px, 16 columns | Largest whole pitch that leaves room for the screws inside 1024. Uniform, so 16 steps, 14 slots and all seams line up. Every sprite is used as it is: 48 px knob, 12 px between sprites, knob ink 20 px apart (24 today). |
| Cell | 60 x 120, a 1 : 2 rectangle (today 64 x 128, the same proportion) | 120 = 5 table lines of 24. Three rows hold one head and 14 lines. |
| Panel | 1024 x 664: 16 x 5 cells and a 32 px margin on all four sides | One margin, one cell, one count. 8 px lower than today. |
| Sub-unit | 4 px | 60, 120, 24, 12, 4 and 32 are all multiples of 4; at 1.5x everything is a whole number. |
| Gutter between modules | 4 px of bare plate, the same across and down (each wall 2 px inside its cell) | Equal both ways is what removes the stripes. 4 and not 8 because the room is better spent inside the box: 7 px from wall to knob ink, 5 px to a focused 7-letter plate. At 8 px the white plate would sit 3 px from a wall. |
| Outline, band or tint | Outline and band, both ink 6. No tint. | The band is an area, so it survives where a hairline does not, and it gives the title a different look from a label without a new font. Ink 4 for a band or a body is 1.19 : 1 and cannot be relied on. A tinted body changes the flat black plate, which is the look the user asked to keep. |
| Outline ink | Ink 6 (#474a50, 2.2 : 1) | Band and outline are then one piece, like a tab on a frame. Two ink 7 lines 4 px apart would be the loudest thing on the panel after the lettering. To be confirmed by one drawn comparison (section 4, item 1). |
| Title | Inside the band, white (ink 8) on ink 6, 8.2 : 1, left edge 6 px from the left wall | The title is part of the frame, not part of the knob row. Notched titles break the wall; titles above the box belong to the gutter. |
| White plate | Stays what it is today: key captions and the label of the focused knob | No lime, no white title tabs. |
| Table line | 24 px | See 1.3 point 4. Holds a 7 px letter with 8 above and 9 below, an 8 px bar, an LED sprite, or a key sprite (16 px body). |
| 0.75x | Not offered. Sizes are 1x (1024 x 664), 1.5x (1536 x 996), 2x (2048 x 1328). | See 1.3 point 5. No change to the size code or the stored setting. No "fit" by a free ratio either, for the same reason. |
| Label length | At most 7 characters under a control (reviewer 06's rule) | A 7-letter key plate is 45 px: 5 px from each wall. An 8-letter plate (51 px) would be 2 px from the walls. Longer names go in tables, where they are printed in full. |

---

## 3. The one design I would accept

### 3.1 Lattice
- Panel 1024 x 664.
- Cell edges across: x = 32 + 60k, k = 0..16 (32, 92, 152 ... 992). Column c has its centre at x = 62 + 60c (62 ... 962).
- Cell rows down: Y = 32, 152, 272, 392, 512 (ending 632). Row 0 is the fixed top block, rows 1 to 3 the page, row 4 the fixed bottom row. Centre lines Y + 60 = 92, 212, 332, 452, 572.
- Screws: all six kept, 8 px from the edges: (8, 8), (504, 8), (1000, 8), (8, 640), (504, 640), (1000, 640). Each sits in the middle of the 32 px margin, 10 px clear of the nearest wall. The middle pair stands over the seam between columns 7 and 8.

### 3.2 The box (every module on every page, top block and bottom row included)
For a module on columns a..b and rows starting at Y and spanning m rows:
- Left wall x = 34 + 60a. Right wall x = 89 + 60b. Top wall y = Y + 2. Bottom wall y = Y + 120m - 3. So a box is 60n - 4 wide and 120m - 4 high (116 for one row), and the outermost walls are at x 34 and 989, y 34 and 629: 34 px from every edge of the panel.
- Walls 1 px, ink 6, square corners.
- Band: the top 12 rows of the box (y = Y + 2 .. Y + 13), full width, filled ink 6.
- Title: existing 5 x 7 capitals, ink 8, left edge at left wall + 6, text rows Y + 5 .. Y + 11.
- Body: bare plate. The white rule under titles is removed everywhere.

### 3.3 A control in its cell
- A control's centre is its cell's centre: (62 + 60c, Y + 60).
- Knob: sprite Y + 36 .. Y + 83 (ink Y + 40 .. Y + 81). Label text Y + 92 .. Y + 98; the focused plate Y + 90 .. Y + 100.
- Key (reviewer 08's stack, which ends the three different key heights): lamp Y + 36 .. Y + 43, key body Y + 52 .. Y + 67, caption plate Y + 90 .. Y + 100. A key with no lamp leaves the lamp place empty.
- Clear space, top to bottom: band to knob ink 26, knob to label 10, label to bottom wall 18 (16 under a plate). Sideways: wall to knob ink 7, knob ink to knob ink 20, 7-letter label to wall 6.

### 3.4 Fixed blocks
| Module | Columns | Box x | Box y | Contents |
|---|---|---|---|---|
| PART | 0-2 | 34..209 | 34..149 | six keys in two groups, key tops y 56, 88, 120 as today; group 1 lamp x 48, key x 60, number x 98; group 2 lamp x 136, key x 148, number x 186 (reviewer 12's numbers) |
| Logo | 3-12 | no box | 34..57 | the existing 162 x 24 sprite at (214, 34), left edge on the display's left edge |
| Display | 3-12 | 214..809 | 70..149 | bezel 596 x 80; the 16 px bezel border is kept, the dark glass beside the characters is narrowed by 14 px a side, the 556 px character field sits at x 234..789 |
| Right block (title to be chosen by the wording reviewers) | 13-15 | 814..989 | 34..149 | SIZE key at x 842, DATA knob at x 902, VIEW key at x 962, centre line y 92, all three captions on one line (y 124..130) |
| PART SETUP | 0-7 | 34..509 | 514..629 | eight knobs at x 62 ... 482, centre line y 572 |
| PAGE | 8-11 | 514..749 | 514..629 | four keys at x 542, 602, 662, 722 |
| SETUP | 12-13 | 754..869 | 514..629 | two keys at x 782, 842 |
| PROGRAM | 14-15 | 874..989 | 514..629 | two keys at x 902, 962 |

Logo (24) + 12 + display (80) = 116, the height of the boxes on either side, so the top block has one top edge (34) and one bottom edge (149).

### 3.5 Synth page (reviewer 08's placement)
| Row | Box y | Centre line | Modules (box x; knob centres) |
|---|---|---|---|
| 1 | 154..269 | 212 | OSC 1 34..269 (62, 122, 182, 242); OSC 2 274..509 (302, 362, 422, 482); ENV 1 514..749 (542, 602, 662, 722); LFO 1 754..929 (782, 842, 902) |
| 2 | 274..389 | 332 | MIXER 34..509 (62 ... 482); ENV 2 514..749; LFO 2 754..929 |
| 3 | 394..509 | 452 | FILTER 34..329 (62 ... 302); VOICE LFO 334..449 (362, 422); OUT 454..509 (482); ENV 3 514..749; LFO 3 754..929 |

- Column 15 (x 934..989) is bare plate on rows 1 to 3.
- Seams: 509 | 514 runs through rows 1, 2, 3 and 4, under the middle screws. 749 | 754 runs through rows 1 to 4 (ENV | LFO above PAGE | SETUP). 929 | 934 runs through rows 1 to 3. Only 269, 329, 449 and 869 stand alone.
- The left eight columns read downward as the sound path (oscillators, mixer, filter); the right seven are the three envelope and LFO pairs, stacked, each pair still side by side as the stored record has them.
- The grid's rules for any other placement the grouping reviewers prefer: no empty cell inside a box; no empty cell between two boxes; identical modules in the same columns; cells a page cannot use are whole columns at the right.

### 3.6 Tables, lists and the other pages
- A table or list is an ordinary box over whole cells, 1, 2 or 3 rows high. Its band is its column-head line (heads in ink 8 in the band).
- Lines are 24 px. Line j (j = 1, 2, ...) has its top at Y + 18 + 24 (j - 1): the first line starts 4 px under the band, the last ends 3 px above the bottom wall. A box 1, 2 or 3 rows high holds exactly 4, 9 or 14 lines.
- Text top at line top + 8. A cursor frame must stay inside its line (line top + 3 .. line top + 20). Column edges inside a table fall on cell edges or on multiples of 4 px from the left wall.
- Table bodies are bare plate with ink 8 values and ink 6 rules, not green glass.
- MOD: one page. Routes table on columns 0-11, rows 1-3 (box 34..749, y 154..509, 14 lines = the 14 slots); reviewer 11's cells shrink by 36 px, all of it from the note cell (232 to 196, the longest note is 143). Columns 12-15 (box 754..989): the hardware's eight pots as two one-row boxes of four knobs (rows 1 and 2) and the four-line modifier table as a one-row box (row 3).
- MULTI: one page. Reviewer 13's voice table on columns 0-10 (656 px for its 624), allocation on columns 11-15 (296 px for its 304: the three mode boxes go from 64 to 60), part table with the keyboard strip on columns 0-15 (956 px for its 944); 4 px per note is unchanged.
- SEQ: a step is a column of the lattice, 16 steps = 16 cells (34..989). A row's name goes in its band, not in a label column, so there is no second column pitch. Whether a row is knobs or bars is for the page reviewers; both fit.
- Sparse pages (OPTIONS, EXTRAS): one table box over the page, key sprites on the lines, the existing descriptions printed beside them. EXTRAS has 12 entries for 14 lines.
- Pop-up lists and the library window are boxes on whole cells and cover whole boxes, never part of one.

### 3.7 Other sizes
- 1.5x: every number above times 1.5 with the existing 1.5x sprites and 8 x 10 letters: cell 90 x 180, margin 48, gutter 6, band 18, line 36, panel 1536 x 996.
- 2x: the 1x picture doubled, as now.
- No 0.75x and no free "fit" ratio.

---

## 4. What still worries me

1. **Not drawn.** Nobody has rendered this exact frame: ink 6 band and outline, 4 px gutter, 60 px pitch. Reviewer 08's sketch has the old white rule still in it and an ink 4 band; reviewer 05's has the tint. One picture of the synth page in ink 6 and one in ink 7 should be made and shown to the user before any code. If ink 6 is too faint on the user's screen, ink 7 walls with the ink 6 band is the fallback, and the 4 px double line then needs judging by eye.
2. **The display surround loses 28 px.** Characters, colours and bezel border are untouched, but it is the one place this design touches something the user said they love. It cannot be avoided at 1024 with margins (1.3 point 3). It needs the user's yes.
3. **The bare column.** x 934..989 for 356 px on the synth page, between VIEW above and SAVE below. 45 knobs in 48 places leaves three spare whatever is done; this puts them in one strip at the edge instead of three holes, but it is still a notch against the top block and the bottom row.
4. **Height.** 664 leaves 64 px of a 728 px screen for the host's title bar and tool row. Reviewer 04's 608 is the only proposal with real room, and it pays for it with the non-uniform lattice. If a host cannot show 664, the lattice has no cheaper row: 116 is fixed by 14 table lines of 24.
5. **Width has no slack.** Exactly 1024. If window borders eat width, the side margins can drop from 32 to 24 (panel 1008, walls at 26, screws still clear because they sit above and below the boxes, not beside them), at the cost of unequal margins.
6. **Tighter than today.** Knob ink 20 px apart instead of 24, 7 px from knob to wall. The 7-character limit must be enforced in code (the present check allows 62 px and vanishes in release builds), and EXTRAS must become a list before its 8-letter plates meet a wall.
7. **Fixed rows and page rows are tiled alike.** Reviewer 07 is right that nothing in the spacing says the top block and bottom row stay put. A 12 px gap above and below the page would say it, for 16 px more height (680). I left it out for the height; it can be added without touching anything else.
8. **Air above the knob.** 26 px under the band against 18 px under the label, because the control sits on the cell's centre. If that looks top-heavy, moving every centre line up 4 px (Y + 56) makes it 22 and 22; one constant.
9. **Everything moves at once.** Row pitch, column pitch, display, hit areas, pop-ups, reference pictures. The tests compare no pictures (reviewer 10), so a text dump of every control's name and rectangle before and after is the only safety net, and another session is editing `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp` now.
10. **Eighteen grey bands** may read as table headers on the wide modules (MIXER, PART SETUP). Twelve pixels is the smallest band that holds the letters; there is nothing lighter to fall back to inside M58 except the outline alone.
