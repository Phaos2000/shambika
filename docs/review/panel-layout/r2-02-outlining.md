# Round 2, reviewer 02 (module outlining): cross-examination

All numbers are pixels at the 1x size unless stated. "Ink n" is the nth colour of the existing 16-colour palette (ink 7 = mid grey #7a7e85, ink 8 = legend white #f6f6f2, ink 2 = the plate). "M58" is the user's binding constraint in D:\000 software projects\eureka-vst\docs\review\panel-layout\BRIEF.md: keep the sprites, the display, the fonts, the logo, the palette and the look; change only layout and controls.

## 0. Two facts in the source that change the question

Read today in D:\000 software projects\eureka-vst\plugin\source\ (read-only, nothing touched):

1. **The 0.75x size already exists.** HardwarePanelView.h line 56 now holds the sizes in quarters, `{ 3, 4, 6, 8 }` (0.75x, 1x, 1.5x, 2x). HardwarePanelView.cpp line 293 draws 0.75x with the 1.5x artwork (8 x 10 font, 1.5x sprites, 2 px rules) and lines 61-89 (`halveInto`) then average every 2 x 2 block into one pixel. So the round-2 brief's "integer-halves limit at lines 134/258" is out of date, and no proposal needs new small sprites or a new small font any more.
2. **The plug-in decides what fits with an allowance of 16 px wide and 80 px high for the host's window frame** (PluginEditor.h line 42, PluginEditor.cpp lines 72-81: panel width + 16 and panel height + 80 must both be within the screen's usable area). On the user's 1024 x 728 usable screen the largest panel that passes is therefore **1008 x 648**. Today's 1088 x 672 fails on both counts, so the user currently gets 0.75x (816 x 504) automatically. A panel exactly 1024 wide also fails this test, by 16 px. A panel 672 high fails by 24 px even if its width is cured. Any round-1 proposal that says "1024 fits" or keeps 672 high has not passed the test the code actually applies.

## 1. Breaking the proposals

### What round 1 agreed on, attacked

- **"Gutters of 4 to 32 px between outlined boxes."** Every gutter narrower than about 12 px puts two grey lines side by side, which the eye reads as one fat striped line, not as two boxes: 4 px (reviewers 08, 12) is a pinstripe; 8 px (01, 05, 07) is a railway track repeated up to six times per row. Gutters of 16 px (03, 04) are honest gaps but cost 16 px per module break, and a row with five modules then needs 80 px the panel does not have. The only gutter that costs nothing and makes no double line is **no gutter: one line shared by both neighbours**.
- **"Title inside or in a band."** A filled band in ink 4 has 1.19:1 contrast against the plate, which is invisible on an ordinary monitor; a band in ink 6 is close to the knob-body grey (ink 5) and makes the title bar look like a control. Only "inside, as plain text" survives.
- **"1024 or less."** See fact 2: nobody tested against the 16 px allowance, and only reviewer 04's 1008 passes it as the code stands.
- **"Move ENV/LFO 1 and 3 one cell."** Correct, but most versions leave single empty cells scattered (cell 7 on two rows, cell 15 on one). Three stray holes in three places is the "incoherent spacing" complaint in a smaller form.
- **My own round-1 file** (D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-02-outlining.md) fails too: it was drawn at 1088, which does not fit; its 48 px channels between rows keep the rows floating exactly as today; and a title notched into the top line cannot work once that line is shared with the module above. I withdraw the notch and the channels and keep the line itself (1 px, ink 7, shared, square).

### Each competing grid and frame

| File | Strongest flaw (numbers) | M58 | Fits 1024 x 728 as the code tests it |
|---|---|---|---|
| r1-01-grid | Boxes inset 4 px make two ink 6 lines 8 px apart at every break; ink 6 is only 2.2:1 on the plate, so the frame nearly vanishes while the double line still shows. An 8-letter key plate (51 px) sits 2 and 1 px from the outlines. | Widens the display 624 to 632: rejected. | No: stays 1088 x 672. The 1024 variant (boxes x 4..1019) still 672 high. |
| r1-03-grouping | Outlines in white (ink 8): the 48 px knob sprite touches the line and a label sits 3 px from it, and white key plates fuse with white walls. Leaves column 8 as a bare strip 64 x 360. Puts FILTER beside ENV 3 although the filter's own knobs read ENV 2 and LFO 2. | Passes. | No: 1088; the 1024 variant never checked the top block or the bottom row. |
| r1-04-width | Knob pitch 56 inside boxes with 16 px gaps means there is no column lattice: the 5-knob FILTER box and the VOICE LFO box put knobs 24 px off the columns above and below. 16 SEQ steps and 8 + 8 on the bottom row no longer share positions. | Narrows the display bezel 16 to 8 (624 to 592 overall): rejected. The third sprite set and 4 x 5 font for 0.75x: rejected, and no longer needed. | Yes: 1008 x 608 is the only round-1 size that passes. |
| r1-05-hierarchy | Plate tint in ink 4 is 1.19:1 (invisible) and drops the knob body's contrast from 1.37 to 1.15, so the knobs sink into it. Splitting ENV n from LFO n leaves a 184 x 96 hole. Top block and bottom row unframed, so it is not one system. | Passes on colour, but filled ink 6 title bars change the look. | No: 1088. |
| r1-06-type | Titles as white tabs with 1 px extra letter-spacing is a new type treatment; stripping the plates from key captions removes part of the existing art. | Focus shown in lime: rejected. New 36 px knob, key, LED and logo sprites: rejected. | No: 1088. |
| r1-07-vertical | 8 px gutters across and down give double ink 7 lines everywhere (the author admits they may read as one). Row centres on half units (232, 344, 456, 584) with 104 px boxes do not divide into table lines. | Passes. | No: 1088 x 672. |
| r1-08-pages | 60 px cells: ten cells are 600, less than the 624 display, and the 162 px logo does not fit a 152 px box; a 9-letter plate (57 px) touches both walls; 4 px gutters are pinstripes; column 15 left bare (56 x 356); top margin 44 against 32 at the bottom. | Trims the display 624 to 596: rejected. Band fill ink 4: invisible. | Width 1024 fails by 16; height 672 fails by 24. |
| r1-09-precedent | Closest to right (shared ink 7 walls on cell lines), but nothing moves, so a bare notch 128 x 96 stays at cells 14-15 of row 1; 15 px bands filled ink 4 are invisible; 32 px row gutters keep three floating rows. | Passes. | No: 1088; its 1024 variant puts the outer walls on the window edge and the corner screws collide with them at 672 high. |
| r1-10-redteam | No lines at all: pads filled ink 4 (1.19:1) with ink 6 title bands. The module edge it relies on cannot be seen on a normal monitor, and it ignores the user's own suggestion ("each module should be outlined"). Its risk list is the best thing in round 1 and is adopted in section 3. | Passes on palette; the filled pads are a new surface. | No: 1088. |
| r1-11-mod-matrix | Right table, wrong coordinates: x 40..792, y 200..536 assume 1088 x 672 and a sunk window (ink 3 fill, 1.08:1) around a table that does not scroll. | Passes. | Not as drawn. |
| r1-12-sparse-pages | Lime "glass" behind every list and table turns the whole page area into display: that is a change of look, and it removes the one thing that makes the real display special. 30 px lines do not divide the knob rows; 4 px gutters. | Lime glass: rejected. Display trimmed to 596: rejected. | Width 1024 fails by 16; 664 high fails by 16. |
| r1-13-multi-seq | 15 columns at pitch 64 cannot hold 16 knobs in the top row, 8 + 8 on the bottom row or 16 SEQ steps. White rules with 16 px breaks is today's frame, the one the user called incoherent. Nothing drawn. | Passes. | Width 1024 fails by 16. |

## 2. Decisions

**Grid: pitch 64 across, lines of 24 down. Panel 1024 x 640.**
The display is frozen at 624 by M58. 624 plus 8 px of air each side is 640, exactly ten cells of 64. No other pitch does this: ten cells of 60 are 600 and of 62 are 620 (both smaller than the display); 63 is odd and gives half-pixel positions at 1.5x (94.5), which also ruins 0.75x. With the 32 px side margins deleted, 16 cells are 1024, and the walls beside the display fall on cell lines 3 and 13 (x 192 and 832). Down the panel everything is a multiple of 24: top band 96 (4 lines), page area 360 (15 lines), bottom band 120 (5 lines), plus 32 px margins top and bottom: 32 + 96 + 360 + 120 + 32 = 640. A knob cell is 64 x 120; one knob row is five table lines; the page area holds a head line plus the 14 modulation slots exactly. 640 high passes the code's height test (640 + 80 = 720, within 728). The proportion is 8:5.

**Gutter: none.** Neighbouring modules share one wall. Never two lines side by side anywhere on the panel.

**Outline, not band, not tint.** 1 px, ink 7 (4.8:1 on the plate, against 18:1 for the white legends, so the frame is clearly visible and clearly quieter than the lettering), square corners, no fill. At the other sizes the wall is today's rule thickness for that size (2 px in the 1.5x drawing). Ink 6 walls (2.2:1) are too faint; white walls fuse with the white label plates; tints and bands in ink 3 or 4 are below 1.2:1. No new colour is needed.

**Zone lines.** The two horizontal lines that divide the fixed top band, the changing page area and the fixed bottom band (y 128 and y 488) are drawn in ink 8, today's rule colour, full width. Everything else is ink 7. That is the whole hierarchy: two white lines say "this middle part is the page", grey lines say "these are its modules". The nearest white plate is 8 px above the upper line (the key and part plates of the top band end at y 120) and 20 px above the lower one, so nothing touches.

**Title: inside, top left, plain text.** 5 x 7 font, ink 8, at wall + 8 across and wall + 8 down, on the first 24 px line of the module. In a table the same line carries the column heads. No band, no notch, no tab, no extra letter-spacing.

**Table lines: 24 px**, on every page. 30 px (reviewer 12) does not divide 120 or 360.

**0.75x: keep what the source now does, as a fallback only.** It needs no new art. In this design every wall starts on an even pixel in the 1.5x drawing (x = 96k; y = 48, 192, 372, 552, 732; closing walls at 1534 and 910) and is 2 px thick, so each wall averages down to exactly one clean 1 px line of pure ink 7. Lettering averages to roughly 4 x 5 with in-between greys that are not palette colours; that is acceptable for a fallback and must never be the size the user's own screen is given. 0.75x of this panel is 768 x 480.

## 3. The one design I would accept

**Plate.** 1024 x 640, ink 2. Corner screws (existing sprite) at x 8 and 1000, y 8 and 616; middle screws at x 504, same two heights. Logo (existing 162 x 24) in the top margin at x 670..831, y 4..27: standing 4 px above the top wall as it stands above its rule today, right edge on the wall between the display and the right-hand box. (It cannot stay over the right-hand box: that box is 192 wide and the corner screw would be 6 px from the last letter.)

**Walls.** Horizontal: y 32, 128 (white), 248, 368, 488 (white), 607. Vertical: x 0 and 1023 always; others only on multiples of 64, as listed per band. Painted only; no wall is a control or a screen-reader item.

**Top band, y 32..128.** Walls at x 192 and 832.
- PART, x 0..192: title on the first line; the six part items (LED, key, number plate, unchanged) in two columns 96 apart at a 24 px pitch, centres y 64, 88, 112 (items end at y 120, 8 px above the wall).
- Display, x 192..832: the existing 624 x 80 display at x 200..823, y 40..119. No title.
- Right box, x 832..1023: SIZE key (centre x 864), DATA knob (928), VIEW key (992), all centred on y 80, DATA's label at y 112 as today. No title.

**Knob cell, 64 x 120.** Title on line 1. Knob or key centred across the cell, centre 60 below the top wall (disc 40..80), label at 92..99, key plate at 90..100, 20 px clear to the bottom wall. Knob centres therefore fall at y 188, 308, 428 in the page area and 548 in the bottom band. The existing knob hit area (48 wide, 24 above to 41 below the centre) stays inside the cell.

**Bottom band, y 488..608.** Walls at x 512, 768, 896. PART SETUP x 0..512 (eight knobs, cells 0-7); PAGE x 512..768 (SYNTH, MOD, SEQ, MULTI); SETUP x 768..896 (OPTIONS, EXTRAS); PROGRAM x 896..1023 (LIBRARY, SAVE). Same titles and order as today.

**SYNTH page.** Every pixel of the page area lies inside a named box.
- Row 0 (y 128..248): OSC 1 cells 0-3 | OSC 2 cells 4-7 | MIXER cells 8-15. Walls x 256, 512. Unchanged from today.
- Row 1 (y 248..368): FILTER cells 0-4 | VOICE LFO cells 5-6 | OUT cell 7 (GAIN) | ENV 1 cells 8-11 | LFO 1 cells 12-15. Walls x 320, 448, 512, 768.
- Row 2 (y 368..488): ENV 2 cells 0-3 | LFO 2 cells 4-7 | ENV 3 cells 8-11 | LFO 3 cells 12-15. Walls x 256, 512, 768.

Each LFO box is four cells wide with its three knobs (SHAPE, RATE, TRIG) on the first three; the fourth slot is empty, identically in all three. What moves from today: ENV 1, LFO 1, ENV 3 and LFO 3 one cell right, LFO 2's box grows one cell, OUT goes to the end of the filter row. What this buys: the centre wall x 512 runs unbroken from y 128 to 608; rows 0 and 2 divide on the same quarter lines (256, 512, 768); ENV 2 and LFO 2 stay directly under the FILTER whose knobs are named after them; envelope and LFO numbers stay in reading order; no bare plate.

**MOD page** (the firmware's single page, after r1-11).
- Routes table, x 0..768, all 15 lines: line 1 is the head (NO in cell 0, SOURCE cells 1-3, DESTINATION cells 4-6, AMOUNT cells 7-11; text 8 px in from each cell line), lines 2-15 the 14 slots. Amount bar x 456..709 (2 px per step, 254 px, 8 px high, track ink 5, filled part ink 8 from a 1 px centre mark), number right-aligned to x 760. No sunk window: the table does not scroll.
- Right, x 768..1023, three stacked boxes of five lines: SLOT (knobs SOURCE, DEST, AMOUNT for the selected line), MODIFIER (knobs IN 1, OP, IN 2), and the modifier table (head + 4 lines).

**Cursor and editing, same on every table.** The active cell sits on the white plate already used for a focused knob label (dark text on ink 8); the selected line's number is ink 8, the others ink 7. No line fill. Click selects; drag up/down, wheel, the DATA knob and + / - change the value; Left/Right move across cells, Up/Down across lines; Enter opens the existing sunk pick list for name values. On knob pages the arrow keys keep today's meaning.

**SEQ.** Sixteen steps on the sixteen columns, one step per 64 px cell; each sequence is a full-width box with its name and length on its title line; contents as inventoried in r1-13, re-cut to this lattice.

**MULTI.** Two full-width tables of head + six part lines (7 lines each, 14 in all) and, on line 15, the keyboard strip: 128 notes at 8 px is exactly 1024, eight notes per column. Contents as inventoried in r1-13.

**LIBRARY, OPTIONS, EXTRAS, save.** Fill rule: the page area is always tiled edge to edge by boxes whose heights are whole lines; controls first, then live readouts, then printed explanation (after r1-12); no empty box and no bare plate. Tables are drawn on the plate, not on lime glass. Only lists that scroll (the preset list, pick lists) keep today's sunk ink 3 window. EXTRAS: head + 11 key lines with WHEN ON / WHEN OFF print, and a 3-line note box. Save is a page in the page area, not a floating dialog.

## 4. What still worries me

1. **1024 against the 16 px allowance (the main risk).** As the code stands, this panel is refused at 1x on the user's screen and shown at 0.75x. The width allowance in PluginEditor.h line 42 would have to drop to 0 for it to pass. On Windows 10 a normal window's side border is 1 px visible plus 7 px invisible, so a window whose inside is 1024 wide can fill a 1024-wide screen with only the 1 px borders off-screen, but a host that adds its own side chrome breaks that. This must be tried in the user's host before anything is drawn. If it fails, the only fallback that keeps the display is pitch 62 (992 x 640), with the display's walls 2 px off the lattice (x 184 and 808 against cell lines 186 and 806) and odd wall positions at 1.5x that blur at 0.75x. I would rather cure the allowance.
2. **No gaps between the three bands.** I rely on two white lines to separate fixed from changing. If that proves too weak in a drawing, the fix is 16 px gaps above and below the page area, which costs 32 px of height (672, which fails the height test) or one table line.
3. **Three empty LFO slots** (64 x 120 each). Honest and regular, but still empty. I do not know a truthful fourth LFO control.
4. **Logo away from the right-hand box**, and that box untitled. A drawing may show the logo wants to be left-aligned over the display (x 192) instead.
5. **White plates 8 px above the white line at y 128** (part numbers, SIZE and VIEW captions), and the six part items packed at 24 px pitch instead of today's 32; both tight and need to be seen drawn.
6. **Code risks from r1-10 that any version must answer:** pop-up and list positions are tied to today's rows and must be re-derived from the page area; section names drive the display text, the screen-reader titles and the VIEW curve; the tests in D:\000 software projects\eureka-vst\plugin\tests\editor_snapshot.cpp check sizes and stored size, never pictures, so a wrong layout passes them; the panel size constants and stored sizes change.
7. **0.75x lettering** has only been reasoned about, not looked at on this lattice.
