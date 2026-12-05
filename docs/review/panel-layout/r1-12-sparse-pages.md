# r1-12: every page as one system, and the sparse pages

Reviewer 12 of 12. Angle: LIBRARY, OPTIONS, EXTRAS, SEQ (both halves), MULTI (both halves), VIEW and the save dialog, as one system with the rest.

All numbers are pixels at 1x. A range "x 34-510" means the left edge is at 34 and the right edge at 510 (width 476). Code references are to D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp unless a file is named. Pictures are in D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\.

## 1. Measured faults today, ranked

Today's page area is 16 knob columns by 3 knob rows = 48 places (columns at x = 64 + 64c, rows at y = 224, 352, 480).

1. **Too wide.** The panel is 1088 wide (HardwarePanelView.h:45), 64 more than the 1024 the screen gives. Column 15's knob ends at x = 1048 and every full-width heading rule ends there too. The user's three screenshots are 1068, 1029 and 1005 wide, so VIEW, DOWN and SAVE are cut on every one.
2. **Most of the sparse pages is bare plate.**
   | Page | Places used of 48 | Bare |
   |---|---|---|
   | OPTIONS (optionsPage, 1132-1170) | 9 | 81 %; rows 1 and 2 wholly empty |
   | EXTRAS (extrasPage, 1093-1130) | 14 | 71 %; row 2 wholly empty |
   | MULTI 2/2 (multiPage, 1071-1090) | 18 | 62 %; nothing right of x = 408 |
   | MULTI 1/2 (1046-1068) | 38 | columns 6 and 13 empty; columns 14-15 empty on rows 1 and 2 |
   | SEQ 1/2 (1028-1039) | 40 | column 3 and columns 9-15 of row 0 empty |
3. **Modules share no edges.** Heading rules run from (first column - 24) to (last column + 24), so each page has its own set of right-hand ends:
   - OPTIONS: 152, 408, 600, 792 (and the groups are separated by one empty column, an 80 px break, where the synth page separates modules by 16 px).
   - EXTRAS: 88, 344, 664.
   - MULTI 1/2: 408, 856, 1048.
   - LIBRARY: TAGS rule ends at 984, the name box at 792, the ACTIONS rule at 1048. Between the name box and ACTIONS there is a dead strip from 792 to 872 (80 px). INIT and RESCAN (libraryPage, 1172-1207) sit under ACTIONS with no heading.
4. **Three different gaps do the same job.** Between two modules on one row: 16 px (the same as between two knobs inside a module). Between two groups on a sparse page: 80 px. Between a knob label and the next row's title: 47 px. A row is 128 px tall but title, rule, knob and label together need 81 px (from y - 42 to y + 39), so 37 % of every row is bare by construction.
5. **The LIBRARY name box is the only box on the panel and sits on no row line.** drawList (1209-1249) puts it at x 40-792, y 310-521: 752 x 211, three columns of ten names. Thirty names a page, and nothing says which page is showing (already found as R20-3 and still true).
6. **Two key arrangements.** PART keys (render, 785-804) have the LED to the left and the number to the right. Every other key has the LED above and the label below. Neither is declared as a pattern.
7. **Discrete values on knobs.** MULTI 1/2 is 36 knobs whose labels are "VOICE 1" to "VOICE 6" three times and "PART 1" to "PART 6" three times: 36 labels carrying 12 different words, and the knob angle does not say "SMR4" or "C#2". MULTI 2/2 adds 12 knobs and 6 keys for the same six voices.
8. **The save dialog leaves the panel.** savePreset (1667-1690) opens the operating system's own alert window ("Save program", "Name for part N:") with a text box and two buttons: no sprite, no 5x7 font, none of the 16 inks.
9. **VIEW has no layout fault of its own.** It is a latch that draws the scope in the display's second line (200 x 8 dots, 400 x 16 px). It owns no page area. Its only layout problem is that its key sits in the unframed top-right corner.

### Why the earlier rounds left this standing
Rounds r17 to r21 (D:\000 software projects\eureka-vst\docs\review\eurythmy\) each took one page and checked it against the rules the panel already had: overlapping label plates, LED states, a missing page number, stepped knobs. None was asked whether the 64 x 128 lattice, the heading rule, or "a page is three knob rows whatever it holds" were right, so the fixes were local and each page kept its own edges. R18-3 (two empty columns on MOD) and R20-3 (no page number in the library) saw symptoms of the same cause and were filed as single findings.

## 2. The proposal

### 2.1 One grid
- **Unit:** a 60 px square. The panel is a lattice of 16 squares across and 10 down, with a 32 px margin on all four sides: **1024 x 664** (today 1088 x 672).
- **Columns:** 16, pitch 60. Column c runs from x = 32 + 60c to 92 + 60c; its centre is **x = 62 + 60c** (62, 122, ... 962). A 48 px knob leaves 12 px to the next knob. Sixteen columns are kept because SEQ needs sixteen steps.
- **Bands:** a band is two squares tall, 120 px. Five bands: T (top block) starts at y = 32, A, B, C (the page) at 152, 272, 392, and R (the fixed bottom row) at 512, ending at 632. One place is therefore 60 x 120, a 1:2 rectangle; the page area is 960 x 360.
- **Knob line:** the middle of each band, where its two squares meet: **y = 92, 212, 332, 452, 572**. Knob centres and key tops sit on it.
- **List rows:** half a square, 30 px. Row lines are at y = 182 + 30k (k = 0 to 10) through the page area. Every knob line is also a list row line, so a list in one module lines up with the knobs in the next.
- **Gutter:** 4 px, the same across and down (every frame is drawn 2 px inside its places).
- **Screws:** the four corner screws stay 8 px from the edges, at (8, 8), (1000, 8), (8, 640), (1000, 640). The two centre screws go; they would sit on the frames.
- If a host's window border eats width, both side margins can drop to 16 px (panel 992 wide) with nothing else moving.

### 2.2 One module frame
A module covers whole places: columns a to b, one or more bands.
- **Rectangle:** left = 34 + 60a, right = 90 + 60b, top = band start + 2, bottom = band end - 2. One band gives a frame 116 px tall.
- **Outline:** 1 px, ink 6 (#474a50), square corners.
- **Title band:** the top 12 px of the rectangle, filled ink 6, title in ink 8 (white) 5x7 capitals, text at left + 6, top + 3.
- **Body:** stays the flat black plate, ink 2. No tint (the flat plate is the user's decision, and the sprites' shadows are drawn for it).
- **Inside a one-band module,** measured from the band start Y: title band Y+2 to Y+14; knob Y+36 to Y+84 (centre Y+60); knob label Y+92 to Y+99; frame's bottom line at Y+117. A key: LED Y+44 to Y+52, key Y+60 to Y+76, label Y+92 to Y+99. These are today's offsets from the knob centre, unchanged, so no sprite is redrawn.
- **Count window:** a title band may end, flush right, in a small display window: ink 10 fill, the height of the band, ink 12 text, 4 px padding. It is the only moving text allowed on a frame.

Three materials, and nothing else: **controls** (the existing sprites), **print** (white or grey 5x7 text on the plate, never changes) and **glass** (ink 10 with ink 12 lit and ink 11 unlit, for anything that changes: the display, lists, tables).

Two key arrangements, both declared:
- **Column key** (key rows): LED above, label plate below, as today.
- **Row key** (lists): on a list row line y: LED 8 x 8 at (left + 14, y - 4), key at (left + 26, y - 8), label plate 52 x 11 at (left + 66, y - 6), then print or glass text from left + 130, text top y - 4. This is the PART block's arrangement, so PART stops being an exception.

### 2.3 Fill rule for sparse pages
**Every page covers all 48 places with frames; no place is left outside a module. A module claims places in this order: (1) its controls at normal size and pitch, (2) its own readout on glass, (3) print that explains it.** Nothing is stretched, no control is invented to fill space, no ornament is added.

Reasons:
- The window does not change height per page. The PAGE keys would move under the mouse, and plug-in hosts handle a resizing window badly.
- Modules that span the grid give every page the same outer edges (x 34 and 990, y 154 and 510), which is the thing the sparse pages lack today.
- The print used is text that already exists in the code and is hidden: each extra's one-line description (Extras.cpp:12-41), the notes on the option and set-all keys, the jumper note (PageModel.h:111). Printed tables of what a switch does are ordinary on hardware (parameter charts on the panel).
- Where the values are discrete (MULTI, the library), a glass table replaces a field of knobs, and the freed places go to a readout that was squeezed into the display (SEQ step bars, key ranges).
- A consequence: MULTI 2/2 stops existing. Its content becomes columns of one table.

### 2.4 Fixed blocks (every page)
| Module | Places | Frame | Contents |
|---|---|---|---|
| PART | T, cols 0-2 | x 34-210, y 34-150 | six row keys on rows y = 62, 92, 122; parts 1-3: LED x 48, key x 60, number x 98; parts 4-6: LED x 136, key x 148, number x 186 |
| logo | T, cols 3-12 | no frame | logo sprite 168 x 24 at (214, 34), its left edge on the display's |
| display | T, cols 3-12 | glass x 214-810, y 70-150 | 596 x 80 (today 624 x 80); the 556 px dot field keeps a 20 px bezel each side |
| EDIT | T, cols 13-15 | x 814-990, y 34-150 | SIZE key at column 13 (x 842), DATA knob at column 14 (x 902), VIEW key at column 15 (x 962), knob line y = 92 |
| PART SETUP | R, cols 0-7 | x 34-510, y 514-630 | eight knobs, line y = 572 |
| PAGE | R, cols 8-11 | x 514-750, y 514-630 | SYNTH, MOD, SEQ, MULTI |
| SETUP | R, cols 12-13 | x 754-870, y 514-630 | OPTIONS, EXTRAS |
| PROGRAM | R, cols 14-15 | x 874-990, y 514-630 | LIBRARY, SAVE |

The logo and the display together are exactly as tall as the frames beside them (24 + 12 + 80 = 116), so the top block has one top edge (34) and one bottom edge (150).

### 2.5 LIBRARY
| Module | Places | Frame | Contents |
|---|---|---|---|
| TAGS | A, cols 0-14 | x 34-930, y 154-270 | fifteen column keys (ALL and the 14 tags) at x = 62 + 60c, line y = 212 |
| FILES | A, col 15 | x 934-990, y 154-270 | RESCAN |
| PROGRAMS | B-C, cols 0-13 | x 34-870, y 274-510 | glass x 35-869, y 286-509. Seven name columns, each two grid columns (120 px) wide: text left at x = 40 + 120j, up to 18 characters. Thirteen lines at 16 px: text top y = 298 + 16k. 91 names a page (today 30). Selected name: lit bar 116 x 16 with dark text. Count window in the title band: "1-91 OF 312" |
| LIST | B, cols 14-15 | x 874-990, y 274-390 | UP at x 902, DOWN at x 962, line y = 332 |
| PROGRAM | C, cols 14-15 | x 874-990, y 394-510 | LOAD at x 902, INIT at x 962, line y = 452 |

LOAD and INIT sit directly above LIBRARY and SAVE in the bottom row's PROGRAM module: same title, same two columns, one family. Right-hand edges: 930/990 on band A, 870/990 below; the dead strip is gone.

### 2.6 EXTRAS
| Module | Places | Frame | Contents |
|---|---|---|---|
| EXTRAS | A-C, cols 0-12 | x 34-810, y 154-510 | a table of eleven row keys on rows y = 182 + 30k: MASTER on row 0, then the ten extras in their present order. LED x 48, key x 60, label plate x 100-152. Each description already has the form "what it does. Off: what off means", so it is printed in two columns: WHEN ON from x = 164 (longest 32 characters), WHEN OFF from x = 464 (longest 35 characters, ends at 673). The title band carries the column headings: EXTRAS at x 40, WHEN ON at x 164, WHEN OFF at x 464, and a count window ("7 OF 10", "HARDWARE", "ALL ON"). A 1 px ink 6 rule at y = 197, x 40-804, sets MASTER apart |
| SET ALL | A-C, cols 13-15 | x 814-990, y 154-510 | three keys, one per band, on the knob lines y = 212, 332, 452: key at (828, line - 8), label plate at (868, line - 6): HARDWARE, ALL ON, DEFAULT. Under each, its existing note in grey print at x 828, text tops line + 16 and line + 32, 26 characters a line: "EVERY EXTRA OFF: PLAYS AS / THE HARDWARE", "EVERY EXTRA ON", "SAVED AS THE DEFAULT FOR / NEW INSTANCES" |

Eleven switches fill the eleven list rows exactly. Two frames, two right edges (810, 990), top 154, bottom 510.

### 2.7 OPTIONS
Left half is how the panel looks, right half is how it sounds. Every choice is a row key with its existing note printed beside it. Left half: LED x 48, key x 60, plate x 100, print from x 164. Right half: the same plus 480 (528, 540, 580, 644).
| Module | Places | Frame | Rows |
|---|---|---|---|
| THEME | A, cols 0-7 | x 34-510, y 154-270 | y 182 PIXEL "PIXEL FACEPLATE"; y 212 PANEL "HARDWARE PANEL"; y 242 one line of grey print |
| SIZE | B-C, cols 0-7 | x 34-510, y 274-510 | y 302, 332, 362, 392, 422: 0.75X, 1X, 1.5X, 2X, FIT, each with its window size ("768 X 498", "1024 X 664", "1536 X 996", "2048 X 1328", "LARGEST THAT FITS THE SCREEN"); y 452 grey print "THE SIZE KEY BESIDE THE DISPLAY STEPS THROUGH THESE" |
| OVERSAMPLING | A, cols 8-15 | x 514-990, y 154-270 | y 182 2X "FILTER OVERSAMPLING 2X"; y 212 4X "FILTER OVERSAMPLING 4X"; y 242 one line of grey print |
| SMR4 JUMPER | B-C, cols 8-15 | x 514-990, y 274-510 | y 302 4-POLE "EVERY SMR4 CARD: 24 DB/OCT (4TH STAGE)"; y 332 2-POLE "EVERY SMR4 CARD: 12 DB/OCT (2ND STAGE)"; y 392 and 422 the jumper note (125 characters, two lines from x 528); y 452 "PER VOICE: THE MULTI PAGE" |

Eleven choices, four frames, the same row lines as EXTRAS. The two "2X" plates that R20-7 found confusable now sit in different frames, each with its meaning printed next to it. The two "one line of grey print" lines and the SIZE line are new wording and need writing by someone who knows the settings; everything else is text the code already holds.

### 2.8 SEQ
First half (lengths, arpeggiator, the two sequences):
| Module | Places | Frame | Contents |
|---|---|---|---|
| LENGTH | A, cols 0-2 | x 34-210, y 154-270 | SEQ 1, SEQ 2, NOTES knobs at x 62, 122, 182, line y = 212 |
| ARPEGGIATOR | A, cols 3-7 | x 214-510, y 154-270 | MODE, DIR, OCTAVE, PATTERN, DIVIDER at x 242 to 482 |
| STEPS | A, cols 8-15 | x 514-990, y 154-270 | glass x 515-989, y 166-269. Two rows of sixteen bars, bar 24 wide at x = 530 + 28i. Sequence 1: y 174-214 (height is the step value). Sequence 2: y 222-262. Playing step drawn reversed; steps past the length in the unlit ink |
| SEQUENCE 1 | B, cols 0-15 | x 34-990, y 274-390 | sixteen knobs, line y = 332, step LED beside each number as today |
| SEQUENCE 2 | C, cols 0-15 | x 34-990, y 394-510 | sixteen knobs, line y = 452 |

The STEPS window is the bar picture the display already draws for this page, given the seven places that are empty today plus column 8 (ARPEGGIATOR moves one column left to close the hole at column 3). The display goes back to showing name and value.

Second half: NOTES (band A), VELOCITY (band B), GATE (band C), each cols 0-15, frame x 34-990. Already full; it only gains frames. Step n is in column n on all five step rows of both halves. Sixteen knobs a row is the classic step-sequencer arrangement and the values are near-continuous, so I keep knobs here; the MULTI fault does not apply.

### 2.9 MULTI (one page; 2/2 goes)
| Module | Places | Frame | Contents |
|---|---|---|---|
| VOICES | A-B, cols 0-7 | x 34-510, y 154-390 | glass table. Heading row y = 182 in small 5x7 text, unlit rule at y = 197, voices 1-6 on rows y = 212, 242, 272, 302, 332, 362. One grid column per cell: VOICE (col 0), PART (1), CARD (2), JUMPER (3), POLE MIX (4), FLAVOUR (5-6), OUTPUT (7) |
| PARTS | A-B, cols 8-14 | x 514-930, y 154-390 | glass table, same rows: PART (col 8), CHANNEL (9-10), KEY LOW (11-12), KEY HIGH (13-14) |
| ASSIGN | A-B, col 15 | x 934-990, y 154-390 | MODE knob at (962, 212), UNISON knob at (962, 332) |
| KEY RANGES | C, cols 0-15 | x 34-990, y 394-510 | glass x 35-989, y 406-509. 128 notes at 7 px: note n at x = 64 + 7n. One bar per part, 8 px tall, at y = 412 + 12p, part number at x 46. Keyboard strip y 486-502 |

Table values are drawn in the main display's character size (10 x 14 glyph, 14 px advance; four characters are 52 px in a 60 px cell). A cell with no effect (POLE MIX on a voice without a 4P card, JUMPER without an SMR4 card) shows "--" in the unlit ink. The touched cell is drawn reversed and is what the DATA knob edits; dragging up or down on a cell or turning the wheel steps it; clicking a JUMPER cell flips it. In KEY RANGES, dragging a bar's end sets low or high and dragging its middle moves both; the edited part's bar is solid, the others outlined. 54 knobs and keys become two tables, two knobs and one strip, and all 48 places are used.

### 2.10 VIEW
No change of placement. VIEW remains a state of the display (scope in the second line, as a character display would do it), and its key gets a home in the EDIT frame.

### 2.11 Save dialog
Replace the operating system's window with a page in the page area, built on the LIBRARY page so that the existing names are in view while naming:
| Module | Places | Frame | Contents |
|---|---|---|---|
| NAME FOR PART n | A, cols 0-11 | x 34-750, y 154-270 | glass strip x 48-736, y 190-234, the name in the display's character size starting at x 56, cursor cell reversed; grey print at y = 244: "TYPE, OR TURN DATA TO CHANGE THE LETTER UNDER THE CURSOR" |
| CURSOR | A, cols 12-15 | x 754-990, y 154-270 | LEFT, RIGHT, DELETE, CLEAR at x 782, 842, 902, 962 |
| PROGRAMS | B-C, cols 0-13 | x 34-870, y 274-510 | the library list unchanged; clicking a name copies it into NAME |
| LIST | B, cols 14-15 | x 874-990, y 274-390 | UP, DOWN |
| PROGRAM | C, cols 14-15 | x 874-990, y 394-510 | WRITE at x 902, CANCEL at x 962. WRITE's LED is green for a new name and orange when the name replaces an existing program; the display's second line says which |

Any PAGE key cancels. The four CURSOR keys are the one place this proposal adds controls; they are there so the dialog works with the mouse alone.

### 2.12 The other pages on this grid
- SYNTH: today's groups unchanged at 60 px pitch. Band A: OSC 1 (0-3), OSC 2 (4-7), MIXER (8-15). Band B: FILTER (0-4), VOICE LFO (5-6), ENV 1 (7-10), LFO 1 (11-13). Band C: ENV 2 (0-3), LFO 2 (4-6), ENV 3 (7-10), LFO 3 (11-13). The three spare places become one OUT module, cols 14-15 over bands B and C (x 874-990, y 274-510): GAIN at (902, 452) and, above it, a six-bar voice level window on glass.
- MOD: fourteen slots are two tables of seven list rows (cols 0-7 and 8-15, bands A-B, rows y = 182 to 362), with the modifiers in band C.

## 3. How it reads at 0.75x (768 x 498)
- Lattice 45 px, band 90, margin 24, title band 9 px with letters about 4 x 5, knob 36 with 9 px between knobs.
- Titles (white on grey) and the display-size table values (about 7 x 10) stay easy to read. Tables are the reason MULTI survives this size; 36 knob angles would not.
- Grey print is the first thing to fail: 4 x 5 grey letters on black are at the limit. At this size the print should switch from ink 7 to ink 8 (white).
- The library's 91 small names are at the limit too. If they prove unreadable, halve the lines (line pitch 32, 6 lines, 42 names) at this size only.
- Not everything lands on whole pixels: the 30 px list row becomes 22.5, the 2 px inset 1.5, and a 36 px knob cannot be centred in a 45 px column (4 px one side, 5 the other). If 0.75x is made by shrinking the finished 1x picture this does not matter; if it is drawn from the rules, rows alternate 22 and 23 px and the 1 px outline must be forced to 1 px.

## 4. What breaks this proposal
1. **Side padding is tight.** A knob's disc is 8 px from its frame's line but 20 px from the next disc. No 16-column framed layout under 1024 can do better; if that looks cramped, draw frames on the lattice lines with no gutter (10 px each side, neighbours sharing one line).
2. **Nine-character labels.** At 60 px pitch a 9-character label plate is 57 px, 3 px from its neighbour. The key code's limit (line 553) must drop from 62 to 58 px and any two long neighbours be checked.
3. **SET ALL on EXTRAS is the weakest module:** three keys and five lines of print in nine places. It is on the grid and aligned to the knob lines, but it is the emptiest frame in the system.
4. **OPTIONS needs three lines of new print,** and print can go stale when a setting changes meaning.
5. **Everything moves.** Row pitch 128 to 120, column pitch 64 to 60, the display 28 px narrower, the centre screws gone: every reference picture and position test is redone, at all sizes.
6. **Glass tables and the save page are new code,** not rearrangement: cell hit-testing, DATA knob focus per cell, screen-reader entries per cell, and text entry inside a plug-in window, where some hosts take the keyboard. The CURSOR keys and DATA knob are the fallback.
7. **MULTI loses its second half,** so the MULTI key's second press has nothing to turn to, and the pixel theme's page model no longer matches one-to-one.
8. **Two frames titled PROGRAM** are stacked on the LIBRARY and save pages. Deliberate, but arguable.
9. **Width has no slack:** exactly 1024. The 16 px margin fallback (992) is the only reserve.
10. **Fifteen columns would be roomier** (64 px pitch fits 1024) and another reviewer may propose it; it fails only because SEQ needs sixteen steps in a row.
