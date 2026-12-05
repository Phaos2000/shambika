# Round 2, reviewer 12: every page as one system (sparse pages)

Read: BRIEF.md, BRIEF-R2.md, all thirteen round-1 files, and four sketches in
D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\
(r08-mock-synth-A.png, r08-mock-extras.png, B-grey-lift.png, mock-28-ink4-075.png).
Nothing under D:\000 software projects\eureka-vst\plugin\ was changed. Nothing was built.

Inks referred to below (existing palette only): 2 plate #0a0b0d, 3 #131518, 4 #1c1f23,
5 #272a2e knob body, 6 #474a50 (2.22:1 on the plate), 7 #7a7e85 (4.83:1), 8 #f6f6f2 legend white.

---

## 1. The other proposals, broken

"M58" = the user's rule: keep sprites, display, fonts, logo, 16 inks; change only layout and controls.
"1024" = whether the panel at 1x is at most 1024 px wide with all controls kept.

| Reviewer | Strongest flaw, in pixels | M58 | 1024 |
|---|---|---|---|
| 01 grid | Reaches 1024 only by deleting the side margins: boxes run x 4..1019, so 4 px at the sides against 24 px top and bottom, and the 16 x 16 corner screws (x 8..23) sit inside the first box. Outline in ink 6 is 2.22:1; reviewer 08's own sketch shows that weight is close to invisible. Leaves cells 7 and 15 empty in the middle of rows. Widens the display to 632. | Passes on colour; touches the display surround. | Only with 4 px margins. Not acceptable. |
| 02 outlining | Stays at 1088. Shared walls plus 64 px holes at x 544..608 in rows 1 and 2 and a row that stops at x 480: the sketch reads as a spreadsheet with missing cells. The author writes that it is "still dreary". Says nothing about pages with few controls. | Passes. | Fails. |
| 03 grouping | Stays at 1088. Outline in legend white: the frame is as loud as the lettering it frames, so nothing ranks above anything. An 80 px empty column down the middle. Its 1024 variant squeezes the bottom-row keys to 54 px pitch and has 15 columns, so the 16 sequencer steps do not fit. | Passes. | Fails (variant breaks the bottom row and SEQ). |
| 04 width | 1008 x 608 with 56 px knob pitch leaves 8 px between 48 px knob sprites, then adds 8 px padding and 16 px gaps per box, so columns drift up to 24 px between rows. Removes the SIZE key. White outline. | Fails: its 0.75x needs a third sprite set and a new 4 x 5 font. | Passes, at the price above. |
| 05 hierarchy | Stays at 1088. The module plate is ink 4 on ink 2, 1.19:1: on a display with crushed blacks the grouping disappears, and the knob body (ink 5) on that plate drops to 1.15:1. Splits ENV n from LFO n. Leaves a 184 x 96 hole in row 2. Top block and bottom row are not framed, so two systems on one panel. Pages with few controls stay bare. In its sketch the filled title bars read as long grey keys. | Colours exist; a tinted surface is a new look. | Fails (says so itself: plates would meet the screws). |
| 06 type | Stays at 1088. Focus drawn in lime #b4e61e with a lime underline. 0.75x as a third native layout with a 36 px knob and a 24 x 12 key. Titles on white tabs with a 7 px letter advance. Key captions lose their white plates. MIXER split into three. | Fails four times: lime outside the display, new sprites, changed letter spacing, removed plates. | Fails. |
| 07 vertical | Stays at 1088. Gutter of 8 px is smaller than the 10 to 13 px of air inside the box (the author's own worry). Row centres land on odd half units (232, 344, 456), which become half pixels at 1.5x. Empty rows stay bare plate. | Passes. | Fails. |
| 08 pages | Nearest to mine and the only other proposal that fits 1024 with real margins. Flaws: walls in ink 6 (invisible in its own sketch, where today's white rules still dominate); title band filled ink 4 (1.19:1, will not show); height 672 with a 44 px top margin against 32 px at the bottom, and the logo pushed into that margin beside the screws; OPTIONS as a seven-line table of which today's four options fill four; its sketches were drawn at 1088 and do not show its own tables, so its main rule is untested. | Passes for 1x. Its 0.75x "drawn at this size" needs new sprites: fails there. | Passes. |
| 09 precedent | 1024 only by subtracting 32 px from every x: outer walls at x 0 and x 1023, no side margin, screws inside the strip. Title band in ink 4 will not show. Unused row boxes "are simply not drawn", so sparse pages keep their hole. Precedent quoted from memory. Removes the two middle screws. | Passes on colour; drops two sprites. | Only with zero margin. Not acceptable. |
| 10 red team | Stays at 1088. Pads in ink 4 (1.19:1) with no outline, though the user asked for outlining. Channels are 16 px in rows 0 and 3 but 80 px in rows 1 and 2. Sparse pages untouched. Its objections to others are the most useful document in the round and are answered in section 4. | Passes. | Fails (says it does not fit). |
| 11 mod matrix | Built on 1088 and 64 px pitch: table x 40..792, y 200..536, ending 30 px above the bottom row instead of on a row edge. Two cursor marks (white outline on the row, white plate on the cell). Good content; wrong lattice. | Passes. | Fails as drawn; ports cleanly (section 3). |
| 13 multi and seq | 15 knob columns at 64 px: the bottom row has 16 controls and the sequencer has 16 steps, so the frame it sits in cannot exist. Steps at 48 px pitch behind a 176 px label column are on no lattice the rest of the panel uses. No knob at all on two pages, on a panel whose owner says he loves the knobs. One cell (POLE MIX) with two meanings. Two cursor marks (white frame plus ink 5 row). | Passes on colour. | Passes in width, breaks the bottom row. |

### My own round-1 file, broken

D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-12-sparse-pages.md

- Tables and count windows drawn "on glass" in display lime, and the touched cell drawn reversed in lime: that is display colour outside the display. Fails M58. Withdrawn.
- Outline in ink 6: too faint (2.22:1). Withdrawn for ink 7.
- Title band filled ink 6: reads as a long key (reviewers 02 and 09 said so; reviewer 05's sketch shows it). Withdrawn.
- 30 px table lines: gives 3, 7 or 11 lines per one, two or three rows and cannot hold the 14 modulation slots. Withdrawn for 24 px.
- A drawn SAVE page: saving is the operating system's own dialog (reviewer 10), so this was new work, not layout. Withdrawn.
- Sizes 0.75X and FIT on OPTIONS: the stored size cannot express them (section 2). Withdrawn.
- Four screws: dropped two sprites for no reason. Six fit (section 3).

What survives: the 60 x 120 px cell, 32 px margins, 4 px gutter, the fixed top and bottom blocks, and the rule that a page with few controls is filled by its own tables and print, not left as a hole.

### The round-1 agreement itself, attacked

1. "A grey outline round every module" does not cure the stated cause. The cause was that the break between modules equals the gap between knobs. On any constant-pitch lattice (every proposal but 03 and 10) that stays true: knob ink to knob ink is the same distance inside a module and across a break. The grouping then rests on enclosure alone. That is acceptable only if the outline is strong enough to see (ink 7, not ink 6) and every module has one, including the top block and bottom row. Half-framed panels (05, 09's variants) fail.
2. "Gutters from 4 to 32 px" is not a free choice. A 48 px knob sprite in a 64 px cell leaves 16 px; an 8 px gutter puts the wall 3 px from the sprite. In a 60 px cell a 4 px gutter also puts the wall 3 px from the sprite. So the whole price of going from 1088 to 1024 is that the gutter halves from 8 to 4. Nothing else moves.
3. "1024 or less" has exactly one honest solution with 16 columns and 32 px margins: (1024 - 64) / 16 = 60. Proposals 01 and 09 buy 64 px pitch with the margins; 13 buys it with a column; 04 buys 56 px with the gap between knobs.
4. "Tables with a selected-cell cursor" was drawn with four different cursors (white plate, white outline, ink 5 row, lime). One mark only: the white plate with dark letters that already marks a touched knob label.
5. "Replace knob grids with tables" goes too far on SEQ. A row of 16 knobs is what a step sequencer is, it fits 16 columns exactly, and it is the art the user wants kept. Tables are for choices (source, destination, part, card), not for quantities.

---

## 2. Decisions

**Grid.** Panel 1024 x 664 at 1x. Cell 60 wide x 120 high. Margins 32 px on all four sides. 16 columns, 5 rows: one fixed top row, three page rows, one fixed bottom row. Column c has left edge 32 + 60c and centre 62 + 60c. Row tops at y = 32, 152, 272, 392, 512. Every edge is an even number, so 1.5x lands on whole pixels. Reason: the only pitch that keeps 16 columns, the 16 steps, the 16 bottom-row controls, real margins and the corner screws inside 1024. Height 664 rather than 672 because 32 + 5 x 120 + 32 gives equal margins; reviewer 08's 672 needs a 44 px top margin with the logo in it.

**Gutter.** 4 px, the same across and down. Each frame is its cell block inset 2 px. Reason: section 1, point 2; anything wider puts the wall on the knob sprite. Separate frames rather than shared walls because shared walls read as one ruled table (reviewer 02's sketch). The shared-wall variant is paint only on the same grid, so it can be compared in one mock without moving a control.

**Outline, band or tint.** Outline only: 1 px, ink 7, square corners, drawn just inside the frame edge. No tint (ink 4 is 1.19:1 and lowers knob contrast). No filled band (ink 6 reads as a key, ink 4 does not show). Estimate from reviewer 05's counts: today's white section rules are about 4,800 px of white; the frames and title rules of the synth page below are about 10,700 px of ink 7, which is about half the light. The frame network is quieter than the rules it replaces.

**Title.** Inside the frame, top left, legend white, existing 5 x 7 capitals, in an open strip closed by a 1 px ink 7 rule. Text 6 px in from the left wall. Not a tab, not notched into the wall. Reason: the strip separates title from knob labels by position and a line (reviewer 06's finding that title and label look alike), costs no new colour, and in tables the same strip carries the column heads in ink 7.

**Table line height.** 24 px. One, two or three rows of cells hold 4, 9 or 14 lines with 2 px spare above and below. 14 lines is exactly the 14 modulation slots, because column heads live in the title strip and not in a line.

**0.75x.** Not offered. Reasons: (a) the size is stored as whole halves, limited to 2, 3 or 4 (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp, now at line 177 `jlimit (2, 4, ...)` and line 256; the brief's 134/258 have drifted), and 0.75x is one and a half halves; (b) drawn natively it needs a third sprite set and a smaller font, which M58 forbids; (c) resampled by dropping pixels, one row and column in four vanishes, so a 1 px outline loses whole sides and the 5 x 7 letters lose stems; (d) the reason for wanting it was that 1088 did not fit a 1024 px screen, and a 1024 px 1x removes that reason. Sizes stay 1x, 1.5x, 2x. If a smaller size is demanded later, the only route inside M58 is the finished 1x picture reduced with smoothing (as 2x is today the 1x picture doubled, lines 1304-1309), with the stored unit changed to quarters and old values 2, 3, 4 converted to 4, 6, 8. Never dropped pixels, never new sprites.

---

## 3. The one design I would accept

### 3.1 The module (one kind of frame for everything)

For a module covering columns a..b and rows starting at row top Y (covering n rows):

- Frame: x from 34 + 60a to 90 + 60b, y from Y + 2 to Y + 120n - 2. Outline 1 px ink 7 inside that edge. Inside is bare plate.
- Title strip: title text rows Y + 6 .. Y + 12, starting 6 px right of the left edge. Rule 1 px ink 7 at row Y + 16, wall to wall.
- Knob: sprite rows Y + 36 .. Y + 83 (centre Y + 60), centred on the column centre. Label text rows Y + 92 .. Y + 98. Wall to knob sprite 3 px, to knob ink 7 px.
- Key: lamp top Y + 38, key sprite rows Y + 54 .. Y + 69, caption plate rows Y + 90 .. Y + 100 so its text sits on the same line as knob labels.
- Table body: lines of 24 px from row Y + 19. Text rows +8 .. +14 within the line. A key in a line sits 4 px down; a lamp 8 px down. Values ink 8, column heads and explanatory print ink 7. Body fill ink 3 as in today's programme list (nothing depends on it showing). No ruled lines between table lines.
- Row key (a key at the start of a table line): lamp 14 px from the left edge, key 26 px, text from 66 px. No caption plate in tables.
- Cursor: the selected cell is the existing white plate with dark letters. Nothing else marks selection.
- Bars (amount, level): 8 px high, track ink 5, fill ink 8.
- Longest label: 8 characters when touched (plate 51 px in a 54 px interior).

### 3.2 Fixed frame, the same on every page

- Screws: all six kept, 16 x 16, at x 8, 504, 1000 and y 8, 640. All lie in the margins.
- Top row (Y = 32): PART columns 0-2, frame x 34..210. Logo 162 x 24 at x 214, y 34..57. Display at x 214..810, y 70..150: the 40 character cells unchanged, the dark surround trimmed from 624 to 596 px. EDIT columns 13-15, frame x 814..990: SIZE key at centre 842, DATA at 902, VIEW key at 962.
- Bottom row (Y = 512): PART SETUP columns 0-7 (x 34..510), PAGE 8-11 (514..750), SETUP 12-13 (754..870), PROGRAM 14-15 (874..990).
- If trimming the display surround is refused: display keeps 624 px inside columns 3-13 (x 230..854), and EDIT shrinks to columns 14-15 with DATA in column 14 and the two keys stacked in column 15.

### 3.3 Pages (rows A, B, C = Y 152, 272, 392)

**SYNTH.** A: OSC 1 columns 0-3, OSC 2 4-7, ENV 1 8-11, LFO 1 12-14. B: MIXER 0-7, ENV 2 8-11, LFO 2 12-14. C: FILTER 0-4, VOICE LFO 5-6, OUT 7, ENV 3 8-11, LFO 3 12-14. Module edges fall at x 34, 274, 514, 754 on every row. 45 controls in 48 places; the three spare places are column 15, bare, in one piece (56 x 356).

**MOD (one page, as the instrument has).** SLOTS table columns 0-11, rows A-C, 14 lines: number, source, destination, amount as number plus a centre-zero bar of 2 px per step, and a note. Right side columns 12-15: row A SLOT module with the four knobs SLOT, SOURCE, DEST, AMOUNT; row B MODIFIER module with four knobs; row C MODIFIERS table of 4 lines. 48 of 48.

**SEQ.** Row A: LENGTH columns 0-2, ARPEGGIATOR 3-7, and STEPS columns 8-15: a 4-line read-out with 16 half-cell columns of 30 px (step number, note name, gate lamp, velocity number). Rows B and C: SEQUENCE 1 and SEQUENCE 2, sixteen knobs each, step s in column s. Second page: NOTE (sixteen knobs, each labelled with its note name instead of a step number), VELOCITY (sixteen knobs), GATE (sixteen keys with lamps). Knobs stay because these are quantities and the grid is exactly 16 wide.

**MULTI (one page; the cards page is folded in).** Left, columns 0-5, rows A-C, 14 lines: lines 0-5 the six voices (lamp, number, part, card, pole mix or jumper, flavour, output, each a value cell), line 6 blank, lines 7-8 allocation mode and unison, line 9 blank, lines 10-13 four lines of print saying what the mode does. Right, columns 6-15, 14 lines: lines 0-5 the six parts (lamp, programme, channel, voices, low, high, volume bar), line 6 blank, line 7 a keyboard scale of 128 notes at 4 px (512 px, x 436..948), lines 8-13 one range bar per part under that scale.

**LIBRARY.** Row A: TAGS columns 0-14, FILES column 15 (RESCAN). Rows B-C: PROGRAMS table columns 0-13, 9 lines by 7 name columns of 120 px (63 names, 19 characters each), count printed in ink 7 at the right of the title strip. LIST columns 14-15 row B (UP, DOWN). PROGRAM columns 14-15 row C (LOAD, INIT).

**EXTRAS.** ADDITIONS table columns 0-12, rows A-C, 14 lines: line 0 MASTER, line 1 blank, lines 2-11 the ten additions, lines 12-13 print. Each line: row key, name, then "when on" from x 280 and "when off" from x 520; the text for the current state in ink 8, the other in ink 7. SET ALL columns 13-15 row A with today's keys. Columns 13-15 rows B-C: one module of print saying what a switched-off addition does to stored sounds.

**OPTIONS.** One table, columns 0-15, rows A-C. Each option takes three lines: name at the left with its choices from column 4 at 120 px each (lamp, key, word: today's keys kept), one line of print in ink 7, one blank line. Today's four options use 12 of 14 lines; the frame still closes the page. Sizes offered: 1X, 1.5X, 2X.

**VIEW.** Content unchanged. Its window becomes one module on whole cells inside the standard frame.

**Save.** Stays the operating system's dialog. No drawn page.

**Fill rule, as amended.** A page fills its three rows with, in order: its controls, its own read-out, print that states what a control does. Nothing is stretched and no control is invented. What cannot be filled is left as whole columns at the right, or as unused lines at the foot of a table, never as holes between modules.

---

## 4. What still worries me

1. Two 1 px walls 4 px apart may read as a pinstripe (reviewer 10). Needs one mock at 1x and 1.5x with the shared-wall variant beside it before anything is built.
2. The display surround trim (624 to 596) is the one place this design touches the display. I found no fixed surround image in HardwarePanelView.cpp, only drawn fills, but I did not prove it. It needs the user's yes; the fallback is in 3.2.
3. Column 15 on SYNTH is 56 x 356 of bare plate. It is the tidiest home for three spare places, but it makes the page rows look 60 px short of the top and bottom rows.
4. OPTIONS ends two lines early, and the print on EXTRAS and MULTI could turn the panel into a manual. Limit: two lines per item, consequences only.
5. Any knob label longer than 8 characters has to be shortened; I did not list them.
6. Code consequences named by reviewer 10 and not solved here: the knob click area is 65 px wide and must be recomputed for 60 px pitch; arrow keys change a value today and would move the cursor in tables; folding the cards and modifier pages into MULTI and MOD changes the page count that D:\000 software projects\eureka-vst\plugin\tests\editor_snapshot.cpp checks at lines 130-134; module titles must keep today's words because they select the VIEW curve and name controls for screen readers.
7. How a 1 px line is drawn at 1.5x (1 or 2 screen pixels) must follow whatever today's section rule does; I did not check.
8. On SEQ the STEPS read-out runs at 30 px per step above knob rows at 60 px per step. Exactly half scale, but not aligned step for step.
