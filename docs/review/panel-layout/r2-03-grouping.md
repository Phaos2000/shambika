# Round 2, reviewer 03: grouping and signal flow

Read: BRIEF.md (with M58), BRIEF-R2.md, all thirteen round-1 files, and the sketches r08-mock-synth-A.png, r08-mock-synth-A7.png, r08-mock-mod.png and r06-scale075-row1.png in D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\. Nothing in plugin\ was changed. Nothing here has been drawn or built: every number below is checked by arithmetic only.

All pixel numbers are at 1x. "Ink 7" is the existing mid grey #7a7e85, "ink 8" the existing legend white #f6f6f2, "ink 4" #1c1f23, "ink 6" #474a50.

## 1. What I withdraw from my own round-1 file

- The white outline. r10's table is right: a white wall fuses with the white plate under a focused knob label and with the white key plates. Ink 7.
- The 1088 main line. It does not fit the user's screen; the 1024 variant has to be the design.
- The 80 px gap between my two blocks. Row 3 could not share it, so it produced edges at 536 and 616 that nothing else used. r08 drew my two-block placement at 60 px pitch with the spare column at the right, and its version is better than mine in exactly this respect: the 514 and 754 lines run through all four rows.
- Dropping the two middle screws. Under M58 they stay.

I keep the placement itself (section 3).

## 2. The competing proposals: strongest flaw, M58, 1024

| File | Strongest flaw, with numbers | M58 | Fits 1024 at 1x |
|---|---|---|---|
| r01 grid | Two 1 px outlines with 8 px of plate between them at every module boundary: a pinstripe pair, not a gap, and the knob ink is 7 px from the line while knobs are 24 px apart. Its move of ENV/LFO 1 and 3 leaves holes in two places (cell 7 on rows 1-2, cell 15 on row 1) and an OUT box 56 px wide on its own at 996. | Removes both middle screws; widens the display to 632. Reject both. | No. Its 1024 version deletes the side margins: boxes 4..1019, a 4 px side margin against 24 px top and bottom, corner screws moved. |
| r02 outlining | Stays at 1088 and says itself that the top band is 996 px against 960 available at 60 px pitch. Its two-column move leaves a 64 px hole on row 1 and a 128 px hole on row 2, so the centre channel changes width by row. The title notched into the top line is a new drawing device; today's language is title over rule. | Passes (ink 7, existing rule style). | No. |
| r04 width | Four equal boxes per row at 56 px pitch is a rhythm the content does not have: FILTER's fifth knob sits 24 px off the cell positions, three LFO boxes carry an empty fourth slot, VOICE LFO is stretched to three slots, MIXER is reordered. Four empty slots and one off-grid knob to buy the look of regularity. Outline in white fuses with plates. | Fails: a third sprite set, a 4 x 5 font and a 1 px-dot display for 0.75x; the display's frame cut from 16 to 8 px; the SIZE key removed to make room for OUT GAIN. | Yes (1008 x 608). |
| r05 hierarchy | "One row one family" splits ENV n from LFO n. The engine stores them as one record and LFO SYNC couples them; the firmware shows them on one page. It also leaves 184 x 96 px bare on row 2. The ink 4 plate is 1.19:1 on the panel and lowers knob body contrast from 1.37 to 1.15: the knobs get dimmer to pay for a plate that may not show. | No new colour, but filled plates and filled title bars change the flat black look. Borderline; I would not risk it. | No. |
| r06 type | One strip 32..1056 per row with no break across: sixteen compartments in a line read as a table row, so the row becomes the group and the row means nothing. Blank compartment 928..1056. | Fails: focus in lime; white inverse title tabs that take the plates off the key captions; MIXER split and renamed (section names drive display text, screen-reader titles and the VIEW curve, lines 141-209 and 695-750); redrawn 36 px knob, 24 x 12 key, LED and logo for 0.75x. | No. |
| r07 vertical | By its own count the gutter (8 px) is smaller than the air inside a box (10 to 13 px), so the outline alone does the grouping, and it is a double line 8 px apart. Row centres 232, 344, 456, 584 mix a 112 and a 128 pitch. Keeps today's placement: hole 932..1051, or OUT as one knob in a 104 x 216 box. | Passes. | No. |
| r08 pages | Walls at E + 2 and E - 3: two grey lines with 4 px of plate between them at every boundary. Knob sprite 3 px from a wall; a 51 px key plate in a 54 px interior is under 2 px from both walls. Band filled in ink 4 at 1.19:1. Display cut 14 px a side. | Band tint borderline. Its native 0.75x (cell 45, knob off-centre by half a pixel) needs redrawn sprites: reject. | Yes (1024 x 672). |
| r09 precedent | Nothing moves, so the 128 x 96 notch at 928..1055 and the two-cell OUT with one knob stay. Shared walls across all sixteen cells give the same row-long strip as r06. | Removes the middle screws; band fill in ink 4 borderline. The precedent is stated from memory. | No. Its 1024 version puts the outer walls on window pixels 0 and 1023. |
| r10 red team | The mark is a filled pad in ink 4 with no line. The user asked for outlines, and at 1.19:1 the pad disappears on a dim screen. Pads are 16 px apart while knobs are 24 px apart, so the cause named in the brief (break no larger than the knob gap) is untouched. Centre channel 16 px on rows 0 and 3, 80 px on rows 1 and 2. | Existing inks; changes the flat look. | No, and says so. |
| r11 mod matrix | Drawn for 1088 (table 40..792 plus a 240 px module). Every value has two controls (a table cell and one of eight knobs). Selected row outlined in ink 8 and active cell on a white plate: two marks for one cursor. | Passes. | No as drawn. |
| r12 sparse pages | "Glass": the display's three inks used for every table, list and count window on every page. That turns the display from one object into a page texture, and it is lime as a general highlight, which the brief rejects. 30 px rows hold 7 lines under a title in two bands, so the 14 routes are split into two tables side by side. | Fails: glass; logo moved to (214, 34); four new keys; an invented voice-level window; centre screws removed; panel height 664. | Yes. |
| r13 multi and seq | 15 columns at 64 px cannot hold row 3 (eight knobs and eight keys) or today's row 0 (4 + 4 + 8 knobs), so it cannot be the panel's grid. The keyboard strip at 4 px a note is 512 px (368..880) and crosses the centre. Its cursor (frame plus ink 5 row fill) contradicts r11's. | Passes, except white head rules beside grey frames. | Only for its own two pages. |

### The round-1 agreement itself

- "Move ENV/LFO 1 and 3 so edges align" (r01, r02, r10) is a half measure. After the move ENV 1 is over ENV 3 on the right and ENV 2 is bottom-left under FILTER: three identical modules in an L, numbered 1, 3 down one side and 2 on the other. The page has 45 knobs for 48 cells, so three cells must be empty; that move scatters them (two or three places). The only question that matters is where the three holes go, and the answer is one whole column.
- The argument for ENV 2 under FILTER is the hardwired link to cutoff. FILTER already prints that link on two of its own knobs (ENV 2, LFO 2), so the adjacency is not needed to say it.
- "Shared or near walls": near walls (4 to 8 px apart) are always a pinstripe. Shared only.
- "Tables at 24 or 30 px": neither fits a frame system with a title band inside 672. See 3.5.
- "Full-width tables": a three-column settings table 950 px wide has its name at one edge and its value at the other. Tables should fill a half (480 px) and span both only when their columns need it.

## 3. Decisions

### 3.1 Grid: 1024 x 672, cell 60 x 120, two halves

- Width 1024 = 24 margin + 480 + 16 centre channel + 480 + 24 margin. Sixteen cells of 60, eight per half.
- Left half cell k (0..7) starts at x = 24 + 60k, knob centre 54 + 60k. Right half cell k (8..15) starts at 40 + 60k, centre 70 + 60k. Centres: 54, 114, 174, 234, 294, 354, 414, 474 and 550, 610, 670, 730, 790, 850, 910, 970.
- Height 672 = 32 + 128 top band + 16 + four frames of 104 with 16 between + 32. Frame tops T = 176, 296, 416, 536; row pitch 120 = two cell widths. Knob centre y = T + 50: 226, 346, 466, 586.
- Why 60: it is the only pitch at which sixteen 48 px sprites, margins and a channel fit 1024 (64 leaves no margin; 56 gives 8 px between sprites). Why a channel and not r08's 32 px margins: the channel is 504..519, exactly the 16 px of the two middle screws at x 504, so they keep their place and get a reason; it separates the halves on every row including row 3; and it lets the display lose 4 px a side instead of 14.
- Screws stay at x 8, 504, 1000 and y 8, 648, clear of every frame by 8 px.

### 3.2 Gutter: none inside a half-row, 16 px everywhere else

Modules side by side in the same half share one wall on the cell line. Rows, halves and the top band are separated by 16 px of bare plate. No two parallel lines on the panel are closer than 16 px. Separation then reads in three steps: knob to knob 20 px of plate; module to module 20 px with a line in it; half to half 36 px with two lines.

### 3.3 Outline, not band fill, not tint

1 px, ink 7, square corners. Every lettering stays ink 8, every line becomes ink 7 (the head rule is recoloured from white), so lines are always lighter than text. No fill: ink 4 is 1.19:1 and ink 6 bars read as long keys.

### 3.4 Title inside, in a 16 px band over today's rule

Wall at T, title in the 5 x 7 legend font at x = wall + 8, y = T + 5..T + 11, rule at T + 16 from wall to wall, bottom wall at T + 103. This is today's title-over-rule with the box closed round it, which is what M58 asks for. Inside a frame the knob ink is 13 px below the rule, 9 to 10 px from a side wall, and the label ends 14 px (a key plate 12 px) above the bottom wall.

### 3.5 Table lines: 20 px

With a 104 px frame and 120 px row pitch, the space under the band is 86, 206 or 326 px for a frame one, two or three rows tall. 20 px lines give 4, 10 and 16 lines with the same 3 px left over top and bottom every time. 24 px gives 3, 8 and 13: one short of the 14 routes. 30 px gives 2, 6 and 10. 16 px gives 5, 12 and 20 with uneven leftovers (6, 14, 6 px) because it does not divide the pitch. So: one-row frame 4 lines (the four modifiers exactly), three-row frame 16 lines (column heads, 14 routes, one free).

### 3.6 Cursor: the white plate that already exists

The focused knob label is already drawn on a white plate (lines 455-459). The cell under edit in a table uses the same plate. The current value in a list of choices is white text, the other choices ink 7. One focus mark on the whole panel; no lime, no second outline.

### 3.7 0.75x: not offered

Three ways, all fail. Shrinking 1x by three quarters: r06's test shows nearest-neighbour drops strokes (CUTOFF, RESO, MODE unreadable) and averaging greys them until ENV reads ENU. Halving the 1.5x drawing: the 8 x 10 font becomes 4 x 5 with half-grey strokes. Drawing it natively: new small sprites and a new font, which M58 forbids. It is also no longer needed: 1x is 1024 x 672 against 1024 x 728. The whole-halves limit at lines 134 and 258 stays as it is. Add r04's finding instead: the plug-in opens at the largest of 1x, 1.5x, 2x that fits, and the SIZE key skips sizes that do not fit.

## 4. The one design I would accept

Top band, y 32..159:
- PART frame x 24..187, rule y 48, key rows at y 72, 104, 136, two columns of LED, key and number plate starting 8 px inside the walls, 80 px apart.
- Display bezel 616 x 80 at x 204..819, y 56..135 (today's y). Dot field unchanged and centred. The bezel is drawn from rectangles (lines 686-698), not a picture, so this is two numbers. Its edges land on cell lines 204 and 820.
- Right block x 836..999: logo at x 837..998, y 32..55; below it a frame y 64..159 with SIZE, DATA, VIEW at x 866, 918, 970, y 104.

Synth page (dividers are shared walls):

| Row | Left half 24..503 | Right half |
|---|---|---|
| 0, T 176 | OSC 1 cells 0-3, OSC 2 cells 4-7, divider 264 | ENV 1 cells 8-11, LFO 1 cells 12-14: frame 520..939, divider 760 |
| 1, T 296 | MIXER cells 0-7 | ENV 2, LFO 2, same |
| 2, T 416 | FILTER cells 0-4, OUT cell 5, VOICE LFO cells 6-7, dividers 324, 384 | ENV 3, LFO 3, same |
| 3, T 536 | PART SETUP cells 0-7 | PAGE cells 8-11, SETUP 12-13, PROGRAM 14-15: frame 520..999, dividers 760, 880 |

The left column is the sound path read downward and runs on into PART SETUP; the right column is three identical records. Lines 24, 503, 520 and 760 run through four rows. OUT follows FILTER directly so the path is unbroken; VOICE LFO takes the two cells left over. Column 15 on rows 0-2 (940..999, y 176..519) is bare.

Other pages, same frames:
- MOD: ROUTES table, left half, three rows tall (24..503, y 176..519), 16 lines. Right half: r11's two knob modules on rows 0 and 1 (cells 8-11), the four modifiers as a one-row table on row 2. r11 to settle whether the knobs stay.
- MULTI and SEQ: r13's tables re-cut to sixteen 60 px columns and 20 px lines. The keyboard strip is 3 px a note (384 px) inside a half, or the PARTS table spans both halves.
- LIBRARY, OPTIONS, EXTRAS, save: lists and settings tables in the left half, one printed line of explanation per setting on the same line in the right half (r08, r12 without glass).
- Fill rule: on every page each half is framed from y 176 to 519. The only bare cells allowed are whole spare columns at the right end of a half.

## 5. What still worries me

1. The bare column, 60 x 344 px under VIEW. The right edge of the frames is 999, 939, 999 down the panel. The alternative (spare column beside the channel) gives a clean outside edge but loses the 520 and 760 lines. I chose the lines; a mock-up should decide.
2. The top band is the least settled part. The logo is 162 px and the side blocks are 164, so there is no slack; if the display must stay 624 the side blocks are 160 and the logo overhangs by 2 px. The frame under the logo has no title band. SIZE, DATA and VIEW are not on the knob columns.
3. Side margin 24 against 32 top and bottom.
4. Whether 1024 is the screen or what a host window leaves. If window borders must fit inside it, cut the side margins to 16: 1008 wide, nothing else moves.
5. ENV 2 is no longer under FILTER, and the left half reads down where today's panel reads across.
6. 60 px cells: 8-letter key plates end 4 px from a wall; the check at line 553 assumes 62 px; every column position in the drawing code assumes multiples of 16, and another session is editing that file.
7. 20 px lines and ink 7 text have not been seen on screen. At 1.5x the 3 px table padding becomes 4.5.
