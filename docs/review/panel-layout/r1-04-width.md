# r1-04: width and size budget (hardware panel)

Reviewer 04, read-only. All numbers are 1x pixels unless a size is named. Sources:
- code: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp and HardwarePanelView.h, D:\000 software projects\eureka-vst\plugin\source\PluginEditor.cpp
- pictures: D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png (1088 x 672), D:\000 software projects\eureka-vst\docs\review\panel-layout\user-screenshot-panel.png (1006 x 299)
- sprites: D:\000 software projects\eureka-vst\plugin\resources\hardware\ (knob 48 x 48, key 32 x 18, LED 8 x 8, screw 16 x 16, logo 162 x 24)

Words used: a "slot" is one knob place; a "box" is the outline round one module; a "cell" is a box of four slots.

## 1. Findings, ranked

### F1 (high). The panel is 64 px wider than the screen, and nothing in the code checks
- Panel 1088 (HardwarePanelView.h:45); usable screen 1024. Over by 64 px (5.9 %).
- The user's capture shows header rules at x 11-250, 267-506, 523-1004 on its first row; the real panel has them at 40-279, 296-535, 552-1047 (synth-1x.png, y 192). The offset is 29, so the capture shows panel x 29..1034. The last 53 px (1035..1087) are off the screen: CRUSH's knob sprite is 1000..1048 and its label 1010..1038.
- Today's budget: 16 knobs x 48 = 768, 15 gaps x 16 = 240, content 1008, two margins of 40 = 80. Total 1088. The content alone (1008) would fit; the margins are what push it over.
- `preferredSize()` returns width x halves / 2 (HardwarePanelView.cpp:211-214) and `fitToView()` simply sets that size (PluginEditor.cpp:66-73). No look at the display.
- 1.5x is 1632 x 1008 and 2x is 2176 x 1344: neither fits 1024 x 728 in either direction. Only the planned 0.75x (816 x 504) fits, and it costs the lettering (F6).

### F2 (high). The SIZE key walks itself off the screen
- SIZE sits at x 880..912 (HardwarePanelView.cpp:821-822) and cycles 1x, 1.5x, 2x. One press on a 1024 screen moves it to x 1320..1368, the next to 1760..1824. Both are off-screen, and it takes two more presses to get back.
- The other way back, the OPTIONS key, is at column 12 (x 816..848), which is at 1224..1272 after one press: also off-screen. The user has to drag the host window left to recover.

### F3 (high). The gap between modules equals the gap between knobs, and the grid has no width left to change that
- Knob sprite to knob sprite: 16 px inside a module and 16 px across a module boundary (rule ends 279 / 296, 535 / 552 in synth-1x.png). Ratio 1 : 1.
- Measured on the drawn knob discs (40 px wide inside the 48 px sprite: 44-83, 108-147, 172-211, 236-275, 300-...; synth-1x.png y 224): 24 px between discs everywhere, inside or across.
- So the page reads as 45 identical knobs on one lattice; only a 16 px break in a 1 px rule says where a module ends.
- Cost of widening only the module gaps at the present 64 px pitch (each boundary widened from 16 to G costs G - 16):

| gap between modules | boundaries per row | content width | margins left in 1088 | fits 1024 |
|---|---|---|---|---|
| 16 (today) | any | 1008 | 40 | only with margins 8 and no window border |
| 32 | 3 (four modules) | 1056 | 16 | no |
| 32 | 4 (row 2 today has five modules) | 1072 | 8 | no |
| 48 | 3 | 1104 | none | no |

  So "32 between modules, 16 between knobs" does fit inside 1088, but only by spending the margins, it is only 2 : 1 (1.67 : 1 measured on the discs: 40 against 24), and it is still cut off on the user's screen. Width for real gutters has to come from the knob pitch, not from the margins.

### F4 (medium). Rows split at two different places and end at two different right edges
- Rows 0 and 3 have their middle break at x 536..552 (the panel centre is 544). Rows 1 and 2 have a break at 472..488, one column to the left, and nothing at the centre (synth-1x.png: y 320 rules 40-343, 360-471, 488-727, 744-919; y 448 rules 40-279, 296-471, 488-727, 744-919, 936-1047).
- Row 1 ends at x 919; rows 0, 2 and 3 end at 1047: 128 px ragged.
- OUT is a 112 px rule (936-1047) over one knob (936-983). Its GAIN is fetched with `parameter (kOutputGainId)` (HardwarePanelView.cpp:926-927), not `partParameter`: it belongs to the whole plug-in, yet it sits among the controls of one part.

### F5 (medium). 672 high leaves 56 px for the host's own window frame
- 728 - 672 = 56. A Windows 10 title bar is 31 px; most hosts add a toolbar strip (preset bar, bypass) of 25 to 60 px. The bottom row with the PAGE keys is the first thing lost.
- There is slack to give back: 47 px of nothing between each label line and the next title (brief, geometry section), three times down the page.

### F6 (medium). What 0.75x and 1.5x do to the present grid
- 1.5x: every dimension that is a multiple of 2 scales exactly. The odd ones go through `q()` with round-half-to-even (HardwarePanelView.h:65): the 3 px title gap becomes 4, not 5. Works, because 1.5x is drawn natively with its own sprites and its own 8 x 10 font (HardwarePanelView.cpp:216-254).
- 0.75x: a dimension is exact only if it is a multiple of 4 at 1x. Unit 16 -> 12, knob 48 -> 36, pitch 64 -> 48, key width 32 -> 24: fine. Not fine: key height 18 -> 13.5, the 2 px plate padding -> 1.5, the 3 px title gap -> 2.25, the 1 px rule (stays 1 px, so relatively a third heavier), and the font: 5 x 7 has no three-quarter form (3.75 x 5.25). It needs a hand-drawn 4 x 5 letter set (5 px advance); M, N and W are weak at 4 wide.
- If the 5 x 7 font were simply kept at 0.75x: a 7-letter label (SUSTAIN, RELEASE, BALANCE) is 41 px on a 48 px pitch, leaving 7 px, and one space is 6 px. Neighbouring labels would read as one word.
- The display: 40 characters take 39 x 14 + 10 = 556 px with 2 px dots (HardwarePanelView.cpp:694). At 0.75x the window is 468 px, so 2 px dots do not fit and 1.5 px dots do not exist. The display has to drop to 1 px dots (40 characters about 278 px wide) in a window that is far wider than its text. This is true for any layout.
- A plain shrink of the 1x picture (keep 3 pixels of every 4), or a fit-to-screen factor such as 1024 / 1088 = 0.941 (drop one pixel column in 17), deletes whole 1 px rules and letter stems at random. So 0.75x must be a third natively drawn size (third sprite set, third font, every `big ? a : b` in `loadGeometry()` gaining a third value), and fit-to-screen must mean "choose the largest drawn size that fits", never a free factor.

### F7 (low). Equal-width or content-sized modules: the counts decide it
- Slots per module: OSC 1 4, OSC 2 4, MIXER 8, FILTER 5, VOICE LFO 2, ENV 4 (three times), LFO 3 (three times), OUT 1, PART SETUP 8, PAGE 4, SETUP 2, PROGRAM 2. SEQ is 16 steps per row; MOD is 14 slots.
- Ten of the fifteen are 4 or 8; the LFOs are 3. Four equal cells of four suit almost everything. The misfits are FILTER (5), VOICE LFO (2) and OUT (1).
- Pure content sizing gives a different right edge on every row (that is F4). Pure equal cells cannot hold FILTER. The proposal below uses one law that allows both.

### Why the earlier rounds left this standing
D:\000 software projects\eureka-vst\docs\review\eurythmy\r03-grid-hardware.md lists "Left and right content margins: 40 px both sides" and "Section gutters: 16 px between every pair of adjacent sections on every page" under "Checked and holding (no finding)". The earlier rounds asked whether every part sits on the 16 px lattice, and it does. They never asked whether a module gap equal to the knob gap can be seen as a boundary, and no file in D:\000 software projects\eureka-vst\docs\review\eurythmy\ or D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md mentions the 1024 px screen at all. A grid can be perfectly regular and still say nothing about grouping; the fixes of those rounds (rule y, plate lines, the OUT rule) polished a lattice that had no room for groups.

## 2. Proposal: a 1008 x 608 panel, 8 px unit, four boxes per row

### The grid
| quantity | today | proposed | 0.75x | 1.5x |
|---|---|---|---|---|
| unit | 16 | 8 | 6 | 12 |
| panel | 1088 x 672 | 1008 x 608 (126 x 76 units) | 756 x 456 | 1512 x 912 |
| knob sprite | 48 | 48 (unchanged art) | 36 | 72 |
| knob pitch inside a box | 64 | 56 | 42 | 84 |
| sprite gap inside a box | 16 | 8 | 6 | 12 |
| box padding, each side | none | 8 | 6 | 12 |
| gap between boxes, across and down | 16 / none | 16 | 12 | 24 |
| side margin | 40 | 16 | 12 | 24 |
| top and bottom strip (carries the screws) | 8 px screws in a 23-38 px margin | 24 | 18 | 36 |
| row pitch | 128 | 112 | 84 | 168 |

Every proposed number is a multiple of 8, so it is exact at 0.75x and 1.5x. 2x stays the doubled 1x picture: 2016 x 1216.

On a 1024 x 728 screen the 1x panel leaves 16 px of width for the host window's borders and 120 px of height for its title bar and toolbar. 1.5x (1512 x 912) fits a 1600-wide or 1920 x 1080 screen; today's 1632 does not fit 1600.

### The one law for widths
- A box for n slots is 56n + 8 wide: 64, 120, 176, 232, 288, 344 for n = 1..6.
- Every row holds 16 slots in exactly four boxes, 16 px apart. Any four boxes that add up to 16 slots fill 4 x 8 + 16 x 56 + 3 x 16 = 976 = 1008 - 2 x 16 exactly. Both edges are always x 16 and x 992.
- Any two boxes that add up to 8 slots fill 480, so every row has its middle gap at x 496..512, on the panel centre 504.
- A module of 8 (MIXER, PART SETUP, a SEQ lane) is one box across two cells, 480 wide. Its knobs keep the cell positions, so there is a 32 px pause after the fourth knob and no line there.
- Knob centre for a slot: x = 48 + 56 x slot + 24 x (number of cell or box boundaries to its left). In units: 6 + 7 x slot + 3 x boundaries.
- Result: sprite to sprite is 8 px inside a box and 32 px across two boxes (4 : 1). On the drawn discs: 16 inside, 40 across (2.5 : 1), with two outlines in between.

Standard cells (pixel columns, right edge exclusive) and knob centres:

| cell | box x | knob centres |
|---|---|---|
| 1 | 16..248 | 48, 104, 160, 216 |
| 2 | 264..496 | 296, 352, 408, 464 |
| 3 | 512..744 | 544, 600, 656, 712 |
| 4 | 760..992 | 792, 848, 904, 960 |

Old to new knob centres, standard cells: 64, 128, 192, 256, 320, 384, 448, 512, 576, 640, 704, 768, 832, 896, 960, 1024 become 48, 104, 160, 216, 296, 352, 408, 464, 544, 600, 656, 712, 792, 848, 904, 960.

### How a module is marked
An outlined box, as the user suggested: a 1 px line in the ink of today's rule, square corners, on the outermost pixel ring of the box. Today's rule stays where it is and becomes the floor of a 16 px title band, running the full inner width of the box. No tints, no new colours. The argument for the outline from the width side: it is the only marking that costs no width beyond the 8 px padding, and it stays 1 px at every size.

Inside one box, measured from the row's knob centre line y = R:
- box top R - 48, title text top R - 42 (unchanged), rule R - 32 (unchanged), knob R - 24..R + 24, label top R + 32 (unchanged), label bottom R + 39, box bottom R + 48. Box height 96.
- title text starts 8 px inside the box's left edge.

### Rows (y)
| part | box y | centre line |
|---|---|---|
| top block (PART, display, right block) | 24..136 | 88 (was 96) |
| page row 0 | 152..248 | 200 (was 224) |
| page row 1 | 264..360 | 312 (was 352) |
| page row 2 | 376..472 | 424 (was 480) |
| row 3 (fixed) | 488..584 | 536 (was 608) |

In units: centre line of row r = (25 + 14r) x 8; top block centre 11 x 8. The gap between boxes is 16 across and 16 down. The 47 px dead band between a label and the next title (F5) becomes 9 px of padding, a line, the 16 px gap, a line and 6 px.

### Top block
- PART box x 16..192 (a three-slot box, 176 wide, the same width as today's 40..216). Rule at y 40, keys in the band y 48..128. Content starts at x 24; the second column's offset goes from 96 to 88 (HardwarePanelView.cpp:792) so the two pairs (65 px each) end at 177, inside the box.
- Display x 208..800, y 48..128: 592 x 80 (was 624 x 80 at 232..856). The inner bezel goes from 16 to 8 (HardwarePanelView.cpp:637), so the glass is 576 x 64 and the 556 px of characters keep 10 px each side (today 18). Characters and dots unchanged.
- Right box x 816..992 (three slots). Logo at x 824, y 32..56 (it is 160 px of ink in a 162 px sprite, so it ends at 984, the inner edge). Controls on slots 848, 904, 960, centre y 88: GAIN knob, DATA knob, VIEW key.
- OUT GAIN moves here from page row 2 and takes the place of the SIZE key. Reasons: it is a whole-plug-in control like DATA and VIEW (F4); the SIZE key is the trap of F2, is "not on the hardware" by its own note (HardwarePanelView.cpp:822), and the three size keys already exist on the OPTIONS page (HardwarePanelView.cpp:1132-1170), which gains a fourth key, 0.75X, making a full cell of four.
- Size rule to go with it: never offer or restore a size wider or taller than the display's usable area; fit-to-screen picks the largest of the drawn sizes that fits.
- Screws keep their sprite: corners at x 4..20 and 988..1004, y 4..20 and 588..604, in the 24 px strips, 4 px clear of every box. The two middle screws go to x 496..512, exactly the middle gap of every row.

### Synth page
| row | cell 1 | cell 2 | cell 3 | cell 4 |
|---|---|---|---|---|
| 0 | OSC 1 (4) | OSC 2 (4) | MIXER, one box 512..992 (4 + 4) | |
| 1 | FILTER, 5 slots, box 16..304, knobs 48, 104, 160, 216, 272 | VOICE LFO, 3 slots, box 320..496, knobs 352, 408, slot 464 empty | ENV 1 (4) | LFO 1 (3 knobs 792, 848, 904; slot 960 empty) |
| 2 | ENV 2 (4) | LFO 2 (3 knobs 296, 352, 408; slot 464 empty) | ENV 3 (4) | LFO 3 (3 knobs; slot 960 empty) |
| 3 | PART SETUP, one box 16..496 (4 + 4) | | PAGE (4) | OPTIONS 792, EXTRAS 848, LIBRARY 904, SAVE 960 in one box 760..992 |

- MIXER order: put the pause on a real boundary. The Ambika's own mixer page is two lines of four, as I recall its manual (to be checked): mix, noise, sub, sub wave, then cross-modulation type, amount, fuzz, crush. So: BALANCE NOISE SUB LVL SUB, pause, XMOD AMOUNT FUZZ CRUSH.
- Row 3, cell 4: two boxes of two slots are 120 + 16 + 120 = 256 and do not fit a 232 cell, so SETUP and PROGRAM share one box with two titles in its title band: SETUP from x 768, PROGRAM from x 880 (the left edge of the third slot).
- Rows 1 and 2 now end at 992 like rows 0 and 3. Every row has the middle gap at 496..512. The column of ENV and LFO boxes in cells 3 and 4 lines up down rows 1 and 2, and under the two halves of MIXER.
- Known blemish, kept from today: FILTER's fifth knob (272) and VOICE LFO's knobs sit 24 px off the cell-2 positions below them, the price of a 5 + 3 row.

### Other pages (width only)
- SEQ: 16 steps fall into four beats of four with a 32 px pause between beats, in one full-width box per lane (16..992). An improvement that costs nothing.
- MOD as a list (the widened brief): two boxes of 480, seven slots each. Inner width 464 px = 77 letters of the 5 x 7 font. A line of "slot number, source, arrow, destination, value" needs about 38 letters (228 px), leaving 236 px for an amount bar (126 px gives 2 px per step either side of zero for a range of 63). At 0.75x: inner width 348, text 190, bar 126 at 1 px per step. It fits at every size.
- MULTI as two tables (voices; parts): two boxes of 480, six lines each. Same budget as MOD.
- OPTIONS: its four groups become the four cells of row 0: THEME, SIZE (0.75X 1X 1.5X 2X), OVERSAMPLING, SMR4 JUMPER, edge to edge at 16..992 instead of four small groups at the top left. What fills rows 1 and 2 is not a width question.
- EXTRAS: its ten keys on slots of rows 0 and 1, same cells.
- LIBRARY: 15 tag keys on slots 0..14 of row 0; the list is one box across cells 1 to 3 (16..744, rows 1 and 2, y 264..472); ACTIONS is cell 4 (760..992) over the same two rows, so list, tags and actions share edges.

### Lettering at the new pitch
- 1x: a 7-letter knob label is 41 px on 56: 15 px between neighbours (today 23). An 8-letter key plate (HARDWARE, OWN OUTS, OUT GAIN, 4P MODES; D:\000 software projects\eureka-vst\plugin\source\PageModel.h:94, D:\000 software projects\eureka-vst\plugin\source\Extras.cpp:12-39) is 47 + 4 = 51 on 56: 5 px between two such neighbours. The check at HardwarePanelView.cpp:553 becomes "plate no wider than 54", which allows 8 letters and refuses 9 (57).
- 1.5x: 8 x 10 font, 9 px advance: 7 letters = 62 on 84. Fine.
- 0.75x: needs the 4 x 5 font. 7 letters = 34 on 42: 8 px between neighbours. With the 5 x 7 font it would be 41 on 42: unusable, so the small font is a condition of the 0.75x size, not an option. Two neighbouring 8-letter key plates would be 41 on 42, 1 px apart: either no two neighbouring keys both carry 8 letters, or key labels are capped at 7 (OWN OUTS -> OUTS, OUT GAIN -> GAIN, 4P MODES -> 4P MODE).
- 0.75x display: window 444 x 60, bezel 6, glass 432 x 48; 1 px dots, 40 characters 278 px wide, centred. The letters are then the same size as the 1x panel lettering (5 x 7), so they read, but the glass is a third empty either side.

### What has to move, in one list
1. Panel size constants 1088 x 672 -> 1008 x 608 (HardwarePanelView.h:45); unit 16 -> 8 with all multipliers doubled or re-stated.
2. `colX` -> 48 + 56 x slot + 24 x boundaries; `rowY` -> 200 + 112r; display centre 96 -> 88 (HardwarePanelView.h:66-68).
3. `section()` draws a box (x from knob centre - 32 to knob centre + 32 of its first and last slot; y R - 48..R + 48) instead of a rule (HardwarePanelView.cpp:424-442).
4. Display 232..856 -> 208..800, bezel 16 -> 8.
5. PART block x 40 -> 24, second column offset 96 -> 88, boxed 16..192.
6. Right block 872..1048 -> boxed 816..992; logo x 872 -> 824; SIZE key removed; GAIN knob in its place.
7. Synth page: OUT section deleted; VOICE LFO box widened to three slots; MIXER reordered into two fours; rows 1 and 2 otherwise unchanged in order.
8. Row 3: SETUP and PROGRAM merged into one box with two titles.
9. Screws: corners to 4 px from the edges; middle screws to x 496.
10. OPTIONS gains a 0.75X key; the size logic refuses sizes larger than the display.
11. For 0.75x: a third sprite set (knob 36, key 24 x 12 or 24 x 14, LED 6, screw 12, logo about 122 x 18), a 4 x 5 font, a 1 px-dot display.

### Rejected alternative
Keep 1088 and the 64 px pitch, widen each module gap to 32, cut the margins to 16 (four modules per row). It is the smallest change, but the ratio is only 2 : 1, a row of five modules leaves 8 px margins, and on the user's screen it is still cut off at 1x, which forces them to 0.75x and its small lettering for everyday use.

## 3. What would break this proposal
- A host whose window frame takes more than 16 px of width (a side list of effects beside the plug-in, thick borders). Then even 1008 is cut and the user is back on 0.75x. I measured the screen budget, not any host.
- Knobs 8 px apart (16 px between discs, was 24) may feel crowded to drag, and the hit areas now nearly touch. If so, the fallback is pitch 60, padding 4, panel 1040: over the screen again. There is no middle setting that fits.
- The 5 + 3 row breaks the column alignment of cell 2 by 24 px. If a second 5-slot module ever arrives, rows stop lining up at all.
- Any future row with five modules, or any key label of 9 letters, does not fit the law.
- The empty fourth slot in each LFO box (56 px, three times) and the empty third slot in VOICE LFO are visible holes; the outline makes them read as "a box with one place free", but they are still 4 empty slots.
- The right block has room for exactly three controls. If SIZE must stay on the top block, GAIN has no home and OUT returns as a fifth box that the row cannot hold.
- The MIXER order rests on my memory of the Ambika's mixer page; if it is wrong the pause falls between unrelated knobs.
- Shrinking the bezel to 8 px changes the look of the display the user likes; keeping 16 leaves the characters 2 px from the bezel, which is worse.
- 0.75x depends on a 4 x 5 font and a third sprite set that do not exist yet; until they do, this panel has exactly one size that fits the user's screen (1x), which is one more than today.
- Another session is editing D:\000 software projects\eureka-vst\plugin\ now; line numbers and the geometry may have changed since I read them.
