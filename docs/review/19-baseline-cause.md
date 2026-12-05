# 19 - Why the step-2 render baseline changed

Commit 4d745cb (step 2, "clock") changed the renders of 12 of the 128 factory
programs. Its commit message says the cause was the first clock tick at time
zero shifting tempo-synced LFOs. That is wrong. The real cause is below.

## Cause

Before step 2 nothing ever wrote the modulation sources MOD_SRC_SEQ_1,
MOD_SRC_SEQ_2 and MOD_SRC_ARP_STEP (source indices 11, 12, 13). They stayed at 0.

Step 2 added the internal clock. On each tick:

- `Part::ClockSequencer` writes the current step values of Seq 1 and Seq 2
  (when the sequence length is nonzero);
- `Part::ClockArpeggiator` writes ARP_STEP as 255 or 0 from the arpeggiator
  pattern mask, to every voice, even when the part is in step-sequencer mode.

This matches the firmware:

- controller/multi.h `NoteOn` calls `Start()` when the clock is not running, so
  the internal clock starts on the first note;
- `Multi::Clock` calls `Part::Clock` on each tick, which runs ClockSequencer
  (controller/part.cc:838-845) and ClockArpeggiator (controller/part.cc:886-898).

The factory part blocks hold steps of 255 (Seq 1 starts 255 255 128 128 ...),
so in practice Seq 1 jumps from 0 to 255 as soon as a note plays.

## Programs that route these sources

Format: slot:source>destination*amount. Sources 11 = Seq 1, 12 = Seq 2,
13 = Arp step. Destinations 0 = Parameter 1, 1 = Parameter 2, 3 = Osc 2,
6 = Mix balance, 8 = Mix noise, 9 = Mix sub osc, 12 = Filter cutoff,
17 = LFO 4 rate. Slots are 0-based (slot 13 is the 14th, the last).

| Program | Routings | Changed in step 2 |
|---|---|---|
| 081 | m1:13>6*28 | yes |
| 089 | m5:11>9*19 | yes |
| 094 | m3:11>3*36, m13:13>8*63 | yes (slot 3) |
| 097 | m0:13>9*39, m1:11>12*23 | yes |
| 099 | m0:13>9*54, m5:11>6*26 | yes |
| 101 | m5:13>0*-33 | yes |
| 102 | m0:11>0*63 | yes |
| 104 | m0:11>0*63, m3:11>1*9 | yes |
| 112 | m0:11>0*63, m1:12>1*63, m3:13>6*63 | yes |
| 115 | m2:13>6*63, m4:11>1*62 | yes |
| 118 | m5:11>0*-33 | yes |
| 127 | m0:11>17*63, m2:11>12*63, m3:11>8*63 | yes |
| 090 | m13:13>6*39 | no |
| 091 | m13:13>9*63 | no |
| 114 | m13:11>12*59 | no |

Every program that changed routes one of the three sources in a normal slot.

## Why 090, 091 and 114 did not change

They use these sources only in the last slot (index 13). voicecard/voice.cc:271
(plugin/engine/voice_card.cc:274) scales the last slot's amount by the mod
wheel. The render phrase never moves the wheel, so that slot adds nothing.

## Why 127 became about 16 times louder

Peak went from 0.011 to 0.177. Seq 1 at 255 with amount 63 now drives LFO 4
rate, filter cutoff (+63) and noise mix (+63); before it was 0. The opened
filter plus the added noise explain the jump. This is the likely reason but
it was not measured separately (no render with each routing removed).

## Is the new baseline right?

On the hardware these sources are also live as soon as a note starts the
clock, with the same 255 steps, so the step-2 renders are closer to the
hardware than the earlier ones. Not checked against a real Ambika.

## Side finding: render order changes the output

avrlib Random (plugin/engine/shim/avrlib/random.h) keeps
`static thread_local uint16_t rng_state_`, shared by every processor in the
process. Any extra render between two compared renders changes the later
ones. The render tool therefore runs all compared renders first and the
variants after them (tests/render_baseline.cpp). Seeding the generator per
render would make renders independent of order but needs a new baseline.

## Follow-ups (not done)

- Seed Random per processor or per render, then take a new baseline.
- `Multi::NoteOff` calls `ResetAllControllers`, which clears the
  sustain-ignore flag. This is a firmware quirk; decide whether to keep it.
