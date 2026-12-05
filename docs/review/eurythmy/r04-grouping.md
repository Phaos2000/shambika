# r04 - grouping by function (both themes)

Reviewer angle: are related controls together and unrelated ones apart, do section
titles name what they hold, are like controls drawn alike. Read-only review.

Sources checked for every finding: the snapshots in
C:\Users\<user>\AppData\Local\Temp\snaps (pixel, 2x) and
C:\Users\<user>\AppData\Local\Temp\hardware (hardware, 1x), and the code in
D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp and
D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp (line numbers are
of the working tree on 2026-11-29 and may shift by a few lines with the edits in progress).

Coordinates: pixel theme in 1x canvas pixels (640 x 400; kLeft 10, kRowY 112/184/256/328).
Hardware theme at 1x: column c starts at x = 64 + 64c, knob row r at y = 224 + 128r,
the section rule sits 32 px above the row.

Not repeated here (already reported): R01-1..4, R02-01..13, R03-1..8, r09 N1..N8,
and H1, H4, H5, H6, H9, P7, P11 of EURYTHMY_REVIEW.md. Ignored as instructed: LED,
2x image, the removed EXTRAS row in the pixel OPTIONS popup.

Count: 2 high, 7 medium, 4 low.

---

## R04-1 (high) - the two OPTIONS pages hold different settings; pixel has no theme or oversampling control

- Theme: both. Page: OPTIONS (pixel popup, hardware options page). Sizes: all.
- What: pixel `drawOptionsPopup` (rows = 5, about line 1886) holds zoom {1X, 1.5X, 2X, 3X},
  voices {SPLIT 1/2, ALL ON 1}, cards {SVF, 4P, SMR4}, jumper {4-POLE, 2-POLE},
  colours {DEFAULT, CHOOSE}. Hardware `optionsPage` (lines 1000-1037) holds THEME
  (cols 0-1, x 64-191), SIZE (cols 3-5, x 256-447), OVERSAMPLING (cols 7-8, x 512-639),
  SMR4 JUMPER (cols 10-11, x 704-831). Only the jumper is common to both.
  A search of PixelFaceplateView.cpp finds no `onThemeRequest`, no `themes::hardware`
  and no `setOversampling`; only HardwarePanelView.cpp calls them (lines 1004 and 1017).
  So the pixel theme offers no way to switch to the hardware panel and no oversampling
  setting, and the hardware theme offers no voices or cards set-all.
- Also: the same setting is called "zoom" (up to 3X) in pixel and "SIZE" (up to 2X) in hardware.
- Why: one function (plugin options) is grouped two different ways; a user who learns the
  page in one theme does not find the same group in the other, and the theme switch is
  one-way as drawn.
- Fix: PixelFaceplateView.cpp `drawOptionsPopup`: add row "theme" {PIXEL, PANEL} and row
  "oversampling" {2X, 4X}, rename "zoom" to "size", raise the rows constant from 5 to 7.
  HardwarePanelView.cpp `optionsPage`: add VOICES and CARDS key sections on row 1
  (cols 0-1 and cols 3-5), or record in docs why they are pixel-only. Use one name, SIZE.

## R04-2 (high) - hardware SEQ: the note pattern is split across both halves, and the page has no tie control

- Theme: hardware. Page: SEQ 1/2 and 2/2. Size: 1x (same at all sizes).
- What: `seqPage` (lines 880-912). Half 1/2: SEQUENCE 1 (row 0, y 224), SEQUENCE 2
  (row 1, y 352), NOTES (row 2, y 480, parameter pattern_note). Half 2/2: LENGTH
  (cols 0-2, x 64-255) and ARPEGGIATOR (cols 4-8, x 320-639) on row 0, VELOCITY
  (row 1, pattern_velocity), GATE (row 2, pattern_gate). The note, its velocity and
  its gate for one step are therefore on two different halves, while the lengths of
  SEQUENCE 1 and 2 are on the half that does not show those sequences.
  `pattern_legato` (the tie, engine\parameters.cc line 343) does not appear in
  HardwarePanelView.cpp at all (0 matches); the pixel PATTERN section edits it by
  clicking the note name (rest / note / tie).
- Why: parts of one function (a step = note + velocity + gate + tie) are apart, and
  unrelated ones (arpeggiator, sequence lengths) sit between them.
- Fix: HardwarePanelView.cpp `seqPage`: half 1/2 = row 0 LENGTH (cols 0-2) +
  ARPEGGIATOR (cols 4-8), row 1 SEQUENCE 1, row 2 SEQUENCE 2; half 2/2 = row 0 NOTES,
  row 1 VELOCITY, row 2 GATE, with the tie added (a third key state on the GATE row, or
  the note knob's lowest positions as in the pixel theme).

## R04-3 (medium) - SEQ vocabulary differs between themes; "PATTERN" means two things

- Theme: both. Page: SEQ. Sizes: all.
- What: pixel section "PATTERN" (line 1387) is the note pattern; hardware knob plate
  "PATTERN" (line 908, col 7, x 512) is the arpeggiator rhythm (arp_pattern). The same
  arp_pattern knob is "RHYTHM" in pixel, and pixel also has a "RHYTHM" display box at
  x 326 (line 1326). arp_divider is "STEP" in pixel, "DIVIDER" in hardware. The note
  pattern length is "PATT" in pixel, "NOTES" in hardware. "OCT" versus "OCTAVE".
- Why: titles must name what they hold; here one word names two different things
  depending on the theme, and one thing has two names.
- Fix: choose one set and use it in both files: section NOTES (pixel line 1387), length
  labels SEQ 1 / SEQ 2 / NOTES, arp knobs MODE / DIR / OCT / RHYTHM / DIVIDER
  (hardware lines 905-909, pixel ARPEGGIATOR row).

## R04-4 (medium) - hardware MULTI: filter card is separated from the settings that depend on it; VOICES is far from VOICE TO PART

- Theme: hardware. Page: MULTI 1/2 and 2/2. Size: 1x.
- What: `multiPage` (lines 914-960). Half 1/2: VOICE TO PART (row 0), FILTER CARD
  (row 1, y 352), OUTPUT (row 2) at cols 0-5 (x 64-447); MIDI CHANNEL / KEY LOW /
  KEY HIGH at cols 7-12 (x 512-895); VOICES (MODE, UNISON) at cols 14-15 (x 960-1087),
  row 0. Half 2/2: POLE MIX, FLAVOUR, SMR4 JUMPER at cols 0-5; cols 7-15 (x 512-1087,
  576 px, more than half the panel) are empty.
  POLE MIX, FLAVOUR and the jumper only have meaning for the card chosen in FILTER
  CARD, which is on the other half. VOICES (allocation mode, unison) is 512 px to the
  right of VOICE TO PART with the three per-part sections between them.
- Why: per-voice, per-part and global controls alternate left to right
  (voice, part, voice-global), and a dependent group is on a different half from its parent.
- Fix: half 1/2 = VOICE TO PART (row 0), OUTPUT (row 1), VOICES at cols 0-1 row 2;
  per-part sections unchanged at cols 7-12. Half 2/2 = FILTER CARD (row 0), POLE MIX
  (row 1), FLAVOUR (row 2) at cols 0-5, SMR4 JUMPER at cols 7-12 row 0. Title "VOICES"
  should match pixel "VOICE ALLOCATION" (pixel line 1199) or the reverse.

## R04-5 (medium) - hardware: global OUT GAIN sits among per-part sections, and only on the synth page

- Theme: hardware. Page: synth. Size: 1x.
- What: line 836-837, `section (gr, "OUT", 14, 2, 2); knob (gr, 14, 2, parameter (kOutputGainId), "GAIN", "output")`
  at x 960, y 480. Every other knob on the synth page is a per-part parameter. The
  knob is absent from the MOD, SEQ, MULTI, LIBRARY and EXTRAS pages. The pixel theme
  draws OUT in the header (x 611, line 735), visible on every page.
- Why: a global control is grouped with per-part ones and changes home between themes.
- Fix: move the knob to the header strip at col 13 (x 896) or col 14; delete lines
  836-837. This also resolves the over-long OUT rule (H4 / R03-5) and the empty
  cols 14-15 of row 1 (R01-4) in one step.

## R04-6 (medium) - hardware header: SIZE has two homes, and SIZE / DATA / VIEW is the only untitled group

- Theme: hardware. Page: all (header), OPTIONS. Size: 1x.
- What: header keys at cols 13-15 (x 896, 960, 1024; lines 733-737): SIZE (cycles the
  window size), DATA, VIEW. No `section()` call covers them, while every other key or
  knob group on the panel has a rule and a title. The OPTIONS page has a SIZE section
  with keys 1X, 1.5X, 2X (cols 3-5).
- Why: one function with two different controls in two places (a cycling key and a
  three-key selector), same reasoning as r09 N1 for EXTRAS; and an unnamed group breaks
  "titles name what they hold".
- Fix: remove the header SIZE key (lines 733-734); its slot takes the OUT knob from
  R04-5. Give DATA and VIEW a section title ("DISPLAY", span 2).

## R04-7 (medium) - hardware EXTRAS: "DEFAULT" under "SET ALL" saves, it does not set

- Theme: hardware. Page: EXTRAS. Size: 1x.
- What: `extrasPage` (lines 962-998): section "SET ALL" spans cols 2-4 (x 192-383) with
  keys HARDWARE, ALL ON, DEFAULT. The first two change all ten additions; the third calls
  `audioProcessor.saveExtrasAsDefault()` and changes nothing on the page. The plate
  "DEFAULT" next to two "set all to ..." keys reads as "reset all to default", the
  opposite of what it does. The pixel theme labels it "SAVE AS DEFAULT".
- Why: an unlike control is inside a group, under a title that does not name it.
- Fix: "SET ALL" span 2 (HARDWARE, ALL ON); new section "SAVE" at col 5 (x 384), one
  key with plate "AS DEFAULT" (two-line plate) - lines 967 and 996.

## R04-8 (medium) - "MOD n" means a modifier in hardware and a matrix slot in pixel

- Theme: both. Page: MOD. Sizes: all.
- What: hardware half 2/2 labels its four columns "MOD 1" .. "MOD 4" (line 874) under
  the titles INPUT 1 / OPERATOR / INPUT 2; these are modifiers 1-4. Hardware half 1/2
  labels the fourteen matrix slots "1" .. "14". Pixel names matrix slot knobs
  "mod n amount" in the display (lines 987, 999) while its boxes are titled "SLOT 01"
  and "MODIFIER k" (line 1066). So "mod 1" on screen is slot 1 in pixel and modifier 1
  in hardware, on a page itself called MOD.
- Why: one label for two different things; like is not named alike.
- Fix: hardware line 874: plates "1" .. "4" as on half 1/2, and titles
  "MODIFIER INPUT 1", "MODIFIER OPERATOR", "MODIFIER INPUT 2". Pixel lines 987 and 999:
  `"slot " + n + " amount"`.

## R04-9 (medium) - pixel synth page: two sections titled "PART" on one screen

- Theme: pixel. Page: synth. Sizes: all.
- What: header band "PART" at x 10-124 (line 686) holds the part selector; row 3 band
  "PART" at x 10-314, y 328 (the `row (kLeft, 3, "PART", ...)` call near line 880)
  holds VOICE, LEG, VOLUME, PAN, GLIDE, OCT, TUNE, SPREAD. Hardware distinguishes them
  as the PART block and "PART SETUP" (line 744).
- Why: two different groups with the same title 236 px apart vertically on the same
  page; the title does not tell them apart.
- Fix: row 3 title "PART SETUP" (fits: band is 304 px wide).

## R04-10 (low) - pixel MULTI: boxes titled "PART n" hold only the key range; channel and keys use unlike controls

- Theme: pixel. Page: MULTI. Sizes: all.
- What: six boxes at y 328 titled "PART 1" .. "PART 6" (line 1276), each about 73 px
  wide, hold only the LOW and HIGH key knobs (the code comments already call them
  "keys"). The MIDI channel of the same part is a click-to-step text field inside the
  "MIDI CHANNELS AND KEY RANGES" display (line 1238, hit area 24 x 11 px at keysX + 26),
  with no knob and no visible affordance. This is the third use of "PART" as a title
  in the pixel theme, besides the knob labelled "PART" inside each voice card (line 1115).
- Why: the title names more than the box holds, and two per-part MIDI settings are
  drawn as two different kinds of control.
- Fix: title "KEYS n" (line 1276). Put "CLICK CH TO CHANGE" in the right-hand text of
  the display band, or add a CH knob to each box (three knobs fit in 73 px only at a
  24 px pitch, so the hint text is the cheaper fix).

## R04-11 (low) - pixel EXTRAS: the master switch is drawn as one of the rows it controls

- Theme: pixel. Page: EXTRAS. Sizes: all.
- What: `drawExtrasPage` (lines 1448-1535) draws eleven rows in two columns of six
  (column width 307); row 0 of the left column (x 10-317) is the master "extras"
  switch, drawn identically to the ten additions (text at x + 8, ON / OFF at x + 150).
  Hardware gives the master its own section at col 0, apart from the ADDITIONS row.
- Why: a control that governs the group is drawn as a member of it; unlike is drawn
  alike, and the two themes group it differently.
- Fix: draw the master on its own line above the two columns (or in the section band,
  right-aligned), leaving ten rows as 5 + 5.

## R04-12 (low) - pixel presets: the "PRESET" box mixes preset, library and multi actions

- Theme: pixel. Page: presets. Sizes: all. Refines H9 / N4 from the pixel side.
- What: box "PRESET" (line 1669) holds LOAD, RENAME, DELETE (act on the selected
  preset), FOLDER, RESCAN (act on the whole library) and "SAVE MULTI..." (saves all six
  parts, x about 242-330). Program SAVE and SAVE... are in the header PROGRAM box
  (x 326-480), and INIT is in the header in pixel but in library ACTIONS in hardware
  (row 2); hardware PROGRAM (line 764) has no previous / next and no INIT.
- Why: three scopes (preset, library, multi) under one title, and the same actions in
  different groups per theme.
- Fix: split into "PRESET" (LOAD, RENAME, DELETE), "LIBRARY" (FOLDER, RESCAN) and move
  SAVE MULTI... beside the import box as "MULTI". Hardware: move INIT from library
  ACTIONS into PROGRAM so both themes keep INIT with the program actions.

## R04-13 (low) - pixel OPTIONS: display settings are split by sound settings

- Theme: pixel. Page: OPTIONS popup. Sizes: all.
- What: rows in order: zoom (display), voices, cards, jumper (sound / patch), colours
  (display). The two display rows are rows 0 and 4, with three sound rows between.
- Why: like is not with like inside a five-row list.
- Fix: order the rows theme, size, colours, then oversampling, voices, cards, jumper
  (with the rows added in R04-1), and separate the two blocks with one blank row or rule.
