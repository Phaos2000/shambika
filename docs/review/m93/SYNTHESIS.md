# Colour council (m93) - synthesis
Complaint: "the synth is SO greyscale". Ten papers: council-01 to council-10 in this folder.
Pictures: D:\000 software projects\eureka-vst\mockups\colour\compare-hardware-synth.png,
compare-hardware-mod.png, compare-pixel-synth.png (same folder: each variant at full size). They are real m75
snapshots with only the named inks swapped; variants 1 to 4 include both accessibility fixes.

## The vote
- 9 of 10 favour option B: one "live" colour for everything that is active. Colour means state, not decoration.
- Member 6 wants colour per modulation source instead (a MOD-page extra, compatible with B).
- Option A (a colour per section) survives only as faint tints on title strips, off by default (2, 9, 10).
- Option C (coloured knob caps) is rejected: 3/10 from engineering, weak at small sizes, colours every control.

## Agreed core
1. One accent per theme, taken from that theme's own lights (LCD or LEDs on hardware, display or gold on pixel).
2. The accent marks: selected chips, value bars, the edited row and part, the lit lights. Nothing else.
3. Dark text on accent fills (0a0b0d on hardware, 101418 on pixel). White on an accent fails.
4. Red stays reserved for clip, error and warnings.
5. One palette table drives both themes, by role (accent, accent dim, activity, section tints), so v1.2
   loadable themes only swap the table. Land it after the other session's edits to HardwarePanelView.cpp
   and PixelFaceplateView.cpp merge.

## The open choice: which accent
| Variant | Hardware | Pixel | Backed by | For | Against |
|---|---|---|---|---|---|
| 1 Lime | 9ed028 (LCD b4e61e one step darker) | teal 5ff0c8 | 2, 3, 9 | matches the display, zero new hues | green on green: blurs with the LCD and the green lights |
| 2 Amber | f09a1e (existing LED ink; f0b440 if more contrast is wanted) | gold d8b04a | 5, 8, 4 | separates "state" from "display"; colour-blind safe next to blue | the amber light loses its old "note activity" meaning |
| 3 Part hue | hue of the edited part (part 2 teal 3cc8b4) | same, frames follow | 7 | most colourful; shows which part you edit | accent changes as you switch parts; 6 hues to keep legible; most code |
| 4 Amber + section tints | as 2, plus tinted title strips | as 2, plus tinted frames | 2, 9, 10 | helps find sections | a second colour system; only as an option, off by default |

Member 1's variant (green = selected, orange = activity, as on the real unit) is today's scheme made larger;
it is the pair member 4 shows to be indistinguishable for red-green colour-blind users, so it is not mocked.
Recommendation: variant 2 (amber on hardware, gold on pixel). It is the only accent that never competes with
the display, it reuses inks both themes already have, and it passes the colour-blind check. Keep variant 4's
tints as a switchable extra for later; treat variant 3 as a v1.2 theme feature.

## Two accessibility fixes (do these whichever accent wins)
1. Part lights: green 3cdc3c (selected) and orange f09a1e (note activity) both turn yellow under protanopia
   and deuteranopia. Fix: selected = the accent, note activity = blue 5aa8e6 (distinct in all three
   simulations), or keep the hues and add a blink or shape difference.
2. Dim legend grey 7a7e85 on body 272a2e is 3.5:1, below the 4.5:1 needed for small text. Raise it to 8a8e95.

## Where colour goes, and never goes
Hardware theme - goes:
- Selected chip fills (FREE, LP, OFF and the like): accent fill, dark text. Today they are near-white f6f6f2.
- Value bars: MOD amount bars, key-range bar of the edited part, sequencer step and value bars.
- Edited row: an accent marker on the row's left edge. Edited part: its light.
- Lights: selected part and current page in the accent; note activity in blue.
- Optional (variant 4): title strips of OSC, MIXER, FILTER, VOICE LFO, OUT, ENV, LFO, MOD.
Hardware theme - never: knob caps and bodies, legends and labels, frame lines, the panel plate, drop-down
text, the logo, title strips of control groups (PART, PART SETUP, PAGE, SETUP, PROGRAM), the LCD (keeps
its yellow-green).
Pixel theme - goes:
- Selected chips (LP, FREE), the edit cursor label, the selected part number, the current page tab, lit lights.
- Displays, the scope and MOD rows stay teal (they already are).
- Optional (variant 4): frames of OSC, MIXER, FILTER, VOICE LFO, ENV + LFO.
Pixel theme - never: knob bodies, plate and wells, legends at rest, any colour outside the indexed palette
(check-palette.js enforces this). Red frames of control groups stay red.

## Palette (hex)
| Role | Hardware | Pixel |
|---|---|---|
| Accent, variant 1 | 9ed028 | 5ff0c8 |
| Accent, variant 2 (recommended) | f09a1e | d8b04a |
| Accent, variant 3 (parts 1-6) | f0a33a 3cc8b4 f0647a a6d84a 5aa8f0 b08cf5 | same; deep frame for part 1: 4a2e0c |
| Accent dim (track, fill behind) | 5e7a1a lime / 3a2610 amber | 2f8f78 teal / 5a4818 gold |
| Note activity | 5aa8e6 | 5ff0c8 |
| Text on accent | 0a0b0d | 101418 |
| Dim legend grey | 8a8e95 (was 7a7e85) | 808084 (unchanged) |
| Warm tint (OSC, MIXER) | 4f4636 | 5a3a12 |
| Olive / teal tint (FILTER, VOICE LFO, OUT) | 44503a | 1f5a4e |
| Slate tint (ENV, LFO, MOD) | 384a58 | 2a3a6a |
| Neutral strip (control groups) | 474a50 (unchanged) | 5a1008 (unchanged) |
| Warning only | d83a2a | ff3a2a |

## Extras, not in the pictures
- Colour per modulation source family on the MOD page (6): envelopes e08a5a, LFOs 6fa8dc, modifiers b497e0,
  sequencer d6c070, performance 7fc79a. Decide after the accent; needs the pixel palette to grow past 16 inks.
- Warmer greys and a brighter LCD backlight (8): e.g. field 1c1f23 to 201e1b, LCD lit b4e61e to c8f028.
- Choice of LCD backlight tint (1, 7): stock yellow-green, amber, teal, white, blue.
- Pixel palette growth to 32 inks is a single careful change (masks, check-palette.js, snapshot baselines).

## Decision (M101, 2026-11-29)
Pixel theme: variant 4 (gold d8b04a accent + section tints on frames: OSC/MIXER warm 5a3a12, FILTER/VOICE LFO teal 1f5a4e, ENV+LFO slate 2a3a6a; control groups stay red), plus both accessibility fixes. Goes in round 4. Hardware theme: undecided (Q127 open).
Hardware theme (Q127 = D): variant 4, amber f09a1e accent + section tints on title strips (OSC/MIXER warm 4f4636, FILTER/VOICE LFO/OUT olive 44503a, ENV/LFO/MOD slate 384a58), note activity blue 5aa8e6, kGrey raised to 8a8e95. Both themes take their colours from one palette table (ready for v1.2 loadable themes). Round 4.
