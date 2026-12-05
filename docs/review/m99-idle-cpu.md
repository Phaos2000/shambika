# M99: why Shambika uses about 7.5% CPU while idle in Renoise

Read-only review, 2026-11-29, branch ambika-parity. Nothing built or measured; shares are estimates from the code.

Note first: the Renoise DSP meter times the audio thread (processBlock) only. Editor painting runs on the
message thread and shows in Task Manager, not in that meter. So the 7.5% is almost certainly audio work.

## Ranked causes

1. All six analog filter models run at 313.6 kHz on every voice, all the time. About 75-85% of the idle cost.
   - plugin\engine\engine.cc:659-697: every block, every voice runs `analog_[i].Process(...)` and the pan
     mix, whether or not a note is sounding. Nothing checks whether the voice is silent.
   - plugin\engine\ambika_filters.h:210 and :336: the filter core rate is fixed at 8 x 39.2 kHz = 313.6 kHz,
     so `inner_` = 4 core samples per 78.4 kHz sample (2x oversampling, the default, engine.h:87).
   - plugin\engine\ambika_filters.h:314-328: each core sample runs the card model (ProcessCore, :340) and an
     8th-order Butterworth decimator (4 biquads in series, :389-398). SVF: roughly 50 cycles per core sample.
     4P and SMR4: two derivative passes per step with 1-5 FastTanh each (:525-617), roughly 3-4x that.
   - Total: 6 voices x 313,600 = 1.9 million core samples a second. With SVF cards about 3% of one core;
     with 4P or SMR4 cards fitted, 7-10%. That matches the 7.5% you see.
   - :316-318 adds a trace of noise to every filter input so self-oscillation can start; that keeps the state
     moving forever, so the model never settles to an exact zero that could be skipped by accident.
   - The oscillators are already skipped on a silent voice (voice_card.cc:449-452, `vca() < 2` writes DAC
     mid-scale), but the filter model after them is not.
   Fix: skip a voice's analog stage when it is provably silent. Condition per voice: the firmware VCA level
   is 0, the filter's smoothed VCA has reached its target (Slew snaps exactly, ambika_filters.h:443-448, so
   `vca_ == vca_target_` and `vca_gain_ == 0` on the SVF; `vca_gain_ = gain * 0` on 4P/SMR4), and the output
   low-pass `out_lp_` has decayed below about 1e-7. Then write zeros (voice_block_ is already cleared at
   engine.cc:671), skip Process, and leave the filter state as it is. Add an `AnalogVoice::Silent()` /
   `Filter::Settled()` accessor rather than reaching into the state. When the VCA opens again, Process resumes
   from the frozen state; the input was a constant 0 V DAC behind coupling capacitors, so the difference from
   the hardware is inaudible. A self-oscillating filter behind a closed VCA is inaudible too, so it is also
   safe to skip. Expected saving: nearly all of item 1 while no notes play; with N voices sounding the cost
   scales with N instead of always 6.
   Optional second step: the decimator runs on every core sample (:326) but only the last output is used.
   That is needed for anti-aliasing at the core rate, so keep it, but a polyphase form (compute only the
   output sample) is not possible for IIR; leave as is unless profiling says otherwise.

2. The host-rate resampler evaluates its kernel tap by tap in double precision. About 10-15%.
   - plugin\engine\resampler.cc:108-123 and :84-93: for every output sample, about 2 x half_width taps
     (half_width = ceil(16 / cutoff), resampler.cc:36; about 30 at 78.4 -> 48 kHz, so about 60 taps),
     each with a double fabs, a multiply, an int conversion and a linear interpolation of the table.
     Stereo shares the weights, but voice outputs (engine.cc:710-719) repeat it per enabled voice bus.
   - It runs whether or not there is sound.
   Fix: when the whole mix input to the resampler has been exact zero for longer than its kernel width,
   output zeros and only advance the position (keep `written_`/`position_` in step). Cheaper in general:
   compute the fractional phase once per output and use a float polyphase table (kTableResolution phases,
   precomputed per phase), removing the per-tap Kernel() call and the doubles.

3. Control-rate voice work for all six voices. About 5%.
   - plugin\engine\voice_card.cc:442-445: LoadSources, ProcessModulationMatrix and UpdateDestinations run
     on every voice every control block (39.2 kHz / kAudioBlockSize) before the silence check.
   - engine.cc:651-653: part LFOs every block; engine.cc:681-691: cos/sin pan per 8 samples per voice.
   Fix: these are firmware behaviour (envelopes and LFOs must keep running), so keep them. Skipping the
   pan loop for a silent voice comes free with fix 1.

4. Per-block parameter scan. Under 2%.
   - plugin\source\PluginProcessor.cpp:349-376: every processBlock reads every part parameter (6 parts x all
     patch fields), converts it with toEngineValue and compares. Cheap per item and only once per host block;
     it grows only with very small host buffers.
   Fix (optional): an atomic "parameters changed" flag set from a parameter listener, so the scan runs only
   after a change.

5. No problem found in these places:
   - Denormals: `juce::ScopedNoDenormals` is in place (PluginProcessor.cpp:416), and the filter slews snap
     to their targets.
   - No locks, allocations or logging in processBlock; the vector resize at :418-423 runs only if the host
     exceeds its announced block size.
   - getTailLengthSeconds returns 0 (PluginProcessor.h:39): harmless for an instrument, but Renoise cannot use
     it to suspend the plugin, so fix 1 is the way to get idle cost down.

## Editor (message thread; not in the Renoise DSP meter)

6. One 30 Hz timer, no OpenGL, no VBlank. Low cost when idle.
   - plugin\source\PluginEditor.cpp:19 and :66 start a 30 Hz timer; :110-121 calls the view's tick().
   - Hardware theme, HardwarePanelView.cpp:554-585: tick() hashes every host parameter value
     (stateHash, :527-552) and repaints only when the hash changes. A change re-renders the whole panel into
     its canvas (paint :2211-2225 -> render :1274-1401, including syncAccessibility :234) and at 2x size
     doubles every pixel (doubleInto :55-70). Idle: no repaint. With notes playing, each part LED flash
     (90 ms, HardwarePanelView.h:285-289) costs two whole-panel redraws.
     Fix: repaint only the dirty rectangle for LED, DATA mark and LCD changes (draw those parts over the
     cached canvas), and skip the timer work when `! isShowing()`.
   - Pixel theme, PixelFaceplateView.cpp:182-194: if nothing changed it still runs a full refresh() once a
     second (render of the whole canvas, then a row-by-row diff, :226-274). Repaints only the changed area,
     usually none. Fix: drop the forced once-a-second refresh, or lower it to only the time-based items
     (toast and detail timeouts).
   - No blur, shadows, gradients or per-frame font layout found in the tick paths.

## Summary

Top cause: the six analog filter models run at 313.6 kHz on every voice whether or not it is sounding
(plugin\engine\engine.cc:659-697 with ambika_filters.h:314-328); skip silent voices once their VCA has closed.
