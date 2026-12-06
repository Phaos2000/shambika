# Master list: what to port so eureka! is the full Ambika

Date: 2026-11-28. Evidence is in `D:\000 software projects\eureka-vst\docs\PARITY_AUDIT.md`; the user's decisions are in `D:\000 software projects\eureka-vst\docs\PARITY_DECISIONS.md` (question numbers Q11-Q22 below refer to it). Firmware paths are relative to `D:\000 software projects\eureka-vst`.

Status: phase 2 is **not approved** yet (Q11). Top to bottom is the proposed working order. (2026-12-06: done, phase 2 shipped; see D:\000 software projects\eureka-vst\work\audit-20261205\LOOSE_ENDS.md)

Marker for additions that are not on the hardware: one small symbol in the interface, and one options-menu setting that turns all of them on or off together (off = hardware-only behaviour) (Q22). Items below carrying it are labelled "addition".

## A. Take from Milkman's fork

| # | Item | Source | Firmware reference | Decision / note |
|---|---|---|---|---|
| A1 | Arpeggiator: 6 directions, 1-4 octaves, 22 patterns, 15 clock dividers | `milkman/master` commit `6329a29` | `controller\part.cc` lines 886-996 | change Milkman's restart so the arpeggio starts on the second held note, as the hardware does (Q16) |
| A2 | Step sequencers 1 and 2 as modulation sources, note sequencer with velocity, gate, legato | same | `controller\part.cc` lines 838-884 | limited to 16 steps (see C4) |
| A3 | Import of `.SEQ` files and of sequence and arpeggiator data in `.PRO` and `.MUL` | same | `controller\storage.cc` | |
| A4 | Save and load a multi (six parts plus routing) | commit `5c44547` | `controller\storage.h` `STORAGE_OBJECT_MULTI` | |
| A5 | Individual voice outputs | commit `6329a29` | hardware has one output per voice card | Milkman's are stereo (pan kept, Q22) |
| A6 | Colour wheel and random palettes | commit `5c44547` | none (interface) | take, adapted to the pixel faceplate (Q21); addition |

## B. YAM (alternative firmware)

Confirmed by the user (Q23): keep YAM, marked as not on the hardware (one small symbol, switched off with the other additions).

| # | Item | Source | Note |
|---|---|---|---|
| B1 | Seven YAM oscillators: PolyBLEP square, PolyBLEP saw, folded triangle, quad PWM, FM with feedback, CS-80 style saw, vowel without phase noise | `milkman/master` commit `8020452` (ported from YAM's `voicecard/oscillator.cc`) | added after the 38 stock shapes, so stock patches keep their sound; addition |
| B2 | Velocity to filter cutoff and keyboard tracking amount (-64..+64), CC 104 and 105 | YAM source (barnabywalters/ambika-yam, from the "phase57" mod); not in Milkman's port | addition | (2026-12-06: done, see D:\000 software projects\eureka-vst\plugin\engine\parameters.cc lines 360-361)
| B3 | Importing patches made on a YAM unit | YAM source | YAM's "saw" and "square" slots hold the PolyBLEP versions; Milkman numbers them differently, so import needs a translation table |
| B4 | Check Milkman's YAM port against the YAM source | YAM source | not yet verified |

## C. Original Ambika features that neither fork has

| # | Item | Firmware reference | Decision / note |
|---|---|---|---|
| C1 | Ragas / microtuning: equal plus 31 scales | `controller\resources.h` lines 48-77; `controller\part.cc` lines 634-647 | add after the cleanup (Q19) | (2026-12-06: done, see D:\000 software projects\eureka-vst\plugin\engine\parameters.cc kRagas line 141)
| C2 | Groove templates (swing, shuffle, push, lag, human, monkey) and groove amount | `controller\resources.h` lines 79-84; `controller\multi.h` | add (Q19); needs A1, A2 | (2026-12-06: done, see D:\000 software projects\eureka-vst\plugin\source\PluginParameters.cpp lines 191-196)
| C3 | Arpeggiator latch | `controller\multi.h` | add (Q19); needs A1 | (2026-12-06: done, see D:\000 software projects\eureka-vst\work\audit-20261205\LOOSE_ENDS.md)
| C4 | Sequence lengths 17-32 (sequence 1 runs on into sequence 2) | `controller\part.cc` `(step + (sequence << 4)) & 0x1f` | open; needs A2 |
| C5 | NRPN receive | `controller\parameter.cc` lines 302-348 | add (Q19) |
| C6 | Program change and bank select | `controller\midi_dispatcher.h` | open |
| C7 | MIDI input filter (sysex, program change, NRPN, CC on/off) | `controller\system_settings.h` | open |
| C8 | Hardware default routing: part 1 = voices 1, 3, 5 on channel 1; part 2 = voices 2, 4, 6 on channel 2 | `controller\multi.cc` | make it the default, with an options-menu setting back to all six on part 1 (Q15); the setting is an addition |
| C9 | Copy, paste, swap of parts and patches; undo history | `controller\storage.h` | open |
| C10 | SVF filter card modelled from its schematic | `voicecard\hardware_design\pcb\Voicecard-SVF-v05.sch` | its own phase after the cleanup (Q18) |
| C11 | 4-pole filter card 4P (SSM2164 + LM13700) | `voicecard\hardware_design\pcb\Voicecard-4P-v01.sch` | Ripples left out for now (Q12): same filter core per Gillet, but Milkman's code is Tyler Coy's VCV model; compare with a readable 4P schematic first |
| C12 | 4-pole filter card SMR4 (LM13700) | `voicecard\hardware_design\pcb\Voicecard-SMR-v04.sch` | no model exists anywhere; open |

## D. Resolved or dropped

| # | Item | Decision |
|---|---|---|
| D1 | Volume stage (VCA) response | resolved, no change: the SVF card's correction table cancels the SSM2164 curve, 4P and SMR4 are linear, so our linear response matches (Q17). Possible later refinement: model the curve and table exactly |
| D2 | Control change to parameter map | dropped: every parameter is already exposed to the host (Q19) |
| D3 | Internal tempo 39-240 BPM | leave out: host tempo replaces it |
| D4 | Chain polyphony and MIDI out modes, NRPN send, sysex send | leave out: needs MIDI output to a second unit |
| D5 | Performance page with 8 assignable knobs | leave out: host automation does this |
| D6 | System page, card LEDs, firmware info | leave out: hardware housekeeping |

## E. Our additions: remove or mark

| # | Item | Decision |
|---|---|---|
| E1 | Surge XT filters (models 1-8) and the Variant menu | remove; presets with models 1-8 load as the Ambika SVF (remap rule in the audit) |
| E2 | Pan per part and the pan modulation target | keep; addition (Q22) |
| E3 | Voice modes across all cards (Cyclic, Poly) and Unison 1-6 | keep; addition, labelled in interface and README as not on the hardware (Q14, Q22) |
| E4 | One options-menu setting switching all additions on or off together | new (Q22) |
