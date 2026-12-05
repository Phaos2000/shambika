# r1-07: vertical rhythm of the hardware panel

Reviewer 07 of 10, read-only. Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp and .h (working tree of 2026-11-29) and the 1x pictures in D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\ (synth, mod, mod-modifiers, mod-list-source, mod-list-destination, seq, seq-arp, multi, multi-cards, library, extras, options). Every pixel number below was read from the picture with a small PNG reader and checked against the code; they agree. All numbers are at 1x; "y 182-188" means the first and last pixel row that carries ink.

## 1. Findings, ranked

### V1. A module has a lid and no floor, and the space between rows is three times the space between modules
One knob row, top to bottom (row 0 in synth-1x.png; rows 1 to 3 are the same plus 128 each):

| part | y | height |
|---|---|---|
| title text | 182-188 | 7 |
| clear | 189-191 | 3 |
| rule | 192 | 1 |
| clear | 193-203 | 11 |
| knob (visible part; the sprite box is 200-247) | 204-245 | 42 |
| clear | 246-255 | 10 |
| label text | 256-262 | 7 |
| clear, belongs to nobody | 263-309 | 47 |
| next title | 310-316 | |

Sum 128, the row pitch (`rowY`, HardwarePanelView.h:67; rule and title from `head()`, HardwarePanelView.cpp:424-429 and `section()`, 439-442; label from `knob()`, 444-469).

- Down the panel, a module is 81 px of ink followed by 47 px of nothing. Across the panel, two modules are separated by a 16 px break in the rule and nothing else: the visible knobs are 24 px apart inside a module and 24 px apart across the break (knob x 44-83, next 108-147). So the eye gets a 47 px separation between rows and a 0 px extra separation between modules. The panel reads as four horizontal stripes, not as modules. That is the "weird spacing".
- The stripe is open at the bottom. The rule closes the top; nothing closes the bottom, so the 47 px is not a margin of anything. 3 x 47 = 141 px of the 384 px page area (37%) is this unowned stripe.
- The user's design note asks for one gutter across and down, with the space between regions larger than the space inside them. Today: inside gaps 3, 11, 10; between modules across 16 (same as between knobs); between rows 47.

### V2. Every band is the same distance from the next, so the fixed parts and the page are not told apart
Gaps between bands on the synth page: top block to row 0 title = 44 to 53 px (see V5), row 0 to row 1 = 47, row 1 to row 2 = 47, row 2 to row 3 = 47. Row 3 (PART SETUP, PAGE, SETUP, PROGRAM; HardwarePanelView.cpp:831-856) never changes and the three rows above it are the page, yet nothing in the vertical spacing says so. A changing page between two fixed bands should be set off from them by a larger gap than the one inside the page.

### V3. Three different distances from the header to the first control
- Knob: rule 192, knob 204: 11 px clear.
- Key with a lamp: rule 192, lamp 208-215: 15 px clear; then 8 px; key 224-241; then 12 px; label plate 254-264 (`key()`, HardwarePanelView.cpp:544-562).
- Key without a lamp: rule 448, key 480-497: 31 px clear (multi-cards-1x.png row 2; also INIT and RESCAN on library-1x.png).
The lamp-plus-key pair (208-241) is centred on the row line; a bare key hangs 8 px low under 31 px of nothing. The label plate ends at 264, 2 px lower than a knob label (262), so the gap to the next title is 45 under keys and 47 under knobs.

### V4. The four margins are four different numbers, and the bottom middle screw touches the label row
- Left and right: 40 px to the first and last rule end (40 and 1047).
- Top: 20 px to the logo (y 20-43), 38 to the PART title (38-44), 56 to the display (56-135).
- Bottom: 25 px under the knob labels (640-646), 23 under the key plates (638-648).
- Screws (`drawStatic()`, HardwarePanelView.cpp:564-578) are at y 8-23 and 648-663. The bottom row of screws starts on pixel row 648, the same row where the PAGE key plates end, and the bottom middle screw (x 536-551) sits between SPREAD (ends x 527) and the SYNTH plate (starts x 560). The top screws have 14 px of air to the nearest lettering; the bottom ones have none.

### V5. The top block has four different bottoms and two label lines
- Bottoms: SIZE and VIEW plates 128, DATA label 134, display 135, PART keys 137. The gap to the row 0 title (182) is therefore 53, 47, 46 or 44 depending on where you look.
- SIZE and VIEW plates have their text at y 120, the DATA label at 128: three controls side by side on two lines (`keyY = lcdCY - KH/2`, HardwarePanelView.cpp:820; the DATA label is at `lcdCY + 2U`).
- The PART and logo rules sit at y 48 (`headY = top - q(8)`, HardwarePanelView.cpp:786), 144 px above the row 0 rule; all other rules are 128 apart.
- PART keys are stacked at a 32 px pitch (56-73, 88-105, 120-137), which is a third vertical pitch on the panel next to 128 and the 17 px list lines.

### V6. Things that span rows each invent their own top and bottom
- Library list window: y 310-520 (`drawList()`, HardwarePanelView.cpp:1209-1249). Its top is on the title-text line of row 1, not on the rule (320); its bottom is on nothing. Line pitch 17 px.
- Library keys: ACTIONS keys 352-369 with plates 382-392, then INIT and RESCAN keys 480-497 with plates 510-520, with 87 px of nothing and no header between them (`libraryPage()`, HardwarePanelView.cpp:1172-1207).
- Source and destination lists on MOD: y 166-535 (`drawModList()`, HardwarePanelView.cpp:1572 on). 31 px below the display, 30 px above the PART SETUP title, on no line of the page. Line pitch 32 px.
- So the panel has three list or window heights (211, 370, and the 81 px module) with no common edge, and three text-line pitches (17, 32, 128).

### V7. Sparse pages leave whole stripes empty
Clear plate under the last control down to the PART SETUP title: extras 173 px, mod-modifiers 175 px, options 301 px. Because the stripe has no floor (V1), these do not read as "an empty module slot"; they read as the page having slid upward.

### Why the earlier rounds left this standing
D:\000 software projects\eureka-vst\docs\review\eurythmy\r03-grid-hardware.md lists the vertical facts under "Checked and holding": rules at `rowY - 2U`, labels at `rowY + 2U`, keys on the label line. Its findings then ask for more obedience to the same grid (shift every y by 8 px, declare the y 48 rule, move two plates). Every earlier round asked "does each part sit on the declared grid?" and none asked "does the declared grid make a closed shape?". Nobody put the inside distances (3, 11, 10) next to the outside distances (16 across, 47 down). A grid can be obeyed to the pixel and still have the wrong proportion: an 81 px object on a 128 px pitch with a mark on one side only. The earlier empty-space reviewer was pointed at empty columns, not at the empty stripe under every row. The fixes were also made one page and one element at a time, so the pitch itself was never on the table.

## 2. Proposal

### The argument for outlines
The vertical fault is the missing floor. There are three ways to supply one:
1. A second rule under the labels. Two rules and open sides still do not separate modules across the row.
2. Close the rows up until proximity alone does the grouping. Not possible across the row: the knobs are 16 px apart inside a module and the panel has no width to spare for a wider gap between modules.
3. An outline. It closes top, bottom and both sides at once, costs no width, and uses a mark the panel already has (the 1 px rule).

So I argue for the user's suggestion: each module is one outlined box, title inside at top left, no separate header rule. The outline must be drawn in the existing grey (`kGrey`, the ink used for greyed-out label plates, HardwarePanelView.cpp:434), not in the white of the lettering (`kLegend`): fifteen white frames would outshout the labels. The title stays white.

### The declared grid
Everything is a multiple of 4 px at 1x, so 0.75x, 1.5x and 2x land on whole pixels.

| quantity | 1x | 0.75x | 1.5x |
|---|---|---|---|
| frame margin, all four sides (screws live in it) | 36 | 27 | 54 |
| gutter between boxes, across and down | 8 | 6 | 12 |
| gap between the three zones (fixed top, page, fixed bottom) | 24 | 18 | 36 |
| box height, one row | 104 | 78 | 156 |
| row pitch inside the page | 112 | 84 | 168 |
| top zone height | 120 | 90 | 180 |
| text line in lists and tables | 16 | 12 | 24 |
| column pitch (unchanged) | 64 | 48 | 96 |

One row pitch is seven text lines (112 = 7 x 16).

### The vertical stack (1x, y of first and last pixel row)

| band | y | height |
|---|---|---|
| margin (top screws 8-23) | 0-35 | 36 |
| top zone: PART, display, logo and DATA | 36-155 | 120 |
| zone gap | 156-179 | 24 |
| page row 0 box, knob centre 232 | 180-283 | 104 |
| gutter | 284-291 | 8 |
| page row 1 box, knob centre 344 | 292-395 | 104 |
| gutter | 396-403 | 8 |
| page row 2 box, knob centre 456 | 404-507 | 104 |
| zone gap | 508-531 | 24 |
| row 3 box, knob centre 584 | 532-635 | 104 |
| margin (bottom screws 648-663) | 636-671 | 36 |

36 + 120 + 24 + 104 + 8 + 104 + 8 + 104 + 24 + 104 + 36 = 672. The panel height does not change. Row centres move from 224, 352, 480, 608 to 232, 344, 456, 584. The screws stay where they are and now have 12 px of air to the nearest box on every side (top, bottom, left, right), and the bottom middle screw is clear of everything.

### One box (every knob or key module on every page)
Offsets from the box top; C = row centre = box top + 52.

| part | offset from box top | relative to C | height |
|---|---|---|---|
| top line | 0 | C - 52 | 1 |
| clear | 1-11 | | 11 |
| title text (left edge at box left + 8) | 12-18 | C - 40 | 7 |
| clear | 19-31 | | 13 |
| knob, visible part (sprite box 28-75, unchanged at C - 24) | 32-73 | C - 20 | 42 |
| clear | 74-83 | | 10 |
| label text (unchanged) | 84-90 | C + 32 | 7 |
| clear | 91-102 | | 12 |
| bottom line | 103 | C + 51 | 1 |

Inside the box the air is 11, 13, 10, 12: four nearly equal breaths instead of 3, 11, 10, 47. The only move relative to the knob is the title, 2 px down (from C - 42 to C - 40); the header rule goes away because the box top replaces it.

Keys keep the rule they have now (key top at C): lamp at offsets 36-43, key 52-69, label plate 82-92, 10 px clear to the bottom line.

Horizontally: box left edge at the first knob centre - 28, last pixel column at the last knob centre + 27. Width 64n - 8 for n columns, 8 px between boxes, first box starts at x 36 and the last ends at x 1051, so the side margins are 36 like the top and bottom. A 7-letter label (41 px) in a one-knob box has 6 px each side.

In code terms (for whoever implements; I changed nothing): `rowY(r)` becomes `(29 + 14r) * U / 2` for rows 0 to 2 and `73 * U / 2` for row 3; `section()` draws a rectangle from `(colX(col) - HK - q(4), rowY(row) - q(52))`, width `4U * span - q(8)`, height `q(104) * rows + q(8) * (rows - 1)`, with the title at `+q(8), +q(12)`.

### A module that spans rows
Height = 104n + 8(n - 1): 216 for two rows (for example 292-507), 328 for three (180-507). Same title place, same 12 px floor. Text lines inside it sit on the 16 px line grid, first line text top at box top + 36; every seventh line then falls exactly on the knob-label line of the neighbouring one-row boxes (box top + 84, + 196, + 308). A titled box of n rows holds 7n - 3 lines: 4, 11 or 18.

### Top zone, y 36-155 (the display itself does not move)
- PART box: x 36-219, y 36-155. Title text top at 48 (box top + 12, as everywhere). Three key rows with key tops at 68, 96, 124 (pitch 28): 13 px clear under the title, as over a knob, and 13 px clear under the last key's shadow (141) to the bottom line.
- Display: stays at x 232-855, y 56-135, 20 px above and below inside the zone. It has its own bezel and gets no outline.
- Logo: moves down 16 px to y 36-59, left edge unchanged. The rule under it (y 48 today) goes; the box below takes over that job.
- SIZE, DATA, VIEW box, no title: x 868-1051, y 68-155 (88 = a standard box minus the 16 px title strip). Control centre 104: DATA knob sprite 80-127, SIZE and VIEW key tops at 104 by the same rule as every row key (VIEW lamp 88-95), and all three labels on one line with text top at 136. This removes the 120 / 128 split of V5.
- Result: the top zone has one top (36) and one bottom (155) instead of three tops and four bottoms.

### Synth page with today's grouping (which columns go in which module is for the other reviewers; the vertical spec does not depend on it)
- Row 0, y 180-283: OSC 1 x 36-283, OSC 2 x 292-539, MIXER x 548-1051.
- Row 1, y 292-395: FILTER x 36-347, VOICE LFO x 356-475, ENV 1 x 484-731, LFO 1 x 740-923. Columns 14-15 (x 932-1051) are empty today; with boxes that hole shows, so OUT should either move up into it or become one two-row box x 932-1051, y 292-507.
- Row 2, y 404-507: ENV 2 x 36-283, LFO 2 x 292-475, ENV 3 x 484-731, LFO 3 x 740-923, OUT x 932-1051.
- Row 3, y 532-635: PART SETUP x 36-539, PAGE x 548-795, SETUP x 804-923, PROGRAM x 932-1051.

### The other pages
- MOD: as a table (the user's wish) it is one three-row box, y 180-507. It holds 18 lines; a caption line plus all 14 slots is 15, so the page no longer needs two halves. If it stays as knobs for now, the three rows stack at 112 instead of 128 and each column reads down as source, destination, amount.
- Source and destination lists: cover exactly the page area, y 180-507, instead of 166-535. The display and row 3 are then never crowded, and the list uses the same 16 px lines.
- MULTI: the voice table and the part table are two-row boxes (11 lines; six voices or parts plus a caption is 7) or sit side by side in the three-row height. Same line grid.
- LIBRARY: the list is a titled two-row box, y 292-507, 11 lines (10 today at a 17 px pitch). ACTIONS becomes one two-row box of the same height holding LOAD, UP, DOWN on the upper key line and INIT, RESCAN on the lower, so the headless floating pair of V6 is gone and list and keys share top and bottom.
- SEQ: the step rows are ordinary one-row boxes; the step lamps keep their place on the label line.
- EXTRAS and OPTIONS: the fill rule for the vertical direction is "a page is always three rows; a row with nothing in it stays bare plate between y 180 and 507, and boxes never stretch to fill". A better fill (taller modules, value tables) is for the page reviewers; any of them fits if it uses 104, 216 or 328.
- Row 3 and the top zone are identical on every page.

### How it reads at 0.75x (816 x 504)
Stack: 27 + 90 + 18 + 78 + 6 + 78 + 6 + 78 + 18 + 78 + 27 = 504. In a box: line at 0, title (5 px tall) at 9-13, knob sprite 21-56, label at 63-67, bottom line at 77, 9 px of floor. The gutter is 6 px between two 1 px grey lines, still plainly a gap. The outline matters more at this size, not less: the 4 x 5 font is too weak to carry the grouping alone, and a 3 px gap between title and rule (today) would shrink to 2. List lines are 12 px for 5 px text.

### A second arrangement I weighed and rejected
16 px everywhere (gutters and zone gaps): 36 + 120 + 16 + 104 + 16 + 104 + 16 + 104 + 16 + 104 + 36 = 672 also fits. Rejected because it repeats V2 (fixed and changing bands not told apart) and because a 16 px gutter across needs the box sides at knob centre +- 24, where 7-letter labels have 3 px to the line at 1x and 1 px at 0.75x. Also rejected: the title sitting on the top line (it would stick 3 px into an 8 px gutter), a filled title band (it would look like the key label plates), and keeping the 128 pitch with a 120 px box (same floor, but 25 px of slack inside pulls labels away from knobs again).

## 3. What would break this proposal

1. The gutter (8) is smaller than the air inside a box (10 to 13). That goes against "more space between regions than inside them"; the grouping rests on the outline alone. If the outline grey is too faint on the user's screen, the panel turns into an even field of knobs, worse than today. It needs a rendered picture at 1x and 0.75x before anyone commits.
2. Fifteen or so frames on one page may trade "dreary" for "busy". Two grey lines 8 px apart can read as one double line. If so, the fallback is the 16 px arrangement above with labels shortened to 6 letters.
3. The DATA knob centre is at 104 while the display centre stays at 96. The PART middle keys are also at 104, so the two side boxes agree with each other and the display is centred in the zone instead, but someone will notice the 8 px.
4. A bare key (no lamp) still sits low in its box: 33 px between title and key, 10 px under its plate. The proposal does not fix V3; that needs a decision on whether lamp-less keys are centred instead.
5. Row centres land on half units (232, 344, 456, 584 are 14.5, 21.5, 28.5, 36.5 units). Everything in the code that hangs off `rowY` (hit areas, the list windows, the step bars drawn in the display, the screen-reader rectangles) has to move with it; anything with a hard-coded y would be left behind.
6. If the other reviewers change which controls share a module, box widths change but nothing here does. If they change the knob size or add a second label line under knobs, the 104 box is wrong and has to be redone.
7. The logo is assumed to stand 8 px above the box top instead of 4 px above its rule; if the logo art includes that underline, it cannot be dropped and the right-hand box must start lower or lose its top line.
8. Width: the vertical spec does not care about the column pitch. A 1024-wide variant (pitch 60, boxes at centre +- 26, margins still 36) works at 1x but puts column centres on half pixels at 0.75x; that is for the width reviewers to settle.
9. Empty rows on EXTRAS and OPTIONS stay empty; this proposal only makes the emptiness honest (a clear bare band of known height), it does not fill it.
10. Another session is editing D:\000 software projects\eureka-vst\plugin\ now; the line numbers above are from today's working tree and may drift.
