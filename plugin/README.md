# Shambika — developer notes

See the [main README](../README.md) for installation, features and user workflows. Shambika is a fork of eureka!, based on the Mutable Instruments Ambika. The default product name is set by `AMBIKA_PLUGIN_NAME` in `CMakeLists.txt`.

## Building and testing

Use a recursive clone or run `git submodule update --init --recursive`. CMake 3.22+ and a C++20 compiler are required.

Windows (Visual Studio 2026, x64; use Visual Studio 17 2022 for VS 2022):

```powershell
cmake -S plugin -B plugin/build/win -G "Visual Studio 18 2026" -A x64
cmake --build plugin/build/win --config Release --parallel 1
ctest --test-dir plugin/build/win -C Release --output-on-failure
```

The VST3 and standalone artefacts are in `plugin/build/win/AmbikaPlugin_artefacts/Release/`.

macOS (not verified for this fork; requires Xcode command-line tools):

```sh
cmake -S plugin -B plugin/build/release -DCMAKE_BUILD_TYPE=Release
cmake --build plugin/build/release --parallel 8
ctest --test-dir plugin/build/release --output-on-failure
```

CMake defines VST3, AU and standalone targets. Look under `AmbikaPlugin_artefacts/Release/` in the build directory; the precise location depends on the generator and configuration. Bundles are not installed automatically. Copy the VST3 or AU to the appropriate plug-in folder. The macOS post-build step re-signs bundles after JUCE generates VST3 metadata. Set `AMBIKA_CODESIGN_IDENTITY` for distribution signing.

For engine-only work, configure with `-DAMBIKA_BUILD_PLUGIN=OFF`. Registered tests cover the engine, filter fold behaviour, note levels, host integration, preset storage, knob interaction and the UI. See `tests/` and `CMakeLists.txt`. Test results do not establish physical hardware parity.

## Firmware and signal path

The original firmware is compiled where possible; controller and voice behaviour is adapted to the desktop environment.

| Component | Source |
|---|---|
| Oscillators, resources, envelopes, LFO class | `voicecard/` and `common/lfo.h` in the repository root |
| Voice allocator and note stack | Original `controller/` sources |
| Per-voice engine | `engine/voice_card.*` |
| Part and clock behaviour | `engine/part.*`, `engine/engine.*` |
| Parameter mapping | `engine/parameters.*`, `source/PluginParameters.*` |
| DAC, filter and VCA | `engine/analog.*`, `engine/ambika_filters.h` |
| Sample-rate conversion | `engine/resampler.*` |

Build-time shims replace AVR-specific memory access and random state. CMake copies and adjusts `avrlib/op.h` to use portable C++ and fix the portable U24Sub implementation, and extracts controller tables from the original resources.

Each voice renders 40 eight-bit samples per control period at 20 MHz / 510 (about 39.2 kHz). The DAC stage and PWM control smoothing are inherited from eureka!. The output passes through the filter and VCA model, then is resampled to the host rate. Oversampling is selectable (2x or 4x) and stored in project state.

## Filters and VCA

The SVF, SMR4 and SMR4 two-pole option are exposed in the current interface. A 4P model exists internally but is unfinished and hidden. The models use schematic component values, control-voltage behaviour and circuit approximations; some terms, including SMR4 even-order distortion, were adjusted by ear.

The VCA law is card-specific rather than strictly linear. Nonlinear filter processing uses additional solver steps. WHISTLE corrects the model's SMR4 self-oscillation tuning; LEVEL MATCH compensates for differences in self-oscillation output level. These are optional, not physical calibration.

Silent voices can suspend filter processing after the VCA closes and the filter settles. CPU optimisation remains incomplete. The models have not been measured against physical cards.

## Voice allocation, clock and tuning

There are six parts and six voicecards. Default assignments alternate between parts 1 and 2, which receive MIDI channels 1 and 2 respectively. Each part has its own MIDI channel and key range.

Per part is the default mode. Each receiving part uses its own voicing. Shared Cyclic mode advances through eligible cards; Poly chooses the longest-idle free card, then steals the oldest active card if necessary. Unison is limited by the eligible cards. Sustain is handled in all modes.

Host tempo and transport take precedence when available. Incoming MIDI clock provides timing in the standalone application when available; otherwise the internal BPM and latch settings are used. Internal groove follows the firmware tables. The arpeggiator advances before emitting a note. Sequence lengths extend to 32 steps using the firmware's adjacent-memory behaviour for steps beyond 16. Synced LFOs follow song position. Equal temperament and 31 alternate tunings use the firmware's tuning tables.

See `engine/engine.*`, `engine/part.*` and `source/PluginProcessor.cpp`.

## Storage and import

`source/PresetManager.*` manages four JSON storage formats, scoped identities, modification tracking and project-state restoration. `source/AmbikaImport.*` parses original Ambika data.

| Object | Extension | Import |
|---|---|---|
| Patch | .eurekapatch | .PAT |
| Sequence | .eurekaseq | .SEQ |
| Program | .eurekapreset | .PRO |
| Multi | .eurekamulti | .MUL |

Patch saves select patch parameters; sequence saves select the sequence fields. Program and multi storage extend eureka!'s existing formats. Imported hardware objects retain original bytes in a base64 sourceData field with a type-specific extension. Library imports require a complete, unambiguous object; multis are not split into programs. Non-multi imports target the selected part.

Factory programs are compiled from `controller/data/programs`. They are read-only. Imported hardware data cannot be overwritten by normal save operations. Existing native files and legacy metadata remain readable. Default storage is `Documents/Shambika/Presets`; migration copies the old eureka folder only if the new folder does not exist.

The library supports separate type and origin filters, name/author/tag search, sorting and context actions. Shared filtering and metadata editing are in `source/PresetSort.h` and `source/PresetEditPopup.h`.

## EXTRAS and project compatibility

`source/Extras.cpp` defines host boolean parameters for the master switch and individual extras. `AmbikaAudioProcessor::extrasMask()` passes enabled options to the engine. The parameter layout and bus configuration remain independent of the switches; disabled extras preserve stored parameter values.

Voice modes and unison changes release notes to avoid stuck allocations. The routing extra determines the INIT ALL layout; toggling it does not itself release notes. Own outputs require the corresponding host buses to be enabled. WHISTLE defaults off and LEVEL MATCH defaults on. The 4P MODES extra is hidden with the 4P card.

The plug-in code is Shb1, distinct from eureka!'s Akv1. DAWs do not automatically substitute Shambika for eureka!. Project migration handles renamed waveform and sequence-length parameter IDs, old routing defaults, EXTRAS and oversampling. Earlier automation using the old IDs needs reassignment. This migration operates on state delivered to Shambika, not on another plug-in's identity.

## Interface and resources

The Panel and Pixel editors share parameter and preset operations but have separate rendering and layout code in `source/HardwarePanelView.*` and `source/PixelFaceplateView.*`. `source/PageModel.*` provides shared page data. Panel sprites are compiled from `resources/hardware/`; the Pixel canvas uses indexed colours and bitmap lettering. Display colours and theme size are user preferences.

The snapshot executable is `ambika_editor_snapshot`; it can generate reference images for both themes. The approved README gallery shows Synth and Library for each theme.

The legacy Bageo font remains in the source tree, but the current CMake binary-resource targets do not list it. Its redistribution licence has not been verified. Do not assume that legacy assets are licensed for distribution.

## Limitations and licence

NRPN receive, physical filter calibration, 4P completion, further CPU optimisation and macOS verification remain outstanding.

Software is licensed under GPLv3; see [LICENSE](../LICENSE). The original Ambika hardware designs and documentation are CC BY-SA 3.0. JUCE is used under its open-source licensing terms; retain the applicable notices in distributions.
