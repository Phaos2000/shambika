# r1-11 - the MOD page as a table

Reviewer 11 of 12, read-only. Angle: replace the 14 x 3 knob grid with a list.
All coordinates are 1x panel pixels (unit U = 16, panel 1088 x 672) unless stated.

Sources read:
- D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp (`modPage` 930-977, `drawModList` 1572-1665, `drawLcd` 634-775, `drawList` 1209-1249, mouse and key handling 1340-1560)
- D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h, PageModel.cpp, PageModel.h
- D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp (`drawModPage` 965-1084, the other theme's table)
- D:\000 software projects\eureka-vst\plugin\engine\parameters.cc 107-131, 271-293 (names and ranges), plugin\engine\voice_card.cc 275-277
- The real firmware, vendored: D:\000 software projects\eureka-vst\controller\ui.cc 75-79, controller\parameter.cc 174-272 and 595-649, controller\ui_pages\parameter_editor.cc 109-230, controller\resources.cc 35-56, 92-93, 173-220
- Pictures: D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\mod-1x.png, mod-modifiers-1x.png, mod-list-source-1x.png, mod-list-destination-1x.png
- Earlier round: D:\000 software projects\eureka-vst\docs\review\eurythmy\r18-hw-mod.md

## 1. Findings, ranked

### F1. 42 knobs, and not one value can be read from the plate (blocking)
`modPage` lines 930-977 draws three sections SOURCE, DESTINATION, AMOUNT, each 14 knobs wide (rule x 40..920), at knob rows y = 224, 352, 480. The only print under the knobs is "1" to "14", three times (mod-1x.png). The words "LFO 1", "FREQUENCY" or "+20" appear nowhere on the page. To read one route the user must touch three knobs and read the display three times; each reading lasts 2.5 seconds (`kTouchMs` = 2500). To read the patch: 42 touches.

### F2. The three parts of one route are 128 px and 256 px apart (blocking)
Slot n's source is at y 224, its destination at y 352, its amount at y 480, in the same column. The page is grouped by kind of value, not by route. The user's rule is "parts grouped by function"; the function here is the route, and the page cuts every route in three.

### F3. A knob is the wrong part for a list of names (high)
Source has 25 values, destination 20 (parameters.cc 271-293), on a knob sprite with 31 pointer positions and no printed scale. Two neighbouring names differ by about one pointer frame. Amount is -63..+63 with zero in the middle, and the knob has no centre mark. The knob angle tells the user nothing on all 42.

### F4. The page has hidden state (high)
The LIST keys (SOURCE, DEST at columns 14-15, row 0) open the list "for the slot touched last" (`openListFor`, lines 955-965). Nothing on the plate says which slot that is except the white plate behind one knob's number. HardwarePanelView.h has no selected-slot field at all; the slot is inferred from `focused`.

### F5. The second half is three quarters empty (high)
MOD 2/2 (mod-modifiers-1x.png) puts 12 knobs in row 0 and nothing in rows 1 and 2 except the two HALF keys: about 1008 x 272 px of the 344 px page height is blank. The two halves are a 54-knob page split so that the first half is too dense and the second too sparse.

### F6. The real Ambika does not split this page, and does not order the modifier this way (medium)
controller\ui.cc 75-79: the modulations page is ONE page of eight cells, parameters 34-41. Top four pots: "modul." (which slot, 1-14), "srce", destination, "amnt". Bottom four: "modif." (which modifier, 1-4), "in1", "in2", operator (controller\parameter.cc 595-649). The hardware shows one slot at a time, chosen by a slot-number pot, with the modifier on the same screen beneath it. The plug-in's SLOTS / MODS halves and its IN 1 / OP / IN 2 knob order are both inventions.

### F7. A 912 x 382 px window to pick one of 25 names (medium)
`drawModList` lines 1572-1665: window x 24..936, y 153..535. It covers the whole page, runs 39 px above the section rule at y 192, and hides the slot being edited. The destination list fills 6 of its 7 group columns (mod-list-destination-1x.png).

### F8. The two themes disagree (medium)
The pixel theme already shows this data as a table: PixelFaceplateView.cpp 965-1084, rows of slot number, source, destination, amount text, centre-zero bar, 14 px row pitch, "X MOD WHEEL" on slot 14. Same data, same product, two unrelated forms.

### Why the earlier rounds left this standing
r18 measured the 42-knob page against its own grid: a tick drawn 1 px from its text (R18-1), numbers that look alike but act differently (R18-2), two empty columns (R18-3), two selected-row styles (R18-4). Every fix accepted the knobs as given. R18-3 is the clearest case: the empty columns 14-15 were "fixed" by filling them with LIST and HALF keys, which are patches for the knob grid's own faults (F4, F5). Those rounds asked "is each part on the grid"; nobody asked "is this the right part". A page can sit perfectly on the grid and still say nothing.

## 2. Proposal: one page, one table, the hardware's eight pots

In short: the 54 knobs become 8, the same 8 the real Ambika has on this page (4 over 4). Everything the 40 x 2 display could never show at once goes into a table of all 14 routes. No halves, no LIST keys, no HALF keys, no scrolling.

```
x: 40                                                          792 808            1048
   NO SOURCE  > DESTINATION AMOUNT                                  MODULATION
y192 ---------------------------------------------------------------  ----------------
y200 | 1 ENV 2    > FREQUENCY  +32 [      |####    ]              |   (o)  (o)  (o)  (o)
     | 2 LFO 1    > OSC 1+2    -12 [   ###|        ]              |   SLOT SOURCE DEST AMOUNT
     | 3 MOD. 1   > VCA        +63 [      |########] = LFO 2 PROD ENV 1
     | ...                                                         |  MODIFIER
     |                                                             |  ----------------  y320
     |                                                             |   (o)  (o)  (o)  (o)
     |                                                             |   MOD. IN 1 IN 2  OP
y440 |11 ...                                                       |  |MOD. 1 LFO 2 ENV 1 PROD|
     |12 ...                                                       |  |MOD. 2 ...            |
     |13 ...                                                       |  |MOD. 3 ...            |
y512 |14 MWHEEL   > VIBRATO    +16 [      |##      ] X MOD WHEEL   |  |MOD. 4 ...            |
y536 ---------------------------------------------------------------  ------------------
```

### 2.1 Grid
- Unit 16 px, half unit 8 px. Every edge below is a multiple of 8, so 1.5x (multiply by 1.5) and 0.75x (multiply by 0.75) land on whole pixels.
- Table row pitch: 24 px (1.5 U). 14 rows = 336 px.
- The page keeps the panel's rule and title: rule at y 192, title text top at y 182. The fixed top block and row 3 are untouched.
- Left module: the routes table, knob columns 0-11, x 40..792 (752 px).
- 16 px break (the same break every pair of sections has).
- Right module: knob columns 12-15, x 808..1048 (240 px).

### 2.2 The routes table (left module)
Frame: the library list's recessed window (`drawList` 1209-1249): fill ink 3, top and left edges ink 1, bottom and right edges ink 6. x 40..792, y 200..536. The bottom edge is where today's list window already ends (y 535).

Rows: row i (0-13) has its top at y = 200 + 24 i. Text top at row top + 8 (7 px of text, 8 above, 9 below). All 14 rows show at once. The page does not scroll: scrolling would hide a third of the routes to save nothing.

Cells, left to right (x ranges; text positions):

| cell | x | width | content |
|---|---|---|---|
| pad | 40..48 | 8 | |
| NO | 48..64 | 16 | slot number, right-aligned, text ends at x 62 |
| gap | 64..80 | 16 | |
| SOURCE | 80..144 | 64 | name, left at x 84 (longest is 8 characters = 47 px) |
| arrow | 144..160 | 16 | ">" at x 150..154, ink 7 |
| DESTINATION | 160..224 | 64 | name, left at x 164 (longest 9 characters = 53 px) |
| gap | 224..240 | 16 | |
| AMOUNT value | 240..272 | 32 | "+32", "-12", "0", right-aligned, text ends at x 268 |
| gap | 272..280 | 8 | |
| AMOUNT bar | 280..536 | 256 | see below |
| gap | 536..552 | 16 | |
| note | 552..784 | 232 | see below |
| pad | 784..792 | 8 | |

Sum: 752.

Amount bar: 8 px high, row top + 8 to row top + 16. Track x 281..534 (254 px), ink 5. Centre mark x 407..408, 12 px high (row top + 6 to + 18), ink 7. 2 px per step: +63 fills x 409..534, -63 fills x 281..406, fill ink 8. The bar is drawn 1:1 with its drag (2.4).

Note cell (print only, ink 7):
- Slot 14: "X MOD WHEEL". The engine scales slot 14's amount by the mod wheel (voice_card.cc 275-277), and today nothing on the page says so.
- A row whose source is a modifier ("MOD. 1" to "MOD. 4"): "= LFO 2 PROD ENV 1", the modifier written out. Longest case is 24 characters = 143 px.
- Otherwise empty.

Column heads take the place of a section title, on the same line (text top y 182) over one unbroken rule x 40..792, y 192: "NO" at x 51, "SOURCE" at x 84, "DESTINATION" at x 164, "AMOUNT" at x 244. These are the three section titles the page has today, turned from rows into columns.

Inks: values ink 8. A row whose amount is 0 does nothing, so its number, names and value are drawn in ink 7 (grey), as the "4-part only" knobs already are. Routes that act stand out without any new part.

### 2.3 The right module: the real Ambika's eight pots
- Section MODULATION: rule x 808..1048 at y 192. Four knobs at columns 12-15 (x 832, 896, 960, 1024), y 224. Labels: SLOT, SOURCE, DEST, AMOUNT. SLOT (1-14) moves the row cursor; the other three edit the selected row. They are the hardware's "modul. / srce / dest / amnt".
- Section MODIFIER: rule x 808..1048 at y 320. Four knobs at the same columns, y 352. Labels: MOD., IN 1, IN 2, OP, in the hardware's order (F6). MOD. (1-4) moves the cursor in the modifier table.
- Modifier table: same window style, x 808..1048, y 440..536, 4 rows at the same 24 px pitch. Its rows are in step with rows 11-14 of the routes table (both tops at 440, 464, 488, 512). Its four cells are the four knob columns, text centred under each knob: x 808..864 ("MOD. 1", the same text as the source name it creates), 864..928 (IN 1), 928..992 (IN 2), 992..1048 (OP). The knob labels are its column heads, so it needs none of its own.
- Vertical rhythm is the panel's own: knob label bottom (263) to next title top (310) = 47 px, as on every page; label bottom (391) to table top (440) = 49 px.

### 2.4 Editing model
One idea carries all of it: the page has 8 cells, exactly the hardware's 8 (SLOT, SOURCE, DEST, AMOUNT, then MOD., IN 1, IN 2, OP). A knob and the table cell under the cursor are the same control drawn twice. There is one selected row in each table and one active cell on the page.

Marks:
- Selected row: a 1 px ink 8 outline around the whole row (routes: x 41..791; modifiers: x 809..1047).
- Active cell: its text on the white plate (`plateLabel`), which is already the panel's mark for "the DATA knob edits this". The matching knob's label gets the same plate, as today.

Mouse, per cell:
- Any click in a row selects that row.
- NO and note cells: select only.
- SOURCE, DESTINATION, IN 1, IN 2: press and release without moving (under 3 px) opens the pick list for that cell. Press and drag up or down steps through the names, one per 10 px (`kStepDragPixels`), no list.
- OP: drag up or down, one per 10 px. No list: 11 short values and the knob is right above.
- AMOUNT value and bar: drag left or right, 2 px per step, so the fill's end stays under the pointer. Shift = 8 px per step. A plain click changes nothing (no jump). Double-click = 0.
- The eight knobs: as every knob on the panel (drag up or down; double-click = default).

Mouse wheel: over a cell, one step per notch (`wheelSteps`) on that cell, and that cell becomes the active cell. Over NO or the SLOT knob it moves the row cursor. Over the open pick list it moves the choice. Over the note cell: nothing.

DATA knob: steps the active cell, one step per 10 px, as today. When the active cell is SLOT or MOD. it moves the row cursor. Shift + DATA moves the row cursor from any cell (shift has no other meaning on DATA, which always steps).

Keys (when the MOD page shows):
- Left / Right: move the active cell through the 8 cells in the hardware's order, as the real encoder does (parameter_editor.cc 109-134).
- Up / Down: previous / next row in the table the active cell belongs to. Home / End: first / last row.
- "+" or "=" / "-": one step on the active cell. Page Up / Page Down: 8 steps.
- Enter or Space: open the pick list on a name cell. Delete or Backspace: amount to 0.
- 1-6 still pick the part, so there is no typed number entry.

Pick list (replaces the 912 x 382 window):
- Window x 272..792, 520 x 144 px, in the same recessed style. It covers only the bar and note cells of six rows; the row being edited and every route's names stay visible at the left.
- Placed directly below the selected row for rows 1-8 (top = row bottom), directly above for rows 9-14. For IN 1 / IN 2 it sits at y 392..536, beside the modifier table.
- Inside: 7 group columns of 72 px from x 280 (the groups in PageModel.cpp: ENVELOPES, LFOS, MODIFIERS, SEQUENCER, PERFORMANCE, VOICE, CONSTANT). Group head text top at window top + 8, rule under it at + 18; entries at 16 px pitch from + 24; the longest group has 7 entries (the constants, for modifier inputs) = 112 px. Destinations use 5 or 6 columns.
- Current value: the library's selected row (ink 8 bar, ink 2 text). One selected-row style for every list on the panel (settles R18-4).
- Arrows, wheel and DATA move the choice and the sound follows at once. Click or Enter keeps it and closes. Escape or a click outside puts back the value the list opened with.
- The pan destination appears under EXTRA only when the PAN MOD extra is on or pan is the current value, as today.

### 2.5 The display
On the MOD page the display shows what a real Ambika shows on this page (parameter_editor.cc 201-230): four 10-character cells per line with the divider between them, 4-letter name, value right-aligned.

```
 modul.  3|srce lfo1|dest freq|amnt  +20
 modif.  1|in1  lfo2|in2  env1|op.  prod
```

Line 1 is the selected route, line 2 the selected modifier. The active cell is drawn inverted (the SEQ page already inverts cells) and its first letter is a capital, which is the hardware's own mark. While a value is changing, that cell's line turns into the hardware's long form for 2.5 seconds (parameter_editor.cc 175-198): `modulation  3      |source        lfo 1`. The 4-letter value names are in controller\resources.cc 173-220. I did not find the operator's short name there; "op." above is a guess.

This replaces "mod 1/2" on the idle display. A second press of the MOD key does nothing; its light stays green.

### 2.6 Still hardware
Parts used: the knob sprite (8 times), the 5x7 font, the rule, the plate label, the recessed list window, inks 1-8. No new sprite, colour or font. The bar is rectangles in inks 5, 7 and 8. Controls on the page drop from 58 (54 knobs, 4 keys) to 8 knobs and two tables.

### 2.7 Other sizes and the 1024 px width
- 1.5x: every number above times 1.5 (row pitch 36, table x 60..1188, bar 3 px per step); text top at row top + 13 for the 10 px font.
- 2x: the 1x drawing doubled.
- 0.75x: row pitch 18, routes table 564 x 252, source cell 48 px for 8 characters of about 4.5 px, bar 190 px at 1.5 px per step. What survives: which rows are live (white against grey), the direction and length of every bar, and the long names. What is at risk: the last digit in "LFO 1 / LFO 2 / LFO 3", "MOD. 1-4" and the amount number, which hang on one 4 x 5 px glyph. The bar carries the amount, and the display carries the exact value, so the page stays usable; but 0.75x should be drawn from the rules with a real 4x5 font, as 1.5x is drawn with its own 8x10 font, not shrunk from the 1x bitmap. Today's page at 0.75x shows 42 identical knobs and "1"-"14".
- Narrower panel: the rule is "right module = the last four knob columns, table = everything to its left, the note cell takes the difference". With 15 columns of 64 px (a 1024 px panel) the table is x 40..728 and the note cell 168 px (28 characters), which still holds the longest note. Below 10 table columns the note cell goes, and "X MOD WHEEL" has to move to the display.

## 3. What would break this

1. Arrow keys. Everywhere else on the panel arrows change the focused value; here they move the cursor. That is one page behaving differently. If it is not acceptable, keep arrows as value keys and move the cursor with Tab and Shift+Tab plus Ctrl+Up/Down, and say so on the display.
2. Click on a name opens the list. A user who only wants to select a row will open a list by accident unless they click the number, bar or note. The pixel theme behaves the same way; if it annoys, make the first click select and a second click open.
3. Grey for "amount is 0". Grey already means "not available in this mode" (the 4-part only knobs). Here the row is fully editable. If that reads wrong, keep names white and let the empty bar speak.
4. A third selected-row mark. The library inverts a whole row; this table outlines the row and plates one cell. I think that is right, because a library row is one value and a route is three, but it is a second rule.
5. The eight knobs duplicate the table. If the screen-reader layer makes one child per control, the selected row's three values would be announced twice; the knobs' children should be dropped or point at the same parameter.
6. `Control` (HardwarePanelView.h 78-88) has no sideways drag, no "click opens a list" and no row cursor; the view needs a selected-slot and selected-modifier field. Small, but it is new state in a file another session is editing.
7. Width. The routes table needs at least 10 knob columns to keep its note cell. If the panel-wide grid chosen by the other reviewers has fewer than 14 columns in total, the right module must lose its SLOT and MOD. knobs (the cursor does their job) before the table loses cells.
8. Gap to row 3. The tables end at y 536, 30 px above row 3's title (566). Knob pages leave 47 px. It matches today's list window, but if the system-wide rule is 47 px, the row pitch must drop to 22.8 px, which is off the grid; the honest alternative is 16 px rows (14 rows = 224 px, y 200..424) with the freed 112 px given to the pick list as a fixed area.
9. Display parity text. The four-cell lines need the firmware's 4-letter names in the plug-in; if only the long names are linked, "frequency" does not fit a 4-character value and the idle lines cannot be shown as the hardware shows them.
