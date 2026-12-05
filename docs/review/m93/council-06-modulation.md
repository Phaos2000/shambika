# Council member 6: modulation and sound design view

## 1. Recommended plan

Colour the five modulation source families, not the panel sections, and use each family's colour everywhere that source appears: Envelopes, LFOs, Modifiers, Sequencer, Performance (velocity, aftertouch, wheel, bender, pedal, note). Utility sources (random, noise, constants) stay grey. ENV 1 to 3 share one hue and LFO 1 to 4 share another. Fourteen slots and around 25 sources cannot each have their own hue; family hues are enough to read a slot at a glance ("orange row = an envelope is doing this"). The colour goes on the ENV and LFO frame titles on SYNTH, the SOURCE cell and AMOUNT bar of each in-use mod row, the group headings of the source list, and the Modifier IN cells. Everything else stays grey, and colour never appears on a slot whose amount is 0. That keeps the existing rule "GREY = AMOUNT 0, NOT IN USE" and adds to it: colour means a source is acting on something. Destinations (OSC, MIXER, FILTER, VCA) stay neutral because they are where modulation lands, not where it comes from. This is option A narrowed to sources, with B's single accent kept for the cursor and selection only.

## 2. Where colour goes and where it must not

Hardware theme (HardwarePanelView.cpp):
- YES: ENV 1/2/3 frame title text (or a 2 px underline below the title bar) in the Envelope hue; LFO 1/2/3 and VOICE LFO titles in the LFO hue.
- YES: on the MOD page, the source name text and a 4 px chip at the left edge of the SOURCE cell in the family hue. The AMOUNT bar (now grey ink 7, 0xff7a7e85) is drawn in the same hue. Only for rows whose amount is not 0.
- YES: in the source list, each group heading (ENVELOPES, LFOS, MODIFIERS, ...) gets its family hue, plus a chip on each item. Modifier IN 1/IN 2 cells get a chip by source. MOD. 1 to 4 count as Modifiers in the matrix.
- NO: knob caps, panel fills, frame borders, legends, destination cells and the destination list, the LCD (keeps its own green, inks 10 to 12), part LEDs (amber 0xfff09a1e and green 0xff3cdc3c stay as they are), PAGE/SETUP/PROGRAM buttons, zero-amount rows.

Pixel theme (PixelFaceplateView.cpp, PixelGfx.cpp):
- YES: the same source-name text and chip, and the amount bar segments in the family hue on mod rows 1-8 and 9-14. The ENVELOPE n + LFO n frame titles: split the title, "ENVELOPE 1" in the Envelope hue and "LFO 1" in the LFO hue. Modifier IN boxes get the same treatment.
- NO: the teal selection bar (0xff5ff0c8) stays the one cursor colour and the selected row keeps it. The red frame-title bars (0xff5a1008 / 0xffff3a2a) stay. The scope stays teal. Knobs stay neutral.
- Note: the pixel theme has a fixed 16-ink palette (kDefaultPalette[kNumInks], every slot used). Adding 5 hues means growing it to 24 or 32 inks (32 is still true to the Amiga era), or freeing the navy 0xff000080 and a brown. This has to be decided first.

## 3. Proposed palette

Existing greys to sit with: hardware inks 0xff0a0b0d plate, 0xff1c1f23 field, 0xff272a2e body, 0xff474a50 lit, 0xff7a7e85 grey, 0xfff6f6f2 legend; LEDs 0xffb4e61e LCD-on, 0xff3cdc3c green, 0xfff09a1e amber, 0xffd83a2a red. Pixel: 0xff101418, 0xff2a2a2e, 0xff4a4a50, 0xff808084, 0xffc0c0c0; teal 0xff2f8f78/0xff5ff0c8; gold 0xffd8b04a. Part colours in EurekaLookAndFeel.cpp: amber 0xfff0a33a, teal 0xff3cc8b4, coral 0xfff0647a, lime 0xffa6d84a, sky 0xff5aa8f0, violet 0xffb08cf5.

The hues are muted (lower saturation, value around 75 to 85%) so they sit with the cool greys and never outshine the LCD or the LEDs. Each has a dim version for the amount-bar track and for text on the darkest fill.

| Family | Bright (text, bar) | Dim (chip edge, bar track) | Why |
|---|---|---|---|
| Envelopes | 0xffe08a5a soft orange | 0xff6a3e28 | warm = shaped once per note; kept away from LED amber 0xfff09a1e |
| LFOs | 0xff6fa8dc soft blue | 0xff2e4a66 | cool = repeating |
| Modifiers | 0xffb497e0 soft violet | 0xff4e3f6a | derived from other sources |
| Sequencer | 0xffd6c070 sand | 0xff5e5430 | close to the pixel gold 0xffd8b04a, so it fits |
| Performance | 0xff7fc79a sage green | 0xff335a42 | player input; distinct from LCD green 0xffb4e61e and LED green 0xff3cdc3c |
| Utility | 0xff7a7e85 (existing grey) | 0xff474a50 | no hue: random, noise, constants |

Check contrast against the field 0xff1c1f23: every bright value above should reach at least 4.5:1. Verify with mockups/check-palette.js before adopting. Pixel inks should use these values exactly so both themes speak the same colour language (like with like).

## 4. Scores (from the modulation view)

- A, colour by section: 6/10. Right idea (ENV and LFO frames get colour), but colouring OSC, MIXER and FILTER spends hues on destinations, and the mod matrix would stay grey, which is where colour helps most.
- B, one accent for everything active: 5/10. Clearer about on and off states, but every in-use row looks the same, so it says nothing about which source is acting.
- C, coloured knob caps by section: 3/10. Knobs are what gets modulated, so their colour tells you nothing about modulation. It also departs furthest from the faceplate.
- This plan (source families, linked across pages, grey when unused): 8/10.

## 5. Risks

- Part colours clash: amber/teal/coral/lime/sky/violet already mean "part 1 to 6" in the look-and-feel. If part colours ever reach the panel, the source hues will collide with them. Keep part colour limited to the part LEDs and number chips, and say so in the design note.
- Too much colour on a busy patch: all 14 rows in use gives 14 coloured bars. That is still acceptable because the hues are few and muted, but the bars should use the bright value only up to the amount and the dim value for the rest of the track.
- Colour-blindness: orange and sage, and blue and violet, get close for some viewers. The text (ENV 1, LFO 2) and the grouped list headings remain the primary signal. Colour adds to that and never carries the meaning alone (the NN/g point in the eurythmy note).
- Peer synths, recalled from memory and not checked in this pass: Serum and Vital use one modulation colour and show which source by selection or drag highlight. Bitwig ties modulation display to the selected modulator. None of them colours whole panel sections. Family hues are a middle path; verify before quoting this to the user.
- Pixel palette growth touches the palette editor and saved skins (custom palettes saved with 16 entries need a migration default).
- Hardware faithfulness: the real Ambika is monochrome. Keep the colour off the faceplate chrome so the hardware view still reads as the instrument.
