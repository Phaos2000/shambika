# r1-03: grouping and signal flow (hardware theme, synth page)

Reviewer 03 of 10. Read-only on plugin\; nothing built, nothing committed. All pixel numbers are at 1x and come from
the geometry in D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.h lines 66-67
(column centre = (4 + 4c) x 16, row centre = (14 + 8r) x 16) and the section rule in
D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp lines 439-442 (rule from column centre - 24 to
column centre + 24). Picture: D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png.

## What each module really is (from the engine, not the panel)

| Module | What it does | Evidence |
|---|---|---|
| OSC 1, OSC 2, MIXER | The sound source: two oscillators, then balance, cross-modulation, sub oscillator, noise, fuzz, crush | synthPage, HardwarePanelView.cpp:898-905 |
| FILTER | Cutoff is always moved by ENV 2 and LFO 2; that is wired in, not a routing choice. The knobs labelled ENV 2 and LFO 2 are the two amounts | D:\000 software projects\eureka-vst\plugin\engine\voice_card.cc:316-322; parameters.cc:241-243 |
| Amplifier | Has no knobs on this page. Its level is VOLUME in PART SETUP (row 3) times whatever the modulation list sends to it; in the starting patch that is ENV 3 (amount 63) and velocity (16) | voice_card.cc:241, 300-312; D:\000 software projects\eureka-vst\plugin\engine\parameters.cc:50-51 |
| ENV 1 | Free. Starting patch sends it to the oscillator PARAM knobs at amount 0 | parameters.cc:39-40 |
| ENV n + LFO n | One stored record of 8 values per pair, and the LFO's SYNC knob ties the two together (the LFO restarts the envelope, or a note restarts the LFO) | parameters.cc:105, 246-264; D:\000 software projects\eureka-vst\plugin\engine\part.cc:726-771 |
| VOICE LFO | A fourth LFO, one per voice, two knobs. Starting patch: vibrato on the mod wheel (amount 16) and cutoff at amount 0. Nothing ties it to the filter | parameters.cc:46, 53, 266-269; voice_card.cc:189-198 |
| OUT GAIN | The whole plug-in's output level, not part of the selected part | HardwarePanelView.cpp:927 uses `parameter (kOutputGainId)`; every other knob on the page is a part parameter |

On the real instrument the knob pages are: oscillators and mixer on one switch; filter on the next; ENV/LFO and
VOICE LFO together on the third (D:\000 software projects\eureka-vst\controller\ui.cc:44-158, the page table: both
have group 2). So Ambika itself files VOICE LFO with the envelopes and LFOs, not with the filter.

## 1. Findings, ranked

**F1 (high). The knob spacing is regular; the module boundaries are not, and that is what reads as "weird spacing".**
Every knob is on the 64 px pitch. But the breaks between modules fall at six different x positions over three rows:
280/296 (rows 0, 2), 344/360 (row 1), 472/488 (rows 1, 2), 536/552 (row 0), 744/760 (rows 1, 2), 920/936 (row 2).
The only vertical edge all three rows share is the left margin at x 40; the right edge 1048 is reached by rows 0 and 2
but row 1 stops at 920. Module widths on rows 1 and 2 run 304, 112, 240, 176 and 240, 176, 240, 176, 112. Nothing
stacks into a column of modules, so the eye finds no vertical structure. Source: HardwarePanelView.cpp:898-927.

**F2 (high). Three identical ENV/LFO pairs are placed by a special case.** Line 913:
`const int col = n == 2 ? 0 : 7, r = n == 1 ? 1 : 2;`. Pair 1 is at x 488..920 on row 1 (y 352), pair 2 at 40..472
on row 2 (y 480), pair 3 at 488..920 on row 2. The ATTACK knobs are at x 512, 64, 512. Reading in row order gives
FILTER, VOICE LFO, ENV 1, LFO 1, then back 448 px left and 128 px down for ENV 2, LFO 2, then ENV 3, LFO 3. Like knobs
line up for pairs 1 and 3 only. Three things of one kind need one rule; here the code needs two exceptions.

**F3 (high). Position says the wrong thing about function.** ENV 1, the envelope with no fixed job, sits on the
filter's row, 16 px after VOICE LFO (488 after 472). ENV 3, the amplifier's envelope in the starting patch, sits in the
middle of row 2 (488..744) next to nothing about level. The global OUT GAIN (936..984) is the only "level" control
near it and is not what ENV 3 drives. To be fair to the present layout: ENV 2 under FILTER is a real, deliberate
link (ENV 2 RELEASE at x 256 is directly under the filter's ENV 2 amount at x 256, LFO 2 SHAPE at 320 under the
filter's LFO 2 amount). It is the only such link on the page, and it is the reason for F2.

**F4 (medium). The signal path does not read as a path.** OSC 1, OSC 2, MIXER fill row 0 from 40 to 1048. The next
stage, FILTER, is back at x 40 on row 1. The last stage on the page, OUT, is at 936 on row 2: 592 px right of the
filter's end and a row down, with five modulation modules in between. The part's VOLUME and PAN (row 3, x 192 and
256) are below ENV 2, not below the filter.

**F5 (medium). VOICE LFO is filed in the wrong place for a wrong reason.** It sits at 360..472 between FILTER and
ENV 1. The pixel theme says why: "VOICE LFO follows FILTER, as on the hardware"
(D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp:889). The hardware does not do that (page
table above). Side effect, already measured as R17-3: its SHAPE and RATE (x 384, 448) stand over LFO 2's RATE and
SYNC, one column out of step.

**F6 (medium). Three empty cells and one over-wide rule, none declared.** 45 knobs in 48 cells. Row 1 columns 14-15
are empty (nothing between x 920 and 1048). On row 2 the OUT rule runs 936..1048 over one knob that ends at 984
(64 px of rule over nothing; line 926 is still `section (gr, "OUT", 14, 2, 2)`, although
D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md lists H4 as fixed).

**F7 (medium). The two themes disagree about OUT GAIN.** The pixel theme has it in the fixed header
(D:\000 software projects\eureka-vst\docs\review\panel-layout\current\snaps\synth-1x.png, top right); the hardware
theme has it inside the per-part page. The pixel theme is right about what it is.

**F8 (low). A module break is no stronger than a knob gap.** The break in the rule is 16 px, the same as the gap
between two knob sprites, and it is marked only by 16 x 1 px of missing line. This is why outlining helps (below).

### Why the earlier rounds left this incoherent

D:\000 software projects\eureka-vst\docs\review\eurythmy\r03-grid-hardware.md, r04-grouping.md and r17-hw-synth.md
took the placement of modules as given and repaired things inside it: one rule split in two (R17-2), a rule width
(H4), a comment to declare an offset (R17-3). r17 even concluded "there is no clean move on the 16-column grid".
That is true only if FILTER stays at columns 0-4 of row 1 and ENV 1 stays over ENV 3. Nobody asked whether the order
of modules was right, so every fix made a part tidier and left the whole as it was. Outlining the present placement
would have the same result: twelve neat boxes around F1-F5.

## 2. Proposal

### Grid (unchanged)

Unit 16 px. Panel 68 x 42 units = 1088 x 672. 16 columns, centres 64 + 64c. Rows at y 224, 352, 480 (page) and 608
(fixed). Side margins 40 px. No knob leaves the grid; the top block and row 3 stay exactly where they are.

Two gaps, declared:
- between two modules of one block: 16 px (as today);
- between two blocks: one empty column, 80 px edge to edge. The MULTI page already does exactly this (VOICE TO PART
  40..408, MIDI CHANNEL 488..856, VOICES 936..1048 in
  D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\multi-1x.png), so it is the panel's
  own idiom, used here on purpose instead of by accident.

### Placement: two blocks

Left block, columns 0-7: the sound, read top to bottom like a channel strip, ending in PART SETUP's VOLUME and PAN.
Right block, columns 9-15: the three ENV/LFO pairs stacked. Column 8 is the one deliberate empty column.
24 + 21 = 45 knobs, 3 empty cells, all three in column 8.

```
col    0    1    2    3    4    5    6    7    8    9   10   11   12   13   14   15
row 0 [OSC 1             ][OSC 2             ]     [ENV 1             ][LFO 1        ]
row 1 [MIXER                                 ]     [ENV 2             ][LFO 2        ]
row 2 [FILTER                 ][OUT][VOICE LFO]    [ENV 3             ][LFO 3        ]
row 3 [PART SETUP                            ][PAGE              ][SETUP   ][PROGRAM ]   (unchanged)
```

| Row (y) | Module | Columns | Outline x (left..right) | Knobs and their x |
|---|---|---|---|---|
| 0 (224) | OSC 1 | 0-3 | 40..280 | SHAPE 64, PARAM 128, RANGE 192, TUNE 256 |
| 0 | OSC 2 | 4-7 | 296..536 | SHAPE 320, PARAM 384, RANGE 448, TUNE 512 |
| 0 | ENV 1 | 9-12 | 616..856 | ATTACK 640, DECAY 704, SUSTAIN 768, RELEASE 832 |
| 0 | LFO 1 | 13-15 | 872..1048 | SHAPE 896, RATE 960, SYNC 1024 |
| 1 (352) | MIXER | 0-7 | 40..536 | BALANCE 64, XMOD 128, AMOUNT 192, SUB 256, SUB LVL 320, NOISE 384, FUZZ 448, CRUSH 512 |
| 1 | ENV 2, LFO 2 | 9-12, 13-15 | 616..856, 872..1048 | as row 0 |
| 2 (480) | FILTER | 0-4 | 40..344 | CUTOFF 64, RESO 128, MODE 192, ENV 2 256, LFO 2 320 |
| 2 | OUT | 5 | 360..408 | GAIN 384 |
| 2 | VOICE LFO | 6-7 | 424..536 | SHAPE 448, RATE 512 |
| 2 | ENV 3, LFO 3 | 9-12, 13-15 | 616..856, 872..1048 | as row 0 |

What this gives:
- Vertical edges shared by all three page rows: 40, 536, 616, 856/872, 1048 (today: 40 only). The left block's
  40..536 is also exactly PART SETUP's 40..536 on row 3, so the sound column runs unbroken through four rows.
- Signal path: OSC 1 and OSC 2, down to MIXER, down to FILTER then OUT, down to VOLUME and PAN in PART SETUP. No
  modulation module interrupts it.
- ATTACK, DECAY, SUSTAIN, RELEASE, SHAPE, RATE, SYNC are each one column of three identical knobs. Seven label
  words, learned once, cover 21 knobs.
- Rows line up with the starting patch at top and bottom: ENV 1 beside the oscillators it is routed to; ENV 3
  (amplifier) on the row nearest VOLUME.
- VOICE LFO is the last module of the left block, next to the gap and level with LFO 3: the nearest place to the
  other modulation sources that the grid allows, and no longer stacked out of step over another LFO.
- OUT is one column wide over one knob (48 px rule, 17 px title). It is at the end of the filter row because that
  is the end of the path. Better end state, if another reviewer re-cuts the top block: move OUT GAIN up there as
  the pixel theme does; column 5 then becomes an empty column, and FILTER (ends 344) and VOICE LFO (starts 424)
  are separated by the same 80 px block gap. The proposal does not depend on that.

Code size of the change, for whoever owns plugin\: lines 898-927 only. The `row()` calls take new column and row
numbers; line 913 becomes `const int col = 9, r = n - 1;`; line 926 becomes `section (gr, "OUT", 5, 1, 2)` with the
knob at column 5.

### How modules are marked: outline each module, mark blocks by the gap

Yes to the user's outline, for the reason in F8, with two conditions: only after the modules are re-placed, and
only one level of frame. Modules get an outline; the two blocks are marked by the 80 px gap, not by a second frame
around frames.

- The outline is today's rule continued round the module: 1 px, the same ink as the rule (`kLegend`), nothing new.
  Left x = first column centre - 24, right x = last column centre + 23 (the rule's present ends), top y = row
  centre - 32 (the present rule, unmoved), bottom y = row centre + 47. So 80 px high (5 units): rows 0-2 at
  192..272, 320..400, 448..528; row 3 at 576..656.
- The title stays where it is, above the top line (text top at row centre - 42). Title to its own box: 3 px. Box
  bottom to the next title: 38 px. So a title cannot be read as belonging to the box above it.
- Inside: 8 px from top line to knob sprite, 8 px from knob to label, 8 px from label to bottom line. Seven-letter
  labels (41 px) clear the side lines by 3 px.
- Between two outlines in a block: 16 px, now drawn as two 80 px lines instead of a 16 px hole in one line.
  Between blocks: 80 px. Ratio 1 to 5.
- Row 3 and every other page use the same outline, so the rule "a titled group is a closed box" holds everywhere.

One collision to settle: the panel screws are 16 x 16 at x 8, 536, 1064 and y 8, 648 (HardwarePanelView.cpp:574-577).
The bottom-middle screw (536..552, 648..664) sits in the gap between PART SETUP and PAGE, and a row-3 box bottom at
y 655 passes within 1 px of it. Either drop the two middle screws (four corner screws remain) or end all boxes at
row centre + 43 (4 px under the labels, 76 px high). I would drop the screws and keep the 5-unit box.

### Other pages

Nothing moves on them; only `synthPage` changes. They should adopt the two declared gaps and the outline. MULTI
already has the block gap. MOD (14 knob columns 40..920, then LIST and HALF at 936..1048 after only 16 px) and
whatever table replaces it should separate the table from its keys by the block gap as well. The pixel theme has
the same F2-F5 faults (ENVELOPE 2 + LFO 2 at the left under FILTER, 1 and 3 at x 282,
PixelFaceplateView.cpp:853-917) and its row 0 already holds 16 knobs, so the same placement by column number can be
carried over by its owner.

### At 0.75x (816 x 504)

Every column, row and box edge above is a multiple of 8, so all land on whole pixels: unit 12, column pitch 48, knob 36, module
gap 12, block gap 60, left block 30..402, right block 462..786. Lines stay 1 px. With the font at about 4 x 5 the
longest labels (7 letters) are about 34 px in a 48 px pitch. The grouping does not rely on reading them: the two
blocks and the three stacked rows are visible as shapes, and the seven ENV/LFO labels repeat in fixed columns.

### If the panel has to be 1024 wide at 1x

This placement uses 15 knob columns plus a gap, and the gap need not be a whole column. With 32 px margins, the left
block at 32..528 (knob centres 56 + 64c), a 32 px block gap, and the right block at 560..992 (centres 584 + 64k),
the page is exactly 1024 wide (64 units) with no change of knob pitch. Not checked: the top block (must lose 64 px)
and row 3 (eight keys would sit in 432 px, a 54 px pitch against plates up to 45 px wide), and the SEQ page.

## 3. What would break this proposal

1. **The filter loses its envelope underneath.** Today ENV 2 is directly below FILTER. Here the filter's ENV 2
   amount is at (256, 480) and the ENV 2 module is at 616..856 on the row above. Only the knob labels "ENV 2" and
   "LFO 2" carry the link. No arrangement on this grid keeps both the signal order and three stacked pairs and puts
   FILTER level with ENV 2 (that would need OSC and MIXER on one row, which takes all 16 columns). If the user
   values that adjacency over the path and the stack, this proposal is the wrong trade.
2. **Row 3 does not share the gap.** The PAGE keys start at column 8 (552), under the empty column (536..616), and
   row 3's breaks at 792/808 and 920/936 do not meet the right block's 856/872. Row 3 has to read as a separate
   fixed band, like the top block. If one set of verticals from top to bottom is wanted, row 3 must be re-cut.
3. **Reading down instead of across.** Someone reading row 0 straight across gets OSC 1, OSC 2, ENV 1, LFO 1. The
   80 px gap and the outlines must be enough to stop the eye. If they are not, the page reads worse than today.
4. **VOICE LFO is still on the sound side** of the gap, 448 px away from the SHAPE and RATE columns of the other
   LFOs, because the right block is exactly full.
5. **OUT is still a global knob in a per-part page** (R04-5 stays open), and as a 48 px box it is the smallest
   module on the panel and may look orphaned.
6. **The left block's rhythm is 2, 1, 3 modules per row**, and MIXER becomes one 496 px box of eight unlike knobs.
7. **Outline clearances are tight**: 3 px between a 7-letter label and the side line, and the knob sprite's own
   48 px width touches the line (the drawn disc looks about 38 px wide in synth-1x.png; not measured). If that is
   too close, the box must grow 4 px each side and the module gap falls to 8 px.
8. **The two themes drift apart** unless the pixel theme takes the same placement.
