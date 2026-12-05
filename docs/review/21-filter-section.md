# 21 - Filter section, PARTS grid, voice part dash, list windows

Feedback on the installed build d339288 (hardware theme). Items M68, M69, M70 and the voice PART "0".

## M68 - marking off the filter section in the VOICES table

The rows SVF, 4P, SMR4, POLE MIX, FLAVOUR and JUMPER all set the voice's filter card. They should read as one group, apart from PART and OUTPUT.

Limits: the box holds 218 px and its 9 lines of 24 px use 216, so there is no room for an extra line. The table already uses kField for the head row and kBody for the selected line, so those shades already have meanings.

| Option | What it looks like | Verdict |
|---|---|---|
| A. A sub-head line "FILTER" above SVF | A full-width kField line, like a group head in a list | No room: it needs a tenth line, and the box holds nine |
| B. A merged row-group head cell, plus a rule above the group | The label column splits for the six rows: a 46 px "FILTER" cell in the head-row shade spans them, the row labels sit beside it, and a frame-ink rule runs across the table above SVF | **Chosen.** It uses no extra height and is the usual table form for grouped rows. Its shade already means "head" in this table. The rule marks where the group starts; the box frame closes it |
| C. A tinted band behind the six rows | A different fill for the group | The table's two fills already mean "head" and "selected line", so a third tint would be read as one of those |
| D. A bracket with vertical text in the margin | A drawn bracket and turned lettering | Not a table form and not used anywhere on the Ambika panel; vertical text is hard to read at 0.75x |
| E. Prefixing the labels ("FLT SVF", "FLT 4P"...) | Text only | Cluttered, it repeats one word six times, and it still shows no boundary |

B is clearly ahead of the others, so the question was not put to the parent.

Pixel theme: the same idea is not applied there. The pixel theme has no VOICES table; it sets the card through its own card-settings window. Raised in the asks file rather than implemented.

## M69 - PARTS rows on the part-column grid

Before, the ALLOCATION chips spanned columns 1-3 as one merged cell, so "PER PART" overflowed its 48 px chip. GROOVE spanned columns 1-2. Both crossed the column rules.

After, there are no merged cells:

- ALLOCATION: one chip per column. PER PART is in column 1, CYCLIC in 2, POLY in 3. Then the "UNISON" label in column 4 and its value in column 5.
- GROOVE: the template drop-down in column 1, AMOUNT in 2, column 3 empty. Then the "LATCH" label in column 4 and its value in column 5.

All table chips are now 52 px: the card chips, the allocation chips, and the half-chip pairs (2 x 24 + 4). A drop-down cell holds 7 characters (SHUFFLE, LIQUID): the arrow sits 4 px from the rule and the text stops 2 px before the arrow.

## Voice PART "0"

A voice on no part now shows "-" in its cell, on the LCD and in the list. The parameter's stored value stays "off" for hosts.

## M70 - every list-opening control

Rule, now in both the hardware drop-down cells and knobs:

- A list of 12 lines or fewer is a real drop-down. It opens right under its cell (over it when there is no room below), at least as wide as the cell, and sized to its longest entry.
- A longer list opens beside its cell, to the right or to the left if there is no room. The current value's line sits level with the cell where the panel allows. Lines run in balanced columns of at most 25. A group head never ends a column.
- No list fills the page any more. Every list fits the panel without scrolling; the largest is 45 OSC shapes plus 5 heads, in 3 columns.

### Hardware theme

| Control | Lines | Before | After |
|---|---|---|---|
| OSC 1/2 SHAPE (knob drop-down) | 45 + 5 heads | Full-width box over rows 1-3 | Beside the cell, 3 columns |
| LFO / mod-env SHAPE drop-downs | 4-8 | Full-width box, almost empty | Under the cell |
| Other knob drop-downs (filter mode, waveforms, etc.) | 2-20 | Full-width box | Under the cell, or beside it when over 12 |
| MOD SOURCE | grouped, about 30 | Full-width box | Beside the cell, columns by group |
| MOD DEST | grouped, about 30 | Full-width box | Beside the cell, columns by group |
| MODIFIER cells | 2-30 | Full-width box | By length, as above |
| ARP cells (pattern, mode, direction...) | 4-15 | Full-width box | By length; the pattern list keeps its X/. pictures |
| VOICES PART | 7 | Full-width box | Under the cell |
| VOICES POLE MIX | 15 | Full-width box | Beside the cell |
| VOICES FLAVOUR | 4 | Full-width box | Under the cell |
| PARTS MIDI CHANNEL | 17 | Full-width box | Beside the cell, "1" level with it |
| GROOVE | 6 | Full-width box, almost empty (the case the user found) | Under the cell |

Snapshots: `D:\000 software projects\eureka-vst\mockups\snapshots\m68\after\hardware\` (groove-list, voice-part-list, channel-list, pole-mix-list, osc-shape-list, mod-list-*, at every size). The before images are in `...\m68\before\`.

### Pixel theme (not yet done; see the asks file)

| Control | Lines | Before | Wanted |
|---|---|---|---|
| Knob drop-downs (36 x 36 hit) | 2-45 | `drawModList`: over rows 0-1, the full 620 px width, up to 7 columns of 8 | Anchored to the knob, by the same rule |
| MOD matrix SOURCE / DEST (90 x 14 hits) | grouped, about 30 | The same full-width window | Beside the cell |
| Slot band | as MOD | The same | As MOD |
| Multi page drop-downs | 2-17 | The same | Under or beside the cell |
| Card settings (POLE MIX, FLAVOUR, JUMPER) | 15 / 4 / 2 | `drawCardSettings`: the full panel | Under or beside the voice's cell |

Neither function has an anchor yet. The pixel view needs to record the clicked hit rectangle in `mouseDown` before `openList`, and then place the window from it as above.

## Round 2 (ui-fixes-2, 2026-11-29)

Fixed from `docs\review\22-ui-attack.md`: both criticals; highs UA-001 to UA-013, UA-015 to UA-023, UA-026 to UA-029, UA-031, UA-036; UA-014 in part (a cut mark on knob drop-downs, no shared abbreviation table yet). M71-M74, M77, M78 and pixel M70 in both themes. M75 review (20 Opus reviewers, reports A01-A20): A15 fixed (SAVE closes an open OPTIONS or EXTRAS panel first).

Decisions taken here:
- UA-017: a 3 px dead zone before any drag changes a value, both themes (user decision, recorded in `20-control-types-review.md` part 6).
- UA-036: LFO waves 5-20 are named from the firmware string table (`controller\resources.h`, STR_RES__SINE to STR_RES_STP2): sine, hrm2, hrm3, hrm5, grg1, grg2, bat1, bat2, spk1, spk2, lsaw, lsqr, rsaw, rsqr, stp1, stp2.
- UA-027: the pixel LCD drops the "sync " / "free " prefix in a 4-character cell; a "/" marks a synced rate, a plain number a free one.
- UA-026: a pattern note whose step gate is off reads "-".
- UA-021: SEQ LENGTH table columns sit on the 60 px column grid. MODIFIERS was already on it (58/60/60/58 is the frame inset).
- UA-023: the selected list line and unlit chips use kLit, so selection reads at a glance.

Not done, owed to a later round: UA-014 shared abbreviation table, UA-024 (0.75x blur, also M75 A19-1), UA-025, UA-030, UA-032, UA-033, UA-034, UA-035, UA-037, UA-038; the medium and low findings; M75 findings other than A15 (reports in `docseviewm75`, summarised in `.inbox\incoming\ui-fixes-2.md`).
