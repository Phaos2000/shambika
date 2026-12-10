# Shambika 0.2.5 alpha

More accurate Ambika filters, the first public Shambika release with the native Ambika 4P card available, and a lighter CPU load. This release also fixes intermittent arpeggiator dropouts at DAW loop boundaries and reworks several everyday editing and preset workflows.

## Filters and CPU

- **At 4× oversampling, all three filter models matched their circuit references within 0.8% in output level at the tested points up to 8 kHz.** The largest differences were **0.43% for SVF, 0.16% for SMR4, and 0.77% for Ambika 4P**.
- Recordings of real Ambika hardware guided the tuning and were used to check the models. In the official Ambika 4P demo, the model’s median spectral slope differed from the recording by just **0.041 dB per octave**.
- **Native Ambika 4P is available.** The previously hidden four-pole low-pass joins SVF low-, band- and high-pass and SMR4 two- and four-pole low-pass. Fit a different card to each voice in **MULTI** or change the edited part’s voices with **CARD**. The experimental Shruthi modes are planned for a separate Shruthi plug-in.
- Refined the 4P ladder solver and limiter and corrected nominal SMR4 feedback. **RESO TUNE** can tune 4P and SMR4 self-oscillation to the cutoff frequency; **LEVEL MATCH** is an optional gain adjustment.
- **Lower CPU load.** Optimised the native filters, oscillators and output resampling, including mixed-card and separate-output paths. Oversampling-change preparation no longer holds the audio callback’s lock.
- Restored details of Ambika’s waveform-sequence lookup, oscillator and voice behavior. Free-running voice LFOs no longer all start in phase.

**Special thanks to MZD for providing hardware test recordings.**

## Panel, Pixel, and Help

- **Panel SAVE AS was redesigned.** The more compact dialog puts PATCH, SEQUENCE, PROGRAM and MULTI on one scope row, gives the tags two rows, shows the associated file under **CURRENT**, and groups **SAVE**, **SAVE AS / REPLACE**, and **CANCEL** together. **SAVE** updates the associated writable file; **SAVE AS** creates a named copy, with confirmation for replacement.
- **Pixel EXTRAS now has a separate SET ALL column.** **HARDWARE**, **ALL ON**, **BYPASS ALL**, and **SAVE AS DEFAULT** are visually separated from individual extras. **BYPASS ALL** keeps each stored switch setting; **SAVE AS DEFAULT** remembers the settings for new instances and INIT ALL.
- **Panel SEQ and PATT were redesigned together.** Shared layout and timing controls, more distinct step numbers and values, explicit gate states and numeric steppers. Both 16-step rows fit in the LCD.
- On Panel, the PROGRAM group puts **LIBRARY / SAVE** together and **PREV / NEXT** to the right. Improved label weight at fractional display scales.
- Improved caret and text selection while naming presets, and kept the cursor visible while adjusting controls.
- New built-in **Help** (F1 or OPTIONS > HELP) adapts the Ambika manual with annotated Panel and Pixel images. Clicking the logo opens **About**; on Panel, Ctrl-click switches to Pixel and Shift-click toggles the scope. Both themes are included.

## Presets, routing, and project recall

- **PRESET CARDS** defaults to **IGNORE**, so presets play through the cards already fitted. Set it to **LOAD** to recall the preset’s assignments. Reopening a DAW project restores its saved cards and SMR4 jumper positions either way.
- **ALL CARDS** in Panel or **CARDS** in Pixel also sets the default card for new instances and **INIT ALL PARTS**. Initialising just one part keeps its fitted cards. Either reset keeps the old PROGRAM or MULTI in the instance’s **VERSIONS** history.
- **MIX ONLY** routes all voices to the main stereo mix without erasing the individual output assignments. Turn it off to recover the previous routing.
- **VERSIONS** follows the last stored object when **TYPE ALL** is selected. First MULTI load and **TO PART** save a previous version; MULTI history now retains **OUT GAIN**.
- Renaming a preset follows it to its new sorted location. Replace and irreversible-delete safeguards work across both themes. Improved validation of preset files and saved host state, and made file names more portable.
- Wrapped key ranges display as two active ranges; dragging chooses the nearer endpoint. Panel’s key-range view shows all six parts.

## MIDI, YAM, and timing

- **Ambika NRPN input** edits the parts listening to the MIDI channel, including Omni parts. VST3 reports changes back to the host and preserves them if you save immediately. Host automation and MIDI edits are applied in event order.
- **MIDI slots** assign independent copies of saved PROGRAM and MULTI files to bank and program addresses without changing the currently loaded sound. Bank Select MSB uses CC0, and PROGRAM Bank A falls back to the factory programs unless a slot overrides them. **PROGRAM RX** can disable incoming program selection for the project.
- Live program changes load asynchronously; send the change ahead of the note that needs it. In supported VST3 offline renders, prepared slots take effect at their MIDI event positions. Fixed a recall race where a pending program change could overwrite a reopened project.
- **YAM compatibility:** added filter velocity and bipolar key tracking with the YAM extra active. Choose **IMPORT AS > YAM** for files from YAM firmware or **STOCK** for official Ambika firmware. Import preserves the original bytes and translates oscillator numbering and modulation. The selector does not change the sound of existing presets.
- **Arpeggiator and pattern playback** keep the notes they owe across DAW loops, position jumps and sample-counter resets. A brief gap in host position reporting no longer forces unnecessary note releases or retriggers. The dropout was reproduced in Renoise; the fix is in the shared host timing code.
- **Synced LFOs** follow the DAW grid more accurately, including phase and envelope retriggers at fractional loop boundaries. External MIDI clock timing was corrected where the host or plug-in format supplies it. **SMOOTH LFOS** lets every synced LFO sweep smoothly instead of using the original card’s stepped behavior for subsequent synced LFOs.

## Before updating

Projects saved before per-voice card selection open with six SVFs. Native 4P and SMR4 settings carry forward; retired Shruthi pole-mix, flavour and 4P MODES settings do not. Saved waveform and sequence-length values carry forward, but DAW automation using their old parameter IDs needs reassignment. The original eureka! has a different plug-in ID; insert Shambika and import the preset to move a sound over.

### Filter test details

The headline numbers are the largest absolute output-level differences in the measured 4× grid through 8 kHz: SVF 0.03719 dB, SMR4 0.01355 dB and Ambika 4P 0.06649 dB. In the separate standard 2× regression through 8 kHz, the maxima were 0.11129 dB, 0.04389 dB and 0.12260 dB respectively. All 268 standard magnitude cases and 304 separate signed-response and firmware DAC checks passed. Across the wider 4P grid, which reached about 13 kHz, the maximum level difference was 0.12451 dB (1.45%) at 4× and 0.42167 dB at 2×. In the official 4P recording comparison, the recording and model measured −19.300 and −19.259 dB/octave respectively, with resonance prominence of 5.35 and 7.77 dB.

[SVF/SMR4 reference test](https://github.com/Phaos2000/shambika/blob/09c641fff6ba2f1110c7fffe41658ea367508643/plugin/tests/filter_bench.cc) · [4P reference test](https://github.com/Phaos2000/shambika/blob/09c641fff6ba2f1110c7fffe41658ea367508643/plugin/tests/ambika_4p_reference_test.cc) · [0.2.5 source and manual](https://github.com/Phaos2000/shambika/blob/09c641fff6ba2f1110c7fffe41658ea367508643/README.md)

Shambika by Phaos builds on eureka! by Milkman8008 / Tootable Instruments and on Ambika by Émilie Gillet for Mutable Instruments. Software: GPLv3. Adapted Help: CC BY-SA 3.0.
