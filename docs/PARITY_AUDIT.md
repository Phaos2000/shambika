# Ambika parity audit (phase 1, read-only)

Date: 2026-11-28. Nothing in the source was changed, merged, deleted or committed for this audit.

The user's decisions on the open questions are recorded in `D:\000 software projects\eureka-vst\docs\PARITY_DECISIONS.md` and folded into the "Proposed action" column below (Qnn = question number there). The work list is `D:\000 software projects\eureka-vst\docs\PORT_LIST.md`. Phase 2 is not approved yet (Q11). Additions that are not on the hardware but are kept get one small symbol in the interface and are switched on or off together by one options-menu setting (Q22). (2026-12-06: done, phase 2 shipped and approved; see D:\000 software projects\eureka-vst\work\audit-20261205\LOOSE_ENDS.md)

Goal: the plug-in should be the Mutable Instruments Ambika and nothing more.

## How to read this document

| Item | Meaning |
|---|---|
| Repository root | `D:\000 software projects\eureka-vst` — every path below is relative to it |
| Ours | branch `master` at commit `2fb971d` (remote `fork`, Phaos2000/eureka-vst) |
| Milkman | `milkman/master` at commit `5c44547` (Milkman8008/eureka-vst); shared ancestor `03da84a` |
| Firmware | the original Ambika sources in `controller\`, `voicecard\`, `common\` |
| Schematics | Eagle files in `controller\hardware_design\pcb\` and `voicecard\hardware_design\pcb\` |

Classification:

| Label | Meaning |
|---|---|
| ORIGINAL | exists in the Ambika firmware or hardware |
| ADAPTATION | needed to make the instrument work as a plug-in (window, host clock, preset files, build) and adds no sound or feature the hardware lacked |
| NOT ORIGINAL | a sound or feature the Ambika never had |
| UNCLEAR | cannot be proven from the firmware or schematics in this repository |

Limit of the schematic evidence: the Eagle files are binary. Only part names and value strings could be extracted, not the wiring. Every statement about a filter circuit below is therefore a parts list, not a verified circuit. Where wiring matters, the item is marked UNCLEAR.

---

## Section 1. Feature and sound-engine inventory

### 1.1 Sound engine, stage by stage

| # | Stage | Ours | Milkman | Class | Evidence | Matches firmware? | Proposed action |
|---|---|---|---|---|---|---|---|
| 1 | Voice rendering: 40-sample blocks, 8-bit, 20 MHz / 510 = about 39.2 kHz | yes | yes | ORIGINAL | `voicecard\voice.cc` `ProcessBlock`; `voicecard\voicecard.cc` | yes, ported per voice in `plugin\engine\voice_card.cc` | keep |
| 2 | Oscillator shapes 0..37 (classic, CZ, FM, 8-bit, PWM, noise, vowel, wavetables, wavequence) | yes | yes | ORIGINAL | `common\patch.h` waveform enum; `controller\parameter.cc` lines 352-868 | yes, same ranges (`plugin\engine\parameters.cc`) | keep |
| 3 | YAM oscillators, shapes 38-44 (yam_square, yam_saw, yam_triangle, yam_qpwm, yam_fmfb, yam_csaw, yam_vowel2) | no | yes (`plugin\engine\yam_oscillator.h`, commit `8020452`) | ALTERNATIVE FIRMWARE (user ran it on their own unit) | none in stock firmware; `common\patch.h` ends at shape 37. YAM is a third-party replacement firmware by bjoeri. Milkman's port has not yet been checked against the YAM source | not verified | keep, marked as not on the hardware (Q23); merge after the stock list (plan step 7b) |
| 4 | Oscillator range, detune, coarse/fine modulation, FM shape ignoring range | yes | yes | ORIGINAL | `voicecard\voice.cc` `RenderOscillators` | yes | keep |
| 5 | Mixer: balance, 6 mix operators (sum, sync, ring, xor, fold, bits), sub oscillator (11 shapes incl. transient generators), noise, fuzz, bit-crush | yes | yes | ORIGINAL | `common\patch.h`; `voicecard\voice.cc` `ProcessBlock` | yes, ranges mix 0..63, crush 0..31 | keep |
| 6 | Envelopes x3, voice LFO, part LFOs x3 (4 shapes + 16 waves, synced rates) | yes | yes | ORIGINAL | `common\patch.h`; `controller\part.cc`; `voicecard\voice.cc` `UpdateDestinations` | yes | keep |
| 7 | Modulation matrix: 14 slots, 31 sources, 19 destinations, 4 modifiers with 11 operators; last slot scaled by mod wheel; env 2 and LFO 2 hard-wired to cutoff | yes | yes | ORIGINAL | `voicecard\voice.cc` `LoadSources`, `ProcessModulationMatrix`, `UpdateDestinations` | yes | keep |
| 8 | Extra modulation destination "pan" (destination number 19) | yes (`plugin\engine\parameters.cc` `kModDstPan`) | yes | NOT ORIGINAL | none; firmware destination list ends at `MOD_DST_LAST` in `common\patch.h` | n/a | keep, marked as addition (Q22) |
| 9 | Filter: Ambika SVF card, 2-pole, modes LP / BP / HP | yes, model 0 (`plugin\engine\analog.cc`) | yes, model 0 | ORIGINAL feature, implementation UNCLEAR | Firmware: mode range LP..HP in `controller\parameter.cc`; 3-bit mode port in `voicecard\voicecard.cc`. Schematic `voicecard\hardware_design\pcb\Voicecard-SVF-v05.sch` parts: SSM2164, 4052 mode switch, TL072/TL084, 33k, 15k, 560p | **No proof.** `plugin\engine\analog.cc` states it is "a musical approximation, not a circuit-level simulation". Cutoff law (12.66 Hz x 2^(cv/24)), resonance law (`k = 1.41 - 1.39 r`) and saturation are chosen by ear, not taken from the schematic | keep; schematic-based model as its own phase after the cleanup (Q18) |
| 10 | Notch mode | hidden (computed in `analog.cc`, not selectable) | hidden | ORIGINAL in the data format only | `common\patch.h` has `FILTER_MODE_NOTCH`; `controller\parameter.cc` limits the selectable range to LP..HP | yes, both hide it as the hardware does | keep hidden |
| 11 | Surge XT filters, models 1..8 (Xpander, Diode Ladder, Legacy Ladder, Vintage Ladder, Comb+, Comb-, Sample and Hold, Cutoff Warp AP) with Variant menu | yes (`plugin\engine\surge_filter.*`) | yes | NOT ORIGINAL | none in firmware or schematics | n/a | remove |
| 12 | Ripples filter, model 9 (4-pole LP, 2-pole LP, 2-pole BP), default for new patches | no | yes (`plugin\engine\ripples_filter.*`, `plugin\engine\ripples\ripples_core.h`, commits `6329a29`, `6d46c69`) | UNCLEAR | Ripples is a Mutable Instruments Eurorack module, not an Ambika part. The Ambika 4P card (`voicecard\hardware_design\pcb\Voicecard-4P-v01.sch`) lists the same chip family and values (SSM2164, LM13700, TL072/TL074, 33k, 220p, 560p) and the Ripples model uses 33k cells, 560p, LM13700 resonance. Same family, wiring equality not proven | default differs: hardware has no Ripples; a new patch must use the fitted card | leave out for now (Q12). Gillet stated Ripples uses the same filter core as the 4P card minus the pole mixing; Milkman's code is Tyler Coy's VCV Rack model, not hardware-verified. Revisit after comparing with a readable 4P schematic |
| 13 | Filter 2 parameters (second cutoff, resonance, mode) | no | no | ORIGINAL in data format, unused by SVF card | `common\patch.h` `filter[1]`; no UI page in `controller\ui.cc` lines 44-146 | n/a | keep absent |
| 14 | Cutoff key tracking, cutoff = cutoff*128 + pitch - 8192 | yes | yes | ORIGINAL | `voicecard\voice.cc` `LoadSources` | yes | keep |
| 15 | VCA | linear gain `vca_cv / 255` (`plugin\engine\analog.cc`) | same | ORIGINAL feature, response UNCLEAR | `voicecard\voicecard.cc` lines 62-70: with the `log_vca` jumper low the firmware sends the value through `lut_res_vca_linearization`, otherwise linear. Schematics contain "LOG"/"LOG_VCA" and "linear" strings on all three cards | **Resolved: matches** (Q17). On the SVF card the pin is tied to ground, so the correction table is applied and cancels the SSM2164's exponential curve, giving a linear overall response; 4P and SMR4 use linear VCAs with no table | keep; possible later refinement: model curve plus table exactly |
| 16 | Skip rendering when the VCA value is below 2 | yes | yes | ORIGINAL | `voicecard\voice.cc` `ProcessBlock` | yes | keep |
| 17 | 2x oversampled analog stage, DC blocker at 8 Hz, control smoothing 1.5 ms / 1 ms | yes | yes | ADAPTATION | none (stands in for the analog board and its coupling capacitors) | values are estimates | keep |
| 18 | Resampling from 39.2 kHz to the host rate | yes (`plugin\engine\resampler.*`) | yes | ADAPTATION | none | n/a | keep |
| 19 | Stereo pan per part with constant-power law | yes (`plugin\engine\engine.cc`, part padding byte) | yes | NOT ORIGINAL | none; hardware voices are mono; no pan parameter in `controller\parameter.cc` | n/a | keep, marked as addition (Q22) |

### 1.2 Parts, voices and MIDI

| # | Feature | Ours | Milkman | Class | Evidence | Matches firmware? | Proposed action |
|---|---|---|---|---|---|---|---|
| 1 | Six parts, six voice cards, voice-to-part assignment | yes | yes | ORIGINAL | `controller\multi.h`, `controller\multi.cc` | assignment yes | keep |
| 2 | Default assignment | all six cards on part 1 | same | deviation | `controller\multi.cc` init: part 1 = voices 1, 3, 5 on channel 1; part 2 = voices 2, 4, 6 on channel 2 | **no** | fix: hardware default, with an options-menu setting back to all six on part 1 (Q15) |
| 3 | MIDI channel per part | every part receives every channel by default | same | deviation | `controller\multi.h` part mapping has a MIDI channel per part | **no** (default only) | fix together with row 2 (Q15) |
| 4 | Key range per part (splits) | yes | yes | ORIGINAL | `controller\multi.h` | yes | keep |
| 5 | Part settings: volume 0..127, octave -2..2, tune, spread 0..40, legato, portamento 0..63 | yes | yes | ORIGINAL | `controller\parameter.cc`; `controller\part.cc` init part lines 83-133 | yes | keep |
| 6 | Polyphony modes mono / poly / 2x unison / cyclic | yes | yes | ORIGINAL | `controller\part.h` | yes | keep |
| 7 | Polyphony mode "chain" (pass overflow notes to a second Ambika) | no | no | ORIGINAL | `controller\part.h`; `controller\system_settings.h` MIDI out mode "chain" | absent | keep absent (meaningless without MIDI out to a second unit) |
| 8 | Engine-level voice modes Per part / Cyclic / Poly and Unison 1..6 across all cards | yes (`plugin\engine\engine.cc`), default Poly | yes | NOT ORIGINAL except "Per part" | none; hardware allocates only inside a part | n/a | keep, labelled in interface and README as not on the hardware (Q14, Q22) |
| 9 | Mod wheel, breath, foot pedal, hold pedal, pitch bend, channel and poly aftertouch | yes | yes | ORIGINAL | `controller\part.cc` `ControlChange` lines 365-468 | yes | keep |
| 10 | Synced LFO clock from host tempo, 24 ticks per quarter note | yes | yes | ADAPTATION | firmware uses MIDI clock or internal BPM (`controller\multi.cc`) | equivalent | keep |

### 1.3 Arpeggiator, sequencer, outputs, storage

| # | Feature | Ours | Milkman | Class | Evidence | Matches firmware? | Proposed action |
|---|---|---|---|---|---|---|---|
| 1 | Arpeggiator: 6 directions, range 1..4 octaves, 22 patterns, 15 clock dividers | no | yes (`plugin\engine\part.cc`, commit `6329a29`) | ORIGINAL | `controller\part.cc` `ClockArpeggiator` lines 886-947, `StepArpeggio` 959-996; `controller\controller.h` line 33; `midi_clock_tick_per_step` line 30 | port is faithful; one deviation: after a restart the arpeggio starts on its first note (hardware starts on the second) | merge from Milkman, changed to start on the second held note as the hardware does (Q16) |
| 2 | Step sequencers 1 and 2 (modulation sources), note sequencer with velocity, gate, legato | no | yes | ORIGINAL | `controller\part.cc` `ClockSequencer` lines 838-884 | yes, defaults equal `controller\part.cc` init part | merge from Milkman |
| 3 | Sequence length limited to 16 | n/a | yes | ADAPTATION | hardware stores 16 steps; lengths 17..32 re-read the same memory through `(step + (sequence << 4)) & 0x1f`, so sequence 1 runs on into sequence 2 | defensible; the hardware "32 steps" is an overlap, not extra storage | keep the 16 limit; list as missing in section 2 |
| 4 | Sequencer clock from host tempo and transport; free-running when the host is stopped | n/a | yes | ADAPTATION | firmware: internal BPM 39..240 or MIDI clock (`controller\multi.h`) | equivalent | merge |
| 5 | Separate outputs: six optional stereo outputs "Voice 1".."Voice 6" | no | yes | ORIGINAL feature; stereo is not | hardware has individual voice outputs: `controller\hardware_design\pcb\Mobo-v09.sch` contains jack and output strings, wiring not readable; hardware outputs are mono | concept yes, channel count no | merge; stereo buses stay since pan is kept (Q22) |
| 6 | Save and load a multi (all six parts plus routing) | no | yes, `.eurekamulti` files (commit `5c44547`) | ORIGINAL concept, ADAPTATION format | `controller\storage.h` `STORAGE_OBJECT_MULTI` | file also stores `multi_voice_mode`, `multi_unison` and `multi_voice*_output`, which are plug-in extensions | merge; drop the extension fields that phase 2 removes |
| 7 | Pan (see 1.1 rows 8 and 19) | yes | yes | NOT ORIGINAL | none | n/a | keep, marked as addition (Q22) |
| 8 | Programs as `.eurekapreset` JSON files, tags, browser | yes | yes | ADAPTATION | stands in for SD-card storage (`controller\storage.h`) | n/a | keep |
| 9 | 128 factory programs built in | yes | yes | ORIGINAL content | `controller\data\` program files | yes | keep |
| 10 | Import of hardware `.PAT`, `.PRO`, `.MUL`, `.syx` files | yes (sequences, arpeggiator, ragas ignored) | yes, plus `.SEQ` and sequence/arpeggiator data | ORIGINAL formats | `controller\storage.cc` | Milkman's is more complete | merge Milkman's import |

### 1.4 Interface and build

| # | Feature | Ours | Milkman | Class | Proposed action |
|---|---|---|---|---|---|
| 1 | Pixel faceplate editor, redraw only what changed, idle CPU reduction, remembered editor size (commits `ffc3da4` .. `2fb971d`) | yes | no | ADAPTATION | keep |
| 2 | Bageo font, light/dark mode, highlight colour, skins | yes | yes | ADAPTATION | keep |
| 3 | Colour wheel, random palettes, fixed window sizes 60%..200% | no | yes | ADAPTATION | take, adapted to the pixel faceplate (Q21); marked as addition |
| 4 | Filter-mode choice inside the Variant menu | no | yes | ADAPTATION | drop; the Variant menu goes away with Surge |
| 5 | Windows build with MSVC (commit `20ad3d1`) | yes | no | ADAPTATION | keep |
| 6 | Windows build with clang-cl and GitHub Actions (commits `3952cd0`, `383d69f`, `d239603`) | no | yes | ADAPTATION | do not merge (conflicts with our MSVC build); note that `plugin\engine\ripples\ripples_core.h` uses a Clang-only vector type and will not compile with MSVC without a rewrite |
| 7 | Name "eureka!" | yes | yes | ADAPTATION | keep |

---

## Section 2. Original Ambika features that neither fork has

| # | Feature | Firmware evidence | Effort to add | Note |
|---|---|---|---|---|
| 1 | Ragas / microtuning, 32 scales (equal + 31) | `controller\resources.h` lines 48-77; `controller\part.cc` `TuneNote` lines 634-647 | small (tables exist) | add (Q19); affects sound; importer currently discards it |
| 2 | Control-change-to-parameter map | `controller\parameter.cc` `midi_cc_map[128]` lines 275-300 | small | dropped: every parameter is already exposed to the host (Q19) |
| 3 | NRPN receive and send | `controller\parameter.cc` `midi_nrpn_map[256]` lines 302-348; `controller\midi_dispatcher.h` lines 265-283 | small | receive: add (Q19); send needs a MIDI output |
| 4 | Sequence lengths 17..32 | `controller\part.cc` (overlap of the two sequences) | small | overlap behaviour, see 1.3 row 3 |
| 5 | Groove templates (swing, shuffle, push, lag, human, monkey) and groove amount | `controller\resources.h` lines 79-84; `controller\multi.h` | small | add (Q19); affects sequencer timing |
| 6 | Arpeggiator latch | `controller\multi.h` | small | add (Q19) |
| 7 | Internal tempo 39..240 BPM | `controller\multi.h` | replaced by host tempo | ADAPTATION, intentionally absent |
| 8 | 4P filter card (4-pole, SSM2164 + LM13700) | `voicecard\hardware_design\pcb\Voicecard-4P-v01.sch` | large | Ripples left out for now (Q12); compare with a readable 4P schematic first |
| 9 | SMR4 filter card (4-pole, LM13700) | `voicecard\hardware_design\pcb\Voicecard-SMR-v04.sch` (LM13700 x2, TL072/TL074/TL084, 10k, 18k) | large | no model anywhere |
| 10 | Chain polyphony and MIDI out modes (thru, sequencer, controller, chain, full) | `controller\part.h`; `controller\system_settings.h` | medium | needs a MIDI output; of doubtful use in a plug-in |
| 11 | MIDI input filter (sysex, program change, NRPN, CC) | `controller\system_settings.h` | small | |
| 12 | Program change and bank select | `controller\midi_dispatcher.h` | small | |
| 13 | Performance page: 8 assignable knobs | `controller\multi.h` (8 knob assignments); `controller\ui.cc` lines 44-146 | medium | host automation covers the same need |
| 14 | Version history, clipboard, copy / paste / swap of parts | `controller\storage.h` | medium | host undo covers part of it |
| 15 | SysEx send of patches, programs, multis | `controller\storage.h` `SysExSend` | small | needs a MIDI output |
| 16 | System page (settings), OS info, card leds | `controller\ui.cc` | none | hardware housekeeping, not applicable |

---

## Section 3. Phase 2 plan (proposed, not started)

Each step is one commit on a new branch, with the tests run before the next step. Nothing is pushed until the user approves.

| Step | Action | Why in this order | Verification |
|---|---|---|---|
| 0 | Create branch `ambika-parity` from `master`. Record reference renders: the 128 factory programs, one fixed MIDI phrase each, filter model 0 | baseline for every later comparison | files exist; `plugin\tests` all pass |
| 1 | Remove the Surge filters: delete `plugin\engine\surge_filter.*`, the `ProcessSurge` path in `plugin\engine\analog.cc`, the Variant control, and the README text. Add the load-time remap rule below | smallest self-contained removal; done first so later merges do not re-introduce it | tests pass; every factory program renders identically to the baseline (they all use model 0); a preset saved with model 3 loads as model 0 |
| 2 | Bring in Milkman's arpeggiator and sequencer: `plugin\engine\part.cc/.h`, the new part parameters in `plugin\engine\parameters.cc`, `Engine::SetTransport`, the related tests. Take by hand, not by merge, because commit `6329a29` also contains Ripples and separate outputs | largest original feature missing from ours | Milkman's engine tests for arpeggiator and sequencer pass; factory programs with the arpeggiator off still match the baseline; preset round trip keeps all step values |
| 3 | Bring in Milkman's import of `.SEQ` and of sequence and arpeggiator data in `.PRO` and `.MUL` | depends on step 2 | import a hardware `.PRO` and compare the step values with the file bytes |
| 4 | Bring in multi save (`.eurekamulti`) | depends on steps 2 and 3 for complete content | save, reload, compare all six parts and routing byte for byte |
| 5 | Bring in separate outputs | independent, low risk | plug-in host test: each voice appears on its own bus and the main bus stays unchanged when the option is off |
| 6 | Apply the recorded decisions: hardware default routing with an options-menu switch back (Q15); hardware arpeggio start (Q16); mark pan, extra voice modes, colour wheel and routing switch with one small symbol and add one options-menu setting that turns all additions off (Q22); take colour wheel and palettes adapted to the pixel faceplate (Q21) | each is a separate small commit so any one can be reverted | per item: tests plus baseline comparison where the sound should not change; with additions off the plug-in behaves as the hardware |
| 7 | Add ragas, NRPN receive, groove, latch from section 2 (Q19; CC map dropped) | additions, not required for the cleanup | per feature: compare tables and note timing with the firmware functions cited in section 2 |
| 7b | YAM, confirmed (Q23), marked as not on the hardware: obtain the YAM source, compare Milkman's `plugin\engine\yam_oscillator.h` with it and confirm YAM's own shape numbers; then take commit `8020452` (shapes added after the stock list, no switch) and port YAM's velocity and key tracking to cutoff (CC 104, 105) | shape numbers must be settled before presets are written with them | stock programs render identically in Ambika mode; YAM shapes render in YAM mode; a hardware YAM patch file imports with the right shapes |
| 8 | Do not take from Milkman: clang-cl build and workflow, Ripples (Q12) | not original or conflicts with our build | `git diff` shows none of these files |

### Preset compatibility rule for filter model numbers

The filter model is stored in patch byte 104 and the variant in byte 105. Numbers are never reused, so old presets from either fork stay loadable.

| Stored model | Meaning today | After phase 2 |
|---|---|---|
| 0 | Ambika SVF | unchanged |
| 1..8 | Surge filters | retired: load as model 0, variant set to 0, filter mode (LP / BP / HP) kept, cutoff and resonance kept |
| 9 | Ripples (Milkman only) | left out for now (Q12): load as model 0, variant 0; number 9 stays reserved in case it returns as the 4-pole card |
| 10 and above | unused | load as model 0 |

Further rules: a new patch always starts with model 0 (Milkman's default of 9 is not taken). Hardware patches have 0 in both bytes and are unaffected. Oscillator shapes 38..44 from Milkman presets (YAM) keep their numbers. If YAM's own firmware numbers its shapes differently, a one-time translation for Milkman presets is added in step 7b. Pan is kept (Q22), so destination 19 stays; with additions switched off it has no effect. The remap happens when a preset is loaded; preset files on disk are not rewritten.

---

## Open questions

All UNCLEAR items and the approval request are in `D:\000 software projects\eureka-vst\.inbox\incoming\parity-audit.md`.
