# r1-02: module outlining

Reviewer 02, read-only. Angle: should each module be outlined, and if so exactly how.

Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp (inks 18-23, loadGeometry 216-254,
head 424-429, section 439-442, knob 444-469, key 544-562, drawStatic 564-578, render 777-860, synthPage 877-928),
D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h (Geometry 61-69),
D:\000 software projects\eureka-vst\mockups\themes\sprites\make_sprites.js (palette), and the pictures in
D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\. All "measured" numbers were read out of
D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png by decoding it with a node
script; the same script redrew the page with outlines from the real sprites so the choice below was looked at, not
imagined. Those mock-up pictures are temporary (I may write only this file): folder
C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\c52c865e-8373-472a-9f84-b741a59e4e07\scratchpad\, files
B-grey-lift.png (the proposal), B-white-lift.png, B-dim-lift.png, A-grey-lift.png, B-grey-lift-075.png (0.75x) and
mock.js (regenerates them from synth-1x.png). Copy them if they are wanted.

Verdict in one line: outline, yes. Square 1 px boxes in the existing mid grey, neighbours sharing one wall, title
notched into the top edge, everything moved up 16 px so the boxes clear the bottom screws. No new colour.

## 1. Findings, ranked

**F1. The gap between two modules is the same 16 px as the gap between two knobs, and it is marked only by a 1 px
line that stops 8 px above the knobs.** Measured on synth-1x.png, pixel row 192: rules at x 40..279, 296..535,
552..1047, so the breaks are 280..295, 16 px. Knob discs in columns 0 and 1 are at x 44..83 and 108..147, knob frames
40..87 and 104..151: also 16 px. The rule is at rowY - 32, the knob and its label occupy rowY - 20 to rowY + 38, so
across the 59 px where the eye actually is, nothing at all says where OSC 1 ends and OSC 2 begins (section(),
HardwarePanelView.cpp 439-442). This is the "weird and incoherent" spacing: it is not irregular, it is perfectly
regular, and that is the fault. 53 identical knobs on one 64 x 128 lattice, grouped by sixteen hairlines.

**F2. More space cannot fix F1, so a mark has to.** Row 0 uses all 16 columns (OSC 1 4, OSC 2 4, MIXER 8). A module
gutter visibly wider than the knob gap needs at least 16 px more per break; the panel is already 64 px over the user's
1024 px screen. Whatever separates modules must live inside the existing 16 px.

**F3. A module has a top and nothing else, so empty cells read as accidents.** Row 1 has no ink at all right of x 919
(columns 14-15 empty); OUT has a 112 px rule (936..1047) over one knob and one empty column (lines 926-927). With open
rules nobody can tell a deliberate hole from a missing control.

**F4. The bottom band is too shallow for any frame, and the outer margins are unequal.** Row 3 key plates end at
y 648; the three bottom screws occupy y 648..663 (drawStatic 564-578); the middle one (x 536..551) sits exactly in the
16 px break between PART SETUP (rule ends 535) and PAGE (starts 552). Content margins: left 40, right 40, bottom 23,
top 20 (logo) or 38 (PART title). A box closed at a sensible depth under row 3 (rowY + 48 = 656) would run through all
three bottom screws.

**F5. The fixed top band uses three different enclosures.** PART: open rule 40..215 at y 48. LCD: full bezel
232..855, y 56..135. Logo, SIZE, DATA, VIEW: rule 872..1047 at y 48 with the logo standing on it. PART's keys end at
x 200, leaving 8 px on the left of its rule and 15 on the right.

**F6. The panel already has two rectangle meanings that a module frame must not copy.** A white filled plate with
dark letters means "key label" or "the knob being edited" (knob() 444-469, key() 544-562). A panel of ink 3 with 1 px
edges means "a window sunk into the plate" (LCD bezel, library list 1212-1222, MOD list 1591-1624).

**Why the earlier rounds left this standing.** They checked whether each part obeyed the panel's own rules, and it
does. D:\000 software projects\eureka-vst\docs\review\eurythmy\r03-grid-hardware.md lists "section gutters: 16 px
between every pair of adjacent sections" under "checked and holding". D:\000 software projects\eureka-vst\docs\review\
eurythmy\r17-hw-synth.md (R17-2) asked for ENV and LFO to be split by one more 16 px break, which was done (lines
914-915) and added four more separators of the same too-weak kind. Nobody asked whether a break equal to the knob gap,
drawn only in a hairline above the knobs, can separate anything. The rule system was audited; the rule was not.

## 2. Comparison, for and against

Contrast figures are luminance ratios against the plate (ink 2, #0a0b0d).

| way of marking | for | against |
|---|---|---|
| Open rules (today) | Least ink; the Shruthi and Ambika look. | F1-F3. Cannot be repaired by spacing (F2). |
| Tinted zone per module | Quiet; no lines. | The only tints in the palette are ink 3 (1.08 to 1) and ink 4 (1.19 to 1): invisible on a dim or cheap screen. Ink 3 already means "sunk window" and "key held" and is the knob sprite's own shoulder colour, so knobs lose their edge on it. Ink 5 is the knob body. A usable tint needs a new colour, and the plate was fixed as flat black by the user's decision. Out. |
| Title in a filled band (Jupiter-8, Juno, OB-6 manner) | Strongest titles. | A white band is the key-label plate (F6) at over twenty times the size: about 11,000 white pixels per row against 1,000 for a rule, brighter than the LCD and LEDs. A grey band (ink 5 or 6) is the knob and key body colour, so it reads as a long key. And a band is still only a top: below it F1 remains unless side walls are added, at which point it is a box with a heavy lid. Out. |
| Outlined box, white (ink 8), 1 px | Crisp at every size. | Mock-up B-white-lift.png: the frames are as loud as the legends (18 to 1), the page turns into a wireframe, and titles no longer stand out from their own box. |
| Outlined box, dim grey (ink 6), 1 px | Most elegant at 1x (B-dim-lift.png). | 2.2 to 1. Gone on a poor screen, and gone at 0.75x if that size is made by shrinking the 1x picture. |
| Outlined box, 2 px at 1x | Reads from across the room. | Every other straight line on the panel is 1 px at 1x; a 2 px frame is heavier than the knob outlines it surrounds. |
| Rounded corners | Softer; Moog Voyager manner. | Shared walls meet in T-junctions, which cannot be rounded, so the page would have two corner kinds. At 1.5x curves are built from 2 x 2 blocks, so a 2-3 px radius has no clean form there, and at 0.75x it is a single missing pixel. |
| **Outlined box, mid grey (ink 7), 1 px, square, title notched** | Puts a mark in the 16 px gap from top to bottom, which is the one thing F1 needs. Costs no width. Makes title, knobs and labels one object. Makes holes deliberate. Same frame works for a table or a list. 4.8 to 1: clearly visible, clearly quieter than the white legends. | See "honest case against" below. |

Honest case against outlining at all:
- It nearly triples the line ink: about 10,700 grey pixels on the synth page against about 4,060 white ones today.
  Lower contrast offsets that, but the page gets busier, not calmer.
- It adds structure, not life. "Dreary" is 53 identical knobs; boxed, they are 53 identical knobs in boxes. The
  outline answers "incoherent", not "dreary". The cure for dreary is fewer knobs where values are discrete (the MOD and
  MULTI tables the user asked for), and the frame has to suit those too.
- Boxes expose every weakness open rules hide: a one-knob module, a hole of one column on one row and two on the
  next, a 70 percent empty OPTIONS page. That is a cost now and the reason to do it.
- Walls 8 px from a knob frame are tight. It holds at every size (numbers below) but leaves nothing to spare.

Pick: the last row of the table. The notch title and the plain thin box are the Prophet-5 convention; sharing one
divider between neighbours is the Jupiter-8 one. Both are needed here because 16 px between knobs has room for one
line, not for two walls and a gap.

## 3. Proposal

### 3.1 Grid (1x; nothing leaves the 16 px unit)

- Panel stays 1088 x 672 = 68 x 42 units. Knob columns stay: centres x = 64 + 64c, c = 0..15.
- Wall positions: x = 32 + 64k, k = 0..16 (32, 96, ... 1056). Each is the midline between two knob columns and the
  outer two are the page margin. 17 possible walls; a wall is drawn only where a module starts or ends.
- Everything moves up 16 px. Knob rows: centre y = 208, 336, 464, 592 (rowY(r) = (13 + 8r) * U,
  HardwarePanelView.h line 67). LCD centre y = 80 (lcdCY = 5 * U, line 68); the PART keys and SIZE, DATA, VIEW move
  with it.
- Vertical bands, in units from the top: margin 2, top band 6, channel 3, then four times (box 5, channel 3) with the
  last channel replaced by a margin of 2. In pixels: top band y 32..128; boxes y 176..256, 304..384, 432..512,
  560..640. Channels between bands are 48 px, all equal, including top band to row 0.
- Outer margin is 32 px on all four sides (today 40, 40, 20 or 38, 23). Top screws (y 8..23) are 8 px above the top
  line; bottom screws (y 648..663) are 7 px below the bottom line; the wall at x 544 ends 7 px above the middle bottom
  screw.

### 3.2 The frame

For a module on columns c0..c1 of row r:

- x0 = colX(c0) - 32, x1 = colX(c1) + 32, y0 = rowY(r) - 32, y1 = rowY(r) + 48. A box is 80 px (5 units) tall.
- Four straight lines, thickness T (1 px at 1x), colour ink 7 (#7a7e85, kGrey). Top: pixels x0..x1 on row y0. Bottom:
  the same on row y1. Sides: columns x0 and x1, rows y0..y1. Square corners, no fill.
- Title: the present 5 x 7 caps in ink 8, left edge at x0 + 8, top at y0 - 3, so the line runs through the middle
  row of the letters. The line is erased from x0 + 4 to 4 px past the title's last pixel (4 px of plate each side).
  x0 + 8 is exactly where the title starts today (colX - 24), so titles move 7 px closer to their knobs and not
  sideways. No title above the box, no second rule.
- Clear plate inside: top line to knob frame 7 px (disc 11, title 8); wall to knob frame 7 px left, 8 right (disc 11
  and 12); label bottom or key-plate bottom to bottom line 9 and 7 px. Everything sits 8 px, give or take one, from
  its frame.
- Where two modules are neighbours on a row they share one wall: this module's x1 is the next one's x0, drawn once.
  Never two lines side by side. The titles of both stay left-aligned, so the notch never crosses a junction.
- Boxes on different rows never touch (48 px channel). A module that spans several rows (a table, a list) runs from
  the top line of its first row to the bottom line of its last, for example y 176..512 for rows 0-2.
- A hole is bare plate, whole columns wide, with a wall on each side belonging to the neighbouring modules.
- Windows (LCD, library list, MOD list) keep their own look, ink 3 fill with edges, so "sunk window" and "module" stay
  two things. Their outer edges should land on the same wall and line positions.
- Narrowest box is one column: 64 px holds a title of up to 8 letters (47 px). VOICE LFO and SMR4 JUMPER sit in
  two-column boxes and fit.

In code terms this replaces head() (424-429) for sections: four fillRects in ink[kGrey] and a plate-coloured
fillRect behind the title before drawText. Section calls keep their arguments.

### 3.3 Synth page

Wall x positions per row; "|" is a wall, numbers are knob columns.

- Top band, y 32..128: PART box x 32..224 (PART notched as a title); LCD bezel x 232..855, y 40..119, unboxed, 7 and 8 px
  from its neighbours; right box x 864..1056 with the logo notched into its top line where a title would be (logo at
  x 876..1043, y 20..43, line erased 872..1047), SIZE, DATA, VIEW inside. PART's second key column moves 16 px right
  so its ink ends 7 px from the wall, as on the left (F5).
- Row 0, y 176..256: | OSC 1 0-3 | OSC 2 4-7 | MIXER 8-15 |, walls 32, 288, 544, 1056.
- Row 1, y 304..384: | FILTER 0-4 | VOICE LFO 5-6 | OUT 7 | hole 8 | ENV 1 9-12 | LFO 1 13-15 |, walls 32, 352, 480,
  544, 608, 864, 1056.
- Row 2, y 432..512: | ENV 2 0-3 | LFO 2 4-6 | hole 7-8 | ENV 3 9-12 | LFO 3 13-15 |, walls 32, 288, 480, 608, 864,
  1056.
- Row 3, y 560..640 (unchanged order): | PART SETUP 0-7 | PAGE 8-11 | SETUP 12-13 | PROGRAM 14-15 |, walls 32, 544,
  800, 928, 1056.

Changes from today: ENV 1, LFO 1, ENV 3, LFO 3 move two columns right; OUT moves from row 2 column 14 to row 1
column 7 and loses its empty column. Result: every row starts at 32 and ends at 1056; rows 1 and 2 are each a
seven-column block, a two-column channel, a seven-column block (FILTER 5 + VOICE LFO 2 = ENV 4 + LFO 3); ENV 1 over
ENV 3 and LFO 1 over LFO 3 still stack knob for knob; the LFO 1 and LFO 3 boxes line up with the top right box
(864..1056); wall 544 runs through rows 0, 1 and 3; wall 288 through rows 0 and 2. The alternative (keep today's
order, OUT alone at column 15: A-grey-lift.png) leaves row 1 ending 128 px short of the edge and an orphan box.

### 3.4 Other pages

- MOD today: three boxes x 32..928 on rows 0-2, LIST and HALF as two-column boxes 928..1056. As the table the user
  asked for: one box x 32..928 (or to 1056), y 176..512, title notched, the table inside; the key groups boxed at the
  right sharing its wall.
- SEQ: LENGTH 32..224, hole column 3, ARPEGGIATOR 288..608; SEQUENCE 1 and 2 as full-width boxes 32..1056.
- MULTI: today two six-column boxes 32..416 and 480..864 on each row and VOICES 928..1056; as tables, one tall box
  each, same walls.
- LIBRARY: the list stays a sunk window; TAGS and ACTIONS become boxes whose walls share the window's edges.
- OPTIONS, EXTRAS: groups pack from the left sharing walls (THEME 32..160, SIZE 160..352, OVERSAMPLING 352..480,
  SMR4 JUMPER 480..608). Outlining makes the empty remainder honest; it does not fill it. That needs the sparse-page
  rule from the layout reviewers.
- Fill rule this angle can give: a row's modules pack against the outer walls; spare columns form one hole per row,
  in the middle, on the same columns as the hole in the row above or below where possible.

### 3.5 Other sizes

- 1.5x (unit 24): every coordinate above is a multiple of 16, 8 or 4, so it scales exactly: walls x = 48 + 96k,
  boxes y 264..384 and so on, title inset 12, erase margin 6. Lines are 2 px, as the present rules are at this size.
  Title is 10 px tall, top at y0 - 4, so the 2 px line passes through its middle two rows. Rule for all sizes: title
  top = y0 - (FH - T) / 2.
- 2x: the 1x drawing doubled; 2 px lines, clearances 14 and 16.
- 0.75x (unit 12, 816 x 504): walls x = 24 + 48k, boxes y 132..192, 228..288, 324..384, 420..480, channel 36, margin
  24. Drawn at that size: 1 px ink 7 lines, 5 px from the 36 px knob frames, title of the roughly 4 x 5 font with its
  top at y0 - 2, inset 6. If instead the size is made by shrinking the 1x picture, every wall is at a multiple of 16,
  hence of 12, so all lines land identically as three quarters of one pixel, about #5e6167: even and still readable
  (B-grey-lift-075.png). Ink 6 would fall to about #383a3f and vanish, which is why the walls are ink 7. The frames
  help most at this size: a 4 x 5 title is hard to read, but a box is still a box.
- No new colour, sprite or font at any size.

## 4. What would break this

1. **1024 px wide.** The frame rule survives any column pitch (walls on the midlines): at pitch 60 with 32 px margins,
   walls at 32 + 60k end at 992, 5-6 px from the knob frames, labels up to 8 letters. The top band does not survive:
   PART (176 with walls) + right group (180) + LCD (624) + two 8 px gaps = 996 against 960 available. Either the LCD
   bezel narrows by 36 px (its lit field is 556 px in a 624 px bezel), or the top band is not boxed. Pitch 60 also
   leaves the 16 px unit. This needs the grid reviewers' answer first.
2. **The 16 px lift.** rowY and lcdCY change for every page. Anything placed with a literal y rather than from rowY,
   lcdCY or `top` (list windows, pop-ups, the save dialog) moves wrongly and must be checked page by page. Without
   the lift the row 3 boxes cut through the bottom screws and the proposal fails.
3. **The channel is uneven.** Row 1's hole is one column, row 2's is two, because OUT is a one-knob module with no
   natural home. If GAIN can join another module, or leave the page, rows 1 and 2 become identical and OUT's 64 px
   box disappears. If a ninth control ever joins row 0 there is no room at all.
4. **One-pixel lopsidedness.** A 1 px line on a grid line has 7 px of plate on one side of a knob frame and 8 on the
   other (14 and 16 at 2x; 10 and 12 at 1.5x unless the 2 px line is drawn straddling the grid line, which makes it
   11 and 11). Someone who measures will find it.
5. **Still dreary.** If the knob grids on MOD and MULTI stay, boxes make them three long cages. The frame is worth
   doing only together with fewer, more varied modules.
6. **Taste at 1x.** Ink 7 is my reading of four mock-ups on one screen. If the user finds it grey and fussy, the
   fallback is ink 6 at 1x, 1.5x and 2x with ink 7 kept for 0.75x only; white should not be the fallback.
7. **A module title longer than 8 letters in a one-column box**, or a module narrower than its notch, has no legal
   form under this rule.
