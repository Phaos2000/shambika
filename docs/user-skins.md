# Shambika Panel skins (schema v1)

Shambika has one product editor and one built-in fallback: **Panel**. A skin
changes visual treatment without changing control geometry, labels, hit
targets, keyboard behaviour, automation, parameter IDs or accessibility.

**Pixel is a skin package, not a second editor and not a second built-in
fallback.** The converted Pixel package is shipped with Shambika and copied
into the user's Skins directory the first time Pixel is selected. From then
on it is an ordinary editable user skin.

## Select and install

Panel **Options → Panel Skin** provides four actions:

- **Pixel** selects the shipped Pixel skin package. On first selection, its
  manifest and palette are installed into the user Skins directory.
- **Choose** selects a skin directory directly inside that directory.
- **Folder** opens the user Skins directory.
- **Reset** restores the built-in Panel appearance.

To install another skin, copy its complete directory into the user Skins
directory, then choose it from Panel Options. The directory is under the
platform's per-user application-data location, in Shambika/Skins.

The source tree contains two complete examples:

- plugin/resources/example-skins/pixel — the converted Pixel skin.
- plugin/resources/example-skins/ember — a minimal Panel-renderer skin.

The shipped Pixel package is embedded as data only to seed the user folder.
It is not treated as a built-in renderer fallback. If the user already has a
pixel directory, Shambika never overwrites it. A malformed or incompatible
package falls back to Panel.

## What was converted from Pixel

The Pixel skin retains the recognizable indexed palette, spun-metal faceplate,
pixel-style knobs and buttons, VFD display, LEDs, section-header gradients and
logo. These are appearance treatments painted by the single Panel view.
Panel retains its fixed 1008 × 648 control layout, navigation, labels, hit
targets, keyboard behaviour, automation and accessibility.

### Pixel-only options and workflows

| Previous Pixel option | Panel disposition |
|---|---|
| PIXEL / PANEL editor switch | Replaced by Panel Skin → Pixel / Reset |
| 1× / 1.5× / 2× / 3× size | Panel offers 1×, 1.5× and 2×; 0.75× remains its automatic fit fallback. Pixel's 3× option is intentionally not carried over. |
| COLOURS wheel | Replaced by editing the active Pixel skin's palette.json; Folder opens the user skin directory. |
| Four random colour pairs | Not carried over as a runtime palette generator; authors can save any number of named skin packages. |
| SHUFFLE / RESET colours | Replaced by editing or replacing the palette file; Reset selects the built-in Panel, not a colour shuffle. |

The remaining Pixel Options workflows have Panel equivalents: oversampling,
voice layout, all-voice filter-card selection, SMR4 jumper, preset-card loading,
preset folder, MIDI program receive, import format, Help and About. Panel also
exposes its knob-value readout and INIT workflows. No synth parameter or
automation control is defined by the skin format; the Panel control model
remains authoritative.

Existing per-user Pixel display and LED colour choices survive migration.
They are applied as overrides when the shipped Pixel skin (id pixel) is
selected, without modifying the package palette or unrelated skins.

## Package layout

Schema v1 uses three fixed filenames. Only panel.png is optional.

~~~text
my-skin/
  manifest.json
  palette.json
  panel.png       # optional decorative backplate
~~~

Example manifest:

~~~json
{
  "schema_version": 1,
  "id": "my-skin",
  "name": "My Skin",
  "author": "Your name",
  "renderer": "panel"
}
~~~

The renderer is either panel or pixel. It selects one of two compiled visual
treatments; it does not load code. Pixel skins may set header_style (integer
0–9, default 5) and logo_look (integer 0–3, default 0). The directory name
must exactly match id. IDs are 1–40 lowercase ASCII letters, digits, hyphens
or underscores. Names and authors are limited to 64 characters. The id panel
is reserved for the built-in fallback.

### Panel renderer palette

A Panel skin's palette.json has schema_version: 1 and all 13 required
semantic colours:

- accent, accent_dim, activity, text_on_accent, dim_legend
- tint_warm, tint_cool, tint_slate, neutral_strip, warning
- tint_sequence, tint_multi, tint_config

Each colour is #RRGGBB.

### Pixel renderer palette

A Pixel skin's palette.json has schema_version: 1 and all 24 Pixel ink roles:

- black, dark_1, dark_2, dark_3, mid, light, white
- display_off, display_halo, display_on
- led_off, led_on
- wood_dark, wood_light
- gold, navy, gold_dim
- tint_warm, tint_cool, tint_slate, tint_sequence, tint_multi
- key_face, key_edge

Each colour is #RRGGBB. All 24 entries are required.

### Optional Panel artwork

panel.png, when supplied, must be a PNG exactly **1008 × 648** pixels and
no larger than **2 MiB**. It replaces only the decorative backplate. Do not
draw controls, labels, text, hit targets or accessibility information into it;
Panel draws those itself above the artwork.

## Safety and compatibility

A skin cannot change control geometry, control ordering, labels, hit targets,
keyboard behaviour, automation, parameter IDs, accessibility descriptions,
Help navigation or project/preset data. Skin selection is stored in the user's
Shambika settings, never in a song or preset.

Schema v1 reads only manifest.json, palette.json and the optional panel.png
in the selected skin directory. The manifest cannot point to arbitrary files.
No scripts, network access or dynamic code loading are supported. Manifest
and palette files have strict size limits; unsafe paths, symbolic links,
malformed data, unsupported schemas and invalid artwork reject the complete
skin and use the built-in Panel instead.

The old PixelFaceplateView source remains in Git for historical reference
and legacy regression tests, but is not compiled into the product plug-in.
