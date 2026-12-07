<p align="center">
  <img src="plugin/resources/hardware/logo_1x.png" alt="Shambika logo" width="168">
</p>

<p align="center"><b>A six-part hybrid polysynth by Phaos, built on eureka! by Milkman8008 and based on the Mutable Instruments Ambika.</b></p>

Shambika is a modified fork of [eureka! by Tootable Instruments](https://github.com/Milkman8008/eureka-vst). It uses the original Ambika voicecard synthesis code and models of its analogue filters.

Available for Windows x64 as a VST3 instrument and a standalone application.

The [Windows release page](https://github.com/Phaos2000/shambika/releases) lists the ZIP and matching source for each version.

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
- Choose a native filter card for each voice. SVF offers low-pass, band-pass and high-pass. Ambika 4P is a four-pole low-pass. SMR4 offers four-pole and two-pole low-pass via its jumper setting.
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

1. Download the Windows x64 ZIP for the version you want from [Releases](https://github.com/Phaos2000/shambika/releases) and extract it. The ZIP contains the VST3 bundle, standalone application and GPL licence.
2. For VST3, copy the entire `Shambika.vst3` folder into `C:\Program Files\Common Files\VST3\`, then rescan plug-ins in your DAW. Shambika appears under **Phaos**.
3. For standalone use, run `Shambika.exe` from the extracted folder. Select your audio output and MIDI input in the standalone audio/MIDI settings.
4. To check the install, insert **Shambika** on an instrument track or open the standalone. Check the version under **ABOUT** (click the logo), open **LIBRARY**, load a ROM program on part 1, and play a note on MIDI channel 1. In the DAW, save the project, close it and reopen it to check the sound and program recall.

The Windows builds are unsigned, so SmartScreen may warn you. Both formats use the Microsoft Visual C++ v14 x64 runtime. If Windows reports a missing `MSVCP140` or `VCRUNTIME140` DLL, install or repair the [x64 Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe), restart the standalone or DAW, and rescan the plug-in in the DAW.

Shambika has its own plug-in ID. To use a preset from eureka! in an existing project, insert Shambika and load the file. Earlier Shambika projects retain their saved waveform and sequence-length values. Reassign host automation lanes that target the old parameter IDs. Shambika restores the project's saved per-voice cards, including native 4P and either SMR4 jumper position. A project that predates card selection opens with six SVFs. Retired Shruthi pole-mix, flavour and 4P MODES values are discarded on migration. Automation lanes for those retired controls have no destination.

## Getting started

- Play MIDI channel 1. By default, voices 1, 3 and 5 belong to part 1; voices 2, 4 and 6 belong to part 2 on channel 2. Use **OPTIONS > VOICE LAYOUT > ALL ON 1** in Panel or **OPTIONS > VOICES > ALL ON 1** in Pixel with the routing extra enabled for six voices on part 1.
- Select **LIBRARY**, then double-click a factory program or select it and press **LOAD**.
- Edit the selected part on **SYNTH**, **MOD** or **SEQ**. Use **MULTI** for voice assignments, MIDI channels and keyboard ranges.
- Drag knobs to change values. Panel offers optional knob-value readouts; Pixel shows the last-touched parameter in its display.
- Switch between Panel and Pixel from the theme controls. Click the logo (either theme) for **ABOUT**; in Panel, Shift-click toggles the scope and Ctrl-click switches directly to Pixel. Panel supports 1x, 1.5x and 2x; Pixel also supports 3x. Size is a user preference.
- Press **F1**, or use **OPTIONS > HELP**, for the built-in help: the Ambika manual adapted to the plug-in, with annotated pictures of the theme you use.
- Click **SAVE** to update the current writable PROGRAM. Shift-click **SAVE**, or choose **SAVE AS** in the library, to open the storage dialog and choose PATCH, SEQUENCE, PROGRAM or MULTI. If the current PROGRAM has no writable file, SAVE opens the dialog instead.

## Filter cards and INIT

On **MULTI**, choose a card for each voice. The part's **CARD** selector changes the voices assigned to that part. To fit one card to all six voices, use **OPTIONS > ALL CARDS** in Panel or **OPTIONS > CARDS** in Pixel. This also remembers the card for new instances and **INIT ALL PARTS**. The factory default is SVF. In OPTIONS, **SMR4 JUMPER** (Panel) or **JUMPER** (Pixel) changes every fitted SMR4 between two-pole and four-pole low-pass. When SMR4 is the default card, this also remembers the jumper for future instances and all-parts resets.

**OPTIONS > PRESET CARDS** starts on **IGNORE**. Programs and multis then play through the cards already fitted. Choose **LOAD** to use card assignments stored in a preset where present. Reopening a DAW project restores the cards saved in that project under either preference.

| Theme | Where to find INIT | What to choose |
|---|---|---|
| Panel | **OPTIONS > INIT** | **PART** with the edited part's number, or **ALL PARTS**. **LIBRARY > INIT** also resets the edited part. |
| Pixel | **INIT** beside **SAVE** | **INIT PART** with the edited part's number, or **INIT ALL PARTS**. |

A part reset loads the starting program for that part. An all-parts reset also resets the instrument setup and fits the default card to all six voices. Both resets store the previous PROGRAM or MULTI in the current instance's **VERSIONS** history.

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

The VST3 host's root program selector addresses MIDI channel 1; raw MIDI program messages retain their channels when the host delivers them. The extra **Current setup** host entry does not load a sound. During live playback, program changes load asynchronously. Send the change ahead of the first note that needs the new sound. When a VST3 host requests offline processing, Shambika prepares the MIDI banks in advance and applies changes to valid prepared slots at their event positions during the render. Bank selection resets to A when a project is recalled; the actual loaded settings and preset identities are saved with the project. OPTIONS > PROGRAM RX disables incoming program selection per project, including the VST3 host selector; notes, sustain, expressive controllers and clock continue working.

## MIDI parameter editing (NRPN)

Shambika receives Ambika-style NRPN edits on each part listening to the message's MIDI channel, including parts set to Omni. For example, to open the filter cutoff fully on a receiving part, send **CC99 = 0**, **CC98 = 16**, **CC6 = 0**, then **CC38 = 127**, in that order. CC96 and CC97 step the selected parameter up or down. See **F1 > MIDI** for the address ranges. For ordinary DAW automation, select the parameter for the part in your host.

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

- The filters model the Ambika voicecard circuits. The available numerical comparisons describe model behavior. Quantitative accuracy against physical cards still requires measurements with known settings.
- The public download described here contains Windows x64 VST3 and standalone. The native build workflow also exercises Linux x64 and universal macOS. Each workflow run records the results for its revision.

## Building from source

Use the source tag on the matching release page to reproduce a published version. For a development build on Windows, use Visual Studio 2022 or newer (Desktop development with C++) and CMake 3.22 or newer.

```powershell
git clone --recursive --branch ambika-parity https://github.com/Phaos2000/shambika.git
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
