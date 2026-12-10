<p align="center">
  <img src="plugin/resources/hardware/logo_1x.png" alt="Shambika logo" width="168">
</p>

<p align="center"><b>A six-part hybrid polysynth plug-in by Phaos, based on the Mutable Instruments Ambika.</b></p>

Shambika is a modified fork of [eureka! by Tootable Instruments](https://github.com/Milkman8008/eureka-vst). It uses the original Ambika voicecard synthesis code and models of its analogue filters.

**Hardware-model accuracy is the defining purpose of Shambika.** The goal is to reproduce the Ambika's hybrid architecture as faithfully as possible: its original digital voicecard firmware and the behaviour of its analogue filter and VCA circuits, rather than merely approximate the character of the instrument.

Available for Windows x64 as a VST3 instrument and a standalone application.

**Current release:** [Alpha 0.2.4 (Revised)](https://github.com/Phaos2000/shambika/releases/tag/v0.2.4-alpha-win-r2).

## What's new in 0.2.5

- **Filter accuracy.** **At 4× oversampling, all three filter models matched their circuit references within 0.8% in output level at the tested points up to 8 kHz.** The largest differences were **0.43% for SVF, 0.16% for SMR4, and 0.77% for Ambika 4P**. Recordings of real Ambika hardware also guided the tuning. In the official 4P demo, the model’s median spectral slope was just **0.041 dB per octave** from the recording.
- **Ambika 4P.** The original four-pole low-pass card, hidden in 0.2.4, is now selectable per voice alongside SVF and the two SMR4 jumper settings. The experimental Shruthi modes are planned for a separate Shruthi plug-in.
- **Lower CPU.** Optimised the native filters, oscillators and output resampling, and moved oversampling-change preparation out of the audio callback's lock. The improvement varies with the patch, card and host setup.
- **Timing and recall.** Fixed intermittent arpeggiator dropouts at DAW loop boundaries and improved pattern and LFO sync across transport changes. Added Ambika-style NRPN editing and MIDI program/multi slots.
- **Interface.** Redesigned Panel’s SEQ/PATT and SAVE AS, separated Pixel’s EXTRAS global actions under SET ALL, and added built-in Help. Both themes are included.

[0.2.5 SVF and SMR4 tests](https://github.com/Phaos2000/shambika/blob/09c641fff6ba2f1110c7fffe41658ea367508643/plugin/tests/filter_bench.cc) · [Ambika 4P reference test](https://github.com/Phaos2000/shambika/blob/09c641fff6ba2f1110c7fffe41658ea367508643/plugin/tests/ambika_4p_reference_test.cc) · [0.2.5 manual and card setup](https://github.com/Phaos2000/shambika/blob/09c641fff6ba2f1110c7fffe41658ea367508643/README.md#filter-cards-and-init)

*Screenshots below are from 0.2.5.*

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
- Native Ambika filter models: SVF low-pass, band-pass and high-pass; Ambika 4P low-pass; and SMR4 with a two- or four-pole low-pass jumper.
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

The SVF, SMR4 and Ambika 4P filter and VCA models use the original circuit schematics and firmware control laws. At 4×, the wider Ambika 4P grid stayed within 1.45% of the circuit reference through its highest tested frequency (about 13 kHz). The standard 2× regression through 8 kHz had maximum level errors of 0.11129 dB for SVF, 0.04389 dB for SMR4 and 0.12260 dB for 4P. In the cited 4P recording comparison, the model’s resonance peak was 2.42 dB more prominent; the recording is not a calibrated electrical transfer measurement.

<p align="center">
  <img src="docs/hardware-modeling/circuit-response.webp" alt="Development comparison of the SVF and SMR4 model responses with their nominal circuit equations" width="900">
</p>

An earlier controlled six-voice SVF/SMR4 development benchmark used **54.85% fewer render-thread CPU cycles** than its pre-optimisation baseline, with bit-identical audio in 720 paired renders. That figure is for the tested engine workload, not whole-DAW CPU or a 0.2.4 vs 0.2.5 comparison.

[Hardware-model measurements and benchmark methodology](docs/hardware-modeling/README.md)

## Installing

1. Download the Windows x64 ZIP from [Releases](https://github.com/Phaos2000/shambika/releases/latest) and extract it.
2. For VST3, copy the entire `Shambika.vst3` folder into `C:\Program Files\Common Files\VST3\`, then rescan plug-ins in your DAW. Shambika appears under **Phaos**.
3. For standalone use, run `Shambika.exe`.

The Windows builds are unsigned, so SmartScreen may warn you.

Shambika has a different plug-in ID from eureka! and does not automatically replace it in existing DAW projects. Existing eureka! preset files can be used. Earlier Shambika project states are supported by migration code; automation for renamed waveform and sequence-length parameters needs to be reassigned.

## Getting started

- Play MIDI channel 1. By default, voices 1, 3 and 5 belong to part 1; voices 2, 4 and 6 belong to part 2 on channel 2. Use **OPTIONS > VOICE LAYOUT > ALL ON 1** in Panel or **OPTIONS > VOICES > ALL ON 1** in Pixel with the routing extra enabled for six voices on part 1.
- Select **LIBRARY**, then double-click a factory program or select it and press **LOAD**.
- Edit the selected part on **SYNTH**, **MOD** or **SEQ**. Use **MULTI** for voice assignments, MIDI channels and keyboard ranges.
- Drag knobs to change values. Panel offers optional knob-value readouts; Pixel shows the last-touched parameter in its display.
- Switch between Panel and Pixel from the theme controls. In 0.2.5, click the logo for About. In Panel, Ctrl-click switches directly to Pixel and Shift-click toggles the scope. Panel supports 1x, 1.5x and 2x; Pixel also supports 3x. Size is a user preference.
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
| VOICING / GLOBAL UNISON | Shared voice allocation and up to six eligible voices per note |
| YAM | Additional oscillator shapes |
| VOICE LAYOUT | All voices on part 1 when initialising |
| OWN OUTS | Separate voice outputs in supporting hosts |
| OUT GAIN | Master output gain |
| RESO TUNE | Tunes SMR4 and 4P self-oscillation to the cutoff frequency |
| LEVEL MATCH | Optional level balancing for SVF low-pass, SMR4 and 4P; off by default in 0.2.5 |

Disabling EXTRAS favours the original hardware's behaviour, but does not guarantee identical results. The switches are saved with projects and Shambika multis. **SAVE AS DEFAULT** sets the preferences for new instances.

## Known limitations

- The schematic tests do not quantify unit-to-unit variation or nonlinear accuracy across physical voicecards.
- See the release page for available downloads. The 0.2.5 notes above do not change the currently published version.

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
