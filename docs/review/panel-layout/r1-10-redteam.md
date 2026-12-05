# r1-10: red team (what a relayout can break, the case against hairline boxes, a low-risk alternative)

Reviewer 10, read-only. Nothing was built or rendered; every number is from the code or the 1x pictures.
Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp and HardwarePanelView.h (line
numbers as read today; another session is editing the file), D:\000 software projects\eureka-vst\plugin\tests\editor_snapshot.cpp,
D:\000 software projects\eureka-vst\mockups\themes\sprites\make_sprites.js (the 16 inks), the pictures in
D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\, and the earlier rounds in
D:\000 software projects\eureka-vst\docs\review\eurythmy\ (r03, r10, r17).

## Why the earlier rounds left the panel incoherent

They checked that each part obeys the grid, not whether the grid groups anything. r03 lists "section gutters: 16 px
between every pair of adjacent sections" under "checked and holding". Nobody set that 16 next to the 16 px between
two knobs inside a section. r17-2 then split ENV n / LFO n into two rules, which added four more breaks of that same
size. The rounds fixed alignments one at a time (OUT rule, PART block, plate lines) and every fix was correct, but
the page still reads as three strips of 16 knobs because the only thing that says "module" is a 16 px hole in a
1 px line, 32 px above the knob centres.

## 1. Findings, ranked

### F1. The break between modules is the same size as the gap between knobs, and there are no columns to spend

- Knob edges are column centre -24 and +24; rules run to the same edges (HardwarePanelView.cpp:439-442). In
  synth-1x.png OSC 1's rule ends at x 280 and OSC 2's starts at 296: 16 px. The knobs under them are also 16 px
  apart.
- Down the page the separation is 47 px (label bottom to the next title). So rows are separated three times more
  strongly than modules.
- The synth page holds 45 knobs in 48 cells (three spare: row 1 columns 14-15, row 2 column 15) and has 9 module
  breaks in rows 0-2. Wider breaks cannot be bought with spare columns. Any proposal that widens the gutter must
  shrink the 64 px pitch, drop knobs, or (as here) mark the break with something other than distance.
- Break positions differ row by row: x 280 (rows 0, 2), 344 (row 1), 472 (rows 1, 2), 536 (rows 0, 3), 728
  (rows 1, 2), 792 (row 3), 920 (rows 1, 2, 3). Seven positions, none shared by all four rows.

### F2. Hairline boxes in a 16 px gutter: the measured case against the literal suggestion

The wish behind "outline each module" is right (a module must be a closed, visible thing). The literal form, a
1 px white box per module, runs into these numbers:

| Problem | Numbers |
|---|---|
| One shared wall in the gutter | A 1 px line cannot be centred in 16 px (8 / 1 / 7). Reads as a table grid, not as separate modules. |
| Two walls in the gutter, boxes grown 4 px | Walls 8 px apart, knob disc 4 px from its wall. At 1.5x 12 px apart, at 0.75x 6 px apart: a pinstripe at every one of 12 joints (rows 0-3). |
| Two walls on today's rule ends (boxes not grown) | Walls 16 px apart, knobs touching the walls. A focused knob's label is a white plate, label width + 4 px (HardwarePanelView.cpp:431-437, 455-459). For a 7-letter label it covers centre -22 to +22; the right wall is at +23. A focused RELEASE (last column of every ENV) fuses with the wall; BALANCE and VOICING are 1 px from the left wall. Key plates are always white: OPTIONS (first key of SETUP) and LIBRARY (first key of PROGRAM) are 45 px wide and sit 0-1 px from white walls permanently. |
| Longest allowed key plate | The only width check is `jassert (textWidth + 2 PAD <= 4U - PAD)` (line 553): 62 px, centre +/-31. Any wall nearer than 32 px to a key centre can be crossed. The check disappears in release builds. |
| Staggered joints | Walls at seven different x over four rows (F1): a brick pattern of 80-98 px high boxes. |
| Empty cells | OUT is one knob under a two-column rule (line 926): the box is either 112 px round a 48 px knob or the right wall of the page is ragged (1048, 920, 984). |
| Other pages | MOD today: three boxes 880 px wide stacked. SEQ: three boxes 1008 px wide. EXTRAS: a box round the single MASTER key (line 1097). OPTIONS: four small boxes on a page that is 70% empty; outlines underline the emptiness. |
| A fourth kind of frame | The display, the library list and the mod list are already framed windows (dark fill, black top and left, grey bottom and right). White hairline boxes would be a fourth frame style. With the mod list open (x 24..936, y 166..535, line 1591-1592) the LIST and HALF boxes lose their left wall under the window edge at 936. |
| Small size | See F3: hairlines are the mark most exposed at 0.75x. |

### F3. The 0.75x size does not exist yet, and the size variable cannot express it

- `halves` is an integer clamped to 2..4 (HardwarePanelView.cpp:134 and 258; the stored value in
  PluginProcessor.cpp:176). 0.75x would be 1.5 halves. If the unit is changed to quarters, stored values 2, 3, 4
  from existing settings would be read as 0.5x, 0.75x, 1x unless migrated. The snapshot test asserts the stored
  value is 4 after a round trip (editor_snapshot.cpp:138).
- Six other places hard-code the three sizes: proxy scale `halves == 4 ? 2 : 1` (line 153), window size (213), the
  doubled paint (1257-1262), mouse position (1289), drag distances `halves / 2` (1395, 1399, 1421, 1432), the SIZE
  key cycle (822) and the three SIZE keys on OPTIONS (1139-1142).
- If 0.75x is drawn natively like 1.5x (the only way to keep 16 inks): unit 12, knob 36, pitch 48, gutter 12. It
  needs a third sprite set and a small font. Constants that are not multiples of 4 at 1x land on a half pixel:
  q(2) = 1.5, q(6) = 4.5, q(10) = 7.5 (and q(3) = 2.25). q(3) is in use for every title (line 428) and already
  rounds unpredictably at 1.5x (4.5; noted in r03).
- If 0.75x is made by shrinking the 1x picture: nearest-pixel shrinking drops one row and column in four. All five
  rules are at y = 48, 192, 320, 448, 576, all multiples of 4, so they survive or vanish together; box walls at
  multiples of 4 share that fate. Smooth shrinking produces colours outside the 16 inks.
- Rule for every proposal: new distances must be built from U, U/2, U/4, the knob half-width, the font height, PAD
  and the line thickness only; marks made of areas survive every size, marks made of 1 px lines need native drawing.

### F4. On the user's 1024 x 728 screen no present size fits, and 1024 at 1x is blocked by the top block

- 1x is 1088 wide: the last 64 px are off screen, which cuts column 15 (knob 1000..1048) 24 px in. 1.5x and 2x are
  far larger. The user has only ever seen a cut panel; after 0.75x lands they will mostly see 816 x 504. Every
  marking should be judged at 0.75x first.
- The fixed top block is PART 40..216 (176 px), 16, display 232..856 (624 px), 16, right block 872..1048 (176 px):
  1008 px before margins. In 1024 that leaves 8 px side margins, half the gutter, and the corner screws (8..24 from
  each edge, line 574) land on the content. A 1024-wide 1x panel therefore needs either 8 px margins and no corner
  screws, or a narrower display (the 40 characters are 556 px; the window is 624), or narrower PART and right
  blocks. Changing the knob pitch alone does not solve it.

### F5. The tests will not notice a layout regression

editor_snapshot.cpp (hardware part, lines 60-146) checks: window size equals kWidth x kHeight times the size (line
90); at least one screen-reader child, none untitled, some sliders, some buttons (116-121); a second press of EXTRAS
returns to page 4 (130-134); the stored size (138). It writes the PNGs but never compares them. The only layout
checks in the panel are two `jassert`s (553, 1304), which do nothing in a release build. Consequences:
- A moved, overlapped or unreachable control passes every test.
- A frame or title added as a control (to make it clickable) gets a screen-reader child; with an empty title the
  test fails. Frames must be painted only.
- Merging OPTIONS and EXTRAS into one page breaks the check at 130-134.
- Before any relayout: dump every page's control list (title, area) as text at the three sizes and diff it after.

### F6. Pop-ups and windows are tied to row and column positions

- Mod list (lines 1591-1592): x from column 0 edge - 16 to column 13 edge + 16 (24..936), y 166..535, group heads
  on row 0's line, one group per two columns, entries every 32 px. If MOD becomes a table, all of this moves. Its
  right edge (936) already touches the start of the LIST and HALF rules (0 px, mod-list-destination-1x.png); r03-6
  asked for 40..920 and it was not done.
- The window pushes a click-to-close control over the whole panel (lines 1599-1601) and then its entries; row 3 is
  pushed later still, and the search runs backwards (lines 1292-1298), so later controls win. Any change in the
  order things are pushed changes what a click reaches while the list is open.
- Library list (line 1213): top = row 1's title top (310), bottom 521, columns 0-11. Moves with any change to title
  position.
- Save (lines 1667-1690) is a standard operating-system dialog: it cannot be broken by a relayout, and it is the
  one part of "every page as one system" that is not drawn by the panel at all.

### F7. Hit areas

- Knob: 48 wide, from row centre -24 to +41 (65 px, line 461). Key: max(32, plate width) wide, from key top -16 to
  +41 (lines 544-562). PART keys 72 x 16 (line 800).
- Free space today: 16 px between knob areas across, 63 px down. A row pitch under 112 px (65 + title 11 + clearances)
  needs the areas recomputed; nothing checks overlap.
- Table cells (MOD, MULTI) each need an area and must go through the same drag code, which scales by `halves / 2`
  (F3).

### F8. Names carry behaviour

Each control's section name is shown on the display, forms the screen-reader title (section + label, lines 141-209)
and selects the VIEW curve by text ("osc 1", "filter", starts with "lfo", starts with "env", "voice lfo"; lines
695-750). Merging or renaming modules changes VIEW silently. Reading order for screen readers is the order of the
calls in each page function; moving a module in the code moves it in the reading order.

### F9. The focused plate has never been photographed

The white plate under a touched knob occupies row centre +30..+40 and label width + 4 (line 455-459). No snapshot
shows one (r17 dropped the point for that reason). Any line, floor or tint under the labels must be checked by hand
with a 7-letter knob focused in the first and last column of a module.

### F10. Keyboard

Arrows step the focused value, 1-6 choose the part, Esc closes the list (lines 1519-1553). There is no key that
moves between controls. Knob pages are unaffected by a relayout. Tables are affected: in a table, up and down are
expected to change row, and today they change the value. That must be decided before MOD or MULTI is rebuilt.

### F11. Redraw cost

Any change of a value, LED or step repaints the whole panel (lines 343-374), text dot by dot, and rebuilds the
screen-reader children at the end (line 858); r10's fixed background layer was not built. Module marks cost
nothing by comparison (16 modules: 64 rectangles for boxes, 32 for the bands and pads below). Text tables do cost:
a 14-row slot table is several times the text of today's MOD page, repainted 30 times a second while one value is
dragged. Build the fixed layer before the tables.

### F12. The hardware

The Ambika marks no modules at all: one display, eight knobs, keys with LEDs. What has to survive is behaviour, not
panel art: the display wording on touch, page names and order, the part keys, "second press turns the page". The
mod list already labels itself "plug-in, not on the hardware"; tables for MOD and MULTI should say the same.

### F13. The panel has a centre line that the synth page ignores

x 536..552 is the gap between OSC 2 and MIXER (row 0), between PART SETUP and PAGE (row 3), the position of the top
and bottom middle screws, and the middle of the display ((232 + 856) / 2 = 544). Rows 1 and 2 ignore it: ENV 1 and
ENV 3 start at column 7 (x 488, line 913). The three spare cells sit in the right-hand corner (936..1048) where
they look like something missing.

## 2. Proposal: move nothing but two modules by one column; turn each rule into a title band on a pad

Aim: the smallest change that makes every module a closed, visible thing, with no hairlines, no new ink, no change
to any hit area, pop-up or row position.

### Grid (unchanged, plus one declared line)

- Unit 16. Panel 68 x 42 units = 1088 x 672. Column centres 64 + 64c (c = 0..15). Row centres 224, 352, 480, 608.
  Knob 48. Side margins 40. Gap between modules 16 across.
- Declared: the centre line x 536..552. Columns 0-7 are the left half, 8-15 the right half. A module stays inside
  one half. Exceptions: a row of 16 like steps (SEQ), a row of like keys (ADDITIONS), and windows (display,
  library list).
- Declared: a 7-knob pair leaves the eighth cell of its half empty; OUT uses the last such cell.

### Synth page placement

| Row | Left half (columns 0-7) | Right half (columns 8-15) |
|---|---|---|
| 0 | OSC 1 0-3, OSC 2 4-7 | MIXER 8-15 |
| 1 | FILTER 0-4, VOICE LFO 5-6, column 7 empty | ENV 1 8-11, LFO 1 12-14, column 15 empty |
| 2 | ENV 2 0-3, LFO 2 4-6, column 7 empty | ENV 3 8-11, LFO 3 12-14, OUT 15 |
| 3 | PART SETUP 0-7 | PAGE 8-11, SETUP 12-13, PROGRAM 14-15 |

Changes against today: ENV 1 / LFO 1 and ENV 3 / LFO 3 move one column right (line 913: 7 becomes 8); OUT becomes
one column at 15 (line 926, as r03-5 asked). Fourteen knobs move 64 px; GAIN moves 64 px. Nothing else moves.
Result: the gap at 536..552 runs through all four rows; the gap at 792..808 is shared by rows 1, 2 and 3 (ENV | LFO
above PAGE | SETUP); ENV 1 still stacks on ENV 3, ENV 2 still sits under FILTER.

### How a module is marked: a pad with a title band (no lines)

For a module on columns a..b of the row with centre R (all values at 1x; x1 and y1 are the first pixel outside):

- Pad: fill x0 = 40 + 64a to x1 = 88 + 64b (exactly today's rule ends), y0 = R - 42 to y1 = R + 48, in ink 4
  (#1c1f23; the plate is ink 2, #0a0b0d). 90 px high.
- Title band: fill x0..x1, y = R - 42 to R - 31 (11 px, the same height as a key plate: font height + 2 PAD), in
  ink 6 (#474a50). Its bottom edge is exactly where the rule's bottom edge is today. The rule itself is removed.
- Title: same font and white (ink 8), text top at R - 40 (2 px lower than today), left at x0 + 4.
- Inside the pad: 7 px from band to knob, knob 48, 8 px to the label, 9 px from label to pad bottom (7 px under a
  focused plate).
- In code terms: band top = R - 2U - FH - 2 PAD + T, band height = FH + 2 PAD, pad bottom = R + 3U, title inset
  U/4. No new rounded constants; q(3) disappears from the title.

Coordinates, synth page (x ranges inclusive of the first pixel, exclusive of the last):

| Row | Pad y | Band y | Pads x |
|---|---|---|---|
| 0 | 182..272 | 182..193 | OSC 1 40..280, OSC 2 296..536, MIXER 552..1048 |
| 1 | 310..400 | 310..321 | FILTER 40..344, VOICE LFO 360..472, ENV 1 552..792, LFO 1 808..984 |
| 2 | 438..528 | 438..449 | ENV 2 40..280, LFO 2 296..472, ENV 3 552..792, LFO 3 808..984, OUT 1000..1048 |
| 3 | 566..656 | 566..577 | PART SETUP 40..536, PAGE 552..792, SETUP 808..920, PROGRAM 936..1048 |

Between pads: 16 px of bare plate across, 38 px down. The break between modules is no longer a hole in a line; it
is a 16 x 90 px channel between two lighter areas, closed at the top by two band ends.

Why this and not lines:
- It is the user's outline in area form: each module is one closed shape. There are no walls to double, to centre
  in an even gutter, to fuse with white plates, or to lose at 0.75x.
- It uses existing inks and the existing plate shape (the band is a key plate in grey). Windows (display, lists)
  stay darker than the plate with a bevel; modules are lighter than the plate and flat. Two kinds of surface, not
  four kinds of frame.
- The knob and key sprites carry a black outline and a black drop shadow (make_sprites.js, ink 1) that barely show
  on a #0a0b0d plate. On a #1c1f23 pad they show. That is the cheapest available answer to "dreary", with the art
  untouched.
- If the user still wants a drawn outline after seeing it: one 1 px line in ink 6 on the pad's own edge, inside
  it. Grey, so it cannot fuse with a white plate; 16 px from its neighbour, not 8. Optional, not part of the
  proposal.

### Fixed top block

- PART: band 40..216 at y 38..49, pad down to y 144. The display stays as it is.
- Logo, SIZE, DATA, VIEW: unchanged. The rule under the logo belongs to the logo, which the user likes; this is the
  one declared exception to "every title is a band".

### Other pages (same band, pad and centre line; no control gets a new size)

- MOD today: three bands 40..920 and LIST / HALF at 936..1048 keep working unchanged. If it becomes a table, the
  centre line gives its shape: slots 1-7 in the left half (40..536), 8-14 in the right half (552..1048), each a pad
  with a band. Mod list window: set its sides to 40..920 (r03-6) so it stops touching the pads at 936.
- SEQ: the 16-step rows are one pad each, 40..1048 (declared exception). On the arpeggiator half, ARPEGGIATOR moves
  from columns 4-8 to 3-7, so LENGTH (0-2) plus ARPEGGIATOR fill the left half exactly.
- MULTI: the right-hand sections move from column 7 to 8 (8-13), so with VOICES (14-15) the right half is exactly
  full; columns 6-7 are the spare cells.
- LIBRARY: the list window top (310) already equals row 1's band top; set its bottom to row 2's pad bottom (528).
  ACTIONS (13-15) gets pads on rows 1 and 2 with those same edges; INIT / RESCAN get a band (r03-8).
- OPTIONS: once 0.75X and FIT exist, SIZE has five keys: THEME 0-1, column 2 empty, SIZE 3-7 fills the left half
  exactly; OVERSAMPLING 8-9, SMR4 JUMPER 11-12.
- EXTRAS: MASTER 0, SET ALL 2-4, ADDITIONS 0-9 as today (row of like keys).
- Sparse pages: content packs from the top left by half-rows; an unused half-row or row stays bare plate, no pad.
  The only fix for the emptiness that does not invent content is to merge OPTIONS (one row) and EXTRAS (two rows)
  into one three-row page. That is not zero-risk (F5: the test at editor_snapshot.cpp:130-134, the page count, one
  SETUP key freed) and needs the user's yes; it is not part of the minimal change.

### At 1.5x, 2x and 0.75x

- 1.5x: unit 24, pads from column centre -36 to +36, channel 24, band 16 px high (font 10 + 2 x 3), pad bottom
  R + 72. Every value exact.
- 2x: the 1x picture doubled. Exact.
- 0.75x (816 x 504): unit 12, column centres 48 + 48c, rows 168 + 96r, pads from column centre -18 to +18, channel
  12 across, pad R - 32 to R + 36. Band 9 px (5 px font + 2 x 2) with a 4 x 5 title: OUT is 14 px in a 36 px pad,
  VOICE LFO 44 px in 84 px, the longest title (OVERSAMPLING) 59 px in 84 px. Nothing in the marking is thinner than
  9 px, so it survives even a shrunk picture. The module shapes read without reading any text; the 7-letter knob
  labels (34 px in a 48 px pitch) are as legible as they are in any other proposal.
- Width: the proposal keeps 1088. It fits the 1024 screen only at 0.75x or fit-to-screen. For 1024 at 1x see F4:
  with 8 px margins (column centres 32 + 64c) these same pads run 8..1016, and the four corner screws must go.

### Size of the change

`head` and `section` (lines 424-442): two fills and the title. Lines 913 and 926 on the synth page; one column
number each on MULTI and the arpeggiator half; the mod list's two x values. No hit area, proxy, name, row
position or test changes. The pad must be painted before the controls of its module: `section` is called first
everywhere I read (926, 1097, 1108, 1134), but that now has to be a rule.

## 3. What would break this proposal

1. Ink 4 on ink 2 is a contrast of about 1.2 to 1. On a poor monitor the pads may vanish and only the bands remain
   (still a stronger mark than today's rule, but not an outline). The fallback is the optional grey edge line.
2. Not rendered. The focused white plate on a pad, the unlit LED on a pad and the key shadow on a pad are
   unverified; make_sprites.js writes plate ink into one sprite on purpose (line 207, the logo mark), so each
   sprite should be checked for plate-coloured pixels before it is put on a lighter ground.
3. The bottom-middle screw (536..552, 648..664) exactly fills the channel between the PART SETUP and PAGE pads,
   which end at 656: it touches both. Either lift all rows by half a unit (r03-1, never done; pads then end at
   648 and the top and bottom margins become 30 and 24 instead of 38 and 16) or drop the two middle screws.
4. The centre channel is 16 px wide in rows 0 and 3 and 80 px in rows 1 and 2 (column 7 empty). It is declared,
   but someone may still read two widths as a fault. VOICE LFO still stacks one column out of step over LFO 2
   (r17-3); this proposal does not fix it.
5. Four grey bands up to 496 px wide may read as table headers rather than module titles, especially MIXER and
   PART SETUP side by side on rows 0 and 3.
6. It gives the user areas, not the lines they named. If "outlined" was meant literally, the optional edge line is
   needed, and F2's plate collisions must be rechecked for it.
7. It does not make 1x fit 1024 and does not fill sparse pages; it only stops a relayout from breaking what works.
8. The pixel theme keeps its own module marking, so the two themes will mark modules differently until its owner
   decides.
