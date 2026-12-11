# Skinning Shambika

A skin can redesign how Shambika looks: background art, knobs, keys, LEDs,
screws, logo, lettering and every colour, and where each
section of the window sits (see **Layout** below). Skins are pictures,
colours, a font and positions only; nothing in a skin runs.

The one rule: **no function can ever be hidden.** Every section must have a
place, inside the window, at a readable size, not over another section.
Shambika checks this when it loads a skin; a skin that breaks it is refused
(OPTIONS shows why) and Panel is shown instead.

## Choosing a skin

OPTIONS > SKIN:

- **NEXT**: the next skin (PANEL, PIXEL, then your skins in name order).
- **RELOAD**: reads the skin's files again after you edit them.
- **EXPORT**: copies the skin shown, with every colour and picture filled in,
  into your skins folder as "<name> copy", and switches to it. This is the
  template: export, then edit the copy.
- **FOLDER**: opens the skins folder.

The skin is a per-user setting, like the window size: every instance uses it.

## Where skins live

`Documents/Shambika/Skins/<skin name>/` (Windows:
`C:\Users\<you>\Documents\Shambika\Skins\<skin name>\`). A skin is one
folder:

```
My Skin/
  skin.json
  images/          (optional)
    background-synth-1_1x.png
    knob_1x.png
    font.png
    ...
```

`plugin/skins/Midnight` in the source is a small example: a few colours and
a recoloured lit LED, everything else built in.

To share a skin, zip its folder; to install one, unzip it into the skins
folder and press NEXT until it shows (or reopen the plug-in window).

## skin.json

```json
{
  "name": "My Skin",
  "author": "you",
  "base": "panel",
  "colours": {
    "accent": "#3cc8f0",
    "tintWarm": "#3a2a50"
  }
}
```

- `name`: shown in OPTIONS (24 characters at most). Without it, the folder name.
- `base`: `"panel"` or `"pixel"`, the look (and layout) the skin is built on.
- `panel` (Panel skins): `"frames": false` stops drawing the module frames,
  `"strips": false` the tinted title strips, for skins whose background art
  has its own. Section titles are still drawn, in the `legend` colour.
- `pixel` (Pixel skins): `"seeThrough": ["dark1", ...]`, the inks through
  which the background art shows (see Background art).
- `colours`: any of the roles below, as `#rrggbb` (or `#aarrggbb`). A role you
  leave out keeps the built-in colour, so a skin can be just a few lines.

Mistakes never break the plug-in: an unknown role or a bad colour is skipped
and named in OPTIONS next to the skin's name; a skin.json that does not parse
gives the built-in Panel.

## Background art

- Panel: `images/background-<page>-<1|2>_1x.png`, else
  `images/background-<page>_1x.png`, else `images/background_1x.png`,
  1008 x 648 (and `_1h5x`, 1512 x 972; without it the 1x picture is scaled
  up). Pages: `synth`, `mod`, `multi`, `library`, `seq`; 1 and 2 are the
  page's two halves (SEQ 2 is PATT). OPTIONS and EXTRAS open over the page
  they came from, on its background. The art replaces the plate; everything
  else is drawn on top of it.
- Pixel: `images/background_1x.png`, 640 x 400. Pixel is drawn in inks; the
  art shows wherever an ink listed in `seeThrough` is drawn (`dark1` is the
  faceplate ground, so `["dark1"]` puts the art behind every section).

### Layout guides

`docs/skin-guides/` has every page of both looks as built in
(`panel-<page>-<1|2>_1x.png` / `_1h5x.png`, `pixel-<page>_1x.png`) to paint
over, and `layout.json`: on each page, where every frame, frame title, knob,
key, LED, field and list sits, in 1x pixels. Regenerate them after a layout
change with `ambika_editor_snapshot <dir> --skin-guides`.

## Lettering

`images/font.png`: 96 x 64, 16 columns by 8 rows of 6 x 8 cells holding
ASCII 0-127 (left to right, top to bottom). Each glyph is the cell's top-left
5 x 7 pixels; an opaque pixel is ink, a transparent one is not. The size is
fixed so nothing moves. Panel: every legend and title. Pixel: its small text
and displays (key labels keep the built-in font). EXPORT writes the current
lettering as a starting point. The LCD keeps the hardware's character set.

## Pictures (Panel skins)

Put PNG files with these exact names in `images/`. Each picture comes at two
sizes: `_1x` (drawn at 1x, and doubled for 2x) and `_1h5x` (1.5x, and halved
for 0.75x). A picture must be exactly the built-in size, since the layout is
fixed; a picture of another size is ignored and the built-in one is drawn.
EXPORT writes every built-in picture, so you can paint over them.

| Files | Size 1x / 1.5x | What it is |
|---|---|---|
| `images/knob_1x.png`, `images/knob_1h5x.png` | 48 x 1488 / 72 x 2232 | knob filmstrip: 31 square frames stacked top to bottom, minimum first |
| `images/knobdata_1x.png`, `images/knobdata_1h5x.png` | 48 x 48 / 72 x 72 | the DATA encoder: one square frame |
| `images/key_1x.png`, `images/key_1h5x.png` | 32 x 18 / 48 x 27 | a key, up (its face is then painted with the keyFace/keyEdge colours: set those to #00000000 to keep your own face) |
| `images/keydown_1x.png`, `images/keydown_1h5x.png` | 32 x 18 / 48 x 27 | a key, held down |
| `images/ledoff_1x.png`, `images/ledoff_1h5x.png` | 8 x 8 / 12 x 12 | LED, unlit |
| `images/ledorange_1x.png`, `images/ledorange_1h5x.png` | 8 x 8 / 12 x 12 | LED, lit |
| `images/ledactivity_1x.png`, `images/ledactivity_1h5x.png` | 8 x 8 / 12 x 12 | LED, note activity (optional: without it, the built-in lit LED in the `activity` colour) |
| `images/ledred_1x.png`, `images/ledred_1h5x.png` | 8 x 8 / 12 x 12 | LED, red (warnings) |
| `images/screw_1x.png`, `images/screw_1h5x.png` | 16 x 16 / 24 x 24 | corner screw |
| `images/logo_1x.png`, `images/logo_1h5x.png` | 162 x 24 / 250 x 36 | the logo, top left |

Notes:

- The knob is a filmstrip: 31 square frames stacked top to bottom, the first
  at the minimum, the last at the maximum.
- Keys: after loading, the key's face is painted with the four key colours
  (`keyFaceTop`, `keyFaceBottom`, `keyEdgeTop`, `keyEdgeBottom`). To keep the
  face you drew, set those four to `#00000000` (transparent).

## Colour roles

Pixel draws everything from its inks, so on Pixel the colours are the whole
look. Pixel's display and LED colours from OPTIONS > COLOURS still apply on
top of a skin's `displayOn`, `displayHalo`, `displayOff`, `ledOn` and `ledOff`
(DEFAULT there gives the skin's).

### Panel colours

| Role | Built-in | Where it shows |
|---|---|---|
| `outline` | `#0000` | outlines and the darkest shadows |
| `plate` | `#0b0d` | panel ground; text on lit keys |
| `held` | `#1518` | module faces, list backgrounds |
| `field` | `#1f23` | value fields, the selected list line |
| `body` | `#2a2e` | unlit keys and chips, bar bodies |
| `lit` | `#474a50` | frame lines and table rules |
| `grey` | `#8a8e95` | dim legends, inactive keys |
| `legend` | `#f6f2` | legends, lit keys, the value cursor |
| `white` | `#ffff` | pure white highlights |
| `lcdBack` | `#0f04` | display background |
| `lcdOff` | `#2607` | display: unlit dots |
| `lcdOn` | `#e61e` | display: lit dots, HELP headings |
| `green` | `#dc3c` | spare green (OK marks) |
| `accent` | `#f09a1e` | accent: selections, lit LEDs' meaning |
| `warning` | `#d83a2a` | warnings, clipping |
| `accentDim` | `#3a2610` | dim accent (backgrounds of selections) |
| `activity` | `#5aa8e6` | note activity, second states (blue LEDs) |
| `tintWarm` | `#684821` | section strips: oscillators, mixer |
| `tintCool` | `#285e50` | section strips: filter, voice LFO, out |
| `tintSlate` | `#354d78` | section strips: envelopes, LFOs, modulation |
| `tintSequence` | `#59436d` | section strips: arpeggiator, sequencer |
| `tintMulti` | `#396475` | section strips: voices |
| `tintConfig` | `#602a27` | section strips: settings, library, options |
| `librarySecondary` | `#bbc0` | second-line text in the library |
| `keyFaceTop` | `#3338` | key sprite: face, top |
| `keyFaceBottom` | `#2428` | key sprite: face, bottom |
| `keyEdgeTop` | `#3a3f` | key sprite: top edge |
| `keyEdgeBottom` | `#181b` | key sprite: bottom edge |

### Pixel colours

| Role | Built-in | Where it shows |
|---|---|---|
| `black` | `#000000` | outlines, the darkest ground |
| `dark1` | `#101418` | faceplate ground |
| `dark2` | `#2a2a2e` | wells, frames |
| `dark3` | `#4a4a50` | raised parts, knob bodies |
| `mid` | `#808084` | dim text, knob markings |
| `light` | `#c0c0c0` | legends |
| `white` | `#ffffff` | bright text, highlights |
| `displayOff` | `#0f2e28` | display: unlit dots (the COLOURS display pick replaces it) |
| `displayHalo` | `#2f8f78` | display: glow (the COLOURS display pick replaces it) |
| `displayOn` | `#5ff0c8` | display: lit dots (the COLOURS display pick replaces it) |
| `ledOff` | `#5a1008` | LED unlit (the COLOURS LED pick replaces it) |
| `ledOn` | `#ff3a2a` | LED lit (the COLOURS LED pick replaces it) |
| `woodDark` | `#4e2810` | section frames in some header styles |
| `woodLight` | `#8c4c22` | spare |
| `accent` | `#d8b04a` | accent: selections, the additions mark |
| `navy` | `#000080` | section frames in some header styles |
| `accentDim` | `#5a4818` | dim accent |
| `tintWarm` | `#5a3a12` | section strips: oscillators, mixer |
| `tintCool` | `#1f5a4e` | section strips: filter, voice LFO, out |
| `tintSlate` | `#2a3a6a` | section strips: envelopes, LFOs, modulation |
| `tintSequence` | `#463f56` | section strips: arpeggiator, sequencer |
| `tintMulti` | `#315661` | section strips: voices |
| `keyFace` | `#303034` | key faces |
| `keyEdge` | `#37373c` | key edges |

## Layout (Panel and Pixel skins)

An optional `"layout"` object in skin.json moves and scales whole sections:

```json
"layout": {
  "width": 1260, "height": 680,
  "modules": { "PART": [24, 14], "DISPLAY": [318, 36, 1.0], "SETUP": [1060, 14] },
  "pages": {
    "synth": { "OSC 1": [62, 164], "FILTER": { "x": 122, "y": 284, "scale": 1.0 } },
    "seq-2": { "NOTES": [152, 164] }
  }
}
```

- `width`/`height`: the window at 1x (640-2048 by 400-1400), in Panel
  pixels or Pixel canvas pixels. Pixel shows it at its zoom, like the
  640 x 400 built-in; use scale 1 or 2 there to keep the pixels square.
- Each place is `[x, y]`, `[x, y, scale]` or `{x, y, scale}`, scale 0.5-2.
- `modules` holds sections on every page; `pages.<page>` (or
  `pages.<page>-<half>`) holds that page's sections and wins over `modules`.
- Section names per page: `docs/skin-guides/layout-panel.json` and
  `layout-pixel.json` place every section where it is built in. Paste one
  as `"layout"` into your skin.json and move things from there. Pixel pages
  are synth, mod, multi, library, seq; Panel pages add `-1`/`-2` halves.
- Lists and menus move with the section they open from; OPTIONS, EXTRAS
  and dialogs stay centred on their usual place.
- A Pixel skin's `background_1x.png` must be the layout's size.
- Refused: a section with no place, smaller than 8 px, off the window, or
  covering another; any control outside every section.

A worked example is `plugin/tests/skins/Layout/skin.json`.

## Part colours

OPTIONS > PART COLOUR (Pixel: COLOURS > PARTS) shows each part in its own
colour: the display takes the edited part's colour, and the part keys show
theirs. The colours are the roles `part1` to `part6` (both bases; defaults
amber, teal, coral, lime, sky, violet), so a skin can set its own.

