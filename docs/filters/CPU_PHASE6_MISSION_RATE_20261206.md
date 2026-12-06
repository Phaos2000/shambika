# CPU phase 6: 4PM core rate 1.5x for Liquid and Wobbly (2026-12-06)

Follows docs/checkpoints/CPU_PHASE5_CHECKPOINT_20261206.md (option A, chosen by the owner).
Done in a cloud session on Linux (gcc 13), not on the Windows machine.

## Change

`VoiceFilter::MissionRateFactor()` in plugin/engine/ambika_filters.h. The 4PM path ran every
flavour and pole mix at 2x kCoreRate (627.2 kHz). Now:

| flavour | pole mixes | core rate |
|---|---|---|
| Liquid, Wobbly | all except HP2, HP3, PHASER, PHASER+LP1 | 1.5x (470.4 kHz) |
| Liquid, Wobbly | HP2, HP3, PHASER, PHASER+LP1 | 2x (unchanged) |
| MS, Whacky | all | 2x (unchanged) |

Engine rates 1x, 2x and 4x all land on the same two core rates (16/12, 8/6, 4/3 inner steps).
The cut applies only while every 4PM card is in the 1.5x set (`Engine::ApplyMissionRateCut`,
`VoiceFilter::SetMissionRateCut`). If any 4PM card needs 2x, all Mission voices run at 2x, so
they still share one AVX2 batch: splitting them into a 1.5x and a 2x batch measured 43 % slower
(3 Liquid + 3 MS: 89 ms before, 128 ms split). The rule reads the card settings only, never
which voices are sounding, so a given setup always sounds the same.
`SetExtras` reconfigures the rate when flavour or pole mix crosses the line, and the Mission
batch groups voices by core rate as well as oversampling.
`PrewarmMissionRates()` builds the cached solver tables for both rates in `Init`, so the first
switch does not build them in the audio callback (measured 7 ms per table set before).
Build options: `-DAMBIKA_MISSION_RATE_CUT=0` keeps 2x everywhere;
`-DAMBIKA_MISSION_RATE_STUDY` lets env `MISSION_RATE` set the factor (study builds only).

## Parity evidence

Tool: docs/filters/tools/mission_rate_sweep.py (renders through ambika_filter_render, 48 kHz,
last second analysed). 3 flavours x 13 non-phaser mixes x 32 cases, at 1.5x, 2x and 4x:
self-oscillation (resonance 63, no oscillator, note 64) at cutoff 20/40/60/80/100/110/120/127,
and saws at notes 36/60, cutoff 30/60/90/120, resonance 0/40/63.
Pass limits against the 2x default: pitch 2 cents, RMS level 0.3 dB, third-octave bands within
-40 dB of the loudest 1 dB, bands at -40..-60 dB 3 dB, no new band above -60 dB.

- Kept set (Liquid and Wobbly, 11 mixes each, 704 cases): pitch moves at most 1.2 cents,
  level at most 0.23 dB. Below cutoff 120 there are no failures at all; the largest band change
  is 0.27 dB.
- Re-run on the refit exact Liquid model (commit "4PM LP4 Liquid: refit exact model to VOL's
  second session"): pitch at most 1.4 cents, level at most 0.27 dB, below cutoff 120 no
  failures and no band change above 0.11 dB. MS fails as before.
- The remaining flags are at cutoff 120-127 (a 16.5 kHz whistle at 127, saws at note 60 /
  cutoff 120). There the 2x default already differs from the 4x reference by a similar amount
  (for example LP4 self-oscillation at 127: 2x vs 4x 8.1 dB in faint bands, 1.5x vs 4x 9.7 dB;
  pitch 1.0 vs 2.2 cents). The "unwanted tone up to 0 dB" of phase 5 is the measurement: the
  whistle at cutoff 127 carries the same -10 dB products near 1, 2 and 3 kHz at every rate.
- HP2 and HP3 stay at 2x: at cutoff 120 the 1.5x rate lets up to 4 dB more fundamental leak
  through (about -38 dB instead of -42 dB re the loudest band), and level moves up to 0.5 dB
  against the 4x reference.
- MS fails as in phase 5 (pitch up to 2441 cents on regime changes, level 5 dB, new tones):
  stays at 2x. Whacky and the phaser mixes were never in scope.

Bit-identity: 240 renders (all 4 flavours x 15 mixes x 4 cases) match their expected build
exactly (2x cases against the unpatched build, 1.5x cases against the study build).
SVF, SMR4 and the 4P without extras render bit-identical to before.

## Tests

- Engine ctest (8 suites) with pair law on and with AMBIKA_PAIR_LAW=0: all pass (final version).
- ambika_analog_batch_test built with the AVX2 batch enabled (gcc, -mavx2 -mfma
  -ffp-contract=off, MSVC cpuid shimmed): PASS, 858,480,000 sample-exact comparisons.
- Plug-in host suites: see the commit message for the Linux run.

## CPU

`ambika_filter_bench cpu-4pm`, six voices, 4PM Liquid LP4, 2x engine rate, 400 blocks of 128
samples (1.31 s of audio), cloud VM, interleaved runs:

| build | AVX2 batch, min / median of 15 | plain scalar, min / median of 7 |
|---|---|---|
| before | 73.1 / 81.9 ms (5.6 / 6.3 % of a core) | 380.5 / 403.4 ms |
| after | 57.9 / 62.0 ms (4.4 / 4.7 % of a core) | 290.1 / 322.4 ms |
| saving | 21-24 % | 20-24 % |

Mixed setups, AVX2, min of 3 runs: 3 Liquid + 3 MS 89.1 ms before, 87.8 ms after; Liquid,
Wobbly, MS and Whacky mixed 167.1 ms before, 166.9 ms after; 6 MS 73.4 ms both. MS, Whacky and
the HP2/HP3/phaser mixes cost what they did before.
Windows timings on the owner's machine are still to be taken.
