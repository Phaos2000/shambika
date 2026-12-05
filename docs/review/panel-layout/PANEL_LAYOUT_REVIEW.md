# Hardware panel layout review (2026-11-29)

Two rounds, 13 reviewers each (Fable, high effort): D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-*.md and r2-*.md. Mockups drawn from the real sprites, font, palette and LCD: D:\000 software projects\eureka-vst\docs\review\panel-layout\mockups\ (each page at 1x and 0.75x; the renderer is tools\mk.js). Nothing in plugin\ was changed.

Binding rule from the user (M58): keep the art, font, logo, LCD, sprites and the 16-ink palette; change only layout, grouping, hierarchy and framing. Every pixel in the mockups uses one of the existing 16 inks; no sprite is redrawn.

## 1. Findings, ranked

1. **A module break is the same size as the gap between two knobs.** Knob edges sit 16 px apart (pitch 64, knob 48); the only mark of a new module is a 16 px hole in a 1 px white rule 32 px above the knob centres (OSC 1's rule ends at x 280, OSC 2's starts at 296). Rows meanwhile sit 47 px apart (label bottom to next title). So rows separate three times more strongly than modules, and the synth page reads as three strips of 16 knobs, not as modules. This is the "weird and incoherent spacing".
2. **Module edges fall at a different x on every row.** Breaks at x 280 (rows 0, 2), 344 (row 1), 472 (rows 1, 2), 536 (rows 0, 3), 728 and so on. No vertical edge runs through the page, so the eye finds no columns.
3. **Discrete values are shown as knobs.** MOD is 14 slots as 3 rows of 14 knobs (source, destination, amount); MULTI is 6 rows of 6 knobs (voice to part, filter card, output, MIDI channel, key low, key high). A knob angle cannot say "LFO 2" or "channel 5"; labels repeat VOICE 1-6 and PART 1-6. SEQ's arpeggiator settings are the same fault (MODE, DIR, OCTAVE, PATTERN, DIVIDER); its 32 step values are continuous and suit knobs.
4. **Sparse pages cluster top-left.** OPTIONS uses about 30% of the page (four small groups in row 0); EXTRAS floats keys in rows 0-1 with the lower half empty; LIBRARY's tag row, list box and action column share no edges, and INIT/RESCAN float.
5. **Dead cells on the synth page.** Row 1 columns 14-15 empty, OUT is a 112 px rule over one knob and an empty cell (rows 2, columns 14-15), so the right edge is ragged.
6. **The panel does not fit the user's screen.** 1088 x 672 at 1x against 1024 x 728 usable. The editor's fit test (plugin\source\PluginEditor.h:42, `kFrameWidth = 16, kFrameHeight = 80`) means the largest 1x panel that fits is **1008 x 648**; a 1024 x 672 panel would still fail unless that allowance changes.
7. **Dreary.** Every element is the same weight: same knob, same 1 px rule, same white caption, same grey field. With no enclosed shapes there is no figure against ground. Framing (finding 1) is the fix; no new colour is needed.

## 2. Why the earlier rounds failed

D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md and the eurythmy\r01-r21 rounds checked that each part obeyed the existing grid, not whether the grid grouped anything. r03 listed "16 px between every pair of adjacent sections" as holding without setting it beside the identical 16 px between knobs. r17 split ENV n and LFO n into two rules, adding four more breaks of that same size, and concluded there was "no clean move on the 16-column grid". Each fix (OUT rule width, PART block, plate lines) was correct alone; none touched placement, the module marker, the width, or the knobs-for-discrete-values problem, and the sparse pages were never in scope.

## 3. What survived both rounds

- A 1 px mid-grey (ink 7) outline round every module, with the title inside the box. All 13 accepted outlining; the user suggested it.
- 60 px column pitch, 16 columns, 960 px of grid: the only pitch that gets under 1024 with 48 px knobs and a real gap.
- One control line per row: every knob and key in a module shares one centre line.
- Tables with 24 px lines, ink 3 field, ink 6 rules, panel letters; **one** cursor everywhere: the white caption plate (ink 8 with ink 2 letters) that the keys already use. Grey letters (ink 7) mean "not in effect".
- MOD as one page (slot table + the selected slot's knobs + a modifier table); MULTI as a voice table, a part table and a keyboard strip with range bars; sparse pages as full-width lists with short printed explanations.
- The display keeps its 624 px (M58); 0.75x stays as it is now (the 1.5x drawing averaged 2:1).
- Rejected: lime focus marks, new tints, redrawn small sprites, a narrowed display.

## 4. Recommendation (mockups\*-1x.png, *-0p75x.png)

**Grid.** Panel 1008 x 648 (fits the current fit test unchanged). 16 columns of 60 px from x 24 (column line E(k) = 24 + 60k), 5 rows of 120 px from y 24 (T(r) = 24 + 120r). Margin 24 px on all four sides. Knob and key centres at x = 54 + 60c, y = 84 + 120r.

**Module frame.** Box from E(c0)+2 to E(c1+1)-2 and T(r0)+2 to T(r1+1)-2, so neighbouring modules have a 4 px gutter; 1 px ink 7 outline; a 15 px ink 6 title band inside the top edge with the title in ink 8 at +6, +5. Inside a one-row box: 16 px band, 18 px, knob 48, 8 px, label 7, 18 px. A table line is 24 px; a one-row box holds 4 lines, a three-row box 14 lines.

**Top block (row 0).** PART box x 26..173 (6 keys, two columns, LED / key / number plate); display bezel unchanged at x 178..801, y 44..123; right box x 806..981 on grid lines E(13)/E(16) with the logo, SIZE, DATA and VIEW. SIZE stays where it is.

**Bottom row (row 4), every page.** PART SETUP (columns 0-7), PAGE (8-11), SETUP (12-13), PROGRAM (14-15), one key per column.

**Pages.**
- **SYNTH** (synth-1x.png): left half is the sound path, right half the modulators. Row 1: OSC 1 (0-3), OSC 2 (4-7), ENV 1 / LFO 1 (8-15). Row 2: MIXER (0-7), ENV 2 / LFO 2. Row 3: FILTER (0-4), VOICE LFO (5-6), OUT (7), ENV 3 / LFO 3. Each ENV/LFO box: ATTACK..RELEASE on 8-11, a hairline in column 12, SHAPE/RATE/TRIG on 13-15. Every module edge now lies on E(0), E(4), E(5), E(7), E(8) or E(16); no dead cells.
- **MOD** (mod-1x.png): ROUTES table on columns 0-11, rows 1-3: 14 lines, columns SLOT / SOURCE / DESTINATION / AMOUNT (number plus a bipolar bar from a zero mark). Right: SLOT n box with SOURCE, DEST, AMOUNT knobs and LIST; MODIFIERS table (IN 1, OP, IN 2 for 4 modifiers) with a printed how-to.
- **SEQ** (seq-1x.png): ARPEGGIATOR and LENGTH as one-line tables in row 1; SEQUENCE 1 and SEQUENCE 2 as full-width boxes of 16 step knobs (continuous values) with step LEDs.
- **MULTI** (multi-1x.png): VOICES table (part, filter card, output, pole mix, flavour, SMR4 jumper; one column per voice), PARTS table (MIDI channel, key low, key high, voice count, allocation, unison; one column per part), KEY RANGES strip (128 notes at 7 px) with one bar per sounding part, ends draggable. Both MULTI sub-pages and the card page become this one page.
- **LIBRARY** (library-1x.png): TAGS table (two columns of 8), PRESET table (#, name, tags, file) on 14 lines, ACTIONS box with keys on the row lines and printed meanings.
- **OPTIONS, EXTRAS** (options-1x.png, extras-1x.png): one full-width list box, rows 1-3: name | choices as caption plates (white = chosen) | explanation in ink 7. Groups (VIEW, SOUND, ADDITIONS) on ink 4 lines.
- **SAVE** (save-1x.png): one box over rows 1-3: name as 16 letter cells with the white-plate cursor, tag plates, file path, SAVE / CANCEL keys on row 3's line.

**Editing, every table.** Click a cell to put the white plate on it; then drag, mouse wheel or the DATA knob change it; arrow keys move the plate. One rule on every page.

**0.75x.** Unchanged mechanism. The mockups' 0.75x files are an area-average of the 1x drawing (close to what averaging the 1.5x drawing gives): table text stays legible at about 4 x 5 px; the amount bars and range bars read better than knob angles did.

## 5. Alternatives (at most two)

1. **Shared walls** (synth-alt-sharedwalls-1x.png, mod-alt-sharedwalls-1x.png): neighbouring modules share one ink 7 wall, no gutter, title open on the panel over an ink 7 rule. Calmer and more like a printed faceplate grid; but adjacent boxes merge into one large ruled sheet, and module identity is weaker than with the gutter and band. Same grid, same pages.
2. **1024 x 672 with 08's geometry** (r2-08-pages.md): 16 columns from x 32, frames 116 high, the logo in a strip above the top block. Slightly roomier vertically, but needs the fit allowance in PluginEditor.h:42 changed (to `kFrameWidth = 0`, `kFrameHeight = 56` or similar), else it never opens at 1x on the user's screen.

## 6. What still worries the reviewers

- The display (624 px) is 10.4 cells wide, so the top block cannot sit wholly on the grid: PART's right edge (173) and the display are placed by the display, not the grid. The other boxes are on grid lines.
- ENV n and LFO n share one box per row; the pixel theme titles them "ENVELOPE n + LFO n", so this matches it, but LFO n's knobs (13-15) are three columns from its title's start.
- Tables give up the "everything is a pot" feel of the original Ambika on MOD/MULTI; the selected slot's knobs and DATA keep a hardware way in.
- EXTRAS: ten white ON plates are the brightest thing on that page; acceptable because ON is the state that matters, but watch it. The explanation texts in the mockups are placeholders to be written from the real feature list.
- The SAVE box leaves its lower third empty; it could shrink to rows 1-2 with the library list visible in row 3.

## 7. Decisions needed from the user

Listed in D:\000 software projects\eureka-vst\.inbox\incoming\panel-layout-review.md: panel size, frame style, the synth-page rearrangement, and arrow keys moving a cursor on every page.
