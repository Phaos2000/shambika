# 22 - Adversarial UI review of the installed build (merged report)

## 1. What this is

A hostile review of both Shambika editor themes as installed: the pixel theme (`PixelFaceplateView`) and the hardware theme (`HardwarePanelView`), at the sizes 0.75x, 1x, 1.5x and 2x.

- **Build:** commit d339288 on branch `ambika-parity` (the build the user has installed).
- **Evidence:** source copies of that build (all line numbers below refer to them): `C:\Users\<user>\AppData\Local\Temp\claude\ae98c5086917d5ee\9dadb3cb-7fd1-42f6-9605-4bce059574ed\scratchpad\src\`, and snapshots rendered from it: `D:\000 software projects\eureka-vst\mockups\snapshots\m66\after\hardware\` and `D:\000 software projects\eureka-vst\mockups\snapshots\m66\after\pixel\`. The agreed control rules are in `D:\000 software projects\eureka-vst\docs\review\20-control-types-review.md` (called "the spec" below).
- **Abbreviations used in evidence:** HPV = `HardwarePanelView.cpp`, PFV = `PixelFaceplateView.cpp`; snapshot names are relative to the two snapshot folders above.
- **Method:** 20 attack agents, one angle each (A01 affordance truth, A02 pointer travel, A03 empty and oversized surfaces, A04 hardware grid, A05 pixel grid, A06 duplicate controls, A07 states, A08 contrast, A09 keyboard and closing, A10 gestures, A11 theme parity, A12 firmware faithfulness, A13 labels, A14 readouts, A15 resize, A16 control-type rule, A17 SRN-8 arrow grammar, A18 geometry and eurythmy, A19 hit-testing, A20 state sync). Three verifiers re-checked every claim against the source and snapshots (V1: A01-A07, V2: A08-A13, V3: A14-A20), corrected wording and severity, and marked each confirmed, rejected or unverifiable. This report merges the three verifier tables and removes duplicates across all of them. A merged entry carries the highest verified severity of its sources and lists every source ID.

### Counts

| | Rows |
|---|---|
| Raw findings from the 20 attackers | 535 |
| Confirmed by the verifiers | 418 |
| Rejected by the verifiers | 35 |
| Unverifiable (cited code or snapshot not opened by the verifier) | 82 |
| After reconciling conflicts between verifiers (below) | 416 confirmed, 37 rejected, 82 unverifiable |

Reconciliation of conflicting verdicts:
- A16-06 (key-range bar end follows the absolute pointer position) was rejected by V3 but confirmed by V1 (A01-14) and V2 (A10-11). The spec says the key-range bars "drag by movement" (spec lines 40 and 148), so it is **confirmed** and merged into UA-052.
- A19-11 and A11-27 (only two parts get key-range bars) are **rejected**: the spec deliberately limits the bars to at most 2 parts and keeps the number cells (spec line 299), as V1 already ruled for A03-20.
- A11-12 (SIZE key duplicates the OPTIONS row) is **rejected**, as V1 ruled for A06-28: a quick key beside the full setting is an intended shortcut. The real SIZE key defect is UA-067.
- Spot checks against the source copies confirmed the two critical findings (HPV:2833-2862 saves `audioProcessor.editedPart()` at the moment SAVE is pressed while the name and tags were captured from the part current when the page opened; PFV:2252-2257 clears the list on the first press, and PFV:2786-2808 then resets the knob under the pointer), the 5-character cut (HPV:859, `substring (0, 5)`), the unguarded DATA drag (HPV:2319-2333 against the `focusLocked` test at HPV:2543), and the GROOVE row layout (HPV:1686-1700).

### Merged unique confirmed findings

| Severity | Merged items | Of which already reported (M66-M78) |
|---|---|---|
| Critical | 2 | 0 |
| High | 35 | 8 |
| Medium | 79 | 1 |
| Low | 75 | 0 |
| **Total** | **191** | **9** |

Unverifiable rows whose claim is the same as a confirmed row are folded into that confirmed item (A09-15, A09-17, A09-18, A10-15, A10-19, A12-06, A12-12, A12-13, A05-28) and are not counted again.

---

## 2. Already covered by hw-filter-section (M66-M78)

These merged items repeat complaints the user already made; another session is fixing them. Each is listed once here and not repeated in section 3. Related instances in other places are reported as new items in section 3.

| ID | Severity | Complaint | Theme | What the review found | Evidence | Source IDs |
|---|---|---|---|---|---|---|
| UA-001 | High | M70 / M71 | hardware | Every drop-down (GROOVE, MOD SOURCE and DESTINATION, OSC SHAPE, XMOD, SUB, LFO SHAPE, MODIFIERS, RAGA, ARP cells, VOICES PART, POLE MIX, FLAVOUR, MULTI CHANNEL) opens the same fixed 960 x 360 window at 24,144, far from the opener and covering it and the row being edited, whatever the value count (6 values or 45). | HPV:2613-2618 (`openListFor` stores only the id), HPV:2690-2694 (fixed fill), HPV:2705-2717 | A01-22, A02-01, A02-02, A02-03, A02-04, A02-06, A02-07, A02-08, A02-09, A02-10, A02-11, A03-01, A03-02, A03-03, A03-05, A03-06, A16-09, A19-07, A20-22 |
| UA-002 | High | M72 | both | The MOD SLOT box edits the selected table row a second time (SOURCE, DEST, AMOUNT) and opens the same lists again; it also cramps the modifier cells to 58 px. The pixel theme has the same box, so the fix must cover both themes. | HPV:1438-1447; PFV:1197-1209 | A06-01, A06-03, A16-08, A20-23, A14-20, A02-05, A03-19 |
| UA-003 | High | M73 | hardware | Number cells with the up/down mark (OCTAVE, LENGTH, BPM, KEY, UNISON, AMOUNT, LATCH) look like step buttons but register no click; only drag and wheel change them. | HPV:937-965 (mark at 960, no onClick), HPV:2283-2311 | A01-01, A16-04, A17-01 |
| UA-004 | High | M74 | both | OPTIONS opens at the top left, far from its key at the bottom right; EXTRAS, from the neighbouring key, does the same; the pixel theme anchors its OPTIONS under SETUP, so the themes also disagree. | HPV:1807-1875, HPV:1742-1805; PFV:46 | A02-14, A02-15, A02-26 |
| UA-005 | High | M77 | both | Selected and pressed keys and buttons go darker: hardware key-down sprite, pixel `Canvas::button` on = D1 against off = D2 (1.33:1), while pixel option wells mark "on" lighter, so one face uses two opposite conventions. | HPV:694-717; PixelGfx.cpp:532-538; PFV:684, PFV:701-703 | A01-26, A07-01, A07-02, A07-03, A08-23, A18-26 |
| UA-006 | Medium | M78 | hardware | The voice boxes draw a white outline that repeats what the LED already shows. | HPV:1219-1223 | A07-18 |
| UA-007 | High | M68 | hardware | The VOICES card rows SVF / 4P / SMR4 have no "filter card" heading. | HPV:1587, HPV:1613; multi-1x.png | A13-06 |
| UA-008 | High | M69 | hardware | ALLOCATION chips are centred in a merged 180 px span and sit askew from the part columns. | HPV:1687 | A04-11 |
| UA-009 | High | M66 | both | Control types are chosen by hand in the hardware theme, so one parameter differs by theme (pixel ARP MODE is a knob, the spec says three buttons); the shared `controlOf()` rule is not used. | PFV:593-611; HPV:1470-1569 | A11-18 |

---

## 3. Confirmed findings

### Critical

**UA-010 - Save writes the wrong part's sound** (hardware, SAVE page, PART keys)
- Defect: the PART keys stay live while the save page is open. `openSave` copies the name and tags of the part edited when the page opens; `saveNow` writes whichever part is edited when SAVE is pressed. Switching part mid-save therefore stores part M's sound under part N's name and tags, silently overwriting or creating the wrong preset.
- Evidence: HPV:1227, HPV:1257-1260, HPV:1284, HPV:2833-2843 (`openSave`), HPV:2848-2862 (`saveNow` reads `editedPart()` again); save-1x.png.
- Fix: store the part in `openSave` and save that part, and lock or grey the PART keys while saving (show "SAVE PART n").
- Sources: A09-03, A19-09.

**UA-011 - A double-click on a list entry resets or toggles the control hidden under it** (both themes, every open list)
- Defect: picking a list entry closes the list on the first press. The second press of the double-click then lands on the control underneath: in the pixel theme it starts a drag and `mouseDoubleClick` resets the Dial knob under the list to its default; in the hardware theme it fires the chip or key `onClick` there and resets a knob there. The user sees a value they never touched change.
- Evidence: PFV:2252-2257 (`pickListValue` sets `dialog = None` at once), PFV:2786-2808 (`mouseDoubleClick` resets the knob under the pointer); HPV:2229-2247, HPV:2254-2312, HPV:2401-2419.
- Fix: after any overlay closes, swallow input until the next mouseUp and ignore presses within the double-click interval.
- Sources: A09-01 (pixel, critical), A09-02 (hardware, high), A10-19 (unverifiable, same claim).

### High

#### Lists and drop-downs

**UA-012 - Pixel lists open in one fixed panel, not under their control** (pixel, every list: LFO shapes, MOD source and destination, MULTI MIDI channel)
- Defect: `drawModList` always paints the full width of rows 0-1 whatever the opener and value count, left-anchored with an empty right side, and covers the very matrix it edits; columns past the cap are skipped. Same pattern as M70/M71, in the theme those complaints did not name.
- Evidence: PFV:2129-2134, PFV:2130 (`pitchX = min(150, ...)`), PFV:2130-2178, PFV:1180-1181.
- Fix: anchor the list under the opener and size it to its content.
- Sources: A02-18, A02-19, A02-20, A02-22, A03-08, A05-23.

**UA-013 - Pixel voice-card settings list fills a whole panel for two entries** (pixel, CARD SETTINGS)
- Defect: a 2-entry list fills the 620 x 138 panel over the voice cards at a fixed place.
- Evidence: PFV:2195-2205, PFV:1349-1358.
- Fix: a small list directly under the opener.
- Sources: A02-21, A03-09, A05-24, A19-26.

**UA-014 - Drop-down values are cut blindly, so different values read the same** (hardware, dropKnob: OSC SHAPE, LFO SHAPE, XMOD, SUB, SLOT SOURCE/DEST; dropCell: RAGA, MODIFIERS; all cells and chips)
- Defect: dropKnob cuts the value to 5 characters with no mark, so PARAM 1 and PARAM 2 both read "PARAM", YAM_SQUARE and YAM_SAW read alike, and "OSC 1+2" reads as the valid value "OSC 1", i.e. the shown value can be wrong. dropCell cuts to (w-22)/6 characters mid-word (PYTHAGOR, VELOCI); other cells cut to (w-8)/6 and chips to (w+1)/6, never with an ellipsis.
- Evidence: HPV:859 (`substring (0, 5)`), HPV:910-935, HPV:760, HPV:813; PFV:1139-1140; mod-1x.png, synth-1x.png.
- Fix: one shared table of unique abbreviations (the pixel `shortValue` table) for both themes, a visible cut mark where a cut is unavoidable, and the full text on the LCD.
- Sources: A13-01, A08-05, A08-06, A14-01, A14-12, A16-21, A17-11.

#### Arrows and gestures

**UA-015 - A plain click on a knob or number cell makes the pointer jump** (hardware, every knob and number cell, all sizes)
- Defect: unbounded movement starts on press, and `mouseUp` always puts the pointer back at the control centre, even when it never moved, so clicking near a cell edge throws the pointer to the middle. The spec allows returning the pointer after a drag; it does not allow moving it on a click, and it should return to where it was pressed.
- Evidence: HPV:2306-2311, HPV:2369-2399 (`setScreenPosition` with no moved test); spec line 64; pixel does it right at PFV:2731, PFV:2781.
- Fix: enable unbounded movement only after a small threshold, and restore the pointer to the press point only after a real drag.
- Sources: A10-04, A17-02.

**UA-016 - A double-click reset is undone by the next 1 px of jitter** (both, knob double-click)
- Defect: the drag begun by the second press keeps the old index, so any later movement of about 1 px writes the old value back over the reset.
- Evidence: HPV:2304-2311, HPV:2363-2365, HPV:2401-2419.
- Fix: restart the drag at the default index after a reset.
- Sources: A10-01.

**UA-017 - A click to select a fine control changes its value** (both, controls finer than 8 px per value: BPM, pixel mod rows)
- Defect: below 8 px per value there is no hold band, so a selecting click with 1 px of hand jitter changes the value. Note: the agreed knob-feel table sets "none below 8 px per value" (spec line 70), so fixing this changes an agreed rule and needs the user's yes.
- Evidence: `KnobFeel.h` (`holdFor`); HPV:937.
- Fix: a 3-4 px dead zone before any change, for every control.
- Sources: A10-05.

#### Save and data safety

**UA-018 - DATA edits locked controls** (hardware, DATA encoder drag and wheel)
- Defect: DATA drag and wheel edit the focused parameter without the `focusLocked` test that the + and - keys apply, so a locked cell (EXTRA off, inactive chip) can be changed. Inert chips keep their parameter, so clicking one makes it the DATA target; and `hardwareMaxIndex` clamps only oscillator shapes and PanMod, so OWN output, POLE MIX and FLAVOUR are reachable through DATA while their extra is off. The DATA mark also turns when nothing is focused.
- Evidence: HPV:2319-2333 (drag), HPV:2436-2447 (wheel), HPV:2539-2545 (keys test `focusLocked`), HPV:2264-2272, HPV:2072-2096, HPV:111-141, HPV:2097-2111, HPV:820-908.
- Fix: apply the `focusLocked` test in DATA drag and wheel, clamp every addition in `setNormalised`, and turn the mark only when a value changed.
- Sources: A20-01, A19-01, A19-02, A19-03, A19-19, A10-08, A01-05.

**UA-019 - After a part change by keys 1-6 or by the host, DATA edits a hidden part** (hardware)
- Defect: keys 1-6 and host part changes leave `focused` on the old part's parameter, so DATA and +/- edit a part that is no longer shown; the mouse PART key instead clears focus.
- Evidence: HPV:2560-2564, HPV:1227.
- Fix: re-resolve `focused` through the edited part after every part change.
- Sources: A20-02.

**UA-020 - No marker for the loaded preset in the library** (hardware, LIBRARY list)
- Defect: nothing in the list shows which preset is loaded in the edited part.
- Evidence: HPV:1877-1948.
- Fix: mark the loaded row (LED dot or inverse name).
- Sources: A07-19.

#### Layout grid

**UA-021 - SEQ LENGTH and MODIFIERS columns are off the 60 px grid** (hardware, SEQ LENGTH box, MOD MODIFIERS box; 1x, 1.5x, 0.75x)
- Defect: LENGTH uses 71/72 px columns, off the 60 px grid and the knobs below, and its dividers round to 1 or 2 px at 1.5x and 0.75x; MODIFIERS uses 58/60/60/58 px.
- Evidence: HPV:1549-1555, HPV:1446-1462.
- Fix: use the `e1()` 60 px columns.
- Sources: A04-03, A04-02, A16-20, A17-10, A18-10.

**UA-022 - KEY RANGES hint is drawn inside the part bars** (hardware, MULTI KEY RANGES)
- Defect: the grey hint at k.top+12 sits inside the bars (k.top+8), over 474a50 at 2.18:1, and collides with part 1's bar when it reaches x 624.
- Evidence: HPV:1726-1729, HPV:1739; multi-1x.png.
- Fix: move the hint below the keyboard or into the title band.
- Sources: A08-04, A04-17.

#### States and contrast

**UA-023 - The selected table row and unlit table chips are nearly invisible** (hardware, every table)
- Defect: the selection is kBody on kHeld, and unlit chips are kBody on kHeld too, so neither stands out.
- Evidence: HPV:741-755, HPV:809-818.
- Fix: a clearly stronger selection ink and an outline or lighter body for unlit chips.
- Sources: A07-04, A07-06.

**UA-024 - 0.75x is a blurred copy of 1.5x** (hardware, all text, frames and rules at 0.75x)
- Defect: 0.75x is the 1.5x image averaged 2 x 2 with a 9 px advance, so 1 px glyph rows and frame lines become 50 % blends on alternating pixel phases; grey text drops to about 2:1 and frames lose contrast.
- Evidence: HPV:38-40, HPV:72-98, HPV:340-342, HPV:565, HPV:733; mod-0h75x.png, options-0h75x.png, synth-0h75x.png.
- Fix: draw 0.75x natively on whole pixels (own font and even-pixel frames), or drop the size.
- Sources: A08-01, A15-01, A15-02, A04-04.

#### Labels and readouts

**UA-025 - Knobs show no value** (hardware, every rotary knob)
- Defect: knobs draw no value; it appears only on the LCD for 2.5 s after a touch, and the idle LCD shows part, name and page rather than the page's values as the firmware LCD does.
- Evidence: HPV:31, HPV:615-645, HPV:1065, HPV:1095-1100.
- Fix: show the page's values on the idle LCD as the firmware does, or give knobs a readout.
- Sources: A14-02, A03-27.

**UA-026 - SEQ NOTES print raw MIDI numbers** (hardware, SEQ NOTES on the LCD)
- Defect: `valueText` prints `pattern_note` as a number ("60"), while the pixel theme prints a note name and "-" for a gate-off step.
- Evidence: HPV:481-488; PluginParameters.cpp:120-124; PFV:475-476.
- Fix: share the pixel value-text rules in the hardware `valueText`.
- Sources: A14-03.

**UA-027 - Pixel LFO RATE cell never shows the rate** (pixel, 4-character LCD cell)
- Defect: the "sync "/"free " prefix survives `removeCharacters(" ")` and `substring(0,4)`, so the cell always reads "sync" or "free".
- Evidence: PFV:478-480, PFV:950-952.
- Fix: abbreviate the rate itself in the cell (for example "s1/4") and keep the prefix for the detail line.
- Sources: A14-05.

**UA-028 - SEQ LCD lane bars show the other half's lanes** (hardware, SEQ page LCD)
- Defect: `lanes[subPage == 1 ? 1 : 0]` picks the lanes of the other sub-page, against the code's own "this half" comment, so the LCD bars do not match the knobs.
- Evidence: HPV:985-1005.
- Fix: swap the index.
- Sources: A06-17.

**UA-029 - EXTRAS "DEFAULT" reads as "restore defaults"** (hardware, EXTRAS)
- Defect: the key saves the current switches as the default, but its label reads as a reset; `kSaveDefaultButton` exists and is ignored.
- Evidence: HPV:1777; PageModel.h:99.
- Fix: use `kSaveDefaultButton` ("SAVE AS DEFAULT").
- Sources: A13-08.

**UA-030 - GROOVE / AMOUNT / UNISON / LATCH row has no proper labels** (hardware, MULTI PARTS last rows)
- Defect: AMOUNT has no visible label; UNISON and LATCH are drawn as value-style text inside data columns 4, between values; GROOVE spans two part columns with the divider through its text; a dead band and a footer line follow.
- Evidence: HPV:1665, HPV:1686-1700; multi-1x.png.
- Fix: give each setting its own row with its label in the label column, and keep cells inside single columns.
- Sources: A13-17, A04-12, A04-13, A03-21, A17-20, A18-12.

#### Control-type rule

**UA-031 - PART SETUP VOICING and LEGATO are knobs** (hardware, PART SETUP)
- Defect: both are drawn as knobs; the spec makes PART VOICE a drop-down and LEGATO an OFF/ON toggle in both themes.
- Evidence: HPV:1264-1268; spec PART VOICE / LEGATO rows, decision D1.
- Fix: VOICING as a dropKnob, LEGATO as a toggle.
- Sources: A01-03.

**UA-032 - EXTRAS draw one off/on value as two controls** (both, EXTRAS rows)
- Defect: hardware draws each off/on extra as two chips (OFF, ON); pixel draws a toggle on the name plus an ON/OFF button pair, two control types for one value. The spec says a plain off/on is one toggle.
- Evidence: HPV:1769, HPV:1800, HPV:1950-2003; PFV:1682-1714; extras-1x.png.
- Fix: one toggle per extra in both themes.
- Sources: A16-01, A16-02.

#### Theme parity

**UA-033 - Pixel theme cannot edit GROOVE, AMOUNT or LATCH** (pixel, MULTI)
- Defect: the three internal-clock parameters added in commit 3876f3b are drawn only in the hardware theme.
- Evidence: no `kGrooveTemplateId` / `kGrooveAmountId` / `kClockReleaseId` in PFV; HPV:1690-1700.
- Fix: add them to the pixel MULTI page.
- Sources: A16-18, A11-13.

**UA-034 - Hardware library has no search** (hardware, LIBRARY)
- Defect: finding a preset means paging 14 rows at a time.
- Evidence: HPV:1877-1948.
- Fix: add a search field.
- Sources: A11-04.

**UA-035 - Hardware library lacks rename, delete, import and save-multi** (hardware, LIBRARY actions)
- Defect: only LOAD / UP / DOWN / INIT / RESCAN exist, so those pixel-theme functions are unreachable in the hardware theme.
- Evidence: HPV:1936-1947; library-1x.png.
- Fix: add the missing actions as keys.
- Sources: A11-03.

#### Firmware faithfulness

**UA-036 - LFO shape names are shifted by one from index 4** (both, LFO SHAPE lists and readouts)
- Defect: the engine list omits "sine" (firmware `STR_RES__SINE` at index 4) and ends with an invented "wave 16", so every shape from index 4 on shows the next shape's name.
- Evidence: parameters.cc:97-102; firmware controller\resources.h:198-217.
- Fix: insert "sine" at index 4 and drop "wave 16".
- Sources: A12-01.

#### Resize and scaling

**UA-037 - 1.5x never fits a 1080p screen** (both, screen-fit rule)
- Defect: the fit test adds a guessed 80 px frame, so 1.5x (972 + 80 = 1052) is refused on a 1080p screen with a taskbar (user area about 1040).
- Evidence: PluginEditor.h:42; PluginEditor.cpp:69-82.
- Fix: reduce the frame allowance or test against the display area minus the real host frame.
- Sources: A15-11.

**UA-038 - Windows display scaling is ignored** (both)
- Defect: there is no `setScaleFactor` or scale-aware rendering, so at 125 % the fixed bitmap is resampled unevenly.
- Evidence: no `setScaleFactor` / `getApproximateScaleFactor` anywhere in the source.
- Fix: read the desktop scale and render at the nearest whole multiple.
- Sources: A15-14.

### Medium

#### Lists and drop-downs

| ID | Theme | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|
| UA-039 | hardware | List columns | Groups of 1-5 values take a whole column (PWM alone after a 13-row break); columns past `maxColumns` (7) and items past 13 x 7 are dropped silently; continuation columns get no heading; `colW` 136 fits no grid multiple. | HPV:2700, HPV:2703-2709 | Pack groups, size to content, scroll or widen at the cap, repeat the heading dimmed. | A03-04, A03-07, A01-21, A20-14, A20-15, A18-09 |
| UA-040 | both | Open list | The wheel does nothing over an open list, and rows pick on mouse-down, so press-drag-release picking is impossible. | HPV:2275-2282, HPV:2449-2452; PFV:2810-2851, PFV:2827-2828 | Wheel moves the highlight; pick on mouseUp. | A10-18, A09-19, A19-08, A19-24, A01-21, A02-27 |
| UA-041 | hardware | Closing or picking in a list | The catcher and list items have no parameter, so `touch` clears `focused`: afterwards DATA and +/- do nothing, and the LCD names the picked value instead of the parameter. | HPV:2072-2096, HPV:2074, HPV:2229-2248, HPV:2680-2706 | Restore the opener's parameter, label and section on close and pick. | A09-05, A19-06, A19-21 |
| UA-042 | hardware | Locked drop-downs (POLE MIX, FLAVOUR, EXTRA-off cells) | A locked drop-down keeps the same kGrey arrow as a live one but has no click. | HPV:860, HPV:910-935, HPV:931 | Draw the arrow dimmer or struck when locked. | A01-02, A07-09 |
| UA-043 | hardware | dropKnob, dropCell, chips | dropKnob is the same 48 x 16 kBody fill as an unlit chip with only a small arrow; dropCell is a filled box while dropKnob is not; text insets 4 vs 6 px; dropKnob text left-aligned while chips in the same column are centred. | HPV:809-818, HPV:851-875, HPV:859-860, HPV:910-935 | One distinct drop-down look and inset. | A07-07, A07-08, A04-18, A18-14 |
| UA-044 | pixel | MOD matrix SOURCE/DEST names | They open a list on click but are plain text with no drop-down arrow, and they ignore the wheel (no knob, no onWheel) while the hardware steps. | PFV:1139-1140, PFV:1180-1181, PFV:2843-2849 | Add the 7 x 4 arrow and a wheel step. | A01-23, A16-07, A10-15 |
| UA-045 | pixel | Closed drop-down wheel | `stepDropDown` opens and closes a host gesture per notch with no WheelBurst, so a wheel burst is many undo steps. | PFV:2043-2052 | Use WheelBurst as the hardware does. | A17-08, A10-14 |
| UA-046 | both | Overlays (lists, OPTIONS) | A full-panel catcher eats clicks on visible, undimmed controls, so the panel looks live but is dead. | HPV:2680-2687; pixel options-1x.png | Dim the panel outside the overlay. | A09-09 |
| UA-047 | hardware | MOD table slot number | Plain text with no mark, yet it reacts to drag and wheel (against "plain text never reacts to the wheel"). Related to M72. | HPV:967-983, HPV:1406-1407, HPV:2283-2289, HPV:2427-2435 | Make it plain text (row click already selects) or a marked number cell. | A01-04, A06-02, A10-13, A16-05, A17-07 |

#### Arrows and gestures

| ID | Theme | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|
| UA-048 | hardware | Number cells, AMOUNT bar | Only `Kind::Knob` resets on double-click; the spec says double-click resets every value control, and pixel resets bars. | HPV:2401-2419, HPV:2411; PFV:2795 | Reset Number and Bar too. | A01-15, A10-02, A16-16, A17-17 |
| UA-049 | hardware | Double-click on keys and knobs | JUCE sends a second mouseDown before `mouseDoubleClick`, so `onClick` runs twice (toggles flip back), and the reset opens its own gesture inside the open one (pixel checks for this). | HPV:2254-2312, HPV:2401-2419; PFV:2797-2802 | Ignore mouseDown with `getNumberOfClicks() > 1` for click controls; reuse the open gesture. | A19-15, A10-03 |
| UA-050 | hardware | DATA encoder feel | DATA drag is a flat 10 px per value, not the knob feel of the control it edits; its wheel opens a gesture per notch with no burst and steps continuous values by 1/100; a DATA step within 300 ms of a knob wheel nests gestures. | HPV:2128-2138, HPV:2314-2367, HPV:2459 | Route DATA through KnobFeel and WheelBurst; end the burst before DATA steps. | A10-09, A16-17, A20-03 |
| UA-051 | hardware | MOD AMOUNT bar | The drag adds d.x - d.y, so diagonal drags double or cancel; the pointer stays bounded. | HPV:2314-2367 | One axis, unbounded, as in pixel. | A10-10 |
| UA-052 | hardware | KEY RANGES bars | The grabbed end jumps to the absolute pointer x (the spec says the bars drag by movement); the bars have no end handles; dragging low past high stores low > high (hidden by `jmax`); the destructor does not end the range gesture. | HPV:221-229, HPV:1718-1739, HPV:2290-2298, HPV:2345-2353; spec lines 40, 148 | Relative drag from the press value, end handles, clamp low <= high, end the gesture. | A01-14, A10-11, A16-06 (overturned), A19-10, A10-12 |
| UA-053 | both | All steppers | No hold-to-repeat anywhere (no repeat timer). | no repeat Timer in HPV or PFV | Add hold-repeat (350 ms delay, accelerating). | A17-04 |
| UA-054 | hardware | LIBRARY list | The wheel does nothing on the list (pixel scrolls), and 14 rows per page show no position or scroll mark. | HPV:1904-1940, HPV:2448-2452; library-1x.png | Wheel scrolls; show "1-14 OF 133" and a scroll mark. | A01-16, A10-17, A03-16 |
| UA-055 | pixel | MOD matrix row | The whole row (x 15..625) is a horizontal AMOUNT drag zone, so dragging the slot number or text changes the amount. | PFV:1163-1178 | Limit the drag area to the bar. | A01-24 |
| UA-056 | both | Small hit targets | Hardware at 0.75x: chips and cells 15 px tall, half chips 16 x 15, PART keys 54 x 12, key bars 10 px. Pixel: step velocity bar hit 6 px wide (not the whole step column the spec asks for), list rows 10 px, KEYS 36 x 11, matrix row hits 90 x 14. | HPV:836, HPV:863, HPV:1218, HPV:1642; PFV:1180-1193, PFV:1432, PFV:1608-1613; spec line 131 | Pad hits beyond the drawing to at least 12 canvas pixels; velocity hit = full step column. | A15-06, A15-07, A10-22, A16-26, A18-28 |

#### Save and data safety

| ID | Theme | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|
| UA-057 | hardware | SAVE page, page keys | Any page key silently discards the name being typed (`selectPage` clears `saving`). | HPV:420-453, HPV:1272-1285 | Make the save page modal or confirm the discard. | A09-04 |
| UA-058 | hardware | Header SAVE and save-page SAVE | Two SAVE keys; the header one draws down while saving and also commits. | HPV:1284, HPV:2828 | Header SAVE only opens the page; one SAVE on the page. | A01-13, A06-22 |
| UA-059 | hardware | Save fields | No AUTHOR, COMMENT or extra TAGS (the old author and comment are copied), and no replace warning before overwriting. | HPV:2848-2857; save-1x.png | Add the fields and a confirm, or share one save dialog with pixel. | A11-07, A11-08 |
| UA-060 | hardware | Save FILE path and LCD | The path is upper-cased and cut to its last 78 characters, losing the drive letter, while space is free; the LCD still shows the previous page's name. | HPV:1095-1100, HPV:2819-2826; save-1x.png | Real case, cut in the middle keeping the drive; LCD "save preset". | A03-14, A13-31, A06-23 |
| UA-061 | pixel | Text dialogs | `handled = true` for every key, so host shortcuts are swallowed while a dialog is up. | PFV:2898-2912 | Return the result of `editText`. | A09-10 |
| UA-062 | hardware | Part switch | Every part switch rescans all preset files synchronously and resets the library scroll and selection. | HPV:455-466, HPV:1227, HPV:2560-2564 | Rescan only on library open or file change. | A20-05 |
| UA-063 | both | Preset load | `applyValues` gives each changed parameter its own begin/set/end, so one load is many host undo or automation entries. | PresetManager.cpp:191-209 | Bracket the load once, or set without per-parameter gestures. | A20-11 |
| UA-064 | hardware | LCD and OPTIONS refresh | `stateHash` leaves out preset name, modified flag, oversampling and library state, with no fallback refresh, so they go stale. | HPV:488-539 | Add them to the hash or refresh every second. | A20-10 |
| UA-065 | hardware | EXTRAS rows with MASTER off | Rows are dimmed but keep their click and still flip the extra. | HPV:1742-1805 | Either undim them or make dim mean inactive and say so. | A01-09 |
| UA-066 | hardware | LED flash | A sounding, unedited part is already orange, so its orange note flash cannot be seen. | HPV:1212-1219 | Flash another colour or blink off. | A20-06 |
| UA-067 | hardware | SIZE key | When no larger size fits, the key wraps to 0.75x and stores it as the user's size. | HPV:383-389, HPV:1251-1252 | Wrap to the smallest size above 0.75x, or do not remember wrapped sizes. | A15-12 |

#### Layout grid

| ID | Theme | Control / place | Size(s) | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|---|
| UA-068 | hardware | Module frames, rules | 1x, 1.5x | The title fill at b.x+1 / b.y+1 paints over the second frame pixel; field insets of one base unit overpaint one side of 2 px frames; `sc()` rounds both ends so 1-unit rules are 1 or 2 px by x parity. | HPV:609-612, HPV:732-738; HardwarePanelView.h:134-137 | Start bands and fields inside the full frame width; draw rules with a fixed device width. | A04-01, A15-03, A15-04 |
| UA-069 | hardware | PART box | all | 148 px wide, ends off the column lines, hand-drawn frame with 66 px key pitch, title at y 29 where others use b.y+5; key hit areas overlap 6 px and parts 4-6 win there. | HPV:1200-1229, HPV:1203 vs HPV:736 | Draw it with `box()` on three columns; 66 px hit areas. | A04-05, A04-06, A18-05, A19-13 |
| UA-070 | hardware | Table headings | all | Headings at e1+8, values at col.x+6 (2 px off); ARP/LENGTH/MOD heads centred over left-aligned values. | HPV:736, HPV:767, HPV:1527, HPV:1534 | One inset and one alignment per column. | A04-08, A04-09 |
| UA-071 | hardware | PARTS MIDI CHANNEL line | all | `field(..., 1, ...)` shades row 1 permanently, a highlight with no meaning. | HPV:1665 | Pass -1 as VOICES does. | A04-14, A07-05, A19-20 |
| UA-072 | hardware | Cursor and focus marks | all | Different cursor styles and offsets for keys, part keys, chips, chip stacks and save tags; chip-stack cursor and hit rect differ by 1-2 px; save tags use a 2 px outset and 6 px gap where others use 1 px and 4 px. Related to M78. | HPV:694, HPV:708-709, HPV:766, HPV:820, HPV:836-838, HPV:1223, HPV:2803 | One cursor rule. | A07-17, A18-04, A18-03, A04-20 |
| UA-073 | hardware | Logo / SIZE / DATA / VIEW block | all | The frame has no title and mixes unrelated controls. | HPV:1232; multi-1x.png | Title it or split by function. | A18-06 |
| UA-074 | hardware | listPage chips (OPTIONS, EXTRAS) | all | Chip width max(48, text+12) varies within a row; rows start 6 px off the column line; strike line at ty+11 / 4 px against chip y+8 / 2 px. | HPV:817, HPV:1950-2003, HPV:1976, HPV:1980 | Fixed chip width on the column grid, one strike. | A18-08, A04-23 |
| UA-075 | hardware | Save letter cells and tag chips | all | Letter cells 28 x 20 at 30 px pitch beside tag chips 90 x 16 at 96 px pitch. | HPV:2756-2800 | One control height and one gap. | A18-02 |
| UA-076 | hardware | OPTIONS table, listPage | all | 4 settings in a 14-row table, half empty; listPage always draws 14 ruled rows and caps content at 14. | HPV:1839, HPV:1953-1957 | Size rows to content, scroll past 14. | A03-10, A03-11 |
| UA-077 | pixel | Top wells | all | Wells at 10..114, 122..378, 386..630 with 8 px gaps against the 6 px gutter; edges miss the header boxes. | PFV:340-363 | Use kGap and the box edges. | A05-01 |
| UA-078 | pixel | VOICE LFO knobs | all | Pitch 35 (deliberate per the comment) breaks the 38 px grid. | PFV:1039-1043 | Fit on kPitch. | A05-06 |
| UA-079 | pixel | Voice cards | all | x = 10 + v*626/6 gives 98/99 px cards. | PFV:1265-1345, PFV:1270 | Whole-pixel card pitch. | A05-14, A18-21 |
| UA-080 | pixel | Step columns | all | `stepX` pitch 38.75, off the 38 px grid. | PFV:1537 | 38 px pitch. | A05-18 |
| UA-081 | pixel | Header right half, button rows | all | PROGRAM, SETUP and output widths are off the 38 px pitch; buttons in one `buttonRow` get different widths. | PFV:71-91, PFV:847-905 | Fit to the pitch; use `equalRow`. | A18-18, A18-19 |
| UA-082 | pixel | MOD matrix paging | all | Shows 8 of 14 slots with paging while other panels hold little. | PFV:1115-1122 | Show all 14 or reuse the NOTES space. | A03-23 |

#### States and contrast

| ID | Theme | Control / place | Size(s) | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|---|
| UA-083 | both | Every control | all | No hover highlight or cursor change anywhere. | HPV (no mouseMove / mouseEnter / setMouseCursor); PFV and PixelGfx.cpp (no hover) | Add a hover highlight. | A07-11, A07-12 |
| UA-084 | hardware | Action keys | all | No pressed state: `onClick` fires on mouseDown with `down = false`. | HPV:2275-2282, HPV:2828-2829 | Draw down while pressed. | A07-13 |
| UA-085 | hardware | Grey ink | all | One grey (7a7e85) means disabled, inert, unused (MOD rows with amount 0, 4.49:1, 3.54:1 on the selected row, ten of fourteen rows faint) and factory preset (every ROM row), carried by colour alone. | HPV:749, HPV:1404, HPV:1466, HPV:1913-1916; mod-1x.png, library-1x.png | Separate inks; legend ink for preset names; "-" or "off" in a zero AMOUNT cell. | A07-10, A08-02, A08-03, A08-13 |
| UA-086 | hardware | Inert chips | all | The strike line at y+8 runs through the glyphs' middle row, erasing crossbars, in grey at 3.54:1. | HPV:812-817 | Dashed outline or a strike outside the glyph rows. | A08-07 |
| UA-087 | hardware | Group headings, notes | all, worst 0.75x | Headings (VIEW, SOUND, ADDITIONS) are grey on 1c1f23 at 4.06:1, fainter than their rows; all notes are grey at 4.49-4.83:1 (about 2:1 at 0.75x). | HPV:1464-1467, HPV:1944-1947, HPV:1962-1965; options-1x.png, extras-1x.png | Legend ink for headings, lighter grey for notes. | A08-08, A08-09 |
| UA-088 | hardware | Cursor on a lit chip | all | The 1 px legend outline touches a white chip, so the cursor vanishes on the active choice (the spec wants it never mistaken for a lit chip). | HPV:766, HPV:838; spec line 60 | 1 px gap or a distinct ink. | A08-11 |
| UA-089 | hardware | Selected-state looks | all | Five different looks for "selected"; the library selection plate and selected-cell fill hug the text instead of filling the row or cell. | HPV:757, HPV:761-763, HPV:1977, HPV:2732-2739, HPV:2767 | One convention, full-width plates. | A07-22, A07-21, A18-15 |
| UA-090 | pixel | Low-contrast inks | all | `setTint` derives halo and unlit inks with no contrast floor; OPTIONS/COLOURS captions VHALO on the well at 3.62:1; disabled knob labels D3 at 2.10:1 (EXTRAS labels 2.39:1); save dialog warning 4.01:1, hints 3.63:1, disabled SAVE about 1.6:1. | PixelGfx.cpp:16-17, PixelGfx.cpp:277-299, PixelGfx.cpp:597; PFV:1700, PFV:1991-2009, PFV:2304; save-dialog-1x.png | Clamp tinted inks; VON/LT captions; MID for disabled labels. | A08-14, A08-15, A08-16, A08-17, A08-18 |
| UA-091 | both | All text | 1x, 0.75x | All labels use a 5 x 7 font: 7 px capitals at 1x, 5 px at hardware 0.75x. | HPV:341; PixelGfx.h:107-115 | Make 1.5x or larger the default; drop 0.75x. | A08-20 |
| UA-092 | pixel | Faceplate | 1.5x | Nearest-neighbour scaling doubles every other pixel: uneven strokes and moire in the dither. | PixelGfx.cpp:640-652; PixelGfx.h:150; pixel synth-1h5x.png | Only whole-number sizes, or own 1.5x art. | A15-08, A05-28 |

#### Labels and readouts

| ID | Theme | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|
| UA-093 | both | Signed values (RANGE, TUNE, MOD AMOUNT, OCTAVE, PAN) | Pixel adds "+" to positive values and hardware does not ("+16" vs "16"); the pixel detail line also cuts the value rather than the name. | PFV:481-483, PFV:962-964; HPV:481-488 | One shared formatter; cut the name first. | A14-04, A14-18 |
| UA-094 | both | BPM | No "ext" value and nothing shows that host or MIDI clock overrides the internal tempo. | PluginParameters.cpp:188-189; HPV:1552-1563 | Show EXT or grey the cell under external clock. | A14-09, A12-13 |
| UA-095 | hardware | SEQ LENGTH box | BPM and RAGA sit in the box titled LENGTH with the note "steps played per lane"; the clock is split between SEQ (BPM) and MULTI (GROOVE, AMOUNT, LATCH). | HPV:1547-1565, HPV:1554, HPV:1690-1700; seq-1x.png | One titled CLOCK box (as pixel does) and its own box for the scale. | A13-05, A14-10, A17-15, A12-19, A06-36 |
| UA-096 | pixel | 4-character LCD cells | The " (off)" marker and long values are cut at 4 characters, so the off state never shows and names like "lpzpulse" are cut with no declared abbreviation. | PFV:462-463, PFV:950-952 | Own mark for the off state; declared abbreviations. | A14-06 |
| UA-097 | pixel | ARP rhythm value | `shortValue` cuts rhythms to 4 characters, so most look alike. | PFV:612-617 | Show the rhythm number on the chip. | A13-15 |
| UA-098 | both | Library page name | LIBRARY, preset, PRESET, PATCH and PROGRAM all name one page or its item. | HPV:1098, HPV:1276; PageModel.cpp:12, PageModel.cpp:19 | One noun for the page, one for an item. | A13-02, A11-02 |
| UA-099 | hardware | VIEW key, VIEW group | VIEW names both the scope key and the THEME/SIZE group on OPTIONS. | HPV:1253, HPV:1812 | Rename the key SCOPE. | A13-03 |
| UA-100 | both | VOICING, ALLOCATION | "VOICING" names the part polyphony knob and the EXTRAS allocation switch; plug-in allocation reuses firmware words (cyclic, poly) with another meaning; PER PART vs PART, ALLOCATION vs VOICE ALLOCATION. | HPV:1266, HPV:1578-1699, HPV:1687; Extras.cpp:18; multi-1x.png | Distinct names, firmware words only for firmware meanings. | A13-04, A12-16, A13-20 |
| UA-101 | both | Theme PANEL vs EXTRAS HARDWARE | The theme is "PANEL" while "HARDWARE" means all extras off, with no note for PANEL. | HPV:1777, HPV:1818-1819 | Distinct, explained names. | A13-09 |
| UA-102 | both | PATTERN twice | "PATTERN" heads the rhythm column beside the MODE chip "PATTERN". | HPV:1522; seq-1x.png | RHYTHM for the rhythm. | A13-14 |
| UA-103 | both | MOD source and destination names | Firmware short forms beside full words; destinations named unlike their knobs; CROSSMOD and RESONANCE where firmware says xmod and reso. | PageModel.cpp:67-78; parameters.cc:119-120 | One display-name table. | A13-21, A12-06 |
| UA-104 | both | EXTRAS wording | EXTRAS vs ADDITIONS, MASTER vs extras, OFF/ON order reversed between themes, DEFAULT vs SAVE AS DEFAULT, cryptic notes, no summary on hardware. | HPV:1742-1805; Extras.cpp:12-41 | One vocabulary, order and summary. | A13-26, A11-29 |
| UA-105 | both | SAVE wording | SAVE opens a page on hardware but quick-saves on pixel; a notice names a "Save as..." button that does not exist. | HPV:1284; PFV:885-886, PFV:3015 | Same SAVE / SAVE AS pair; fix the notice. | A13-30 |
| UA-106 | hardware | Help lines and header comment | They describe the retired "click a value, then DATA, drag or wheel" model, which is wrong for the arp drop-downs; notes are terse, split mid-clause and restate labels. | HardwarePanelView.h:28-30; HPV:1464-1467, HPV:1545, HPV:1565, HPV:2300 | Rewrite in whole sentences to the spec's model. | A01-06, A06-19, A16-25, A13-33 |
| UA-107 | both | One-shot actions (SET ALL HARDWARE, ALL ON, DEFAULT, SAVE AS DEFAULT) | Actions drawn as never-lit choice chips (hardware) or lit as a selected state (pixel), while library and save commands are keys. | HPV:1742-1805, HPV:1777, HPV:1927-1943, HPV:1950-2003; PFV:1735-1752 | Draw every command as a key with no lit state. | A01-08, A16-03, A18-07 |

#### Theme parity

| ID | Theme | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|
| UA-108 | both | Page keys | Hardware hard-codes 7 page keys instead of `pageKeys()`; pixel uses 5 plus header buttons. | HPV:1272-1285; PageModel.cpp:10 | Drive both from `pageKeys()`. | A11-01 |
| UA-109 | hardware | PROGRAM | No preset < > stepping, no quick save, no INIT ALL PARTS. | HPV:1262-1287, HPV:1941-1942; PFV:880-884 | Add them. | A11-09, A17-18 |
| UA-110 | both | OPTIONS rows | Hardware has THEME, SIZE, OVERSAMPLING, SMR4 JUMPER only; pixel adds VOICES, CARDS, COLOURS, while its comment claims the same rows; wording and case differ. | HPV:1807-1875; PFV:2292-2414, PFV:2315, PFV:2341-2378 | One shared row list. | A11-10, A13-10, A16-23, A06-30 |
| UA-111 | both | SIZE | Hardware 0.75X-2X vs pixel 1X-3X, so "1X" and "2X" mean different windows; each theme keeps its own size, so a theme switch resizes the window; hardware makes non-fitting sizes inert, pixel strikes them but accepts the click. | HPV:1827, HPV:1829-1835; PFV:2310, PFV:2321-2336; PluginProcessor.cpp:181-191; PluginEditor.cpp:58-67 | Name sizes by window width or align the sets; keep the window size across a switch; one inert rule. | A11-11, A15-09, A17-21, A15-10, A15-13 |
| UA-112 | both | SEQ grouping, RAGA | Groupings differ by theme; pixel RAGA is a knob despite many named values. | HPV:1547-1565 | RAGA drop-down in pixel; same grouping. | A11-19 |
| UA-113 | hardware | SEQ hidden sub-page | A second SEQ press flips a sub-page cued only by the LED colour and the LCD "seq n/2". | HPV:420-453, HPV:441-453 | Visible sub-page tabs or "SEQ 1/2" on the key. | A11-23, A01-11 |
| UA-114 | both | LFO RATE sync/free | Pixel shows the sync/free tick and prefix; hardware shows neither (decision D3 still open). | HPV:487, HPV:1380; PFV:478-480, PFV:583-589 | Apply the D3 ruling to both themes. | A16-14, A17-14, A14-08 |

#### Firmware faithfulness

| ID | Theme | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|
| UA-115 | both | XMOD operator 0, modifier operator 0 | They read "SUM" and "NONE"; the firmware says "off". | parameters.cc:81, parameters.cc:127; synth-1x.png, mod-1x.png | Rename to "off". | A12-03, A12-04 |
| UA-116 | hardware | RAGA placement | RAGA sits under "scale" on SEQ; the firmware puts it on the PART page, where the plug-in has none. | HPV:1264-1266, HPV:1547-1565 | Move RAGA into PART SETUP. | A12-20 |

UA-117 is not used (kept free so the numbering above stays stable if a medium item is split).

### Low

| ID | Theme | Area | Control / place | Defect | Evidence | Fix | Sources |
|---|---|---|---|---|---|---|---|
| UA-118 | both | Lists | Click outside an open list or dialog | It only closes and is swallowed (standard menu behaviour). | HPV:2065-2071, HPV:2680-2692; PFV:2133-2134, PFV:2197-2198 | Optionally pass the click through. | A02-12, A19-05, A19-25 |
| UA-119 | both | Lists | Open list | No visible close control or Escape hint. | HPV:2689, HPV:2694; PFV:2141 | "ESC CLOSES" in the title band. | A02-13, A09-08 |
| UA-120 | both | Lists | List titles | Engine ids and "(PLUG-IN)" / "NOT ON THE HARDWARE" read oddly. | HPV:2674, HPV:2694; PFV:2140 | Section + label titles. | A13-24 |
| UA-121 | both | Lists | List keys | Left/Right do not move between columns. | HPV:2217-2227, HPV:2517-2520; PFV:2886-2891 | Left/Right jump columns. | A20-16, A09-17 |
| UA-122 | hardware | Lists | Open list on part change | The list silently follows the newly edited part. | HPV:2208-2215 | Close the list on part change. | A20-04 |
| UA-123 | pixel | Lists | INIT popup | Only a full-canvas close hit exists, so a click on the popup padding closes it; the popup overhangs the PROGRAM box by 14 px. | PFV:2270-2290, PFV:2275 | Body swallow hit; match the box width. | A02-25, A09-15, A05-25 |
| UA-124 | hardware | Lists | listPage columns | Fixed name/choice/note columns leave the choice column mostly empty. | HPV:1971-2001 | Fit columns to content. | A03-12 |
| UA-125 | hardware | Gestures | Plain click on knob or number cell | A click with no movement still sends begin/end gesture to the host. | HPV:2306, HPV:2378 | Begin the gesture on first movement. | A17-03 |
| UA-126 | both | Arrows | Arrows at range ends | Not dimmed at the first or last value. | HPV:931, HPV:960; PFV:717 | Dim the dead direction. | A17-05 |
| UA-127 | both | Arrows | Wrap vs clamp | Save letters, gate keys and PROGRAM stepping wrap; all else clamps. | HPV:2776, HPV:2782; PFV:1624; PresetManager.cpp:853-873 | Declare which wrap (name lists) and which clamp (values). | A10-24, A17-06 |
| UA-128 | both | Gestures | Sideways scroll | Pixel uses deltaX, hardware ignores it. | HPV:2421-2471; PFV:2812 | Pick one rule. | A10-16 |
| UA-129 | both | Gestures | Right-click | Acts as a left click. | HPV:2254-2312; PFV:2703 | Ignore right-click on controls. | A10-20 |
| UA-130 | both | Gestures | `kStepDragPixels` comment | Says scaled with UI size; KnobFeel says never scaled. | PageModel.h:19-21; KnobFeel.h:10-13 | Fix the comment. | A10-25 |
| UA-131 | hardware | Gestures | SEQ gate key | One click sets gate and tie in two gestures. | HPV:1488-1505 | One gesture pair. | A20-12 |
| UA-132 | both | Gestures | Wheel remainder | `wheelRest` carries across controls. | HPV:2423; PFV:2815 | Reset it when the control changes. | A19-17 |
| UA-133 | hardware | Gestures | DATA lookup | DATA is identified by `label == "data"`. | HPV:2264 | Use a Kind or flag. | A19-18 |
| UA-134 | both | Hit-testing | Knob hit areas | Hardware area runs down over the label; pixel hit is 4 px left and 5 px right of the circle. | HPV:615-645; PFV:573 | Stop at the label; symmetric hit. | A19-14, A19-23 |
| UA-135 | hardware | Affordance | MOD AMOUNT bar | Only the help line says it can be dragged (no handle); its brightness shows selection, not value. | HPV:1434, HPV:1464-1467 | Value/centre mark; selection on the row only. | A01-07, A07-23 |
| UA-136 | hardware | Affordance | Save page letters | Letters step by drag/wheel with no up/down mark (the current letter is highlighted). | HPV:2764-2788 | Add the Number mark. | A01-19 |
| UA-137 | hardware | States | LED colour-only states | Gate/tie/rest, sub-page and edited vs sounding differ only by green vs orange. | HPV:1213, HPV:1281, HPV:1496-1512 | Add a second cue (shape, blink or legend). | A01-20, A08-12 |
| UA-138 | hardware | Affordance | OPTIONS/EXTRAS key second press | Returns to the previous page, a hidden toggle. | HPV:441-453 | Light the key and say "press again to go back". | A01-12 |
| UA-139 | pixel | Arrows | MIDI CHANNEL arrow | At keysX+50, nearer the key-range text than the channel; hit 11 px on a 12 px row. | PFV:1419, PFV:1432 | Move it next to the value. | A17-13 |
| UA-140 | pixel | Arrows | CARD SETTINGS arrow | 5 x 3 arrow beside 7 x 4 ones in the same row. | PFV:705-707, PFV:717, PFV:1343-1356 | One arrow size per control height. | A17-12, A18-23 |
| UA-141 | hardware | Arrows | Arrow insets | Drop arrow at w-13, number mark at w-12, dropKnob arrow at x+38: ragged arrow column. | HPV:851, HPV:910, HPV:931, HPV:937, HPV:960 | One arrow inset constant. | A04-19, A17-09, A18-13 |
| UA-142 | hardware | Save | Save page FILE path | Drawn as a field but not a control. | HPV:2819-2826 | Plain text, or make it selectable. | A01-18 |
| UA-143 | hardware | States | SAVE key | Has no LED beside keys that do. | HPV:1284 | Accept or add one. | A07-16 |
| UA-144 | hardware | States | LOAD / UP / DOWN | No disabled state. | HPV:1927-1943 | Grey when unusable. | A07-20 |
| UA-145 | hardware | Readouts | RESCAN, INIT | No notice on the LCD. | HPV:1941-1943 | Notice on the LCD. | A11-31 |
| UA-146 | hardware | State sync | Part LED flash | Every part that has played flashes when the editor opens (`seenTriggers` starts empty); the owner is read at tick time, so a stolen voice can flash the wrong part. | HardwarePanelView.h:274; HPV:517-529 | Seed from the counters; record the part with the trigger. | A20-07, A20-08 |
| UA-147 | hardware | State sync | Repaint | Every change re-renders and resamples the whole canvas and rebuilds every accessibility proxy. | HPV:488-539, HPV:2004-2018 | Repaint changed regions only. | A15-18, A20-09 |
| UA-148 | hardware | Readouts | Accessibility | The screen-reader value is the raw display string (note numbers, no units) and no value-changed notification is sent. | HPV:198, HPV:281, HPV:481-488; no `notifyAccessibilityEvent` in source | Same formatter as the display; notify on change. | A14-19, A20-20 |
| UA-149 | hardware | State sync | SEQ GATE row | No playhead on the GATE row (NOTES and VELOCITY are right). | HPV:1470-1512 | Add the playhead. | A20-13 |
| UA-150 | hardware | Resize | Snapshot naming | options-fitted-0h75x.png is 1008 x 648 (1x). | hardware options-fitted-0h75x.png | Rename or force 0.75x in the test. | A15-21 |
| UA-151 | hardware | Grid | Small offsets | DATA label at y 130 off its neighbours' baseline; MODIFIERS help line steps 12/18/18; last-column chips 1 px off centre in 58 px columns; SYNTH edge chips 3-4 px from frames; ENV/LFO divider mid-column at e1(12)+30. | HPV:827-831, HPV:886, HPV:1243, HPV:1385, HPV:1463-1467 | Shared baselines, one pitch, column-line dividers, equal insets. | A04-07, A04-10, A04-16, A04-21, A04-22 |
| UA-152 | hardware | Grid | PARTS vs VOICES heights | 7 vs 9 lines; the comment "as the VOICES table" is wrong. | HPV:1663 | Same height or fix the comment. | A04-15 |
| UA-153 | hardware | Grid | LIBRARY TAGS vs list | 8 vs 14 lines. | HPV:1882, HPV:1904 | Match heights. | A04-24 |
| UA-154 | hardware | Grid | Arp MODE column | 178 px, not the agreed 180. | HPV:1519, HPV:1530 | 180 px. | A16-19 |
| UA-155 | hardware | Grid | KEY RANGES keyboard | kx = 56 and 7 px per note relate to no grid line. | HPV:1703 | Align its ends to columns or accept. | A18-11 |
| UA-156 | hardware | Grid | Half chips | 22 px, a third of a chip width. | HPV:877, HPV:1634-1642 | Declare the size or align. | A18-16 |
| UA-157 | hardware | Grid | Sparse surfaces | Empty band between FILE and SAVE/CANCEL; dead space under LIBRARY TAGS; uneven ACTIONS spacing; 180 px MOD SOURCE/DEST columns for short names; sparse SEQ ARP/LENGTH boxes. | HPV:1393-1394, HPV:1546-1566, HPV:1880-1899, HPV:1926-1947, HPV:2819-2830 | Tighten and space evenly. | A03-13, A03-15, A03-17, A03-18, A03-22 |
| UA-158 | pixel | Grid | Plate margins | Top 8, sides 10, bottom 6. | PFV:30-34 | Equal margins. | A05-10 |
| UA-159 | pixel | Grid | MOD matrix columns | Space right of the bar (552-617) unused except slot 14. | PFV:1136-1158 | Use it or narrow. | A05-11 |
| UA-160 | pixel | Grid | Maker's print | Decorative text filling a hole, centred at 592 on SYNTH and elsewhere on MOD, MID ink over dither at 2.24:1. | PFV:1045-1053 | One x, solid backing or LT ink. | A03-24, A05-09, A08-25 |
| UA-161 | pixel | Grid | OPTIONS popup | Left edge 370 is on no grid line (right edge matches SETUP). | PFV:46 | Left edge on a grid line. | A05-26 |
| UA-162 | pixel | Grid | Voice card EDIT / MIX / OWN | 30 px buttons at 32 px pitch leave no visible gap. | PFV:1292-1293 | Standard gap. | A18-20 |
| UA-163 | pixel | Grid | Tag buttons | 52 px in the library, 56 px in the save dialog. | PFV:1828, PFV:1971 | One tag size. | A18-24 |
| UA-164 | pixel | Grid | VOICE ALLOCATION readout | 62 x 30, off the pitch. | PFV:1365-1401 | Fit to the pitch. | A18-25 |
| UA-165 | pixel | Resize | 0.75x | `zoomHalves` is clamped to 2..6, so there is no 0.75x in pixel. | PFV:115, PFV:2648 | Allow it or drop it from the size list. | A05-29 |
| UA-166 | hardware | States | Two "cannot use" looks | Disabled chips greyed, inert chips struck. | HPV:809-818, HPV:877-908 | One disabled look. | A01-10, A07-28 |
| UA-167 | pixel | States | Disabled lit option | MID fill with D1 text still looks usable. | PFV:684, PFV:702 | Strike or dimmer text. | A07-27 |
| UA-168 | hardware | Contrast | Keyboard C labels | 131518 on 7a7e85 at 4.49:1, sitting on key dividers. | HPV:1705-1714; multi-1x.png | Lighter keys or labels under the keyboard. | A08-10 |
| UA-169 | pixel | Contrast | Header style 9, selected mod row | White on ff3a2a at 3.56:1; off segments VHALO on VON at 2.78:1 on the highlighted row. | PixelGfx.cpp:18; PFV:512-515, PFV:1146-1155 | Black title; black off segments. | A08-19, A08-24 |
| UA-170 | both | Resize | 1.5x and 2x glyphs | Columns widened 2,1,2,1,2 give mixed 1 and 2 px stems at 1.5x; hardware 2x is the 1x image doubled, coarser than 1.5x. | HPV:38-40, HPV:357-358, HPV:573-584, HPV:2010-2011; PixelGfx.cpp:641-652 | Purpose-drawn 1.5x font; accept or add 2x sprites. | A08-21, A15-05, A15-17 |
| UA-171 | both | Labels | Lowercase descenders | The 5 x 7 cell has no descender row, so "g" reads as "9". | PixelGfx.cpp:47-50; pixel extras-1x.png | Upper case for plug-in-only text. | A08-22 |
| UA-172 | both | Labels | dB spelling | "dB", "DB" and "db" for one unit. | HPV:100, HPV:486, HPV:1071, HPV:1871; PFV:473 | Exempt units from case changes. | A13-27, A14-07 |
| UA-173 | both | Labels | Labels per theme | Same knobs and arp heads named differently (VOICING/VOICE, BALANCE/BAL, ATTACK/ATK, DIRECTION/DIR, PATTERN/RHYTHM, DIVIDER/STEP). | HPV:1263-1266, HPV:1309-1387, HPV:1522; PFV:1055-1058, PFV:1497-1498 | One label table. | A13-11, A11-15, A11-16, A17-16 |
| UA-174 | both | Labels | TRIG / E+LFO | "+" reads as a sum; "free" reused. | HPV:1381-1384; PFV:480 | Arrows, one word. | A13-12 |
| UA-175 | both | Labels | FILTER ENV 2 / LFO 2 | Amount knobs carry only the source name (firmware: env2~vcf). | HPV:1352-1384, HPV:1365 | "ENV2 AMT". | A13-13, A12-23 |
| UA-176 | hardware | Labels | VOICES twice | "VOICES" table and "VOICES" count row, with a jargon note. | HPV:1668, HPV:1700 | "VOICE COUNT". | A13-18 |
| UA-177 | both | Labels | MIDI channel and note names | Wording and note-name case differ by theme; channel 0 reads "all" (firmware "omni"); note 0 reads "C-1" (firmware "C-"). | HPV:1668, HPV:1675-1677; PluginParameters.cpp:78-81, PluginParameters.cpp:177; multi-1x.png | One wording; decide C-1 vs C- and all vs omni once. | A13-19, A12-14, A14-14, A14-15, A12-12 |
| UA-178 | both | Labels | Slot naming | SLOT 01 vs SLOT 1, DEST vs DESTINATION, PAGE reused. | HPV:1392; PFV:1189 | One form. | A13-23 |
| UA-179 | pixel | Labels | "X MOD WHEEL" | Reads as cross-mod. | PFV:1158 | "x WHEEL". | A13-25 |
| UA-180 | hardware | Labels | LIBRARY UP / DOWN, TAGS, FILE | UP/DOWN page by 14 rows with a wrapped legend; FACTORY is not a tag; FILE holds a source ("ROM"). | HPV:1880-1916, HPV:1932-1947; library-1x.png | PAGE UP / PAGE DOWN; column SOURCE. | A13-28, A13-29 |
| UA-181 | pixel | Labels | Voice card EDIT | EDIT selects the owning part; "PART1" lacks a space. | PFV:627, PFV:1288-1291 | "GO TO PART"; "PART 1". | A13-32 |
| UA-182 | hardware | Labels | LCD names | "Xtra", "pmod" match no visible label; a 24+ character section+label would glue on the value. | HPV:1071, HPV:1078, HPV:1097-1098 | Derive from visible labels; pad and cut the label first. | A13-34, A14-17 |
| UA-183 | both | Labels | SMR4 jumper | 24 / 12 is agreed; other places still say 4-POLE or "24 db 4-pole"; with mixed or no SMR4 cards neither OPTIONS button is lit and no reason is shown; the OPTIONS row is an all-SMR4 setter labelled like the per-voice one. | HPV:1634-1655, HPV:1635, HPV:1856-1873; PFV:2379-2386 | Agreed wording everywhere; "MIXED" / "NO SMR4"; label "ALL SMR4". | A13-07, A16-22, A06-10 |
| UA-184 | hardware | Readouts | GROOVE AMOUNT, LATCH, JUMPER | Bare numbers with no unit or range. | HPV:1640-1650, HPV:1696-1698 | Units and range in the LCD text. | A14-11 |
| UA-185 | both | Labels | Chip text padding | Text is cut by character count, so ARPEGGIO and PER PART touch both chip edges. | HPV:809-813, HPV:812; seq-1h5x.png, multi-1x.png | Fit by pixel width with padding. | A15-19, A14-13, A17-19 |
| UA-186 | both | Duplicates | Repeated information | PATTERN text line repeats the drop-down; MOD help repeats the notes; PARTS VOICES row repeats the VOICES chips; MOD PAGE buttons and band both state the slot range; MASTER and SET ALL HARDWARE are two routes to one result. | HPV:1464-1467, HPV:1536-1544, HPV:1678-1681, HPV:1700, HPV:1760-1778; PFV:1119-1120 | Keep one of each, or explain. | A06-18, A06-35, A06-08, A06-05, A06-32 |
| UA-187 | both | Parity | OUT gain place | Pixel header vs hardware SYNTH page, among patch settings. | HPV:1368-1369; PFV:907 | One always-visible place outside the patch. | A11-14, A12-30 |
| UA-188 | hardware | Parity | Library details, arp step | No author or comment shown; no playing-step highlight on the arp pattern text. | HPV:1543, HPV:1902 | Details strip; step strip. | A11-06, A11-20 |
| UA-189 | both | Parity | Pattern grammar, card settings, note flash | Two gate/tie editing grammars; card settings inline on hardware but in a list on pixel; the part note flash exists only in hardware. | HPV:1470-1569, HPV:1571-1640; PFV:2183-2250; `partFlash` only in HPV | Choose one of each. | A11-22, A11-26, A20-21 |
| UA-190 | both | Resize | Host resize and refit | The editor is never resizable (host corner dead); the fit runs once and only steps down, so moving to another monitor does not refit. | no `setResizable` / `setResizeLimits` in source; PluginEditor.cpp:110-118 | Resizable with a snapping constrainer; refit on display change. | A15-15, A15-16 |
| UA-191 | both | Firmware | Names and order | "VELOCITY" (firmware velo); YAM sources shown as raw ids; OSC "SHAPE" (firmware wave); ARP heads OCTAVE/DIVIDER/NOTES (firmware range/grid/patt len); PART SETUP, MIXER, LFO (rate first) and modifier column order differ from firmware. | parameters.cc:110; HPV:1264-1266, HPV:1352-1384, HPV:1449, HPV:1516-1565; synth-1x.png | Firmware words and order where the page imitates the firmware. | A12-05, A12-29, A12-24, A12-27, A12-21, A12-22, A12-25, A12-26 |
| UA-192 | hardware | Firmware | Page set and LCD layout | Page grouping is a plug-in arrangement unlike the firmware's 8 groups, with no note; the LCD does not use the firmware's 4-cell label/value layout. | HPV:1068-1100, HPV:1272-1285 | Note it as a plug-in layout; optional firmware LCD layout. | A12-17, A12-31 |

---

## 4. Unverifiable but plausible and important

The verifier did not open the cited code or snapshot for these; each is worth one targeted check.

- A09-06 (hardware): with a list open, Left/Right, +/- and Return may act on hidden controls under the list (HPV:2517-2563).
- A09-07 (hardware): digit keys 1-6 change part while a list is open, so the open list may edit another part's parameter (HPV:2210-2215, HPV:2565-2572). Same family as UA-019.
- A09-11 (pixel): on the PRESET page every printable key, space included, may go into search (PFV:2914-2946).
- A06-11 (hardware): ALLOCATION and VOICING may contradict each other (HPV:1264, HPV:1684-1691; Extras.cpp).
- A06-29 (pixel): OPTIONS VOICES row and EXTRAS ROUTING may be one setting in two places with different wording (PFV:2344-2354).
- A11-05 (both): tag filter is single-select standard tags on hardware, multi-select with custom tags on pixel (HPV:1880; PFV:1872).
- A11-21 (hardware): step LEDs may ignore steps 17-32 (HPV:1481).
- A13-16 (pixel): RHYTHM step numbers 10-16 may run together (pixel seq-1x.png); A05-17 makes the same claim from PFV:1475-1520.
- A13-22 (pixel): SLOT box destination "OSC 1+2" may show "OSC1+" (pixel mod-list-destination-2x.png); same family as UA-014.
- A05-03, A05-07, A05-08, A05-12, A05-13, A05-16, A05-19, A05-20, A05-21 (pixel): further grid offsets in header PAGE buttons, MIXER vs ENV1 columns, wells, MOD row 2/3 boxes, MULTI widths, CLOCK/SCALE/ARP STEP wells, EXTRAS edges and PRESETS gutters.
- A10-07 (both): OUT gain steps 0.1 dB on hardware and 0.5 dB on pixel (PFV:407-446).
- A19-04 (hardware): SLOT number wheel notches could be lost between renders (HPV:2072-2096, HPV:2427-2434); needs a runtime test.
- Remaining low unverifiable rows (no further detail here): A01-25, A02-23, A02-24, A03-25, A03-26, A04-25, A05-02, A05-04, A05-05, A05-15, A05-22, A05-27, A06-04, A06-07, A06-12, A06-13, A06-14, A06-20, A06-21, A06-24, A06-25, A06-26, A06-27, A06-31, A06-33, A07-14, A07-15, A07-24, A07-25, A07-26, A07-29, A09-12, A09-13, A09-14, A09-16, A09-20, A10-23, A10-26, A11-17, A11-24, A11-25, A11-28, A12-08, A12-10, A12-18, A12-28, A15-20, A16-10, A16-24, A20-17, A20-18, A20-19.

---

## 5. Rejected

| ID | Claim | Reason |
|---|---|---|
| A01-17 | OPTIONS THEME PANEL click does nothing | PANEL is the lit current theme; clicking the current radio choice doing nothing is normal. |
| A02-16 | LIBRARY opens far from its key | It is a full page in the display area, not a popup. |
| A02-17 | SAVE page far from its key | A page, and SAVE/CANCEL sit near the pointer. |
| A02-28 | PresetBrowser menus | Information only (an anchored PopupMenu exists). |
| A03-20 | KEY RANGES bars for only 2 parts | Spec decision (line 299): bars for at most 2 parts, number cells stay. |
| A06-06 | KEY LOW/HIGH cells duplicate the bars | Keeping both was decided; no unasked removals. |
| A06-09 | SVF/4P/SMR4 rows | The spec chose the three card rows kept together. |
| A06-15 | LCD part line duplicates the panel | It mirrors the hardware LCD. |
| A06-16 | LCD page name duplicates the panel | Same: a hardware-faithful readout. |
| A06-28 | SIZE key duplicates OPTIONS SIZE | Intended shortcut. |
| A06-34 | LIBRARY legend, LOAD and double-click | Normal; not a defect. |
| A08-26 | EurekaLookAndFeel palette contrast | Not on screen: the editor creates only the two theme views (PluginEditor.cpp:31-32). |
| A10-06 | Number-cell step sizes | The wheel stride with snapping and Shift = 1 is the agreed knob feel. |
| A10-21 | Shift fine-mode coverage | Exactly the agreed rule. |
| A11-12 | SIZE key duplicates the OPTIONS row | Intended shortcut (same ruling as A06-28); the wrap defect is UA-067. |
| A11-27 | KEY RANGES bars for at most 2 parts | Agreed limit (spec line 299). |
| A11-30 | Scope placement differs by theme | A deliberate design difference. |
| A12-02 | ARP MODE "KEYS" | The spec fixes the values as keys, arpeggio, pattern (spec line 121). |
| A12-07 | EXTRA "pan" destination | Disclosed, headed EXTRA and gated. |
| A12-09 | Mod list group heads | Disclosed plug-in addition in firmware order. |
| A12-11 | Arp PATTERN picture on list lines | Agreed in the spec. |
| A12-15 | No "chain" mode | Documented in code; acceptable. |
| A14-16 | Readout case "EXTRA off" | Only the LCD fixed value; upper-case cells and lower-case LCD are the chosen styles. |
| A14-21 | Redraw after automation | The redraw is correct; the residual is UA-025. |
| A16-11 | PATTERN gate | Decision D5 is open; not a defect until ruled. |
| A16-12 | SIZE | Decision D6 is open. |
| A16-13 | LFO RATE knob feel | Decision D3 is open. |
| A16-15 | Wheel on drop-downs coalesces notches | `wheelSteps` counts whole notches, so it is still one choice per notch. |
| A18-01 | Button height across themes | The themes use different pixel units; the in-theme case is UA-075. |
| A18-17 | MODIFIERS box contents | The box holds 12 drop cells; the help text is below them. |
| A18-22 | Pixel card PART control type | The 36 x 36 well with an arrow is the pixel drop-down; the type is right. |
| A18-27 | Lit vs unlit chips differ | One `chip()` draws every chip; MIX/OWN look different because they are inactive. |
| A18-29 | Rounded-corner code | Not shown in either live theme; dead code. |
| A19-11 | Only two parts get key-range bars | Agreed limit (spec line 299). |
| A19-12 | KEY RANGES hit maths at 0.75x and 2x | `toBase` maps those sizes correctly. |
| A19-16 | mouseUp target after a VIEW hold | Reverting on release is the designed peek. |
| A19-22 | Pixel pointer return after drag | Returning the pointer to the press point is right; hardware is the outlier (UA-015). |

A16-06 was rejected by V3 and is overturned (confirmed, in UA-052), so it is not in this list.
