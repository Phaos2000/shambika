# Theme mockups: notes

Folder: `D:\000 software projects\eureka-vst\mockups\themes\`. Open `index.html` in a browser. Design mockups only: no plug-in code, nothing built, nothing committed.

The earlier pages are drawn by one script, `lcd.js`, as SVG in millimetres (decision Q49: fit to window, proportions kept). The current direction for the hardware theme is the sprite panel (`sprites.html`, built by `sprites\make_sprites.js` as 16-colour bitmaps). Its hard edges and 5x7 lettering do not survive free scaling, so the user decided (28 November 2026) that this theme has three fixed sizes, 1x, 1.5x and 2x, and the window snaps to them. This replaces Q49 (fit to window) for this theme.

## What each page shows

| Page | Shows |
|---|---|
| `index.html` | Links and the all-controls panel. |
| `hardware-panel.html` | Default view "All controls": every plug-in control on one panel in the hardware's style (glossy black acrylic with glare, knobs, square keys with LEDs, white legends, the 40x2 LCD as readout). Views "Strict replica" and "Strict, compact crop": the real Ambika front panel, 259.7 x 156.2 mm, 8 knobs, 8 keys, encoder, for reference. Keys are clickable; LCD colour switch; "outline guesses" marks unverified items in pink (strict views). |
| `lcd-colours.html` | The LCD in yellow-green on black (default, Q47), Optrex green, blue, black/white, plus an OLED extra. Whole module and an enlarged detail of the dots. |
| `lcd-pages.html` | Six plug-in pages in LCD style (Q50): oscillators, filter, envelope + LFO, modulation, additions, library. Also the 7 firmware custom characters, cursors, yen and arrows. |
| `vector-and-pixel.html` | The hardware-style panel beside a real snapshot of the current pixel faceplate and two real screenshots of the old vector GUI (Q48), from branch `fork/eureka-plugin`. |

| `sprites.html` | The all-controls panel built from separate indexed bitmaps (folder `sprites\`): plate, knob filmstrip (31 frames of 48 x 48, same layout as `plugin\skin-template\knob.png`), data knob, flat rectangular keys (up, down), LEDs, screw, logo, LCD module, 5x7 legend font. One 16-colour palette, 16-pixel grid unit, panel 1088 x 672. Rebuild with `node sprites\make_sprites.js`. This replaces the whole-image SVG as the direction for the hardware theme. |

## Sprite panel rules (current direction)

- Grid: unit 16 px. Knob columns every 4 units, rows every 8 units. Knob disc 40 px, key 32 x 16, LED 8, logo 16 tall, LCD bezel 624 x 80: all multiples of 8.
- Top band: three blocks of one height (y 56 to 136): PART keys (x 40 to 216), LCD (232 to 856), logo with data knob (872 to 1048). The side blocks are equal in width and both 16 px from the LCD.
- Sections: one title per rule; rule 2 units above the control centre line; knob legends and key legend plates share one line. The three envelope sections start at column 0 or 7 so ATTACK lines up.
- One plastic, one colour: knobs and keys share a body tone, a hard lit edge on the upper left and a hard black edge on the lower right. The LCD is lit the opposite way because it is recessed. No dither on controls.
- Plate: flat black, no reflection drawn on it. Horizontal bands, diagonal bands and a small glint were all tried and dropped (user decision, 28 November 2026: a mark on the plate reads as a row highlight or as random). The gloss is carried by the hard lit and shadow edges of the knobs and keys.
- Legends: knob legends are bare white 5x7 text; every key legend (page keys and part numbers) is a white plate with dark text, 2 px of white on each side. LED to key gap is 8 px everywhere.
- Keys in row four: PAGE (SYNTH, MOD, SEQ, MULTI, EXTRAS, OPTIONS) and PROGRAM (LIBRARY, SAVE). Programs are stepped with the data knob on the LIBRARY page, as on the hardware. The red SAVE key was dropped (a guess; all keys are now alike).
- Sizes: 1x is 1088 x 672 (files in `sprites\`). 1.5x is 1632 x 1008 (`sprites\x1.5\`), drawn again from the same rules on a 24-pixel unit, not resampled: straight lines 2 px, legends 8x10 (the 5x7 glyphs widened so the outer and middle strokes are 2 px), LCD dots 3 x 3 with character pitch 21 x 32. Everything curved at 1.5x (knobs, LEDs, screws, logo) is drawn on a grid of 2 x 2 pixel blocks, the same block as the 2 px lines, so curves step as coarsely as at 1x (user request, 28 November 2026: the first 1.5x set, drawn pixel by pixel, looked smoothed): knob 36 blocks with a disc of 30, LED 6 blocks, screw 12 blocks, logo 126 x 18 blocks = 252 x 36 px, exactly 1.5 times the 1x logo (stroke 2 blocks = 4 px, 9 x 9 block lotus quadrant). 2x is 2176 x 1344 (`sprites\x2\`), every 1x pixel doubled. Lines at 1.5x are slightly heavier in proportion than at 1x and 2x (2 px where 1.5 would be exact).
- Judging the bitmaps: view them only at one image pixel per screen pixel. An image viewer or a scaled display blends the pixels, which made the 1x legends look grey and the two sizes look different (user confirmed, 28 November 2026, that 1x and 1.5x match once shown unblended). `compare.html` (self-contained, both examples embedded) and `sprites.html` correct for the screen scaling.
- The data knob is the same disc as the other knobs; the build fails if its outline differs by a pixel. Its inner ring is centred on the visible face (1.5 px up and left of the disc centre at 1x), not on the disc.
- Known limits: LCD dots are solid 2 x 2 blocks with no gaps (gaps would make 40 characters wider than the panel allows); the LCD is drawn narrower than the real module relative to the knob pitch; legends use the LCD's 5x7 glyph table, which is still unverified (see below); the six part keys are an addition (the hardware has six LEDs there); the data knob keeps the thin top-edge ring the user approved.

## Design rules used (earlier SVG pages only)

- Smooth vector drawing (superseded for the hardware theme by the sprite panel above). The era reference is the hardware itself (2011-12 laser-cut glossy black acrylic, white legends, bold Helvetica-style capitals).
- One grid unit: 4.445 mm, a quarter of the hardware key pitch (17.78 mm). All-controls panel: controls every 4 units in 16 columns, rows every 8 units, panel 68 x 42 units (302.26 x 186.69 mm, 1.62 : 1). Offsets are whole or half units. Keys keep the hardware cap size.
- LCD: real module size (182 x 33.4 mm), 5x8 dots, dot 0.60 x 0.65 mm, cell pitch 3.70 x 5.95 mm. Colours are palette data only.
- Shiny black acrylic, drawn with the limits of 1990s screen graphics (no physical dirt, no soft glows, no halo round the LCD): a short palette ramp in flat bands down the plate, ordered dither (75, 50, 25 per cent; 0.5 mm cell) where bands meet, no mirror images of the controls. Knobs are concentric flat tones (shadow, skirt, top face) with one hard highlight arc on the face and a pointer mark on the skirt.

## Measured, estimated, guessed

- Measured (board drawing, THEMES_DESIGN.md 2.1): board outline, LCD module and glass, 8 pots, keys S1 to S8.
- Estimated from a raster image: LED row height, encoder position, part LEDs, status LED.
- Guessed: every printed legend, case screws, knob cap shape, LCD bezel width.
- Character table (codes 0x20 to 0x7F) was written from memory and must be checked against the KS0066U / HD44780 A00 datasheet before use. The 7 custom characters are copied from `controller\resources\characters.py`.
- Known exception to alignment in the strict replica: knobs sit about 3.4 mm right of their LCD columns, because the real pot pitch (37.46 mm) differs from the LCD column pitch (37.0 mm).

## Open questions

1. Black/white LCD: drawn as white on black. Should it be black on white instead, or both?
2. All-controls panel: where do the MOD, SEQ, MULTI, EXTRAS, OPTIONS and LIBRARY pages live? Drawn only as keys; proposal is that they show on the LCD and are edited with the data knob, as on the hardware. The arpeggiator has no control yet.
3. The oscilloscope of the pixel faceplate has no place on the all-controls panel yet. Keep it (where?), or drop it in this theme?
4. Sprite panel: the OUT section spans columns 14 and 15 of knob row three but holds one knob (VOLUME); column 15 is free. Leave empty, or use it (for example for the planned raga control)?
5. Additions page: its own key, or part of OPTIONS?
6. Should the strict 8-knob replica also be a selectable theme, or stay a reference only?
7. Surface treatment (bands, dither): is the strength right, and should the dither cell be coarser?
8. Legends are guesses. Is a photo of the real printed panel available to copy from?
9. Vector theme: it predates the newer parameters (YAM shapes, voice routing, additions). Extending it is separate work; not sketched.
10. The pixel snapshot is dated 21 November 2026 and may predate header changes.

## Name

User decision, 28 November 2026: the plug-in is to be called "Shambika" (so much has changed that a new name makes sense; a play on "a sham version of the Ambika", fitting the aim of hardware parity). The sprite logo carries that wordmark. The mark beside it is an eight-petalled lotus seen from above with a centre dot (the traditional plan of Shambhala; user choice, fits the planned ragas), hand-drawn as a mirrored 8 x 8 pixel quadrant in a 16 x 16 light box. The logo stands over the data knob in the top right block and nearly fills its width: 168 x 24 at 1x (3 px stroke, 12 x 12 lotus quadrant), 252 x 36 at 1.5x (drawn in 2 px blocks: 4 px stroke, 9 x 9 block quadrant), 336 x 48 at 2x, so it is the same share of the panel at every size. The wordmark is built from whole-pixel bars and exact circle rings (bowls are circles and arches half circles, echoing the round lotus; one stroke, x-height half the cap height; user choice, 28 November 2026, Latin letters kept and no imitation of an Indic script); the S is two equal rings, the lower one the upper turned half round, each terminal a full quarter circle (redrawn 28 November 2026 because the first S had unequal bowls and short hooks and looked askew); the earlier version stamped a pen along curves and looked wobbly (user, 28 November 2026). It was enlarged from 112 x 16 on 28 November 2026 because the user found it tiny.
