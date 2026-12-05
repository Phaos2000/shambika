# Adversarial review of phase 2 (master..98ae77e), 8 reviewers, 2026-11-28
Detail per reviewer: files 01..08 in this folder. [n] = reviewer.

## Must fix (bugs)
1. Audio thread hang: YAM square/saw/csaw at very low pitch; division loop on 0 (yam_oscillator.cc:86-96). [05]
2. Stuck notes in Poly/Cyclic: sustain held + All Notes Off or voice-mode change (step 2 passes CC64 to parts) [02,01]; CC123 on one channel orphans other channels [02]; routing change while notes held [02].
3. Turning additions off/on overwrites the song's voice routing (setAdditions -> applyLayout); clicking the already-lit voices option does the same [02,03,04].
4. Additions switch not saved with the project: instances and machines disagree; shared palette wrong after an editor reopen [08,04,03].
5. Loading a patch erases the part's sequences and arp settings (hardware replaces the patch only) [03].
6. Count-in / pre-roll offsets the sequence [01].
7. Osc-shape automation recorded with master is remapped by the larger range [03].
8. YAM fmfb preview shows a sine (yam_oscillator.cc:319) [05].

## Parity deviations
9. New instance is not hardware: voice mode defaults to Poly, so per-part voicing (mono, unison, legato) is ignored [06,02].
10. Synced LFOs not reset on Start (firmware resets lfo_step_) [01].
11. Free-running restart: port restarts one part at every first key; hardware restarts all parts only after about 4 idle beats [01].
12. Output gain knob is an undeclared addition, always on [06].
13. Additions off does not restore hardware ranges: YAM shapes and the pan mod target stay selectable [06,04].
14. Sequence length max 16; hardware 32 [06,03].
15. Stop keeps held keys (firmware: All Notes Off) [06]; sustain is one flag for all channels [02]; aftertouch doubled [02].
16. Saved multi is JSON, no .MUL; .MUL import ignores bpm/groove/knobs; .SEQ ignores the polyphony byte [03].
17. README wrong: Poly/Cyclic "share six voices" (they use the part's own cards); "Not included" list incomplete (clock latch, program change/bank, MIDI filter, CC map, copy/paste/undo, randomize) [06].
18. Q23 YAM velocity/key tracking not implemented [06,01].

## Verification gaps
19. Step 2 baseline renewal reason was false: the 12 changed programs all use Seq/Arp Step as mod sources, not synced LFOs; program 127 got 16x louder; 090/091/114 unexplained. Needs checking against the firmware. [07]
20. Renders never cover: playing transport, arp, sequences, step 7 routing, separate outputs, additions OFF, YAM, other sample rates. Some tests cannot fail; .SEQ test circular; preset_test reads the real settings file; NaN passes; GUI snapshot is not a test. [07]

## ADDITIONS page design (recommended) [08]
Flags per addition saved in the project and the multi; per-user value only the default for new instances; old states take the user's setting. Keep stored values, show "(off)", never clamp. Parameter IDs/ranges fixed; flags are not host parameters; mark project modified. Bus layout never changes. Colours leave the list (per-user OPTIONS). Changing voice-mode/unison/routing flags releases sounding notes; pan glides. Status-line hints replace the gold cross.
