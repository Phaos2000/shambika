# Round 2, reviewer 09: hardware-synth precedent. Cross-examination

Read: D:\000 software projects\eureka-vst\docs\review\panel-layout\BRIEF.md, BRIEF-R2.md, all thirteen round-1 files and the sketches in D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\. Nothing in plugin\ was changed, nothing built, nothing committed. I drew nothing this round; every number below is arithmetic, not a measured picture.

The test I apply is the one from my round-1 file: what would a factory have printed on a black steel panel. Four habits of real panels decide most of the open choices:

1. A gap alone separates modules only when it is 1.5 to 2 times the gap between knobs. Where it is not, one printed line stands in the gap (Minimoog, Jupiter-8, minilogue).
2. A module title never has the weight of a knob legend. It sits in a band, is reversed, or is larger. The clearest model is the Roland Juno-106: one continuous coloured strip along the top of the row carries the section names, single thin vertical lines divide the sections, the body below is bare black, and there is no gutter between sections.
3. Printed lines are quieter than lettering.
4. The panel keeps a margin with screws in the corners. Nothing is printed to the edge of the metal.

## 1. The other proposals, broken

Ink numbers are the existing 16 inks (2 plate, 4 and 6 dark greys, 7 mid grey, 8 legend white, 12 lime). "Fails 1024" means wider than the user's 1024 x 728 screen at 1x.

| File | Grid and frame | Strongest flaw, in pixels | M58 (keep the art) | 1024 limit |
|---|---|---|---|---|
| r1-01-grid | 64 pitch; separate boxes inset 4 px, two ink 6 outlines 8 px apart; box 104 high; no band | The gutter (8 px) is smaller than the air inside the box (knob ink sits 7 px from the wall, 24 px from the next knob), so two faint lines 8 px apart read as one double line, not as a break; then one empty cell leaves a 72 px gap in the same row, nine times the declared gutter. The title has the same weight as a knob legend. | Display widened 624 to 632 changes the LCD: reject that part | Fits only by deleting the side margins: boxes at x 4..1019, 4 px sides against 24 px top and bottom, corner screws moved. A panel printed to its edge. Fail |
| r1-02-outlining | 64 pitch; shared walls in ink 7; box 80 high; title notched into the top line; everything lifted 16 px | The notched title is the desktop "group box" habit, not a panel habit, and it leaves the title at the weight of a legend. Moving ENV/LFO 1 and 3 two columns leaves holes at column 8 (row 1) and columns 7-8 (row 2): 64 and 128 px of nothing inside a row whose only declared break is a 1 px line. OUT becomes a one-knob box 64 px wide. | Passes (ink 7 only). Logo notched into a frame line crowds the logo: avoid | 1088. Fail. The author himself shows 60 px pitch breaks his top block (176 + 180 + 624 + 16 = 996 > 960) |
| r1-03-grouping | 64 pitch; two blocks with an 80 px empty column; white outlines at knob centre +/- 24; title above the box | White walls 4 px from knob ink and 3 px from a 7-letter legend; the white walls are the same ink and thickness as the white focus plate and key plates, so frame and control fuse. Lines louder than lettering is the opposite of habit 3. | Passes in letter (white exists), but adds about as much white as all the lettering | 1088, narrow variant unchecked. Fail |
| r1-04-width | 56 pitch, 1008 x 608; white outlines; four boxes per row | Knob discs end 16 px apart, sprites 8 px apart; FILTER's fifth knob sits 24 px off the column grid, so the proposal breaks its own grid on the first page. | New sprite set and a hand-drawn 4 x 5 font for 0.75x, LCD bezel cut from 16 to 8: reject | Fits |
| r1-05-hierarchy | 64 pitch; plate per module filled ink 4 with ink 6 outline; 12 px title bar, filled ink 6 for sound modules, open for modulators | The whole design rests on a 1.19:1 fill (ink 4 on ink 2). On a screen with crushed blacks the plate is not there and only a 2.2:1 hairline remains. The knob body drops from 1.37:1 to 1.15:1 against its ground, which flattens the one piece of art the user praised. Regrouping by family leaves a 184 x 96 px hole (columns 12-14, row 2) and splits ENV n from LFO n, which the engine stores as one record. Top block and row 3 get no frame: two systems. | Uses existing inks, but knobs on grey cards change the look: borderline | 1088; plates would run 4..1020 into the screws. Fail |
| r1-06-type | 64 pitch, strip per row 112 high, shared lines, white inverse title tab | The white tab is the same mark as the white key plate and focus plate, so the panel gains a third white rectangle that is not a control: about 20 more white plates on the synth page. 16 px between strips with 112 px strips: rows touch, the panel becomes one ruled sheet. | Focus in lime with a lime underline: reject. 0.75x with new 36 px knob, 24 x 12 key, LED and logo sprites: reject | 1088 at 1x. Fail. Its 48 px layout needs the rejected sprites |
| r1-07-vertical | 64 pitch, margin 36; separate boxes 104 high; 8 px gutters across and down; ink 7; title inside, no band | Gutter (8 px) smaller than the inner air (10-13 px) and a third of the knob gap: by habit 1 it cannot read as a break, and two ink 7 lines 8 px apart are a pinstripe at every joint. Row centres land on 232, 344, 456, 584: row pitch 112 then 128, and half-unit positions. Title at legend weight. | Logo moved and its rule removed: the rule is part of the nameplate, keep it | 1088. Fail ("pitch 60, boxes +/- 26" is stated, not worked) |
| r1-08-pages | 60 x 120 cells, 1024 x 672; boxes 116 high; 4 px gutters both ways; ink 6 walls at cell line +2 and -3; band in ink 4 | The 4 px gutter: two 2.2:1 walls with 4 px of plate between them at every joint, across and down, while knob ink sits 6 px from a wall and 20 px from its neighbour. Rows are separated by the same 4 px as modules, so a row no longer reads as a row; the page is a tiled sheet. The band in ink 4 is 1.19:1: the title gets no real weight. Every vertical position moves (row pitch 128 to 120) for no gain in height. | Passes. Display trim is code, not a sprite (see below) | Fits. The only complete proposal that does |
| r1-10-redteam | 64 pitch; filled "pads" in ink 4, 90 high, 11 px title band in ink 6, no lines; 16 px channels across, 38 down | Same 1.19:1 dependence as r1-05, with no outline to fall back on. The channel across is 16 px inside a row but 80 px at the centre of rows 1 and 2. The user asked for outlined modules; this gives areas. | Passes | 1088. Fail (author says so) |
| r1-11-mod-matrix | One page: 14-line table x 40..792, 24 px lines; eight pots in columns 12-15 | Sized for 1088: the table is 752 px and needs 768. On 60 px cells twelve columns give 720 px, so the 256 px bar or the 232 px note cell must give up 32 px (the longest note is 143 px, so the note cell can). Two selection marks at once (white outline on the line, white plate on the cell). Arrow keys move a cursor here but step a value everywhere else on the panel. | Passes: no new sprite, ink or font | As drawn, fail; converts cleanly |
| r1-12-sparse-pages | 60 px square lattice, 1024 x 664; frames ink 6 with 12 px ink 6 band; 4 px gutter; 30 px table lines; LCD-coloured "glass" tables | 30 px lines give 11 lines in three rows, so the 14 modulation routes do not fit one page. 664 high is 41.5 units. Knob disc 8 px from the frame, 20 px from the next disc. Same 4 px double wall as r1-08. | Tables in LCD inks with lime text on every page are a new look: reject | Fits |
| r1-13-multi-seq | 15 columns at 64 px, x 40..984; old white rule as header; 24 px lines; SEQ with no knobs | Fifteen columns cannot hold row 3 (8 knobs + 8 keys = 16 cells) or a 16-step row, so MULTI and SEQ would sit on a different grid from every other page: two grids, which is the complaint we were asked to fix. A step sequencer without sixteen knobs throws away both the sprite the user loves and the most recognisable sequencer form there is. A second cursor mark (white frame plus ink 5 line fill) competes with r1-11's. | Passes | Fits |

Against the round-1 agreement itself:

- "A 1 px mid-grey outline around every module" is not enough on its own. An outline groups; it does not give the title weight. Every outline-only sketch (the A and B "grey-lift" pictures, r06) still reads as 60 equal small labels inside thin wire. The band is the part that fixes "dreary".
- "Gutters from 4 to 32 px": every value from 4 to 16 px across is wrong for a knob gap of 20-24 px. It is too small to read as a gap and large enough to make a double line. The honest choices are no gutter (one shared line) or a gutter of at least 32 px. Across there is no room for 32; down there is.
- "Move ENV/LFO 1 and 3 one or two columns" lines up edges by making holes. Stacking the three ENV and three LFO modules (r1-08) lines up the edges with no hole inside a row.
- "Tables for SEQ" goes too far. Tables are right for chosen-from-a-list values (MOD, MULTI). Step values are continuous and belong on sixteen knobs.

## 2. Decisions

**Grid: 1024 x 672 at 1x, sixteen cells of 60 px, 32 px side margins, row pitch kept at 128.**
Cell lines at x = 32 + 60k (32, 92 ... 992). Control centres at x = 62 + 60c. Rows at centre y = 216 + 128r (today's rows moved up 8 px).
Reason: it is the only width that keeps all of these: sixteen columns (row 3 and the sequencer need them), a margin with corner screws (habit 4), and 56 px left for the host's window frame. r1-06 showed the lettering needs only 48 px per cell; at 60 a 7-letter legend still has 19 px to its neighbour. The cost is the knob gap falling from 24 to 20 px and sprites standing 12 px apart. Rejected: 64 px with the margins deleted (r1-01, my own round-1 fallback), 56 px (r1-04), fifteen columns (r1-13), 120 px row pitch (r1-08: moves everything, gains nothing).

**Gutter across: none. One shared 1 px wall on the cell line.** Knob ink ends 9-10 px from it on each side, so the line stands in the middle of the 20 px knob gap, exactly as a printed divider does. This also gives an 8-letter key plate (51 px) 4 px to each wall; a double wall would leave 2.

**Gutter down: 32 px of bare plate between row boxes.** 32 is 1.6 times the 20 px knob gap, so rows separate by gap alone (habit 1), and the page does not turn into a tiled sheet. Row box 96 high + 32 = 128, the existing pitch.

**Outline plus band; no tint.** Outline 1 px in ink 7 (4.8:1; r1-02's shrunken mock-ups show ink 7 survives and ink 6 does not). Title band filled ink 6 (2.2:1 against the plate, white lettering on it 8.2:1), 16 px high counting the outline row, so it is exactly one unit. Body is bare plate: knobs stay on black, where the art was drawn to sit. No ink 4 fill anywhere; 1.19:1 is not something to build on. The white section rules of today are removed; white is left to lettering, plates and pointers.

**Title: inside the band, white, left-aligned 6 px from the left wall** (= first knob centre minus 24), text rows 5..11 of the band. Rejected: notched into the line (r1-02), white tab (r1-06), above the box (r1-03), inside with no band (r1-01, r1-07).

**Table lines: 24 px, with column heads printed in the band.** Box heights are 96, 224 or 352 (one, two or three rows). After the 16 px band that leaves 80, 208, 336 px = 3, 8 and 14 lines. Fourteen is the number of modulation routes; that coincidence is the reason to prefer 24 over 30 (11 lines) and over 16 (too small for the 18 px key sprite and for clicking). The library's name list is a browse list, not an edit table, and may keep a 16 px (one unit) line.

**One cursor mark on every page: the existing white plate with dark lettering**, meaning "DATA edits this". No line outline, no line fill, no lime.

**0.75x: not offered.** The size is stored as an integer count of halves, clamped 2..4 (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp line 177 today, cited as 134 in the brief; the window size is derived from it at lines 254-257, cited as 258). 0.75 is one and a half halves and cannot be stored without changing the unit and migrating saved settings. Drawing it natively needs a third sprite set and a smaller font (M58 forbids both). Resampling 1x leaves the 16 inks and r1-06's test shows FILTER, CUTOFF, RESO and MODE become unreadable. With 1x at 1024 x 672 there is no need for it. The SIZE key should offer only the drawn sizes that fit the screen it is on; on a 1024 x 728 screen that is 1x alone (1.5x is 1536 x 1008).

## 3. The one design I would accept

Changes from my own round-1 file: 60 px cells instead of 64; band in ink 6 instead of ink 4; r1-08's synth arrangement instead of "no knob moves"; everything 8 px higher.

### Frame, every page

- Panel 1024 x 672. Margins 32 left and right, 24 top and bottom. Corner screws unchanged (16 x 16, 8 px from the edges). The two mid-edge screws are removed.
- Vertical bands, top to bottom: top block y 24..135 (112 high); row boxes y 168..263, 296..391, 424..519, 552..647 (96 high each); 32 px bare plate between each. 24 + 112 + 32 + 4 x 96 + 3 x 32 + 24 = 672.
- A module is a rectangle from cell line to cell line, row-box top to row-box bottom. 1 px ink 7 outline; neighbours in a row share the wall. Rows 1..15 of the box are the ink 6 band with the title. The walls run through the band.
- Inside a row box with top y0: band y0+1..y0+15; knob ink y0+28..y0+67 (12 px under the band); legend y0+80..y0+86; key and focus plates y0+78..y0+88; floor line y0+95 (6-8 px under the lettering).
- A module that spans rows is one outline from the first row's top to the last row's bottom (224 or 352 high) with a band at each row's normal position.
- Plates are capped at 8 characters (51 px). The 9-character captions on EXTRAS are reworded.

### Top block (y 24..135)

- PART: box x 32..212 (cells 0-2), band titled PART, key rows at y 48..65, 80..97, 112..129.
- Display: x 212..811 (cells 3-12), y 48..127, no outline of its own; its bezel is its frame, and it lines up with the bodies of its neighbours (8 px under their band line, 8 px above their floor). It is drawn by code as filled rectangles (drawLcd, HardwarePanelView.cpp lines 681-698), so narrowing it from 624 to 600 px redraws no sprite: the 16 px bezel and the 40 character cells stay, and the dark air at each end of the glass falls from about 16 px to about 4.
- Right block: box x 812..992 (cells 13-15). The logo is the nameplate in place of a band: x 821..982, y 28..51, its white rule kept at y 56. DATA knob at cell 14 (x 902), centre y 88; keys in cells 13 and 15.

### SYNTH page (r1-08's arrangement on these lines)

- Left eight cells are the sound path, read downward as on a Prophet or Jupiter: row 0 OSC 1 (cells 0-3, walls 32, 272) and OSC 2 (4-7, walls 272, 512); row 1 MIXER (0-7); row 2 FILTER (0-4, walls 32, 332), VOICE LFO (5-6, to 452), OUT (7, to 512).
- Right: ENV 1, 2, 3 as one tall box, cells 8-11 (walls 512, 752, y 168..519), a band per row. LFO 1, 2, 3 as one tall box, cells 12-14 (walls 752, 932). ENV n stays beside LFO n.
- Cell 15, rows 0-2: bare plate. It is the one declared spare column.
- Row 3: PART SETUP cells 0-7 (32..512), PAGE 8-11 (512..752), SETUP 12-13 (752..872), PROGRAM 14-15 (872..992).
- Walls at 512 and 752 run from row 0 to row 3. Every module edge on the page is one of 32, 272, 332, 452, 512, 752, 872, 932, 992.

### Other pages

- MOD (r1-11's single page): routes table in one three-row box, cells 0-11 (x 32..752, y 168..519), heads in the band, 14 lines of 24 px from y 184; the note column gives up 32 px. Right: MODULATION box cells 12-15, row 0, four knobs; MODIFIER box cells 12-15, rows 1-2, four knobs on row 1 and a four-line table at y 424..519 with its heads in a band at y 408..423. Table cells sit in the existing recessed list-window style with white print.
- MULTI (r1-13's content, in this frame): one three-row box, cells 0-15: band, six voice lines (y 184..327), band, six part lines (y 344..487), then a 32 px foot holding the keyboard strip, 128 notes at 4 px from x 452 (cell line 7) to 964, with each part's range bar in its line above the strip. 16 + 144 + 16 + 144 + 32 = 352.
- SEQ: one three-row box, cells 0-15, a band per row, sixteen knobs per row on the sixteen cell centres; the legend under each step knob prints the step's value (note name or number) in place of 1..16; gates as LEDs.
- OPTIONS and EXTRAS: full-width boxes of key lines at 24 px: LED, key, caption plate, then the existing description text in ink 7. Printed explanation on the panel is authentic (DX7, Poly-800 charts). Order of fill is r1-12's: controls, then their readout, then print that explains them. No control is stretched or invented to fill space.
- LIBRARY: the existing list window fitted between x 32 and 992 in a three-row box. Save: a page built on the LIBRARY frame instead of the grey system window (HardwarePanelView.cpp line 1740 today).

### What still worries me

1. Nothing here is rendered. The 20 px knob gap, 12 px between sprites, and a focus plate 7 px from a wall must be looked at before anyone commits to 60 px.
2. The display trim. Four pixels of air at each end of the glass may look cramped. If it does, the fallback is the untouched 624 px display at x 200..823 with side boxes 168 px wide, which puts two top-block walls 12 px off the cell lines and leaves the logo 2-3 px from its walls.
3. The band is a long ink 6 strip (480 px over OSC 1 and OSC 2 together). It is the Juno-106 strip, but r1-02 and r1-10 are right that it can read as a table header or a long key. The ink 7 walls through it are the only thing preventing that.
4. Spare cell 15 leaves a 60 x 352 px notch under the right block. It is honest, but it is a notch.
5. FILTER (row 2) is not level with ENV 2 (row 1), although the engine wires them together.
6. The top block is 112 high and holds a nameplate instead of a band: one exception to "one box".
7. Every x position changes: hit areas, the mod list and library windows, reference pictures. Frames must be painted only, not added as controls (r1-10, point F5).
8. Arrow keys must mean one thing on every page before tables ship (r1-10, point F10).
9. The pixel theme must list the same modules in the same order, or the two themes drift apart.
