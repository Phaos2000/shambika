# Round 2, reviewer 08: consistency across pages and themes

Scope: cross-examination of the twelve other round-1 files against the user's constraint M58 (keep sprites, display, fonts, logo, 16 inks and look; change only layout and controls) and the 1024 px limit, then one combined design.

Code read this round (read-only): D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp. The line numbers in the brief have drifted: the size clamp is now line 177 (`halves = juce::jlimit (2, 4, ...)`), `preferredSize()` is lines 254-257, the geometry is built from line 259, the SIZE key is line 869, the PART keys are lines 832-851, row 3 is lines 878-903.

## 0. What I withdraw from my own round-1 file

1. Trimming the display from 624 to 596 px. That redraws the display art. M58 forbids it. The 624 x 80 bezel stays as it is.
2. A 0.75x size "drawn natively". It needs a third set of knob, key and light sprites and a smaller font. M58 forbids both.
3. Band filled with ink 4 and walls in ink 6. Ink 4 on the plate is 1.19:1 and ink 6 is 2.22:1. Neither can carry the structure. Walls go to ink 7 (4.83:1), band to ink 6.
4. A spare column 15 left bare on the synth page (a 56 x 356 px hole). Replaced in section 3.

## 1. The other proposals, strongest flaw first

Each line ends with the two checks: M58, and whether 1x fits 1024.

**r1-01 grid (1088, 64 x 128 cells, boxes inset 4, 8 px across, 24 px down).** Two gutter values, and on the other pages it keeps whole empty cells between modules, so boxes sit 72 px apart beside boxes 8 px apart: the fault the user named, still there. Its top-block box is 112 high where every other box is 104. It widens the display from 624 to 632. Its 1024 version deletes the side margins (boxes from x 4 to 1019: 4 px at the sides, 24 px top and bottom). M58: fails (display redrawn). 1024: only without margins.

**r1-02 outlining (1088, shared walls on x = 32+64k, box 80 high, 0 px across, 48 px down).** The widest gap between two gutter values of any proposal (0 and 48). The title is notched into the top line, so text interrupts the one thing that is supposed to be a clean frame. Holes stay at a different x per row (column 8 in row 1, columns 7-8 in row 2; visible in D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\B-grey-lift.png between OUT at 544 and ENV 1 at 608). It admits the top band cannot fit a 60 px pitch (needs 996 of 960). M58: passes. 1024: fails. It is right on one point I adopt: ink 7 walls, and no tint.

**r1-03 grouping (1088, two blocks with an empty column 8).** Gaps of 16 px inside a block and 80 px between blocks. The outline is white (ink 8, 18:1): the same weight as every legend, and it fuses with the white plate of a focused label. Box edges at knob centre plus or minus 24 touch the 48 px knob sprite. Titles sit outside the box. M58: passes. 1024: its variant leaves the top block, row 3 and the sequencer unchecked.

**r1-04 width (1008 x 608, 56 px pitch).** 8 px between knob sprites and a 32 px pause in the middle of eight-slot boxes, so knobs inside one module no longer stand on one pitch. Four empty slots inside boxes. White outline. It shrinks the display bezel (624 to 592) and its 0.75x needs a third sprite set and a new 4 x 5 font. M58: fails twice (display, small sprites and font). 1024: passes. Its two findings stand and I use both: 672 px of height leaves 56 px for the host's own window, and "fit to screen" must mean the largest drawn size that fits.

**r1-05 hierarchy (1088, tinted plates in ink 4 with ink 6 title bars, rows regrouped by family).** The top block and row 3 are not framed at all, against "each module should be outlined". The tint is 1.19:1, drops the knob body's contrast from 1.37 to 1.15, and puts the logo and knob sprites (drawn for the flat plate) on a different ground. ENV n is split from LFO n, against the stored record, the real instrument and the pixel theme's "ENVELOPE n + LFO n". Row 2 keeps a bare 184 x 96 px hole. Two kinds of title bar mean something only on the synth page. M58: passes on inks; the tint changes the overall look. 1024: fails (plates from x 4 to 1020 meet the corner screws). Its measurement is the best argument for a filled band: 83.65 % of the page rows are one tone.

**r1-06 type (1088, one outlined strip per row with dividers, white title tabs).** Focus shown in the display's lime with a lime underline, and a small size made from new 36 px knob, 24 x 12 key, light and logo sprites. Both are named as rejected in the round-2 brief. White tabs take the white plate, which today means "focused" or "key caption", and give it a third meaning. Row 1 has a blank compartment at columns 14-15. M58: fails twice. 1024: fails. Its test of resampled 0.75x (5 x 7 letters lose strokes or turn 19-75 % grey; ENV reads ENU) settles the 0.75x question below.

**r1-07 vertical (1088 x 672, everything on multiples of 4, 8 px gutter, 24 px between three zones).** The gutter (8 px) is smaller than the air inside a box (10 to 13 px), so the eye groups across the wall before it groups inside it. 16 px lines for 7 px text leave no room for a cursor frame. DATA centre at y 104 against the display centre at y 96. Its 0.75x assumes a 4 x 5 font. M58: fails on the font. 1024: fails. Its finding that header-to-control distance differs for knob, lit key and bare key (11, 15, 31 px) is real; my answer is one control line per row, in section 3.

**r1-09 precedent (1088, nothing moves, shared ink 7 walls, ink 4 band).** Three different separations on one panel: 0 px across, 32 px down, 64 px blank cells on sparse pages. Because nothing moves, the holes stay (row 1 columns 14-15, a 128 x 96 px notch; OUT is two cells for one knob). The ink 4 band is invisible on a poor screen. Its 1024 version puts walls on x 0 and 1023 and the corner screws inside the strip. M58: passes. 1024: only without margins.

**r1-10 red team (1088, filled pads in ink 4, no lines).** No outline, which is the one thing the user asked for in so many words, and pads at 1.19:1 vanish on a screen with crushed blacks. Channels of 16 px across and 38 px down; the centre channel is 16 px in rows 0 and 3 and 80 px in rows 1 and 2. M58: passes. 1024: fails. Its list of traps is the most useful text of round 1 and I answer each in section 4.

**r1-11 mod matrix (1088, one page: routes table plus the hardware's eight pots).** Written before the frame converged, so it keeps a title on a white rule; its table ends at y 536, 30 px above row 3 where knob pages have 47. Grey for a zero amount collides with grey for "not available". M58: passes. 1024: only in its 15-column variant. The page design itself is right and I adopt it.

**r1-12 sparse pages (1024 x 664, 60 px squares, 4 px gutter, ink 6 frames with ink 6 bands).** Nearest to mine, and it shares my round-1 fault: it trims the display to 596 px. It also sets tables everywhere in the display's own inks (10, 11, 12) with display characters. That spreads the lit lime glass over the whole page: the same move as lime focus, on a larger scale, and it ends the display being the one lit object. 30 px lines mean the 14 modulation slots need two tables of 7. It invents a readout (voice levels) to fill OUT. Frames in ink 6 are 2.22:1. M58: fails (display trimmed; lime outside the display). 1024: passes, with no spare pixel.

**r1-13 multi and seq (1024, 15 columns of 64).** Fifteen columns cannot hold the fixed row 3, which has sixteen controls (eight knobs, six page keys, LIBRARY, SAVE: lines 878-903), nor the sixteen sequencer steps on the same columns. It keeps a white rule instead of a frame. Its cursor (white frame plus a row filled ink 5) differs from r1-11's (white outline plus white plate), so two table pages would behave differently. M58: passes. 1024: passes. The table content (voice table, part table with keyboard strip, step rows) is right and I adopt it.

**The round-1 agreement itself, where it is weak.**
- "1024 or less" was treated as met at exactly 1024. A host window adds its own border. The design must be able to give up a few pixels without being redrawn (section 3 shows how).
- "Printed explanations" on sparse pages can turn a panel into a manual. Limit: one line of at most 28 characters per setting, in ink 7.
- "Arrow keys move the cursor" was decided per page. Keys must mean the same on every page (section 2, last item).
- "Gutters from 4 to 32 px": nobody can buy more than 4 px at 1024 with 16 columns. That closes the choice.

## 2. Decisions

**Grid: 16 columns of 60 px, rows of 120 px (cell 60 x 120, the same 1:2 as today's 64 x 128). Panel 1024 x 672.** Reason: 16 columns are forced by row 3 and by the 16 sequencer steps. At 64 px, 16 columns are 1024 with no margin and screws on top of controls. At 56 px, knob sprites stand 8 px apart. 60 px keeps 12 px between sprites, 32 px side margins and all six screws. Height stays 672 because a three-row table then holds exactly 14 lines of 24 px, one per modulation slot.

**Gutter: 4 clear pixels, the same across and down, everywhere, including between the top block, the page and row 3.** Reason: one value is the cure for the fault the user described; 4 is what 1024 allows. The pixel theme already does exactly this (separate frames, one 5 px gutter on a 640 px panel), so both themes follow one rule.

**Outline, not tint; band as the second device.** Every module, the top block and row 3 included, is a closed 1 px frame in ink 7. Reason: it is what the user asked for; 4.83:1 survives poor screens and cannot be mistaken for a white plate. The top 15 px inside the frame are filled ink 6 (white title on it is 8.2:1). Reason: it gives the title weight without white, breaks the single tone r1-05 measured, and is the pixel theme's band-plus-frame in this theme's inks. No tint behind controls: ink 3 already means "held key" and "list window", and the sprites and logo are drawn for the flat plate.

**Title: inside the frame, in the band, top-left, existing 5 x 7 font in ink 8.** Not above the box, not notched into the line, not on a white tab.

**Table line height: 24 px** (7 px letters, 8 above, 9 below). 15 lines are 360 px, so 14 slots fit one table. 30 px splits the modulation table in two; 16 px leaves no room for a cursor.

**0.75x: not offered.** Reason: (a) the stored size is a whole number of halves limited to 2, 3, 4 (line 177), so 0.75x cannot be stored without changing the unit and converting saved states; (b) drawn natively it needs new small sprites and a font, which M58 forbids; (c) resampled it breaks the 5 x 7 letters and the display dots and produces colours outside the 16 inks. With 1x at 1024 wide the reason for 0.75x is gone. "Fit" opens the largest of 1x, 1.5x, 2x that fits the screen.

**One cursor and one key rule on every page.** The selected control or cell is shown by the existing white plate with dark letters (today's focused knob label), one per page. Left and Right move the selection along the row, Up and Down move it to the row above or below (knob rows and table lines alike); plus, minus, wheel, drag and DATA change the value. In an option strip the chosen value is white text in a 1 px white outline and the others are ink 7. This changes what arrows do on knob pages today, so it needs the user's yes.

## 3. The combined design I would accept

All numbers are 1x pixels. E(k) = 32 + 60k is the left edge of column k (k = 0 to 16; E(8) = 512 is the centre line). Column centre: 62 + 60c.

**Rows.** Frame tops y0 = 44 (top block), 164, 284, 404 (page rows 0 to 2), 524 (row 3). Every frame is 116 high (y0 to y0+115). Bottom margin 32. The strip y 0 to 43 holds the logo.

**Frame for a module on columns c0 to c1.** Left wall x = 34 + 60·c0, right wall x = 89 + 60·c1, top y0, bottom y0+115, 1 px ink 7. Band: y0+1 to y0+15 filled ink 6. Title: ink 8, left wall + 6, y0+5 to y0+11. A module two or three rows high is 236 or 356 high.

**One control line per row: y0+58.** Knob sprite y0+34 to y0+81, label y0+90 to y0+96. Key y0+50 to y0+65, its light y0+34 to y0+41, its plate y0+88 to y0+98. These are today's offsets from the row line, so in code only two formulas change: column centre 62 + 60c and row line 222 + 120r (row 3: 582). The white rule drawn by `head()` is replaced by the frame and band.

**Lettering limits.** Knob labels at most 8 characters (47 px, 4 px clear of the wall). Key plates at most 7 characters (45 px; OPTIONS and LIBRARY are 7).

**Top block.** Display bezel unchanged, 624 x 80, at x 200 to 823, y 70 to 149, centred on the centre line 512. It is not framed again; its bezel is its frame. Left frame PART x 34 to 195; right frame DISPLAY x 828 to 989 (both 162 wide, 4 px clear of the display). PART: the six parts keep their sprites (light 8, key 32 x 16, number plate) in two columns starting x 41 and x 121 (column step 80 instead of 96), rows centred y 78, 110, 142, so the first and last key rows line up with the display's top and bottom as they do today. DISPLAY: DATA knob centre (879, 110), VIEW key centre (939, 110). SIZE leaves the top block and stays on the OPTIONS page, where it already has keys (line 1188). Logo sprite unchanged at x 828 to 989, y 12 to 35: it is 162 wide, exactly the width of the frame below it.

**Screws.** All six stay, at (8,8), (504,8), (1000,8), (8,648), (504,648), (1000,648). None touches a frame.

**Row 3.** PART SETUP columns 0-7 (x 34 to 509), PAGE 8-11 (514 to 749), SETUP 12-13 (754 to 869), PROGRAM 14-15 (874 to 989). One control per cell, as today.

**Synth page.** Left half: row 0 OSC 1 (0-3) and OSC 2 (4-7); row 1 MIXER (0-7); row 2 FILTER (0-4), VOICE LFO (5-6), OUT (7). Right half: three identical frames on columns 8-15 (x 514 to 989), one per stored record, as in the pixel theme: envelope knobs on columns 8-11, column 12 empty, LFO knobs on columns 13-15, the band printing "ENV n" at x 520 and "LFO n" at x 820. All rows now start at 34 and end at 989, every vertical wall on the left half is on x 269/274, 329/334, 449/454 or 509/514, and the right half is three equal boxes. Fallback if one frame for two names is disliked: ENV n on 8-11, LFO n on 12-14, column 15 bare in all three rows.

**MOD page.** r1-11's single page inside these frames. SLOTS: columns 0-11, three rows high (x 34 to 749, y 164 to 519), column heads in the band, 14 lines of 24 px from y 181, body filled ink 3 (the existing list-window fill), line rules ink 6. Right, columns 12-15: row 0 the hardware's four pots (SLOT, SOURCE, DEST, AMOUNT), row 1 the other four (MOD., IN 1, IN 2, OP), row 2 a four-line modifier table.

**MULTI and SEQ pages.** r1-13's content in the same frames and 24 px lines. MULTI: VOICES table over PARTS table with the keyboard strip (128 notes at 4 px = 512 px). SEQ: one frame x 34 to 989, label column x 36 to 219, sixteen steps of 48 px from x 220 to 987.

**OPTIONS, EXTRAS, LIBRARY.** Full-width framed key lists on 24 px lines (r1-12's fill rule), set in panel white and ink 7 on the ink 3 list fill, never in the display's inks. One printed line of at most 28 characters per setting. No invented readouts.

**Sizes.** 1x 1024 x 672, 1.5x 1536 x 1008, 2x 2048 x 1344. No 0.75x.

**If the host's window border must also fit in 1024:** take 8 px from each side margin (E(k) = 24 + 60k, panel 1008 wide, corner screws 4 px from the corners). Nothing else changes.

## 4. What still worries me

1. **Double walls 4 px apart.** r1-10 warned they can read as a pinstripe. If a drawn test shows that, the fallback is one shared wall on E(k) and no gutter; the grid does not change.
2. **Top block.** The side frames hold their controls centred, not on the page's column centres, because 624 px is not a whole number of cells. There are 26 px of bare plate above the display and 10 below.
3. **The empty cell 12 inside the ENV + LFO frame**, and two titles in one band. It is on the grid, but it is still a pause inside a module.
4. **Height.** 672 leaves 56 px for the host on a 728 px screen. Some hosts take more. Lowering the rows costs the 14-line table.
5. **SIZE removed from the top block.** A user at 2x on this screen must reach OPTIONS to come back; "fit" has to be applied when the window opens.
6. **Captions longer than 7 characters.** The code allows plates up to 62 px. Every caption must be listed and checked before drawing.
7. **Traps from r1-10 that any version must respect:** frames must be paint only (an untitled control fails the snapshot test; section names choose VIEW curves and screen-reader titles, so "ENV n" and "LFO n" stay separate sections under one painted frame); the modulation list window and library list are tied to row positions and must move with the rows; there is no picture-comparing test, so the list of controls should be dumped before and after; the whole panel repaints on every change, so the frames and bands belong in a fixed background layer before any table page is built.
8. **About 14 frames on the synth page in ink 7.** My round-1 sketch (D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\r08-mock-synth-A7.png) read calm at 1088; it has not been drawn at 60 px columns with the ink 6 band.
9. **Grey has two meanings** (not available; not chosen in an option strip). Zero-amount rows should not also be greyed.
10. **The pixel theme** should get the same module list and page content, or the two themes drift apart again.
