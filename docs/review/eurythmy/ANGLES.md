# Reviewer angles (one per reviewer; file = docs\review\eurythmy\<file>)

| # | File | Angle |
|---|---|---|
| 1 | r01-filter-row.md | Synth row 1 (FILTER, VOICE LFO, ENV1) in both themes: widths, pitch, column alignment with rows below. |
| 2 | r02-grid-pixel.md | Pixel grid and proportion: every box edge, pitch and margin against kLeft/kRight/kGap/kPitch/kRowY. |
| 3 | r03-grid-hardware.md | Hardware grid and proportion: colX/rowY, section frames, margins. |
| 4 | r04-grouping.md | Grouping by function, both themes: are related controls together, unrelated apart. |
| 5 | r05-align-pixel.md | Pixel alignment and spacing: labels, values, captions, baselines. |
| 6 | r06-align-hardware.md | Hardware alignment and spacing: plates, LEDs, keys, knobs, labels. |
| 7 | r07-empty-space.md | Empty space, both themes: unexplained holes, cramped areas, unequal margins. |
| 8 | r08-lettering.md | Lettering and title size, both themes, including the logo: font sizes, case, ink, truncation, overlaps. |
| 9 | r09-navigation.md | Navigation: how a user knows the current page and gets back. Must pick ONE home for EXTRAS (header key vs OPTIONS entry) with reasons. Settled: a second EXTRAS press returns to the previous page. Other proposals are suggestions only. |
| 10 | r10-gui-cpu.md | GUI CPU (SaviHost spikes): timer rates, full repaints vs dirty regions, sprite/image scaling per frame, VIEW scope cost. Cheap verified fixes only; not the audio engine. |
| 11 | r11-pixel-synth.md | Pixel synth page, all sizes. |
| 12 | r12-pixel-mod.md | Pixel mod page and its source/destination lists. |
| 13 | r13-pixel-multi.md | Pixel multi page. |
| 14 | r14-pixel-presets.md | Pixel presets page. |
| 15 | r15-pixel-seq.md | Pixel seq page. |
| 16 | r16-pixel-extras.md | Pixel extras page plus the options and colours popups. |
| 17 | r17-hw-synth.md | Hardware synth page plus VIEW. |
| 18 | r18-hw-mod.md | Hardware mod page plus the lists. |
| 19 | r19-hw-seq-multi.md | Hardware seq and multi pages. |
| 20 | r20-hw-library.md | Hardware library, extras and options pages. |
| 21 | r21-stepped-knobs.md | Stepped knobs (M48): every knob with discrete values in both themes moves one value per 10 px of drag at 1x (scaled with size), one per wheel notch; continuous knobs unchanged. Check the rule in PageModel.h isSteppedKnob against every knob on every page; list knobs misclassified. |
