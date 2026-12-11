<p align="center">
  <img src="plugin/resources/hardware/logo_1x.png" alt="Shambika logo" width="168">
</p>

<p align="center"><b>A six-part hybrid polysynth by Phaos, built on eureka! by Milkman8008 and based on the Mutable Instruments Ambika.</b></p>

Shambika is a modified fork of [eureka! by Tootable Instruments](https://github.com/Milkman8008/eureka-vst). It uses the original Ambika voicecard synthesis code and models of its analogue filters.

Available for Windows x64 as a VST3 instrument and a standalone application.

**Current release:** [Alpha 0.2.4 (Revised)](https://github.com/Phaos2000/shambika/releases/tag/v0.2.4-alpha-win-r2).

<p align="center">
  <img src="docs/images/screenshot-panel-synth.png" alt="Panel theme" width="960">
  <br><b>Panel theme</b>
</p>
<p align="center">
  <img src="docs/images/screenshot-pixel-synth.png" alt="Pixel theme" width="640">
  <br><b>Pixel theme</b>
</p>

## Features

- Six voices assignable to six parts, with individual MIDI channels and keyboard ranges.
- Ambika oscillators and wavetables, three envelopes, four LFOs, a 14-slot modulation matrix and four modulation modifiers.
- SVF, Ambika 4P low-pass and SMR4 filter models (including the SMR4 two-pole option). The 4P card is exposed on the development branch.
- Arpeggiator, step sequences up to 32 steps, alternate tunings, groove and clock synchronisation.
- Stereo panning, additional voice allocation modes, unison and separate voice outputs.
- 128 built-in Ambika factory programs and import of original Ambika files.
- Two switchable interfaces with adjustable size and display colours.

## Changes from eureka!

Shambika retains eureka!'s firmware port, factory programs, file import, program and multi saving, and stereo extensions. Its changes include:

- Filter and VCA models based on the Ambika voicecard schematics.
- Panel and Pixel interfaces, with controls arranged differently to suit each theme.
- Changes to clocking, arpeggiator behaviour, sequence lengths, alternate tunings and default voice routing.
- Individual switches for optional non-hardware features.
- Independent patch and sequence saving, improved program and multi storage, and preservation of imported Ambika objects.
- Revised preset library with type and origin filters, sortable columns and metadata editing.

## Installing

1. Download the Windows x64 ZIP from [Releases](https://github.com/Phaos2000/shambika/releases/latest) and extract it.
2. For VST3, copy the entire `Shambika.vst3` folder into `C:\Program Files\Common Files\VST3\`, then rescan plug-ins in your DAW. Shambika appears under **Phaos**.
3. For standalone use, run `Shambika.exe`.

The Windows builds are unsigned, so SmartScreen may warn you.

Shambika has a different plug-in ID from eureka! and does not automatically replace it in existing DAW projects. Existing eureka! preset files can be used. Earlier Shambika project states are supported by migration code; automation for renamed waveform and sequence-length parameters needs to be reassigned. The development branch retains native 4P card assignments but ignores obsolete Shruthi pole-mix, flavour and 4P MODES settings; those controls and their automation parameters are no longer offered.

## Getting started

- Play MIDI channel 1. By default, voices 1, 3 and 5 belong to part 1; voices 2, 4 and 6 belong to part 2 on channel 2. Use **OPTIONS > voices > ALL ON 1** with the routing extra enabled for six voices on part 1.
- Select **LIBRARY**, then double-click a factory program or select it and press **LOAD**.
- Edit the selected part on **SYNTH**, **MOD** or **SEQ**. Use **MULTI** for voice assignments, MIDI channels and keyboard ranges.
- Drag knobs to change values. Panel offers optional knob-value readouts; Pixel shows the last-touched parameter in its display.
- Pick a skin in **OPTIONS > SKIN**: Panel (the default), Pixel, or your own. Skins change colours and pictures, never the layout; see [docs/SKINNING.md](docs/SKINNING.md). Click the logo (either theme) for **ABOUT**; in Panel, Shift-click toggles the scope and Ctrl-click switches directly to Pixel. Panel supports 1x, 1.5x and 2x; Pixel also supports 3x. Size is a user preference.
- Press **F1**, or use **OPTIONS > HELP**, for the built-in help: the Ambika manual adapted to the plug-in, with annotated pictures of the theme you use.
- Click **SAVE** to update the current writable PROGRAM. Shift-click **SAVE**, or choose **SAVE AS** in the library, to open the storage dialog and choose PATCH, SEQUENCE, PROGRAM or MULTI. If the current PROGRAM has no writable file, SAVE opens the dialog instead.

## Presets and Ambika files

Shambika supports the four Ambika storage types:

| Type | What it stores | Shambika file | Ambika import |
|---|---|---|---|
| PATCH | Sound parameters | `.eurekapatch` | `.PAT` |
| SEQUENCE | Sequence data and associated settings | `.eurekaseq` | `.SEQ` |
| PROGRAM | Complete part | `.eurekapreset` | `.PRO` |
| MULTI | Complete instrument setup | `.eurekamulti` | `.MUL` |

Each type has its own saved identity and change tracking. A patch can be loaded without replacing the existing sequence, and a sequence can be loaded without replacing the sound. Saving a MULTI does not reset the modification status of individual PROGRAM files. Storage identities and modification baselines are retained in DAW project state.

In the storage dialog, **SAVE** updates the associated writable file of the selected type at its existing location. **SAVE AS** creates a separate file; replacing an existing writable file requires explicit confirmation.

Original Ambika SD-card files and supported SysEx dumps (`.syx`) can be loaded directly or imported into the library. Library imports retain the original hardware data and object type, including complete multis. Incomplete or ambiguous objects are rejected. Shambika's own file formats are not Ambika SD-card formats.

<p align="center">
  <img src="docs/images/screenshot-panel-presets.png" alt="Panel library" width="960">
  <br><b>Panel library</b>
</p>
<p align="center">
  <img src="docs/images/screenshot-pixel-presets.png" alt="Pixel library" width="640">
  <br><b>Pixel library</b>
</p>

Search by name, tags or author; filter by storage type, origin and tags. Click a column heading to sort. A single click selects a row; double-click, Enter or **LOAD** loads it. Right-click (or press Shift+F10 with a row selected) for LOAD, EDIT and DELETE. **EDIT** changes the name, sound tags and author; deletion requires confirmation.

Factory programs (ROM) are read-only. Imported hardware data is protected from overwrite; use **SAVE AS** to keep an edited version.

The default library is `Documents/Shambika/Presets`, including subfolders for patches, sequences, multis and imported files. **OPTIONS > PRESET FOLDER** selects another location. If the old `Documents/eureka` folder exists and the Shambika folder does not, its contents are copied on first use without deleting the originals.

## MIDI program and bank selection

Incoming MIDI Program Change selects slots 0–127. CC0 (Bank Select MSB) selects the bank, globally as on the original Ambika; CC32 does not change the receive bank.

| CC0 value | Bank |
|---|---|
| 0–25 | PROGRAM A–Z (receiving MIDI channel's parts) |
| 26–51 | MULTI A–Z (all six parts) |

Bank A falls back to the original numbered factory programs. In either theme, right-click a saved PROGRAM or MULTI in the library (or select it and press Shift+F10), then choose **MIDI SLOT**. Pick the bank and numbered slot; replacing an occupied slot or overriding a ROM address requires confirmation. This creates an independent copy of the saved file without loading it, and the library marks slot copies with their address (for example B042). Delete a user slot to restore ROM fallback in PROGRAM A. Manual file copying is also supported: copy a saved PROGRAM to `MIDI Banks/Programs/B/042.eurekapreset` inside your selected preset folder, for example. CC0 = 1 and Program Change = 42 recall it. For MULTI bank A, slot 9, use `MIDI Banks/Multis/A/009.eurekamulti` and CC0 = 26. A numbered PROGRAM A slot can override its factory counterpart. Editing a slot's display name in the library preserves its numbered file address. Empty or unsupported slots leave the sound unchanged.

The VST3 host's root program selector addresses MIDI channel 1; raw MIDI program messages retain their channels when the host delivers them. The extra **Current setup** host entry does not load a sound. Preset loading is asynchronous, so allow the program to finish loading before playing; it is not sample-accurate or guaranteed during faster-than-realtime export. Bank selection resets to A when a project is recalled; the actual loaded settings and preset identities are saved with the project. OPTIONS > PROGRAM RX disables incoming program selection per project, including the VST3 host selector; notes, sustain, expressive controllers and clock continue working.

## YAM firmware compatibility

With EXTRAS > YAM enabled, the MOD page exposes **VELO** (0–63) and **KEY** (-63–63) in the YAM VCF section. KEY adds bipolar keyboard modulation to Ambika's normal cutoff tracking; zero leaves the original tracking intact. Both values are stored per patch/part.

Before importing hardware files, select **OPTIONS > IMPORT AS > YAM** for files made with YAM firmware, or STOCK for official Ambika. The original formats are not reliably distinguishable from their bytes. Shambika translates YAM's oscillator numbering (including old saw) and filter modulation, preserves the original bytes in imported library objects, and records the source firmware. The import selector does not change the sound of previously saved native or imported presets. Factory ROM always uses stock numbering. Enable the YAM extra to hear the imported YAM additions.

## EXTRAS

Optional features can be disabled individually or together. Turning them off preserves their stored settings.

| Extra | Function |
|---|---|
| PAN / PAN MOD | Stereo positioning and modulation |
| VOICING / GLOBAL UNISON | Alternative voice allocation and up to six eligible voices per note |
| YAM | Additional oscillator shapes and filter velocity/key tracking; when disabled, corresponding stock waveforms play, filter additions are bypassed, and stored YAM settings are retained |
| VOICE LAYOUT | Allows the ALL ON 1 initialisation option |
| OWN OUTS | Separate voice outputs in supporting hosts |
| OUT GAIN | Master output gain |
| RESO TUNE | Tunes SMR4 and 4P self-oscillation to the cutoff frequency |
| LEVEL MATCH | Balances SVF low-pass, SMR4 and 4P filter levels; an optional gain correction, not hardware calibration |

Disabling EXTRAS favours the original hardware's behaviour, but does not guarantee identical results. The switches are saved with projects and Shambika multis. All individual EXTRAS are off in the factory configuration. **SAVE AS DEFAULT** sets the preferences for new instances.

## Known limitations

- CPU usage remains high, particularly with several active voices.
- The filter and VCA models use nominal schematic values and have passed controlled numerical tests. These do not establish physical voicecard accuracy: calibrated hardware measurements are still needed.
- NRPN receive is not implemented.
- This fork has been tested on Windows; macOS builds have not been verified.

## Building from source

Windows: Visual Studio 2022 or newer (Desktop development with C++) and CMake 3.22 or newer.

```powershell
git clone --recursive https://github.com/Phaos2000/shambika.git
cd shambika
cmake -S plugin -B plugin/build/win -G "Visual Studio 18 2026" -A x64
cmake --build plugin/build/win --config Release --target AmbikaPlugin_VST3 AmbikaPlugin_Standalone --parallel 1
```

For Visual Studio 2022, use `-G "Visual Studio 17 2022"`. Clone to a short path if Windows path-length limits cause problems. The binaries are under `plugin/build/win/AmbikaPlugin_artefacts/Release/`.

For macOS build instructions, implementation details and tests, see the [developer notes](plugin/README.md).

## Credits and licence

Shambika is by **Phaos** (Phaos2000), based on **eureka!** by **Tootable Instruments**. Both are based on **Ambika** by **Mutable Instruments**, designed by Émilie Gillet. See the [original Ambika README](AMBIKA-README.md). The plug-in uses JUCE.

Software: [GNU General Public License, version 3](LICENSE). Original Ambika hardware designs and documentation: CC BY-SA 3.0. The built-in help (`plugin/resources/help/help.txt`) is adapted from the [Ambika manual](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/manual/) by Émilie Gillet and shared under [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/). The names in the plug-in's ABOUT dialog (CREDITS and THANKS) are kept in `plugin/source/Credits.h`.

<p align="center">
  <img src="https://raw.githubusercontent.com/Phaos2000/yo/main/phaos.png?v=2" alt="PHAOS">
</p>
