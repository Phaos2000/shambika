# Round 2, reviewer 05 (visual hierarchy / "dreary"): cross-examination

Scope: hardware theme only. Read-only on `D:\000 software projects\eureka-vst\plugin\`; nothing built, nothing committed.
All pixel numbers are at 1x. "Plate" means the filled, outlined rectangle behind one module.

New facts measured this round (read-only):

- The sprites are cut out, not painted on panel black. `D:\000 software projects\eureka-vst\plugin\resources\hardware\knob_1x.png` has 960 of 2304 pixels transparent per frame and its visible part is x 4..43, y 4..45; no sprite contains the panel ink #0a0b0d. So a tinted plate behind the controls needs no sprite redrawn.
- `ledoff_1x.png` is 28 px black ring, 23 px ink 4 (#1c1f23), 1 px ink 6. On an ink 4 plate the unlit LED's face equals the plate; only the black ring is left.
- The logo is 162 x 24 (`logo_1x.png`). The display is 624 x 80 (39 x 5 units). PART needs 2 key columns of 72 px.
- The screws are placed from the panel size (8 px in from each edge, and centre); they follow a new width without any change.
- `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp` is being edited while we review: `synthPage` moved from line 924 to 982 between two of my reads. The size clamp BRIEF-R2 cites at 134/258 was at 177 (`jlimit (2, 4, ...)`) and 256 when I looked. Treat every line number in this review as approximate.

## 1. Breaking the proposals

Verdicts: M58 = keeps sprites, display, fonts, logo, palette, look. 1024 = fits a 1024 px wide screen at 1x.

| File | M58 | 1024 | Strongest flaw |
|---|---|---|---|
| r1-01-grid | fails (display bezel widened 624 to 632; 0.75x needs a 36 px knob) | only its variant | Outline in ink 6 (2.22:1) is the only cue and the 8 px gutter is a third of the 24 px gap between knobs: on a dim screen grouping is gone. Holes at cells 7 and 15. Removes both middle screws for no reason (they fit in the top and bottom strips). |
| r1-02-outlining | passes at 1x; its shrunk 0.75x makes walls about #5e6167 (off palette) | fails (its own sum: 996 needed, 960 available at pitch 60) | Shared walls: one line belongs to two modules, so no module is an object and none can be tinted or spaced. Title cut into the line has the same weight as a knob label. 48 px channels between bands keep today's 47 px float. Holes of 1 column on row 1 and 2 columns on row 2. The author concedes outlines fix "incoherent", not "dreary". |
| r1-03-grouping | passes | fails (1088) | Outline in legend white: over 10,000 px of 18:1 wire, louder than every title. Walls at centre -24/+23: the disc is 4 px from the wall and the focused label plate (+/-22) is 1 px from it. Its two-block arrangement is right (I adopt it). |
| r1-04-width | fails four times (display 624 to 592, bezel 16 to 8, third sprite set, new 4x5 font) | fits (1008 x 608) | The only grid where spacing alone groups (discs 16 apart inside, 40 across), bought by shrinking the display. White outlines. An 8-letter focused plate is 51 px in a 56 px pitch. FILTER's fifth knob and VOICE LFO sit 24 px off the cell positions; four empty slots. |
| r1-06-type | fails (focus in display lime; new 36 px knob and 24 x 12 key; key captions lose their plates) | fails (1088) | About 7,600 px of white tab on titles: titles then outrank the controls they name. Strips with shared dividers have the same flaw as r1-02. |
| r1-07-vertical | passes | fails (1088) | 8 px down equals 8 px across, so rows do not read as rows; the 24 px zone gap is the only vertical hierarchy. Title has no bar and no weight. |
| r1-08-pages | fails (display trimmed 624 to 596; wants the pixel theme changed too) | fits | 4 px gutter with an ink 6 wall on each side: two lines 4 px apart read as one double line, not as two modules. Sprite 3 px from the wall. Pitch 60 leaves the 16 px unit. |
| r1-09-precedent | passes | only with outer walls on the window edge, under the screws | Keeps today's placement, so the 128 x 96 notch on row 1 and the two-cell OUT box with one knob stay. The only new tone is an ink 4 band (1.19:1). Precedent rules quoted from memory. |
| r1-10-redteam | passes | fails (1088) | No line at all: on a crushed-black screen only the 11 px bands survive. Pad edge at +/-24 touches the sprite. Pads end at y 656 and touch the bottom-centre screw (648..663). Centre channel is 16 px on rows 0 and 3 and 80 px on rows 1 and 2. |
| r1-11-mod-matrix | passes | fits only at 15 columns | 14 rows of 24 px is 336 px; once rows are packed into plates the page zone is 320 px, so 24 px rows cannot show 14 routes without scrolling. Keeps white rules next to framed modules. Row cursor is a white outline about 750 px long. |
| r1-12-sparse-pages | fails (lime "glass" tables outside the display, logo moved, display trimmed to 596, PART rebuilt, invented level window and four new keys) | fits (1024 x 664) | 30 px rows and a 60 px lattice share no unit with the 16 px sprites; at any smaller size 30 becomes 22.5. 4 px gutter as r1-08. Its fill rule (print only text the code already has) is sound. |
| r1-13-multi-seq | passes | fits by dropping to 15 columns | Synth row 0 needs 16 knobs and row 3 needs 8 knobs plus 8 keys, so the table pages would sit on a different grid from the knob pages. White plate means "chosen value" here and "focused" everywhere else. |
| r1-05-hierarchy (mine) | passes | fails (1088) | I kept the width. Ink 6 outline has the weakness I charge r1-01 with. Row 3 left unplated was inconsistent. The filled-versus-open bar was a second code for what block position should say. |

Why pitch 60 (r1-08, r1-12) cannot be rescued under M58: with 32 px margins the content is 960 px. PART (152) + gap 16 + display (624) + gap 16 + logo (162) = 970. The untouched display and logo do not fit beside six PART keys, and 624 px is 10.4 cells of 60. Both authors trimmed the display for exactly this reason. Pitch 56 at 1008 (r1-04) holds them only bare (1002 of 1008 px), with no padding for plates, the display off-centre and 624 px equal to 11.1 cells; so r1-04 shrank the display too. The display was cut for a 64 px pitch (10 cells minus 16); only 64 keeps it.

Why 0.75x cannot be drawn: every native version needs a 36 px knob, a 24 x 12 key and a smaller font (r1-01, r1-04, r1-06, r1-08), which M58 forbids. Every resampled version turns 1 px lines and the 5 x 7 letters into off-palette greys (r1-06's test: V reads as U).

## 2. Decisions

1. **Grid: 1024 x 672, sixteen 64 px cells, no margin cells.** Knob centres x = 32 + 64c. Reason: it is the only width of 1024 or less that keeps the display, logo, PART keys and all 16 columns on one grid with no art touched. Cost: the side margin is 4 px (half a gutter). Height stays 672 (today's value); vertically everything sits on a 16 px line.
2. **Gutters: 8 across, 16 between rows, 32 between zones, one bare cell (72 px) between blocks.** Each level is at least twice the one below, so spacing states the hierarchy even where the tint is invisible. 8 across is forced by 64 - 48 - 2 x 4; it is acceptable only because the plate, not the gap, does the grouping.
3. **Frame: separate plates, 1 px ink 7 outline, 11 px ink 6 title bar, ink 4 body.** I concede ink 7 for the line (4.83:1 on the panel, 4.06:1 on the plate; survives any screen). I keep the filled bar because a line cannot give the title rank, and white on ink 6 is 8.20:1. I keep the tint because outline plus bar still leaves the body of the panel one tone; it is the layer to delete first (see worries). No shared walls, no bands without walls, no white lines. One bar style for every module.
4. **Title: inside the bar, white, left-aligned 8 px from the wall** (the left edge of the first knob disc), 2 px of bar above and below.
5. **Table line: 16 px, not 24 or 30.** A module of L lines is 16L + 16 high (bar 12, foot 4). The page zone is 320 px = 20 lines. One module: 19 lines. Two stacked: 17 lines between them. Three: 5 + 5 + 5, and 5 lines is exactly a knob row. 24 px gives 3.3 / 8 / 12.7 lines in the same heights and cannot show MOD's 14 routes; 16 px shows 14 routes + 1 dividing line + 4 modifiers = 19, the firmware's one page, with nothing left over.
6. **Cursor, one rule on MOD, MULTI and SEQ:** the row holding the cursor is filled ink 5; the one cell DATA edits carries the white plate (the same meaning the white plate has under a focused knob today). In strips that print every option, the chosen option is white text and the rest ink 7. No lime outside the display.
7. **0.75x: not offered.** 1x now fits the 1024 px screen, which was the only reason to want it. Sizes stay 1x, 1.5x, 2x (1536 x 1008, 2048 x 1344) through the existing integer-halves mechanism, unchanged. On opening, pick the largest of the three that fits the screen (r1-04's finding), never a free factor.

## 3. The one design I would accept

Palette, sprites, display, fonts, logo unchanged. Everything below is paint or position.

**Plate rule.** For cells a..b: x from 64a + 4 to 64(b + 1) - 5 (width 64n - 8). Fill ink 4; 1 px outline ink 7; rows y0+1..y0+11 filled ink 6; title at x0 + 8, y0 + 3. Disc to wall 8 px; an 8-letter focused label plate clears the wall by 2 px.

**Vertical stack (sums to 672).**

| y | What |
|---|---|
| 0..39 | top strip; screws at y 8..23, x 8, 504, 1000 (today's rule) |
| 40..151 | top zone |
| 184..279, 296..391, 408..503 | page rows 0, 1, 2 (knob centres y 232, 344, 456) |
| 536..631 | fixed row 3 (centre 584) |
| 632..671 | bottom strip; screws at y 648..663 |

In a knob row: plate top y0 = centre - 48; sprite y0+24..y0+71; label y0+80..y0+86; key caption plates y0+78..y0+88; bottom wall y0+95. Screws clear the plates by 16 px top and bottom, so all six stay.

**Top zone.**
- PART: plate x 4..187, y 40..151, title bar. Keys moved 4 px right of today's relative position: columns at x 12 and 108, key rows at y 64, 96, 128 (8 px to each side wall).
- Display: untouched, x 200..823, y 64..143. It gets 12 px to each neighbour, not 8.
- Right block: plate x 836..1019, y 56..151, no bar. The logo stands on the plate's top wall exactly as it stands on the rule today: x 840..1001, y 28..51. SIZE, DATA, VIEW at x 864, 928, 992 on y 104; "DATA" at y 136.

**Synth page: two blocks (r1-03's arrangement).**
- Left block, sound path, cells 0..7: row 0 OSC 1 (x 4..251), OSC 2 (260..507); row 1 MIXER (4..507); row 2 FILTER (4..315), OUT (324..379), VOICE LFO (388..507).
- Cell 8 bare on all three rows: a 72 px channel, x 508..579.
- Right block, modulators, cells 9..15: rows 0, 1, 2 are ENV n (580..827) and LFO n (836..1019). Three identical rows; the LFO column sits exactly under the logo block.
- Walls line up on all three rows at x 507, 580, 827, 836, 1019. No holes inside either block. 45 knobs in 48 cells; the 3 spare cells are the channel.

**Row 3.** PART SETUP (4..507), PAGE (516..763), SETUP (772..891), PROGRAM (900..1019), all plated like any module.

**Table pages.** Same plates. Under the bar a sunk window (ink 3, the existing window edges) from x0+4 to x1-4, y0+12 to bottom - 4, ruled in 16 px lines; text top at line + 4; value plate at line + 2..+12. Column edges on the 64 px cell lines or their halves. Column names go in the title bar. Sparse pages: one module over the zone (19 lines) or two (17 lines), filled per r1-12's rule with text the code already holds.

**Ink shares on the synth page, by arithmetic (not measured, not drawn):** plates cover 58.2% of the panel (400,768 of 688,128 px); title bars 43,186 px of ink 6 (6.3%, today 0.31%); outlines 11,704 px of ink 7 (1.7%); today's 4,060 px of white rule drop to zero, so white is left to letters, pointers and the logo.

Code touch points for whoever builds it: width constant 1088 to 1024 and the column formula (4 + 4c) to (2 + 4c) units in `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h` (lines 45 and 69 when read), panel width 68 to 64 units and the row centres in `HardwarePanelView.cpp`. Plates must be painted only, never added as controls (r1-10: a control with an empty title fails the editor test).

## What still worries me

1. **4 px side margin against 40 px strips.** The panel's own edge line at x 0 and the plate wall at x 4 may read as a double line, the flaw I charge r1-08 with. I accept it because the alternatives are a trimmed display or a window wider than the screen. If it reads badly, drop the outer vertical wall of edge plates before touching the grid.
2. **The tint has two measured costs.** Knob and key bodies fall from 1.37:1 to 1.15:1 against their background (they keep a black ring at 1.27:1), and the unlit LED's face becomes the plate colour. Test at 1x on the user's screen: if bodies stop separating, delete the fill and keep outline and bar. Nothing else moves.
3. **The channel is not on the centre line** (508..579 against the display's centre at 512) and does not continue through row 3, whose eight keys need all eight right-hand cells.
4. **Engine links lost or kept by name only:** ENV 2 and LFO 2 drive the filter but sit on row 1 beside MIXER; MIXER leaves the oscillators' row; the FILTER knobs labelled "ENV 2" and "LFO 2" still look like titles (r1-06).
5. **Logo:** 4 px above it is the top-right screw (2 px of horizontal overlap), and the rule it stands on turns from white to ink 7. The user singled out the logo; show this spot first.
6. **16 px lines:** 5 px between value plates and a 16 px pointer target; 19 full lines may look like a spreadsheet. If so, the answer is fewer columns, not taller lines (the lattice breaks).
7. **672 high leaves 56 px for the host's frame** on a 728 px screen. Fallback: zone gaps 32 to 24 gives 656.
8. A one-cell plate is 56 px wide; the key caption check allows 62 px. Limit captions in one-cell modules to 52 px.
9. Not verified: no mock of the combined design was drawn this round; the mod pop-up list (x 24..936, y 166..535 today) must be refitted to the 184..503 zone; 1.5x was checked only by arithmetic (every dimension is a multiple of 4, so it scales to whole pixels).
