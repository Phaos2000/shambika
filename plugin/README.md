# Ambika firmware as a plug-in

A VST3 / AU / standalone instrument that runs the Mutable Instruments Ambika
voicecard firmware natively, with a model of the analog filter and VCA.

The plug-in is called **eureka!** (`AMBIKA_PLUGIN_NAME` in `CMakeLists.txt`). Emilie
Gillet has asked that derivatives not use the original product names, so the
Ambika name is kept only in credits.

## Building (macOS)

Requires CMake 3.22+ and the Xcode command line tools.

```sh
git submodule update --init   # avrlib, tools, JUCE
cmake -S plugin -B plugin/build/release -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build/release -j8
(cd plugin/build/release && ctest --output-on-failure)
```

Each bundle is re-signed (ad-hoc) as the last build step: JUCE adds the
VST3's `moduleinfo.json` after signing, and hosts that check signatures, such
as Ableton Live, reject a bundle whose seal is broken. Set
`AMBIKA_CODESIGN_IDENTITY` to a Developer ID to sign for distribution.

The built plug-ins are in `plugin/build/release/AmbikaPlugin_artefacts/Release/`
(`VST3/`, `AU/`, `Standalone/`). They are not installed automatically; copy the
`.vst3` to `~/Library/Audio/Plug-Ins/VST3/` or the `.component` to
`~/Library/Audio/Plug-Ins/Components/` to use them in a DAW.

To build and test only the engine (no JUCE):
`cmake -S plugin -B plugin/build/engine -DAMBIKA_BUILD_PLUGIN=OFF`.

## How it works

The upstream firmware is compiled as-is wherever possible; nothing outside
`plugin/` is modified.

| Piece | Source |
| --- | --- |
| Oscillators, wavetables, envelopes, LFO class | `voicecard/oscillator.cc`, `voicecard/resources.cc`, `voicecard/envelope.h`, `common/lfo.h` (unchanged) |
| Voice allocator, note stack | `controller/voice_allocator.cc`, `controller/note_stack.h` (unchanged) |
| Voice engine | `engine/voice_card.*`: `voicecard/voice.cc` with its static singletons turned into members (six voices per instance, several instances per process) |
| Part (notes, voicing modes, LFO 1-3, sync) | `engine/part.*`: the voice-driving subset of `controller/part.cc` |
| Parameter names and ranges | `engine/parameters.*`, from `controller/parameter.cc` |
| DAC, filter, VCA | `engine/analog.*` (new; the hardware is analog here) |
| Sample rate conversion | `engine/resampler.*` (new) |

Desktop compatibility comes from a few build-time shims rather than edits:

- `engine/shim/avr/pgmspace.h`: `PROGMEM` and `pgm_read_*` as plain reads.
- `engine/shim/avrlib/random.h`: the LFSR with `thread_local` state.
- `avrlib/op.h` is copied into the build tree with `USE_OPTIMIZED_OP` (AVR
  assembly) turned off, and with a fix for the portable `U24Sub`, which was
  never compiled upstream and referenced an undefined variable.
- The controller's LFO wavetables and clock tables are extracted from
  `controller/resources.cc` and `controller/part.cc` at configure time.

Signal path per voice, as on the hardware: the voicecard renders 40 8-bit
samples per control period at 20 MHz / 510 (about 39.2 kHz). Each sample is
held for `crush` samples like the DAC, then goes through a 2-pole
state-variable filter model and a VCA at 2x oversampling. The six voices are
mixed and resampled to the host rate with a windowed-sinc filter. Cutoff
tracks at 2 CV steps per semitone, matching the firmware's note tracking.

## Parts and voice cards

There are six parts, each with its own patch (and preset), and six voice
cards. On the **Multi** page each card chooses the part it plays; cards on
the same part share its patch, a card set to off is silent. Every part
listens on its own MIDI channel (or all channels). Choose the part to edit
with the coloured **Edit part** buttons at the top, or a card's **Edit part**
button.

By default the cards are laid out as on the hardware: cards 1, 3 and 5 on
part 1 (MIDI channel 1), cards 2, 4 and 6 on part 2 (channel 2).
**OPTIONS > voices > ALL ON 1** (an EXTRA) puts all six on part 1 instead.
Part 1 keeps its original parameter IDs, so projects saved with earlier
builds load unchanged; parts 2-6 use IDs prefixed `p2_` ... `p6_`.

**Keyboard splits** (Multi page) give each part a lowest and highest key; a
part only plays notes inside its range, in every voice mode (a low key above
the high key plays outside the range). In Cyclic and Poly, a note only goes
to cards whose part covers it.

**Voice mode** decides which cards play a note:

- **Per part** (as on the hardware): every part plays every note on its own
  cards, using its Voicing on the Synth page (poly, mono, 2x unison, cyclic).
  Parts that own cards layer.
- **Cyclic**: notes step through cards 1, 2 ... 6 in order, whatever part each
  card plays, so successive notes can cycle through different patches.
- **Poly** (the default): each note takes the free card that has rested longest, stealing
  the oldest note when all six are busy.

**Unison** (Cyclic and Poly) plays 1-6 cards per note: with 2, notes take
cards 1+2, then 3+4, then 5+6; with 3, cards 1-3 then 4-6. Unison voices are
detuned by each part's Spread. The sustain pedal holds notes in all modes.

## Filter

The filter is a model of the 2-pole SVF voicecard (LP / BP / HP), driven by
the firmware's cutoff, resonance, envelope 2 and LFO 2 amounts, key tracking
and modulation matrix.

Earlier builds offered Surge XT filters, stored as a filter model and variant
in patch bytes 104 and 105 (padding the voicecard firmware never reads).
These are retired: a preset or project that used one loads with the SVF and
keeps its filter mode, cutoff and resonance. Files on disk are not rewritten.

## Pan

Each part has a **Pan** control (Voice panel on the Synth page). The
modulation matrix has an extra destination, **pan**, so any source can move a
voice in the stereo field: LFOs for auto-pan, velocity, note number for
keyboard spread, random for a per-note scatter. Panning is per voice; the
output is stereo.

## Font and logo

The UI uses the **Bageo** typeface (160 Studio) and the eureka! logo, both
compiled in from `plugin/resources/` (`fonts/Bageo.ttf`,
`images/eureka-logo.jpg`; the logo is inverted in light mode). Before
distributing builds, check that the Bageo licence allows embedding it in
software, and that the logo artwork may be used commercially.

## Light and dark mode

The sun/moon button at the right of the header switches between dark and
light mode. The choice is a user preference (not saved in projects), stored
in `~/Library/Application Support/eureka/eureka.settings`.

The colour button next to it changes the highlight colour (curves, knob
arcs, part buttons) with a hex code such as `#E0457B` or `f80`: for the
edited part, or for all parts with **All parts**. **Reset** goes back to the
theme's colours. Highlights are saved in the same settings file and win over
a skin's `partColours`.

## Skins

The look can be changed with image files, no code needed. Generate the
template pack (already in `plugin/skin-template/`, see its README.txt):

```sh
plugin/build/release/ambika_editor_snapshot_artefacts/Release/ambika_editor_snapshot \
    --skin-template "$PWD/plugin/skin-template"
```

Put edited files in `Documents/Shambika/Skin/` and reopen the plug-in window to
see them (set `EUREKA_SKIN_DIR` to use another folder). When the skin is
done, copy the files into `plugin/skin/` and rebuild: they are then compiled
into the plug-in, so everyone gets the same look. Supported files:
`background.png` (or per page `background-synth/mod/multi/presets.png`),
`logo.png`, `knob.png` (filmstrip) and `skin.json` (panel/header/display
opacity, knob value ring, the six part colours).

## Presets

A preset is the sound of one part: the whole patch plus the part's voicing,
volume, octave, tune, spread, legato and glide. The multi setup (channels,
key ranges, voice assignment) is not part of a preset; the host project
saves it.

The bar under the header shows the edited part's preset; `*` means it has
been changed since it was loaded or saved.

- **< / >** load the previous / next preset into the edited part.
- **Save** writes over the current preset (or asks for a name if there is none).
- **Save as...** names and tags a new preset (suggested tags plus your own),
  with optional author and comment. Saving over an existing name asks first.
- **Init** opens a menu: reset the edited part's sound, or **everything**:
  all six parts plus the voice routing (voice cards back to part 1, voice
  mode Poly, unison 1, full keyboard ranges).
- **Browse** opens the browser: search, filter by tags, double-click to load,
  rename, delete (to the Trash), and open the presets folder.

Presets are JSON files (`.eurekapreset`) in `Documents/Shambika/Presets`
(created the first time you save, browse or open the folder; OPTIONS >
PRESET FOLDER picks another folder or goes back to this one); sub-folders
are included. Multis (`.eurekamulti`) are in its `Multis` folder. If
`Documents/eureka` (the folder before Shambika) exists and
`Documents/Shambika` does not, its contents are copied over on first use;
the old folder is left as it is. They store
values by parameter ID, so a preset missing newer parameters loads them at
their defaults. Each part's preset name is saved with the host project.

## Ambika presets

The 128 factory programs of the Ambika (`controller/data/programs`) are built
in and appear in the browser tagged **Factory** (read only: load one and
**Save as...** to keep a changed copy).

**Import Ambika files...** in the browser reads the Ambika's own formats:
SD-card files (`.PAT` patch, `.PRO` program, `.MUL` multi) and SysEx dumps
(`.syx`). It can either load one file into the edited part (a `.MUL` loads all
six parts with their keyboard splits and voice assignment), or add files and
whole folders to the library as eureka! presets in `presets/Imported`
(multis become one preset per part). The patch maps one to one; from the part
settings, volume, octave, tuning, spread, legato, portamento and voicing are
used (chain mode becomes poly), with the arpeggiator settings and the step
sequences (longer than 16 steps are clamped). Ragas are ignored.

## Original firmware and EXTRAS

The engine runs the original Ambika firmware: voice card synthesis, the
modulation matrix and modifiers, the arpeggiator and step sequencers, per-part
voicing, keyboard splits, part MIDI channels and the default voice layout. The
SVF filter and the VCA are modelled on the analog card (the VCA is linear).

EXTRAS are features the hardware lacks. Each has its own switch, an
`AudioParameterBool` host parameter `extras_<name>` (`source/Extras.cpp`
lists them), plus the master `extras`. `AmbikaAudioProcessor::extraOn(id)` is
master && switch; `extrasMask()` passes the result to the engine
(`Engine::SetAdditions`; the whistle bit reaches the filters through `TunedWhistleEnabled()`). The
switches are saved in the plug-in state and in multi files; a state or multi
without them takes the per-user default from `eureka.settings` (`extras`,
`extras_<name>`, `allVoicesOnPart1`), which only **SAVE AS DEFAULT** on the
EXTRAS page writes. The old single `additions` property loads as the master.
Stored parameter values are never clamped while their EXTRA is off; the panel
shows them greyed with " (off)". Parameter IDs, ranges and the bus layout do
not depend on the switches. The EXTRAS page layout lives in
`source/PageModel.cpp`. With every switch off:

- Pan: every voice at the centre. Pan mod: pan slots in the matrix do nothing.
- Voice modes: every part uses its own voicing, as on the hardware.
- Unison: one card per note.
- YAM shapes: they play as shape none.
- Voice routing: INIT ALL gives the hardware layout (1/3/5 on part 1,
  2/4/6 on part 2); **OPTIONS > voices > ALL ON 1** is refused.
- Own outputs: every voice in the main mix (the buses stay, silent).
- Output gain: 0 dB.
- 4P modes: the 4P card is a plain 4-pole low-pass.
- Tuned whistle (off by default): the 4P and SMR4 whistle at the circuit's
  pitch.

Changing voice modes, unison or voice routing releases held notes.

The colours are not an EXTRA: a colour wheel and random palettes (spread,
neighbours, three groups, two opposites) for the display and LED inks. The
640x400 canvas stays 16 ink indices; only the conversion to pixels is
re-tinted (`pixel::setTint`). The wheel and swatches are the only pixels
outside the palette, drawn as an overlay over the canvas image.

## Not in this version

- Ragas/microtuning, NRPN receive and groove.
- The two 4-pole Ambika filter cards are not modelled (only the SVF card is).

## License

GPL-3.0, like the Ambika firmware. JUCE 8 is used under its AGPLv3 option, which GPLv3 allows
combining with.
