# Round 2, reviewer 07: vertical rhythm, cross-examination

Read: `D:\000 software projects\eureka-vst\docs\review\panel-layout\BRIEF.md`, `BRIEF-R2.md`, all thirteen round-1 files, and the sketches `B-grey-lift.png`, `r08-mock-synth-A.png`, `mock-28-ink4.png` in `D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\`. Nothing under `D:\000 software projects\eureka-vst\plugin\` was changed.

Note on line numbers: another session is editing `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp`, so the brief's 134/258 have moved. The size is still a whole number of halves clamped 2 to 4 (now line 177), and the window size is still `kWidth * halves / 2` (now line 256).

## 0. What I withdraw from my own round 1

- 1088 px wide. It fails the 1024 limit. Withdrawn.
- 16 px text lines. Too small to click, and a second measure beside the knob rows. Withdrawn in favour of 24.
- 8 px gutter with 10 to 13 px of air inside the box. The gap between boxes was smaller than the gap inside them, the fault I was accusing others of.
- What I keep: one box height for every row, the knob-to-label distance exactly as today (label 32 below the centre line), and a stack whose every pixel is accounted for.

## 1. Attack on the round-1 agreement

1. **Frames were agreed, the stripes were not fixed.** The brief names "rows float 47 px apart" as a cause. Six proposals then keep that gap and draw lines round it: r1-02 and r1-03 have 80 px boxes with 48 px of empty plate between them; r1-05 has 8 across and 32 down; r1-09 has 0 across and 32 down; r1-10 has 16 across and 38 down; r1-01 has 8 across and 24 down. In every one the gap between rows is 3 times or more the gap between neighbours in a row, so the eye still groups by row, not by module. A frame does not cure that; an equal gutter does.
2. **Nobody but r1-04 and r1-12 budgeted the height.** The screen is 728 usable. 672 leaves 56 px for the host's title bar and tool strip. Any proposal that adds height is out, and the stack has to be designed inside 672, not assumed.
3. **"Tables at 24 or 30" is not an open taste question.** The MOD page has 14 slots. A three-row area of about 356 px holds 14 lines of 24 plus a head line. At 30 it holds 11, which is why r1-12 has to cut the slots into two tables of seven. 24 wins on arithmetic.
4. **The fill rule has no vertical half.** r1-11's table ends at y 536 and r1-13's bodies end 30 px above the next title, where the knob pages leave 47. A table must end on a row boundary, not where its content runs out, or each page gets its own bottom edge.
5. **"1024 or less" was agreed and then not drawn.** Nine of thirteen files are drawn at 1088 (01, 02, 03, 05, 06, 07, 09, 10, 11). Their 1024 versions are one paragraph each and all end with the corner screws on top of the content.
6. **A 1 px outline with a small gutter makes pairs of lines.** r1-10's point stands: two lines 4 or 8 px apart at every joint. It is the price of separate boxes and has to be seen in a mock before it is built (see worries).

## 2. The strongest flaw in each proposal

| File | Strongest flaw, in pixels | Keeps the art (M58) | Fits 1024 at 1x |
|---|---|---|---|
| r1-01-grid | Two gutters, 8 across and 24 down; label 8 px above the bottom line while the title sits 21 above the knob. Its 1024 version leaves 4 px side margins and the boxes run 4..1019 through the corner screws. | Widens the display to 632 and removes the two middle screws: both touch the art. | No |
| r1-02-outlining | Boxes 80 px tall with 48 px channels (32..128, 176..256, ...): the stripes survive, now ruled. Shared walls leave 7 px one side of a knob and 8 the other. Bottom line 7 px above the screws. Top band needs 996 of 960 available at 1024. | Yes. Its test that ink 6 is too dim (2.2 to 1) and white too loud is the best evidence in the round. | No |
| r1-03-grouping | Vertical untouched: 80 px box, 48 px gap, title floating outside the frame it names. Outline in white, the same weight as the lettering. Row-3 box bottom at 655 is 1 px from the screw. | Drops the middle screws. | Not checked by its author |
| r1-04-width | One 16 px gap everywhere, so the fixed top block and the page that the PAGE keys swap are not told apart. Keeps the white title rule and adds an outline (two frames). 8-letter key plates 5 px apart. | No: a third sprite set (36 px knob, 6 px light), a 4x5 font, and the display surround cut from 16 to 8. | Yes (1008 x 608) |
| r1-05-hierarchy | 8 across, 32 down (1 to 4). The top block and row 3 stay on the old title-and-rule system, so the panel has two framing systems. The body tint is ink 4 at 1.19 to 1, which a poor screen will not show. Splits envelope n from LFO n. | Yes (no new ink). | No ("plates would run 4..1020") |
| r1-06-type | Each row is one strip 32..1056 by 112: the stripe made official. 25 px above the knob, 10 and 16 below. | No: focus in LCD lime, white tabs moved from keys to titles, and a drawn small size with a 36 px knob and 24 x 12 key. Its proof that shrinking destroys the 5x7 font is sound and I rely on it. | No (only its small size) |
| r1-08-pages | The same 4 px gutter between the fixed zones and the page; three different margins (44 top, 32 bottom, 34 sides); walls in ink 6, too dim by r1-02's test. Column 15 bare, 56 x 356. | Mostly: trims the display's dark surround from 624 to 596. Its drawn 0.75x (36 px sprites, 4x5 lettering) is rejected. | Yes |
| r1-09-precedent | 0 across, 32 down: strips again, and shared walls everywhere read as a spreadsheet. A 128 x 96 notch at 928..1055 on row 1. | Removes the two middle screws. | No (needs zero side margin) |
| r1-10-redteam | Its own remedy has no outline at all, which is the one thing the user asked for by name, and the whole frame rests on the 1.19 to 1 tint. 16 across, 38 down. Centre channel 16 px on two rows and 80 on the other two. Pads touch the bottom middle screw (656 against 648). | Yes. | No |
| r1-11-mod-matrix | Table ends at 536, 30 px above row 3 where knob pages leave 47. The sunk list-window is a second frame style beside module outlines. Drawn for 1088 (table 40..792). | Yes, apart from asking for a "real 4x5 font" at 0.75x. | Only in its 15-column form |
| r1-12-sparse-pages | 30 px rows: 11 fit, MOD is split 7 + 7, and its own library page uses 16 px lines, so it has two line heights. 664 high with no slack. | No: every table drawn as LCD glass in lime, the logo moved, the display narrowed and lowered. | Yes |
| r1-13-multi-seq | A second vertical pitch (modules every 192 px) beside the knob rows; 15 columns where row 3 has 16 controls; 30 px under each body against 47 on knob pages. | Yes, apart from drawn 4x5 letters at 0.75x. | Yes |

## 3. Decisions

**Grid.** 1024 x 672. Cell 60 wide, row band 120 tall, 16 columns. Cell edges at x = 32 + 60k (k = 0..16), knob centres at x = 62 + 60c. Reason: the fixed top block is 176 + 624 + 176 px of content, which at a 64 px pitch needs 1008 px before any margin (r1-10), so 64 cannot fit with screws and margins; 60 can. 120 because 120 = 5 x 24, so knob rows and table lines share one measure. 56 px (r1-04) is rejected because it needs redrawn sprites to stay readable; 15 columns of 64 (also 960 px) is rejected because row 3 has 16 controls.

**Gutter.** 4 px between modules, the same across and down, centred on the cell edge; the wall is the first pixel outside it. Reason: at 60 px a one-cell box has 54 px inside and an 8-letter key plate is 51, so there is no room for more. One number in both directions is what removes the stripes.

**Between zones.** 8 px (twice the gutter) between the top block and the page, and between the page and row 3. Reason: the page is the part that changes; it must read as one block. 8 is all that 672 allows once the page holds 14 table lines. I wanted 24 in round 1 and cannot have it.

**Margins.** 34 px on all four sides, screws centred in them. One margin, not r1-08's three.

**Frame.** A 1 px outline in ink 7 (the grey already used for greyed labels) round every module. Not ink 6 (too dim, r1-02), not white (competes with lettering). No body tint. No shared walls.

**Title.** Inside the box, in a band along the top: 15 rows filled ink 4, closed by a rule in ink 7, title in white 6 px in from the left wall. The fill is a bonus; the rule does the work where ink 4 does not show. No white tabs, no notches in the outline, no title above the box.

**Table line.** 24 px, text on rows 8 to 14 of the line. A box one, two or three rows tall holds exactly 4, 9 or 14 lines under its band. Tables are printed straight on the plate inside an ordinary module outline: values white, row numbers and column heads ink 7 (heads sit in the band), selected row filled ink 5, selected cell on the white plate with black text that a focused knob label already uses. No lime, no glass outside the display. The sunk list-window stays for pop-up lists only.

**0.75x.** Not offered. Drawn natively it needs a 36 px knob, smaller key and light, and a 4x5 font: new and redrawn sprites, which M58 rules out. Resampled, the 5x7 letters become 3.75 x 5.25 px and lose strokes or turn grey (r1-06's sketches), and the result contains greys outside the 16 inks (r1-10). The size is stored as whole halves, 2 to 4, in six places. The need for 0.75x goes away because 1x itself is now 1024 x 672. Sizes stay 1x, 1.5x, 2x. At 1.5x every number below scales cleanly: cell 90 x 180, gutter 6, band line 36, margin 51.

## 4. The one design I would accept

**Vertical stack (all rows accounted for):** 34 margin, 116 top block, 8, 116, 4, 116, 4, 116, 8, 116 row 3, 34 margin = 672.

| Zone | Box rows (y) | Centre line |
|---|---|---|
| Top margin: logo, screws | 0..33 | |
| Top block | 34..149 | 92 |
| Page row 1 | 158..273 | 216 |
| Page row 2 | 278..393 | 336 |
| Page row 3 | 398..513 | 456 |
| Bottom row (PAGE keys and so on) | 522..637 | 580 |
| Bottom margin: screws | 638..671 | |

**Across:** a module on cells a to b runs from x = 34 + 60a to x = 89 + 60b (width 60n - 4). A knob sprite has 3 px to each wall, its visible disc 7.

**Inside every box (top y0, 116 tall):** wall y0; band y0+1..y0+15 with the title on rows y0+5..y0+11; band rule y0+16; centre line y0+58, so the knob's visible disc is y0+38..y0+79; label y0+90..y0+96 as today (32 below the centre line); bottom wall y0+115. Clear space: 21 above the disc, 10 between disc and label, 18 below the label. Keys and lights keep today's offsets from the centre line. The knob's click area (y0+34..y0+99) stays inside its own box.

**Tall boxes:** two rows 236 high, three rows 356 high. In a three-row table at 158..513 the lines start at y = 175 + 24k for k = 0..13; lines 0, 5 and 10 start exactly where the lines of a one-row table beside it start (175, 295, 415).

**Fixed zones:** top block: PART 34..209, display 214..809, right-hand box 814..989. The display's dark surround is its own frame and gets no outline: 596 x 80 at y 52..131, the 556 px of characters untouched at 234..789, the surround cut from 34 to 20 px a side. Logo unchanged in size, in the top margin over the right-hand box at x 821..982, y 5..28, where it sits today relative to that group. All six screws kept: corners at (9,9), (999,9), (9,647), (999,647), middle ones at x 504..519. Bottom row: PART SETUP 34..509, PAGE 514..749, SETUP 754..869, PROGRAM 874..989.

**Synth page (r1-08's arrangement):** row 1: OSC 1 34..269, OSC 2 274..509, ENV 1 514..749, LFO 1 754..929. Row 2: MIXER 34..509, ENV 2, LFO 2. Row 3: FILTER 34..329, VOICE LFO 334..449, OUT 454..509, ENV 3, LFO 3. Like stacks on like, and the edges at 509/514 and 749/754 run unbroken from page row 1 down through the bottom row. Column 15 is spare.

**MOD:** SLOTS, one three-row table on cells 0 to 11 (34..749), 14 lines; on cells 12 to 15 (754..989) three one-row boxes: MODULATION (four knobs), MODIFIER (four knobs), MODIFIERS table (4 lines). **MULTI, SEQ, OPTIONS, EXTRAS, LIBRARY:** one full-width three-row table each (34..989 by 158..513), 14 lines, with printed explanation in ink 7 on sparse pages; MULTI's keyboard strip takes one of the 14 lines. Pop-up lists cover exactly 158..513.

## 5. What still worries me

1. **The zone gap is only 8 against a gutter of 4.** It may not be enough to make the page read as one block. A third more would need a taller window than 672.
2. **Column 15 on the synth page is bare, 56 x 356.** The alternative is to leave column 8 empty as a channel between sound and modulation; then the right edge is flush at 989 but the 514 and 754 edges no longer line up with the bottom row. A mock must decide.
3. **Pairs of ink 7 lines 4 px apart** at every joint. Needs a drawn comparison against shared walls before any code.
4. **The 60 px cell is tight:** discs 20 px apart (24 today), 8-letter key plates 1 to 2 px from the walls of a one-cell box, 9-letter plates do not fit and must be shortened. The white focused plate next to a wall has never been looked at.
5. **The display surround trim (624 to 596)** is the one change that touches the display. The user said to keep it; this needs a yes. If refused, the top block alone takes 20 px side margins and its walls sit 14 px outside the page's.
6. **The logo is 5 px from the top edge** (20 today).
7. **The display has no outline** and is 18 px shorter at top and bottom than the boxes beside it.
8. **Height against the host's own frame:** 672 of 728 leaves 56 px.
9. From r1-10, unanswered by anyone: what the arrow keys mean inside a table (they change values today), the cost of repainting the whole panel for tables, tests that compare no pictures, and section renames changing what the VIEW key shows.
