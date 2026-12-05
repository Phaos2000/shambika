# Council 01 - hardware faithfulness: colour comes from light, not paint

## 1. Recommended plan
On the real Ambika almost all colour is emitted light: the yellow-green LCD (stock module, negative mode) and
15 green/orange bicolour LEDs (WP937GYW, 16 PWM levels each, colours time-multiplexed so they can also mix to
yellow). The panel itself is black with white print and plain dark knob caps. Mutable's other products follow
the same habit: plain panel print, plain caps, colour only in LEDs and displays (Shruthi and the Eurorack modules
lean on red/green or bicolour LEDs; this is from memory, not a checked source). So the true move is a variant of B
with the instrument's own two LED colours: green means "on / selected / this is where you are", orange means
"activity / second state / pending" (notes, unsaved, edit cursor). Make those lights larger and let them glow, put
one on every switched control, and tint value bars as dim LED light. Add a user-selectable LCD backlight
(stock yellow-green, Optrex green, OLED yellow, OLED white, TuBika blue), because those are real Ambikas people
built and it is the biggest coloured area on the panel. Section colours (A) and coloured caps (C) are borrowed
from Roland/Korg conventions, not from this instrument.

## 2. Where colour goes, and where it must not
Hardware theme - goes:
- LEDs: part LEDs (green = selected part, orange flash = note on that part, both = yellow), page/setup/program
  LEDs (green = current page), DATA-area LED. Add a soft halo (2-3 px at 25-35 percent) so a lit LED reads at 1x.
- Selected chips (FREE, LP, OFF/ON, voicing lists): keep the chip dark, light its legend green with a thin green
  under-rule, instead of today's white fill. White fill reads as paper, green reads as a lit switch.
- Value bars / knob position marks: dim green (LED at a low PWM level), the active (touched) knob mark full green.
- LCD: backlight presets above; the text-cursor block and edit underscore stay in the LCD's own colour.
- Unsaved star, "pending" states, sequencer playhead: orange.
Hardware theme - must not:
- Frame titles, panel legends, frame rules, knob bodies and caps, the logo: stay white/grey like screen print.
- No third hue. Red (d83a2a, ink 15) only for clipping/error, never decoration.
Pixel theme - goes:
- Same two meanings. Today it uses red part LEDs and red header rules (ff3a2a / 5a1008) and a teal scope.
  Proposal: part/page LEDs become green/orange like the hardware; the red header underline becomes the green
  "you are here" mark only on the active section header; the teal scope stays (it is a display, like the LCD).
- Both LCD strips take the chosen backlight preset.
Pixel theme - must not: no coloured knob bodies, no fills behind whole sections, no gold/brown decoration.

## 3. Palette (sits on the existing greys)
Existing, hardware (HardwarePanelView.cpp kInks): outline 000000, plate 0a0b0d, held 131518, field 1c1f23,
body 272a2e, lit 474a50, grey 7a7e85, legend f6f6f2, LCD back 0b0f04 / off 1b2607 / on b4e61e,
green 3cdc3c, orange f09a1e, red d83a2a.
Existing, pixel (PixelGfx.cpp kDefaultPalette): greys 000000 101418 2a2a2e 4a4a50 808084 c0c0c0 ffffff,
teal 0f2e28 2f8f78 5ff0c8, red 5a1008 ff3a2a, brown 4e2810 8c4c22, gold d8b04a, navy 000080.
Proposed (both themes share these values):
- LED green lit 3cdc3c (keep) - selected / current / on.
- LED green halo 1d4a1d - glow ring and dim value bars (about 30 percent of lit on the 1c1f23 field).
- LED orange lit f09a1e (keep) - note activity, unsaved, pending, playhead.
- LED orange halo 4a3010 - its glow ring.
- LED yellow (both on) e6c832 - part selected and playing at once.
- LED off lens 23261f - unlit LED, a touch warmer than field 1c1f23 so it reads as a lens, not a hole.
- LCD presets (back / off-dot / on-dot): stock 0b0f04 / 1b2607 / b4e61e (keep); green 041008 / 0c2a14 / 4cf07a;
  OLED yellow 050400 / 141100 / ffd23c; OLED white 040404 / 141414 / e8ecf0; blue 0a1a6a / 13258a / dfe8ff.
- Error only: d83a2a (keep).
Pixel: replace the two brown inks with green halo and orange halo (check brown is unused first), map the red
pair to error only.

## 4. Scores (hardware faithfulness)
- A, colour by section: 3/10 - no Mutable precedent; it is the Juno/808 cap idea and fights one-panel calm.
- B, one accent for everything active: 7/10 - right idea (light marks state), but the Ambika has two LED colours
  with distinct meanings, and one accent would lose the note/selection split.
- C, coloured caps by section: 2/10 - Ambika caps are plain; coloured caps are paint, would look bolted on.
- This proposal (B with the bicolour LED pair plus LCD backlight presets): 9/10.

## 5. Risks
- Still "mostly dark": colour by light is small in area. Mitigation: halos, green-lit legends, LCD presets;
  if the user still wants more, a later tinted-panel preset is safer than section colours.
- Green LED and yellow-green LCD can blur together; keep LED green bluer (3cdc3c) than LCD (b4e61e).
- Red/green colour-blind users: green vs orange is weak for deuteranopes, so state must also show by
  brightness or shape (lit legend + rule), never hue alone.
- Pixel palette is 16 inks; swapping brown needs a check of every use, or it breaks existing art.
- Lit-legend chips change today's white-fill convention in both themes at once; do it everywhere or not at all.
- Manufacturer claims about Shruthi/Eurorack LED colours above are from memory; panel print is unverified
  (TECH-WIKI AMBIKA reference marks printed legend text as unverified).
