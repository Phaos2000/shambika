# Council 07 - the retro view (trackers, Workbench, demoscene, VFD/LCD)

## 1. Recommended plan
Do what Workbench 2, FastTracker 2 and ProTracker did: the built parts stay grey, and colour lives in a few things with a job. Workbench had four pens with one job each (grey face, white light, black shadow, blue/orange selection); FT2 had 16 entries, mostly grey ramps plus one or two accents. Colour came from ramps of 2-3 shades of one hue, not from many hues, and from light-giving parts (LEDs, displays) that were coloured on real hardware anyway. So: one accent (option B), but as an Amiga palette trick. The accent is a 3-shade ramp held in 3 palette slots, and its hue is the colour of the part being edited. Pick part 3 and the whole page turns coral. The pixels stay the same and only the palette changes (the Deluxe Paint day-to-night trick). Section identity stays with the frames and their position, not with hue. The six part hues already exist, unused, in D:\000 software projects\eureka-vst\plugin\source\EurekaLookAndFeel.cpp (lines 110-115). Hardware borrows the light-giving rule: coloured LEDs, a selectable backlit display tint with a one-step halo, and accent-filled selected chips. Panel, knobs and legends stay as they are.

## 2. Where colour goes, and where it must not
Pixel theme (D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp, D:\000 software projects\eureka-vst\plugin\source\PixelGfx.cpp)
- Frame title strips (now LED_OFF maroon 0xff5a1008): deep accent, drawn as a 3-row copper bar (deep / mid / deep), with title text in white.
- Selected option cells (SAW/SHAPE, KEYS-ARP-PATT, LP-BP-HP, FREE, PART/CARD): bright accent fill, black text. The bevel inversion stays, so colour is never the only cue.
- Knob tick dots and the step-position dot (now red LED_ON): mid accent. Playing step: bright accent.
- Part buttons 1-6: always show their own part hue as a 2 px underline, like a key. The selected button is lit bright.
- Part LEDs flash in their own part hue on each note.
- Must NOT get colour: background, frame bodies, bevels, knob bodies, labels, list text, the LCD/VFD contents (the scope, rhythm grid and MIDI range bars stay in display phosphor), or SAVE/INIT. Red stays only for warning and clip.

Hardware theme (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp)
- LEDs: part LEDs in their part hue. Page and setup LEDs (now green 0xff3cdc3c) in the current part's bright accent.
- Selected chips (FREE, LP, OFF, now kLegend 0xfff6f6f2): bright accent fill with kOutline text.
- Frame title bars (kLit 0xff474a50): stay grey, with a 2 px deep-accent rule under the bar. Nothing more.
- LCD: user picks the backlight from three period tints (current yellow-green, amber, VFD teal). Each is 3 inks (back, unlit dot, lit dot) plus a hand-placed 1-ink halo, per D:\000 software projects\TECH-WIKI\design\VFD_CHARACTER_DISPLAY_LOOK_20261120.md. No smooth glow.
- Must NOT get colour: plate, knob caps and pointers, legends, screws, the logo.

## 3. Palette (sits with the existing greys)
Existing pixel greys: 0xff000000 0xff101418 0xff2a2a2e 0xff4a4a50 0xff808084 0xffc0c0c0 0xffffffff. Display: 0xff0f2e28 / 0xff2f8f78 / 0xff5ff0c8. LED: 0xff5a1008 / 0xffff3a2a. WOOD_DK 0xff4e2810 and WOOD_LT 0xff8c4c22 are marked unused in PixelGfx.h, and GOLD is 0xffd8b04a.
Existing hardware inks: 0xff0a0b0d 0xff131518 0xff1c1f23 0xff272a2e 0xff474a50 0xff7a7e85 0xfff6f6f2. LCD: 0xff0b0f04 / 0xff1b2607 / 0xffb4e61e. LED: 0xff3cdc3c 0xfff09a1e 0xffd83a2a.
Accent ramps. The bright shades are the existing part colours. The deep shades sit at the value of grey 0x2a-0x4a, so strips read as tinted grey, not neon.
| Part | deep (strips, rules) | mid (ticks, dots) | bright (selected, LEDs) |
| 1 amber  | 0xff4a2e0c | 0xffa8701c | 0xfff0a33a |
| 2 teal   | 0xff0e3834 | 0xff24887a | 0xff3cc8b4 |
| 3 coral  | 0xff4a1822 | 0xffa83e50 | 0xfff0647a |
| 4 lime   | 0xff2c3a10 | 0xff6c922a | 0xffa6d84a |
| 5 sky    | 0xff122c4a | 0xff3270b0 | 0xff5aa8f0 |
| 6 violet | 0xff2c1e4a | 0xff6e54a8 | 0xffb08cf5 |
Pixel ink cost: reuse WOOD_DK and WOOD_LT, and add one slot, as ACC_DK / ACC_MID / ACC_HI. Their RGB is swapped when the part changes. Six fixed part hues for the button underlines and LEDs make 6 more slots, so 25 inks. That is still a 32-colour palette, which is plausible for the era.
LCD tints: amber back 0xff140c02 / unlit dot 0xff2a1a06 / lit dot 0xffffb030. VFD teal: reuse the pixel display inks above.

## 4. Scores (retro view)
- A, colour by section: 5. Several hues on one page reads as modern dashboard fruit salad. No tracker or Workbench coded sections by hue, and colour as the only grouping cue goes against the eurythmy note.
- B, one accent for everything active: 8. This is the Workbench selection pen and the FT2 accent exactly. Making the accent follow the current part, by palette swap, gives life and meaning at no layout cost.
- C, coloured knob caps by section: 3. It puts colour on the biggest, most repeated objects, the loudest place. Ambika's caps are black, and this is a Eurorack/Elektron idiom, not a 1990s one.

## 5. Risks
- Teal part 2 sits close to the teal VFD phosphor in the pixel theme. Nudge part 2 toward 0xff3cb8d8, or keep the strips deep enough that the two never touch.
- A page-wide hue change on part switch may surprise people at first. It is also the clearest "which part am I editing" cue the plugin could have. Offer a "fixed accent" option (always part 1 amber) for anyone who dislikes it.
- Colour-blind users: every accented state must also keep its existing inversion or bevel cue. Check both themes in greyscale, as the Amiga style guide asks.
- Copper ramps and halos must be integer, hand-placed inks. No gradients or blur, or the pixel theme stops being period-true.
- Six part hues next to the LCD tint choice is the upper limit. Do not add section hues on top later.
