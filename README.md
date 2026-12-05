<p align="center">
  <img src="plugin/resources/hardware/logo_1x.png" alt="Shambika logo" width="168">
</p>

<p align="center"><b>A six-part hybrid polysynth plug-in by Phaos, based on the Mutable Instruments Ambika.</b></p>

Shambika is a modified fork of [eureka! by Tootable Instruments](https://github.com/Milkman8008/eureka-vst). It uses the original Ambika voicecard synthesis code and models of its analogue filters.

**Hardware-model accuracy is the defining purpose of Shambika.** The goal is to reproduce the Ambika's hybrid architecture as faithfully as possible: its original digital voicecard firmware and the behaviour of its analogue filter and VCA circuits, rather than merely approximate the character of the instrument.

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
- SVF and SMR4 filter models, including the SMR4 two-pole option.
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

## Hardware-model accuracy

The SVF and SMR4 work reconstructs the original Mutable Instruments circuit schematics, including the firmware's VCA control table, nominal cutoff tracking and circuit-modelled resonance. Development measurements from December 2026 show:

- **SVF:** maximum small-signal magnitude-response error of **0.112 dB** in the original circuit-reference regression.
- **SMR4:** maximum error of **0.050 dB** in the same regression suite.
- **304/304** schematic, firmware DAC and signed-response checks passed.
- A separate frequency sweep across five SVF/SMR4 modes found a worst-case difference of **0.132 dB across 243 measurements**.
- **Sustained SVF self-oscillation** at maximum resonance; the original Eureka SVF core decays under the same test conditions.

<p align="center">
  <img src="docs/hardware-modeling/circuit-response.png" alt="Shambika's measured magnitude responses practically overlap the original Ambika SVF and SMR4 circuit equations." width="900">
</p>

<p align="center">
  <img src="docs/hardware-modeling/svf-self-oscillation.png" alt="Matched software resonance test: original Eureka SVF decays after excitation stops; Shambika sustains a tone at approximately 404 Hz." width="900">
</p>

Performance work has also reduced render-thread CPU cycles by **54.85%** in a controlled six-voice SVF/SMR4 benchmark (240 configurations, 720 paired renders with bit-identical audio).

These are development test results, not a claim that the currently downloadable alpha contains every change. The frequency-response comparison uses schematic-derived reference equations, not direct measurements of a physical voicecard. Physical hardware recordings are being used to refine nonlinear behaviour; 4P, 4PM and Polivoks work is ongoing.

[Read the detailed hardware-modeling and performance results, including the measurement data and test methodology.](docs/hardware-modeling/README.md)

## Installing

1. Download the Windows x64 ZIP from [Releases](https://github.com/Phaos2000/shambika/releases/latest) and extract it.
2. For VST3, copy the entire `Shambika.vst3` folder into `C:\Program Files\Common Files\VST3\`, then rescan plug-ins in your DAW. Shambika appears under **Phaos**.
3. For standalone use, run `Shambika.exe`.

The Windows builds are unsigned, so SmartScreen may warn you.

Shambika has a different plug-in ID from eureka! and does not automatically replace it in existing DAW projects. Existing eureka! preset files can be used. Earlier Shambika project states are supported by migration code; automation for renamed waveform and sequence-length parameters needs to be reassigned.

## Getting started

- Play MIDI channel 1. By default, voices 1, 3 and 5 belong to part 1; voices 2, 4 and 6 belong to part 2 on channel 2. Use **OPTIONS > voices > ALL ON 1** with the routing extra enabled for six voices on part 1.
- Select **LIBRARY**, then double-click a factory program or select it and press **LOAD**.
- Edit the selected part on **SYNTH**, **MOD** or **SEQ**. Use **MULTI** for voice assignments, MIDI channels and keyboard ranges.
- Drag knobs to change values. Panel offers optional knob-value readouts; Pixel shows the last-touched parameter in its display.
- Switch between Panel and Pixel from the theme controls. Clicking the Panel logo switches directly to Pixel; Shift-click toggles the scope. Panel supports 1x, 1.5x and 2x; Pixel also supports 3x. Size is a user preference.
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

## EXTRAS

Optional features can be disabled individually or together. Turning them off preserves their stored settings.

| Extra | Function |
|---|---|
| PAN / PAN MOD | Stereo positioning and modulation |
| VOICING / UNISON | Shared voice allocation and up to six voices per note |
| YAM | Additional oscillator shapes |
| ROUTING | All voices on part 1 when initialising |
| OWN OUTS | Separate voice outputs in supporting hosts |
| OUT GAIN | Master output gain |
| WHISTLE | Tunes SMR4 self-oscillation (off by default) |
| LEVEL MATCH | Compensates for differences in self-oscillation levels (on by default) |

Disabling EXTRAS favours the original hardware's behaviour, but does not guarantee identical results. The switches are saved with projects and Shambika multis. **SAVE AS DEFAULT** sets the preferences for new instances.

## Known limitations

- CPU usage remains high, particularly with several active voices.
- The filter and VCA models have not been calibrated against physical voicecards.
- The unfinished 4P filter card is hidden.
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

Shambika is by **Phaos** (Phaos2000), based on **eureka!** by **Tootable Instruments**. Both are based on **Ambika** by **Mutable Instruments**, designed by Emilie Gillet. See the [original Ambika README](AMBIKA-README.md). The plug-in uses JUCE.

Software: [GNU General Public License, version 3](LICENSE). Original Ambika hardware designs and documentation: CC BY-SA 3.0.

<p align="center">
  <img src="https://raw.githubusercontent.com/Phaos2000/yo/main/phaos.png?v=2" alt="PHAOS">
</p>
