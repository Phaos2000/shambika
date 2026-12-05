# Control types and knob feel: final specification (M66, M61)

Date: 2026-11-29. Status: proposal only; no code was changed. This is the single source of truth. It replaces the earlier draft and its correction lists. How it was reached (three adversarial rounds, 23 Opus reviews) is in part 9.

## 1. Requests and rulings

- M66: "i really dislike the readout mouse scroll interaction. we need coherence and distinction between buttons, drop downs, knobs, etc. mod source / dest; arp params like divider, direction, keys, etc; voice params like filter, output, etc, should be neat and tidy buttons if 3 or less toggles or dropdowns if 4 or more. put this up for adversarial intensive review."
- M61: "lfo rate and other stepped knobs should go slower on stepped selections, but smoother on free selection (like non-sync in lfo)."
- Reading: "keys" = the arpeggiator MODE value "keys"; "filter" on the voice = FILTER CARD (Multi page); filter MODE on the Synth page is treated the same way.

The user's rulings (2026-11-29, via the Review window):

| Decision | Ruling |
|---|---|
| D1 | A: the rule covers both themes. Cost, stated in full: the hardware panel built this month is reworked (chips, number cells, the VOICES table re-laid as one row per setting); the cursor and DATA knob keep working on every control. |
| D2 | The wheel may step a closed drop-down that visibly looks like one. Plain text never reacts to the wheel. |
| D4 | A: numbers with a few values stay knobs; the 3 / 4 rule applies to choices only (part 2.1 says exactly what a choice is). |
| D3 | Open (part 6). |

## 2. Control types

### 2.1 Which type a value gets

- **Knob:** a value shown as a plain number or a note, where a higher value means more of one thing (level, time, octave, count, note, BPM, free LFO rate).
- **Choice:** a value shown as a label from a fixed list (words, fractions such as 1/8, "all", "off"), or a number that names a thing rather than measures it (MIDI channel, voice part). A choice with 2-3 values is a **button group**; with 4 or more, a **drop-down**. A plain off/on is always one **toggle**. A list with partly ordered runs (SUB, LFO SHAPE, POLE MIX, MOD SOURCE) is still a choice.
- **Key:** an action, not a value (EDIT, LOAD, INIT, SAVE, CHOOSE).
- **Counting:** the choices one control shows. One stored value may be shown as two controls only where the hardware has two parts (the SMR4 card and its jumper). A list is never split to stay under 4. Choices drawn struck through still count.
- **Unusable:** a choice that cannot be used is drawn struck through (BP and HP on an SMR4 card). A whole control that cannot be used is greyed in the hardware theme and hidden in the pixel theme (the 4P settings on a non-4P card).
- **Outside the rule (not values):** page keys, PART 1-6, PROGRAM < >, the Mod page 1-8 / 9-14 keys, the INIT popup, the colour picker, the Library and Save dialogs (text fields, tags, lists).
- **No hidden controls:** every value that changes looks like one of the types below. Plain text never reacts to drag or wheel.

### 2.2 The types, per theme

The knob has three drawings with one feel; choices have two.

| Type | Pixel theme (640 x 400) | Hardware theme (60 x 120 cells, 24 px table lines) | Click | Drag | Wheel |
|---|---|---|---|---|---|
| Knob (dial) | as now, 38 px pitch | as now, 48 px dial | - | knob feel (part 3) | wheel rule (part 3) |
| Knob as number cell | - | a table cell with a grey up-and-down mark 7 x 9 at its right edge (5 x 7 at 0.75x); text area 6 characters | selects | knob feel | wheel rule |
| Knob as bar | key ranges, mod AMOUNT row, step velocity | key ranges, mod AMOUNT | - | knob feel, by movement, never by pointer position | wheel rule |
| Button group / toggle | a 36 x 36 well holding three 12 px lines, the lit line inverted; click area the full third of the well | 48 x 16 chips, 4 px gaps, lit = inverted; inside a 60 px table cell a pair uses two **half chips** 22 x 16 (22 + 4 + 22 = one chip) | picks | none | none |
| Drop-down | a 36 x 36 well: value on line one (declared 5-character short names), down-arrow on line two | in a table: the cell itself plus a grey down-arrow 7 x 4 (5 x 3 at 0.75x); outside tables: a 48 x 16 chip with the arrow | opens the list panel | none | one choice per notch while closed (D2) |
| Key | as now | as now | acts | none | none |

The bar is used only where a value is drawn against a shared axis. A bar's number is its readout and lies inside its click area, so dragging the number drags the bar.

### 2.3 The list panel (every drop-down)

- One fixed panel inside the editor, never a separate desktop window. It is generalised from the existing mod-matrix list (`openListFor` in the hardware theme, `drawModList` in the pixel theme). The pixel panel is 138 px tall, with 8 lines a column and up to 7 columns (56 names).
- Long lists are grouped:
  - OSC SHAPE by family: classic, digital and wavetable, noise and fuzz, YAM.
  - LFO SHAPE: basic, wavetable.
  - MOD SOURCE as today.
- Arp RHYTHM lines show their x/. picture.
- Up and Down move the highlight without changing the sound. Enter or a click picks the line, in one host gesture. Escape or a click outside closes the list.
- A closed drop-down steps one choice per wheel notch and stops at the ends. A burst of notches is one host undo step (part 7).

### 2.4 Keyboard and DATA (both themes)

The arrow keys move the cursor to any control. With any list closed, DATA, + and - step the control under the cursor. Enter opens a drop-down; inside it, Up and Down move and Enter picks. In the hardware theme the cursor becomes a 1 px outline round the cell, so it is never mistaken for a lit chip (today it is an inverted bar).

## 3. Knob feel (M61)

Distances are in editor pixels and are never multiplied by the size setting. The drag adds up movement as it happens: it does not use the start value plus the total distance. It is clamped at each end, so reversing at an end acts at once. With a real mouse the pointer is hidden during a drag and travel is endless; on release the view puts the pointer back on the knob (`setScreenPosition`). Pen and touch are excluded; remote desktop cannot be detected.

| Knob kind | Drag | Hold band | Shift | Wheel per notch |
|---|---|---|---|---|
| Up to 18 values (OCT, arp OCTAVE, UNISON, LATCH) | 14 px per value (17 steps = 238 px) | the value changes 2 px past a border and changes back 2 px before it | nothing | 1 |
| Oscillator RANGE (49, stepped today) | 10 px per value, its distance today (480 px) | as above | nothing | 1 |
| More than 18 values (0-127, 0-63, CRUSH 0-31, LENGTH 1-32, BPM) | 250 px for the full range | the smaller of 2 px and a quarter of a value; none below 8 px per value | new movement 5 times finer, but never slower than 14 px per value | k = max(1, round((values - 1) / 32)), moving to the next multiple of k; Shift gives 1 |
| LFO RATE, if D3 = A | synced 0-14: 14 px per division (210 px); a 10 px gap; free 15-142: 250 px. 470 px in all. | as the matching row | nothing in the synced zone; as above in the free zone | synced 1; free 4 (k for 128 values). The wheel stops at the border until a 300 ms pause. |

- Step borders sit half a value from the start point, then every value.
- Double-click resets to the default.
- Today, stepped knobs move 10 px per value and the pixel theme's fine mode is x4. Under this table no stepped selection moves faster than today, and every free range moves smoothly. Both themes use the same figures.

## 4. Final inventory

The table gives the control in each theme. "Same" means the same type in both themes, at that theme's size.

**Synth page**

| Section | Parameter | Values | Control |
|---|---|---|---|
| OSC 1, 2 | SHAPE | 45 names | drop-down |
| | PARAM, TUNE | 0-127, -64..64 | knob |
| | RANGE | -24..24 (49) | knob, 10 px per value |
| MIXER | BALANCE, AMOUNT, SUB LVL, NOISE, FUZZ, CRUSH | 0-63, 0-31 | knob |
| | XMOD | 6 names | drop-down |
| | SUB shape | 11 | drop-down |
| FILTER | CUTOFF, RESO, ENV 2, LFO 2 | 0-127 / 0-63 | knob |
| | MODE | lp, bp, hp | 3 buttons; on an SMR4 card LP lit, BP and HP struck through |
| ENV 1-3 | A, D, S, R | 0-127 | knob |
| LFO 1-3 | SHAPE | 20 | drop-down |
| | RATE | 15 divisions + free 0-127 | D3 |
| | TRIG | 3 | 3 buttons |
| VOICE LFO | SHAPE | 4 | drop-down (fit to check, part 7) |
| | RATE | 0-127 | knob |
| PART (pixel) | VOICE | 4 | drop-down |
| | LEGATO | off/on | toggle |
| | VOLUME, PAN, GLIDE, TUNE, SPREAD | numbers | knob |
| | OCT | -2..2 | knob, 14 px per value |
| OUT | GAIN | -24..12 dB | knob |

**Mod page**

| Section | Parameter | Values | Control |
|---|---|---|---|
| Matrix, 14 rows | SOURCE | 25 | drop-down (grouped list, as today) |
| | DEST | 20 (19 without the PAN MOD extra) | drop-down |
| | AMOUNT | -63..63 | bar; the number is its readout. The hardware cell loses its separate up/down drag. |
| SLOT box | SOURCE, DEST | as above | drop-down (today knobs: a choice drawn as a knob) |
| | AMOUNT | as above | knob, kept |
| MODIFIER 1-4 | IN 1, IN 2 | 31 | drop-down |
| | OP | 11 | drop-down |

**Seq page**

| Section | Parameter | Values | Control |
|---|---|---|---|
| ARPEGGIATOR | MODE | keys, arpeggio, pattern | 3 buttons (hardware: a 180 px column, three 48 px chips with 12 px margins) |
| | DIRECTION | 6 | drop-down |
| | OCTAVE | 1-4 | knob (hardware: a 60 px number cell); 180 + 120 + 60 + 120 + 120 = 600 px, the box's 10 columns |
| | RHYTHM / PATTERN | 22 | drop-down with the x/. pictures |
| | DIVIDER | 15 divisions | drop-down (labels such as 1/8 are choices) |
| LENGTH | SEQ 1, SEQ 2, PATT | 1-32 | knob / number cell |
| CLOCK | BPM | 40-240 | knob / number cell |
| SCALE | RAGA | 32 | drop-down |
| SEQ 1, 2 | 16 steps | 0-255 | knob |
| PATTERN | note per step | 0-127 | knob |
| | velocity per step | 0-127 | bar. Pixel click area: the full step column beside the note knob; the wheel on the note name goes. |
| | gate | rest, note, tie | D5 |

**Multi page**

| Section | Parameter | Values | Control |
|---|---|---|---|
| Voice 1-6 | PART | off, 1-6 | drop-down |
| | FILTER CARD | SVF, 4P, SMR4 | 3 buttons |
| | POLE MIX (4P) | 15 | drop-down; hardware greyed, pixel hidden unless 4P with the 4P MODES extra on |
| | FLAVOUR (4P) | 4 | drop-down, as above |
| | JUMPER (SMR4) | 4-pole, 2-pole | 2 buttons, shown as 24 / 12 (dB per octave); greyed / hidden unless SMR4 |
| | OUTPUT | main, own | 2 buttons, shown as MIX / OWN |
| | EDIT | action | key |
| Allocation | MODE | 3 | 3 buttons |
| | UNISON | 1-6 | knob / number cell |
| Part 1-6 | MIDI CHANNEL | all, 1-16 | drop-down (the number names a channel) |
| | KEY LOW, KEY HIGH | notes | number cell (hardware) / knob (pixel); the hardware key-range bars stay as today and drag by movement |
| Clock (hardware) | GROOVE | 6 | drop-down |
| | AMOUNT | 0-127 | number cell |
| | LATCH | 0-8 | number cell, 14 px per value |

The FILTER CARD buttons and the JUMPER pair both write the one stored card setting (4 values: SVF, 4P, SMR4, SMR4 2-pole) in one host gesture.

Multi layouts:

- **Hardware VOICES table, one row per setting.** Voices stay as the six columns. Rows, in this order:
  - header, PART, OUTPUT;
  - the card rows SVF, 4P, SMR4, kept together;
  - POLE MIX, FLAVOUR, JUMPER.
  That is 9 lines of 24 px = 216 px of the box's 218 px. The table caption moves to the status line.
- **Pixel voice card, on a new grid** (card x..x+98, y 112..218):
  - The display shrinks to 124-146, two lines (part and patch); the card line goes, because the well shows it.
  - Button row 148-166: EDIT, MIX, OWN, 30 px each with 2 px gaps. The two LEDs move to the display's right end.
  - Wells row 168-204 on the 38 px pitch: the PART drop-down at x+3..x+39 and the FILTER CARD buttons at x+41..x+77.
  - Right column x+79..x+95: a 16 x 36 CARD SETTINGS key with a down-arrow. It is lit on 4P (with 4P MODES on) and on SMR4, and greyed on SVF. It opens the list panel with POLE MIX and FLAVOUR, or the JUMPER pair.
  - Labels PART and CARD sit on the 206 band.

**Extras and Options**

| Page | Control | Values | Control |
|---|---|---|---|
| Extras | master and each extra | off/on | toggle; the pixel rows stop turning like a knob |
| Extras | SET ALL, SAVE AS DEFAULT | actions | keys |
| Options | THEME | 2 | 2 buttons |
| Options | SIZE | 4 | D6 |
| Options | OVERSAMPLING | 2X, 4X | 2 buttons |
| Options | SMR4 JUMPER (all) | 2 | 2 buttons |
| Options (pixel) | COLOURS | actions | CHOOSE key (opens the picker) and DEFAULT key, greyed while the colours are already the defaults |
| Options (pixel) | VOICES split, CARDS for all voices | as today | buttons by the same count rule |

## 5. Declared exceptions

Only the two in D5 and D6, both put to the user. Nothing else breaks the 3 / 4 rule.

## 6. Open decisions

**Decision 3. LFO RATE: one knob or two controls?** Votes over all rounds: 4 for A, 3 for B.
- A (recommended). One knob with two feels, as M61 describes it.
  - Synced divisions click past slowly; free rates move smoothly.
  - A tick on the ring and the readout ("SYNC 1/8" / "FREE 60") mark the border.
  - The wheel stops at the border until a 300 ms pause, so one trackpad flick cannot jump across.
  - Costs: four special mechanisms (slow first tenth of the arc, tick, readout prefix, wheel pause). A full sweep is 470 px (endless mouse travel covers it). The same 15 divisions are knob steps here but a drop-down for arp DIVIDER.
- B. A SYNC / FREE button pair beside each LFO's rate. SYNC shows the divisions as a drop-down, the same as DIVIDER; FREE shows a smooth knob. There is no border logic, and the stored value is the same, so presets are unaffected.
  - Costs: one more control on every LFO. Switching zones has to pick the nearest equivalent value in the other zone.

**Decision 5. Pattern GATE (rest, note, tie on 16 steps).** Three states should be three buttons by your rule, and 48 buttons would bury the pattern.
- A (recommended). One cycling key per step with its LED (off, green, orange), declared as the one exception to your rule.
- B. A REST / NOTE / TIE button group above the lane picks what to paint; a click on a step key paints it. This follows your rule but costs a click to switch. Added after round 3; not reviewed.

Either way the key writes gate and tie together:
- It opens both gestures, sets both values, then ends both. Most hosts show one undo step; some VST3 hosts list two.
- Gate off with tie on (only an old preset can hold it) is a silent rest, as the engine plays it (`engine\part.cc:466`). It shows as rest, and a click on it sets note and clears the tie.

**Decision 6. Options SIZE (four window sizes).** By your rule, 4 values make a drop-down. Under D4 A the sizes are numbers, which would make them a knob. Neither suits: changing the size resizes the window the control sits in.
- A (recommended). Four buttons, declared as an exception. A size that does not fit the screen is struck through. The control is never previewed, wheeled or dragged.
- B. A drop-down, as your rule says. The list closes before the window resizes, and the wheel does nothing on it.

**Decision UA-017. Drag dead zone (user decision, 2026-11-29: A).** Every dragged control in both themes ignores the first 3 px of movement before any value changes, so a selecting click with hand jitter never edits. A reset by double-click mid-drag opens a new dead zone. Implemented as `kDeadPixels` in `plugin\source\KnobFeel.h`; all the part 3 figures above count from the end of the dead zone.

## 7. Build order and risks

Nothing here changes a parameter's id, range or value count, so presets and automation are safe. Both themes paint their own controls, so each type is built twice.

1. **Drag and wheel rules first,** as plain functions with assertion tests. They go in a new JUCE console test like `ambika_preset_test` (`CMakeLists.txt:319`); the plain engine test cannot include `PageModel.h`. The LFO RATE zones are built only if D3 = A.
2. **Button groups, toggles, number cells and bars.** Each hidden wheel or drag goes in the same step that adds its visible replacement.
3. **The list panel for every drop-down,** and the wheel on a closed drop-down.
4. **Keyboard, DATA and the outline cursor.**

Rules for the build:
- **Wheel bursts:** one gesture stays open until 300 ms after the last notch. It ends at once when another control is touched, a drag or list starts, or either view is destroyed (theme switch, editor close).
- **Momentum:** trackpad momentum is filtered on macOS only; JUCE sets `isInertial` nowhere else.
- **Snapshots:** `plugin\tests\editor_snapshot.cpp` only writes pictures, so each step adds pictures with a list open at every size, checked by eye. That includes 0.75x for the 18 px VOICES rows.

Risks to measure in step 2:
- the VOICES table has 2 px to spare;
- the pixel voice card re-grid;
- the pixel VOICE LFO box has a 35 px pitch, under the 36 px well;
- the pixel MIDI CHANNEL drop-down's place in the part rows has not been measured.

Host automation sees LFO RATE as one 0-142 line; stated, not changed.

Existing bugs found on the way (separate fixes):
- The hardware VOICES cell cuts "smr4 2-pole" to "SMR4 2-P".
- `~HardwarePanelView` is `= default` and leaves open drag and DATA gestures unended (`HardwarePanelView.cpp:221`).

## 8. Optional, not requested

Kept apart so the requested work is not buried.

- **Live preview in the open list** (Up/Down or the wheel plays the highlighted line). If wanted, it must go through a processor-owned override:
  - one atomic parameter index and value, read by `applyParameters` in place of the stored value, with that parameter's applied cache reset when the override is set and when it is cleared;
  - the host, the saved state and the other views keep the stored value;
  - Enter or a click commits one value in one gesture;
  - Escape, closing the list, a theme switch or closing the editor clears the override;
  - a change from outside (automation, preset load, undo) cancels the preview;
  - a session saved mid-preview saves the old value.
  A direct write from the editor would race the audio thread and stay after Escape. Never on hover.
- **A stop at 0:** a 10 px hold on smooth knobs whose range crosses 0 (mod AMOUNT, fine TUNE, PAN).
- **Right-click** on any control opens the host's parameter menu, with "Set to default" added.
- **Screen-reader roles:** combo box, radio buttons and toggle, with steps matching the real value count.
- **Shift-click on a card chip** sets all six voices (VST3 hosts may show six undo steps).
- **Typed value entry.**
- **Sideways scroll** treated the same in both themes.
- **Parity:** the pixel theme lacks GROOVE, AMOUNT and LATCH; the hardware Options lack VOICES, CARDS and COLOURS. Part 4 already gives each its control type, so this parity item needs no new decision.

Decided without asking, say if you want otherwise:
- The wheel does nothing on buttons and toggles, because every choice is already visible and a click picks it.
- The pixel and hardware SLOT AMOUNT knobs and the hardware key-range bars are kept, because removing them was not asked for.

## 9. Appendix: how this was reached

**Today.**
- Stepped knobs (named lists up to 64, numbers up to 8, any range) move 10 px per value, scaled with the window size, with no hold band. The drag uses the start value plus the total distance (`PageModel.h:23-31`).
- Smooth knobs: the hardware theme uses 200 px for the full range with Shift x0.2; the pixel theme uses `clamp(1.5, 12, 200 / values)` px with Shift x4.
- The wheel moves one value per notch, at most 8 per event.
- The readouts the user dislikes, all text that turns under drag or wheel:
  - pixel voice card card, 4P mode and flavour, jumper text and MIDI channel;
  - wheel on the pattern note name;
  - every hardware table cell: mod matrix, modifiers, arp, lengths, BPM, RAGA, the VOICES and PARTS tables.

**Firmware and JUCE facts.**
- The Ambika encoder gives one value per click with no acceleration, and can drop clicks on very fast turns (`avrlib\devices\rotary_encoder.h`).
- The pots map linearly, so on the real unit the 15 synced LFO divisions take the first tenth of the pot. They are read with a hysteresis band (`pot_scanner.h`). Pick-up is a user setting (`system_settings.snap`).
- JUCE's Slider defaults to 250 px for the full range. Its generic editor gives booleans toggles, two-step values a button pair, named lists a combo box and everything else a slider.

**Rounds.** Notes are in `C:\Users\<user>\AppData\Local\Claude-Data\<id>\side-session-notes\local_ea327779-a4e2-4876-aa94-07fe8619c5e7\`.

1. **Ten reviewers** (`ctr-review-*.md`) found:
   - the wrong pixel sizes, which led to the well;
   - the hardware chip size;
   - the double-ruled tables;
   - that FILTER CARD may not be an exception;
   - the absolute drag;
   - that the screen is too short for long sweeps;
   - that the open list must stay inside the editor;
   - fact corrections: MOD SOURCE 25, LENGTH 1-32, LATCH 9 values, the 4-value card setting.
2. **Five council judges** (`ctr-council-*.md`) set:
   - that stepped knobs never get faster;
   - the number cell;
   - the classification test;
   - the pixel FILTER CARD well;
   - the VOICES rows;
   - automation-safe preview;
   - drag rules first.
   Votes: D1 5-0 A, D3 3-2 A, D4 5-0 A.
3. **Eight attackers** on the council's verdicts (`ctr-round3-*.md`):
   - **Feel:** knobs are classed by value count; Ctrl dropped; the hold band scales with step size; stepped knobs move 1 value per wheel notch; the default-value stop becomes an optional 0 stop.
   - **Classification:** a choice is a label or an identifying number, so the DIVIDER exception goes.
   - **Fit:** the pixel card re-grid, half chips, the outline cursor, 7 x 4 / 7 x 9 marks.
   - **Consistency:** the KEY bars appear for at most 2 parts, so the number cells stay; SIZE becomes D6; the GATE gestures overlap.
   - **Build:** the processor-owned preview override, the test target, wheel-gesture endings, pointer return.
   - **Exceptions:** cut to GATE, which became D5.
   - **Votes:** D1 and D3 reworded to state their costs.
   - **The user's words:** this one-document rewrite, no unasked removals, live preview and the 0 stop moved to part 8.
