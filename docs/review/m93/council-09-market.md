# Council 09: the plugin market view

## 1. Recommended plan
Do B first, with a light touch of A on titles only. The plugins people love on dark panels get colour from two places: the source hardware's own colour (TAL U-NO-LX and Repro copy the Juno's and the Prophet's printed colours and button caps), and light that means something (LEDs, the display, modulation rings in Pigments, Serum and Vital, step lights in Elektron recreations). They do not get it from paint. Shambika's real-world model is a black panel with a lit display and LEDs, so the honest move is to make "live and selected" glow in one colour that comes from the display, so the panel looks switched on. Then give each section a low-chroma tint on its title strip only, the way a Juno prints a coloured band over each section. Knobs stay black. The pixel theme already has red section headers and a teal scope, so it needs less: make teal its single "live" colour and stop using red for every header.

## 2. Where colour goes, and where it must not
Hardware theme (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp):
- GOES: the selected chip in a stack (LP/BP/HP, FREE/ENV>LFO, OFF/ON, KEYS/ARPEGGIO) uses the accent fill with dark text, replacing white fill. The knob pointer line of the knob being touched (for the 2.5 s touch window, kTouchMs) uses the accent. The SEQ step light and the page LEDs use the accent. The section title strip gets its tint (table below). Drop-down arrows and spinner arrows on hover use the accent.
- MUST NOT: the plate, frames, knob bodies, knob caps, legends, table grid or the logo box. Never give two different meanings the same hue. No glow halos, no gradients. Part LEDs keep their own green/orange note-flash meaning, so the accent must not be that green.
Pixel theme (D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp, PixelGfx.cpp):
- GOES: the existing teal ramp becomes the one "live" colour: selected chips, the highlighted SHAPE label, the active page/part button, MIDI key-range bars (already teal), the scope. Section header bars use the section tint at the same row (dither allowed).
- MUST NOT: red (0xff5a1008 / 0xffff3a2a) on every header. Keep red for errors, clip and "edited*". Knob bodies and the LCD panels stay as they are.

## 3. Palette (sits on the existing greys)
Existing hardware inks: plate 0a0b0d, held 131518, field 1c1f23, body 272a2e, lit 474a50, grey 7a7e85, legend f6f6f2, LCD back 0b0f04 / off 1b2607 / on b4e61e, LEDs 3cdc3c green, f09a1e orange, d83a2a red.
Existing pixel inks: 000000, 101418, 2a2a2e, 4a4a50, 808084, c0c0c0, ffffff; teal 0f2e28 / 2f8f78 / 5ff0c8; red 5a1008 / ff3a2a; brown 4e2810 / 8c4c22; gold d8b04a; navy 000080.

| Role | Hardware hex | Pixel hex | Use |
|---|---|---|---|
| Live accent | b4e61e (the LCD's own lime) | 5ff0c8 (existing teal) | selected chip, touched pointer, step light, page LED |
| Accent dim | 4a5e10 | 2f8f78 | chip border, unselected-but-armed state |
| OSC tint | 3a3226 text d8c090 | 4e2810 / 8c4c22 (existing brown) | OSC 1, OSC 2 title strip |
| MIXER tint | 2c3326 text b0c890 | 2a3a22 | MIXER |
| FILTER tint | 3a2624 text e0a090 | 5a1008 (existing dark red) | FILTER, VOICE LFO |
| ENV tint | 22303a text 90b8d8 | 102838 | ENV 1-3 |
| LFO tint | 2e283a text b8a0d8 | 281e3a | LFO 1-3 |
| Neutral | 272a2e (body), unchanged | 2a2a2e | PART SETUP, PAGE, SETUP, PROGRAM, SEQ, ARP |
All tints are the body grey shifted in hue only, at similar lightness (within about 10% of 272a2e), so the panel still reads as one dark surface. Tint text stays above 4.5:1 contrast on its strip.

## 4. Scores
- A (colour by section on title, bars and LEDs): 6. Juno/Jupiter precedent is real, but putting section hues on LEDs and bars too gives five accent colours fighting; keep it to titles.
- B (one accent for everything active): 8. This is what Diva, Hive, Pigments and the Elektron/MI recreations do; it makes the panel feel switched on without repainting it.
- C (coloured knob caps by section, dark panel): 5. Works when the source hardware has coloured caps (SH-101, Juno); Ambika's knobs are black, so it reads as costume, and 40 coloured caps are the loudest choice on the page.

## 5. Risks
- Clichés to avoid: neon cyan/magenta "synthwave" glow, rainbow section colours at full saturation, outer-glow halos, and gradient-filled knobs. These date a plugin instantly and fight the faceplate look.
- Lime accent next to green part LEDs (3cdc3c): keep them apart by hue (lime vs pure green) and by shape; if they still blur in a screenshot, move part LEDs to orange/red only.
- Colour as the only cue fails colour-blind users and goes against the Eurythmy note (grouping must not rely on colour alone): keep the frames, fill and position doing the grouping.
- Pixel theme has a fixed 16-ink palette (kDefaultPalette, kNumInks); new tints need free slots, so reuse brown, dark red and navy where possible.
- Scope creep: the user may then want colour themes. Hold to one palette per theme until it is proven in screenshots.
