# Council member 4: accessibility (colour vision, contrast)

## 1. Recommended plan
Go with B, built on a two-hue pair that colour-blind eyes can always tell apart: amber for "this is on / selected / the value", and blue for "this is moving" (modulation, scope trace, LFO and envelope activity). Amber and blue sit on the one axis that survives both red-green deficiencies (protanopia, deuteranopia, together about 7-8% of men), and under tritanopia they still separate (amber goes pink, blue goes teal). Every coloured mark keeps its present non-colour signal: lit buttons stay inverted (light fill, dark text), LEDs stay lit-versus-dark, value bars keep their length, the cursor keeps its outline. Colour then adds warmth and meaning on top, so a greyscale print of the panel still works. Section colouring (A) is acceptable only as a later, faint extra on frame title bars, because five or six section hues cannot stay distinct under red-green deficiency; the frame names already carry that information.

## 2. Where colour goes, and where it must not
Hardware theme (HardwarePanelView.cpp, kInks):
- YES amber: lit choice buttons (FREE, LP, OFF/ON, MIX, CYCLIC) as the fill behind dark text; the selected PAGE LED; knob pointer line on the knob being touched; MOD matrix amount bars; keyboard part bar for the edited part.
- YES blue: part-activity LEDs (note flashes), LFO/scope traces, MOD rows that are routed (non-zero amount) as a thin left marker.
- KEEP: the LCD stays its own yellow-green (kLcdOn b4e61e on kLcdBack 0b0f04): it is the hardware's look, contrast 13:1.
- FIX: today the part LEDs use green 3cdc3c and orange f09a1e for two different states. Under protanopia and deuteranopia both turn yellow (simulated: 3cdc3c -> e1c71e / cfbb4d, f09a1e -> b6a100 / cbb522). That is an existing defect: give the two states a shape or blink difference, or move one to blue.
- NO colour: legends and labels (keep kLegend f6f6f2 and kGrey 7a7e85), frame borders, knob bodies, panel plate, drop-down text, the red d83a2a for anything that must be read (3.6:1 on kField, fails for text).
Pixel theme (PixelGfx.cpp kDefaultPalette): it already has colour: teal 2f8f78/5ff0c8 (scope, MOD rows), red 5a1008/ff3a2a (section stripes, LEDs), gold d8b04a. Keep teal as its "moving" hue and gold as its "selected" hue so both themes share roles (like with like across themes). Do not add new section hues here: the red stripes plus teal already make two signals; a third and fourth would collide.

## 3. Palette (sits between existing kGrey 7a7e85 and kLegend f6f6f2 in lightness)
Existing hardware greys: kPlate 0a0b0d, kHeld 131518, kField 1c1f23, kBody 272a2e, kLit 474a50, kGrey 7a7e85, kLegend f6f6f2. Pixel greys: 101418, 2a2a2e, 4a4a50, 808084, c0c0c0.
Contrast ratios (WCAG 2): on kPlate 0a0b0d / kField 1c1f23 / kBody 272a2e
- Amber  f0b440  selected, value, cursor:      10.6 / 8.9 / 7.8   (text needs 4.5, marks need 3: passes all)
- Blue   5aa8e6  activity, modulation, traces:  7.7 / 6.4 / 5.6
- Amber dim 6b5020 (unlit LED / track behind a bar): decorative only, must sit next to a lit state.
- Dark text on amber fill: 0a0b0d on f0b440 = 10.6, same as now on the white lit buttons in spirit.
Reference, existing: kGrey 7a7e85 = 4.1 on kField but 3.5 on kBody, so grey labels on the title bars fail 4.5 for small text; at 0.75x (5 px glyph cells) that matters. Raise kGrey to about 8a8e95 (>= 4.5 on kBody) whatever option wins.
Red d83a2a = 3.6 on kField: only for marks of at least 3 px, never text. Pixel ff3a2a = 5.2 on 101418: fine.
Colour-blind check (Machado 2009 simulation): amber f0b440 -> ccb52f (protan), dac445 (deutan), ffa39d (tritan); blue 5aa8e6 -> 8da9e9, 7a9be5, 00b7bd. Pair stays distinct in all three. Rejected: lilac c8a2ff (turns blue under protan/deutan, collides with the blue), green next to orange or red (collide), red-on-dark for text (too dark under protanopia: d83a2a -> 6a5f26).

## 4. Scores (accessibility view)
- A, colour by section: 5/10. Harmless if purely extra, but 5-6 hues cannot all stay distinct under red-green deficiency, small title bars at 0.75x give little area, and it teaches colour as meaning that a large group cannot see.
- B, one accent for everything active: 8/10. One hue is always readable, it reinforces the existing inversion and LED signals, and it lands where the eye already looks. Loses 2 only because one hue alone gives no split between "selected" and "moving"; my amber+blue pair covers that.
- C, coloured knob caps by section: 3/10. Colour on a small rotating shape carries no state, caps are about 22 px at 0.75x, the same red-green collision as A, and coloured caps lower the contrast of the white pointer line, which is the knob's only value signal.

## 5. Risks
- Colour becoming the only signal: any new state shown only by hue (for example "routed" versus "not routed" rows) must also differ in fill, length, shape or blink. Review each use against a greyscale screenshot.
- 0.75x: LEDs and pointer lines shrink to 2-3 px; anti-aliasing mixes the hue with the background and drops contrast. Check amber and blue marks at 0.75x screenshots, keep marks >= 2 px solid.
- Existing green/orange part LEDs already fail for red-green deficiency (see section 2); fix that in the same pass.
- Two themes drifting: if hardware uses amber/blue and pixel uses gold/teal, keep the roles identical so the user learns one meaning.
- Overuse: once amber is "active", it must not also appear as decoration, or it stops meaning anything.
- Ratios are computed on flat inks; LCD glow, grain and the pixel theme's dithering can lower effective contrast by a few tenths.
