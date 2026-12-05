# r19 - hardware panel SEQ and MULTI pages (all sizes)

Sources: `C:\Users\<user>\AppData\Local\Temp\hardware\seq-*.png`, `seq-arp-*.png`, `multi-*.png`,
`multi-cards-*.png` (1x, 1h5x, 2x); `D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp`
`seqPage` (lines 879-912), `multiPage` (914-960), `knob` (443-468), `key` (543-559), `plateLabel` (430-436).
Geometry at 1x: U 16, colX(c) = (4 + 4c) U, rowY(r) = (14 + 8r) U, PAD 2, FH 7; at 1.5x U 24, PAD 3, FH 10.

Not repeated here: R04-2 (SEQ split, no tie), R04-3 / R08-5 (NOTES / PATTERN names), R04-4 (MULTI card
separated from its settings), R07-5 / R07-6 (empty areas on MULTI 2/2, SEQ 2/2, MULTI 1/2 VOICES),
R08-3 (display line 1 repeats the section), R06-1 (knob disc offset), R03 gaps.

| id | theme | page | sizes | finding | severity |
|---|---|---|---|---|---|
| R19-1 | hardware | MULTI 2/2 | all | Controls with no effect are drawn as live; the page breaks the panel's own grey-legend rule | medium |
| R19-2 | hardware | SEQ 1/2 | all | The playing-step mark is the key-legend plate, the same mark as focus, part numbers and key names | medium |
| R19-3 | hardware | SEQ 2/2 | all | VELOCITY and GATE rows show no playing step; the NOTES row of the same pattern does | medium |

## R19-1 MULTI 2/2: controls with no effect drawn as live (medium)

- Theme hardware, page MULTI 2/2 (`multi-cards-1x.png`, `-1h5x`, `-2x`), all sizes.
- What: the panel declares one rule for a control that has no effect in the current setting: the knob
  rests at its first position and its legend is grey (`knob()` line 458, `ink[kGrey]` when `fixedValue`
  is set; used on the synth page, line 802-804, for FILTER MODE on an SMR4 part). MULTI 2/2 ignores it:
  - POLE MIX (row 0, labels y 256 at 1x / 384 at 1.5x) and FLAVOUR (row 1, y 384 / 576) are the 4P
    card's mode and flavour (`PluginParameters.cpp` lines 66-67, "_4p_mode", "_4p_flavour"); the engine
    applies them only on a 4P card and mutes them while the 4P MODES extra is off
    (`PluginProcessor.cpp` lines 284-285). In the snapshot all six FILTER CARD knobs on MULTI 1/2 are at
    frame 0 (SVF), so all twelve knobs do nothing, yet the twelve legends "VOICE 1..6" are in full
    legend ink (x 43..85 ... 361..405, same ink as the live PART SETUP legends at y 640).
  - SMR4 JUMPER keys (row 2, key top y 480, plates y 510..520 at 1x): with no SMR4 card the code drops
    the LED (`Led::None`, line 954) and notes "no smr4 card on this voice" (line 956), but the key body
    and its white plate are drawn exactly as a live key, the same as SYNTH / MOD at y 640.
- Why: one meaning ("this control does nothing here") is drawn two ways on one panel - grey on the
  synth page, full ink here - and on this page the only cue is a missing 8 px LED. Like does not go with
  like; twelve of eighteen controls on the page look editable and are not.
- Fix: `HardwarePanelView.cpp` `multiPage`, lines 949-950: compute `const bool fourP = page_model::cardOf
  (stored) == 1 && audioProcessor.extraOn (AdditionId::FourPoleModes)` (the same test as `PixelFaceplateView.cpp` line 1089) (move `stored` above line 949) and pass
  `fourP ? "" : "no effect"` as `fixedValue` with note `"only on a 4p card"`, as line 803 does. For the
  jumper key add an `active` flag to `key()` (line 543) that draws the plate in `ink[kGrey]` instead of
  `ink[kLegend]` in `plateLabel` (line 433), and pass `smr4` at line 954. Name the 4P card index in
  `PageModel.h` next to `kSmr4Card` (line 92), e.g. `k4PCard = 1`.

## R19-2 SEQ 1/2: playing step uses the key-legend plate (medium)

- Theme hardware, page SEQ 1/2 (`seq-1x.png`, `seq-1h5x.png`, `seq-2x.png`), all sizes.
- What: `seqPage` line 890 marks the playing step by calling `plateLabel` over the step number: a white
  plate with dark text, 9 x 11 px at 1x for "3" (x 188..196, y 254..264 under the knob at colX(2) 192;
  visible at x 188, y 256 in all three rows of `seq-1x.png`; 1.5x at 282..293, y 381..394). The same
  plate already means three other things on the same screen: every key legend (SYNTH ... SAVE at y 640,
  SIZE, VIEW), the PART numbers 1-6 beside the part keys (x 96..105 at 1x), and the focused knob
  (`knob()` line 456 draws the label as a plate while the knob is focused). So with step 7 touched while
  step 3 plays, a row shows two identical plates, and the playing step reads as a key.
- Why: one mark, four meanings. A running position is a state indicator; on this panel state is shown
  by LEDs (part LED orange/green, page LEDs, VIEW LED), not by plates.
- Fix: line 889-890: draw the panel's state mark instead, an LED sprite above the step knob,
  `gr.drawImageAt (sprites.ledGreen, g.colX (i) - g.LD / 2, g.rowY (r) - g.HK - g.U)` (y 192 at 1x:
  between the rule at rowY - 2U = 192 and the knob top 200 - check clearance; if it touches the rule,
  put it at `g.rowY (r) + 2 * g.U - g.U` left of the number, or ink the number `ink[kLit]` /green
  without a plate). Keep `plateLabel` for keys and focus only.

## R19-3 SEQ 2/2: VELOCITY and GATE rows show no playing step (medium)

- Theme hardware, page SEQ 2/2 (`seq-arp-1x.png`, `-1h5x`, `-2x`), all sizes.
- What: VELOCITY (row 1, y 352) and GATE (row 2, y 480) are the same note pattern as NOTES on 1/2
  (`pattern_velocity`, `pattern_gate`, `pattern_note`; one step = note + velocity + gate). NOTES passes
  sequence 2 to `steps` (line 897) and shows the playing step (plate on "3" at y 512 in `seq-1x.png`);
  VELOCITY and GATE pass -1 (lines 910-911), so the same step 3 is unmarked in both rows of
  `seq-arp-1x.png` (labels at y 384 and 512 plain). `stateHash` (lines 356-358) only tracks the step on
  `kSeq`, which covers both halves, so the cost is already paid.
- Why: three rows of one function drawn two ways depending on which half they landed on; like does
  not go with like. If R04-2 regroups the pattern onto one half this still has to be fixed.
- Fix: lines 910-911: pass `2` instead of `-1` (`steps (1, "VELOCITY", "pattern_velocity", "velocity", 2);`
  and the same for GATE), with whatever mark R19-2 settles on.

## Checked and not reported

- Section rules on SEQ 1/2 (three full-width rules 40..1048 at y 192, 320, 448), SEQ 2/2 (LENGTH 40..216,
  ARPEGGIATOR 296..600, one-column gap at col 3) and MULTI 1/2 (cols 0-5, 7-12, 14-15, gaps at cols 6 and
  13) sit on rowY - 2U and colX +- HK at 1x and 1.5x.
- Step labels 1..16 and MULTI labels VOICE n / PART n are centred on colX at all three rows; the jumper
  plates (y 512 text) share the knob-label line of the rows above (rowY + 2U).
- SMR4 JUMPER key top at rowY(2) with the LED at rowY - U matches every other row key (R03 list).
- No half-written PNGs; all 12 SEQ / MULTI files dated 01:19 and complete.
