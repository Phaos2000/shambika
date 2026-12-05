# Reviewer 08: consistency across pages and themes

Scope: every hardware-theme page picture in D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\ (synth, mod, mod-modifiers, seq, seq-arp, multi, multi-cards, library, extras, options, view, mod-list-source, mod-list-destination, all at 1x) and the pixel-theme pictures in D:\000 software projects\eureka-vst\docs\review\panel-layout\current\snaps\. All pixel numbers below were measured from those pictures with a small node script (runs of the legend ink #f6f6f2, empty 64 x 68 cells, frame runs in the pixel theme) and checked against D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp and D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp. Nothing in plugin\ was changed.

Words used: a "cell" is one knob position (today 64 x 128 px). A "module" is a group of controls with one title. A "box" is a module's outline. A "band" is the tinted title strip at the top of a box. A "gutter" is the clear space between two boxes.

## 1. Findings, ranked

### 1.1 Two break conventions, neither declared (all pages)
The white title rule is drawn from colX(first) - 24 to colX(last) + 24 (HardwarePanelView.cpp:424-429), so two neighbouring modules are separated by 16 px, the same 16 px that separates two knobs inside a module. That is the convention on the synth page (rules at y 192: 40..280, 296..536, 552..1048), on row 3 (y 576: 40..536, 552..792, 808..920, 936..1048), in the top block and in the MOD list group heads (y 224, 112 px rules, 16 px breaks).

Six other places separate modules with a whole empty column, an 80 px break:
- mod-modifiers: 40..216, 296..472, 552..728, 808..984 (columns 3, 7, 11, 15 empty)
- seq row 0: LENGTH 40..216, ARPEGGIATOR 296..600
- multi: 40..408, 488..856, 936..1048 (columns 6 and 13 empty)
- options: 40..152, 232..408, 488..600, 680..792
- extras: 40..88, 168..344
- library: list window ends at 792, ACTIONS starts at 872

So on the dense page the modules cannot be told apart, and on the sparse pages they drift apart. The user's "weird and incoherent" is this: one panel, two unstated spacing rules, 16 and 80.

### 1.2 The title rules run along rows, but on five pages the real unit is a column
- mod: rules SOURCE, DESTINATION, AMOUNT each 40..920 at y 192, 320, 448. A modulation slot is a column of three knobs cut by three rules.
- seq and seq-arp: full-width rules 40..1048 (NOTES, VELOCITY, GATE). A step is a column.
- multi: VOICE TO PART, FILTER CARD, OUTPUT at 40..408; MIDI CHANNEL, KEY LOW, KEY HIGH at 488..856. A voice or a part is a column. The labels VOICE 1..6 and PART 1..6 are printed three times each.
- multi-cards: POLE MIX, FLAVOUR, SMR4 JUMPER, all 40..408.

Outlining "each titled section" as it stands would cut every slot, step and voice into three boxes. The pixel theme does the opposite: its modulation matrix is one frame (x 9..630, y 111..249) and each voice is one frame (9..108, 113..212, 217..317, 322..421, 426..525, 530..630). The two themes disagree about what a module is on MOD and MULTI. Any outlining rule must first say: a grid of like items is one module.

### 1.3 Eight right edges, one left edge
Left edge of page content is always 40. Right edges found across the pages: 1048, 984, 920, 856, 792, 664, 600, 408. Per page: synth rows end 1048 / 920 / 1048; mod 920 (keys to 1048); mod-modifiers 984; seq row 0 at 600; multi rows 1-2 at 856; multi-cards 408; library 984 (tags), 792 (window); extras 344 and 664; options 792. The fixed top block and row 3 always end at 1048, so every page shows a different notch against them.

### 1.4 No fill rule: four pages are 60 to 80 percent empty
Empty cells out of 48 (three page rows of 16): synth 3, mod 2, seq-arp 0, library 4, seq 8, multi 10, multi-cards 30, mod-modifiers 34, extras 34, options 39. The empty cells are always to the right and below, so content hangs top-left and row 3 is stranded 128 to 256 px under it.

### 1.5 Like things are not in like places (synth page)
Module left edges by row: 40, 296, 552 / 40, 360, 488, 744 / 40, 296, 488, 744, 936. ENV 1 (488) sits above ENV 3 (488) but ENV 2 is at 40. LFO 1 and LFO 3 are at 744, LFO 2 at 296. Three identical envelopes occupy two different columns; 360 and 552 are used once each.

### 1.6 Modules of one control, and groups with no title
- OUT: a 112 px rule (936..1048) over one knob and one empty cell (synthPage, HardwarePanelView.cpp:877-928). Marked "fixed" as H4 in D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md.
- EXTRAS: a 48 px rule (40..88) over the single MASTER key.
- library: INIT and RESCAN on row 2 have no title; column 15 is empty.
- top block: SIZE, DATA, VIEW have no title; their rule (872..1048) underlines the logo instead.
- Nine modules hold two controls (VOICE LFO, VOICES, THEME, OVERSAMPLING, SMR4 JUMPER, LIST, HALF, SETUP, PROGRAM).

### 1.7 Keys and knobs do not share a line on the pages
key() places the key body's top edge on the knob centre line (HardwarePanelView.cpp:544-562). Measured on row 3 (rule at y 576, centre line 608): knob ink 588..629; key with light: light 592..599, key 609..624; key without light: key 608..625. First ink under the rule: knob 12 px, lit key 16 px, plain key 32 px. H2 fixed this only in the top block.

### 1.8 Three windows, three frames
Library list: x 40..792, y 310..521, edges derived from text metrics (HardwarePanelView.cpp:1209 on). MOD list overlay: x 24..936, y 166..535 (HardwarePanelView.cpp:1585-1650), 16 px outside the column grid, and its right edge 936 touches the start of the LIST and HALF rules at 936 with 0 px between. The display: 232..856. No shared rule (H5, still open).

### 1.9 The pixel theme already answers the grouping question
In PixelFaceplateView.cpp:28-42 and 505-520 every module is a 1 px frame with a title band, and one gutter (5 clear px) is used across and down, enforced by a static_assert. Knob pitch is 38 px inside a frame and about 42.5 px across a frame boundary: spacing adds only 4.5 px, so the frame and band carry the grouping, not the spacing. The hardware theme has the same pitch inside and across (64 and 64) and no frame, so nothing carries it.

The pixel theme is not clean either: its header boxes (9..124, 129..320, 325..480, 485..586, 591..630) do not line up with the row frames below (162/167, 320/325; open as P3); synth row 2 ends at 548 and the leftover 548..630 is masked with the maker's print; and it puts each envelope and its LFO in one 7-knob frame (281..548) while the hardware theme titles them separately. The two themes should list the same modules.

### 1.10 The bottom centre screw sits on a module boundary
Screw at x 536..552, y 648..664 (HardwarePanelView.cpp:564-578); the PART SETUP / PAGE boundary is x 544. Any outline taller than the key plates (bottom 648) runs through it. Bottom margin under the plates is about 23 px against 40 px at the sides (H7, open).

### Why the earlier rounds left this standing
D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md and the files in D:\000 software projects\eureka-vst\docs\review\eurythmy\ checked one screen at a time against the existing grid. A finding was closed when the part sat on rowY - 32 and colX +/- 24 (r19 lists such things as "checked and not reported"). Nobody asked whether the grid itself separates modules, so conformance was taken for coherence. Two fixes made it worse: R17-2 split ENV and LFO into two rules "16 px apart by construction", adding more rules that abut at the knob gap; the R07-1 note says the modifiers are "four columns apart like the synth page's sections", which is untrue (synth modules are 16 px apart), and so the second convention entered the code. No round compared pages with each other or the hardware theme with the pixel theme.

## 2. Proposal: one cell, one box, one gutter, three kinds of module

I argue for outlining, on one condition: the box replaces the white rule and the grid is re-cut so that the box, not the spacing, does the grouping. The 16 px knob gap cannot hold two walls and a visible gap at every size, and the panel must come down to 1024 px wide (BRIEF, widened scope), so both are solved together.

### 2.1 Grid at 1x: panel 1024 x 672
- Cell: 60 x 120 px (1 : 2, the same proportion as today's 64 x 128). 16 columns, 5 rows (top block, three page rows, row 3).
- Cell edges: E(k) = 32 + 60k for k = 0..16: 32, 92, 152, 212, 272, 332, 392, 452, 512, 572, 632, 692, 752, 812, 872, 932, 992. Control centre of column c: 62 + 60c.
- Row tops: top block 44; page rows 164, 284, 404; row 3 524. Every box is 116 px high. Control centre line = box top + 58: 102, 222, 342, 462, 582.
- Gutter: 4 clear px, the same across and down.
- Margins: 34 px left and right (to the walls), 32 px bottom, 44 px top. The top margin is larger because it carries the logo, right-aligned to x 989, y 6..40.
- Screws 16 x 16 at (8,8), (504,8), (1000,8), (8,648), (504,648), (1000,648): all in the margins, none on a wall.
- Check: 44 + 5 x 116 + 4 x 4 + 32 = 672. 32 + 16 x 60 + 32 = 1024. The panel fits the 1024 x 728 screen at 1x with no scaling.

### 2.2 The box (replaces head() and the white rule)
For a module over cells c0..c1 of the row whose top is y0:
- Walls 1 px, ink #474a50 (palette 6): left x = E(c0) + 2, right x = E(c1 + 1) - 3, top y = y0, bottom y = y0 + 115.
- Band: y0 + 1 .. y0 + 15 filled #1c1f23 (palette 4); a 1 px rule in #474a50 at y0 + 16.
- Title: 5x7 font, ink #f6f6f2, left at left wall + 6, text rows y0 + 5 .. y0 + 11.
- Inside stays the plate colour #0a0b0d. White is now used only for legends and key plates.

Controls inside the box (y relative to y0):
- Knob sprite 48 x 48 at y0 + 34 .. y0 + 81; label text y0 + 90 .. y0 + 96.
- Key: light y0 + 34 .. y0 + 41, key body y0 + 50 .. y0 + 65 (centred on the knob centre line), plate y0 + 88 .. y0 + 98. A key with no light keeps the light position blank. Knob stack and key stack now start and end on the same lines.
- Clear space: 17 px from the band rule to the sprite top, 16 px from the plate to the bottom wall; 3 px from a wall to a knob sprite (6 px to the knob's ink).
- Legends: knob labels at most 9 characters (53 px), key plates at most 8 characters (51 px, 2 px clear of both walls). The plate check in key() drops from 62 px to 52 px.

### 2.3 Three kinds of module, one box for all
1. Control module: n cells wide, one row high, one control per cell, no empty cell inside.
2. Table (also the list window): any whole cells wide, 1, 2 or 3 rows high. Lines are 24 px; the band is the column-head line; first line starts 2 px under the band rule. A table 1, 2 or 3 rows high holds exactly 4, 9 or 14 lines (98, 218, 338 px of interior = 4, 9, 14 x 24 + 2). A line that carries real key sprites is a double line of 48 px (7 in three rows).
3. Matrix of like items that stays as knobs (sequencer steps): one box over all its rows; each further row gets its own band at that row's top, carrying the row name.

### 2.4 Rules that hold on every page
- R1. Every control is in a box and every box has a title. No rule without a box, no box without a title.
- R2. The only break between modules is the 4 px gutter. An empty column is never a break.
- R3. A box holds no empty cell.
- R4. Boxes start at the left margin and pack rightward. Cells a page cannot use are whole columns at the right end, the same columns in all three page rows.
- R5. Identical modules stack in the same columns (ENV 1, 2, 3; LFO 1, 2, 3).
- R6. A grid of like items is one module: a table where the values are discrete or named, a matrix box where they are continuous.
- R7. A page that cannot fill two of its three rows with control modules is one table over all 16 cells and all three rows. No page is a few modules floating on bare plate.
- R8. Every window (library list, MOD list, save dialog) is a box on whole cells, with a gutter to every neighbour; a pop-up covers whole boxes, never part of one.
- R9. Both themes list the same modules with the same titles and members.

### 2.5 Synth page (walls x left..right, 1x)
Left eight columns are the sound path read downward; the right seven are the modulators.

| Row (box y) | Modules |
|---|---|
| top block (44..159) | PART 34..209 (key tops at y 70, 102, 134); display 214..809, y 62..141; DISPLAY 814..989: SIZE at x 842, DATA 902, VIEW 962, centre line 102 |
| row 0 (164..279) | OSC 1 34..269 (knobs at 62, 122, 182, 242); OSC 2 274..509; ENV 1 514..749; LFO 1 754..929 |
| row 1 (284..399) | MIXER 34..509 (eight knobs, 62..482); ENV 2 514..749; LFO 2 754..929 |
| row 2 (404..519) | FILTER 34..329 (five knobs); VOICE LFO 334..449; OUT 454..509; ENV 3 514..749; LFO 3 754..929 |
| row 3 (524..639) | PART SETUP 34..509; PAGE 514..749; SETUP 754..869; PROGRAM 874..989 |

The page has 45 knobs for 48 cells; the three spare cells are column 15 of rows 0-2 (R4). Module left walls on the page are now 34, 274, 514, 754 plus 334 and 454 in the filter row, and the 514 and 754 lines run from row 0 down through PAGE and SETUP in row 3.

The display is trimmed from 624 to 596 px by narrowing its dark surround 14 px a side; the 40 character cells (560 px) are untouched. That puts its edges on cells 3..12, level with the boxes below.

### 2.6 What each page needs, and what it gets

| Page | Needs | Under the rules |
|---|---|---|
| synth | separable modules, envelopes together | 2.5 |
| mod, mod-modifiers | slots as items, not three knob rows; no half-empty second page | One page. SLOTS table, three rows high, 14 lines = the 14 slots exactly (columns: number, SOURCE, DESTINATION, AMOUNT bar, value). MODIFIERS is a one-row table, 4 lines = the 4 modifiers. LIST and HALF keys go. |
| mod-list-source, -destination | a frame that belongs to the grid and does not touch live controls | A list window on whole cells (R8), beside the table rather than over it; group heads are bands, not 16 px breaks. |
| seq, seq-arp | steps as columns; row 0 leaves 448 px bare | Steps are one matrix box over cells 0-15 with a band per row (NOTE, VELOCITY, GATE). Row 0: LENGTH and ARPEGGIATOR packed from the left with a gutter, cells 3-7. Cells 8-15 of row 0 are still unassigned; the pixel theme has a third box in that half (x 325..630) and the hardware page should carry the same module (R9). |
| multi, multi-cards | one item per voice and per part; readable values; no triple VOICE 1..6 labels | One page: a three-row window with two stacked tables, VOICES (6 lines: part, card, output, pole mix, flavour, jumper) and PARTS (6 lines: channel, key low, key high, range bar), an inner band between them and one line for the keyboard scale: 6 + 1 + 6 + 1 = 14 lines. |
| library | window, tags and action keys sharing edges; titled keys | TAGS cells 0-14, row 0. List window cells 0-11, rows 1-2 (9 lines). BROWSE (UP, DOWN, position readout) cells 12-14 row 1; FILE (LOAD, INIT, RESCAN) cells 12-14 row 2. Column 15 spare on all three rows, as on the synth page. |
| options | 39 of 48 cells empty | R7: one settings table, double lines with the real keys and a description column in grey #7a7e85. Seven options, as the pixel theme has, fill it exactly; today's four fill 4 of 7. |
| extras | 34 of 48 cells empty, a rule over one key | R7: one settings table, 12 single lines (MASTER, SET ALL, ten additions), name, state plate, description. |
| view | nothing: only the display changes | unchanged |
| top block, row 3 | titles for all groups, same box | boxed as in 2.5; the right block gains the title DISPLAY |

### 2.7 Pixel theme
Keep its frames and bands. Bring three things into line with R9 and R4: the same module list as the hardware theme (envelopes and LFOs titled the same way in both), header boxes on the same edges as the row frames below, and leftover cells as whole columns rather than masked with print.

### 2.8 Other sizes
- 0.75x: 768 x 504. Cell 45 x 90, box 87 high, gutter 3, walls still 1 px. Within each 45 px cell: wall at px 1, sprite (36 px) at px 4..39, wall at px 42, so the box stays centred on the control. Band 11 px with a 5 px high title, 3 px above and below. Legends at about 4x5 px are the weak point, not the frames: the frame and band still read when the label does not, which the pixel theme already shows on a 640 px panel. The walls must be drawn at this size, not shrunk from the 1x picture.
- 1.5x: cell 90 x 180, walls 2 px, gutter 6. 2x: the 1x picture doubled.

### 2.9 If the width has to stay 1088
Same rules with a 64 x 120 cell: E(k) = 32 + 64k, walls at E + 2 and E - 3, everything vertical as above, display left at 624 px centred in cells 3..12 with 6 px each side.

## 3. What would break this proposal

1. The 60 px cell. Knob sprites are 12 px apart instead of 16, and a key plate of 9 characters (57 px) touches the walls. EXTRAS has 9-character plates today (H1 allowed 9); every legend must be audited to 8.
2. The display trim. If its surround is a fixed picture that cannot lose 14 px a side, the top block leaves the cell grid: display 200..823, side boxes 34..195 and 828..989, 14 px off the walls below.
3. The spare column on the synth page: 56 x 356 px of bare plate under VIEW. If the user reads it as a hole, the alternatives are to move it between the two halves as a 64 px channel (breaks R2) or to give OUT a real second control.
4. Wall contrast. #474a50 on #0a0b0d is about 2 : 1. On a dim screen at 0.75x the walls may fade and the grouping falls back on the band alone; a lighter wall (#7a7e85) competes with the knob rims.
5. Eighteen boxes on the synth page add 72 lines. If "dreary" was about emptiness and sameness rather than grouping, boxes alone will read as a cage; the cure there is hierarchy, which is another reviewer's angle.
6. SEQ row 0 keeps eight unassigned cells unless a real module is found for them. Layout cannot invent one.
7. R7 depends on MOD, MULTI, OPTIONS and EXTRAS becoming tables. If they stay knob grids, R6 still gives one box per matrix, but the four sparse pages stay sparse.
8. Every vertical position moves (centre lines 102, 222, 342, 462, 582 instead of 96, 224, 352, 480, 608), so hit testing and all reference pictures change at once, while another session is editing plugin\.
9. R9 changes the pixel theme, which the user did not complain about.

Rough composites used to check this by eye (not durable, scratch folder): C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r08-mock-synth-1024.png and C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r08-mock-synth-1024-075.png, made by C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r08-pages-mock1024.js from the current 1x synth picture.
