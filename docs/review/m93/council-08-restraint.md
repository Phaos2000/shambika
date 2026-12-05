# Council member 8: restraint and eurythmy

## 1. Recommended plan

Colour should come only from things that give off light. On the real Ambika the only colour is the backlit LCD and the green/orange bicolour LEDs (D:\000 software projects\TECH-WIKI\design\AMBIKA_FRONT_PANEL_AND_LCD_REFERENCE_20261128.md). The hardware theme already holds exactly those inks (LCD yellow-green, LED green, LED amber), but each covers only a few pixels, so the panel reads as grey. The smallest change that ends the greyscale feeling has three parts. (a) Every control that is "on" (selected chip, active LED, selected key-range bar) uses one light colour, amber, in place of today's white fill. (b) The LCD becomes a stronger lit block. (c) The greys move from slightly blue to slightly warm, so the panel, the legends and the lights share one temperature. No section colours, no coloured knobs, no new shapes. Every coloured pixel stays where a grey or white pixel already is, so the grid and proportions do not change. Pixel theme: it already has red headers and teal displays. It needs no new hue, only the same rule: lit or selected things take its existing accent, and its greys warm slightly.

## 2. Where colour goes, and where it must not

Hardware theme (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp)
- YES: selected chips (FREE, LP, OFF/ON, MIX, CYCLIC, SVF, and so on): amber fill, near-black text. Unselected chips stay grey.
- YES: page/setup/program LEDs and part LEDs: keep green = active page, amber = selected part, as on the hardware. Add a 1-ink soft halo inside the LED's own cell only.
- YES: LCD: brighter backlight and off-dots, so the 40x2 window reads as one coloured block (the largest single area of colour, and authentic).
- YES: key-range bar of the selected part: amber. Other parts stay grey.
- YES, optional: knob pointer line in amber for the knob being dragged or touched only (a state, not decoration).
- NO: frame title strips (kLit 0x474a50 bars), frame outlines, panel field, knob caps, legends, dividers, the logo, the keyboard graphic.
- NO: per-section hues. Frames and spacing already group by function, and colour on top would repeat that while breaking "same control, same look".

Pixel theme (D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp, PixelGfx.cpp)
- Keep the two existing roles. Teal = what the synth shows you (LCDs, scope, key-range bars). Red = where you are (section headers, page/part LEDs).
- YES: the selected button (SYNTH/MULTI, part number, EDIT, LP, FREE) gets red text and a red edge in place of the current white highlight.
- YES: knob value dot or ring in teal, so knobs carry the "value" colour.
- NO: a third hue. Brown 0xff4e2810/0xff8c4c22, gold 0xffd8b04a and navy 0xff000080 stay out of the main faceplate. No per-section header colours.

## 3. Palette (existing constants quoted, then proposals)

Hardware kInks now: greys 0xff0a0b0d, 0xff131518, 0xff1c1f23, 0xff272a2e, 0xff474a50, 0xff7a7e85; legend 0xfff6f6f2; LCD 0xff0b0f04 back / 0xff1b2607 off / 0xffb4e61e on; LED green 0xff3cdc3c, amber 0xfff09a1e, red 0xffd83a2a.
The greys are part of the problem. Each one has blue 3 to 11 points above red, so they are cool, while the legend (f6f6f2) and both lights are warm. That clash makes the panel look like cold metal under a warm light. Shift each grey to neutral-warm, keeping its brightness:

| Ink | Now | Proposed | Use |
|---|---|---|---|
| kPlate | 0a0b0d | 0c0b0a | panel |
| kHeld | 131518 | 161513 | pressed fields |
| kField | 1c1f23 | 201e1b | frame fields |
| kBody | 272a2e | 2c2a27 | chips, knob body |
| kLit | 474a50 | 4c4945 | title strips, frame lines |
| kGrey | 7a7e85 | 817d77 | dim legends |
| kLcdBack | 0b0f04 | 121a06 | LCD backlight |
| kLcdOff | 1b2607 | 2a3a0c | unlit dots |
| kLcdOn | b4e61e | c8f028 | lit dots |
| accent (new role, reuses ink 14) | f09a1e | f09a1e | selected chips, selected-part LED and bar, touched knob mark |
| halo (new) | none | 5a3a10 | 1 px ring inside LED cell only |
LED green 3cdc3c stays for the active-page LEDs. Red d83a2a stays reserved for warnings.

Pixel kDefaultPalette now: 000000, 101418, 2a2a2e, 4a4a50, 808084, c0c0c0, ffffff; teal 0f2e28/2f8f78/5ff0c8; red 5a1008/ff3a2a. Proposed: 101418 to 14120f, 2a2a2e to 2c2a28, 4a4a50 to 4c4946, 808084 to 84807a. Teal and red stay as they are, with the roles in section 2.

## 4. Scores (from the restraint and eurythmy view)

- A, colour by section: 3/10. Five or more hues on one panel is the rainbow result. It repeats the grouping the frames already give, and makes the same knob type look different from section to section.
- B, one accent for everything active: 8/10. One meaning, one colour, like with like by state. Best fit, provided the accent is the hardware's own LED amber and the greys warm to meet it.
- C, coloured knob caps by section: 3/10. Most colour by area, on the most repeated control, so it is the loudest. Same section-colour objection as A, and the real Ambika's knobs are plain.
- My plan is B, tied to the light sources (LCD, LEDs), plus warm greys.

## 5. Risks

- The warm shift can turn muddy or brown if pushed. Keep red minus blue at 2 to 6 points, and judge at 1x against the current screenshots.
- Amber chips need dark text (about 0c0b0a) for contrast. White on amber fails.
- Too many lit chips at once (the VOICES table shows 6 MIX and 6 SVF) could make amber the new background. If so, use an amber edge and text on dark for table chips, and keep the full fill for single-row selectors. Write this down as a declared exception.
- The LCD yellow-green next to amber is two neighbouring hues. Acceptable, but do not add a third light colour anywhere.
- Pixel theme has a user palette editor, so these proposals change defaults only. Saved palettes must not be overwritten.
- Screenshots to re-check after any change: D:\000 software projects\eureka-vst\mockups\snapshots\m75\after\hardware\synth-1x.png and multi-1x.png.
