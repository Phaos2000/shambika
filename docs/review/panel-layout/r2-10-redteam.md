# Round 2, reviewer 10: red team

Nothing here was rendered or built. Every number is arithmetic on the current geometry in D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp (read only) and on the round-1 files in D:\000 software projects\eureka-vst\docs\review\panel-layout\. Sketches looked at: B-grey-lift.png, B-grey-lift-075.png, mock-28-ink4.png, r08-mock-synth-A.png in D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-sketches\. The other sketches were not viewed.

Inks by number: 2 plate, 3 sunk window fill, 4 unlit LED body, 5 knob body, 6 dark grey, 7 mid grey, 8 white.

## 1. Where each proposal breaks

"M58" means the user's rule: keep sprites, display, fonts, logo, 16 inks and look. "1024" means the width limit.

| File | Strongest flaw | M58 | 1024 |
|---|---|---|---|
| r1-01-grid | Pitch 64 kept, so the 1024 version deletes the side margins: outer walls at x 4 and 1019, 4 px at the sides against 24 px top and bottom, corner screws displaced. Two ink-6 lines 8 px apart between neighbours read as one blurred line, and ink 6 is only 2.2:1 on the plate. | Fails: widens the display surround from 624 to 632. | Only without margins. |
| r1-02-outlining | Stays 1088 wide. Holes are unequal: one empty column in row 1, two in row 2, so the left halves end at x 544 and 480 (seen in B-grey-lift.png). The bottom-centre screw sits under a wall. | Passes. | Fails. |
| r1-03-grouping | White boxes at 18:1 around every module: the frame outshouts the knobs it frames, and a 48 px sprite touches a wall drawn on today's rule ends (centre plus or minus 24). | Passes. | Unchecked: top block and bottom row never fitted. |
| r1-04-width | Knob centres follow 48 + 56 x slot + 24 x boundaries, so columns only line up between rows whose modules break in the same places; they do not. Sprites 8 px apart. | Fails three times: display surround cut to 592, SIZE key removed, small size needs a third sprite set and a 4 x 5 font. | Fits (1008). |
| r1-05-hierarchy | The tint is ink 4 at 1.19:1 and a knob body on it drops to 1.15:1; top block and bottom row stay ruled, so the panel has two frame systems (seen in mock-28-ink4.png); OUT alone at column 15 beside a bare 184 x 96 gap; envelope and oscillator n are split across rows. | Marginal: greys the rule under the logo. | Fails: plates run x 4 to 1020 into the corner screws. |
| r1-06-type | Focus in lime, a native small layout with a 36 px knob and 24 x 12 key, key captions stripped of their white plates, MIXER knobs reordered. | Fails on the first two outright (both on the reject list). | Fails (1088). |
| r1-07-vertical | Gutter 8 px is smaller than the 10 to 13 px of air inside a box, so grouping rests on two grey lines 8 px apart; row centres 232, 344, 456, 584 are off every unit. | Marginal: moves the logo 16 px and removes its rule. | Fails (1088). |
| r1-08-pages | Right grid, wrong details: 4 px gutter between two ink-6 walls (pinstripe at 2.2:1, faint in r08-mock-synth-A.png); a bare spare column 56 x 356 at the right edge under VIEW; rule R9 rewrites the pixel theme nobody complained about. | Fails: display surround cut to 596, logo moved into the top margin. | Fits. |
| r1-09-precedent | The best frame, but at 1024 it subtracts 32 from every x: walls on the window edge, no side margin, screws inside the strips, top-right screw touching the logo. The ink-4 band is 1.19:1. Its precedent table is from memory. | Passes. | Only without margins. |
| r1-11-mod-matrix | Rows with amount 0 printed in ink 7, the ink that already means "cannot be used"; arrow keys mean something different on one page; a third kind of selection mark. Coordinates are for 1088. | Passes (reuses the library window). | Needs re-fitting. |
| r1-12-sparse-pages | Tables drawn as display glass (inks 10 to 12) across whole pages: the lime display stops being one object and becomes the page. Four new keys, an invented voice-level readout, 30 px rows (11 lines where 14 are needed), a SIZE list offering 0.75X that cannot be drawn. | Fails (new look, moved logo, trimmed display). | Fits. |
| r1-13-multi-seq | 15 columns at pitch 64 cannot hold the two rows that have 16 controls (OSC 1 + OSC 2 + MIXER; the bottom row 8 + 4 + 2 + 2). MULTI and SEQ lose every knob, the art the user likes. White plate means "chosen value" here and "cursor" in r1-11. One click re-routes a sounding voice. | Marginal. | Fails for the synth page. |
| r1-10-redteam (mine) | Withdrawn: pads in ink 4 at 1.19:1, three stray empty cells (column 7 twice, column 15 once), 1088 wide. | Passes. | Fails. |

## What is wrong with the convergence itself

1. Width has only one honest answer and three reviewers dodged it. Pitch 64 x 16 columns is 1024 with nothing left for margins or screws. Pitch 56 needs irregular columns. 15 columns loses a control. Only pitch 60 (960 + two 32 px margins) is a regular grid with margins, and every pitch-60 proposal then cut the display surround to make it sit on the lattice, which M58 forbids.
2. The display cannot sit on a 60 px lattice: 624 px is 10.4 cells. Keep it whole and the top block is off the grid; trim it and the art is changed.
3. "Dreary" may get worse. The proposals remove 2,752 px of white rule and add roughly 10,000 to 15,000 px of grey line. Nobody has shown the user a rendered before and after.
4. Ink 7 is already the "switched off, locked" ink (commit c84919a). The convergence also uses it for walls, explanations, unchosen options and zero amounts: five meanings.
5. Shared walls give a spreadsheet; double walls 4 or 8 px apart give pinstripes. At pitch 60 there are only 10 px between knob ink and the cell edge, so any gutter is paid for out of that.
6. Tables arrived with three cursor marks (white plate, 1 px white frame, inverted glass cell) and three row heights (16, 24, 30).
7. Arrow keys today step the focused value (HardwarePanelView.cpp lines 1597 to 1608). Making them move a cursor on table pages only gives one key two meanings.
8. 0.75x cannot exist: the size is an integer number of halves clamped 2 to 4 (lines 134 and 258). Drawn natively it needs redrawn sprites (rejected). Resampled, the frames survive but the lettering does not (B-grey-lift-075.png and the r1-06 test: FILTER, CUTOFF, ATTACK unreadable with nearest-pixel, off-palette greys when smoothed).
9. The tests in D:\000 software projects\eureka-vst\plugin\tests\editor_snapshot.cpp check no geometry, so a wall through a sprite passes.

## 2. Decisions

- Grid: panel 1024 x 688 at 1x. Cell 60 wide. Cell lines x = 32 + 60k (k 0 to 16: 32 ... 992). Knob centres x = 62 + 60c. Row centres stay where they are today: 96 (display), 224, 352, 480, 608. Reason: only regular grid with margins inside 1024; keeping every y means the display, knobs, titles and labels do not move vertically. Height grows 16 px so the bottom row gets the same 32 px margin as the sides; 688 is inside the 728 budget.
- Gutter: 0 px between neighbours in a row (one shared 1 px wall on the cell line); 32 px of bare plate between rows; one whole empty cell (60 px) where two blocks of modules part. Reason: at pitch 60 a shared wall is the only frame that leaves room (9 and 10 px beside knob ink, 4 px beside an 8-character plate of 51 px), and it halves the line count.
- Frame: outline only, 1 px ink 7. No tint, no filled band (ink 4 is invisible on many screens and dims the knobs). Lines inside a frame (the line under the title, table row lines) are ink 6, so the outside edge is stronger than the divisions inside it.
- Title: white, inside a 16 px head band at the top of the frame: frame top at centre - 48, title rows centre - 43 to - 37 starting 8 px right of the left wall, band line at centre - 32 (today's rule position, recoloured ink 6 and run wall to wall), frame bottom at centre + 48. Reason: a notched title leaves no place for table column heads; the band does, and it keeps today's "title over a rule" look.
- Table rows: 24 px. The page area is y 176 to 528: top wall 176, head band 177 to 191, line 192, then exactly 14 rows (192 + 24k), the last line being the bottom wall at 528. 14 is the number of modulation slots. 30 px gives 11 rows; 16 px puts 7 px letters on 9 px of air with no room for a plate.
- Table look: the existing library window (fill ink 3), panel font in white. One cursor: the white plate that already marks the label DATA edits. No lime, no glass colours, no second mark.
- One colour rule: white is what can be changed now; ink 7 is everything else (walls, explanations, switched-off items). So zero amounts stay white, and "all options printed with the unchosen ones grey" is not used.
- Keys: Left and Right move the focus to the previous or next control or cell in reading order on every page; Up and Down change the value on every page.
- 0.75x: not offered. Sizes stay 1x, 1.5x, 2x; fit-to-screen picks the largest that fits. Reason: 1x now fits 1024 x 728, which was the only job 0.75x had.

## 3. The one design I would accept

Frames (x by cell line, y by row centre R; every frame is R - 48 to R + 48, 96 high):

- Top, R 96: PART frame x 32 to 192; display surround unchanged at 624 wide, x 200 to 823; right frame (SIZE, DATA, VIEW) x 832 to 992; logo unchanged, right edge at x 991, y 20 to 43.
- Synth row 0, R 224: OSC 1 32|272, OSC 2 272|512, empty cell, ENV 1 572|812, LFO 1 812|992.
- Synth row 1, R 352: MIXER 32|512, empty cell, ENV 2 572|812, LFO 2 812|992.
- Synth row 2, R 480: FILTER 32|332, VOICE LFO 332|452, OUT 452|512, empty cell, ENV 3 572|812, LFO 3 812|992.
- Bottom row, R 608: today's four sections, walls 32|512|752|872|992.
- Screws unchanged in size at x 8, 504, 1000 and y 8, 664. None touches a frame.

All 45 synth knobs fill 45 cells; the three spare cells form one lane (x 513 to 571, y 176 to 528) between the sound path (oscillators, mixer, filter, output, top to bottom) and the modulators (three identical envelope and three identical LFO frames stacked). Left, right and lane edges are the same on all three rows.

Other pages: one window over the whole page area, x 32 to 992, y 176 to 528, columns on cell lines, 14 rows of 24 px.
- MOD: one page as in the firmware; 14 slot rows; the four modifiers in a second window on the right block (x 572 to 992) if the slot table is held to the left block, otherwise below a 10-row slot table. This split is not settled.
- MULTI and SEQ: tables for the discrete values, but keep a knob frame for the values that are continuous today; a keyboard strip on MULTI at 4 px per note needs 512 px, 9 cells.
- LIBRARY, OPTIONS, EXTRAS: name, value, then an explanation column in ink 7 filling the remaining cells. Unused rows stay empty inside the full-height window so the frame does not jump between pages.
- Save: an in-panel window in the library style, name typed on the computer keyboard, WRITE and CANCEL as existing key sprites. No new keys.
- Pixel theme: untouched.

## What still worries me

1. Nobody has drawn pitch 60. Before any code: render the synth page, the MOD table and OPTIONS at 1x and 1.5x and show the user next to today's panel.
2. Grey for white: about 10,600 px of ink 7 and 4,000 px of ink 6 arrive, 2,752 px of white leave. This could read as duller.
3. The display is the one thing off the lattice (12 and 11 px outside cell lines 212 and 812). I did not verify that the PART keys fit a 160 px frame (176 today), and the logo is 162 px wide over a 160 px frame.
4. The lane is at x 513 to 571, not on the panel's centre line 512.
5. Stacking moves MIXER, ENV 1, LFO 1, ENV 3, LFO 3 and OUT; ENV 2 beside MIXER implies a link that does not exist.
6. The key-plate limit must drop from 62 to 58 px (line 553). I found no caption of nine or more characters in HardwarePanelView.cpp or PageModel.cpp, but did not check captions built elsewhere. The focused-label plate has never been drawn next to a wall.
7. Changing Left and Right changes behaviour on the knob pages that work today.
8. Tables multiply dot-by-dot text, and the whole panel repaints on every change.
9. The tests cannot see any of this. A geometry test (no overlapping hit areas, every sprite at least 4 px inside its frame) should exist before the layout changes.
10. Another session is editing HardwarePanelView.cpp; every x coordinate changes, so the merge will be large.
