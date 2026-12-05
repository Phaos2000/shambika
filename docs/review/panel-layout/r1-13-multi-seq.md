# r1-13 - MULTI and SEQ as tables instead of knob grids

Reviewer 13, read-only. Angle: the MULTI page, then the SEQ page.
All coordinates are 1x panel pixels (unit 16 px). x ranges are "left..right" with the right edge exclusive.

Sources read:
- D:\000 software projects\eureka-vst\docs\review\panel-layout\BRIEF.md (all, including the widened scope and the binding constraint M58)
- D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp (`multiPage` 1042-1091, `seqPage` 979-1040, `knob` 444-469, `cardKnob` and card helpers 471-542, `drawLcd` 634-775, `drawText` 395-422, part keys 785-804) and HardwarePanelView.h
- D:\000 software projects\eureka-vst\plugin\source\PluginParameters.cpp 60-187 (multi parameters), D:\000 software projects\eureka-vst\plugin\engine\parameters.cc 133-153 and 285-354 (part and sequencer parameters), D:\000 software projects\eureka-vst\plugin\engine\controller_tables.h 21, D:\000 software projects\eureka-vst\plugin\source\PageModel.h, D:\000 software projects\eureka-vst\plugin\source\Extras.cpp 19-21
- D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp 1110-1309 (multi) and 1325-1456 (seq): the other theme
- Pictures in D:\000 software projects\eureka-vst\docs\review\panel-layout\: user-screenshot-multi.png, current\hardware\multi-1x.png, multi-cards-1x.png, seq-1x.png, seq-arp-1x.png
- D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-11-mod-matrix.md (the MOD table proposal; I use its row pitch, window style and keys so the three table pages are one system) and r1-04-width.md
- Earlier rounds, by search only, not read in full: D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md and D:\000 software projects\eureka-vst\docs\review\eurythmy\r03, r19, r20, r21

Not done: nothing was built or drawn. All numbers are from the code and from arithmetic, not from a rendering.

## 1. Findings, ranked

### MULTI

**M1. 56 settings, and none can be read from the panel (blocking).**
MULTI 1/2 has 38 knobs (HardwarePanelView.cpp 1046-1068), MULTI 2/2 has 12 knobs and 6 keys (1071-1090). Every one is a choice from a short list: part (7 values), filter card (3), output (2), MIDI channel (17), key low and key high (128 note names), voice mode (3), unison (6), pole mix (15), flavour (4), jumper (2) (PluginParameters.cpp 135-187). The knob picture has 31 pointer positions and no printed scale (line 453). A channel step moves the pointer by under 2 positions; a key range must move 4 semitones before the pointer moves at all. The value is printed only on the display, for one knob, for 2.5 seconds after touching it (`drawLcd` 658-676). To read the whole setup: 56 touches.

**M2. The labels carry almost nothing (high).**
"VOICE 1" to "VOICE 6" and "PART 1" to "PART 6" are printed 36 times on MULTI 1/2 and 18 more times on 2/2 (lines 1051, 1061, 1076). Each label says only which column it is in. The text budget of the page is spent on column numbers and none on values.

**M3. One part's key range is cut in two, 128 px apart, and the six ranges cannot be compared (high).**
KEY LOW is the knob row at y 352, KEY HIGH the row at y 480 (lines 1057-1058, 1063-1064). Splits and layers, which are the whole point of a key range, are relations between ranges; nothing on the page draws one.

**M4. A voice's filter card and that card's settings are on two different halves (high).**
The card is chosen on MULTI 1/2 row 1; its pole mix, flavour and jumper are on MULTI 2/2. On 2/2 the right 640 px (x 408..1048) of the page is empty (multi-cards-1x.png). The jumper also exists in two more places: as an all-voices pair on OPTIONS, and inside the stored card choice ("SMR4 2-pole", PluginParameters.cpp 69). Earlier rounds listed this as R04-4 and R07-5 and left it open.

**M5. Rows pair things that have nothing to do with each other (medium).**
The left block (columns 0-5, x 40..408) is about voices, the right block (columns 7-12, x 488..856) about parts, and both are numbered 1-6 on the same three rows. So "VOICE 3 filter card" stands level with "PART 3 key low". Level and equally numbered reads as related; it is not.

**M6. The page is wider than the screen and has holes (medium).**
The VOICES group (MODE, UNISON) spans x 936..1048: 24 px past the 1024 px limit, and completely outside the user's 908 px window (user-screenshot-multi.png). Columns 6 and 13 are empty (two 80 px gaps), and rows 1-2 of columns 14-15 are empty (112 x 256 px).

**M7. Key low and key high cannot be set to a chosen note by dragging (medium).**
They have 128 values, more than the 64 that count as stepped (PageModel.h `kMaxSteppedChoices`), so they drag as continuous knobs: 200 px for the whole range, about 1.6 px per note.

### SEQ

**S1. The 16 pattern notes are 16 unlabelled knobs (blocking).**
SEQ 2/2 row 0 (line 998): 128 note values on 31 pointer positions, about 4 semitones per position, labelled "1" to "16". The melody cannot be read at all. The pixel theme prints the note name on each step (PixelFaceplateView.cpp 1325-1456).

**S2. Eight settings on SEQ 1/2 row 0 are discrete values on knobs (high).**
Lines 1028-1037: three lengths (1..32), arp mode (3 names), direction (6 names), octaves (1..4), rhythm (22 fixed patterns, controller_tables.h 21) and divider (15 clock divisions, parameters.cc 150-153). Same fault as MULTI. Columns 9-15 of that row (x 600..1048) are empty.

**S3. Nothing shows where a sequence ends (high).**
The lengths are three knobs at the top left; the 16 step knobs below look the same whether a step is inside the length or not. The rhythm is one of 22 patterns of 16 steps and is never drawn.

**S4. The steps run past the screen (high).**
16 columns end at x 1048. In the user's 908 px window steps 15 and 16 are cut off and step 14 is clipped.

**S5. The page shows the same data two unrelated ways (medium).**
The display draws two 16-step bar rows (`seqBarCells` 580-632) while the panel shows knobs. The bars are the readable form, and they are the small ones.

**S6. Not a fault: sequence 1, sequence 2 and velocity are real amounts.**
32 step values (0..255) and 16 velocities (0..127) are continuous, so a knob is not wrong for them. A bar row is still better, because the shape of the sequence is what the user wants to see, and a bar row needs 48 px per step where a knob needs 64.

### Why the earlier rounds left this standing
EURYTHMY_REVIEW.md and r19 measured these pages against their own knob grid: dead controls drawn live (R19-1), one-column gaps (r03), the card knob not following the 10 px drag rule (R21-1), jumper LEDs (H10, R20-6). All were fixed or logged, and all accepted the knobs. The two faults that mattered, the card separated from its settings (R04-4) and the empty areas (R07-5, R07-6), were noted and explicitly "not repeated". As r1-11 says of MOD: the rounds asked whether each part sits on the grid, not whether it is the right part.

## 2. Proposal

In short: MULTI becomes one page with a voice table, an allocation box and a part table with a keyboard. SEQ becomes one page of step rows. Neither page has a second half. Neither page has a knob: the DATA knob edits the selected cell, which is how the real Ambika works (one encoder, a display, and pages).

### 2.1 Grid shared by both pages (and by the MOD table in r1-11)
- Panel 1024 px wide: 15 knob columns at the present 64 px pitch, centres x 64 ... 960. Content edges x 40 and x 984 (width 944). Module edges stay on today's rule ends: left edges at 40 + 64k, right edges at 88 + 64k, 16 px between modules.
- Every edge below is a multiple of 4, so 1.5x and 0.75x land on whole pixels.
- Table row pitch 24 px. Text top at row top + 8. This is r1-11's row.
- Two modules stacked. Each: head line with text top 10 px above the rule, 1 px rule (ink 8, as `head`), 8 px, a body of 6 rows = 144 px.
  - Module A: head text top y 182, rule y 192, body y 200..344.
  - Module B: head text top y 374, rule y 384, body y 392..536.
  - Row 3 is untouched: head text top y 566, rule y 576.
- The three rules are 192 px apart (192, 384, 576) = one and a half knob rows. Body bottom to next head is 30 px both times. The rows sit on the same lines as r1-11's 14-row MOD table (its rows 0-5 and 8-13; rows 6-7 are the break between modules).
- If the panel-wide knob row pitch changes: module pitch = 1.5 x knob row pitch, table row pitch = (module pitch - 48) / 6. For 128 that is 24 px; for r1-04's 112 it is 20 px.
- Body: the existing recessed window (`drawList` 1209-1249): fill ink 3, top and left edge ink 1, bottom and right edge ink 6.
- Column heads stand on the head line in ink 8 and take the place of a section title, as in r1-11.

### 2.2 Three kinds of cell, one rule
- **Option strip**: a setting with up to 7 values. All values are printed side by side in the row, one fixed-width box each. The chosen one is on the white plate (ink 8 plate, ink 2 text: the library's selected-row mark; plate = text width + 4 by 11 px, top at row top + 6). The others are ink 7. This is a rotary switch with its positions printed.
- **Value cell**: a setting with more than 7 values. One value in ink 8.
- **Bar**: an amount or a range, drawn as an ink 8 rectangle.
- A cell with no effect shows a single "-" in ink 7 and does not edit; the display says why (today's "no effect" text, lines 1081-1082).

### 2.3 MULTI, module A left: VOICE table, x 40..664 (knob columns 0-9)
Rows: voice 1 to 6, row top y = 200 + 24 x (voice - 1).

| column | x | head (text left) | content |
|---|---|---|---|
| pad | 40..48 | | |
| VOICE | 48..80 | "VOICE" at 48 | LED sprite at x 48, y row top + 8: orange while the voice sounds (`voiceLit`), else off. Number at x 64. |
| PART | 88..256 | "PART" at 88 | strip, 7 boxes of 24: OFF at 88, then 1-6 at 112, 136, 160, 184, 208, 232 |
| CARD | 264..360 | "CARD" at 264 | strip, 3 boxes of 32: SVF 264, 4P 296, SMR4 328 |
| POLE MIX | 368..416 | "POLE MIX" at 368 | value cell, text left at 370. On a 4P card: the 15 pole mixes (LP4 ... P+LP). On an SMR4 card: 4-POLE or 2-POLE, which is the jumper. On an SVF card: "-". |
| FLAVOUR | 424..584 | "FLAVOUR" at 424 | strip, 4 boxes of 40: LIQUID 424, MS 464, WOBBLY 504, WHACKY 544. "-" unless the card is 4P. |
| OUTPUT | 592..656 | "OUTPUT" at 592 | strip, 2 boxes of 32: MAIN 592, OWN 624. "-" when the OWN OUTPUTS extra is off. |
| pad | 656..664 | | |

8 px between columns. Sum 624. Pole mix and flavour also show "-" when the 4P MODES extra is off, as today.

This is where MULTI 2/2 goes: its three rows become two columns beside the card they belong to. The jumper stops being a separate key because a voice has either the pole mix (4P) or the jumper (SMR4), never both. The stored jumper is kept while another card is chosen, as now (`jumperMemory`).

### 2.4 MULTI, module A right: ALLOCATION, x 680..984 (knob columns 10-14)
Head "ALLOCATION" at x 680. Same window, y 200..344, same 24 px rows.
- Row 0 (y 200): caption "MODE" in ink 7 at x 688; strip, 3 boxes of 64: PER PART 744, CYCLIC 808, POLY 872.
- Row 1 (y 224): caption "UNISON" at x 688; strip, 6 boxes of 24: 1-6 at 744 ... 864 (the same 24 px box as PART).
- Rows 2-5 (y 248..344): up to four lines of ink 7 text, 48 characters each, left at x 688, saying in plain words what the chosen mode does. The pixel theme already prints this (PixelFaceplateView.cpp 1244-1254); the hardware theme has nothing. This is the fill rule: a three-way named choice gets its explanation beside it.
- A strip whose extra is off (Extras.cpp 19-21) shows "-".

### 2.5 MULTI, module B: PART table, x 40..984
Rows: part 1 to 6, row top y = 392 + 24 x (part - 1).

| column | x | head | content |
|---|---|---|---|
| pad | 40..48 | | |
| PART | 48..80 | "PART" at 48 | LED at x 48: green on the edited part, orange while it sounds (the PART keys' rule, line 796). Number at x 64. |
| PROGRAM | 88..184 | "PROGRAM" at 88 | program name, 16 characters, with "*" when changed. Print only. |
| CH | 192..224 | "CH" at 192 | value cell: ALL, 1 ... 16 |
| VOICES | 232..280 | "VOICES" at 232 | six 8 px slots; slot v shows the voice number if that voice plays this part, else nothing. Print only. It answers "does this part have any voices" without reading the other table. |
| LOW | 288..320 | "LOW" at 288 | value cell: note name |
| HIGH | 328..360 | "HIGH" at 328 | value cell: note name |
| KEYS | 368..880 | keyboard | range bar, see below |
| VOLUME | 888..976 | "VOLUME" at 888 | bar x 888..952 (1 px per 2 steps, row top + 8 to + 16, track ink 5, fill ink 8) and the number right-aligned to x 976 |
| pad | 976..984 | | |

Sum 944. The other per-part settings in the code (voicing, legato, pan, glide, octave, tune, spread; parameters.cc 285-305) stay where they are, on row 3 PART SETUP, which shows the edited part. A click anywhere in a part row makes that part the edited part, so row 3 is always the rest of the selected row. Volume alone is repeated in the table because balance between parts is a comparison across rows.

**The keyboard.** 128 notes at 4 px each = 512 px; note n is at x 368 + 4n. Middle C (note 60) is at x 608.
- Head: a keyboard strip in place of a head word, y 372..382 (10 px, ending 2 px above the rule). Each natural note: 4 x 10 px ink 8. Each sharp: top 6 px ink 1, bottom 4 px ink 8. A 1 px ink 1 seam at the left edge of every F and C.
- Body: a 1 px vertical line in ink 5 at every C (x = 368 + 48k, k = 0..10) through all six rows; the line at middle C is ink 7.
- Each row: an ink 8 bar from x 368 + 4 x low to x 368 + 4 x (high + 1), y row top + 8 to + 16. A one-note range is 4 px wide. The bar is ink 7 if no voice plays the part.
- Splits and layers are now read by looking down the column.

### 2.6 Editing model (MULTI and SEQ; the same as r1-11 where it overlaps)
One cell on the page is the selected cell. It is what `focused` is today.

Marks:
- Selected cell: a 1 px ink 8 frame, from cell left - 2 to cell right + 2, row top + 3 to row top + 21. Around a strip it frames the whole strip.
- Its row: fill ink 5 instead of ink 3, window edge to window edge.
- The white plate is not the cursor in these tables; it means "the chosen value", as in the library.

Mouse:
- Option strip: a press on a box chooses that value and selects the cell. One click, no stepping. (The card goes through `setCard` so the jumper is kept.)
- Value cell: a press selects it. Drag up or down steps it, one value per 10 px (`kStepDragPixels`). LOW and HIGH use this stepped drag too, with Shift = one octave per 10 px. Double click = default.
- Key range bar: press within 8 px of an end and drag sideways to move that end; press the middle and drag to move both. The note under the pointer is (x - 368) / 4, so the bar end stays under the pointer.
- Volume bar: drag sideways, 1 px per 2 steps, Shift = fine.
- Wheel over a cell: one step per notch (`wheelSteps`), and the cell becomes selected. Shift + wheel on LOW, HIGH or the bar: one octave.
- Shift + press or Shift + step on a voice cell applies the value to all six voices. This replaces the all-voices jumper keys on OPTIONS.

DATA knob: steps the selected cell, as it steps `focused` today. On the bar it moves the end touched last.

Keys (as r1-11 proposes for MOD):
- Left / Right: previous / next cell in the row. Up / Down: same column, previous / next row; from voice 6 down goes to part 1.
- "+" or "=" and "-": one step. Page Up / Page Down: 8 steps (an octave is 12: Shift with "+" / "-").
- Enter or Space: next value (useful on strips). Delete or Backspace: default.
- 1-6: choose the edited part, as now. On MULTI the part row follows.

The display, in the existing two-line form (section and label to column 24, then the value; second line the note):
```
voice 3 part            part 2
part 2: ch 2  keys c2 to b4
```
```
part 2 keys             c2 - b4
36 notes  voices 2 4 6
```
```
voice 5 pole mix        2-pole
smr4 jumper: 12 db/oct, else 24 db/oct
```
After 2.5 seconds it returns to "part N program" and "multi", with no "1/2". A second press of MULTI does nothing.

### 2.7 SEQ: one page of step rows
Label column x 40..216 (176 px). 16 steps of 48 px: step s (0-15) is x 216 + 48s .. 264 + 48s, centre 240 + 48s. Total 944, x 40..984. Step numbers 1-16 stand on each module's head line, centred on the step.

**Module A, head "ARP AND PATTERN" at x 40, body y 200..344:**

| row | y | label column | steps |
|---|---|---|---|
| settings | 200..224 | (the row runs full width, below) | |
| RHYTHM | 224..248 | "RHYTHM" at x 48; value cell x 96..208 (which of the 22) | print only: an 8 x 8 ink 8 square for a step that plays, a 2 x 2 ink 6 dot for one that does not, centred |
| NOTE | 248..272 | "NOTE" at 48; "LENGTH" at 120, value right-aligned to 208 | note name, centred, ink 8 (ink 7 on a rest) |
| VELOCITY | 272..320 | "VELOCITY" at 48 | bar x 224 + 48s .. 256 + 48s, bottom y 316, height 1 + value x 39 / 127 |
| GATE | 320..344 | "GATE" at 48 | LED sprite at x 236 + 48s, y 328: off = rest, green = note, orange = tie (today's rule, lines 1006-1008) |

Settings row, y 200..224, captions in ink 7:
- "MODE" at x 48; strip, 3 boxes of 56: KEYS 80, ARPEGGIO 136, PATTERN 192.
- "DIRECTION" at x 264; strip, 6 boxes of 60: UP 328, DOWN 388, UP&DOWN 448, AS PLAYED 508, RANDOM 568, CHORD 628.
- "OCTAVES" at x 704; strip, 4 boxes of 24: 1-4 at 752 ... 824.
- "STEP" at x 864; value cell x 896..976 (1/1 ... 1/96).

**Module B, head "SEQUENCE 1 AND 2" at x 40, body y 392..536:**
- SEQ 1: y 392..464. SEQ 2: y 464..536. Label "SEQ 1" / "SEQ 2" at x 48, text top lane top + 8; "LENGTH" at x 120 and its value right-aligned to x 208 on the same line.
- Bars x 224 + 48s .. 256 + 48s, bottom at lane bottom - 4, height 1 + value x 63 / 255 (4 steps of value per pixel).

Length and playing step:
- End mark: a 2 px ink 8 vertical line at x 215 + 48 x length, the full height of the lane (for the pattern: y 248..344, across NOTE, VELOCITY and GATE). Steps past it are drawn in ink 6. Dragging the mark sets the length.
- Playing step: that step's box filled ink 5, separately in each lane (`currentStep (part, 0..3)` already gives the four positions).

Editing: the model of 2.6. In addition:
- Bars: a press sets the bar to the pointer's height; holding and moving sideways paints the neighbouring steps, so a ramp is one stroke. Shift = fine.
- Notes: drag up or down, one semitone per 10 px; Shift = one octave. Wheel = semitone, Shift + wheel = octave.
- Gate: click steps rest, note, tie, as now.
- The whole RHYTHM row is one cell: wheel, drag or DATA anywhere on it steps through the 22 rhythms and the 16 marks change.
- Display: line 1 as "pattern step 5 note     c#3"; line 2 keeps today's two bar rows, for the module that holds the selected cell.

Result: 72 knobs and 16 keys over two halves become one page; every note name, every length and the rhythm are printed. A row of bars is the slider row of a hardware step sequencer, drawn in the existing inks.

### 2.8 What is used
The LED sprite, the 5x7 font (the panel text uses the display's full letter set, `drawText` 399, so "#", "+", "&" and "/" exist), the rule, the plate, the recessed window, inks 1-8, 13 and 14. No new sprite, colour, texture or font. Knob and key sprites are not used on these two pages.

### 2.9 Other sizes
- 1.5x: every number times 1.5 (row 36, step 72, keyboard 6 px per note).
- 0.75x: every number times 0.75, all whole: row 18, strip boxes 18 / 24 / 30, step 36, keyboard 3 px per note (384 px), bars 30 and 48 px high.
  - What still reads: which box of each strip is chosen (a white block at a position), every LED, the key ranges against the keyboard, the bar shapes, the end marks.
  - What is at risk: text in a 4 x 5 px letter. "C#3" against "C3", "H2LP" against "H3LP", "1/12" against "1/16" each hang on one small glyph. The display, which stays large, carries the exact value. r1-04 is right that 0.75x needs its own drawn 4x5 letters, not a shrunk picture; a shrunk picture would also drop the 1 px cursor frame at random, which is why the selected row is also filled.
  - Today's pages at 0.75x show 38 or 40 identical knobs and the words VOICE n, so nothing is lost.

## 3. What would break this

1. **No knobs on two pages.** The user loves the art. A page of tables may read as a program window set into a panel. The library and the pick lists already look like this, and the real Ambika has no knob per setting either, but it is a judgement the user has to make from a drawn mock-up, which I did not make.
2. **Two cursor marks on one panel.** Knob pages mark the edited control with the white plate; r1-11 keeps the plate as the cursor in the MOD table. Here the plate means "chosen value" and the cursor is a frame, because an option strip needs both marks at once. One rule has to be chosen for MOD, MULTI and SEQ; I would take the frame for all three tables.
3. **Grey with two meanings.** Unchosen options are ink 7, and ink 7 already means "no effect" on knob labels. I avoid the clash by showing dead cells as "-" only. If that still reads wrong, print unchosen options in ink 8 and let the plate alone mark the choice (busier, but one meaning).
4. **Arrow keys.** On knob pages arrows change the value; here they move the cursor. r1-11 has the same break and the same fallback (Tab and Ctrl + arrows).
5. **One click changes a voice's part.** A slip on the PART strip re-routes a voice at once and may cut a held note. A knob needs a drag. There is no undo.
6. **POLE MIX holds two different settings.** The cell edits the pole mix on a 4P row and the jumper on an SMR4 row, and on an SMR4 row a two-way choice sits in a value cell, against the "up to 7 values is a strip" rule. `Control` (HardwarePanelView.h 78-88) and the screen-reader children need per-row logic, in a file another session is editing.
7. **Unknowns in the engine that I did not settle.** (a) Whether the PART column still matters in CYCLIC and POLY mode; if not it must show "-". (b) Which rows the arp mode switches off (rhythm in PATTERN mode, notes in ARPEGGIO mode?); see D:\000 software projects\eureka-vst\plugin\engine\part.cc 231 and 451. (c) What a length of 17 to 32 does with 16 steps: the end mark can only show 1 to 16, so above 16 only the LENGTH number shows it. (d) Low above high: the bar would be empty; the two cells should refuse to cross.
8. **The bars cannot show the MIDI channel.** Two parts with the same range on different channels look like a layer and are not. The CH column is 64 px to the left; the picture alone misleads.
9. **16 characters of program name.** Longer names are cut.
10. **Redraw load.** Four playing-step marks moving at their own lengths, plus six voice LEDs, change the picture more often than today; the panel redraws whole on every change.
11. **Depends on the panel-wide grid.** The x numbers assume content edges 40 and 984 (15 columns of 64). The row arithmetic assumes rules at y 192 and y 576. If r1-04's 1008 x 608 panel is chosen, the row pitch becomes 20 px and the columns must be re-fitted; the cell widths are in 4 px steps so they move without re-thinking, but the pixel numbers above then change.
12. **Volume appears twice** (table and row 3) for the edited part. Same parameter, two pictures; if that offends "one control per setting", drop the column and widen PROGRAM.
