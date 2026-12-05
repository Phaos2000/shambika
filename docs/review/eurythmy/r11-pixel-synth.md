# r11 - Pixel faceplate, SYNTH page, 1x / 1.5x / 2x as one whole

Reviewer: r11 (read-only). Snapshots: C:\Users\<user>\AppData\Local\Temp\snaps\synth*-{1x,1h5x,2x}.png.
Code: D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp (drawSynthPage 808-893,
drawScope 895-936), D:\000 software projects\eureka-vst\plugin\source\PixelGfx.cpp (headerBand 476-501,
bandLabel 587-599). Only items missed by r01-r10 are listed. Coordinates are canvas (1x) pixels unless noted.

## R11-1 - Focus highlight runs into the section frame (refines P14)
- Theme: pixel. Page: synth (and every page using knob()). Sizes: all three.
- Measured: bandLabel fills `cx - tw/2 - 2 .. + tw + 4` with no regard to the section frame.
  - CUTOFF (cx 29, tw 35): highlight x 10-48; FILTER frame line at x 9 -> 0 px clear.
    2x PNG (synth-filter-edit-2x): highlight starts at x 20, frame occupies x 18-19; they touch.
  - SPREAD (cx 295, tw 34): highlight x 276-313; PART frame at x 314 -> 0 px clear.
  - VOICE LFO SHAPE (cx 223, tw 28): highlight x 207-238; frame at x 205 -> 1 px clear.
  - Every other edge label keeps 3-4 px (OSC SHAPE 3, CRUSH 3, LFO 2 3, RATE 4).
- Why: the same element has three different clearances to the same frame; at 0 px the highlight
  fuses with the frame line and reads as part of the border, not of the knob.
- Fix: clamp the highlight to the section's inner box (pass the section x/w into knob() and
  bandLabel, clamp x to >= frameX + 2 and right edge to <= frameRight - 2), or shrink the
  pad from 2 to 1 (PixelGfx.cpp bandLabel line 592, `tw + 4` -> `tw + 2`) so the worst case
  becomes 1 px and the clamp handles the rest. Call site: PixelFaceplateView.cpp line 543.
- Severity: medium.

## R11-2 - VOICE LFO header band is solid end to end; every other band fades
- Theme: pixel. Page: synth. Sizes: all three (verified 1x crop at x10).
- Measured: box width 70, title width 51; headerBand gives solid = min(70, 51+4+10) = 65,
  fade = min(70-65, 40) = 5 px. All other synth bands: 40 px fade. The 1x PNG shows a solid
  red bar with a 5 px checker stub at its right end.
- Why: like goes with like - one header treatment is declared (solid title cell + 40 px dither
  tail); this one band breaks it because its box is narrow.
- Fix: PixelGfx.cpp headerBand lines 487-489: `solid = min(width - 20, textWidth + 10)` so the
  fade is never under 20 px, or widen the VOICE LFO box once R01-1 merges/repitches it.
- Severity: low.

## R11-3 - Scope curve has 0 px side margin but 1 px top/bottom; halo clipped at the sides
- Theme: pixel. Page: synth (scope at 324,344 302x43). Sizes: all three (verified 2x crops).
- Measured: drawScope maps y to y+1 .. y+h-2 (1 px margin) but x to x .. x+w-1 (0 px).
  synth-2x: curve and its halo start on the first green column (crop x 72 = field edge).
  synth-filter-edit-2x: curve ends in the bottom-right corner pixel, halo cut on right and bottom.
- Why: the trace touches the field edge on two sides and not on the other two; the halo
  (VHALO) is complete in the middle and amputated at the ends, so the curve does not sit
  inside the well with one even inset.
- Fix: PixelFaceplateView.cpp drawScope lines 913-925: plot over x+1 .. x+w-2 and
  y+2 .. y+h-3 so the 1 px halo always fits; equivalently shrink the drawScope rect at line 891
  to (325, 345, 300, 41).
- Severity: low.

## R11-4 - 1.5x lettering and knob pointers have alternating 2 px / 1 px strokes (refines R02-02)
- Theme: pixel. Page: synth. Size: 1.5x only.
- Measured: nearest-neighbour 1.5x maps even canvas columns/rows to 2 px and odd ones to 1 px.
  Glyph7 stems are 1 px wide at varying parity, so in synth-1h5x the labels (CUTOFF, RESO, MODE)
  show stems of 2 px next to stems of 1 px in the same word; knob pointers step the same way.
  R02-02 reported this only for frame lines, R08-9 only for the hardware theme.
- Why: one font, one stroke weight is the declared proportion; at 1.5x the weight varies per
  letter with x position.
- Fix: render the 1.5x size at 3x and box-filter down, or draw text/pointers at native 1.5x
  with 2 px strokes (PixelGfx scaling path); at minimum document 1.5x as a non-integer
  size with known artefacts.
- Severity: low.

## Checked and not reported
- Label gaps AMOUNT/XMOD 8 px, SUB LV/NOISE 8 px, VOLUME clear of neighbours: consistent.
- Scope well insets 4/4/4/4: even. Knob pointer stays inside the disc at all sizes.
- Already covered elsewhere: VOICE LFO 35 pitch (R01-1), row drift (R01-2), maker's print
  (R01-3, P10), SCOPE at x 320 (R02-05), two PART titles (R04-9, R08-6), OUT knob (R02-12),
  display cuts (P12), gutters (R02-01), right frames at 1.5x (R02-02), header wells (R02-03).
- Orphan "|" delimiters on the empty second display line for 4-knob sections: likely mirrors
  the hardware display; not verified as a defect, dropped.
- Already fixed (FILTER hole, 16 px logo, EXTRAS toggle-back): confirmed fixed in these PNGs.
