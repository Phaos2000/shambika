<p align="center">
  <img src="plugin/resources/hardware/logo_1x.png" alt="Shambika logo" width="168">
</p>

<p align="center"><b>A six-part hybrid polysynth plug-in by Phaos, built on the
Mutable Instruments Ambika.</b></p>

<p align="center">
  <img src="docs/images/screenshot-panel-synth.png" alt="Shambika Synth page on the hardware panel" width="960">
  <br><i>Hardware panel theme.</i>
  <br><br>

Shambika runs the original Ambika voicecard firmware natively on your
computer, with eureka!'s stereo panning and extras. New in Shambika:
filter models built from the analog filter card schematics.

> [!WARNING]
> **Work in progress. Known issues in this build:**
>
> - **High CPU use.** Expect about 28% of one core while playing, with
>   spikes to 50% or more on some patches. It is worst with 6-voice
>   unison, but use is high and uneven across the whole plug-in. The
>   analog filter and VCA models run at a high internal rate and have not
>   been optimised or profiled yet. Until that is fixed, use fewer voices,
>   avoid large unison, or freeze/bounce tracks.
> - **The 4P filter card is unfinished.** 4P is an Ambika voice card (it is
>   in the Ambika hardware files) whose filter comes from the Shruthi-1
>   synth's 4-Pole Mission board. It is hidden for now; use the SVF or SMR4
>   card.
> - **Interface and layout fixes are still under way.**
> - **The waveform selector buttons in the Pixel theme are much too large!** Just haven't had the time to fix it

It is a modified fork of eureka! by Tootable Instruments
([Milkman8008/eureka-vst](https://github.com/Milkman8008/eureka-vst)). It
adds two interfaces you can switch between in
**OPTIONS > theme**:

- **Pixel faceplate**: a hand-pixelled, mid-90s hardware faceplate, a
  640x400 bitmap in a strict 16-colour palette, with bitmap fonts, a 40x2
  VFD-style display and a live oscilloscope, at 1x, 1.5x, 2x or 3x.
- **Hardware panel**: the front panel drawn as sprites on one 16-pixel grid,
  with the 40x2 character display in the HD44780 font, at 1x, 1.5x or 2x.

It comes as VST3 and as a standalone app.

- 6 parts, each with its own patch, and 6 voices you can share between them
- The Ambika's oscillators and wavetables, plus 3 envelopes, 4 LFOs and a
  14-slot modulation matrix
- Models of the Ambika analog filter cards (SVF, SMR4) and the VCA, built
  from the card schematics (see [How the filters are modelled](#how-the-filters-are-modelled))
- Arpeggiator and step sequencers that follow the hardware's behaviour:
  sequences up to 32 steps, alternate tunings per part, an internal clock with groove
  and latch, and synced LFOs that follow the song position (see
  [Hardware behaviour](#hardware-behaviour))
- Keyboard splits, cyclic and poly voice allocation, and unison up to 6 voices
- Preset library with tags, the 128 Ambika factory programs built in, and
  import of Ambika `.PAT` / `.PRO` / `.MUL` / `.SEQ` / `.syx` files (all from
  eureka!). New here: sorting by name, tags or file type
- Pixel faceplate at 1x / 1.5x / 2x / 3x; the last size you pick is
  remembered for every song and new instance

<p align="center"><b>Hardware panel theme: Mod, Multi, Seq and Library pages</b></p>
<p align="center">
  <img src="docs/images/screenshot-panel-mod.png" alt="Mod page, hardware panel theme" width="470">
  <img src="docs/images/screenshot-panel-multi.png" alt="Multi page, hardware panel theme" width="470">
  <br>
  <img src="docs/images/screenshot-panel-seq.png" alt="Seq page, hardware panel theme" width="470">
  <img src="docs/images/screenshot-panel-presets.png" alt="Library page, hardware panel theme" width="470">
</p>

---

## Installing (Windows)

1. Download the Windows zip from
   [Releases](https://github.com/Phaos2000/shambika/releases/latest) and
   unzip it.
2. Copy the `Shambika.vst3` folder to `C:\Program Files\Common Files\VST3\`.
3. Rescan plug-ins in your DAW. Shambika appears under
   **Phaos**. Or run `Shambika.exe` for the standalone app.

The builds are not code-signed, so Windows SmartScreen may warn the first
time. Shambika keeps eureka!'s plug-in ID, presets and saved songs, so it
opens projects made with eureka! and replaces it.

For macOS, the original release is at
[Milkman8008/eureka-vst](https://github.com/Milkman8008/eureka-vst/releases).
This version can be built on a Mac (see [Building](#building)), but it has
only been tested on Windows.

---

## Quick start

1. Load Shambika on a MIDI track set to channel 1 and play: you hear part 1's
   **Init** sound on voices 1, 3 and 5, the hardware's default layout (parts 1
   and 2 each listen on their own MIDI channel). For all six voices on part 1,
   use **OPTIONS > voices > ALL ON 1**.
2. Click **LIBRARY**, then click a factory program to load it.
3. Shape the sound on the **SYNTH** page, then save it with **SAVE...**.

## The interface

**Top row** (the same on every page)
- **PART 1-6**: chooses which part the Synth and Mod pages edit.
- **PAGE**: **SYNTH**, **MOD**, **SEQ** and **MULTI**. **LIBRARY** opens the preset list.
- **SETUP**: **OPTIONS** (zoom, voices, cards, EXTRAS summary, colours) and
  **EXTRAS** (the on/off switch of every feature the hardware lacks).
- **PROGRAM**: **< / >** load the previous or next preset. Click the preset
  name to open the library; the mouse wheel over it also steps through presets.
  **SAVE** opens the overwrite and save-as controls.
- **ZOOM**: 1X, 1.5X, 2X or 3X.
- **OUT**: master output level.

**Displays**: the left display shows the control you are touching and its
value. The right display shows the edited part's preset and its tags; a `*`
means it has changed since it was loaded or saved.

**Knob values**: readouts are on by default in the Panel theme. Change **OPTIONS > knob values** in either theme; Pixel readouts are shortened to fit.

In **LIBRARY**, scroll over the preset table or drag its scrollbar to browse.
Click a row to select and load it; **LOAD** is also available as a dedicated key.

Drag a knob up and down to change it.

### Synth page: the sound of the edited part

- **OSC 1 & OSC 2**: waveform (classic shapes, wavetables, formant,
  noise...), parameter, range and tune.
- **MIXER**: oscillator balance, cross-modulation (sum, sync, ring mod, xor,
  fold, bits), sub-oscillator, noise, fuzz and bit crush.
- **FILTER**: a model of the Ambika SVF card: low-pass, band-pass or
  high-pass, with cutoff, resonance, the envelope 2 amount and the LFO 2
  amount. When you touch a filter control, the scope shows the
  response curve.
- **ENVELOPE 1-3 + LFO 1-3**: three ADSR envelopes and three LFOs; the LFOs
  can sync to the host tempo. Envelope 2 shapes the filter (ENV 2 amount)
  and, through the modulation matrix, the volume. Envelopes 1 and 3 are free
  for the matrix.
- **VOICE LFO**: LFO 4, which runs separately on each voice.
- **PART**: voicing (poly, mono, 2x unison, cyclic), legato, volume, pan,
  glide, octave, tune and unison spread.
- **SCOPE**: a live view of what you are editing, such as the oscillator
  waveform or the filter response.

### Mod page

- **MODULATION MATRIX**: 14 slots, each with a source, a destination and an
  amount, shown as slots 1-8 and 9-14. Click a row to select its slot, then
  set it with the **SOURCE**, **DEST** and **AMOUNT** knobs, or drag the row
  left and right to set its amount. Any source can drive almost anything,
  including **pan** for auto-pan or a random stereo spread. Slot 14 is
  scaled by the mod wheel, as on the hardware.
- **MODIFIER 1-4**: combine two sources (**IN 1**, **IN 2**) with an
  operator (**OP**) into new sources. The operators are add, multiply,
  attenuate, max, min, xor, quantize and lag.

### Multi page: playing several parts at once

- **VOICE 1-6**: each voice chooses which part it plays, or off. **EDIT**
  jumps to that part's sound.
- **VOICE ALLOCATION**: **MODE** decides how notes reach the voices:
  - **Poly**: each note takes the free voice that has rested longest.
  - **Cyclic**: notes step through voices 1 → 6 in order. Give the voices
    different parts and every note plays the next patch.
  - **Per part** (default): works like the original hardware. Each part plays every
    note on its own voices, using its own voicing setting, and parts layer.

  **UNISON** (Poly and Cyclic) plays 1-6 voices per note, detuned by each
  part's spread.
- **KEY RANGES**: a **LOW** and **HIGH** key for each part. Use them to put
  a bass on the left hand and a lead on the right, or set overlapping ranges
  for layers.

Each part listens on its own MIDI channel, or on all channels. The sustain
pedal works in all modes.

**Example layouts**
- *Big poly*: all six voices on part 1, mode Poly.
- *Round robin*: voices 1-3 on part 1 and voices 4-6 on part 2, mode
  Cyclic. Notes alternate between the two sounds.
- *Split*: voices 1-2 on part 1 with keys up to B2, voices 3-6 on part 2
  from C3 up.
- *Thick lead*: mode Poly with unison 3, which gives two notes of three
  voices each.

### Preset page

A preset stores the sound of one part. The voice setup on the Multi page is
saved with your DAW project instead.

- **SEARCH**: just type. **TAGS** narrow the list to presets that have all
  the tags you pick.
- **LIBRARY**: click a preset to see its details; double-click it (or press
  Enter) to load it into the edited part.
- **LOAD**, **RENAME**, **DELETE**, **FOLDER** (opens the presets folder)
  and **RESCAN**.
- **IMPORT AMBIKA FILES**: opens original Ambika SD-card files (`.PAT`,
  `.PRO`, `.MUL`, `.SEQ`) and SysEx dumps (`.syx`). **TO PART** loads a file straight
  into the edited part (a `.MUL` multi sets up all six parts); **TO LIBRARY**
  adds whole folders to your library under `presets/Imported`.
- **SAVE...** (top row) saves a new preset with a name, tags, author and
  comment.

Your presets are saved in **Documents/Shambika/Presets** as `.eurekapreset`
files (multis in its **Multis** folder). **OPTIONS > PRESET FOLDER** picks
another folder, or goes back to the default. Presets from before Shambika
(**Documents/eureka**) are copied over the first time, and the old folder is
left as it is. You can copy them to share them, and sub-folders are included.

The 128 Ambika factory programs are built in. They are tagged **Factory**
and are read only: load one and use **SAVE...** to keep your own version.

## Original firmware and EXTRAS

The sound engine is the original Ambika voicecard and motherboard firmware:
oscillators, mixer, envelopes, LFOs, modulation matrix and modifiers, the
arpeggiator and step sequencers, the per-part voicing modes, keyboard splits
and MIDI channels, and the default voice layout. The SVF filter and VCA are
modelled on the analog voice card; the VCA stays linear, as on the hardware.

Anything the hardware does not have is an EXTRA, and every EXTRA has its own
on/off switch on the **EXTRAS** page (the **EXTRAS** key beside **OPTIONS** in
the SETUP box, or **OPTIONS > extras**, which shows **HARDWARE**, **ALL ON** or
how many are on). The first row, **EXTRAS**, is a master switch: off, every
EXTRA is off and the plug-in behaves as the hardware; the other switches keep
their positions for when it is turned back on. **HARDWARE** turns everything
off, **ALL ON** turns everything on.

The switches are host parameters, saved with the project and in multi files.
A click on the page changes this instance only. **SAVE AS DEFAULT** makes the
current switches the default for new instances, for **INIT ALL** and for
projects saved before the EXTRAS existed. Turning an EXTRA off never changes a
stored value: a pan, a YAM shape or an output gain set before is kept, shown
greyed with **(off)**, and comes back when the EXTRA is turned on again.
Turning voice modes, unison or voice routing on or off releases the notes
that are playing.

| EXTRA | What it adds | When it is off |
|---|---|---|
| **Pan** | A pan control for each part | Every voice plays at the centre |
| **Pan mod** | Pan as a modulation matrix destination | Slots aimed at pan do nothing |
| **Voice modes** | **Poly** and **Cyclic** on the Multi page share the six voices between parts | Every part uses its own voicing (**Per part**), as on the hardware |
| **Unison** | 1-6 voices per note in Poly and Cyclic | One voice per note |
| **YAM shapes** | The extra oscillator shapes of the YAM firmware | Those shapes play as shape none |
| **Voice routing** | **OPTIONS > voices > ALL ON 1**: all six voices on part 1 | **INIT ALL** gives the hardware layout: voices 1, 3 and 5 on part 1 (MIDI channel 1), 2, 4 and 6 on part 2 (channel 2) |
| **Own outputs** | Each voice can play on its own stereo output | Every voice plays in the main mix |
| **Output gain** | The **OUT** master output level | 0 dB |
| **4P modes** | The 4-Pole Mission modes (pole mix, flavour) on 4P cards | The 4P card is a plain 4-pole low-pass |
| **Tuned whistle** | The 4P and SMR4 self-oscillation follows the keyboard in tune (off by default) | It whistles at the pitch the circuit gives |

### How the filters are modelled

The filter and VCA models are not generic filters. They follow the actual
analog voice cards:

- Each card's schematic was read part by part: resistor and capacitor
  values, the cutoff and resonance control-voltage stages, the SSM2164 /
  V2164 cells, the mode switches and the output limiter.
- The circuit behaviour comes from Emilie Gillet's published analyses of the
  Shruthi SVF and 4-Pole Mission circuits, which the Ambika cards share, and
  from the voicecard firmware in this repository (how it drives the card).
- From those, each card's cutoff range, resonance curve, self-oscillation
  point, gain and limiting are worked out as numbers, and the model runs
  the circuit's equations at a high internal rate so the self-oscillation
  and resonance follow the circuit.
- The numbers come from the documents and schematics. A few small terms
  have no source and were set by ear (the SMR4's even-order stage
  distortion is one).
- The models have not been compared with a real card yet, and real cards
  differ from each other and with temperature.

The cost of that approach is the high CPU use noted at the top.

The display and LED colours (**OPTIONS > colours > CHOOSE**: a colour wheel
and four random palettes; **SHUFFLE** deals new ones and **RESET** restores
the defaults) are the plug-in's look, not an EXTRA, so the EXTRAS switches do
not change them.

### Projects saved with earlier builds

The oscillator waveform parameters now include the YAM shapes, and the
sequence and pattern lengths go up to 32 steps as on the hardware. Hosts
store automation as a position within a parameter's range, so these
parameters have new host IDs (Osc 1/2 Waveform, Seq 1/2 Length and Pattern
Length, on every part). Projects and presets saved with earlier builds load
with their values unchanged. Automation lanes recorded for these parameters
with earlier builds are no longer played: record them again.

## Hardware behaviour

The arpeggiator and sequencers come from eureka!, and the Ambika firmware
runs them. Shambika changed how they are driven so they behave as the
hardware does:

- The arpeggio steps first after a start, so it begins on the second held
  note, as the firmware does.
- Sequences and the note pattern can be 1 to 32 steps long. Steps 17 to 32
  of each sequence read the other sequence's memory, and steps 17 to 32 of the
  note pattern read the modulation sequences, as on the hardware.
- Without a host transport, the internal clock runs from the first key,
  keeps all parts on one grid and stops after the **LATCH** time (0 to 8
  beats) with no key held. **BPM** sets its tempo; MIDI clock, start, stop
  and song position are followed in the standalone app, and host tempo wins
  in a DAW.
- The internal clock has the firmware's **GROOVE** templates (swing, shuffle,
  push, lag, human, monkey) and **AMOUNT**. Host and MIDI clock stay straight.
- Synced LFOs follow the song position: on a start, a loop or a jump each one
  takes the step it would have reached at that position. (Locking them to the
  clock was already in the firmware and eureka!.)
- **RAGA** (Seq page) sets a tuning for the part: equal temperament, or one
  of 31 alternate tunings from the firmware's own tables (just, Pythagorean,
  quarter-tone and Indian raga scales). Some scales leave notes out, and
  those keys are ignored.
- New instances use the hardware's default layout: voices 1, 3, 5 on part 1
  and voices 2, 4, 6 on part 2, each part on its own MIDI channel.

The DAC stage (an 8-bit sample into a 12-bit DAC) and the PWM-smoothed cutoff
and resonance controls were already modelled by eureka!. Shambika kept them
and put the schematic-based filter and VCA models behind them.

## Not included (yet)

- NRPN receive

---

## Building

### Windows

Requires Visual Studio 2022 or newer (Desktop C++ workload) and CMake 3.22+.

```sh
git clone --recursive https://github.com/Phaos2000/shambika.git
cd shambika
cmake -S plugin -B plugin/build/win -G "Visual Studio 18 2026" -A x64
cmake --build plugin/build/win --config Release --target AmbikaPlugin_VST3 AmbikaPlugin_Standalone -- -m:1
```

(Use `-G "Visual Studio 17 2022"` with VS 2022.) Clone to a short path such
as `C:\src` to stay under the Windows path-length limit. The VST3 ends up in
`plugin/build/win/AmbikaPlugin_artefacts/Release/VST3/`; copy `Shambika.vst3`
to `C:\Program Files\Common Files\VST3\`.

### macOS

You need the Xcode command line tools and CMake 3.22 or newer.

```sh
git clone --recursive https://github.com/Phaos2000/shambika.git
cd shambika
cmake -S plugin -B plugin/build/release -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build/release -j8
```

The built plug-ins end up in
`plugin/build/release/AmbikaPlugin_artefacts/Release/`, under `VST3/`, `AU/`
and `Standalone/`. Developer notes (how the firmware is ported, the filters,
tests and preset format) are in [plugin/README.md](plugin/README.md).

## Credits and licence

Shambika is by **Phaos** (Phaos2000). It is a modified version of **eureka!**
by **Tootable Instruments**
([Milkman8008/eureka-vst](https://github.com/Milkman8008/eureka-vst)), whose
name stays in the preset formats (`.eurekapreset`, `.eurekamulti`). Both are built on the **Ambika** by **Mutable
Instruments**: the firmware and design are by Emilie Gillet. The original
Ambika README is in [AMBIKA-README.md](AMBIKA-README.md), and the hardware and
firmware sources are kept in this repository unchanged. The plug-in is built
with **JUCE**.

Shambika is released under the **GNU General Public License, version 3**
(see [LICENSE](LICENSE)), like the Ambika firmware. The Ambika hardware
designs are cc-by-sa 3.0. Modified 2026 by Phaos: the interfaces, the filter-card models and the EXTRAS.

## Hardware storage and library improvements

Shambika now follows Ambika's four storage scopes: PATCH (sound), SEQUENCE (sequence data), PROGRAM (complete part) and MULTI (complete instrument). Independent PATCH and SEQUENCE saving extends eureka!'s program and multi save workflows. Native `.PAT`, `.SEQ`, `.PRO` and `.MUL` imports retain their original types and data; incomplete multi library imports are rejected. Each type has its own saved identity and modification tracking, including DAW project restoration. SAVE updates the associated native file; SAVE AS creates a separate object. Imported hardware originals and factory presets are protected from overwrite.

Both Panel and Pixel provide independent object-type and origin filters, sortable columns, search, and context actions. Pixel retains its last-touched parameter display rather than adding crowded knob values. Existing native presets and projects remain supported.

These changes improve hardware storage and behavioural fidelity; they do not establish complete physical analog audio parity.

<p align="center">
  <img src="https://raw.githubusercontent.com/Phaos2000/yo/main/phaos.png?v=2" alt="PHAOS">
</p>
