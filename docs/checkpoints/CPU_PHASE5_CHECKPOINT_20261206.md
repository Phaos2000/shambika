# cpu-phase5 checkpoint (paused by the coordinator, 2026-12-06 about 13:40)

Task: option A, run the Mission filter core at 1.5x instead of 2x for Liquid, MS and Wobbly in non-phaser modes.

## State of plugin\

The patch is NOT applied. D:\000 software projects\eureka-vst\plugin is untouched by this thread; nothing is committed.
The patch is D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\cut15.patch. It touches only
plugin/engine/ambika_filters.h and plugin/engine/analog.cc. `git apply --check` passed against plugin\ at about 13:02.

## What was done

1. At 12:34 the first work copies were taken. At 12:36 another thread promoted the "exact 4PM" model in
   ambika_filters.h, so all earlier results were thrown away. Both copies were refreshed from the current tree.
   The snapshot time is in D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\snapshot-time.txt.
   - The 1.5x cut was applied to the cut copy and the patch was regenerated.
   - Both copies were built: D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\exact\build\Release and
     D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\cut\build\Release.
2. Unchanged modes: 150 of 150 renders are bit-identical. This covers Whacky in all 15 pole mixes, the phaser mixes,
   plain SVF, 4P and SMR4, and 4P with extras off, at 2x and 4x oversampling, single voice and polyphonic. The log is
   D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\np\bitid.txt.
3. Fold (aliasing) bench with the new model: 0 failures in both builds. In the cut build the MS BP4 square case rises
   from no folded line to -60.9 dB. The logs are D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\np\fold_exact.txt
   and D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\np\fold_cut.txt.
4. Parity sweep: 39 combinations x 45 cases, covering self-oscillation across cutoff 20-127 and resonance, plus driven
   saws. The results are D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\np\sweep.json, and the table is
   D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\np\report.txt. The renders are cached in np\raw.

## Result so far: the cut FAILS parity with the new exact 4PM model

- **MS fails badly.** In every MS pole mix, between 16 and 27 of the 45 cases fail. Pitch moves by up to 6.6 cents,
  and in some cases by 316 cents, which means a different oscillation regime. Self-oscillation level moves by up to
  1.15 dB. MS must stay at 2x.
- **Liquid and Wobbly mostly pass.** Self-oscillation pitch moves by at most 1.2-1.3 cents and level by at most
  0.21 dB. Three groups of cases still fail:
  - About 1-11 driven-saw cases per mode miss the band thresholds. This is worst in HP3, HP2 and HP3+LP1.
  - LP4 and LP2 self-oscillation at cutoff 127 reports unwanted tones of -69.5 dB rising to 0 dB. This is either a
    real breakdown at the top of the range or a fault in the measurement script. Not yet checked.
  - Wobbly HP3 shows a 173-cent pitch jump.
- **The check against the engine's own spread is suspect.** It compares the exact engine at 2x with the same engine
  at 4x oversampling. Lines in report.txt read "within" yet are marked FAIL. Check the "chaotic-ok" logic in the
  `report` stage of sweep.py before trusting it.

## Running when paused

- D:\000 software projects\eureka-vst\work\cpu-phase5-20261206\build-cpu.cmd is running at BelowNormal. It builds
  the unpatched VST3 and the bench in the phase-3 build folder, build-cand. Its status file is status-cpu.txt.
- It was edited to stop after the base build. It will write "PAUSED BY COORDINATOR, CUT NOT BUILT" and will not apply
  the patch or start the cut build.

## Next steps

1. Look at the cutoff-127 "unwanted -> 0 dB" cases. Listen to the renders in np\raw, or plot them, and decide whether
   the fault is in the measurement script or in the cut.
2. Fix the spread check in the report stage. Then narrow the cut: drop MS. Probably also drop the HP2, HP3 and
   HP3+LP1 mixes, Wobbly HP3, and LP4/LP2 if the cutoff-127 failure is real.
   - Edit MissionCoreMultiple in cut\src\plugin\engine\ambika_filters.h.
   - Rebuild the cut copy with build.cmd.
   - Delete np\raw\cut__* and rerun `sweep.py sweep` and `sweep.py report`.
   If too little passes to be worth about a quarter of the Mission cost, drop the cut (option A fails).
3. Before applying, re-snapshot. The tree is still being edited by the 4PM and decide-engine threads.
4. Then apply the patch to plugin\ with git apply --check first.
5. Run the full plug-in build and the 18 host suites (`ctest -LE ui`), once with pair law on and once with
   AMBIKA_PAIR_LAW=0. The recipe is
   D:\000 software projects\eureka-vst\work\cpu-plugin-host-20261205\run2.cmd. The build must use --parallel 1 -- /m:1.
6. Build the cut VST3 (the second half of build-cpu.cmd; remove the pause line first).
7. Time the base VST3 against the cut VST3 on a quiet machine with the phase-4 timing script, then write the report
   and the inbox file, and run work.js done cpu-phase5.
