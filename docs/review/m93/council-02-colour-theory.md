# Council 02: colour theory and palette harmony

## 1. Recommended plan
A mix of B and a quiet A. Each theme takes its one accent from the light it already has (hardware: the LCD yellow-green; pixel: the display teal) and uses it for everything that is "on": selected chips, value bars, the DATA knob mark, the cursor row. This is analogous harmony: the panel glows in the colour of its own display, so nothing new is introduced. Section identity then comes from tinted title strips: three low-chroma tints (warm, olive, slate) mixed at the same lightness as the current grey strip, so text contrast and the value structure stay exactly as they are and only the hue moves. Three section hues plus one accent plus the existing LED colours is the most a dark panel carries before it reads as a toy; more hues, or saturated fills on large areas, cross that line. Knob caps stay neutral.

## 2. Where colour goes, and where it must not
Hardware theme (HardwarePanelView.cpp):
- YES: frame title strips (the 15 px kLit fill at line 783) get a section tint. OSC 1, OSC 2, MIXER = warm; FILTER, VOICE LFO, OUT = olive; ENV 1-3, LFO 1-3, mod matrix, modifiers, sequencer = slate; PART, PAGE, SETUP, PROGRAM, PART SETUP, VOICES, PARTS, KEY RANGES = stay neutral grey (they are the instrument's controls, not a signal section).
- YES: accent for the lit chip fill (FREE, LP, OFF, SVF, CYCLIC; now #f6f6f2 white), mod amount bars (line 1562, now kLegend/kGrey), the PART 2 key-range bar, the selected list row.
- NO: knob bodies and caps, the panel plate, frame outlines, table rules, legend text, unlit chips, the LCD itself, the LEDs (green, amber, red already carry meaning: on, held, warning).
- NO: the accent on inactive or zero-amount rows: grey still means "not in use".
Pixel theme (PixelFaceplateView.cpp, PixelGfx.cpp):
- YES: teal accent (VON #5ff0c8 / VHALO #2f8f78) for value bars, selected buttons, the mod cursor row (it already does this on the mod page; extend it to SYNTH, MULTI, SEQ, PRESET).
- YES: section frame titles take the same three section tints, but a pixel-dark version; the red strips under PART / PAGE / PROGRAM / SETUP stay red (that is the "front-panel controls" colour, mirroring neutral on the hardware theme).
- NO: tints on the dithered metal face, knobs, or the header-style ramps; NO new colour inside the display window.

## 3. Palette
Existing constants found:
- Hardware kInks (HardwarePanelView.cpp line 23): plate #0a0b0d, held #131518, field #1c1f23, body #272a2e, lit (title strip) #474a50, grey #7a7e85, legend #f6f6f2; LCD back #0b0f04, off #1b2607, on #b4e61e; LEDs green #3cdc3c, amber #f09a1e, red #d83a2a. The greys lean slightly cool (blue channel highest), the lights lean warm (hues 6 to 120 degrees).
- Pixel kDefaultPalette (PixelGfx.cpp line 15): greys #000000 #101418 #2a2a2e #4a4a50 #808084 #c0c0c0 #ffffff; display #0f2e28 / #2f8f78 / #5ff0c8; LED #5a1008 / #ff3a2a; wood #4e2810 / #8c4c22; gold #d8b04a; navy #000080.

Hardware additions (lightness matched to #474a50, relative luminance 0.055 to 0.073 against 0.068):
| Hex | Use | Legend #f6f6f2 on it |
|---|---|---|
| #4f4636 | warm strip: OSC, MIXER (hue of the amber LED, chroma cut to about a fifth) | 8.57:1 |
| #44503a | olive strip: FILTER, VOICE LFO, OUT (hue of the LCD) | 7.90:1 |
| #384a58 | slate strip: ENV, LFO, MOD, SEQ (the cool cast the greys already have, pushed a little) | 8.47:1 |
| #474a50 | neutral strip: control groups (unchanged) | 8.20:1 |
| #9ed028 | accent: lit chip fill, value bars, selected row edge (LCD on #b4e61e, one step darker so it sits under the display, not beside it) | dark text #0a0b0d on it 10.79:1; as a bar on field #1c1f23 9.06:1 |
| #5e7a1a | accent dim: bar track or second-level highlight | for fills only, no text |
Pixel additions (needs 3 ink slots; header styles already use NAVY, WOOD_DK, GOLD, so add slots rather than steal):
| Hex | Use | White on it |
|---|---|---|
| #5a3a12 | warm strip (the wood hue, already in the palette family) | 10.25:1 |
| #1f5a4e | olive-teal strip, FILTER group (display hue, darker) | 7.98:1 |
| #2a3a6a | slate-blue strip, ENV / LFO / MOD / SEQ | 10.98:1 |
| #5ff0c8 / #2f8f78 | accent, unchanged existing inks | dark #101418 on #5ff0c8 13.02:1; avoid white on #2f8f78 (3.95:1, fails) |
Every text pairing above passes 4.5:1 (WCAG AA) and all but the dim inks pass 7:1 (AAA).

## 4. Scores (colour-harmony view)
- A, colour by section: 6/10. Right idea for grouping, but if it also colours bars and LEDs it multiplies to 4+ saturated hues and collides with LED meanings; good only as muted strips.
- B, one accent for everything active: 8/10. Most harmonious; one hue taken from the display binds the whole panel, but alone it does not help the user find sections.
- C, coloured knob caps by section: 3/10. Small saturated dots scattered over the whole panel are exactly what reads as a toy; it also fights the strict "a knob is always the same knob" rule.
- Proposed mix (B accent + A as lightness-matched strips): 9/10.

## 5. Risks
- Green on green: the hardware accent, the LCD and the green "on" LED are all 75 to 120 degrees. Keep the accent darker than the LCD (#9ed028 vs #b4e61e) and never use it as an LED colour; if it still blurs, the fallback accent is the amber family at #e0a848 (7.77:1 on #1c1f23), but then amber LED meaning must move.
- Colour alone must not carry grouping (NN/g: proximity and common region beat similarity); frames and gaps stay the primary grouping, colour only confirms it. Colour-blind users (deuteranopes) will see warm and olive as close; slate stays distinct, and labels remain.
- Pixel palette is a fixed 16-ink set; adding 3 inks touches kNumInks, the dither ramps and all 10 header styles. Check header styles 3, 4, 7 that already use GOLD / VON / LED_OFF titles do not clash with the new strips.
- Tints must be checked at 1x, 1.5x and 2x and in grain/dither modes: a 15 px strip at low chroma can read as plain grey at 1x, or as mud when dithered.
- Eurythmy: one colour role per kind everywhere. If one lit chip turns accent, every lit chip on every page must, in both themes, in the same release.
