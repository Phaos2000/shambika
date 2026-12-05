# Round 1, reviewer 06: typography and labels (hardware panel)

Scope: the lettering of the hardware theme: titles, knob labels, key captions, the white plate, abbreviations, and what the planned 0.75x size does to a 5 x 7 pixel font. Nothing in `plugin\` was changed. Measurements were taken from `D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png` by decoding the picture with a node script, and from `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp` / `.h`.

Short answer: the panel has 87 pieces of text on the synth page and exactly one type style. A module title is the same face, size, weight and colour as a knob label, so nothing says "this is a module". The one emphasis device the panel owns, the white plate, is spent on key captions and part numbers. My proposal moves the plate from the key captions to the module titles, leaves labels plain, shows focus in the display's own lime, caps labels at 7 characters, and draws the 0.75x size with unscaled type on a 48 px column pitch, because scaling the picture destroys the font.

## Why the earlier rounds did not catch this

The lettering round (`D:\000 software projects\eureka-vst\docs\review\eurythmy\r08-lettering.md`) checked sameness: every hardware title is 5 x 7, white, on a rule, so it recorded "consistent" and raised no finding. Rounds R11 to R22 checked one screen at a time for overlaps, off-by-one edges and unequal margins. All of those checks pass on a panel whose text is perfectly uniform and has no levels at all. Nobody asked the two questions that decide whether a panel reads as modules: does a title look different from a label, and is the mark between two modules stronger than the spacing inside one. Both answers are no (findings 1 and 2). The 9-character plate limit (fix H1) was also set against the 64 px pitch only; it was never tested against a smaller size (finding 7).

## 1. Findings, ranked

### F1 (high) Titles and labels are the same type; only position tells them apart
- Title "OSC 1": x 40..67, y 182..188. Label "SHAPE" under it: x 50..78, y 256..262. Both 7 px high, 6 px advance, ink #f6f6f2 (picture; code: `head` at HardwarePanelView.cpp 424-429 and `knob` at 444-469 both call the same `drawText` with `ink[kLegend]`).
- Concrete collision on the synth page: the label "LFO 2" under FILTER is at x 306..334, y 384..390; the title "LFO 2" of the module below is at x 296..324, y 438..444. Same five glyphs, 47 blank rows apart, 10 px sideways, meaning two different things (a modulation amount; a module). The same for "ENV 2": label at x 242..270, y 384..390; title at x 40..68, y 438..444.
- Count on the synth page: 17 titles (93 characters), 54 labels (277 characters), 16 plates. 87 words, one voice.

### F2 (high) The mark between modules is weaker than the spacing inside a module
- The rule under a title breaks for 16 px between modules (row 1 rule runs: x 40..343, 360..471, 488..727, 744..919).
- The drawn knob is 40 px wide inside its 48 px sprite (column 0: x 44..83), so two knobs inside one module are 24 px apart to the eye. The break that separates two modules (16 px) is smaller than the gap between two knobs of the same module (24 px).
- Vertically a label ends 10 rows below its knob (knob bottom 245, label top 256) and the next title starts 47 rows below the label (262 to 310); the title then sits 15 rows above its own knobs. The only thing holding a module together is that 1 px rule.

### F3 (high) The white plate is spent on the least important text
- White ink (#f6f6f2) on the synth page: 13,981 px in total. Of that, the 16 plates (eight page keys, SIZE, VIEW, six part numbers) take 3,288 px; all 17 module titles together take 1,232 px. Key captions get 2.7 times the white of the module titles.
- On the instruments named in the brief the inverse band or framed name belongs to the section (Juno and Jupiter header bands, Prophet-5 framed groups); key legends are plain print.

### F4 (medium) The plate means three things, and none of them is state
- `plateLabel` (HardwarePanelView.cpp 431-437) draws: every key caption (544-562), the part numbers (798), and the label of the focused knob (444-469). A focused knob's label therefore looks exactly like a key caption. The grey plate adds a fourth meaning (inert key), while an inert knob gets grey text instead.
- On keys the plate carries no state: the current page is shown only by the LED.

### F5 (medium) Plate widths wander under identical keys
- Row 3 plates are 33, 21, 21, 33, 45, 39, 45 and 27 px wide (white runs at y 638) under eight keys that are all 32 px wide (x 560..591 and so on). The 5-character plate (33 px) overhangs its key by 1 px on the right. Five widths in one row of like controls.

### F6 (medium) Abbreviations follow no rule
- In MIXER: NOISE is the noise level, SUB is the sub oscillator's shape, SUB LVL is its level (HardwarePanelView.cpp 877-928: `mix_sub_shape` "SUB", `mix_sub_level` "SUB LVL"). SUB LVL is the only label that drops vowels and one of two that need two words. The instrument's own table calls the first "waveform" and the second "sub osc." (`D:\000 software projects\eureka-vst\controller\parameter.cc` 439 and 446), so the plug-in has given the short name to the wrong knob.
- RESO and PARAM are cut words, XMOD is the instrument's own word, SUB LVL is vowel-dropped: three different ways to shorten, no stated rule, although 9 characters (53 px) fit the 64 px pitch.
- EXTRAS captions "OWN OUTS", "OUT GAIN", "4P MODES", "PAN MOD" (`D:\000 software projects\eureka-vst\plugin\source\Extras.cpp` 15-39) were shortened to fit a plate, not to read well.

### F7 (high for the size the user will actually use) Scaling the picture to 0.75x destroys the font; a native small size sets a 7-character limit
- The user's window is narrower than 1088 (`user-screenshot-panel.png` is cut at the right), so their real size is the small one.
- There is no 0.75x code yet (nothing in `plugin\source`; sizes come from `halves` 2, 3, 4, HardwarePanelView.cpp 213-218, and 2x is the 1x picture doubled, 1257-1262). If 0.75x is made by resampling the 1x picture:
  - Nearest neighbour drops every fourth row and column. A 1 px stroke either survives or vanishes depending on where it sits. In my test strip (row 1 of the synth page) FILTER, CUTOFF, RESO, MODE, ATTACK and ENV 1 can no longer be read.
  - Averaging keeps the shapes but every 1 px stroke becomes 19% to 75% grey; the text loses about half its contrast and V reads as U (ENV becomes ENU). The glyph is 3.75 x 5.25 px, about 1.3 mm of cap height on a 96 dpi screen.
  - The display has the same problem: its 2 px dots become 1.5 px.
- So type must stay at whole pixels: the small size has to be its own layout (unit 12, pitch 48, 36 px knob, 24 x 12 key) with the font drawn unscaled. Then 7 characters (41 px) leave 7 px between neighbours on a 48 px pitch, exactly one word space (SUSTAIN and RELEASE just hold). Eight characters (47 px) leave 1 px. The panel-wide label limit is therefore 7 characters, not 9, and the 8-character EXTRAS captions collide at the small size.
- Fit-to-screen has the same fault at any ratio that is not a whole number (1024 / 1088 = 0.94 mangles a glyph about every 17 px).

### F8 (low) Two caption lines in the top block
- SIZE and VIEW captions: text rows 120..126 (plate y 118..128). DATA label, between them: rows 128..134. Three captions in one row of three controls on two lines 8 px apart, because a key caption hangs 24 px below the key centre and a knob label 32 px below the knob centre. In row 3 the keys are drawn 8 px lower, so captions and labels share rows 640..646 there. One rule in row 3, another in the top block.

### F9 (low) The printed lettering and the display use one glyph table
- `drawText` (390-422) reads `char_lcd::glyph` from `D:\000 software projects\eureka-vst\plugin\source\CharLcd.cpp`. Nothing separates print on the panel from dots on the display except colour and case. The user likes the font, so I do not propose a second face; the proposal instead gives print and display distinct jobs (see the type table).

### F10 (low) Already recorded, not repeated
- Half-pixel centring: text is always an odd number of pixels wide (6n - 1, HardwarePanelView.h 95) against even sprites (48, 32), so every label sits half a pixel right of its control. Cannot be fixed without changing the font advance; ignore.
- 1.5x letters mix 2 px and 1 px strokes (R08-9, R11-4, still open). Dark letters on a white tab will show this more than white on black; fix it before the tabs go in at 1.5x.

## 2. Proposal

Three text styles and no more: the tab (module titles), print (labels and captions), and the display. One frame for modules. Everything below is in 1x pixels unless a size is named.

### 2.1 Grid
- Unit 16 px, 16 columns, colX(c) = 64 + 64c, pitch 64: unchanged. A column's cell runs from colX - 32 to colX + 32, so cell edges fall on x = 32 + 64k (32, 96, ... 1056), all whole multiples of two units. Today's rule ends (colX +/- 24 = 40, 280, 296 ...) sit on half units.
- Rows: rowY(r) = 208 + 128r = 208, 336, 464, 592. This is today's rowY moved up 16 px (one constant, 14 to 13 units, `Geometry::rowY`, HardwarePanelView.h 67). Reason: with a 112 px strip (below) today's row 3 would end 8 px from the panel edge; moved up it ends at 648, 24 px clear, and the gap under the display becomes the same 16 px as the gap between rows.
- Side margin 32 px, gap between strips 16 px, gap between display and first strip 16 px (display bottom 136, strip top 152), bottom margin 24 px.

### 2.2 How modules are marked: strips with compartments
- Each row is one strip: a 1 px outline in #474a50 (the existing dark grey), x 32..1056, y rowY - 56 .. rowY + 56 (112 px = 7 units): 152..264, 280..392, 408..520, 536..648.
- Modules are compartments of the strip, divided by 1 px vertical lines in the same grey on the cell edge between them, full strip height. Neighbouring modules share the line; there is no gutter across. (This is the Juno/Jupiter scheme rather than the Prophet-5 one. The reason is the small size: at a 48 px pitch a 7-character label leaves 3 px to the cell edge, so two separate boxes with a gutter cannot fit between RELEASE and the next module; one shared line can. One scheme that works at every size beats boxes at 1x and something else at 0.75x.)
- The white 1 px rules under titles go.
- Synth page compartments (left edge .. right edge):
  - Row 0 (y 152..264): OSC 1 32..288 (columns 0-3), OSC 2 288..544 (4-7), XMOD 544..672 (8-9: TYPE, AMOUNT), SUB 672..800 (10-11: SHAPE, LEVEL), MIXER 800..1056 (12-15: BALANCE, NOISE, FUZZ, CRUSH). Dividers at 288, 544, 672, 800.
  - Row 1 (y 280..392): FILTER 32..352 (0-4), VOICE LFO 352..480 (5-6), ENV 1 480..736 (7-10), LFO 1 736..928 (11-13), blank 928..1056 (14-15, no tab). Dividers at 352, 480, 736, 928.
  - Row 2 (y 408..520): ENV 2 32..288, LFO 2 288..480, ENV 3 480..736, LFO 3 736..928, OUT 928..1056. Dividers at 288, 480, 736, 928.
  - Row 3 (y 536..648): PART SETUP 32..544, PAGE 544..800, SETUP 800..928, PROGRAM 928..1056. Dividers at 544, 800, 928.
  - Dividers 480, 736 and 928 line up through rows 1 and 2; 288 through rows 0 and 2; 544 and 800 through rows 0 and 3.
- The split of MIXER into XMOD, SUB and MIXER moves knobs only inside columns 8-15 (today: BALANCE XMOD AMOUNT SUB SUB LVL NOISE FUZZ CRUSH). It is there for the lettering: once the title carries the noun, the labels can be whole words (TYPE, AMOUNT; SHAPE, LEVEL) and SUB LVL disappears. It also puts the sources on the left and the mix on the right.
- Top block: stays where it is. The PART rule (x 40..215, y 48) and plain title become a PART tab with its top-left at (40, 37); the part numbers lose their plates.

### 2.3 Type specification by role

| Role | Letters | Advance | Ink | Position |
|---|---|---|---|---|
| Module title (tab) | 5 x 7 capitals | 7 px (1 px extra letter-spacing) | #0a0b0d letters on a #f6f6f2 tab | Tab is (7n + 6) x 11 px for n characters; its top-left corner is the compartment's top-left corner and covers the frame there. Letters start 4 px in, 2 px down. |
| Knob label, key caption, part number, list row | 5 x 7 capitals | 6 px | #f6f6f2, no plate | Centred on the control; text rows rowY + 32 .. rowY + 38 for knobs and for keys alike (key captions drop 8 px in the top block so SIZE, DATA, VIEW share rows 128..134). |
| Label of the control the DATA knob is editing; selected row in any list | same | 6 px | #b4e61e (the display's lime), plus a 1 px lime line the width of the text on row rowY + 40 | same |
| Inert control (knob or key) | same | 6 px | #7a7e85 | same; a module whose controls are all inert gets a #7a7e85 tab |
| Display | unchanged dot matrix, lower case | unchanged | #b4e61e | unchanged |

- Tab widths: SUB 27, PART 34, XMOD 34, OSC 1 41, MIXER 41, FILTER 48, PROGRAM 55, VOICE LFO 69, PART SETUP 76, DESTINATION 83, OVERSAMPLING 90, VOICE TO PART 97. A title must leave at least 2 px to the next divider.
- Inside a strip, top to bottom: rows 0-10 tab, 25 blank rows, drawn knob rows 36-77, 10 blank rows, label rows 88-94, 16 blank rows, frame line row 111. The knob centre is the strip centre.
- Example, FILTER: tab x 32..79, y 280..290, letters from (36, 282); knobs at x 64, 128, 192, 256, 320, y 336; labels on rows 368..374.
- White ink stays about the same: roughly 14,200 px against 13,981 today. It moves off the rules (3,712 px) and the key plates (3,288 px) onto the titles (about 7,600 px).
- Why lime for focus: the display shows the focused parameter, so the label of that parameter is lettered in the display's colour. The plate then means one thing only: a title.
- Sizes: 1.5x uses the existing 8 x 10 letters, tab advance 11, tab (11n + 9) x 16. 2x is the 1x drawing doubled, as now.

### 2.4 Options considered for the title and rejected
- Letters doubled both ways (10 x 14, advance 12): VOICE LFO needs 114 px with padding; fits the 128 px module at 1x by 14 px, does not fit 96 px at the small size; OVERSAMPLING (142 px) does not fit at 1x either. Adds 7 rows to every strip.
- Letters doubled in height only (5 x 14): fits, but the bars become 2 px against 1 px stems; it reads as a second, condensed face, against the one-font rule.
- Bold by smearing 1 px sideways: M, N, W, B and 8 close up (the second row of M becomes six solid pixels). A true bold needs about 40 redrawn glyphs, which is a new font; the user said to keep the font.
- Inverse tab plus 1 px letter-spacing needs no new glyphs and reuses a device the panel already has.

### 2.5 Wording rules
1. A label is one word of at most 7 characters; a trailing number is allowed (ENV 2).
2. The title carries the noun. A label never repeats it and never needs a second word; if it does, the module is cut wrong (this is why SUB and XMOD become modules).
3. A word longer than 7 letters is cut at a syllable (RESO, PARAM, DEST) or uses the instrument's own short word (XMOD). Vowels are never dropped (no LVL, no AMT).
4. "ENV 2" and "LFO 2" under FILTER stay: they are the instrument's own names for those two amounts ("env2", "lfo2" in `D:\000 software projects\eureka-vst\controller\resources.cc` 174 and 177), and with titles on tabs they can no longer be taken for titles. I tried "ENV AMT" and "LFO AMT": at the small size two 7-character two-word labels side by side run together as "ENV AMT LFO AMT", which is how rule 1 was found.
5. Lists and tables print full names (OUTPUT GAIN, TUNED WHISTLE); the 7-character rule applies only to text that sits under a control on the column pitch.

### 2.6 The small size (0.75x, 816 x 504) and fit-to-screen
- Never resample. Draw the small size from the same rules with unit 12: colX(c) = 48 + 48c, rowY(r) = 156 + 96r, strips x 24..792, y rowY - 42 .. rowY + 42 (84 px), gap 12, knob sprite 36 px, key 24 x 12.
- All type is drawn at exactly the 1x sizes in the table: 5 x 7 letters, 6 px advance, tabs (7n + 6) x 11. Type constants must not pass through the size multiplier (`q()` at HardwarePanelView.h 65 would make the 2 px padding 1.5).
- Inside a small strip: rows 0-10 tab, 16 blank, knob, label rows 66-72, 10 blank, frame line row 83. Labels: 7 characters leave 3 px to a divider and 7 px to a 7-character neighbour. Plain key captions: OPTIONS and EXTRAS end 10 px apart (with today's plates they would be 6 px apart).
- Display: keep 2 px dots; character advance 11 instead of 14 (40 characters = 439 px in the 468 px window), line advance 17 instead of 22.
- So the small size reads as well as 1x: the letters are the same pixels, only the knobs and the spacing shrink. This is the size that fits the user's 1024 px screen today.
- Fit-to-screen should pick the largest of the drawn sizes that fits, not a free ratio.
- If the grid reviewers bring 1x down to 1024 px with a 60 px pitch and the 1x sprites, nothing in the type table changes: type only sets a floor of 48 px on the pitch. At 60 px a 7-character label keeps 19 px to its neighbour.

### 2.7 Other pages
- MOD, SEQ, MULTI: every section title becomes a tab on a compartment; the long ones fit (VOICE TO PART 97 px, MODIFIER 1 76 px in a 192 px compartment). If MOD and MULTI become tables, as the user asked, column heads are tabs, rows are print, the selected row is lime: the same three styles, and it settles the two open "two selection styles" findings (R18-4, R20-5).
- EXTRAS and OPTIONS: the one-column section titled EXTRAS (HardwarePanelView.cpp 1097) has a 48 px tab, which fills a 48 px compartment at the small size; fold that key into its neighbour. The 8-character captions fail the small size; EXTRAS should be a list with full names (rule 5), which also fills the empty lower half.
- LIBRARY and the save dialog: list frame, TAGS and ACTIONS each get the same frame and tab; the selected preset is lime.
- Sparse pages keep all three strips drawn; an unused compartment has no tab.

## 3. What would break this proposal

1. Too much white in one place. Nineteen white tabs may glare the way the key plates do now, even though the total is unchanged. Fallback: tab in #474a50 with #f6f6f2 letters; the hierarchy survives, weaker.
2. Lime focus read as a state. A lime label might be taken for "on", next to green LEDs (#3cdc3c). Fallback: white label with the 1 px underline only.
3. Shared dividers read as a spreadsheet. The user asked for each module to be outlined and may mean separate boxes. Separate boxes work at 1x (colX +/- 28, 8 px gutter) but not at the small size, where a 7-character edge label has 3 px to spare. If boxes are required, the small size needs a 6-character limit, and SUSTAIN, RELEASE, BALANCE and VOICING all break it.
4. The native small size is real work: a third geometry, new 36 px knob, 24 x 12 key, LED and logo sprites from the sprite script, and a display at 11 px advance whose characters are 1 px apart, which may look cramped. If the art does not hold at 36 px, the alternative is a 1024 px wide 1x (60 px pitch, 1x sprites) and no small size at all.
5. The 7-character limit bites later. Any new parameter with a long name must be cut or moved to a list. It also forces the EXTRAS redesign before the small size ships.
6. Splitting MIXER departs from the instrument's page, which holds all eight as one mixer page (`D:\000 software projects\eureka-vst\controller\parameter.cc` 418-467), and adds two titles. If the split is refused, the fallback labels inside one MIXER are SUB (level) and SUB WAVE cannot be used (8 characters, two words); the shape knob would have to be WAVE, which is ambiguous beside two oscillators.
7. Rows moved up 16 px: anything placed by a fixed y rather than by rowY (pop-up lists, the save dialog, the library frame) must be rechecked. The bottom margin (24 px) still differs from the side margin (32 px).
8. Framing shows the holes. Row 1 columns 14-15 and the second cell of OUT become visibly empty compartments; that is honest, but it needs the grouping reviewers' answer for what goes there.
9. Titles are left-aligned on the corner while labels are centred: two alignments on one panel. I accept it because the tab is part of the frame, not of the knob row.

## Evidence that is not in the repository
The measuring script and three pictures (0.75x resampling test of row 1, and sketches of the FILTER and VOICE LFO compartments at 1x and at the small size) are scratch files and may be cleared:
- `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r06-type-measure.js`
- `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r06-scale075-row1.png`
- `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r06-sketch-1x.png`
- `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\r06-sketch-075.png`
