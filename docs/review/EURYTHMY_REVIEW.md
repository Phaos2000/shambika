# Eurythmy review: pixel faceplate and hardware panel (2026-11-29)

Adversarial review of both themes against the eurythmy rule: one declared grid
and proportion, like with like, parts grouped by function. Sources: two
reviewer passes on the 53a7a5d snapshots, plus three user reports on the
installed build (M36-M39). Status column is updated as fixes land; last re-checked 2026-11-29 against 17c8122 plus the R22 fixes.

## User reports (highest priority)

| # | Theme | Finding | Fix | Status |
|---|---|---|---|---|
| U1 | both | No way out of EXTRAS (M39). | Not a bug: any page key leaves EXTRAS. Per the user, a second press of EXTRAS now returns to the page it was pressed on (as OPTIONS opens and closes); no Escape exit or BACK key. Tested in editor_snapshot. | fixed (toggle-back) |
| U2 | pixel | Title (lotus + "Shambika") far too small (M37). | Scale the name plate to the header box so it reads like the hardware's name plate. | built: 16 px high, 2 px strokes, about 95 px wide in the 100 x 38 box |
| U3 | both | FILTER box keeps two empty slots where MODEL/VAR were (M38). | Close the hole: pixel row 1 re-flows to the five filter knobs; hardware section width matches its knobs. | pixel: VOICE LFO moved to x 206 on a 35 px pitch, maker's print centred over rows 1-2; hardware had no hole |

## Hardware panel

| # | Finding | Fix | Status |
|---|---|---|---|
| H1 | ADDITIONS key labels overlap (YAM SHAPE, VOICE ROUTING, OWN OUTPUTS, OUTPUT GAIN, TUNED WHISTLE). | Short labels of at most 9 characters; the full name stays in the description. | fixed (7a74738: labels of 9 characters or fewer, jassert on the plate width) |
| H2 | key() takes the top edge, knobs the centre: SIZE, DATA, VIEW plates do not share a line. | key() by centre y. | fixed (keys centred on the knob line; SIZE, DATA, VIEW share y 95) |
| H3 | PART block off the column grid, LEDs left of the keys. | Snap to colX. | open (PART LEDs still left of the keys) |
| H4 | OUT knob not in a section of its own column. | section(gr,"OUT",15,1,2). | fixed (OUT section of its own) |
| H5 | Library and MOD list windows are framed differently. | One shared list frame, line height U. | open |
| H6 | MOD list: "NOT ON THE HARDWARE" heading is the only grey, right-aligned one. | Same level and alignment as the others. | fixed (R22: the plug-in mark is part of the heading, same ink and left edge) |
| H7 | Top and bottom margins unequal (bottom 23 px). | Rebalance or declare. | open |
| H8 | At 1.5x the heading gap rounds to 5. | Fix the rounding. | open |
| H9 | Library ACTIONS mixes UP/DOWN with file actions. | Separate BROWSE section. | open |
| H10 | Jumper keys show no LED. | Led::Off. | fixed (jumper LEDs show the jumper state, as MULTI 2/2) |

## Pixel faceplate

| # | Finding | Fix | Status |
|---|---|---|---|
| P1 | MOD source/destination list stays open on other pages. | Closed on page change (both themes). | fixed |
| P2 | Synth row 1 hole at x 200-282 after FILTER. | See U3. | fixed (see U3) |
| P3 | Header boxes do not line up with the sections below (PROGRAM 154, SETUP 100). | PROGRAM 152; align to the section grid. | open |
| P4 | MOD page boxes off the knob pitch. | PAGE 10-124, SLOT 130-244, NOTES 250-630. | open |
| P5 | MULTI uses two different six-column grids. | One grid. | open (cards on about 104, PART boxes on about 78) |
| P6 | EXTRAS frame ends at y 324, short of the other pages. | Frame to the page bottom; buttons anchored to the bottom. | open |
| P7 | EXTRAS and OPTIONS captions lowercase dim green. | Uppercase in panel ink. | open |
| P8 | Popups sit at y 97. | kPopY 106. | fixed (17c8122: kPopY 106) |
| P9 | PRESETS bottom buttons not on buttonRow. | buttonRow, left width 310. | fixed (R22: PRESET row on buttonRow across the whole box, READ ONLY in the band) |
| P10 | Maker's print moves between pages. | One column, centre 592. | open (MOD-page print not checked) |
| P11 | SEQ PATTERN band carries hint text. | Move the hint to the display. | open |
| P12 | Display truncates values at 18 characters. | 39 minus value length. | fixed (R22: the name takes every column the value leaves) |
| P13 | Step-knob pitch 38.75 undeclared. | Declare it. | open |
| P14 | AMOUNT label highlight touches the SLOT frame. | One pixel clear. | fixed (band label 1 px clear of the frame) |


## Rounds R11-R21 (second pass, one screen at a time)

Each round's evidence and proposed fix are in D:\000 software projects\eureka-vst\docs\review\eurythmy\rNN-*.md. Status after the re-check of 2026-11-29.

| # | Sev | Finding (short) | Status |
|---|---|---|---|
| R11-1 | med | Focus highlight runs into the section frame | fixed (as P14) |
| R11-2 | low | VOICE LFO band solid, every other band fades | open |
| R11-3 | low | Scope curve 0 px side margin | open |
| R11-4 | low | 1.5x strokes alternate 2 px / 1 px | open |
| R12-1 | med | MOD AMOUNT column left-aligned | fixed (right-aligned) |
| R12-2 | med | Wide gutter before the amount bar | open (narrowed, still wider than 8 px) |
| R12-3 | low | Matrix 9-14 top-anchored | open |
| R12-4 | low | Display shows anonymous "amt" cells | open |
| R12-5 | low | List highlight overhangs its rule | open |
| R12-6 | low | List snapshots show an impossible state | open |
| R13-1 | high | Voice-card OUT button past the card frame | fixed |
| R13-2 | med | VOICE ALLOCATION seam on no grid | fixed (17c8122: 4 pitches wide) |
| R13-3 | low | Middle band off the row grid | open |
| R14-1 | med | Save dialog margins 8 / 16 | fixed (17c8122: 8 / 8, static_assert) |
| R14-2 | med | Save dialog cuts the header bands | fixed (17c8122: top at row 0) |
| R14-3 | med | INIT popup tied to no box | fixed (17c8122: right edge on PROGRAM; code only, no snapshot) |
| R14-4 | med | DETAILS grid stops short of its well | fixed (17c8122: 11 lines always) |
| R14-5 | low | Three text wells, two pitches | open |
| R14-6 | low | Tag buttons two sizes | open |
| R14-7 | low | Action row off the row grid | open |
| R14-8 | low | Scrollbar insets 1 / 5 / 3 | open |
| R14-9 | low | SEARCH cells off-centre | open |
| R14-10 | low | Dialog button gap 8 | fixed (17c8122: 4) |
| R15-1 | med | Step LED covers the knob tick | fixed |
| R15-2 | med | Notes in two notations | fixed (names or "-" in the display) |
| R15-3 | low | Rest step half greyed | open |
| R15-4 | low | Tie bar joins the velocity bar | open |
| R15-5 | low | RHYTHM cells off row 0's centre | open |
| R16-1 | med | Popup button edges wander | fixed (17c8122: equal cells) |
| R16-2 | med | OPTIONS rows differ from hardware | open (pixel has 7 rows; hardware still 4 sections) |
| R16-3 | med | Popup cuts the header bands | fixed (as P8) |
| R16-4 | low | Popup inner margins unequal | open (7 / 7 top and bottom; right still 8) |
| R16-5 | low | EXTRAS three left and right edges | open |
| R16-6 | low | No colours-popup snapshot | open |
| R17-1 | high | VIEW shows only the curve | fixed (4e52028: caption line 1, trace line 2) |
| R17-2 | med | ENV and LFO in one section | fixed (4e52028) |
| R17-3 | med | Unlike controls stacked in cols 5-6 | open (sections split; stacking unchanged) |
| R17-4 | low | Display line pitch not scaled at 1.5x | open |
| R18-1 | med | Check mark at 2x scale on 1.5x | fixed |
| R18-2 | med | Slot numbers are list buttons | fixed (17c8122: print; LIST keys) |
| R18-3 | med | Cols 14-15 empty on MOD 1/2 | fixed (17c8122: LIST row 0, HALF row 2; row 1 left empty) |
| R18-4 | low | Two selected-row styles | open |
| R18-5 | low | 6-character abbreviations in the list | open |
| R19-1 | med | MULTI 2/2 dead controls drawn live | fixed (4e52028) |
| R19-2 | med | Playing step uses the legend plate | fixed (4e52028: LCD bars, LED) |
| R19-3 | med | VELOCITY / GATE show no playing step | fixed (4e52028; code only) |
| R20-1 | high | Factory presets listed twice | fixed (7a74738) |
| R20-2 | high | EXTRAS plates overlap | fixed (as H1) |
| R20-3 | med | Library page position not shown | open |
| R20-4 | med | Lit key disappears into the panel | open |
| R20-5 | med | Two list selection styles; library opens unmarked | open |
| R20-6 | med | Jumper LEDs dark for two states | fixed (as H10) |
| R20-7 | low | Two "2X" plates in one row | open |
| R20-8 | low | Grey means two things | open |
| R20-9 | low | SET ALL shows no state | open |

## Stepped knobs (M48, round R21)

Rule (7bf7089): named lists up to 64 values, switches, short integer ranges and the oscillator range move one value per 10 px of drag at 1x (scaled with the size) and one per wheel notch; continuous knobs and the 140-value LFO rate are unchanged.

| # | Sev | Finding | Status |
|---|---|---|---|
| R21-1 | high | Hardware card knob ignores the 10 px rule | fixed |
| R21-2 | high | Wheel-notch rule never runs on Windows | fixed (accumulated, clamped to 8) |
| R21-3 | med | Pixel continuous drag not scaled with size | fixed |
| R21-4 | med | DATA encoder 6 px, unscaled | fixed (R22: kStepDragPixels scaled with size) |
| R21-5 | med | Long lists exceed the window at 2x | open |
| R21-6 | med | Output gain grids differ (0.5 / 0.1 dB) | open |
| R21-7 | low | Shift fine drag 4x against 5x | open |
| R21-8 | low | Wheel remainder shared between controls | open (kept, not cleared on a new control) |
| R21-9 | low | Wheel ignores horizontal wheels | open (isReversed now honoured) |
| R21-10 | low | SMR4 jumper flips on any wheel direction | fixed (R22: up one way, down the other) |
| R21-11 | low | Pattern velocity 8 per notch | fixed (R22: one per notch) |
| R21-12 | low | Half-step rounding written twice | open |

## Soak test (M49)

ambika_plugin_host_test --soak 240 (2252ac7): chords in real time with the editor painting at 30 Hz for 4 minutes. Audio time per block 379 -> 300 microseconds (falls as caches warm), paint time per frame 4.56 -> 3.15 ms, memory 49.0 -> 49.0 MB. Nothing grows.

## R22 (re-check of 2026-11-29, new findings)

| # | Sev | Finding | Status |
|---|---|---|---|
| R22-1 | med | PRESET action row stops 66 px short of its box; IMPORT row fills its box | fixed (buttonRow across the box; READ ONLY on the band) |
| R22-2 | low | OPTIONS popup cuts the maker's print mid-word | fixed (print off while the popup is open) |
| R22-3 | low | Save dialog right edge 580 and bottom 337 on no grid | open |
| R22-4 | low | MOD 1/2: row DESTINATION, key TARGET | fixed (key reads DEST) |
| R22-5 | low | MULTI EDIT keys lit on some cards look like the focus plate | open |

No high finding is open. What remains open is medium or low (listed above), left for a later pass.
