# Themes: one plug-in, switchable looks (design)

Date: 2026-11-28. Branch studied: `ambika-parity` (pixel faceplate) and `fork/eureka-plugin` (vector GUI). Research and design only; no code changed.

Marking: **[verified]** = measured or read from a primary source listed below; **[builder claim]** = one builder's web page or forum post; **[unverified]** = inference or assumption, needs checking.

---

## 1. What we have today

| | Pixel faceplate (this branch) | Vector "Eureka" GUI (`fork/eureka-plugin`) |
|---|---|---|
| Files | `D:\000 software projects\eureka-vst\plugin\source\PixelGfx.*`, `PluginEditor.*` | `Controls.*`, `EurekaLookAndFeel.*`, `Skin.*`, `PresetBrowser.*`, own `PluginEditor.*` on the fork; dead copies in `D:\000 software projects\eureka-vst\plugin\source\` on this branch (not compiled) |
| Drawing | 640x400 canvas, 16 indexed inks, nearest-neighbour zoom in half steps | JUCE components, `LookAndFeel_V4`, Dark/Light palette, optional image skin from `Documents\eureka\skin\` |
| Colour work | Step 9 (commit 7738b2e): colour wheel and random palettes by changing the display and LED inks (`setTint`) | `Palette` namespace globals, `currentSkin()` global |
| Parameters | Full parity set (YAM, voice routing, additions switch) | Old engine (surge filter), no YAM, no parity parameters. Branch differs by 31 files, about +5258/-1670 lines |
| Build | `D:\000 software projects\eureka-vst\plugin\CMakeLists.txt`, one `juce_add_plugin(AmbikaPlugin ... PLUGIN_CODE Akv1)` | Same target name and the same `PLUGIN_CODE Akv1`, plus font/skin binary data |

Consequence: the two builds today carry the same plug-in identity. A host that scans both sees one plug-in twice and may load the wrong one. A single build is required anyway.

---

## 2. The hardware we want to look like

### 2.1 Front panel layout

Measured from the vector motherboard drawing `ambika_mobo_top.pdf` (units 1/1200 inch; checked by the LCD outline measuring exactly 182.0 mm, which matches the LCD datasheet). Origin = board top-left, y downwards. The panel is assumed to follow the board **[unverified: case EPS not rendered]**.

| Part | Position / size (mm) | Status |
|---|---|---|
| Board | 259.7 x 156.2, rounded corners | verified |
| LCD module | 182.0 x 33.4 at x 37.1 to 218.9, y 63.2 to 96.6 | verified |
| LCD active (glass with characters) | about 154.4 x 16.5 at x 53.4 to 207.8, y 71.7 to 88.2 | verified (datasheet: viewing area 152.5 x 16.5) |
| Pots P1 to P4 (top row) | centres x 74.3, 111.7, 149.2, 186.6; y 46.4 | verified |
| Pots P5 to P8 (bottom row) | same x; y 109.3 | verified |
| Pot pitch | 37.46 mm (about 1.475 in); 9 mm pots | verified |
| Switches S1 to S8 | centres x 67.9, 85.7, 103.5, 121.2, 139.0, 156.8, 174.6, 192.4; y 140.9 | verified |
| Switch pitch | 17.78 mm (0.7 in) = half the pot pitch +/- 0.95 mm | verified |
| LEDs L1 to L8 | one above each switch, y about 130.4 | raster estimate |
| Encoder E (clickable) | about x 235.8, y 80.5 (right of the LCD, centred on it vertically) | raster estimate |
| Part LEDs LP1 to LP6 + status LED LS | 2x3 group plus one, left of S1, about x 50 to 56 | raster estimate |
| Volume pot, MIDI in/out, SD slot, mix out, 6 individual outs, 9 V AC | along the top edge (rear) | verified (manual) |
| LCD contrast trimmer R36 | left of the LCD | verified |

Functional grouping on the panel (manual): top pots edit display line 1, bottom pots edit line 2, encoder scrolls/selects and clicks to edit, S1 to S8 select pages, part LEDs show the active part (green) and voices playing (orange). This is already a eurythmic layout: one horizontal pitch (switch pitch, with pots at twice it), two rows of pots framing the LCD, page buttons in a row under everything.

Switch to page map (manual): S1 oscillators/mixer, S2 filter, S3 envelopes/LFOs/voice LFO, S4 modulation matrix, S5 keyboard/sequencer/arpeggiator/sequence editor, S6 voice-to-part mapping and clock, S7 performance and knob assign, S8 library (also acts as shift). Holding S1 and turning the encoder changes the active part on any page.

Printed legend text on the stock panel: **[unverified]** (the case drawing `case-rev07-golden-master.eps.gz` has its text converted to outlines; no rendered copy or clear photo found). Stock look from photos: black circuit board behind a laser-cut panel, black square switch caps, knurled pot shafts **[builder photo]**.

### 2.2 The LCD

- Module supplied by Mutable Instruments: Xiamen Ocular **GDM4002A** (part number visible on the board in a DIY-archive photo) **[verified]**.
- Datasheet: module 182.0 x 33.5 mm, viewing area 152.5 x 16.5 mm, character 3.20 x 5.55 mm, dot 0.60 x 0.65 mm, about 0.05 mm gap between dots, 5x8 dot cells (bottom row is the cursor row), KS0066U controller (HD44780 compatible), 1/16 duty, line 1 at display memory 0x00 to 0x27, line 2 at 0x40 to 0x67 **[verified]**.
- Derived cell pitch: about 3.7 mm across, 5.95 mm down **[verified, derived]**. In pixels: a 5x8 cell drawn with 1-pixel dots needs a 6x9 pitch at minimum; at true proportions a dot is close to square (0.60 x 0.65) with a narrow gap.
- Character set: HD44780 ROM A00 (Japanese). Code 0x5C is a yen sign, so the firmware defines its own backslash; 0x7E is a right arrow, 0x7F a left arrow **[verified, datasheet/standard]**.
- Firmware custom characters (`D:\000 software projects\eureka-vst\controller\resources\characters.py`, loaded by `controller\ui.cc` line 194 into codes 1 to 7) **[verified]**: 1 note, 2 small hill, 3 wave, 4 tied note (legato), 5 rest, 6 backslash, 7 dotted vertical bar (column separator `kDelimiter`).
- Cursor: full block, blinking (code 0xFF) for selection; underscore for edit mode; position 0 can carry a status character (`avrlib\devices\buffered_display.h`) **[verified]**.
- Page format example (manual): `wave squa|para  32|rang  -12|tune  12` on line 1; four 10-character columns separated by the dotted bar; the selected parameter name is shown capitalised.

### 2.3 Colours that existed

| Variant | Look | Source |
|---|---|---|
| Stock MI kit LCD (GDM4002A, negative mode) | yellow-green characters on black | manual screenshot; MatrixSynth describes stock as "Green/Black" **[strongly supported]** |
| Optrex alternative | green on black with a white frame (needs 100 ohm backlight resistor) | DIY archive `mobo.md` **[verified]** |
| Raystar OLED REC004002A | yellow on black (white also sold); no backlight glow, very crisp; 3.3 mA vs 230 mA | phase57 build page **[builder claim]** |
| TubeOhm TuBika kit | blue LCD (white on blue) | TubeOhm shop **[builder claim]** |
| Custom builds | black/white exposed screen, blue negative with white LED backlight | MatrixSynth, midibox forum **[builder claim]** |

LEDs: 15 two-colour green/orange LEDs (Mouser 604-WP937GYW), 16 brightness levels, green and orange time-multiplexed **[verified, technotes]**.

---

## 3. Architecture

### 3.1 Options compared

| | (a) One editor, swappable renderers | (b) Separate editor component per theme, swapped at runtime | (c) Data-driven theme (palette + fonts + layout table) |
|---|---|---|---|
| Idea | Editor keeps state and input; a `Renderer` object paints and hit-tests | `AmbikaEditor` is a shell holding one child `ThemeView`; switch = destroy and create child | One renderer reads a table of colours, fonts, positions |
| Good | Shared input logic | Each look can be built in its own idiom (pixel canvas vs JUCE components); no `if (theme)` inside paint code; easy to delete a theme | Cheapest new themes; colour variants are just data |
| Bad | Pixel and vector GUIs have nothing in common to share at the drawing level; hit-testing ends up duplicated anyway | Shared code (dialogs, preset I/O, settings) must be lifted into the shell or a helper | Cannot express a different structure (hardware LCD pages vs plug-in pages) |

### 3.2 Recommendation: (b) for structure, (c) for variants

- **Shell**: `PluginEditor` becomes a thin shell. It owns the processor reference, the settings file, the timer, the window size and zoom, and one `std::unique_ptr<ThemeView>`. Every view implements: `naturalSize()`, `setZoom()`, `refresh()` (called by the shell's timer), and draws its own OPTIONS page with a shared **theme** row.
- **Views** (structure):
  1. `PixelFaceplateView` = today's editor, moved.
  2. `HardwarePanelView` = new: panel at true proportions, 8 knobs, 40x2 LCD emulation, S1 to S8 with LEDs, part LEDs, encoder.
  3. `VectorView` = fork GUI, only if it is ported to the parity parameters (see open questions).
- **Variants** (data, inside a view): a `ThemePalette` value (16 inks for pixel views; LCD background, dot on, dot off, glow, frame, LED colours for the hardware view). This is where the step-9 colour wheel and random palettes plug in: they edit the current view's palette, not a global.
- **Settings**: new key `theme` (string id, for example `pixel`, `hardware-lcd`, `hardware-oled`) next to `editorZoomHalves`, `displayColour`, `ledColour` in `PluginProcessor.cpp` user settings; per-theme colour keys (`theme.<id>.displayColour`) so each theme keeps its own colours.

### 3.3 The LCD emulator

A reusable `CharLcd` drawer: input = 80 bytes (40x2) + cursor position + cursor mode + blink phase; draws 5x8 cells using the A00 ROM table plus the 7 firmware custom glyphs; dot shape, dot pitch and inks come from the palette (LCD, OLED, VFD differ only in data: glow radius, off-dot visibility, background). The pixel faceplate's current `vfd()` text call can later use the same drawer.

Where the 80 bytes come from:
- **Now**: the plug-in's own page formatter (the pixel editor already builds similar lines in `displayLines`). Format them in the firmware style (four 10-character columns, dotted separators, capitalised selection).
- **Later, separate task**: port the firmware page code (`controller\ui_pages\*`, `controller\display.cc`, `BufferedDisplay`) so the LCD shows exactly what the hardware shows and the encoder/switch behaviour matches. Today the plug-in compiles only `controller\voice_allocator.cc` and the voice card code, not the controller UI, so this is a real port, not a switch.

### 3.4 Problems to handle

1. **Process-global palette**: `PixelGfx::setTint` changes one palette for the whole process ("One palette for the process"). Two plug-in instances with different themes or colours would repaint each other. Move the palette into the canvas or view object before adding themes.
2. **Switch timing**: never destroy the view from inside its own mouse handler or paint. The theme row posts the change (`juce::AsyncUpdater` or `MessageManager::callAsync` with a `SafePointer` to the shell); the shell then stops the timer, destroys the old view, creates the new one, resizes, restarts the timer. All on the message thread; the audio thread is not involved (views only read parameters and the processor's lock-free state, as today).
3. **LookAndFeel lifetime** (vector view): the LookAndFeel must outlive every child using it; set `setLookAndFeel(nullptr)` on children in the view destructor before the LookAndFeel member is destroyed (declare it first in the class). Remove the global `currentSkin()` / `Palette` statics for the same multi-instance reason as point 1.
4. **Window size**: views have different natural sizes (pixel 640x400; hardware about 1.66:1, see 4.3). The shell calls `setSize` after the switch; hosts that refuse resizes still get a correct layout because each view scales to the box it is given.
5. **Snapshot test** (`D:\000 software projects\eureka-vst\plugin\tests\editor_snapshot.cpp`): loop over every theme and zoom, write `<theme>-<page>-<zoom>.png`. **Palette checker** (`plugin\tests\check-palette.js`): take the allowed colour list per theme (read from a JSON written by the snapshot tool) instead of one hard-coded list; anti-aliased vector themes are excluded from that check.
6. **One build**: keep the single `AmbikaPlugin` target with `PLUGIN_CODE Akv1`; drop the second build. If the fork GUI is kept, its sources and binary data (fonts, skin) join this target.
7. **Host state**: the theme is a user preference (settings file), not part of the saved song, so a project opened on another computer uses that computer's theme. **[decision needed, see open questions]**

---

## 4. Proposed themes

Each theme declares its grid (eurythmy requirement: one grid, like with like, grouped by function, exceptions declared).

### 4.1 Pixel faceplate (existing)
Today's look: black plate, teal VFD-style display ink, red fade header bands, all parameters on screen. Grid: 640x400 canvas, 6-pixel text advance, existing section bands. Colour variants: existing step-9 wheel and random palettes. Source: current branch.

### 4.2 Ambika hardware, LCD (new, main hardware look)
- Layout at true proportions from section 2.1 (board 259.7 x 156.2 mm). Declared grid: unit u = 17.78 mm / 4 = 4.445 mm (0.175 in); switches every 4u, pots every 8u (37.46 mm is 8.43u: the 0.95 mm offset is a declared exception taken from the real board, or rounded to 8u if exact scale is dropped).
- Centre: 40x2 character LCD emulation (section 3.3) in yellow-green on black, faint unlit dots, slight glow, white-ish module frame visible around the glass.
- 8 knobs above and below, each knob edits the parameter shown in the LCD column directly above/below it (hardware rule).
- Encoder right of the LCD: drag/wheel = turn, click = edit.
- S1 to S8 square black buttons with two-colour LEDs above; part LEDs LP1 to LP6 + status LED left.
- Plug-in additions: shown only when the additions switch is on, on a separate LCD page reached by S8 (shift) combinations or a small extra button marked as non-hardware (decision needed).
- Colour variants as palette data: stock yellow-green negative; Optrex green on black; blue negative (white on blue, TuBika style); black/white.

### 4.3 Ambika hardware, OLED
Same view as 4.2 with the Raystar OLED palette: yellow (or white) dots, unlit dots invisible, no glow, pure black glass. Source: phase57 build page. Costs nothing beyond palette data once 4.2 exists.

### 4.4 Compact hardware (optional)
Only the LCD, the 8 knobs and S1 to S8, cropped (no part LED group, no board edge), for small screens: about 200 x 105 mm of panel, 1.9:1. Same view, a layout table switch. Grid as 4.2.

### 4.5 Eureka vector (optional, costs a port)
The fork's dark/light vector GUI. Only worth keeping if the user still wants it: needs porting to the parity parameter set (YAM, routing, additions) and removing its global statics. Otherwise drop it and delete the dead copies in `D:\000 software projects\eureka-vst\plugin\source\`.

Sizes: at 96 dpi true scale the hardware panel is about 981 x 590 pixels; at 4 pixels per mm about 1039 x 625. Suggested default: fit to 960 x 577 with zoom steps like the pixel view.

---

## 5. Suggested build order

1. Make the palette per-instance (problem 1); add the `theme` setting and OPTIONS row with one entry; move today's editor into `PixelFaceplateView` behind the shell. Snapshot test unchanged output.
2. `CharLcd` drawer + firmware-style line formatter; unit-render the 7 custom glyphs and the A00 table to a PNG.
3. `HardwarePanelView` with the LCD palette variants and the OLED palette.
4. Snapshot tool and palette checker per theme.
5. Optional: vector view port; optional: firmware UI page port for exact LCD behaviour.

---

## 6. Open questions for the user

1. Default LCD colour for the hardware theme: stock yellow-green on black, blue, or yellow OLED?
2. Keep the vector Eureka GUI (costs a port to the parity parameters) or drop it?
3. Hardware theme size: true scale (about 981 x 590) or fit to the current window size?
4. LCD pages: copy the firmware's page order and encoder behaviour exactly (bigger task: port the firmware UI), or keep the plug-in's own pages written in the LCD style?
5. Where should plug-in additions appear in the hardware theme (hidden, extra LCD page, or a marked extra button)?
6. Should the theme be saved per user only (current plan) or also stored in the project?
7. Confirm: one build and one plug-in identity from now on.

---

## 7. Sources

- Mutable Instruments DIY archive (repository): https://github.com/pichenettes/mutable-instruments-diy-archive — `docs/ambika/manual.md` (controls, page map, display examples), `docs/ambika/mobo.md` (LCD options, backlight resistor, Optrex), `docs/ambika/technotes.md` (LED multiplexing, 16 levels), `docs/ambika/mechanical.md` (case spacers), `docs/static/images/ambika_top.png` (panel diagram), `docs/static/images/ambika_mobo_top.pdf` (vector board drawing, measured), `docs/static/images/7612408910_27ce64ddcf_z.jpg` (LCD part number GDM4002A), `docs/static/images/7657771408_cf8760a980_z.jpg`, `docs/static/images/ambika_case_assembly.png`. Site root: https://pichenettes.github.io/mutable-instruments-diy-archive/ (the `/ambika/` page returned 404 on 2026-11-28).
- GDM4002A datasheet (third-party copy): https://www.zagroselec.ir/stfiles/getappdocument/1/true/eea71b88-ca65-464d-a779-268fc1de372f.pdf (dimensions, dot size, controller, memory map). Related variant sheet GDM4002A-FL-YBS-R (ST7066U): https://cdn.ozdisan.com/ETicaret_Dosya/30252_195199.pdf (unreachable 2026-11-28).
- Lumex 40x2 module (cross-check of 182 x 33.5 mm outline): https://www.mouser.com/datasheet/2/244/lumx_s_a0003593318_1-2274182.pdf
- OLED replacement build: https://phase57staging.pages.dev/build/ambika/oled (builder claim)
- TubeOhm TuBika (blue LCD): https://tubeohm.com/shop-hardware.html (builder claim)
- midibox forum, 40x2 LCD colours: https://midibox.org/forums/topic/18739-b-or-x-40x2-blue-lcd ; https://midibox.org/forums/topic/13129-40x2-green-on-black-optrex-displays-ordering-instructions/page/3
- Custom build with stock screen described as green/black: https://www.matrixsynth.com/2014/11/mutable-instruments-ambika.html
- Alternate enclosures: https://github.com/barnabywalters/ambika-enclosure ; https://www.printables.com/model/731628-case-for-the-mutable-instruments-ambika-synthesize ; https://waterpigs.co.uk/notes/4uSCa6
- Firmware (in this repository): `D:\000 software projects\eureka-vst\controller\hardware_config.h`, `controller\ui.h`, `controller\ui.cc`, `controller\leds.h`, `controller\display.h`, `controller\resources\characters.py`, `avrlib\devices\buffered_display.h`, `controller\hardware_design\case\case-rev07-golden-master.eps.gz`.
- Design rule: `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`; related look: `D:\000 software projects\TECH-WIKI\design\VFD_CHARACTER_DISPLAY_LOOK_20261120.md`.
