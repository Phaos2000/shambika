# r03: Hardware panel grid and proportion

Reviewer r03, read-only. Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp/.h
(current working tree) and the snapshots in C:\Users\<user>\AppData\Local\Temp\hardware\ (every page,
list and sub-page at 1x, 1.5x, 2x). Measurements are at 1x unless stated; 1.5x is the same rule times 1.5
(U 24, HK 36), 2x is 1x doubled.

The declared grid (HardwarePanelView.h, Geometry): U = 16, colX(c) = (4 + 4c)U (64, 128 ... 1024),
rowY(r) = (14 + 8r)U (224, 352, 480, 608), lcdCY = 6U (= rowY(-1)), panel 68U x 42U = 1088 x 672.
Knob edges colX +- 24, so section rules run colX(c) - 24 .. colX(c + span - 1) + 24 with 16 px gutters,
rules at rowY(r) - 2U (192, 320, 448, 576).

## Checked and holding (no finding)

- Left and right content margins: 40 px both sides on every page (first knob/rule edge 40, last 1048).
- Section gutters: 16 px between every pair of adjacent sections on every page.
- Display window 232..856 = edges of columns 3 and 12; PART rule 40..216 = columns 0-2; logo rule 872..1048 =
  columns 13-15. PART keys and right block both fill exactly the display's height band 56..136.
- Row keys (EXTRAS, OPTIONS, LIBRARY, MULTI 2/2 jumpers, PAGE/PROGRAM): key top = rowY, LED at rowY - U, so the
  LED+key cluster (208..240 on row 0) is centred on rowY and the label plate lands on rowY + 2U, the knob label
  line. Consistent on all pages.
- Screws: 8 px from every edge (12 at 1.5x); the top and bottom middle screws (536..552, 804..828 at 1.5x) sit
  exactly in the gutter between PART SETUP and PAGE.
- One-column gaps between sections on OPTIONS (cols 2, 6, 9), MULTI (6, 13), SEQ 2/2 (3), EXTRAS (1), LIBRARY (12).
- 1.5x: every grid quantity is q() of the 1x one and scales exactly (colX 96 + 96c, rowY 336 + 192r).

## Findings

| id | theme | page | sizes | what is wrong (measured) | why it breaks the rule | fix | severity |
|---|---|---|---|---|---|---|---|
| R03-1 | hardware | all | all | Unequal vertical margins (confirms H7). 1x: top of first content (PART heading text) y 38, logo top y 20; last content (row 3 label plates, rowY(3) + 2U + FH + PAD) ends y 649, bottom margin 23. Left/right margins 40. Content band 38..649 is centred 7.5 px below the panel centre 336. 1.5x: 57 top, 35 bottom. | One declared margin holds left/right (40 = 2.5U) but not top/bottom; the screws are symmetric (8 / 8), so the content visibly sags against them. | Shift every y by -U/2 in Geometry: `rowY(r) = (27 + 16r) * U / 2`, `lcdCY() = 11 * U / 2` (U/2 is 8 / 12, integer at both sizes). Result 1x: top 30, bottom 31; knob edges then land on whole units vertically (rowY +- 1.5U). Logo top moves to y 12, still clear of the screws horizontally (logo 872..1022, screw 1064..1080). | medium |
| R03-2 | hardware | all | all | Header rules (PART and logo, `headY = top - q(8)`, render() line 697) sit at y 48 = 3U. Every other rule is rowY(r) - 2U: 192, 320, 448, 576 (pitch 128 = 8U). The header would be rowY(-1) - 2U = 64, but the display top is 56, so it was pulled up 16 px: rule pitch 144, 128, 128, 128. | The only rule off the 8U rhythm, and not declared anywhere. | Declare it: add `int headRuleY() const { return 3 * U; }` to Geometry with a comment (the display is 5U tall, so the header rule sits U above rowY(-1) - 2U) and use it at line 697. If R03-1 is taken, it becomes 5U/2 and still needs the declaration. | low |
| R03-3 | hardware | header (all pages) | all | SIZE and VIEW label plates at y 118..129 (text 120) while the DATA label is at y 128 (rowY(-1) + 2U) - 8 px apart on one line of three controls (confirms H2). Cause: line 731 passes `keyY = lcdCY - KH/2`, so key() puts the plate at keyY + 2U = 120; on every other row the key top is rowY, plate rowY + 2U. | Same control kind placed by two rules; the right block has three labels on two baselines. | Do NOT change key() to centre-y (H2's proposal): that would lift every row key and LED by 8 px on six pages and break the label line that holds today. Instead set line 731 `const int keyY = g.lcdCY();` - keys 96..112, VIEW LED 80..88, plates at 128 = DATA; block bottom 137 vs display bottom 136. Same at 1.5x (plates at 192). | medium |
| R03-4 | hardware | header (all pages) | all | PART block not justified to its rule (confirms H3). Rule 40..216. Pairs (LED, key, number plate) start at x 40 and 136 (offset 6U = 96, not the 4U column pitch); key centres 72 and 168 (columns are 64, 128, 192); content right edge 201 (plate x + 56..x + 65), 15 px short of the rule end, while the left is flush. 1.5x: 23 px short. | Every other section ends at its last control's edge; here the left edge is held and the right is not, and the keys follow neither the column centres nor the rule. | render() line 703: second-pair offset = `colX(2) + HK - px - pairW` with `pairW = q(60) + plate half width + PAD` (65 at 1x, so offset 111; 1.5x 166), so the right number plate ends at the rule end 216 / 324. If LEDs move above the keys (H3), centre the keys on colX(0) and colX(2) instead and drop the offset. | medium |
| R03-5 | hardware | synth | all | OUT rule spans columns 14-15 (936..1048, 112 px) over one knob at column 14 (936..984): 64 px of rule over nothing (confirms H4, still open - code is `section (gr, "OUT", 14, 2, 2)`, line 835). | Every other section's rule ends at its last control (MIXER/CRUSH, VOICES/UNISON, PROGRAM/SAVE end at 1048 on a control). | Lines 835-836: `section (gr, "OUT", 15, 1, 2); knob (gr, 15, 2, ...)` - the knob then holds the 1048 right edge like the other column-15 controls. (Alternative: span 1 at column 14.) | medium |
| R03-6 | hardware | mod (source and destination lists) | all | MOD list window x 24..936, y 166..535: left edge 24 is 16 px inside the 40 px margin every other element keeps (1.5x: 36 vs 60). It is outset U from its content (rules 40..920), while the library window (40..752, y 310..521) sits on the section edges with its content inset U (text at 56). Two frame rules for one kind of object (refines H5). | Breaks the declared side margin, and like (two list windows) does not go with like. | One shared frame rule: frame on section edges, content inset. drawModList: `x0 = colX(0) - HK`, `x1 = colX(13) + HK` (40..920); groups inset U/2: rules `gx0 + U/2 .. gx1 - U/2` (48..144, 176..272 ... 816..912, gutters 2U = 32); title rule likewise. drawList: text at `x0 + U/2` so both lists share the U/2 inset. Vertical extent may stay (30 / 31 px clear of display and PART SETUP heading - balanced). | medium |
| R03-7 | hardware | library | 1x, 1.5x | Library list line pitch is `(H - 2U) / 10` = 17 px at 1x, 26 at 1.5x (1.53x, not 1.5x); columns x 56, 282, 508 (colW 226) - neither on the U grid nor on colX, whereas the MOD list uses 2U lines on the column grid. Inner margins unequal: top 16 (text 326), bottom 35 (last text ends 486, frame 521); 1.5x 24 / about 41. | The list body follows its own pitch and leaves a deeper bottom than top inside its frame. | drawList line 1090: `lineH = (H - 2 * g.U - g.FH) / 9` -> 19 / 28, bottom margin 17 / 30 against top 16 / 24; or, if R03-6 is taken, derive lineH from the same inset. Column starts can stay by colW (three equal columns), but state it in the comment at line 1078. | low |
| R03-8 | hardware | library | all | Row 2 keys INIT and RESCAN (rowY(2)) have no rule; ACTIONS (line 1055) rules row 1 only. The list window spans rows 1-2 with no heading at all. On every other page each row of controls sits under a rule at rowY(r) - 2U. | A row off the rule rhythm on one page. | Add `section (gr, "<title>", 13, 2, 2);` after line 1069 (title per H9's regrouping, e.g. UP/DOWN as BROWSE on row 1 and LOAD/INIT/RESCAN as FILE on row 2 - refines H9). | low |

## Not reported (outside this angle or already listed)

- H1 (EXTRAS key label overlaps), H6 (grey right-aligned list mark), H8 (1.5x heading gap: `q(3)` = roundToInt(4.5)
  gives 4 under round-half-even, not 5 as H8 says - worth checking when fixed), H10 (jumper LEDs): lettering,
  alignment and LED angles.
- Empty columns 14-15 on synth row 1, MOD 1/2 cols 14-15, SEQ 2/2 cols 9-15, MOD list frame bottom 128 px below the
  last entry: empty-space angle (r07).
