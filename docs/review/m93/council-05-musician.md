# Council member 5: the musician at night

## 1. Recommended plan

Option B, using the Ambika's own lights. The real Ambika has a yellow-green LCD and green/orange bicolour LEDs (TECH-WIKI note D:\000 software projects\TECH-WIKI\design\AMBIKA_FRONT_PANEL_AND_LCD_REFERENCE_20261128.md: "15 green/orange bicolour"). We already have those three colours in the hardware inks and barely use them. So the panel stays dark grey. Colour means one thing only: "this is live or chosen". Amber means "you are here" (the selected part, page, chip, the edit cursor, the value bars). Green means "sound is happening" (note flashes on the part LEDs, an LFO beating, the active voice). The LCD stays lime. That makes three colours with three fixed meanings, all taken from the hardware, so it reads as an Ambika and not as a skin. The biggest night-time fix: today the selected chips (OFF, LP, FREE, CYCLIC, MIX) are solid near-white 0xfff6f6f2 blocks. They are the brightest thing on the screen, brighter than the LCD, and they glare in a dark room. Make them dark amber with amber text. For warmth, tint the legend ink a little towards ivory. Section colours (A) and coloured knob caps (C) would decorate places that never change, so they tell the player nothing and tire the eye.

## 2. Where colour goes, and where it must not

Hardware theme, YES:
- Selected chip or toggle: fill amber-deep, 1 px amber border, amber text. This replaces the white fill.
- Selected part button and its LED: amber. Part LED note flash: green (as now, ink 0xff3cdc3c).
- Selected page LED (SYNTH/MOD/SEQ/MULTI): amber, so all "where am I" signals share one colour. Today it is green, the same as the note flash, so the two meanings are mixed.
- MOD amount bars, KEY RANGES bar of the selected part, sequencer step and value bars: amber. Bars of other parts stay grey 0xff7a7e85.
- Knob pointer line: amber only while the knob is being dragged or touched (kTouchMs 2500), then back to legend. This shows "what just moved".
- The DATA knob mark and the 6-part sequencer playhead: green while running.
- LCD: unchanged (0xffb4e61e on 0xff0b0f04).

Hardware theme, NO:
- No colour on frame titles, frame fills, knob caps, the plate or the dropdown arrows.
- No colour for "unused" or grey (MOD slots with amount 0 stay dim grey).
- Red 0xffd83a2a only for clip or overload, never decoration.

Pixel theme (already has teal, red and brown in its palette), YES:
- Keep the dark-red header strips and the teal scope and key-range data. They are its era voice.
- Selected chips, the selected part number button, the page tab and the edit cursor: gold 0xffd8b04a. Today these are a lighter grey and hard to spot.
- Note flash on the part LEDs: teal bright 0xff5ff0c8 (it plays the "sound is happening" role here).

Pixel theme, NO:
- Do not add a fourth hue. Do not colour knobs.
- Do not use red for selection: it already marks headers, so it would carry two meanings.

## 3. Palette (sits on the existing greys)

Existing hardware inks (HardwarePanelView.cpp kInks): plate 0xff0a0b0d, held 0xff131518, field 0xff1c1f23, body 0xff272a2e, lit 0xff474a50, grey 0xff7a7e85, legend 0xfff6f6f2, LCD 0xff0b0f04 / 0xff1b2607 / 0xffb4e61e, green 0xff3cdc3c, amber 0xfff09a1e, red 0xffd83a2a.
Existing pixel inks (PixelGfx.cpp kDefaultPalette): greys 0xff101418 to 0xffc0c0c0, teal 0xff0f2e28 / 0xff2f8f78 / 0xff5ff0c8, red 0xff5a1008 / 0xffff3a2a, brown 0xff4e2810 / 0xff8c4c22, gold 0xffd8b04a, navy 0xff000080.

Proposed hardware additions (each one a step of the existing amber, so there is one hue):
- amber 0xfff09a1e (existing): selected text and border, part LED, page LED, cursor, bar tops.
- amber-mid 0xffb87418: value bar fill, the knob pointer while touched.
- amber-deep 0xff3a2610: fill behind a selected chip (sits between field 0xff1c1f23 and lit 0xff474a50 in brightness).
- green 0xff3cdc3c (existing): note flash, running playhead only.
- ivory legend 0xffece6d6: replaces 0xfff6f6f2 for legends. It is warmer and about 5 percent darker, which is easier on the eyes over 6 hours.
Pixel: no new inks. Use gold 0xffd8b04a for selection and add a dim gold 0xff5a4818 for selected fills, if a 17th ink is allowed. If not, use brown 0xff4e2810.

## 4. Scores (musician's view)

- A (colour by section), 4/10: sections never move and I learn them in an hour, so colour there carries no news. Six or more hues at night is busy, and it fights the LCD.
- B (one accent for everything active), 8/10: I can see the part, page and what is moving across the room. It gets 9 if it uses the Ambika's own amber and green, and the white chips go.
- C (coloured knob caps), 3/10: the caps are the largest round shapes, so colour there is the loudest and carries no state. It looks like a toy, not an Ambika.

## 5. Risks

- Amber on amber-deep must stay readable at 1x. Check the contrast of 5x7 text at 1x before committing (amber on 0xff3a2610 is roughly 6:1).
- The page LED changes from green to amber. Users who learned "green = page" will need one session to adjust.
- With only one hue, it could still feel restrained to the user who asked for "more colour". The green note flashes and the amber touch feedback are what make it feel alive, so they must actually animate.
- Colour blindness: the amber/green pair is weak for deuteranopes. Meaning must also come from position and brightness (lit versus unlit), never from hue alone.
- The pixel theme's gold could drift into the brown. Keep gold only for selection.
