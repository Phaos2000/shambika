# Pixel-to-Panel conversion inventory

This is the source/UI inventory for removing the separate Pixel editor from
the next-release product target while retaining Pixel as a skin.

## Unique Pixel Options workflows

| Pixel editor feature | Converted Panel behaviour | Disposition |
|---|---|---|
| Theme switch between Pixel and Panel editors | Panel Skin row offers Pixel, Choose, Folder and Reset | Replaced |
| COLOURS chooser and colour wheel | User edits the active skin's palette file; Folder opens the Skins directory | Replaced by skin authoring |
| Four random palette pairs and Shuffle | Multiple named skin packages can be kept side by side | Not retained as an in-plugin randomizer |
| 3× editor zoom | Panel 1× / 1.5× / 2× with automatic 0.75× fit fallback | Deliberately not retained |

The display and LED colour settings are per-user preferences, not song state.
They survive the Pixel-to-Panel preference migration and are applied as
overrides when the shipped Pixel package is selected.

## Options with Panel equivalents

- Pixel oversamp → Panel OVERSAMPLING.
- Pixel voices → Panel VOICE LAYOUT.
- Pixel cards → Panel ALL CARDS.
- Pixel jumper → Panel SMR4 JUMPER.
- Pixel preset cards → Panel PRESET CARDS.
- Pixel presets → Panel PRESET FOLDER.
- Pixel program rx → Panel PROGRAM RX.
- Pixel import as → Panel IMPORT AS.
- Pixel info → Panel INFO (Help and About).

Panel also has KNOB VALUES and INIT workflows. The old editor's page controls
are not represented by the skin format: Panel's existing page model, parameter
controls and hit targets remain the sole product interaction model.

The apparent Pixel-only pattern_note and pattern_velocity IDs were checked
against Panel's sequence implementation: Panel's stepLane uses those same
parameters, alongside pattern_gate and pattern_legato. The Pixel ARP and
sequence workflows likewise map to Panel's SEQ page. No synth parameter
control or host automation ID was identified as Pixel-only in this audit.

## Product boundary

- PixelFaceplateView.cpp/.h stay in Git and are compiled by legacy UI test
  targets only.
- The shipping product target compiles PluginEditor, HardwarePanelView,
  PanelSkinManager and the Pixel drawing primitives, but not PixelFaceplateView.
- The Pixel skin renderer changes only paint operations and palette selection.
  It cannot provide a control, parameter, event handler, layout, or DSP code.
