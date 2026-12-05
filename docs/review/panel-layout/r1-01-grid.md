# r1-01: Grid and measurement (hardware panel, synth page, fixed top block, row 3)

Reviewer 01, read-only. Sources:
- Code: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h lines 61-69 (grid functions), D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp lines 216-238 (sizes), 424-442 (title and rule), 444-469 (knob), 544-562 (key), 574-577 (screws), 634-651 (display), 786-856 (top block and row 3), 877-928 (synth page).
- Picture: D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png, decoded pixel by pixel with a small node script (PNG inflate, then bounding boxes of everything that is not the plate colour #0a0b0d). Other pages checked by eye: extras-1x.png, seq-1x.png, mod-1x.png, multi-1x.png in the same folder.

All numbers are pixels at 1x. "Ink" means any pixel that is not the plate colour. Ranges are inclusive.

## 0. What was measured

### Horizontal

| thing | measured |
|---|---|
| Panel | 1088 x 672 |
| Knob centres | 64 + 64c, c = 0..15 (pitch 64) |
| Knob ink (body plus shadow) | centre -20 .. centre +19 = 40 wide (not 48: the 48 px sprite has 4 px of empty plate each side) |
| Knob body only (#272a2e) | centre -18 .. centre +15 = 34 wide, so the body sits 1 px left and 1 px above the centre |
| Gap between two knobs, ink to ink | 24, everywhere, including across every module boundary |
| Rule segments, row 0 (y 192) | 40..279, 296..535, 552..1047 (lengths 240, 240, 496) |
| Rule segments, row 1 (y 320) | 40..343, 360..471, 488..727, 744..919 (304, 112, 240, 176) |
| Rule segments, row 2 (y 448) | 40..279, 296..471, 488..727, 744..919, 936..1047 (240, 176, 240, 176, 112) |
| Rule segments, row 3 (y 576) | 40..535, 552..791, 808..919, 936..1047 (496, 240, 112, 112) |
| Rule segments, top block (y 48) | 40..215, 872..1047 (176, 176) |
| Break between two rule segments | 16, everywhere |
| Rule overhang past the first and last knob's ink | 4 each side |
| Title left edge | on the rule's left end (centre -24), 4 px left of the knob ink |
| Label widths | 17 (SUB, PAN) to 41 (BALANCE, SUB LVL, SUSTAIN, RELEASE, VOICING) |
| Gap between neighbouring labels | 23 to 41 (see finding 3) |
| Left / right margin | rules and titles 40 / 40; knob ink 44 / 44 |
| Empty columns over rows 0-3 | x 24..39 and x 1048..1063 only (16 px each, between the screws and the content). No other column is empty top to bottom. |
| Display bezel | x 232..855 (624), glass 248..839 (592), lit dots start at 266 |
| PART keys | LED 40..47, cap 56..87, number plate 96..104; second pair LED 136..143, cap 152..183, plate 192..200 |
| Row 3 key caps | 32 wide, 32 apart; knob to first key 28 |

### Vertical (same in rows 0, 1, 2 and 3; y relative to the knob centre line 224 / 352 / 480 / 608)

| band | y relative | height |
|---|---|---|
| title text | -42 .. -36 | 7 |
| empty | -35 .. -33 | 3 |
| rule | -32 | 1 |
| empty | -31 .. -21 | 11 |
| knob ink | -20 .. +21 | 42 |
| empty | +22 .. +31 | 10 |
| label text (key plates are +30 .. +40) | +32 .. +38 | 7 |
| empty, to the next row's title | +39 .. +85 | 47 |

Top block: logo y 20..43, PART title 38..44, rule 48, display bezel 56..135, PART keys 56..137, SIZE and VIEW plates 118..128, DATA label 128..134. Empty band between the top block and row 0's title: y 138..181 = 44. Last ink of row 3: key plates end at y 648; panel ends at 671: bottom margin 23. Screws: 16 x 16 at 8 px from the edges; the two middle screws at x 536..551.

## 1. Findings, ranked

### F1 (high). The break between two modules is smaller than the gap between two knobs
Rule break 16 px (e.g. row 0: rule ends 279, next starts 296). Knob ink to knob ink 24 px (e.g. 84..107), body to body 30 px. The brief and round r03 both say "16 = 16"; that compares the rule break with the invisible 48 px sprite box. On screen the only thing that separates OSC 1 from OSC 2 is a 16 px hole in a 1 px line, while the knobs underneath carry straight on at an unbroken 64 px pitch. The module boundary is therefore marked with less space (16) than the non-boundary (24). At 0.75x it is 12 against 18. Source: synth-1x.png rows y 192, 204..245; HardwarePanelView.cpp line 441 (rule ends at centre +/- 24) and line 454 (knob drawn in a 48 px box).

### F2 (high). The lattice has no spare width, so no real module gutter can exist on this page
16 cells x 64 = 1024 of 1088; the other 64 is the two 32 px side margins. Row 0 (4 + 4 + 8) and row 3 (8 knobs + 8 keys) use all 16 cells; the page uses 45 of its 48 cells. The pitch cannot shrink either: an 8-letter key plate (HARDWARE, OWN OUTS, OUT GAIN, 4P MODES on the EXTRAS page) is 51 px wide, which leaves 13 px between plates at 64 and would leave 5 at 56. So separation by space is impossible here by arithmetic, not by taste. Meanwhile the vertical direction has slack to burn: 44 + 3 x 47 = 185 px of completely empty horizontal bands. The page has its spare room in the direction that does not need it. (A fourth knob row to buy empty cells does not fit: five rows of at least 104 px below a top block ending at y 137 need 657 px plus a margin.)

### F3 (high). Label spacing gives no hint of the modules either
Gaps between neighbouring labels, measured: inside OSC 1: 35, 35, 38; across OSC 1 / OSC 2: 38. Inside ENV 2: 32, 29, 23; across ENV 2 / LFO 2: 29; inside LFO 2: 38, 41. Inside-module gaps run 23..41 and across-module gaps 29..38: the two ranges overlap completely, and on row 2 the widest gap on the row (41, RATE to SYNC) is inside a module. Reading the label line alone, "RELEASE SHAPE" is closer together than "RATE SYNC". Source: synth-1x.png label band y 256..262, 384..390, 512..518.

### F4 (high). Two different module gutters on one instrument: 16 px and 80 px
On MULTI, SEQ, EXTRAS and OPTIONS, modules are separated by a whole empty cell: rule to rule 80 px (multi-1x.png: VOICE TO PART ends at 407, MIDI CHANNEL starts at 488). On the synth page and row 3 the same relation is 16 px. One relation, two values, a factor of five apart, and the synth page (the one the user looks at most) has the weak one. Round r03 listed both as "holding" in the same paragraph.

### F5 (high). Five stacked bands, four different ways of dividing the width; the centre line is broken in the middle
Module seams by band (cell boundary numbers; x of the seam centre):
- top block: 3, 13 (x 224, 864), a 3-10-3 split
- row 0: 4, 8 (x 288, 544), a 4-4-8 split
- row 1: 5, 7, 11, 14 (x 352, 480, 736, 928)
- row 2: 4, 7, 11, 14 (x 288, 480, 736, 928)
- row 3: 8, 12, 14 (x 544, 800, 928)

Nine different seam positions in five bands; no seam runs through more than two neighbouring bands. The panel centre (x 544, where both middle screws sit, x 536..551) is a seam in rows 0 and 3 and the axis of the top block, but rows 1 and 2 split one cell to the left of it, at x 480. Left edges of the right-hand halves: 552, 488, 488, 552. This zigzag is, I think, most of what the user calls "weird and incoherent": every row is tidy on its own and no row agrees with the one above it.

### F6 (medium). The vertical lattice has a 32 px top margin and no bottom margin
Row centres 96, 224, 352, 480, 608 at pitch 128: the five 128 px row cells run from y 32 to y 672, the panel's bottom edge. Content survives only because it is top-heavy inside its cell (-42 .. +40 about the centre). Result: top margin 20 (logo) or 38 (PART title), bottom margin 23, side margins 40. Four margins, three values. The bottom middle screw (y 648..663) starts on the same pixel row where the key plates end (648), 6 px right of the SPREAD label and 8 px left of the SYNTH plate: it reads as a seventeenth object on the label line. This is r03's finding R03-1 from the last round; the code still has `rowY = (14 + 8r) * U` (HardwarePanelView.h line 67), so it was not applied.

### F7 (medium). Rules that are longer than what they head
- OUT: rule 936..1047 (112) over one knob whose ink is 940..979; 68 px of rule over nothing (HardwarePanelView.cpp line 926, span 2). Reported last round as R03-5, still there.
- Row 1, cells 14-15: no rule, no knob: x 920..1047, y 310..390 is blank, and with the row spacing around it the hole is 128 x 175 px, the largest blank block on the page that row spacing does not explain. Directly below it the OUT rule starts at 936, so the right edge of the page reads 1047, 919, 1047, 1047.
- PART: rule 40..215, keys end at 200 (15 px short on the right, flush on the left). Reported as R03-4, still there.
- Right block: rule 872..1047, logo 872..1033, controls 880..1039.

### F8 (medium). The top block is on a different horizontal grid from everything below it
PART key caps are centred on x 71.5 and 167.5 (pair pitch 96 = one and a half cells); the knob columns are 64, 128, 192. The display's left edge (232) is the sprite-box edge of column 3 and lines up with nothing visible below it (nearest seams 280..295 and 344..359). Ink to ink, the display has 31 px of plate on its left (PART plate ends 200) and 24 on its right (SIZE cap starts 880), so it looks off-centre although its bezel is exactly centred. SIZE and VIEW plates sit at y 118..128, the DATA label at 128..134: three legends of one group on two lines 8 px apart (R03-3, still there: HardwarePanelView.cpp line 820).

### F9 (low). Three left edges per module
Title and rule start at centre -24, knob ink at centre -20, the first label anywhere from centre -20 (7 letters) to centre -8 (3 letters). Nothing in a module shares a left edge with anything else; the title looks hung on the rule rather than on the knobs.

### F10 (low). The panel is one cell wider than the user's screen
1088 against 1024 usable: exactly 64 px, the two side margins. At 1x the user never sees the whole panel (their own screenshot is cropped), so the size that matters is 0.75x: cell 48, knob ink 30, rule break 12, 4 x 5 letters. Every finding above gets worse there, because a 12 px hole in a 1 px line is all that marks a module.

### Why the earlier rounds left this standing
Rounds r03, r06 and r17 checked that the panel obeys its declared lattice, and it does: every centre is on 64 x 128. They never asked whether the lattice says anything about modules. It does not: it declares knob cells and nothing larger. "Section gutters: 16 px between every pair of adjacent sections" was filed under "checked and holding" because it was consistent, not because it was enough. The fixes were local (R17-2 split ENV n / LFO n into two rules, which added more 16 px breaks and more seam positions to rows 1 and 2 without adding any separation), and the measurements used the 48 px sprite box instead of what is visible. So the panel became more regular at the level of the knob and stayed shapeless at the level of the module.

## 2. Proposal: keep the knob lattice, declare a module lattice on top of it, outline every module

Because F2 shows that separation by space is not available, the only grouping device that costs no width is enclosure. So I support the user's suggestion: every module gets its own closed outline. The outline must come from one rule, on the lattice, with one gutter.

### 2.1 The grid

| quantity | 1x | 0.75x | 1.5x |
|---|---|---|---|
| Unit U | 16 | 12 | 24 |
| Quarter unit (smallest step any edge may use) | 4 | 3 | 6 |
| Knob cell | 64 x 128 (4U x 8U, proportion 1 : 2) | 48 x 96 | 96 x 192 |
| Columns | 16 cells, cell c spans x 32 + 64c .. 96 + 64c; centre 64 + 64c (unchanged) | | |
| Rows | knob centre line y = 216 + 128r, r = 0..3 (today 224 + 128r: everything moves up 8) | 162 + 96r | 324 + 192r |
| Top block centre line | y = 88 (today 96) | 66 | 132 |
| Module box | the module's cells, inset 4 px left and right: x0 = 36 + 64 x first cell, width = 64 x cells - 8; top edge = centre line - 56, height 104 | inset 3, height 78 | inset 6, height 156 |
| Gutter between two boxes on a row (between knobs it stays 24 ink to ink) | 8 px of plate between two 1 px outlines | 6 | 12 |
| Gutter between two rows of boxes | 24 | 18 | 36 |
| Top and bottom margin (panel edge to box) | 24 and 24 | 18 | 36 |
| Side margin (panel edge to box) | 36 and 36 | 27 | 54 |
| Major seams (every band should break here if it breaks at all) | cell boundaries 4, 8, 12: x 288, 544, 800 | 216, 408, 600 | 432, 816, 1200 |

One vertical number, 24, now does four jobs: knob gap, row gutter, top margin, bottom margin. Check: 24 + 112 + 24 + 4 x 104 + 3 x 24 + 24 = 672.

In code terms: `rowY(r) = (27 + 16 r) * U / 2`, `lcdCY() = 11 * U / 2` (whole numbers at U = 12, 16, 24, 32), and one function `box (firstCell, cells, row)` that replaces `section()`.

### 2.2 Inside a box (y relative to the knob centre line, x relative to a knob centre)

| part | position | clearance |
|---|---|---|
| outline, 1 px, palette grey #474a50 (already in the sprite palette; legends stay #f6f6f2 so 16 outlines do not out-shout 45 labels) | x: first centre -28 and last centre +27; y: -56 and +47 | |
| title, legend colour, no rule under it (the box's top edge is the rule) | left edge at first centre -20 (the knob ink's left edge, curing F9); text y -48 .. -42 | 7 px to the top and left outline |
| knob ink | -20 .. +19 wide, -20 .. +21 high (unchanged) | 7 px to a side outline; 21 px under the title |
| label text / key plate | +32 .. +38 / +30 .. +40 (unchanged) | 8 / 6 px to the bottom outline |
| key LED and cap | unchanged relative to the centre line | |

A one-cell box (OUT, EXTRAS) has 40 px for its title: six letters at most.

### 2.3 Synth page placement (cells) and box rectangles at 1x (x inclusive; y is the same for a whole row)

Only the right-hand halves of rows 1 and 2 move, one cell to the right, so that they start on the centre line like MIXER and PAGE; OUT becomes a one-cell box at the far end. No knob changes module or order.

| row (box y) | module | cells | box x | width |
|---|---|---|---|---|
| 0 (160..263) | OSC 1 | 0-3 | 36..283 | 248 |
| | OSC 2 | 4-7 | 292..539 | 248 |
| | MIXER | 8-15 | 548..1051 | 504 |
| 1 (288..391) | FILTER | 0-4 | 36..347 | 312 |
| | VOICE LFO | 5-6 | 356..475 | 120 |
| | (empty cell 7) | | | |
| | ENV 1 | 8-11 | 548..795 | 248 |
| | LFO 1 | 12-14 | 804..987 | 184 |
| | (empty cell 15) | | | |
| 2 (416..519) | ENV 2 | 0-3 | 36..283 | 248 |
| | LFO 2 | 4-6 | 292..475 | 184 |
| | (empty cell 7) | | | |
| | ENV 3 | 8-11 | 548..795 | 248 |
| | LFO 3 | 12-14 | 804..987 | 184 |
| | OUT (GAIN) | 15 | 996..1051 | 56 |
| 3 (544..647) | PART SETUP | 0-7 | 36..539 | 504 |
| | PAGE | 8-11 | 548..795 | 248 |
| | SETUP | 12-13 | 804..923 | 120 |
| | PROGRAM | 14-15 | 932..1051 | 120 |

Knob centres: x = 64 + 64 x cell, y = 216, 344, 472, 600.

What this does to the seams: the right-hand halves now start at x 548 in all four rows (today 552, 488, 488, 552); the seam at 800 is shared by rows 1, 2 and 3; the seam at 288 by rows 0 and 2. FILTER's ENV 2 and LFO 2 knobs stay above the ENV 2 and LFO 2 modules; ENV 1 stays above ENV 3. The three cells the page cannot fill become one clean empty column (cell 7, rows 1 and 2, on the left of the centre line) and one empty cell (15, row 1) instead of a 128 px hole plus a rule over nothing.

### 2.4 Top block (box y 24..135, height 112 = centre line - 64 to + 47)

| part | rectangle or position at 1x |
|---|---|
| PART box | x 36..219. Title text y 32..38 at x 44. Key rows on y 56, 88, 120. The two LED-cap-plate groups (65 px wide each) start at x 44 and x 147, so both sides clear the outline by 7 px (today 40 and 136, 15 px short on the right and too close to an outline on the left). |
| Display | bezel x 228..859 (632 wide, 4 px wider each side than today so its gutters to the two boxes are the same 8 px), y 48..127 (unchanged 80 high, still level with the PART key rows). Glass and dots stay centred on x 544. |
| Right box | x 868..1051. Logo in the title position: x 876, y 32..55. SIZE, DATA, VIEW stay on cells 13, 14, 15 (x 896, 960, 1024). DATA knob centre y 88. SIZE and VIEW key tops at y 88 so their plates (text y 120..126) share the DATA label's line (cures F8's two lines). |
| Middle screws | remove both (x 536..551). The bottom one would sit touching the gutter between PART SETUP and PAGE (outlines at x 539 and 548, box bottom y 647, screw top y 648). The four corner screws stay. |

Row 3 keeps its content and order; it only gains the four boxes in the table above.

### 2.5 Other pages
Nothing moves sideways on any page, because the knob lattice is untouched; every page moves up 8 px with the row lines; every `section()` becomes a box.
- MOD 1/2: SOURCE, DESTINATION, AMOUNT are three boxes of cells 0-13 (x 36..923) stacked, LIST and HALF are boxes of cells 14-15 (x 932..1051).
- SEQ: LENGTH cells 0-2, ARPEGGIATOR 4-8, SEQUENCE 1 and 2 full width (x 36..1051). The step LEDs at centre +16..+23 clear the outline (centre +27) by 3 px.
- MULTI, EXTRAS, OPTIONS, LIBRARY: boxes around the existing sections. Their empty separating cells may stay (box to box 72 px) because they have cells to spare; the difference from the synth page (8 px) no longer matters, because the outline, not the distance, marks the module (cures F4 without moving anything).
- Pop-up lists and the dialog are drawn over the page and keep their own frames; they should take their edges from the same box function.

### 2.6 At 0.75x (816 x 504)
Cell 48 x 96, box inset 3, 6 px of plate between outlines, row gutter and top/bottom margin 18, side margin 27, box height 78. Knob ink about 30 wide: 5 px to an outline. Title (4 x 5 letters) 5 px under the top edge. A 7-letter label is 34 px: 4 px to the outline at a box end. The 1 px outline stays 1 px, which is why the module survives at this size where today's 12 px hole in a rule does not.

### 2.7 Fitting the user's 1024 px screen (scope added to the brief after this round started)
The panel is 64 px too wide, and 64 px is exactly the two 32 px side margins. The arithmetic leaves one honest way to fit 1024 at 1x: delete the side margins and nothing else.
- Panel 1024 x 672. Cell c spans x 64c .. 64c + 63, knob centre 32 + 64c. Every x coordinate in sections 2.1 to 2.5 becomes x - 32; every y stays. Boxes run from x 4 to x 1019; major seams at x 256, 512, 768.
- Side margin (window edge to outline) 4 px, against 24 px top and bottom. That is the cost: the window frame has to serve as the side margin. Corner screws move into the 24 px top and bottom margins (x 4..19 and 1004..1019, y 4..19 and 652..667).
- Why not a narrower pitch instead. Pitch 60 with 32 px margins also gives 1024, but ten cells are then 600 px and the display bezel is 624; the logo is 162 px and its box would be 152; an 8-letter key plate (51 px) would touch both outlines of its cell. Pitch 62 is not a whole number of pixels at 0.75x. Fifteen columns do not hold row 0 (4 + 4 + 8 knobs) or row 3 (8 knobs + 8 keys). Each of these breaks the art the user said to keep; removing the margins breaks nothing but the margins.
- At 0.75x this version is 768 x 504: cell 48, outline 3 px from the window edge.

### 2.8 Tables on this grid (MOD and MULTI, also added to the brief)
Whether those pages become tables is for the reviewers on that angle. What the grid gives them: the page area (rows 0 to 2 as one box) is y 160..519 = 360 px high, which is exactly 15 lines of 24 px, the same 24 as the row gutter and the margins. One line of column heads plus 14 modulation slots fills it with nothing left over. Column edges go on cell boundaries (multiples of 64 from the box's left edge), so a table's columns line up with the PART SETUP knobs and PAGE keys below it. At 0.75x the lines are 18 px for 5 px letters.

## 3. What would break this proposal

1. It relies on enclosure alone. Knobs on either side of a wall are still 24 px apart, the same as inside a box. If the outline is too faint on the dark plate (or at 0.75x), the page falls back to today's reading; if it is as bright as the legends, sixteen boxes plus forty-five labels turn "dreary" into "cage". The outline's brightness has to be tested in a picture before anything is built.
2. Long key plates at a box end. An 8-letter plate is 51 px: 2 px and 1 px from the outlines at 1x, and 1 px over them at 0.75x (43 px plate, outline at centre -21). Today this hits exactly one key, HARDWARE, the first key of SET ALL on the EXTRAS page. The size check at HardwarePanelView.cpp line 553 allows plates up to 62 px, which would cross the outline at any size. Needs a rule: no plate longer than 7 letters in the first or last cell of a box.
3. The empty cells. Cell 7 on rows 1 and 2 and cell 15 on row 1 leave 72 px between boxes among 8 px gutters. If that reads as "a module is missing", the fallback is to leave the right-hand halves where they are today (cells 7-13) with OUT in cell 14 or 15, which keeps the outlines but gives up the shared centre line (F5 stays half-cured).
4. Moving every row up 8 px touches every page and every overlay. Anything derived from `rowY` and `lcdCY` follows by itself; any y written as a plain number does not. The display line pitch and the pop-up list frames (r03's R03-6, R03-7) need re-checking afterwards.
5. The display grows from 624 to 632 px wide (39.5 U). If the bezel sprite or the dot field assumes 39 U, keep 624 and accept 12 px beside the display against 8 px elsewhere.
6. PART is rebuilt inside its box (groups at x 44 and 147). The 5 px between the lowest key's shadow (y 129) and the box bottom (135) is tighter than the 7 px used elsewhere.
7. The title sits 21 px above the knobs with no rule in between. If other reviewers want a header band or a rule kept under the title, the box height (104) still holds it (title band -56 .. -40), but that is their argument, not a grid one.
8. The 1024 px version (2.7) has 4 px at the sides and 24 px at top and bottom. If the host window draws no frame of its own, the outlines sit almost on the screen edge and the "one margin" rule is broken on purpose. The alternative is to keep 1088 and rely on the 0.75x and fit-to-screen sizes.
9. I did not measure the 1.5x and 2x pictures; the numbers there are the 1x numbers scaled, on the assumption (confirmed by r03 last round) that every size is drawn from the same functions.
