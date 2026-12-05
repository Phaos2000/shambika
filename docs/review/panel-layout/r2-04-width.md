# Round 2, reviewer 04: width and size budget

Scope: cross-examination of the round-1 files in D:\000 software projects\eureka-vst\docs\review\panel-layout\ against the user's constraint M58 (keep the sprites, display, fonts, logo, 16 inks and look; change only layout and controls) and the 1024 px limit. Nothing in D:\000 software projects\eureka-vst\plugin\ was changed. Nothing here was drawn or built; every number is arithmetic on the current geometry and on what the round-1 files state.

## 1. What the round-1 agreement hides

**a. No competing grid changes the spacing the user complained about.** Round 1 named the cause as "the break between modules equals the gap between knobs". Every proposal that keeps one uniform knob pitch leaves exactly that in place and adds a line:

| Proposal | Knob discs inside a module | Knob discs across a module boundary |
|---|---|---|
| r1-01 (64 pitch, boxes inset 4) | 24 px | 7 + 1 + 8 + 1 + 7 = 24 px |
| r1-02, r1-09 (64 pitch, shared wall) | 24 px | 24 px |
| r1-03, r1-05, r1-07, r1-10 (64 pitch) | 24 px | 24 px |
| r1-08, r1-12 (60 pitch, 4 px gutter) | 20 px | 20 px |
| r1-04, mine (56 pitch, 16 px gutter) | 16 px | 12 + 16 + 12 = 40 px |

A line between equal gaps is a legitimate convention (r1-09 says so from precedent), but it answers "outline each module", not "the spacing is weird and incoherent". Only a grid in which the boundary costs real pixels does both.

**b. "1024 or less" was agreed but not met with the display kept.** With the display at its present 624 px and the logo at its present 162 px, the top strip needs 176 + 624 + 176 = 976 px with no gaps at all (r1-10 counted 1008 with today's two 16 px gaps; r1-02 found its own 60 px version 36 px short).
- 64 px pitch: 16 knobs are 1024 px. The side margin is 0 (r1-09 variant: walls on window pixels 0 and 1023), 4 px (r1-01 variant, against 24 px top and bottom) or 8 px with the corner screws deleted (r1-10 variant).
- 60 px pitch: 960 px of content. 960 - 624 = 336, so two side boxes of 168 with the display touching both, or 164 with 4 px gutters; a 164 px box with walls holds the 162 px logo with 0 px to spare. That is why r1-08 and r1-12 both cut the display to 596 px. The cut is not optional in their designs, and it breaks M58.
- Exactly 1024 px (r1-08, r1-12) leaves 0 px for the host's window frame on a 1024 px screen.

**c. "24 px table rows" fixes the height at 672 without saying so.** Fourteen modulation slots at 24 px are 336 px. That fits three module rows only at today's 128 px row pitch. Any shorter panel needs a shorter row or two columns.

**d. "Draw 0.75x natively" is a third sprite set and a 4x5 font.** BRIEF-R2.md rejects redrawn small sprites. This removes the 0.75x answer of r1-01, r1-02, r1-03, r1-06, r1-08, r1-10, r1-11, r1-13 and my own round-1 file.

## 2. Strongest flaw in each competing proposal

| File | Width | M58 | Strongest flaw, in pixels |
|---|---|---|---|
| r1-01-grid | 1088; variant 1024 | Fails: display widened 624 to 632; small size redrawn | Two outlines 8 px apart with knob ink 7 px inside each: the gutter is thinner than the air inside the box. 8-letter key plate (51 px) sits 1 to 2 px from the outlines. The 1024 variant has 4 px side margins against 24 px top and bottom. |
| r1-02-outlining | 1088; admits 1024 fails by 36 px | Passes at 1x; small size redrawn | Holes inside the grid: 64 px unframed on row 1 and 128 px on row 2 (visible in D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\B-grey-lift.png as a ragged edge at x 544 against x 480). Title notched into the wall saves 16 px per row, which is not needed. |
| r1-03-grouping | 1088; 1024 variant never checks the top strip or row 3 | Passes | Outline in the white legend ink with the knob sprite touching it (0 px) and 7-letter labels 3 px away: white lines fuse with white plates (r1-10's finding). Title stays above the box, so rows still float. FILTER loses ENV 2 beneath it. |
| r1-05-hierarchy | 1088; plates 4..1020 meet the corner screws | Doubtful: tint lowers knob body contrast from 1.37 to 1.15, which changes how the knob sprite looks | The tint is 1.19:1 against the panel and can vanish on an ordinary screen; then only a 2.2:1 outline is left. Splits ENV 1 to 3 from LFO 1 to 3 across rows. 16 px table rows. |
| r1-06-type | 1088 | Fails four times: focus in lime; new 36 px knob, 24 x 12 key, light and logo sprites; display character advance 14 to 11; key plates removed | Strips 112 px high with no gutter at all, so rows of modules run together. Its resampling test (r06-scale075-row1.png) is the best evidence in the review and I rely on it. |
| r1-07-vertical | 1088; 60 px variant gives half pixels | Doubtful: logo moved 16 px and its rule dropped | 8 px gutter against 10 to 13 px of air inside the box. DATA knob centre at y 104 against display centre 96. 16 px table rows. |
| r1-08-pages | Exactly 1024, 0 px for a window frame | Fails: display cut 624 to 596; small size redrawn | 4 px gutter: two 2.2:1 walls 4 px apart read as one double line; wall to knob sprite 3 px; 8-letter plates 2 px from both walls. A bare 56 x 356 px column is left at the right of rows 0 to 2. Its page rules R1 to R9 are sound and I adopt them. |
| r1-09-precedent | 1088; variant 1024 with walls at window pixels 0 and 1023 | Passes | Changes nothing but lines, so the panel stays too wide; the 1024 variant has no margin. Its rules about line weight and titles are adopted. |
| r1-10-redteam | 1088; variant 1024 with 8 px margins, corner screws deleted | Passes | Module pads in a 1.19:1 tint with no line: on a dim screen there is no frame at all, and the user asked for outlines. Its facts on the size limit and the top strip are adopted. |
| r1-11-mod-matrix | Built at 1088: right module ends at x 1048 | Passes at 1x; wants a 4x5 font | Needs y 200..536 (336 px) for the table; that exists only at a 672 px panel. Structure adopted, row height not. |
| r1-12-sparse-pages | Exactly 1024 (its own fallback 992 is better) | Fails: display cut to 596; tables in the display's lime inks on every page are a new look; invents a voice level window nobody asked for | Knob disc 8 px from its frame against 20 px to the next disc. 30 px rows: 14 slots need 420 px. States the logo as 168 px; the sprite is 162. Its fill rule (controls, then readout, then print) is adopted. |
| r1-13-multi-seq | 1024 by dropping to 15 columns | Passes | 15 columns of 64 cannot hold synth row 0 (16 knobs), so it is a page layout, not a panel grid. Its tables are 944 px wide and fit mine (976). Adopted for MULTI and SEQ. |

My own round-1 file fails M58 twice (display surround cut from 16 to 8 px; small size redrawn with a 4x5 font) and had a table that did not fit (14 rows at 24 px in 304 px). All three are withdrawn below.

## 3. Decisions

**Grid: panel 1008 x 608, knob pitch 56 px, box width 56n + 8, gutter 16 px.**
Reason: it is the only proposal in which the unchanged display and logo land on the grid. Four 4-slot boxes are 4 x 232 + 3 x 16 = 976. The top strip is 176 + 624 + 176 = 976, and 176 is the 3-slot box (56 x 3 + 8). The same 1008 px could instead carry a 60 px pitch with shared walls and 24 px margins; that buys 4 px per knob and gives up every gutter and the top-strip fit. 16 px is left for the host's window frame.

**Gutter: 16 px across and down, one value.** Knob discs are 16 px apart inside a module and 40 px apart across a boundary (ratio 2.5). Rows stop floating: 30 px from one row's labels to the next row's title, against 47 today.

**Frame: 1 px outline in ink 7 (#7a7e85, 4.83:1), separate boxes, no tint.** Ink 6 is 2.2:1 and too faint as the only frame; white fuses with plates; a 1.19:1 tint cannot be relied on. Inside clearances at this pitch: knob sprite 8 px from the wall, disc 12 px, 7-letter label 11 px, focused-knob plate 10 px, 8-letter key plate 6 px. Nothing touches.

**Title: inside the box, top left, in a 16 px band closed by a 1 px line in ink 7** (today's rule, moved onto the grid and recoloured to the outline's ink). Title text stays in the white legend ink, so the title and captions are the brightest things in a module and the lines are quieter.

**Table rows: 20 px.** Three module rows give a 320 px frame, 304 px under the band: one header line and 14 rows at 20 px are 300 px, with 2 px above and below. 20 is exact at 1.5x (30) and 2x (40). The 5x7 text has 6 px above and 7 below. 24 px rows need the 672 px panel (see worries).

**0.75x: not offered.** Shrinking by dropping pixels deletes one row and column in four and makes the labels unreadable; smooth shrinking produces greys outside the 16 inks (r1-06's test). Drawing it natively needs new sprites and a new font. It is also unnecessary: 1x now fits the 1024 x 728 screen with room for the frame. The size value stays in whole halves from 2 to 4, so the limit at D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp lines 134 and 258 does not change, stored settings need no conversion, and the test that expects the value 4 still passes. One addition: a size larger than the display's work area is refused and shown in the existing greyed, locked style, and a stored size that no longer fits falls back to the largest that does. Sizes: 1008 x 608, 1512 x 912, 2016 x 1216.

**Selected table cell: the existing white plate with dark text for the cell, ink 5 fill for its row.** No lime outside the display.

## 4. The one design I would accept

Horizontal (all pages):
- Side margins 16. Four cells at x 16..248, 264..496, 512..744, 760..992.
- Knob centres: 48, 104, 160, 216 / 296, 352, 408, 464 / 544, 600, 656, 712 / 792, 848, 904, 960. A double box (8 slots, 480 wide) continues at 56 px: 544 .. 936 or 48 .. 440.

Vertical:
- Top and bottom strips 24 (the six screws stay, at y 4..20; middle screws at x 496..512).
- Head box y 24..136. Module boxes y 152..248, 264..360, 376..472, 488..584, each 96 high.
- Inside a module box from its top: title text +6..+13, band line +16, knob sprite +24..+72 (centres y 200, 312, 424, 536), caption +80..+87, bottom +96.

Head (one frame, x 16..992, three zones with no gutter, the display's own surround as the divider):
- PART keys in x 16..192.
- Display unchanged, 624 x 80, at x 192..816, y 40..120; centre x 504 is the panel centre.
- Right zone x 816..992: logo unchanged at x 823..985, y 28..52; below it GAIN knob, DATA knob and VIEW key at x 848, 904, 960, centre y 84, captions y 116..123.

Synth page:
- Row 0: OSC 1 | OSC 2 | MIXER (double box 512..992).
- Row 1: FILTER, 5 slots, 16..304 (knobs 48 .. 272) | VOICE LFO, 3 slots, 320..496 (knobs 352, 408, one slot spare) | ENV 1 | LFO 1.
- Row 2: ENV 2 | LFO 2 | ENV 3 | LFO 3. ENV 2 stays under FILTER; ENV 1 over ENV 3; LFO 1 over LFO 3.
- Row 3 (every page): PART SETUP (double box 16..496) | PAGE, four keys | OPTIONS, EXTRAS, LIBRARY, SAVE.
- Module edges fall on x 16, 248|264, 496|512, 744|760, 992 on every row; the single exception is 304|320 on row 1.
- Moves: OUT GAIN to the head in place of the SIZE key; sizes become keys on OPTIONS.

Other pages (rows 0 to 2 are the page area, y 152..472):
- MOD: one table x 16..744, header plus 14 rows of 20 px, with r1-11's columns and its 2 px per step amount bar; right cell 760..992 holds the firmware's eight knobs in two boxes (y 200 and 312) and the four modifiers as a 4-row table (y 392..472).
- SEQ and MULTI (r1-13's tables): caption column x 24..200, then one shared field x 208..976 = 768 px = 16 steps of 48 px = 128 notes of 6 px.
- LIBRARY, OPTIONS, EXTRAS, save: r1-08's rules and r1-12's fill rule, in panel inks, with explanation text held to one or two cells (232 px is 37 characters, 480 px is 78); a 976 px line would be 160 characters.
- Table and list windows use the existing sunk style (ink 3 fill) so they differ from knob modules without a new colour.

## 5. What still worries me

1. Nobody has drawn a 56 px pitch. Knobs sit a third closer (16 px between discs instead of 24). Hit areas still clear each other by 8 px, and every caption in the panel source is 7 letters or fewer, but two 9-letter captions side by side would be 3 px apart and a 9-letter key plate (57 px) would not fit. It needs a mock-up before anyone commits.
2. The head has no gutter beside the display. Giving it 8 px each side costs 16 px and makes the panel exactly 1024, with nothing left for the window frame.
3. Height. 608 px was chosen without measuring the user's host. The same horizontal grid has a 672 px form (all five boxes 112 high: 24 + 5 x 112 + 4 x 16 + 24 = 672) in which a three-row table holds a 16 px header and 14 rows of 24 px exactly. That leaves 56 px for title bar and host toolbar on a 728 px screen. One question to the user settles it: is the bottom edge fully visible today?
4. Four spare slots remain inside boxes (LFO 1, 2, 3 and VOICE LFO), each 56 px of framed blank at the right of its box.
5. Moving OUT GAIN beside DATA and taking SIZE off the panel face are control changes the user has not seen; I assume the gain is global.
6. The outline shares ink 7 with switched-off (greyed) captions, so a fully disabled module is one grey throughout.
7. Changing the knob pitch touches every position and hit area; r1-10's warning stands that no test compares pictures, so the change is only safe with a before-and-after render checked by eye.
