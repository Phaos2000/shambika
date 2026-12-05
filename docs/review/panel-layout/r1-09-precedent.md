# r1-09: Hardware-synth precedent

Reviewer 09, read-only. Sources:
- Picture: D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png (decoded and measured pixel by pixel with a throw-away node script; all numbers below are at 1x).
- Code: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp (head() 424-429, section() 439-442, knob() 444-469, top block 786-825, row 3 832-853, synthPage() 877-928, palette 19-20) and D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h (Geometry 61-69).
- Palette: D:\000 software projects\eureka-vst\mockups\themes\sprites\make_sprites.js lines 11-27.
- Earlier rounds: D:\000 software projects\eureka-vst\docs\review\eurythmy\r03-grid-hardware.md and r17-hw-synth.md.

A caution on the precedent section: it is written from memory, with no photographs or drawings checked. Section names and the general treatment of each panel I am confident of; the ratios are my estimates and are marked as such. The argument rests on the pattern that all of them share, not on any one figure.

---

## A. How real panels mark and space their modules

| Panel | How a module is marked | Where the title sits | Gap across a module boundary, compared with the gap between two knobs inside a module (estimate) | What stops the black looking dead |
|---|---|---|---|---|
| Moog Minimoog (and Behringer Model D) | Thin white vertical lines, full height of the controls, between CONTROLLERS, OSCILLATOR BANK, MIXER, MODIFIERS, OUTPUT | In a strip along the bottom edge, larger than the knob legends | About 1.2 to 1.5 times; the line sits in the gap | Silver knob caps, numbered scales round every knob, blue and orange rocker switches, wood |
| Moog Sub 37 | Thin white outlines round each group | At the top of the outline, caps, larger than control legends | About 1.3 to 1.5 times | Backlit buttons in several colours, white LED rings, large filter knob |
| Sequential Prophet-5, Pro-One (and Behringer Pro-1) | A thin white outlined box round each module (POLY-MOD, OSCILLATOR A, MIXER, FILTER, AMPLIFIER ...), two rows of boxes | Top of the box, caps, heavier than the knob legends | About 1.4 to 1.6 times, with a clear strip of bare panel between two box edges | Silver-capped knobs, 0-10 numerals round each knob, red LEDs in the switches, wood case |
| Sequential Prophet Rev2, OB-6 | Rev2: thin outlined boxes. OB-6: Oberheim blue pinstripes and a title line per section, no vertical lines | On or just above the line that spans the section | Rev2 about 1.3 times with a box edge; OB-6 about 1.5 to 2 times with no vertical mark | One accent ink (Oberheim blue), red LEDs, red numeric display |
| Roland Jupiter-8 | A title strip across the top of the control area, sections divided by thin vertical lines | Centred in the strip above its section | About 1.5 to 2 times; line in the gap | An orange accent line, a row of buttons in several colours, slider caps, aluminium ends |
| Roland Juno-106 (and Behringer DeepMind, loosely) | A header band over each section, vertical lines between sections | Reversed out of the band, centred | About 2 times | Red and blue stripes, coloured buttons, white slider caps |
| Korg MS-20 | White lines and outlined blocks; the patch field uses boxes with filled label tabs | Top of each block; labels on the patch field are reversed (black on white) | About 1.0 to 1.3 times; always a printed line in the gap | Dense white print: scales, arrows, signal-flow lines, the patch field |
| Korg minilogue | One thin vertical line between sections | Top-left of the section, bold | About 1.0 to 1.3 times; line in the gap | Bare aluminium panel, wood back, a lit display |
| Elektron (Analog Four, Digitakt) | None: few controls, grouped by the display and by gaps | Small legends in two inks, white for the main function and grey for the second | Not one-knob-per-function, so no module gap | Coloured back-lit keys and a bright display |
| Mutable Shruthi | None: four pots under a 2x16 display, the page names printed as a small table by the LEDs | Lower-case, thin, beside the switches | Pots on one even pitch that matches the display columns | Display, LEDs, the tinted acrylic case, fine ornament in the print |
| Mutable Ambika | None: eight pots round the 40x2 display (the brief says six-ish), a column of switches with LEDs and the page names printed beside them | Lower-case, thin, beside the switches | One even pitch; grouping is done by the display | Display, LEDs, translucent case |

Four things hold across every one-knob-per-function panel in that table.

1. **A gap alone is only used when it is big.** Where there is no vertical line (OB-6, Juno header bands), the gap across a boundary is at least 1.5 times, usually 2 times, the gap inside a module. Where the gap is about the same as the knob gap (Minimoog, minilogue, MS-20, Jupiter-8), there is always a printed line in that gap running the full height of the controls. No panel I know uses an equal gap with no vertical mark.
2. **The title is never the same weight as a knob legend.** It is bigger, or bolder, or reversed out of a band, or in a second ink, or set apart in its own strip.
3. **Lines are lighter than lettering.** A printed outline is a hairline, thinner than the stroke of the letters, so the boxes sit behind the words.
4. **Black panels are never one tone and one ink.** There is always at least one of: a second ink, a header band, a second material (caps, wood, aluminium), numerals round the knobs, coloured switches or LEDs spread through the modules.

The real Ambika and Shruthi do none of this because they do not need it: they have no modules on the panel, only pages on the display. Shambika's hardware theme lays every page out as one knob per function, which the real instrument never did, so the Mutable panels give the lettering manner (thin, plain, undecorated) but not the answer to how modules are marked. That answer has to come from the one-knob-per-function panels above.

---

## B. Findings on this panel, ranked

### 1. The gap between two modules is exactly the gap between two knobs, and nothing is printed in it (high)
Measured on synth-1x.png: a knob with its shadow covers x 44..83 (40 px), the next 108..147, so 24 px of bare panel lie between any two neighbouring knobs. Across the OSC 1 / OSC 2 boundary (TUNE at column 3, SHAPE at column 4) the bare panel is the same 24 px. Ratio 1.0. The only mark is a 16 px break in a 1 px line (rule runs y 192: 40..279, 296..535, 552..1047), which sits 11 px above the knobs and stops there. By rule 1 above, a ratio of 1.0 needs a printed line in the gap; this panel has neither the gap nor the line. It comes from section() at HardwarePanelView.cpp:439-442 (rule ends at colX +- 24) on the even 64 px pitch of HardwarePanelView.h:66.

### 2. Rows are separated four times more strongly than modules, so the eye reads three long rows of knobs (high)
Vertical, column 0, measured: title 182..188, rule 192, knob 204..245, label 256..262, next title 310. Inside a module nothing is further apart than 11 px (rule to knob 11, knob to label 10, title to rule 3). Between one row's labels and the next row's title: 47 px. So down the page the grouping ratio is 47 : 11, about 4.3; across the page it is 24 : 24, 1.0. The panel therefore shows three stripes of 16, 14 and 15 identical knobs, each stripe under a dashed line. That is the "weird and incoherent" spacing: strong grouping in one direction, none in the other.

### 3. Title and knob legend are the same letter, size, weight and colour (high)
Both are the 5x7 face in legend white #f6f6f2 (head() line 428, knob() line 459). The title is told apart only by being above a line. By rule 2 no real panel does this. On the page it means "OSC 2" and "SHAPE" are equal voices 68 px apart.

### 4. One tone, one ink, and the drawn depth is invisible (high: this is the "dreary")
Colour count of synth-1x.png: below the top block (y 160..672) 83.8 % of the pixels are the one plate colour #0a0b0d; knob and key body #272a2e 9.0 %; legend white 2.0 %; pure black #000000 4.1 %. That black is the knob outlines and shadows, and black on this plate is a lightness step of 3 on a scale of 100 (plate L* 3.0), so 26,423 drawn pixels show as nothing. The three darkest palette entries after the plate (#131518, #1c1f23: L* 6.7 and 11.6) are barely used on the page (#1c1f23: 253 pixels). On the synth page the only hue below the display is one green LED (46 pixels). By rule 4, a real black panel always carries a second tone or ink; this one has the tones in its palette and does not spend them.

### 5. The earlier rounds measured sameness and called it coherence (medium; why the panel stayed incoherent)
D:\000 software projects\eureka-vst\docs\review\eurythmy\r03-grid-hardware.md lists under "checked and holding": "Section gutters: 16 px between every pair of adjacent sections on every page." That is the very thing now complained of. Those rounds asked "is every like thing drawn alike?" and the answer was yes. They never asked "are unlike things drawn differently, in a declared proportion?" The gap inside a module and the gap between modules are two different relations and were given one number. Finding R17-2 in r17-hw-synth.md then split ENV n / LFO n into two sections "gutter 16 by construction", which added three more of the weak breaks. Proportion needs at least two measures and a ratio between them; the panel has one.

### 6. Forty-five identical controls (medium, noted only)
Every parameter on the page is the same knob, including the stepped ones (SHAPE, MODE, SYNC, XMOD, SUB). Real one-knob panels mix knobs with switches and LEDs, and that mix is a large part of why they do not look monotonous. This is true to the Ambika (everything is a pot value) and was the subject of r21-stepped-knobs.md, so I do not reopen it; it does mean the module marking has to carry more of the visual interest than it would on a Prophet.

### 7. Holes that a line hides and a box will show (medium)
Row 1 stops at column 13 (rule ends x 919; columns 14-15 bare, 128 px). OUT has a 112 px rule over one knob (936..1047, knob at 936..984; HardwarePanelView.cpp:926-927). Both are already on the list (R03-5, R01-4). They matter here because any outline treatment turns them from a short line into a visible notch.

### 8. The bottom-middle screw sits where a module wall must go (low)
Screw sprite at x 536..551, y 648..663. The boundary between PART SETUP and PAGE is at x 544. r03 praised the screw for sitting "exactly in the gutter"; any wall or outline there runs through it.

---

## C. Proposal: ruled strips with shared walls, a tinted title band, grey hairlines

In one sentence: keep every knob where it is, and print what real panels print when modules sit one knob-gap apart: a line in the gap, a band behind the title, and lines lighter than the lettering.

It answers the user's suggestion with a qualified yes. Every module is outlined, but neighbours share one wall instead of each having its own box. Two separate boxes do not fit: in the 24 px between two knobs, two walls and a gutter leave 7 to 8 px from knob to wall, a third of the 24 px between knobs inside the box, so every box would look stuffed. One shared wall in the middle of the gap leaves 11 to 12 px either side, exactly half the knob gap. This is the Minimoog, minilogue, Jupiter-8 and MS-20 arrangement, and the arrangement of any rack of modules.

### C1. Grid (nothing existing moves)
- Unit U = 16. Knob columns colX(c) = 64 + 64c, c = 0..15. Knob rows rowY = 224, 352, 480, 608. All unchanged.
- New, declared once: **cell lines** at x = 32 + 64k, k = 0..16, that is 32, 96, 160, 224, 288, 352, 416, 480, 544, 608, 672, 736, 800, 864, 928, 992, 1056. Each lies midway between two knob columns. A module that owns columns a..b has its left wall on cell line a and its right wall on cell line b + 1. Two modules side by side therefore draw the same pixel column: one shared wall, no special case in code. The outermost right wall is drawn at x = 1055 so the side margins are 32 and 32.
- New row box, for row centre rowY:
  - top line y = rowY - 48 (176, 304, 432, 560)
  - title band: the 15 rows rowY - 47 .. rowY - 33, filled
  - band bottom line y = rowY - 32 (192, 320, 448, 576). This is today's rule, in the same place, recoloured and lengthened by 8 px at each end.
  - body down to the bottom line y = rowY + 47 (271, 399, 527, 655)
  - walls run from the top line to the bottom line, through the band.
- Title: same face, same x as today (cell line + 8 = colX(a) - 24), text rows rowY - 43 .. rowY - 37 (1 px higher than today), so 4 px of band above and 4 below.
- Clearances inside a box, all between 8 and 12 px (U/2 or a little more): wall to knob 11 and 12; band line to knob 11; knob to label 10; label to bottom line 8. Key label plates on row 3 end at y 648, 6 px above the line.
- Between boxes: 0 px side by side (the shared wall), 32 px (2U) of bare panel between rows (272..303 and so on). On pages that already leave a blank column between groups (OPTIONS, MULTI, EXTRAS, the modifiers page), the same rule gives separate boxes one whole cell (64 px) apart. So the panel has exactly three separations, each twice or more the one before: half-gap to a wall (12), row gutter (32), blank cell (64).

### C2. Ink (all sixteen colours as they are; no sprite changes)
- Lines (walls, top, band bottom, bottom): palette 7, #7a7e85, 1 px. A 1 px line cannot be thinner than a 1 px letter stroke, so the hairline of real silkscreen is imitated by lightness: grey line (4.8 : 1 against the plate) behind white lettering (18 : 1). Two inks, as on Roland and Elektron panels.
- Band fill: palette 4, #1c1f23 (L* 11.6 against the plate's 3.0; white on it is 15 : 1). Not palette 5, which is the key and knob plastic and would make the band look like a long key. Not white: a white plate already means "key label" and "focused knob" on this panel.
- Body: left as bare plate. I argue against tinting the bodies: palette 3 is the colour of a held-down key and close to the display background, so keys pressed on a tinted body would dissolve into it; and a real black panel is black.
- Titles and knob legends: palette 8, unchanged. The hierarchy rule 2 asks for now comes from the band, not from a second letter size, which the 5x7 face cannot give.

### C3. Synth page, wall by wall (x of walls; y from the row box)
- Row 0, y 176..271: 32 | OSC 1 | 288 | OSC 2 | 544 | MIXER | 1055
- Row 1, y 304..399: 32 | FILTER | 352 | VOICE LFO | 480 | ENV 1 | 736 | LFO 1 | 928. Columns 14-15 stay bare panel.
- Row 2, y 432..527: 32 | ENV 2 | 288 | LFO 2 | 480 | ENV 3 | 736 | LFO 3 | 928 | OUT | 1055
- Row 3, y 560..655: 32 | PART SETUP | 544 | PAGE | 800 | SETUP | 928 | PROGRAM | 1055

No knob, key, label or LED moves. The walls stack: 288 in rows 0 and 2; 544 in rows 0 and 3; 480, 736 and 928 in rows 1 and 2 (928 in row 3 as well). Only 352 and 800 stand alone. That stacking is what will make the page read as one construction instead of four unrelated rows.

Row 1's bare columns 14-15 are left bare on purpose: the rule is "no module, no box", the same as the blank columns on the other pages, and the MOD page has the same bare pair on its row 1. See D2.

### C4. Top block (changed as little as possible)
- PART becomes a module like any other: walls x 32 and 224, top line y 32, band rows 33..47, band line y 48 (today's rule, recoloured), bottom line y 143. Title rows 37..43 (1 px higher). Keys do not move; their lowest pixel is y 137.
- Right group (SIZE, DATA, VIEW): walls x 864 and 1055, top line y 48 (today's logo rule, recoloured and lengthened from 872..1047 to 864..1055), bottom line y 143, no band. The logo stays exactly where it is (872..1033, y 20..43) and stands on the box as its nameplate.
- Display: untouched (232..855, y 56..135). Its bezel is its outline. It then sits 8 px inside the walls at 224 and 864, 7 px under the y 48 line and 8 px above y 143, the same half-unit inset as every knob.
- The head is then a strip 32..1055 like the rows, 32 px above row 0 (144..175), the same gutter as between rows.

### C5. Two small consequences
- Remove the two screws in the middle of the top and bottom edges (the bottom one crosses the wall at x 544 and the line at y 655). Four corner screws remain, clear of everything (they end at x 23, the walls start at x 32).
- Take R03-1's shift of every y by -8 px (already measured in r03: the content sags 7.5 px). With boxes the bottom margin would otherwise be 16 px against 32 at the sides and top; after the shift it is 24 top (to the PART box) and 24 bottom. This is separable; the proposal fits without it.

### C6. Other pages
All 34 section() calls inherit the treatment from the one function, with no per-page work:
- MOD: SOURCE | LIST share the wall at 928; DESTINATION alone; AMOUNT | HALF share 928.
- MOD modifiers, SEQ arp, MULTI, EXTRAS, OPTIONS: separate boxes one blank cell apart, as their blank columns already imply.
- SEQ: one full-width box per row.
- LIBRARY list window and the MOD pop-up lists keep their own frames; like the display they are windows, inset 8 px from the cell lines (the library window at 40..752 already is; the MOD list at x 24 is not, which is R03-6, still open).

### C7. Sizes
- 0.75x (816 x 504): U 12, cell lines at 24 + 48k, row box 72 high, band 12 high holding the 5 px letters with 3 px above and below, row gutter 24, wall to knob about 9. Lines must be drawn at a whole 1 px, not scaled to 0.75 px. Shared walls are the reason this survives: a double wall with a gutter would be 1 + 5 + 1 px here and read as a smudge.
- 1.5x and 2x: every number above times the size; lines at the existing rule thickness.
- By-product: the ruled strip is 1024 px wide at 1x (32..1055), exactly the user's usable width; the panel is 1088 only because of the two 32 px margins.

### C8. What it does to the measured faults
| Fault | Now | After |
|---|---|---|
| Mark between two modules | 16 px break in a 1 px line, 11 px above the knobs | A wall the full 96 px height of the module |
| Across-page grouping ratio | 1.0 | Wall inside every boundary; rows 32 px apart, knobs 24 px apart with a wall at 12 |
| Title against legend | identical | title reversed out of a band |
| Share of one plate tone below the display | 83.8 % | about 71 % (bands about 10.7 %, grey lines about 2.5 %) |
| Tones in view | plate, plastic, white | plate, band, plastic, grey line, white |

### C9. An accent ink: considered and withdrawn
Rule 4 says one accent ink does more against dreariness than any amount of grey, and the palette could free an entry (8 #f6f6f2 and 9 #ffffff are 3 lightness points apart and cannot be told from each other). But the brief's later binding constraint ("keep the 16-ink palette, no new colours") rules it out, and I withdraw it. The proposal above uses only existing entries 4, 7 and 8 and changes no sprite. Recorded here only so that nobody re-proposes it without knowing the cost: a sprite rebuild and a colour the user did not ask for.

---

## D. What would break this proposal

1. **The band may not show.** #1c1f23 on #0a0b0d is 1.19 : 1. On a dim or badly set screen it vanishes. The structure survives on the lines alone, but the "dreary" complaint then stands. Check on the user's own screen first; the fallback is palette 5 for the band, at the cost of it resembling the keys.
2. **Boxes expose the holes.** Row 1 ends at 928 while rows 0 and 2 run to 1055, a 128 x 96 px notch; OUT is a two-cell box with one knob at its left. With rules these were short lines; with walls they are shapes. If the notch offends, the choices are a blank untitled cell (rack practice, but an empty box draws the eye), or regrouping rows 1 and 2, which is another reviewer's ground. 29 knobs in 32 cells leaves 3 blanks whatever is done.
3. **It can read as a table.** Shared walls and a band on every row are also how a spreadsheet looks. If the user meant each module to stand as its own island with panel showing all round it, shared walls will disappoint, and only a narrower knob pitch (which breaks the 16 px unit and the columns that line up down the page) gives true islands. I judge the shared wall the authentic answer at this pitch, but it is a judgement.
4. **Grey lines may look like wire.** Palette 7 everywhere might be too loud at 2x or too faint at 0.75x if that size is made by shrinking the 1x image instead of drawing at U 12. Dropping walls to palette 6 (#474a50, 2.2 : 1) is a one-constant change; a resampled 0.75x is a real risk for any 1 px line.
5. **Pinched plates.** Key label plates end 6 px above the bottom line (knob labels 8). If the focused-knob plate or the 1.5x rounding brings that under 5 px it will look cramped; the box bottom cannot move down without eating the row gutter.
6. **Head asymmetry.** PART has a band, the right group has the logo instead, and the logo rises 12 px above the PART box top. I think a nameplate may do that; someone applying "like goes with like" strictly may not.
7. **Pop-ups.** The MOD pop-up list (x 24..936, y 166..535) covers the row boxes only partly; box lines will show at its edges unless it is first moved onto the cell lines (R03-6).
8. **My memory.** Section A was written without checking photographs. If a detail of one panel is wrong the pattern still holds across the rest, but nobody should quote the ratios as measurements.

---

## E. Against the scope the brief gained after round 1 started

The brief was widened while this review was being written (MOD and MULTI as tables, every page as one system, a fit within 1024 px, keep the existing art). My angle is module marking, so only what follows from it:

1. **Fit within 1024 px.** Sixteen cells of 64 px are exactly 1024 px, so the ruled strip (x 32..1055) is already the whole budget; the 1088 comes only from the two 32 px side margins. A 1024-wide panel is therefore possible with no knob moved and no pitch changed: subtract 32 from every x, and the outer walls fall on the window edge (x 0 and 1023). The costs are real: no side margin at all, and the four corner screws (16 px, 8 px in from each corner) then sit inside the strip: the bottom pair overlaps the bottom line at y 655 and the top-right one touches the logo (which would end at x 1001, y 20..43). Either the screws go, or the outer walls are left undrawn and the panel edge stands in for them. The alternative, a 60 px pitch to keep a margin (16 x 60 + 2 x 32 = 1024), breaks the 16 px unit and the 48 px sprites' even spacing; I advise against it. At 0.75x the question disappears (816 px).
2. **Tables instead of knob grids (MOD, MULTI).** Precedent supports the user: no real panel shows 42 knobs for 14 routings. The Minimoog, Prophet and Jupiter print a routing as switches or a list; the Ambika and Shruthi show it on the display, one line per slot. A table fits this frame without a new rule: the table is a module body, its column-heading row is the title band (same 16 px band, same fill, same line), and its columns stand on the cell lines. Row lines inside a table should be palette 6, one step fainter than module walls, so the table reads as one module and not as fourteen.
3. **Sparse pages (OPTIONS, EXTRAS, LIBRARY).** Real panels never stretch a module to fill space and never leave a ragged edge; they leave whole blank panel, and they keep every box edge on a line some other box uses. With cell lines and the four fixed row boxes, a sparse page keeps its modules at their natural width, top-left, and the unused row boxes are simply not drawn: bare plate between y 176 and row 3. That is honest hardware (a blank panel area), and it will look deliberate once the modules that are there have full outlines; today it looks accidental because rules "end at random x". Whether the empty rows should instead be filled is another reviewer's question.
4. **Keep the art.** Everything in section C is built from existing palette entries and the existing rule; no sprite, font or logo changes.
