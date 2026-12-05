# Plugin audit and refinement, 5 December 2026

Scope: everything outside the filters and outside the CPU work. That covers the part
logic (arpeggiator, sequencer, clock, LFOs), the parameter tables, the MIDI input,
preset and project import, state save and load, threading and sample-rate changes.
Working copy: D:\000 software projects\eureka-vst\work\audit-refine-20261205\repo.
Baseline (untouched) copy: D:\000 software projects\eureka-vst\work\audit-refine-20261205\base.

## Changes made

### 1. NRPN receive (behaviour added; approved earlier as Q19)
The hardware lets a sequencer or controller edit any patch or part setting through
NRPN messages. Shambika ignored them. It now follows the firmware
(controller/part.cc lines 393-430 and the address map in controller/parameter.cc):

- CC99 and CC98 select the address, as on the hardware. Addresses 0-103 are patch
  bytes, except 30, 38 and 46, which the hardware rejects. Addresses 112-127 are part
  settings. Addresses 128-191 are the sequencer steps and the note pattern, where the
  top bit of each pattern byte carries the gate or tie flag, as on the hardware.
- CC6 sets the high bit of the value and CC38 applies it. CC96 and CC97 step the value
  up or down by one, and do nothing at either end of the range, as on the hardware.
- Every part whose MIDI channel matches (or is set to all channels) receives the message.
- The new value reaches the sound at once, on the audio thread, without locks. Within
  about 10 ms the host's own parameter is moved to match, so the change is saved with
  the project, recorded as automation, and shown in the editor.
- These controllers are no longer passed on as ordinary controllers. That matches the
  hardware, where they never act as modulation sources.

Files: D:\000 software projects\eureka-vst\plugin\source\PluginProcessor.cpp and
PluginProcessor.h (handleNrpn, applyNrpnValue, publishNrpnToHost, clearNrpnPending).
Test: plugin_host_test now opens a closed filter by NRPN and checks that a rejected
address changes nothing.

Known simplifications, none of which changes what the hardware does with valid data:
- Values are limited to Shambika's ranges, which are wider in a few places
  (oscillator shapes above the hardware's last shape, sequence length up to 32).
- The hardware's "receive NRPN" switch is not exposed; receive is always on.
- An NRPN that arrives in the same block as a program change applies to the old
  program, because programs load just after the block.
- If the host saves the project within 10 ms of an NRPN, that one value may be missing
  from the save.

### 2. Arpeggiator pattern names built safely across threads
D:\000 software projects\eureka-vst\plugin\engine\parameters.cc, ArpeggiatorPatternName.
The list of pattern names was filled on first use without a lock. A host that asks for
parameter text from two threads at once could corrupt it or crash. It is now built once
by a thread-safe initializer. No sound change.

### 3. Clock-synced LFOs step as on the hardware (phaos approved), with an EXTRAS switch
D:\000 software projects\eureka-vst\plugin\engine\part.cc (Part::Clock), against the
firmware's controller/part.cc lines 605-613.
In the firmware, the loop that sets clock-synced LFO speeds resets the clock-tick
counter after the first synced LFO, so every later synced LFO in the patch divides by
zero. The AVR processor returns the largest value (0xFFFF) for that division, so those
LFOs hold still and jump to the right position once per MIDI clock tick (24 per beat)
instead of sweeping smoothly, and a sample-and-hold LFO picks a new value on almost
every update. Shambika used to guard the division, so all its synced LFOs swept.

By default Shambika now does exactly what the firmware does. A new EXTRAS switch
labelled "SMOOTH LFOS" brings back the smooth sweep. Its on-screen note reads
"Synced LFOs sweep. Off: hardware steps", and its help text reads "Clock-synced LFOs
after the first one in a patch sweep smoothly. Off: as on the hardware, they jump once
per MIDI clock tick (24 per beat)". It is off by default, like every other extra.

Which projects change: projects saved before state version 4 load with the old extras
set, which includes SMOOTH LFOS, so they sound as before. Projects saved by a recent
build that has no SMOOTH LFOS switch yet take the user's saved EXTRAS default (off
unless changed), so in those a patch with two or more clock-synced LFOs now steps.
Only patches with at least two LFOs set to a clock-synced rate are affected.

Files: engine\part.h and part.cc (the stepping, and the switch on each part),
source\Extras.h and Extras.cpp (the switch), source\PluginProcessor.cpp (sets the switch
on every part each block), source\PixelFaceplateView.cpp (short name for the new row),
and one line in engine\engine.h (kExtraSmoothSyncLfos, which must match the switch list).
engine.h is the CPU thread's file, so that one line is applied on top of its edits.

## Areas checked and found sound
- Arpeggiator, sequencer, groove, clock and LFO code in part.cc (apart from A above),
  compared line by line with the firmware.
- Hardware patch and program import (AmbikaImport.cpp) and the MIDI clock follower
  (MidiClock.h).
- State loading (setStateInformation): old projects are migrated field by field, a
  missing parameter takes its old-build default, and loading takes the program lock so
  it never races the audio thread.
- Preset manager state loading (PresetManager.cpp readState): malformed or missing
  entries fall back to defaults; wrong-sized snapshots are dropped.
- Sample-rate changes: prepareToPlay re-initialises the engine and pushes every
  parameter again, so a new rate never keeps stale values.
- Voice card behaviour is covered by D:\000 software projects\eureka-vst\docs\PARITY_AUDIT.md.

## Gates
Both copies were built in Release with the AVX2 batch path on (build folders under
D:\000 software projects\eureka-vst\work\audit-refine-20261205).
- Render check: 128 programs, 5 variants each, rendered with the changed build and
  compared with the untouched build: 0 differences, nothing silent or non-finite. (The
  render does not run a MIDI clock with two synced LFOs, so the LFO change does not
  show here.)
- Non-interface tests on the changed build: 18 of 18 passed with AMBIKA_PAIR_LAW unset,
  and 18 of 18 with AMBIKA_PAIR_LAW=0.
- On the untouched build, one test failed once with AMBIKA_PAIR_LAW=0: preset_test,
  "concurrent saves have coherent identity and parameters". It counts how many saves
  see each of two states while another thread switches between them, and in that run
  no save happened to see the second state. It passed in the other three runs, and
  the code it tests was not changed here, so it is a timing-dependent test that
  existed before this work, not a fault introduced by it.

## Merge
The ten changed files were unchanged in D:\000 software projects\eureka-vst\plugin since
this work started (checked by hash), so they were copied in directly and verified by
hash: engine\engine.h, engine\parameters.cc, engine\part.cc, engine\part.h,
source\Extras.cpp, source\Extras.h, source\PixelFaceplateView.cpp,
source\PluginProcessor.cpp, source\PluginProcessor.h, tests\plugin_host_test.cpp.
Nothing was committed or installed.
