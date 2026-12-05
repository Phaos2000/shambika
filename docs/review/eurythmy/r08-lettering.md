# r08 - lettering and title size (both themes)

Reviewer angle r08. Read-only. Sources: `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp`,
`PixelFaceplateView.cpp`, `PixelGfx.cpp`, `PageModel.h`, `PageModel.cpp`, `Extras.cpp`, `CharLcd.cpp` (same folder),
and the snapshots in `C:\Users\<user>\AppData\Local\Temp\snaps` (pixel) and
`C:\Users\<user>\AppData\Local\Temp\hardware` (hardware). Line numbers are from the working tree on branch
`ambika-parity` on 2026-11-29. Not repeated here: R01-*, R02-*, R03-*, N1-N8 (in particular N3 two EXTRAS plates,
N4 PRESET / LIBRARY, N6 two PAGE boxes, N7 "1/2" missing).

Limit of verification: no snapshot shows the hardware display in its "control touched" state, so R08-1, R08-2,
R08-3 are verified against code only (character counts by script, and `char_lcd::fit` at `CharLcd.cpp` line 96
cutting at 40 columns). Everything else is verified against both a PNG and the code.

## Findings

### R08-1 - hardware display notes longer than 40 characters are cut mid-word (high)
- Theme / page / size: hardware, top row (VIEW), EXTRAS, MOD; all sizes.
- What: line 2 of the display is `focusNote`, cut silently at 40 columns. Lengths counted from the source:
  - `HardwarePanelView.cpp` line 737, VIEW key: 71 characters. Shown: "view: waveform preview, tap to keep, hol".
  - `PageModel.cpp` line 29, EXTRAS master: 72 characters.
  - `Extras.cpp` lines 13-31, nine of the ten extras: 44, 53, 51, 53, 51, 51, 51, 54, 58 characters
    (only "Output gain knob. Off: 0 db", 27, fits). In every one the cut removes part of the "Off: ..." clause,
    which is the half that says what the hardware does.
  - `PageModel.h` line 64 `kListNote`: 42 characters, shown as "not on the hardware: a list of every val".
  - Exactly 40, no margin: line 734 "size: ..." and line 956 "jumper: ...".
- Why: the stated rule is that hardware display notes fit 40 characters; 12 of the notes do not, and the pixel
  theme shows the same texts whole (for example `C:\Users\<user>\AppData\Local\Temp\snaps\extras-2x.png`, 72
  characters in the note window), so the two themes say different things about the same control.
- Fix: give `AdditionInfo` and `ExtrasRow` a second field, a display note of at most 40 characters (for example
  "pan: off = every voice at centre"), and pass that at `HardwarePanelView.cpp` line 989; shorten line 737 to
  "view: scope. tap keeps, hold peeks" (34); shorten `kListNote` to "plug-in only: a list of every value" (35).
  Add a `jassert (note.length() <= char_lcd::kColumns)` in `HardwarePanelView::touch` (line 1168) so it cannot
  regress.

### R08-2 - a key touched after a knob shows the knob's old value beside the key's name (high)
- Theme / page / size: hardware, every page, all sizes.
- What: `touch()` at `HardwarePanelView.cpp` lines 1170-1174 replaces `focused` only when the control has a
  parameter, but always replaces `focusLabel`, `focusSection`, `focusNote`. `focused` is assigned nowhere else
  except line 1533 and is never cleared. `drawLcd` line 607-608 then prints `label` padded to 24 plus
  `valueText (focused)`. Turn CUTOFF, press VIEW: line 1 reads "view" with the cutoff value at column 25.
- Why: a label paired with a value that belongs to something else is the most direct break of "like goes with
  like" on the display.
- Fix: line 1170-1171, assign unconditionally: `focused = c.param;` (DATA keeps its own target through a
  separate member, since its note says it edits the control touched last).

### R08-3 - line 1 of the hardware display repeats the section as the label and drops the row title (medium)
- Theme / page / size: hardware, MULTI, MOD, SEQ; all sizes.
- What: line 607 prints `section + " " + label`. The MULTI knobs are created with label "VOICE n" and section
  "voice n" (lines 923, 948) and "PART n" / "part n" (line 933), the MOD knobs with label "n" and section
  "slot n" (line 852). Result: "voice 1 voice 1" for three different rows (part of voice, filter card, output),
  "part 1 part 1" for channel, key low and key high, "slot 3 3" for source, destination and amount.
- Why: the one word that tells the rows apart (the section title printed on the panel) never reaches the
  display, and the words that do are printed twice.
- Fix: at lines 923, 933, 948 pass the row title as the section ("part", "card", "out", "channel", "key low",
  "key high") and keep "voice n" / "part n" as the label; at line 852 pass "source" / "target" / "amount" as the
  label.

### R08-4 - the same preset name is written three ways (medium)
- Theme / page / size: both; hardware display and LIBRARY, pixel display and PRESET; all sizes.
- What: hardware display idle line prints the raw name, "part 2  Vox Choir*" (line 621, seen in
  `C:\Users\<user>\AppData\Local\Temp\hardware\options-1x.png`, display row y 78-92), while the line below
  it ("options") and every touched line are lower-cased; the hardware LIBRARY list upper-cases names (`drawList`,
  line 1099, `library-1x.png`); the pixel theme lower-cases everywhere (`PixelFaceplateView.cpp` lines 661, 746,
  1580: "p2 vox choir*").
- Why: one display, two case rules on adjacent lines; one name, three spellings across the product.
- Fix: one rule, display text lower case: line 621 `presetName (part).toLowerCase()`; in `drawList` drop the
  upper-casing so the list matches the display and the pixel library. The extras notes (R08-1) are also passed
  raw, mixed case; lower-case `focusNote` once at line 610.

### R08-5 - NOTES and PATTERN name different things in the two themes (medium)
- Theme / page / size: both, SEQ and MOD; all sizes.
- What: hardware SEQ titles the note row "NOTES" (line 897, `seq-1x.png` x 40, y 438) and labels the arpeggiator
  rhythm knob "PATTERN" (line 908) and the note-row length knob "NOTES" (line 903). Pixel titles the same note
  row "PATTERN" (`PixelFaceplateView.cpp` line 1387), calls the arpeggiator knob "RHYTHM" and the length knob
  "PATT", and uses "NOTES" for the help window on MOD (line 1036).
- Why: a user who switches theme finds each word attached to the other control.
- Fix: put the three names in `PageModel.h` and use them in both: note row "PATTERN", arpeggiator "RHYTHM",
  help window "NOTES"; change `HardwarePanelView.cpp` lines 897, 903, 908.

### R08-6 - control and section names differ between the themes without a rule (medium)
- Theme / page / size: both, SYNTH and OPTIONS; all sizes. Verified in
  `C:\Users\<user>\AppData\Local\Temp\hardware\view-1x.png` against
  `C:\Users\<user>\AppData\Local\Temp\snaps\options-2x.png` and `synth-2x.png`.
- What (hardware / pixel): "ENV 1 / LFO 1" / "ENVELOPE 1 + LFO 1" (line 825 / pixel line 860); BALANCE / BAL;
  SUB LVL / SUB LV; ATTACK DECAY SUSTAIN RELEASE / ATK DEC SUS REL; PART SETUP / PART (the pixel page then has
  two bands both titled PART, at 2x x 26, y 187 and x 26, y 659); VOICING / VOICE; LEGATO / LEG; OCTAVE / OCT;
  SIZE / "zoom" (line 733, 1006 / pixel line 1907); SMR4 JUMPER / "jumper" (line 1022 / pixel line 1950).
  The hardware has room for the long words (64 px pitch, 9 characters); the pixel pitch of 38 px does not.
- Why: abbreviation is applied per theme and per word, not by one rule, and the title joiner is "/" in one
  theme and "+" in the other.
- Fix: one name table in `PageModel.h` with a long and a short form per control; hardware prints long, pixel
  prints short, and both take section titles from it unchanged ("ENV 1 / LFO 1", "PART SETUP", "SIZE",
  "SMR4 JUMPER"). Minimum change: pixel line 860 to "ENV n / LFO n", pixel synth row 3 band to "PART SETUP",
  pixel line 1907 "zoom" to "size".

### R08-7 - confirms H1, with a corrected list (high)
- Theme / page / size: hardware, EXTRAS, all sizes (`extras-1x.png`).
- What: plate width is 6 px per character + 2 * PAD (2) at 1x against a 64 px column, so 9 characters (58 px,
  6 px gap) is the most that keeps a gap; 10 characters (64 px) touch, 11 or more overlap. Labels over the
  limit in `Extras.cpp`: VOICE MODES (11), YAM SHAPES (10), VOICE ROUTING (13), OWN OUTPUTS (11),
  OUTPUT GAIN (11), TUNED WHISTLE (13). H1 omits VOICE MODES and YAM SHAPES. 4P MODES (8) fits and is only
  overlapped by its neighbour.
- Fix: as H1, at most 9 characters, in a short-label field next to `label` in `Extras.cpp` lines 12-31
  (V MODES, YAM, ROUTING, OWN OUTS, OUT GAIN, WHISTLE), with the pixel theme keeping the long label.

### R08-8 - slot numbers are zero-padded in three places and not in three others on one page (low)
- Theme / page / size: pixel, MOD, all sizes (`mod-1-8-2x.png`).
- What: matrix rows "01".."08" (line 964) and band "SLOT 01" (lines 1024, 1820) are padded; display "mod 1
  amount" (lines 987, 999), note "slot 1: ..." (line 1050), band "SLOTS 1-8 OF 14" and keys "1-8", "9-14" are
  not. The RHYTHM band pads too ("06", line 1326) while "LENGTH 16" style counts do not need to.
- Fix: drop the padding in the band (lines 1024, 1820); keep it only in the matrix column, where it aligns digits.

### R08-9 - 1.5x hardware lettering has two stroke weights inside each letter (low)
- Theme / page / size: hardware, all pages, 1.5x only (`synth-1h5x.png`, labels SHAPE / PARAM / RANGE / TUNE).
- What: `kWideCols {2,1,2,1,2}` and `kWideRows {2,1,1,2,1,1,2}` (`HardwarePanelView.cpp` lines 28-29) double
  font columns 0, 2, 4 and rows 0, 3, 6. Outer stems and bars are 2 px, diagonals and anything on columns 1, 3
  are 1 px, so in one word some strokes are twice as heavy as others (the legs of A and the middle of M and N
  against their stems). 1x and 2x are uniform.
- Why: one size out of three has a different letter colour; it also feeds H8 (odd gaps at 1.5x).
- Fix: either draw 1.5x from the 1x glyph at a uniform 8 x 10 cell with every stroke 1 px plus 1 px extra
  spacing, or supply a hand-drawn 8 x 10 set; remove the two tables.

### R08-10 - confirms P7 and P11, with measurements (low)
- Pixel OPTIONS popup (`options-2x.png`): the six captions "zoom, voices, cards, jumper, extras, colours" at
  2x x 748, y 218-452 are lower-case dot font in the dim halo green, and the EXTRAS page row labels the same
  (line 1490, `lower (row.label)`); every other caption on the faceplate is upper-case panel print in white.
  Fix as P7: `canvas.text7` in the caption ink at pixel lines 1896 and 2052, and at 1490.
- Pixel SEQ PATTERN band (`seq-2x.png`, y 667): "CLICK NAME: REST / NOTE / TIE   WHEEL ON NAME: VELOCITY   LENGTH 16"
  is 67 characters of instruction in a title band whose siblings carry at most "LENGTH 16". Fix as P11: band
  keeps "LENGTH 16"; the instruction goes to the display as a touch note.

## Checked and consistent (no finding)
- Pixel logo after the enlargement: mask 16 px high (`PixelGfx.cpp` line 182), ink x 14-108 at 1x inside the
  well x 10-113, nothing clipped at 1x, 1.5x or 2x. Fix holds.
- Hardware logo: x 872-1020, y 20-43 at 1x; left edge on the column grid (40 + 13 * 64 = 872) and it shares the
  section rule that ends at x 1048.
- Pixel section titles: all panel print 7 px, upper case, same band; hardware section titles all 5 x 7 at FH 7,
  white, on a rule. No title is truncated in any snapshot.
- Dot font shapes for g, p, q, y without descenders, and the capital first letter of the focused cell on the
  pixel display (line 773), follow the original instrument's display and are applied uniformly.
- Pixel display cell cuts (names to 4, values to 4, long name to 18, value to 20) are already P12; not re-reported.
- H6 (grey right-aligned "NOT ON THE HARDWARE") seen as described in `mod-list-source-1x.png`; nothing to add.
  H8 not re-measured.
