# r15: pixel faceplate SEQ page as one whole (all sizes)

Sources: D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp (drawSeqPage 1298-1429,
display cells 757-796, valueText 438-458), D:\000 software projects\eureka-vst\plugin\source\PixelGfx.cpp
(Canvas::led 520-525, Canvas::knob 553-585). PNGs: C:\Users\<user>\AppData\Local\Temp\snaps\seq-{1x,1h5x,2x}.png
and seq-pattern-edit-{1x,1h5x,2x}.png, decoded pixel by pixel. Coordinates are 1x canvas pixels unless stated.

Already reported and not repeated: step pitch 38.75 off the columns (R02-08, P13), velocity bar on the tick ring
(R05-1), RHYTHM cell insets (R05-3, R07-8), PATTERN band hint text (P11, R08-10), NOTES / PATTERN naming
(R04-3, R08-5), "06" padding (R08).

| Id | Theme | Page | Size | Finding | Severity |
|---|---|---|---|---|---|
| R15-1 | pixel | seq rows 1-3 | all | Step LED covers the 12 o'clock tick of all 48 step knobs | medium |
| R15-2 | pixel | seq PATTERN + display | all | One note value shown in two notations at once (names on the panel, MIDI numbers in the display; rests "-" vs a number) | medium |
| R15-3 | pixel | seq PATTERN | all | Rest step: velocity bar greys out, its note knob stays fully lit | low |
| R15-4 | pixel | seq PATTERN | all | Tie bar joins the velocity bar, not the knobs; 1 px gap on one side, 2 px on the other (refines R05-1) | low |
| R15-5 | pixel | seq row 0 RHYTHM | all | Rhythm cells not on row 0's knob-centre line (140.5 vs 143); R05-3 and R07-8 give two different fixes (refines both) | low |

## R15-1 Step LED hides the top tick of every step knob (medium)
- Measured (seq-1x.png, SEQUENCE 1 step 1, cx 29, knob centre y 215): LED_OFF (5a1008) block x 27-30, y 197-199.
  The 12 o'clock tick of the ring is at (cx, cy - 16) = (29, 199) and is covered: every step knob on rows 1, 2, 3
  shows 10 ticks. Row 0 on the same page (LENGTH step at cx 29, tick visible at (29, 127), MID 808084) and every knob
  on the other pages show 11. Same at 1.5x (seq-1h5x.png: LED x 41-46, y 296-299, no centre tick at y 302 while the
  +-27 degree ticks are present) and 2x. Lit LEDs (step 2, x 66-69, y 341-343 on PATTERN) cover it the same way.
- Why: like goes with like. The same knob drawing shows two different scales on one page; the missing tick is the
  centre mark, the one reference point of the scale. The LED is also packed with 0 px clearance against the
  section band (band edge y 195, LED starts 197 with one row between) while it overlaps the ring.
- Code: PixelFaceplateView.cpp lines 1382 and 1403 `canvas.led (cx - 2, y + 13, ...)`; LED is 4 x 3
  (PixelGfx.cpp 522), tick radius kKnobR + 3 = 16, so the ring top is y + kKnobDy - 16 = y + 15, inside the LED.
- Fix: draw the step LED at `y + 12` (rows y+12..y+14, ending one row above the tick at y+15) on both lines, or
  declare `kStepLedDy = kKnobDy - kKnobR - 3 - 3 - 1` next to the row constants (line 33) so the LED is defined from
  the ring and cannot fall on it again.

## R15-2 Note values: names on the panel, numbers in the display (medium)
- Measured (seq-pattern-edit-1x.png, step 3 focused): panel labels steps 3, 5, 6, 7, 8 as "D#4", "-", "F#3",
  "B3", "E4"; the display at the same moment reads "pattern note 3 ... 63" and "nt5 49|nt6 54|nt7 59|nt8 64".
  Step 5 is a rest on the panel ("-") and the note number 49 in the display.
- Why: one value, two notations on one screen, and a rest that only one of the two shows. Everywhere else
  (MULTI key ranges, line 1249) notes are shown as names in the display too.
- Code: display cells and detail line use `valueText (param)` (lines 776-777, 791), which for pattern_note returns
  the raw number (plainValueText, line 453); the panel label uses `gate ? lower (noteName (note)) : "-"` (line 1401).
- Fix: one formatter for a pattern step, used by both: in plainValueText (line 446) return
  `pattern_gate<n> ? lower (noteName (raw)) : "-"` for engine ids starting with "pattern_note"; line 1401 then calls
  the same function.

## R15-3 A rest step is half greyed (low)
- Measured (seq-2x.png, steps 5, 10, 15): velocity bar drawn in D3 grey (rest), while the note knob keeps MID ticks,
  the bright cap ramp and the WH pointer, identical to the playing steps beside it. The only other marks of a rest
  are the "-" label and the grey bar.
- Why: the two indicators of one step disagree; the plate already has a declared "not in effect" knob look (D3
  ticks, dim cap, MID pointer: PixelGfx.cpp 562, 580, 584) used for unavailable controls.
- Fix: line 1400-1402: draw the note knob with the dim look when `! gate` (a draw-only flag, so the knob stays
  editable), matching the D3 velocity bar at line 1407.

## R15-4 Tie bar attaches to the velocity bar (low, refines R05-1)
- Measured (seq-1x.png, tie 2 -> 3, y 359-360): velocity bar of step 2 at x 83-84, gap x 85, tie bar x 86-91,
  gap x 92-93, step 3 knob shadow from x 94. The tie starts 1 px after the previous step's velocity bar and ends
  2 px before the next knob, so at every size it reads as a stub hanging off the bar (seq-2x.png x 172-183) rather
  than a link between two notes.
- Code: line 1410 `fill (stepX (i - 1) + 18, y + kKnobDy, cx - stepX (i - 1) - 32, 2, LT)`.
- Fix: with R05-1's bar at cx + 18, start the tie at `stepX (i - 1) + 21` and end it at `cx - 15` (equal 2 px
  clearance to the bar and to the knob shadow), i.e. width `cx - stepX (i - 1) - 36`.

## R15-5 RHYTHM cells off row 0's centre line (low, refines R05-3 / R07-8)
- Measured (seq-1x.png): cells y 134-147 (centre 140.5); LENGTH and ARPEGGIATOR knob centres on the same row at
  y 143 (kRowY[0] + kKnobDy). The only content of the right half sits 2.5 px above the line the left half is built on.
- The two earlier fixes disagree: R05-3 says cellsX = x + 10 and drop the last gap (8 / 8); R07-8 says
  cellsW = w - 12 (6 / 6). Pick one; the gap after the last cell must be dropped in either, because
  `cx1 = ... - 4` (line 1335) leaves the 4 px trailing gap.
- Fix: line 1338 cells at `y + kKnobDy - 7` (137-150, centre 143.5, tied to the constant rather than a number), numbers
  at `y + kKnobDy + 12`; horizontally R05-3's version (equal 8 / 8 after dropping the trailing gap).

## Checked, no finding
- Row 0 boxes: LENGTH x 10-124, ARPEGGIATOR 130-320, RHYTHM 326-630; well bottom y 174 and frame 175 match the
  sibling label bands.
- Section bands' right-hand values ("LENGTH 16", "LENGTH 12", "06") share one right edge (2x x 1253).
- Focus highlight on a PATTERN label (seq-pattern-edit, "D#4") uses the same reversed band label as "SEQ 1".
- Display grouping (detail line replaces the focused line, nt5-nt8 below) follows the shared display rule.
