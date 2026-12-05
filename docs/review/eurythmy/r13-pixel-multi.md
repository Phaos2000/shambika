# R13 - pixel faceplate MULTI page as one whole (all sizes)

Scope: drawMultiPage, D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp lines 1083-1282,
buttonRow lines 52-72, Canvas::button in D:\000 software projects\eureka-vst\plugin\source\PixelGfx.cpp 527-539.
Snapshots: multi, multi-2parts, multi-cards, multi-cards-edit, multi-hardware at 1x / 1h5x / 2x.
Coordinates are 1x canvas pixels unless stated. Pixel reads were done by decoding the PNGs.

Already covered elsewhere and not repeated: card / part-box grids (R02-07, P5), card knob vertical
centring (R02-13), text insets in the black windows (R05-2, R07-7, R07-11), "PART" titles (R04-10).

| id | theme | page | sizes | finding | severity |
|---|---|---|---|---|---|
| R13-1 | pixel | multi | all | Voice-card OUT button runs under and past the card frame | high |
| R13-2 | pixel | multi | all | VOICE ALLOCATION / MIDI seam at x 156/161 matches no seam on any page | medium |
| R13-3 | pixel | multi | all | Middle band at y 226 and knob lines 183 / 257 are off the declared row grid | low |

## R13-1 Voice-card OUT button overruns the card frame (high)

- Measured, multi-1x.png row 178-196, card 2 (x 114, w 98, frame columns 113 and 212): EDIT
  outline 153-184, OUT outline 186-213. The frame at x 212 overdraws OUT's right bevel column,
  and OUT's black outline shows at x 213, outside the card, in the 6 px gap between cards.
  Same on cards 1, 2, 4, 5 (frames 108, 212, 421, 525, black at 109, 213, 422, 526); cards 3
  and 6 (w 99) end with the outline on the frame (0 px clear). 1h5x: frame 318-319, outline at
  320. 2x: frame 424-425, outline 426-427. The left side of the same row has the knob centre
  22 px from the card edge (ticks reach x + 38, 1 px from EDIT's outline at x + 39).
  Every other button row on the plate keeps 1-3 px inside its frame (header row 70: PART box
  1 / 1, PAGE 2 / 3, SETUP 1 / 1).
- Cause: `buttonRow (x + 38, w - 38, { "EDIT", "OUT" })` (line 1165). Natural widths are
  width7 + 8 = 30 and 26, plus a 4 px gap = 60; the slot gives w - 4 = 56, `room` is clamped
  to 0 (line 62), and the row is laid out 4 px wider than its slot, so it runs 2 px past the
  card's inner edge.
- Why it breaks the rule: a control crosses the border of the group it belongs to; the frame
  no longer encloses its parts, and only this row on the plate does it.
- Fix: in buttonRow line 59 use `Canvas::width7 (s) + 6` (rows with spare room are unchanged,
  because `room / n` absorbs the 2 px; only over-full rows shrink), which makes the card row
  exactly fit (56); and move the card knob to `x + 21` (line 1117) so its ticks end at x + 37,
  1 px clear of EDIT. Result: 1 px clear on both sides of the button pair, matching the header
  boxes. Alternative if label padding must stay: drop the gap between EDIT and OUT to 2 for
  this row only (add a gap argument to buttonRow).

## R13-2 VOICE ALLOCATION / MIDI seam at 156/161 matches nothing (medium)

- Measured: frame columns at x 156 and 161 run y 226-392 (allocation) and 226-320 (MIDI box)
  in every multi snapshot (186-190 frame pixels per column). Scanning every pixel-theme 1x
  snapshot, no other page has a vertical frame at 156 or 161. The page column seams in use
  elsewhere: 124/129 (header PART, mod, seq), 162/167 (synth OSC 1 | OSC 2), 200/205,
  276/281, 314/319, 320/325, 364/369, 398/403, 480/485, 586/591. The voice cards above meet
  at 108/113 and 212/217, so the seam also matches nothing on its own page.
- Cause: `allocW = 146` (line 1198), not a multiple of kPitch; `keysX = kLeft + allocW + kGap`.
- Why: the page's one major vertical division is placed on a value of its own; turning from
  SYNTH to MULTI moves the left column edge by 6 px for no reason.
- Fix: `allocW = 4 * kPitch` (152): frames at 162/167, the synth OSC 1 | OSC 2 seam.
  keysW becomes 462, so the six part boxes get an integer pitch (462 + 6) / 6 = 78, w 72, at
  x 168, 246, 324, 402, 480, 558: all even (removes the odd x the 1.5x rounding trips on,
  R02-02 / R02-07) and equal widths. Cost: the MIDI rows lose 6 px: text at keysX + 6, bar at
  keysX + 98 (worst-case 15-character text ends at keysX + 95), name at keysX + 360 with
  `substring (0, 15)` (lines 1250, 1265, 1267). The description well gains 6 px: wrap at 24
  (line 1231). This refines P5 for the bottom row; the card grid (pitch 104) still differs.

## R13-3 Middle band and knob lines off the row grid (low)

- Measured: cards 112-218 (`cardH = 106`, line 1088), allocation and MIDI bands start at
  y 226 (`y2 = cardY + cardH + 8`, line 1198). The declared rows are kRowY 112 / 184 / 256 /
  328 (line 32); 226 is none of them. Knob centre lines on this page: 183 (cards), 257
  (allocation), 359 (part boxes); on synth, seq and mod: 143, 215, 287, 359. Only 359 is shared,
  so the MODE / UNISON knobs and the card knobs jump on a page turn.
- Why: the page keeps the 8 px row gap but not the row positions, and the offset is nowhere
  declared.
- Fix: the content does not fit two declared rows (the six MIDI lines need 72 px plus a band,
  rows 2 alone give 64), so declare it: `constexpr int kMultiMidY = kRowY[0] + 106 + 8;` beside
  kRowY with a comment that the MULTI page uses a 106 px card row, and use it for y2 and keysH.
  If the cards later grow to two full rows (cardH 136, knob line 215), the band moves to
  kRowY[2] only once the MIDI table moves into the part boxes.

## Checked and not reported
- Bottom edges: allocation box and part boxes both end at 392; MIDI box ends 320, 8 px above
  the part row (the page row gap).
- MODE well centre 258 against knob centre 257; part-box knobs symmetric (18 / 18 from each edge).
- MIDI row gaps text-to-bar 17 / bar-to-name 6 with "g9", but 5 / 6 with the longest 15-character
  text: content-driven, dropped.
- 4P and SMR4 card lines (multi-cards, multi-cards-edit) fit the 14-column window at all sizes.
- save-multi-dialog is drawn over the synth page; covered by R02's dialog check.
