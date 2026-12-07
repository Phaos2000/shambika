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

For a macOS source build, install the Xcode command-line tools. To match the universal CI target, configure both architectures:

```sh
cmake -S plugin -B plugin/build/release -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'
cmake --build plugin/build/release --parallel 8
ctest --test-dir plugin/build/release --output-on-failure
```

The [native build workflow](../.github/workflows/release-builds.yml) builds VST3 and standalone on Windows x64, VST3, LV2 and standalone on Linux x64, and VST3, AU and standalone on universal macOS. Its job results belong to the commit and attempt shown in the run. The public Windows ZIP contains the VST3 bundle, standalone executable and GPL licence. Look under `AmbikaPlugin_artefacts/Release/` in the build directory; the precise location depends on the generator and configuration. Bundles are not installed automatically. Copy the VST3 or AU to the appropriate plug-in folder. The macOS post-build step re-signs bundles after JUCE generates VST3 metadata. Set `AMBIKA_CODESIGN_IDENTITY` for distribution signing.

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

The three native Ambika cards are SVF (low-, band- and high-pass; legacy hardware mode byte 3 also selects low-pass), 4P (four-pole low-pass only), and SMR4 (four-pole or two-pole hardware jumper). The models use nominal schematic component values, control-voltage behaviour and circuit approximations; some terms, including SMR4 even-order distortion and the 4P limiter, remain empirical. Shruthi pole-mix and flavour modes are not offered.

The VCA law is card-specific rather than strictly linear. Nonlinear filter processing uses additional solver steps. RESO TUNE corrects the model's SMR4 and 4P self-oscillation tuning; LEVEL MATCH adjusts modeled SVF low-pass, SMR4 and 4P levels. These options are not physical calibration.

Silent voices can suspend filter processing after the VCA closes and the filter settles. Controlled software tests cover nominal schematic response and ladder solver convergence. Quantitative hardware accuracy requires physical measurements with known settings and gain.

## Voice allocation, clock and tuning

There are six parts and six voicecards. Default assignments alternate between parts 1 and 2, which receive MIDI channels 1 and 2 respectively. Each part has its own MIDI channel and key range.

Per part is the default mode. Each receiving part uses its own voicing. Shared Cyclic mode advances through eligible cards; Poly chooses the longest-idle free card, then steals the oldest active card if necessary. Unison is limited by the eligible cards. Sustain is handled in all modes.

Playing host transport and song position take precedence. Otherwise incoming MIDI clock messages advance the parts on real pulses, in event order, without synthesized ticks during a dropout. MIDI Start and Continue restart as on the hardware; explicit Song Position Pointer is a plug-in compatibility extension. After Stop and half a second without clock activity, the internal clock is available again for a new note. With no external clock, host tempo (if valid) or the BPM knob and clock-release (Clock Latch) settings drive the internal clock. External MIDI realtime input is usable only when the host or standalone MIDI path actually delivers these messages. Clock Latch controls the idle time before the free-running clock stops; it does not hold arpeggiator notes after key release. Internal groove follows the firmware tables. The arpeggiator advances before emitting a note. Sequence lengths extend to 32 steps using the firmware's adjacent-memory behaviour for steps beyond 16. Synced LFOs follow song position. Equal temperament and 31 alternate tunings use the firmware's tuning tables.

See `engine/engine.*`, `engine/part.*` and `source/PluginProcessor.cpp`.

## MIDI program changes

The firmware's global CC0 bank, PROGRAM A–Z / MULTI A–Z and channel routing semantics are preserved. `PresetManager::midiBankFile` resolves numbered slots under the preset directory, with ROM fallback in PROGRAM A. `PresetManager::loadMidiProgram` checks object type and loads through the normal preset paths on the message thread.

During live playback, MIDI program requests enter a bounded 64-request SPSC queue. The host program API uses an atomic mailbox. The message-thread timer drains requests and loads the selected slot outside the audio callback. The load can finish after the next note, and rapid bursts can overflow the queue. Project recall invalidates queued requests.

For prepared VST3 offline processing, the wrapper calls `prepareOfflineMidiBank()` ahead of rendering. `PresetManager::prepareMidiBank()` resolves slots into a snapshot. In the offline callback, a valid timed PROGRAM or MULTI change applies the prepared data at the event offset. PROGRAM follows the receiving part mask and MULTI applies the instrument setup. The prepared render state participates in project-state capture. Finish assigning bank slots before starting the export.

Right-click a saved PROGRAM or MULTI in either library theme and choose MIDI SLOT. Select bank A-Z, then the numbered slot. Occupied slots and PROGRAM A ROM overrides require confirmation. The copy does not load or alter the original preset; slot copies remain independent. Numbered files remain compatible with manual assignment.

The generated VST3 wrapper is a narrowly scoped CMake transformation of the pinned JUCE source, with unique anchors checked at configure time. It converts root program parameter events to channel-1 MIDI program messages after mapped controller events. The original JUCE submodule is unchanged. Host root selection exposes slots 0–127 plus a non-loading Current setup entry; raw legacy program events retain their channels. See `ambika_vst3_program_test` and the MIDI cases in `ambika_preset_test`.

## MIDI parameter editing

NRPN reception is independent of PROGRAM RX. `AmbikaAudioProcessor::handleNrpn()` decodes Ambika byte addresses and values per receiving part, including Omni. CC99/98 select an address, CC6 supplies the high bit, CC38 applies the value, and CC96/97 increment or decrement it. Live edits update the engine at the MIDI event and are published to host parameters separately. During prepared offline rendering, NRPN updates the render image. The hardware's general CC-to-parameter map and live SysEx import are outside this receive path. Supported `.syx` files can be imported through the library.

## YAM filter and hardware imports

Source: bjoeri/ambika commit `d110867de7da32a4ddfa905f0cc80106765bc346`, common/patch.h, voicecard/voice.cc and controller/parameter.cc. YAM velocity and keyboard tracking are applied after the stock ENV 2/LFO 2 terms with the firmware's separate 14-bit clips and signed multiplication. The YAM EXTRAS gate bypasses both terms without clearing their stored values. Host fields are appended to the engine table; the two internal patch bytes 106–107 are separate from retired native filter model bytes 104–105. Stock imports neutralize the fields; explicit YAM imports translate bytes 104–105 and oscillator shapes 1/2/3, 38–42. Original source data and firmware selection are retained in library import JSON. Old native PATCH files and project snapshots missing the new fields migrate with neutral defaults.

OPTIONS exposes project-scoped PROGRAM RX and IMPORT AS in both themes. PROGRAM RX rejects program requests, invalidates pending requests on switch changes and leaves expressive MIDI intact. YAM filter controls appear in MOD only while YAM is effective.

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

Voice modes and unison changes release notes to avoid stuck allocations. The routing extra determines the INIT ALL layout; toggling it does not itself release notes. Own outputs require the corresponding host buses to be enabled. All individual EXTRAS default off in the factory configuration; saved personal defaults and project values are preserved. The legacy 4P MODES extra and Shruthi pole-mix/flavour parameters have been removed from the host layout and interface. Migration discards the obsolete values without changing the native voice-card assignments.

The all-voice card selection in OPTIONS applies immediately and saves the personal default for new instances and INIT ALL PARTS. PRESET CARDS defaults to IGNORE. LOAD uses assignments carried by a preset. DAW state restoration uses the saved assignments under either preference. A state predating the voice-card fields restores six SVFs. Single-part INIT keeps the fitted cards. Panel exposes both reset scopes in OPTIONS > INIT and an edited-part shortcut in the library. Pixel exposes both scopes under INIT beside SAVE.

The plug-in code is Shb1, distinct from eureka!'s Akv1. DAWs do not automatically substitute Shambika for eureka!. Project migration handles renamed waveform and sequence-length parameter IDs, old routing defaults, EXTRAS and oversampling. Earlier automation using the old IDs needs reassignment. This migration operates on state delivered to Shambika, not on another plug-in's identity.

## Interface and resources

The Panel and Pixel editors share parameter and preset operations but have separate rendering and layout code in `source/HardwarePanelView.*` and `source/PixelFaceplateView.*`. `source/PageModel.*` provides shared page data. Panel sprites are compiled from `resources/hardware/`; the Pixel canvas uses indexed colours and bitmap lettering. Display colours and theme size are user preferences.

The snapshot executable is `ambika_editor_snapshot`; it can generate reference images for both themes. The approved README gallery shows Synth and Library for each theme.

The legacy Bageo font remains in the source tree, but the current CMake binary-resource targets do not list it. Its redistribution licence has not been verified. Do not assume that legacy assets are licensed for distribution.

## Limitations and licence

For a release, record whole-plug-in CPU measurements for the shipping binary and distinguish software comparisons from measurements against physical voicecards. Use the native and host results for the exact packaged revision when reporting platform status.

Software is licensed under GPLv3; see [LICENSE](../LICENSE). The original Ambika hardware designs and documentation are CC BY-SA 3.0. The embedded Help adapts [Émilie Gillet's Ambika manual](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/manual/) and carries the same [CC BY-SA 3.0 licence](https://creativecommons.org/licenses/by-sa/3.0/). JUCE is used under its open-source licensing terms; retain the applicable notices in distributions.
