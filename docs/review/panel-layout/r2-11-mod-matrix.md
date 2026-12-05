# r2-11 - cross-examination, and the MOD table on the shared grid

Reviewer 11, round 2. Read-only on D:\000 software projects\eureka-vst\plugin\. Nothing built, nothing drawn: every number below is arithmetic.
Read: BRIEF.md, BRIEF-R2.md, all thirteen round-1 files, four sketches in D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\ (r08-mock-mod.png, B-grey-lift.png, B-grey-lift-075.png, mock-28-ink4.png), and the present D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp and HardwarePanelView.h.

Notation: 1x panel pixels. A wall "at x 752" is a 1 px line in pixel column 752. E(k) = 32 + 60k is a cell line; a control centre is 62 + 60c.

## 0. One fact that changes the brief

BRIEF-R2 asks how 0.75x can be produced "given the integer-halves size limit at HardwarePanelView.cpp:134/258". That limit is no longer in the working copy. Another session has edited the file (uncommitted) since the brief was written:

- D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h 52-56: sizes are stored in quarters, `kSizes = { 3, 4, 6, 8 }`, and the comment reads "0.75x is the 1.5x drawing averaged down 2:1".
- D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp 293 (`g.big = quarters == 6 || quarters == 3`), 1369-1372 (`halveInto`), 1421 (pointer position doubled at 0.75x), 1251 (the SIZE keys), and PluginProcessor.cpp 59-66 (`hardwareZoomQuarters` stored).

So 0.75x already exists: the natively drawn 1.5x picture (8x10 letters, 2 px lines, the 1.5x sprites) is averaged in 2 x 2 blocks. No new sprite, no new font. Every round-1 argument that 0.75x "needs a third sprite set and a 4x5 font" (r1-04, r1-06, r1-08, r1-10, r1-13) or "cannot be stored" (r1-10 F3, my own r1) is out of date. Kept panel width is still 1088 (HardwarePanelView.h 45), so 0.75x today is 816 x 504.

What this method needs from a layout: a 2 px line in the 1.5x picture comes out as a clean 1 px line in its own ink only if it starts on an even pixel there, which means **on a multiple of 4 at 1x**. Anything else comes out 2 px wide at half strength.

## 1. The other proposals: strongest flaw, M58, 1024 px

| file | strongest flaw, in pixels | M58 | fits 1024 at 1x |
|---|---|---|---|
| r1-01 grid | Two ink 6 lines (2.2:1 on the plate) 8 px apart between every pair of modules: a faint double rule. Its 1024 form deletes the side margins: boxes x 4..1019, and the 16 px corner screws at x 8..23 then sit inside the first box. | pass | no as drawn; yes only by spending the margin |
| r1-02 outlining | Best frame, wrong panel. Title notched into the top line: in a one-column box (62 px inside) an 8-letter title with its 4 px erasures takes 55 px and leaves 3 px of top line each side, so the box has no top; longer titles "have no legal form" (its own words). Its MOD box y 176..512 is 336 px = 14 lines of 24 with no line left for column headings. Its own sum for a 1024 top band is 996 px against 960. | pass, except the "roughly 4 x 5 font" | no (1088) |
| r1-03 grouping | White (ink 8) outline at knob centre - 24..+23: the knob sprite touches it (0 px) and a focused label's white plate (centre +/- 22) lies 1 px from a white wall and fuses with it. Column 8 is kept empty on purpose: an 80 px hole on every page. The 1024 form has 15 columns; row 0 of the synth page needs 16 (4 + 4 + 8) and row 3 has 8 keys in 432 px = 54 px pitch against 45 px plates. | inks pass; removing two screws is removing art | no; 1024 form unchecked by its author |
| r1-04 width | Knob pitch 56: sprites 8 px apart, two 9-character labels 3 px apart. 16 px gaps plus 8 px padding spend 32 px per module boundary. MOD as two boxes of seven splits a numbered list. | fail: display bezel cut to 8 px, SIZE key removed, third sprite set, hand-drawn 4x5 font | yes (1008 x 608) |
| r1-05 hierarchy | The plate is ink 4 at 1.19:1 and the outline ink 6 at 2.2:1; the knob body on the plate falls from 1.37:1 to 1.15:1. Top block and row 3 keep bare title and rule, so the panel has two systems although the user said "each module". Table lines of 16 px leave 9 px of leading: no room for an 8 px bar with a frame round it. Selected line as a solid white block: 720 x 16 px of white, the brightest thing on the panel. ENV n is split from LFO n against the hardware. | pass | no (1088); at 1024 the plates run x 4..1020 over the screws |
| r1-06 type | Focus in lime (text, underline, table row). White title tabs with a new 7 px letter advance. Key captions lose their plates. Native 0.75x with a 36 px knob, a 24 x 12 key and new LED and logo sprites. MIXER cut into three modules is a content change, not layout. Its shrink tests remain the best evidence in the folder. | fail on all four points | no: its strips are x 32..1056 |
| r1-07 vertical | 8 px gutter between two ink 7 lines, equal to the 8 px of air between knob ink and wall inside the box, and a third of the 24 px between knobs: the break is weaker than what it separates. Row pitch 112 gives 16 px text lines and boxes of 4, 11 or 18 lines; heading plus 14 slots is 15. Knob lines at y 232, 344, 456, 584 are not on any one pitch. | pass | no (1088) |
| r1-08 pages | Closest to right. Walls at E - 3 and E + 2 in ink 6: a 6 px double line at 2.2:1 in every joint. A one-cell module is 54 px inside, a focused 9-character label plate is 57 px: it crosses both walls. Knob sprite 3 px from a wall. Band filled ink 4 (1.19:1) is in practice only its rule. Top margin 44, bottom 32. | walls "drawn at 0.75x" and 4x5 legends: fail, and now unnecessary. Display 624 to 596: touches the LCD, see 2.2 | yes |
| r1-09 precedent | Its 1024 form is "subtract 32": 0 px side margin, screws inside the first module. Three stacked boxes with 32 px between rows give a body of 334 px: 2 px short of 14 lines of 24. Band in ink 4. Removes two screws. Its rules are stated from memory. | pass, except the screws | no (1088) |
| r1-10 red team | Its own frame is a pad of ink 4 with no line: on a screen with crushed blacks only the 11 px ink 6 title band is left, and the user asked for outlines. MOD as slots 1-7 left and 8-14 right splits a numbered list and halves the bar. Its conditions F5, F7, F10, F11 are correct and I adopt them in section 4. | pass | no (1088) |
| r1-12 sparse | "Glass": tables and lists in LCD back with lime text and a reversed lime cursor. That is lime outside the display and focus in lime. 30 px rows: three 120 px bands hold 12, so MOD must become two tables of seven; 22.5 px at 0.75x. | fail (glass, lime) | yes (1024 x 664) |
| r1-13 MULTI, SEQ | 15 columns of 64 (content x 40..984) cannot be the panel grid, for the same reason as r1-03. Frame is head, white rule and bevelled window: a third frame style. Bar track ink 5 on a selected row filled ink 5: the track vanishes exactly on the row being edited. Module pitch 192 is on neither 120 nor 128. | pass | yes |
| r1-11 (mine) | Drawn on the 1088 grid (x 40..1048). Cursor as a white plate cannot coexist with r1-13's option strips. The 232 px note column repeats the modifier table. Same ink 5 track. | pass | no |

Sketch evidence: r08-mock-mod.png shows today's MOD knobs inside thin boxes; it is still three cages of 14 identical knobs, so a frame alone does not cure MOD. B-grey-lift.png (shared ink 7 walls) reads as quiet, separate modules. B-grey-lift-075.png shows the ink 7 lines surviving a shrink evenly.

## 2. Decisions

### 2.1 Grid
**1024 x 672. Cell 60 x 120. Cell lines x = 32 + 60k (32 ... 992), control centres x = 62 + 60c. Five rows, top walls y = 36 + 120r (36, 156, 276, 396, 516), bottom wall 636. Control centre line = row top + 60 (96, 216, 336, 456, 576). Margins 32 left and right, 36 top and bottom.**
- 16 columns are needed (synth row 0, row 3), so 64 px pitch leaves 0 px of margin at 1024. 60 is the largest pitch that keeps a margin for the screws. 56 (r1-04) puts sprites 8 px apart.
- This is r1-08's and r1-12's lattice in x. In y I move r1-08's rows up 8 so both margins are 36.
- Every line is a multiple of 4, which the 0.75x method needs (section 0).
- Cost: sprites 12 px apart (ink 20, today 24); labels at most 9 characters; key captions at most 8.

### 2.2 The one place this touches kept art
The top block needs 3 + 10 + 3 cells = 960 px. The display is 624 px (`g.LCDW = 39 * g.U`, HardwarePanelView.cpp 310); its 40 characters take 560. **Decision: cut 14 px of blank surround from each side (596 px, x 214..809); no dot, colour or character changes.** This needs the user's yes, because M58 says to keep the LCD. If the answer is no: keep 624 (x 200..823) and narrow the two side boxes to 168 px (x 32..200 and 824..992); their keys then stand at 56 px pitch, off the lattice, and the 162 px logo has 2 px each side.

### 2.3 Gutter
**None. Neighbouring modules share one wall, across and down.**
- At pitch 60 there is no room for a gutter: two walls 4 px apart leave 54 px inside a one-cell module against a 57 px plate; one shared wall leaves 59.
- Knob ink to wall is then 10 px left and 9 px right, ink to ink across the wall 20, the same as inside a module. So the line is the break, which is what the user asked for ("each module should be outlined") and what r1-09's precedent rule says: where the gap is no wider than the knob gap, print a line.
- It makes the table sum exact: three rows are 360 px = 24 x 15. Any gutter above 4 px loses a table line.

### 2.4 Outline, band or tint
**Outline: 1 px, ink 7, square corners. No tint. Title band not filled.**
- Ink 7 is 4.8:1 on the plate; ink 6 is 2.2:1; ink 4 is 1.19:1 and lowers the knob's own edge to 1.15:1.
- M58 names the allowed means: "outlines or panels in existing greys and rule style". Title over rule is already the panel's module header.
- A band filled ink 6 would put five grey bars 960 px wide on the panel, louder than the legends.

### 2.5 Title
**Inside the module: text left at left wall + 6, top at row top + 5; a 1 px ink 7 rule at row top + 16 from wall to wall.** Not notched (fails narrow boxes, gives a table no heading line), not above the box (floats in the neighbour's space), not on a white tab (competes with key captions). A one-cell module holds an 8-letter title.

### 2.6 Table line
**24 px, text top at line top + 8. A table module with n lines is 24 x (n + 1) px high: wall, 15 px band holding the column headings, rule at + 16, lines from + 20, 4 px, wall.**
- n = 4 is 120 px (one row), n = 9 is 240, n = 14 is 360 (the page). r1-01 and r1-08 reached the same 4 / 9 / 14 independently.
- 30 px (r1-12) forces two MOD tables; 16 px (r1-05, r1-07) cannot hold a framed bar; 20 px follows only from a 112 px row.

### 2.7 0.75x
**Keep what the working copy now does: the 1.5x picture averaged 2:1. Do not draw anything for it.** With a 1024 panel it is 768 x 504. Its job is no longer to make the panel fit (1x fits), only to offer a small window. It stays within M58 because it adds no art; its averaged pixels are not among the 16 inks, which I accept for a size the user chooses knowingly.

## 3. The combined design I would accept

### 3.1 Frame, all pages
- Section 2.1 grid, 2.3 shared ink 7 walls, 2.5 title and rule. Used for every module, including the top block and row 3.
- Top block y 36..156: PART cells 0-2 (x 32..212), display cells 3-12 (LCD 596 x 80 at x 214..809, y 56..135), logo and DATA cells 13-15 (x 812..992).
- Row 3 y 516..636: PART SETUP cells 0-7, PAGE cells 8-15. The wall between them is x 512, the panel's centre.
- Knob module: sprite top at row top + 36, label top at row top + 92, 21 px to the bottom wall.
- Screws stay, 16 x 16, in the margins at x 8, 504, 1000 and y 10, 646.
- Synth page: r1-08's arrangement (OSC 1, OSC 2, ENV 1, LFO 1 / MIXER, ENV 2, LFO 2 / FILTER, VOICE LFO, OUT, ENV 3, LFO 3; column 15 spare), which keeps ENV n beside LFO n as the hardware does. Walls at x 512 and x 752 then recur on SYNTH, MOD and row 3.
- Fill rule: r1-08's R1-R9. Pop-up windows keep today's bevelled window (`drawList`, `drawModList`) unchanged; a table that is part of a page uses the module frame with its body filled ink 3.

### 3.2 One table style (MOD, MULTI, SEQ)
- Line and height: 2.6. Column headings in ink 8 in the band, each at its cell's left + 6.
- Cell kinds: r1-13's three (option strip, value cell, bar).
- Bar: 8 px high at line top + 8..15, **track ink 6**, fill ink 8.
- Cursor: r1-13's rule for all three tables. Selected cell: 1 px ink 8 frame, x from cell left + 2 to cell right - 2, y from line top + 3 to + 20. Its line is filled ink 5 from wall to wall. I drop my round-1 row outline and plate cursor.
- White plate (ink 8 block, ink 2 text) means "the chosen value" only: in option strips, the pick list and the library.
- Ink 7 text means "not in effect" only: unchosen options, a route with amount 0, a dead cell "-". Live values and headings are ink 8.
- Keys on table pages: arrows move the cursor; "+" "-" one step; Page Up / Page Down 8 steps; Enter or Space opens the list or takes the next value; Delete sets the default; Home / End first and last line. Wheel steps the cell under the pointer. DATA steps the selected cell. Knob pages keep today's keys.
- Pick list: a 6-line window of the same law (168 px high), group titles in its band, 2 cells (120 px) per group, the chosen value on the white bar with the tick as today. It opens directly under the edited line when that line is 0-6 and directly over it when 7-13, so it never covers the line being edited. The window's long title moves to the display's second line. The table band carries "PLUG-IN, NOT ON THE HARDWARE" in the display note, as the list does today (r1-10 F12).

### 3.3 MOD page, one page, no LIST or HALF keys
Four modules. Left: ROUTES, cells 0-11, all three rows. Right, cells 12-15: MODULATION knobs, MODIFIER knobs, MODIFIERS table.

**ROUTES table**: walls x 32 and 752, y 156 and 516. Headings top y 161. Rule y 172. Line i (0-13) top y = 176 + 24i; last line ends 511.

| cell | x | heading at | content |
|---|---|---|---|
| NO | 32..92 | "NO" 38 | slot number, text left 38. Not editable; a press selects the line. |
| SOURCE | 92..212 | "SOURCE" 98 | name, text left 98 (longest 8 letters, ends 144). ">" at x 200..204. Frame 94..210. |
| DESTINATION | 212..332 | "DESTINATION" 218 | name, text left 218 (longest 9 letters, ends 270). Frame 214..330. |
| AMOUNT | 332..692 | "AMOUNT" 338 | number -63..63, right edge x 385. Track x 415..668: left half 415..540, zero mark 541..542 (ink 8, y line + 6..17), right half 543..668; 2 px per step. The zero mark is on control column 8. Frame 334..690. |
| note | 692..752 | none | line 13 only: "X WHEEL" at 698 (slot 14's amount is scaled by the mod wheel, D:\000 software projects\eureka-vst\plugin\engine\voice_card.cc 275-277). |

Three editable cells per line: SOURCE, DESTINATION, AMOUNT. The round-1 note that spelled out a modifier ("= LFO 2 PROD ENV 1") is dropped; the modifier table 60 px to the right says it.

**MODULATION**, x 752..992, y 156..276: title at (758, 161), rule y 172; knobs SLOT, SOURCE, DEST, AMOUNT at x 782, 842, 902, 962, y 216. They are the selected line's cells; SLOT moves the line cursor. This is the hardware's own page of eight.
**MODIFIER**, y 276..396: title at (758, 281), rule y 292; knobs MOD., IN 1, IN 2, OP at the same x, y 336.
**MODIFIERS table**, y 396..516: headings top y 401, "NO" 758, "IN 1" 818, "IN 2" 878, "OP" 938; rule y 412; four lines, top y = 416 + 24j. One 60 px cell each.

Mouse: a press selects line and cell. A second press on a name cell opens the pick list. Drag up or down on a name cell: one value per 10 px (`kStepDragPixels`). Drag sideways on AMOUNT: 2 px per step, so the bar end follows the pointer; Shift 8 px per step; double click sets 0.
Count: 58 controls and two half-pages become 8 knobs and two tables on one page.

### 3.4 MULTI and SEQ on the same lines
- Both pages become two stacked table modules that share the wall between them and fill y 156..516: one of 6 lines (168 px) and one of 7 (192 px). 168 + 192 = 360.
- MULTI: VOICE table and ALLOCATION y 156..324, lines at 176..320 (the same y as MOD lines 0-5). PART table y 324..516: its first line (y 344..368) is the keyboard, 20 px tall keys instead of r1-13's 10 px strip squeezed into a heading; parts 1-6 at y 368..512 (the same y as MOD lines 8-13). This is the coincidence r1-13 asked for, kept.
- SEQ: the same split; which module takes the seventh line is r1-13's choice (taller velocity bars, or the settings line).
- r1-13's x numbers assume content x 40..984 and must be refitted to x 32..992. Its boxes are in 4 px steps, so they move without redesign. For SEQ: label column x 32..224, 16 steps of 48 px ending on the right wall at 992.
- MOD keeps eight knobs and MULTI and SEQ have none. I accept that: MOD's eight are a real hardware page, and the lattice leaves exactly two rows of four cells beside the 14 lines.

## 4. What still worries me

1. **Nothing is drawn.** A panel ruled edge to edge at 60 px pitch with knobs 12 px apart may read as a form rather than as modules. It needs one sketch each of SYNTH and MOD at 1x and at 0.75x before any code.
2. **The LCD trim (2.2) is the user's decision**, and the fallback is off the lattice.
3. **Legend lengths.** At pitch 60 a label over 9 characters or a key caption over 8 collides. The existing plate check is a debug-only assert. A list of every label and caption with its length is needed first. The modifier table's IN cells hold 8 letters before the text meets the cursor frame; I have not checked the 31 input names in D:\000 software projects\eureka-vst\controller\resources.cc.
4. **1024 px on a 1024 px screen** leaves 0 px for a host's window border.
5. **0.75x softness.** Walls and table lines are clean (multiples of 4). Knob sprites are not: their left edge at 1x is 38 + 60c, at 1.5x 57 + 90c, always odd, so every knob edge is averaged across half a pixel. The cursor frame (line top + 3) also lands on an odd pixel and comes out 2 px wide at half strength; the ink 5 line fill is what still marks the row there. Text is the 8x10 letter averaged to 4 x 5 greys.
6. **The selected-line fill is weak**: ink 5 on ink 3 is about 1.27:1. The frame carries the mark at 1x.
7. **Two rules for arrow keys** (move on table pages, change the value on knob pages), r1-10 F10. It must be said on the display note of every table.
8. **Redraw cost** (r1-10 F11): any change repaints the whole panel; a 14-line text table repainted 30 times a second during a drag needs the fixed background layer first.
9. **Tests see nothing** (r1-10 F5): each table cell needs its own hit area and screen-reader child (F7); a dump of all controls should be compared before and after.
10. **The source is moving.** HardwarePanelView.cpp was changed by another session between the brief and today (section 0). Line numbers in every round-1 file are stale, and any layout work has to be merged with that session's uncommitted edits.
11. **Unverified:** the operator's short heading ("OP" is my guess; I found no short name in the firmware), and whether the 31 modifier inputs fall into the same seven groups as the 25 sources for the pick list.
