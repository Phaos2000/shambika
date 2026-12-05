# r18 - hardware MOD page (both halves) and the source / destination lists

Reviewer r18, read-only. Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp
(`modPage` 840-876, `tick` 1437-1445, `drawModList` 1447-1535, `drawList` 1078 ff, `loadGeometry` 216-236),
D:\000 software projects\eureka-vst\plugin\source\PageModel.cpp (`modSourceGroups`, `modDestinationGroups` 62-84).
Snapshots: C:\Users\<user>\AppData\Local\Temp\hardware\mod-*, mod-modifiers-*, mod-list-source-*,
mod-list-destination-* at 1x, 1h5x, 2x. Pixel rows were read out of the PNGs with System.Drawing.
Coordinates are 1x unless stated (column pitch 64, colX(0) = 64, HK = 24, U = 16).

Not repeated: R07-1 (MOD 2/2 squeezed into cols 0-3), R04-8 ("MOD n" = modifier here, slot in pixel),
R03-6 (list window side margin), R07-3 (destination list right-hand hole), R07-4 (list bottom margin),
R08-2 (display "slot 3 3"), R09 N7 / page LED colour on 2/2, H6 (grey right-aligned "NOT ON THE HARDWARE").

| id | theme | page | size | summary | severity |
|---|---|---|---|---|---|
| R18-1 | hardware | mod list (both) | 1.5x | Check mark drawn at 2x scale: 1 px from the text, bottom row clipped by the highlight | medium |
| R18-2 | hardware | mod 1/2 | all | 28 slot numbers are list buttons, 14 identical ones are not | medium |
| R18-3 | hardware | mod 1/2 | all | Cols 14-15 of rows 0-2 empty (128 x 384 px) next to three full-width sections | medium |
| R18-4 | hardware | mod list vs library list | all | Two selection styles for the same "chosen row" (refines H5) | low |
| R18-5 | hardware | mod source list | all | Entries keep the 6-character LCD abbreviations in columns that fit 16 | low |

## R18-1 Check mark at the wrong scale on 1.5x (medium)
- Theme hardware, page MOD source and destination list, size 1.5x (1x and 2x are fine).
- Measured, `mod-list-source-1h5x.png`, selected "ENV 1": highlight bar x 60..227, y 357..372 (16 px).
  Check mark x 63..76, 14 px wide; text "E" starts at x 78: **1 px** between mark and text. At 1x
  (`mod-list-source-1x.png`) the mark is x 42..48, text at 52: 3 px; at 2x (scaled 1x) 6 px. The 1.5x gap is
  not 1.5 x 3 but 1. The mark's lowest dot row (dot (2,5) = y + 10 .. y + 13, i.e. y 370..373) runs 1 px past
  the bar bottom 372, where it is drawn dark on the dark window and disappears: the point of the tick is cut.
  The mark also reaches 4 px below the text baseline (text 360..369, mark to 373).
- Code: `tick()` (line 1437) scales the 7 x 7 dot pattern by `g.T`, which is 2 at 1.5x (line 221), so the mark is
  2x size, while the font is FW 8 / FH 10 (1.6x / 1.43x) and the text column is `tickW = 2 * g.FA` = 18 (line
  1506), sized for a 1.5x mark. Each dot is also `2 * s` high.
- Why: like goes with like - the mark is a glyph in the list's text line and must be on the font's scale and
  inside its bar; at 1.5x it is the one element drawn at a different proportion, and it is cropped.
- Fix: HardwarePanelView.cpp line 1506: `const int tickW = g.PAD + 7 * g.T + g.q (3);` (1x 12, unchanged;
  1.5x 21/22), and line 1521: `tick (gr, gx0 + g.PAD, y - (g.big ? g.T : 0), ink[kPlate]);` so the mark spans
  y .. y + 12 inside the bar (y - 3 .. y + 12). Alternatively give `tick` a 1.5x pattern 10 dots high to match FH.

## R18-2 Slot numbers: same print, different behaviour (medium)
- Theme hardware, page MOD 1/2, all sizes.
- Measured, `mod-1h5x.png`: the numbers "1".."14" under SOURCE (y 389), DESTINATION (y 581) and AMOUNT (y 773)
  are identical - same ink, same centring on colX, no frame or mark. Code `modPage` lines 852-863: under
  SOURCE and DESTINATION each number gets a `Control` whose click opens the list (`openListFor`); line 853
  `if (r == 2) continue;` leaves the 14 AMOUNT numbers inert. Nothing on the plate tells the user which 28 of
  the 42 numbers are buttons; the only hint is the display note after hovering.
- Why: like goes with like, and parts are grouped by function: elements that look alike must act alike. On every
  other page a plain legend under a knob is print, and a clickable thing is a key with a plate.
- Fix: mark the clickable ones as clickable, e.g. in `modPage` draw SOURCE / DESTINATION numbers with
  `plateLabel`-style outline (a T-wide frame `x - PAD .. x + tw + PAD`, not filled, so the filled plate stays
  the focus mark), or move the list opening onto two keys (see R18-3) and keep all 42 numbers as print.

## R18-3 MOD 1/2 leaves cols 14-15 empty on all three rows (medium)
- Theme hardware, page MOD 1/2, all sizes. (r03 handed this to r07, and r07 did not report it.)
- Measured, `mod-1h5x.png`: SOURCE, DESTINATION and AMOUNT rules run x 60..1380 (1x 40..920, `section (gr,
  titles[r], 0, 14, r)` line 848); the header above (SIZE / DATA / VIEW, logo rule) and the PROGRAM keys below run
  to x 1572 (1x 1048). Block x 1381..1572 by y 270..790 (1x 921..1048 by about 180..530, 128 x 384 px) is
  empty. The source / destination list window (x1 = colX(13) + HK + U) stops at the same edge, so the hole stays
  when it is open.
- Why: one grid, one proportion: the three main sections are 14/16 of the panel width while every row above and
  below them is 16/16; the right edge of the page has a ragged two-column notch on the page whose content is
  the densest.
- Fix: put the list controls there: `section (gr, "LIST", 14, 2, 0)` with two keys at colX(14) / colX(15),
  rowY(0), "SOURCE" and "TARGET", opening the list for the focused slot (`openListFor ("mod" + n + "_source")`),
  and `section (gr, "HALF", 14, 2, 2)` or a "MODIFIERS" key at colX(14), rowY(2) that switches to 2/2. This also
  answers R18-2. If the column must stay empty, end the PART SETUP / PAGE / PROGRAM row at col 13 as well
  (it cannot: PROGRAM is fixed), so filling cols 14-15 is the only fix that keeps one right edge.

## R18-4 Two different "selected row" styles in the two lists (low, refines H5)
- Theme hardware, pages MOD list and LIBRARY, all sizes.
- Measured / code: MOD list (line 1519-1523): bar from the group rule's left edge `gx0` across the full group
  width, check mark at gx0 + PAD, text at gx0 + 2 FA (12 px; unselected rows also at 12). LIBRARY (`drawList`,
  line 1104): bar from `x - PAD`, width `colW - U`, no check mark, text at x (PAD = 2 px from the bar edge).
  So the same state is drawn as "bar from rule edge + tick + 12 px indent" in one list and "bar outset 2 px, no
  tick, 2 px indent" in the other, on the same panel.
- Why: like goes with like - one selection mark for one meaning. H5 asks for one shared list frame; this is the
  row-level half of the same fix.
- Fix: one helper `listRow (gr, name, x0, x1, y, on)` used by both `drawList` and `drawModList`, with the MOD
  list's form (bar x0..x1, check mark, text at x0 + tickW from R18-1), since the check mark tells "current value"
  apart from a hover or focus plate.

## R18-5 Source list keeps the hardware's 6-character abbreviations (low)
- Theme hardware, page MOD source list, all sizes.
- Measured, `mod-list-source-1h5x.png`: entries "AFTTCH", "MWHEEL", "WHEEL2", "MOD. 1".."MOD. 4", "SEQ. 1",
  "SEQ. 2" (text from `p->getText`, i.e. the LCD strings in controller/resources.h, e.g. `STR_RES_AFTTCH`), under
  full-word heads ("PERFORMANCE", "MODIFIERS", "SEQUENCER"). The text column is 2 x 64 - 2 FA = 116 px at 1x =
  19 characters (FA 6); the longest source entry uses 6. The destination list beside it prints full words
  ("FREQUENCY", "RESONANCE", "CROSSMOD"), and MOD 2/2 labels the same modifiers "MOD 1" (no full stop).
- Why: like goes with like - one list window, two naming rules (LCD-abbreviated sources, spelled destinations),
  and two spellings of the same modifier on one page ("MOD. 1" in the list, "MOD 1" under the 2/2 knobs). The
  list is explicitly "not on the hardware", so the LCD's 6-character limit does not apply.
- Fix: PageModel.cpp: give `ListGroup` an optional name table and use it in `drawModList` line 1518 instead of
  `p->getText`: "AFTERTOUCH", "MOD WHEEL", "WHEEL 2", "MOD 1".."MOD 4", "SEQ 1", "SEQ 2" (same form as the 2/2
  knob labels). Keep `getText` for the 40-column display, where the hardware text is the parity reference.

## Checked and dropped
- List group heads at colX(2 gi) - HK and the title rule at rowY(0) - 2U coincide with the page's SOURCE rule and
  knob left edges (60 / 252 / 444 ... at 1.5x): on grid.
- MOD 2/2 heading "INPUT 1" starts 1 px right of "SOURCE": the 5 x 7 "I" has an empty first column; same x.
- Entry pitch 2U, first entry U below the group rule: same at all three sizes (1x 32 / 1.5x 48 / 2x 64).
- Hit areas of list rows (y - U/2, height 2U) sit 4.5 px low against the text, but are invisible; not a layout issue.
