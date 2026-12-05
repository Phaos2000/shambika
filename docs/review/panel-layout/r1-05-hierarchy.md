# r1-05: visual hierarchy, or why the hardware panel reads dreary

Reviewer 05 of 10, read-only. Nothing in `D:\000 software projects\eureka-vst\plugin\` was touched, nothing built, nothing committed.

Sources:
- Picture measured: `D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png` (1088 x 672 = 731,136 px), every pixel counted by ink.
- Code: `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp` (inks 18-23, `head()` 424-429, `plateLabel()` 431-437, `section()` 439-442, `knob()` 444-469, top block and row 3 785-856, `synthPage()` 877-928).
- Palette: `D:\000 software projects\eureka-vst\mockups\themes\sprites\make_sprites.js` lines 11-28.
- Header styles already explored: `D:\000 software projects\eureka-vst\docs\review\panel-layout\current\header-options\sheet.png`, `mock-dark-red.png`, `mock-bright-red.png`, `mock-silver.png` (same files in `D:\000 software projects\eureka-vst\mockups\header-options\` and `D:\000 software projects\eureka-vst\plugin\build\header-options\`), and `D:\000 software projects\eureka-vst\docs\review\panel-layout\current\snaps\header-style-0-1x.png`, `-5-`, `-6-`, `-7-`.
- Contrast figures are the usual luminance ratio (lighter + 0.05) / (darker + 0.05); 1.0 means identical, 21 is black on white.

The proposal below was drawn, not only reasoned: a scratch script moved the pixels of the current picture into the proposed arrangement at 1x and at 0.75x, in three variants. The pictures are scratch and are not in the repository (the brief allows one file per reviewer); the script that redraws them is `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r05\mock.js` (`node mock.js <synth-1x.png> <output folder>`). The "after" percentages in part 2 are counted from that drawing.

## 1. Findings, ranked

### F1. The panel has two tones, not a scale (high)

Contrast of each ink against the panel black #0a0b0d, and how much of the picture it covers:

| ink | hex | contrast to panel | share of panel | share of the three page rows (y 160..544) |
|---|---|---|---|---|
| 2 panel | #0a0b0d | 1.00 | 79.37% | 83.65% |
| 1 black (knob shadow, outlines) | #000000 | 1.07 | 3.61% | 4.09% |
| 3 held key, LCD bezel | #131518 | 1.08 | 2.69% | 0 |
| 4 (only the unlit LED body) | #1c1f23 | 1.19 | 0.03% (253 px) | 0 |
| 5 knob and key body | #272a2e | 1.37 | 7.40% | 9.65% |
| 6 lit edge | #474a50 | 2.22 | 0.66% | 0.31% |
| 7 rim, disabled text | #7a7e85 | 4.83 | 0.15% | 0.19% |
| 8 text and rules | #f6f6f2 | 18.17 | 1.91% | 1.69% |
| 9 pointer | #ffffff | 19.69 | 0.28% | 0.42% |

Everything from 1.00 to 1.37 is, to the eye, one dark mass: 97.4% of the page rows. Then nothing until white at 18 to 1, which is all hairlines (1 px rules, 1 px letter strokes, 2 px pointers). The two middle greys that could carry form (2.2 and 4.8 to 1) cover half a percent. A picture made of one dark mass plus white scratches has no "near" and "far", so nothing can rank above anything else. That is the dreariness, and it is a tone problem, not a spacing problem.

### F2. The loudest mark says the least (high)

`head()` draws the rule and the title in the same ink (`HardwarePanelView.cpp:426-428`, both `ink[kLegend]`). The synth page has 12 such rules in the page rows, 2,752 px of pure white, 0.66% of the area and 39% of all the white there. A full-white line is the strongest mark the palette can make, and here it only says "something starts below". Twelve equal white lines at three heights read as stripes across the panel, not as modules.

### F3. A title looks exactly like a label (high)

Module title (`:428`) and knob label (`:459`) are the same font, size, case and ink (`ink[kLegend]`). "OSC 1" and "SHAPE" differ only in where they sit. With 12 titles and 45 knob labels in the page rows there are 57 equal pieces of text; the eye cannot find the 12 that name a module.

### F4. No colour and no focal point where the work happens (high)

The three page rows (417,792 px, 57% of the panel) contain zero pixels of any coloured ink. All colour is in the display (lit dots 0.12% of the panel) and in two lit LEDs (46 green and 23 orange pixels). That is correct for hardware and should stay, but today the display is not allowed to be the focal point because 57 white texts and 12 white rules shout at the same level below it.

### F5. The knobs do not stand off the panel (medium)

Knob body against panel is 1.37 to 1; the knob's own black shadow against panel is 1.07 to 1, so the shadow that should lift the knob is invisible (`make_sprites.js` knob, shadow in ink 1). What remains visible of the 45 knobs in the page rows is 45 white pointer strokes at different angles: visual noise without form.

### F6. The weight is upside down (medium)

White share by band: page rows 1.69%, row 3 (y 544..672) 3.10%. Row 3 is nearly twice as white because the key legends are solid white blocks with dark text (`plateLabel()`, `:431-437`). So the heaviest marks on the panel sit on SYNTH / MOD / SEQ / SAVE, the housekeeping, and the lightest on the oscillators and filter.

### F7. No zones (medium)

Nothing codes what a module is. ENV and LFO alternate along rows 1 and 2 (`:914-915`: ENV 1, LFO 1 / ENV 2, LFO 2, ENV 3, LFO 3), drawn identically, so the row carries no meaning either. The pixel theme already has a band and a thin frame on every module (`PixelFaceplateView.cpp:505-520`; the default is style 5, dark red band with white title, `PixelFaceplateView.h:224`). The hardware theme has neither. The user chose "band plus frame" once already; this theme simply never got it.

### F8. Why the earlier rounds left this standing

The earlier rounds (`D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md` and r01-r21 in `D:\000 software projects\eureka-vst\docs\review\eurythmy\`) measured edges, centres and pitches. A search of all of them for tone, weight, contrast, hierarchy or focal point finds nothing. They were also working inside a layout whose only grouping device is a 16 px break in a rule that equals the 16 px between two knobs, so every alignment could be made exact while the groups stayed invisible. One accepted fix made it worse on this axis: R17-2 (`D:\000 software projects\eureka-vst\docs\review\eurythmy\r17-hw-synth.md`) split ENV n / LFO n into two rules, raising the stripe count from 9 to 12. R17-3 (SHAPE stacked over RATE) was declared unfixable only because "ENV 1 must sit over ENV 3" was taken as fixed; part 2 drops that premise and the fault disappears.

## 2. One proposal: tinted, outlined plates with a title bar, families by row, no new colour

### Palette

Entries added: none. Values changed: none. One role changes: ink 4 #1c1f23, listed in `make_sprites.js` as "reflection band core" and now used only for 253 px of unlit LED, becomes the module plate. Ink 6 #474a50 additionally draws plate outlines and title bars; ink 7 #7a7e85 additionally draws the rules that remain.

On the per-module colour accent the task asked about: I checked it and argue against it. The explored options are one accent for all modules (navy, wood, teal, dark red, silver, purple, bright red); the user's pixel-theme default is dark red. The hardware palette has no dark red, only the LED red #d83a2a (4.27 to 1), which as a band is the "bright red" option the user did not pick. On this panel red, orange and green mean "an LED is lit"; printing them as bands makes fake lights and takes the focal point away from the display. The user's later instruction in the brief (keep the palette, no new colours, frame with the existing greys) settles it. If that instruction were ever lifted, the single step I would take is one new entry, a dark red about #8a2a20 (2.28 to 1 on the panel, white text on it 7.97 to 1), for the filled title bars only. It is not part of this proposal.

### Grid (unchanged)

Unit 16 px. Panel 1088 x 672. Knob centres colX(c) = 64 + 64c (c = 0..15), rowY(r) = 224 + 128r. Knob pitch 64, row pitch 128. No knob, key, LED, label, display or logo changes shape, and nothing in the top block or row 3 moves.

### The module frame (one rule for every section in page rows 0 to 2)

For a section starting at column c, spanning n columns, on row r:

- Plate: x from colX(c) - 28 to colX(c + n - 1) + 28 (width 64n - 8), y from rowY(r) - 48 to rowY(r) + 48 (height 96 = 6 units). Fill ink 4.
- Outline: 1 px, ink 6, on the plate's outermost pixel, all four sides.
- Title bar: the top 12 rows of the plate (y0 .. y0 + 11).
  - Filled bar (ink 6 across the whole width) for modules the sound passes through: OSC 1, OSC 2, MIXER, FILTER, OUT.
  - Open bar (plate ink, with a 1 px ink 6 line on row y0 + 11) for everything else: VOICE LFO, LFO 1-3, ENV 1-3, and every section on the other pages.
- Title: unchanged font and white ink 8, left edge at colX(c) - 24 (where it is today, so it still lines up with PART and PART SETUP at x = 40), top at y0 + 3 = rowY - 45 (3 px higher than today).
- Knob at rowY - 24 .. rowY + 24 and label at rowY + 32 .. rowY + 39, both unchanged.

Resulting intervals. Across: disc edge to outline 8 px, plate to plate 8 px, outline to next disc 8 px, so the 24 px between two discs of neighbouring modules is split into three equal parts, while two discs inside a module keep their 24 px with nothing in it. Down: bar 12, bar to knob sprite 12, sprite 48, sprite to label 8, label 7, label to plate bottom 9; plate to plate 32 (2 units). Gutters are 8 across and 32 down on purpose: with a fixed 64 px knob pitch grouping cannot come from spacing, so it comes from enclosure across, and the wide gap down makes each row read as one family.

I drew the plate at +/- 24 as well (edges on today's rule ends, 16 px gutters). The disc then sits 3 px from the outline and its shadow touches it; rejected.

Why tint, outline and bar together, each with one job: the tint is the mass that survives scaling and gives the panel a middle tone; the grey outline is the user's "outline each module", kept quieter (2.22 to 1) than any text; the bar gives the title weight without a new font or colour and replaces the white rule.

### Rules that remain

The top block (PART, the logo block) and row 3 (PART SETUP, PAGE, SETUP, PROGRAM) keep title plus rule, with the rule changed from white ink 8 to grey ink 7 (4.83 to 1): `head()` at `HardwarePanelView.cpp:426` and the logo block's rule at `:808-809`. They are the fixed frame of the instrument; the plates mark exactly what the PAGE keys swap. Two further reasons not to plate row 3: its plates would end at y = 656 and run through the bottom-centre screw (about x 538..550, y 650..662 in synth-1x.png), and the white key legends already make it the heaviest row (F6).

### Synth page placement

Row 0 is unchanged. Rows 1 and 2 are regrouped so that each row is one family: sources, then filter and the four LFOs, then the three envelopes and the output.

| row | module | columns | plate x | plate y | bar |
|---|---|---|---|---|---|
| 0 | OSC 1 | 0-3 | 36..284 | 176..272 | filled |
| 0 | OSC 2 | 4-7 | 292..540 | 176..272 | filled |
| 0 | MIXER | 8-15 | 548..1052 | 176..272 | filled |
| 1 | FILTER | 0-4 | 36..348 | 304..400 | filled |
| 1 | VOICE LFO | 5-6 | 356..476 | 304..400 | open |
| 1 | LFO 1 | 7-9 | 484..668 | 304..400 | open |
| 1 | LFO 2 | 10-12 | 676..860 | 304..400 | open |
| 1 | LFO 3 | 13-15 | 868..1052 | 304..400 | open |
| 2 | ENV 1 | 0-3 | 36..284 | 432..528 | open |
| 2 | ENV 2 | 4-7 | 292..540 | 432..528 | open |
| 2 | ENV 3 | 8-11 | 548..796 | 432..528 | open |
| 2 | (bare panel) | 12-14 | 804..988 | | |
| 2 | OUT (GAIN) | 15 | 996..1052 | 432..528 | filled |

What this buys beyond tone:
- Row 1 is exactly 16 cells; the page's three spare cells are gathered into one gap, and that gap falls between the envelopes and the output, the one place on the row where the family changes. Today the spare cells are scattered (row 1 columns 14-15, and column 15 under the OUT rule).
- OUT is one column wide with one knob, which closes the long-open "OUT rule over an empty column".
- The filled bars trace the sound: OSC 1, OSC 2, MIXER along the top, FILTER at the start of row 1, OUT at the bottom right. Everything with an open bar modulates.
- Rows 0 and 2 share plate seams at 284|292 and 540|548. Row 3's rule breaks are centred on the same lines: x = 544 (PART SETUP | PAGE, under OSC 2 | MIXER and ENV 2 | ENV 3) and x = 800 (PAGE | SETUP, under the end of ENV 3).
- The SHAPE-over-RATE fault of R17-3 is gone: no LFO sits above another LFO any more.

Code effect for whoever implements it (I changed nothing): `section()` at `:439-442` draws the plate for rows 0-2 and takes a filled/open flag; `synthPage()` `:909-927` becomes VOICE LFO at column 5, `LFO n` at column 7 + 3(n - 1) on row 1, `ENV n` at column 4(n - 1) on row 2, OUT at column 15 span 1; add `kPlateTint = 4` to the ink names at `:23`.

### Measured result (from the drawing)

| | today | proposal |
|---|---|---|
| page rows: largest single ink | 83.65% panel black | 42.75% plate grey |
| page rows: panel black | 83.65% | 36.02% |
| page rows: ink 6 (outline and bars) | 0.31% | 5.93% |
| page rows: white ink 8 | 1.69% | 1.04% |
| whole panel: panel black / plate grey | 79.37% / 0.03% | 52.15% / 24.46% |

So the page area goes from one mass to three (black panel, grey plates, knobs and bars), and white drops by 39% because the rules are gone while every letter stays.

The resulting order of weight, strongest first:
1. The display's lit dots and lit LEDs: still the only colour, now with no white rules competing.
2. The label of the knob last touched: it is already drawn as a solid white block (`knob()`, `:457`), and with the white rules removed it is the only solid white mark in the page rows, so the focal point follows the hand.
3. Module titles on filled bars (white on ink 6, 8.20 to 1, inside a 12 px solid band).
4. Module titles on open bars, knob pointers.
5. Knob labels (white on plate, 15.27 to 1, unchanged ink; thin strokes, no band).
6. Plates and outlines (1.19 and 2.22 to 1).
7. The panel.

The knob itself: body against plate falls from 1.37 to 1.15, but its black shadow rises from 1.07 (invisible) to 1.27 and its lit rim stays at 1.87, so in the drawing the knob reads as a raised disc for the first time rather than as a pointer stroke.

### Other pages

- The frame rule is per section, so every page gets it by the same `section()` change. All their bars are open; only the synth page has a sound path to trace.
- A plate may span rows: y1 = rowY(last row) + 48, giving heights 96, 224 or 352. That is the container for the tables and lists the user asked for on MOD and MULTI (other reviewers place the columns). A plate spanning all three rows has 340 px under its bar, enough for 14 modulation slots at 16 px a line plus a column-head line. Inside a table the same order of weight applies: column heads in ink 7, values in white, amount bars in ink 6 with the value end in white, and the selected line as a solid white block with dark text, the same mark as the touched knob's label and the key legends.
- Sparse pages (OPTIONS, EXTRAS): plates never stretch to fill. They pack from the top left on the same cells, each row closes on a shared seam, and what is left is bare panel in one piece. Bare black beside grey plates reads as an unused part of a panel; today's bare black beside bare black reads as a mistake.
- Popups, the MOD list and the save dialog are positioned against today's titles and rules; they need one re-check against the bar, which occupies rowY - 48 .. rowY - 36 (today's title and rule occupy rowY - 42 .. rowY - 32). Content still starts at rowY - 24.

### Other sizes

- 0.75x (816 x 504), drawn: plates stay distinct (gutters 6 px across, 24 px down); the filled bar is 9 px of solid grey, so a title of about 4 x 5 px keeps a clean ground instead of sitting 3 px above a rule that has become 0.75 px. The 1 px outline fades to a faint edge and the tint carries the frame, which is why the frame is not an outline alone. Labels are as legible as today, no more.
- 1.5x (24 px unit, 2 px lines, 8 x 10 text): plate +/- 42 across and +/- 72 down, outline 2 px, bar 18 px (4 + 10 + 4), gutters 12 and 48. Not drawn.
- 2x: every figure doubled.
- Width: nothing here needs more than 1088. The marking is defined from colX and rowY, so it follows any pitch another reviewer argues. It does not by itself make the panel fit 1024: at native 1024 with the present 64 px pitch the plates would run 4..1020 and meet the corner screws.

## 3. What would break this

1. Screens with crushed blacks. The tint is 1.19 to 1. If the user's display shows #1c1f23 and #0a0b0d as the same black, the mass is lost and only the grey outline and bars remain (still outlined modules, but most of the gain in F1 goes). Must be judged on the user's screen before anything else.
2. Knobs sinking. Body-to-ground contrast drops from 1.37 to 1.15. I judge the visible shadow more than makes up for it, from one drawing. The fallback is ink 3 #131518 as the plate (body 1.27, plate 1.08); I drew it and it works, but the plates then depend almost entirely on the outline, and ink 3 already means "key held down" and "display bezel".
3. Splitting ENV n from LFO n. The instrument's own pages pair them, and the pixel theme titles them "ENVELOPE n + LFO n" (`PixelFaceplateView.cpp:883`). After this proposal the two themes arrange them differently, and LFO n is no longer next to ENV n. If the pairing must hold, keep today's placement and apply only the frame; the tone gain stays, "one row, one family" and the R17-3 fix are lost, and OUT keeps a dead column.
4. Row 3 and the top block are not outlined. The user said "each module". If PART SETUP must have a plate, the plate bottom has to stop at rowY + 44 on every row (label to edge 5 px) or the bottom-centre screw has to move, and the page/frame distinction is given up.
5. A 4 px step against the display bezel. Plates are 4 px wider than today's rules on each side. Their seams share centre lines with the top block (x = 864 for LFO 2 | LFO 3 and for display | logo block) but LFO 2 ends at 860 where the bezel ends at 856. Aligning them would mean widening the bezel sprite to 228..860, which I did not propose because the display is to be kept.
6. The logo's rule turning grey. It is part of the logo block the user likes. If it must stay white, PART's rule stays white with it and only row 3 goes grey.
7. Filled versus open only means something on the synth page. Every other page gets open bars only, so those pages gain the plates but not the strongest title level; if their knob grids are not replaced by tables they will still look thin.
8. The gap at 804..988 on row 2. It is deliberate, but it is 184 x 96 px of bare panel in the middle of a row, and a reviewer who changes the knob pitch or column count will move or remove it.
9. Non-integer scaling. At fit-to-screen (1088 to 1024 is 0.94x) 1 px outlines and 1 px letter strokes smear whatever the layout; this proposal only guarantees that the tint and bars survive it.
10. Evidence limits. The drawing was made by moving pixels of the current 1x picture, not by the plug-in; 1.5x was not drawn; no other page was drawn.
