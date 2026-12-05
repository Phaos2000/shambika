# Council 10: engineering and consistency view on adding colour

## 1. Recommended plan
Do B first, as a "role" palette, then allow a little of A on top. Every colour becomes a named role (accent, accent-dim, LED on/off, display on/off, plus six optional section hues) in one table per theme, and drawing code asks for a role, never a hex value. B needs only the accent roles and touches a handful of drawing helpers (LED, selected chip, value bar, cursor plate), so it is small, cannot move anything on the grid, and is scale-free in both themes. The pixel theme already has most of B plumbed: its LED and display inks are user-tintable today (Palette::setTint), so "accent = LED ink" is nearly free. Section hues (A) are then a second, optional row in the same table, applied only to frame title bars, and can ship off by default. C is the most expensive and the weakest fit: hardware knobs are pre-rendered PNG filmstrips in two sizes, so coloured caps mean new art or runtime tinting of sprites.

## 2. Where colour goes, and where it must not
Hardware theme (HardwarePanelView.cpp):
- Goes: LEDs (part, page, step, VIEW), the lit chip of a chip group (LP/BP/HP, FREE/ENV>LFO, OFF/ON), value bars and the step/groove bars, the cursor plate behind the focused legend (plateLabel), the 1-2 px rule under frame titles (head). With A on: the frame title band only.
- Not: panel plate, frame outlines, legends at rest, knob bodies, key caps, the LCD (it stays its own yellow-green, its role is "display", not "accent"), screws, logo. Text on a coloured fill stays kPlate black for contrast.
Pixel theme (PixelGfx.cpp, PixelFaceplateView.cpp):
- Goes: Canvas::led, the lit face/label of Canvas::button and reversed Canvas::bandLabel, value bars, Canvas::headerBand fills (already has 10 styles, several coloured). With A on: headerBand per section.
- Not: Canvas::plate, Canvas::well, knob bodies and caps, the 5x7 display (display role), panel print at rest. Never introduce a colour outside the indexed palette: every pixel must stay one of the palette inks (plugin\tests\check-palette.js enforces this on snapshots).

## 3. Where colours live today
- Hardware: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp:23-26 `constexpr juce::uint32 kInks[16]` (0 transparent, 1 black ... 8 legend 0xfff6f6f2, 10-12 LCD back/off/on 0xff0b0f04/0xff1b2607/0xffb4e61e, 13-15 green/orange/red 0xff3cdc3c/0xfff09a1e/0xffd83a2a); :27-28 `enum Ink` names only 1-8 and 10-12, so slots 9, 13, 14, 15 are unused by name (grep finds no ink[9/13/14/15]). Copied into `juce::Colour ink[16]` (HardwarePanelView.h:257) in the constructor (.cpp:213-214). LEDs are PNG sprites, not inks (.cpp:378-381, sprite() at :589-596). Knobs are a 31-frame PNG filmstrip at 1x and 1.5x (.cpp:372-375, drawn at :674); 0.75x and 2x come from halving/doubling the whole canvas, so ink colours scale for free but sprites do not recolour.
- Pixel: D:\000 software projects\eureka-vst\plugin\source\PixelGfx.h:21-29 `enum Ink` (BLK..WH grey ramp, VOFF/VHALO/VON display, LED_OFF/LED_ON, WOOD_DK/WOOD_LT, GOLD, NAVY; kNumInks = 16); PixelGfx.cpp:15-21 `kDefaultPalette`; per-view `pixel::Palette` with setTint re-deriving VOFF/VHALO from VON and LED_OFF from LED_ON (PixelGfx.cpp:279-302). headerBand fills table PixelGfx.cpp:485; knob cap ramp :583; led :520-525; section frame/title inks PixelFaceplateView.cpp:522-534. All 16 slots are taken (WOOD_LT is unused, the only spare). Index masks `& 15` at PixelGfx.h:38 and PixelGfx.cpp:269; check-palette.js:11-15 hard-codes the same 16 hexes.
- Shared/legacy: EurekaLookAndFeel.h:9-37 `namespace Palette` (background, panel, text..., part(i), setPartOverride) and Skin.h:34 `partColours` from skin.json: a third, separate colour system for the old eureka UI.
Proposed table (one struct, both themes fill it; v1.2 loads it from JSON):
```
struct ThemeColours {          // ARGB
  uint32 accent, accentDim;    // B: lit chip, bar, cursor, LED on / LED off
  uint32 display, displayDim;  // LCD / VFD dots (already tintable in pixel)
  uint32 section[6];           // A: osc, mixer, filter, env/lfo, part, mod; 0 = use grey
  bool   sectionHues;          // A off by default
};
```
Pixel: grow kNumInks to 32 (Canvas is uint8, so storage is unchanged), make masks `& 31`, map accent to LED_ON/LED_OFF and section[i] to 6 new inks + one dithered shade each; check-palette.js reads the list from the build instead of a copy. Hardware: put accent/section in the free slots 9, 13-15 plus new ones, and draw LEDs as ink-tinted shapes (or tint the sprite) so they follow accent.

## 4. Scores (my view only)
- A, colour by section: 6/10. Medium: ~150-250 lines across headerBand/head, frame title calls, a section-id on every frame, 6 new pixel inks + palette-check update. Grid-safe, but more hues to keep legible and readable at 0.75x dither; good for themes if table-driven.
- B, one accent: 9/10. Small: ~60-120 lines (led, button/chip lit state, bars, plateLabel, cursor) plus a hardware LED-tint change. Zero layout risk, scale-free, reuses existing setTint; one value to theme in v1.2.
- C, coloured knob caps: 3/10. Large: hardware needs 6 colours x 2 sizes x 31-frame sprites or a runtime tint pass with masks; pixel needs per-section cap ramps (3-4 inks each, blows the 16-ink budget). Caps are small, so colour reads weakly at 0.75x; spreads colour onto every control, against "colour means state".

## 5. Risks
- Two colour systems already exist plus a third (EurekaLookAndFeel Palette, Skin partColours); adding hex values inline in the two views makes v1.2 themes hard. Route everything through the table or do not start.
- Pixel palette is a contract: widening past 16 inks touches the masks, toImage, drawOverlay, check-palette.js and snapshot baselines in one change; miss one and colours wrap silently.
- Hardware LEDs and knobs are sprites: an accent that does not reach them looks half-done. Decide sprite tinting up front.
- Contrast: legend black on accent fill, and display role vs accent role must stay distinct (the LCD is already yellow-green; an accent near it confuses "display" with "active").
- Per-part colours (Palette::part) could collide with a single accent; define whether accent follows the edited part.
- Merge: HardwarePanelView.cpp and PixelFaceplateView.cpp are being edited in another session; land the table and helper signatures after that work merges.
