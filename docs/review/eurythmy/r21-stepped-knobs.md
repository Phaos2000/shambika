# r21: stepped knobs (code review, both themes)

Scope: `page_model::isSteppedKnob` in `D:\000 software projects\eureka-vst\plugin\source\PageModel.h`
(lines 23-33) and its use in `PixelFaceplateView.cpp` (isStepped 375-384, mouseDrag 2289-2316,
mouseWheelMove 2356-2390) and `HardwarePanelView.cpp` (steppedValues 1195-1207, stepParameter
1209-1219, mouseDrag 1262-1314, mouseWheelMove 1363-1392), same folder. Parameter ranges from
`D:\000 software projects\eureka-vst\plugin\engine\parameters.cc` and
`D:\000 software projects\eureka-vst\plugin\source\PluginParameters.cpp`. Code only, no snapshots.
None of these overlap H1-H10 / P2-P14 in `..\EURYTHMY_REVIEW.md`.

Count: 2 high, 4 medium, 6 low.

## Classification table (what the rule gives every knob)

Stepped, 10 px per value at 1x (full travel at 1x in brackets):
osc 1/2 shape 45 values (440; 38 values / 370 with YAM off in the pixel theme), osc 1/2 range 49 (480),
modifier in 1 / in 2 31 (300), mod source 25 (240), arp rhythm 22 (210), mod destination 20 (190),
LFO 1-3 shape 20 (190), MIDI channel 17 (160), arp step 15 (140), 4P mode 15 (140), sub shape 11 (100),
modifier operator 11 (100), voice part 7, crossmod operator 6, arp direction 6, unison 6, part octave 5,
voicing 4, voice LFO shape 4, arp octaves 4, 4P flavour 4, filter mode 3, LFO trigger 3, arp mode 3,
voice mode 3, filter card 3 (pixel only, see R21-1), legato 2, voice output 2, pattern gate / tie 2.

Continuous (about 200 px full travel): every 0..63 / 0..127 level, osc tune, part tune, pan, spread 0..40,
crush 0..31, mod amount, LFO rate 143, voice LFO rate, key low / high, seq 1 / seq 2 / pattern length 1..32,
seq step values 0..255, pattern note, output gain.

Both views reach the same answer for every parameter above except the filter card (R21-1). No continuous
parameter is made to step. The rest of the findings are about distance, scaling and the wheel.

## Findings

### R21-1 (high) Hardware theme, MULTI page, all sizes: the filter card knob does not follow the 10 px rule
- `HardwarePanelView.cpp` line 1290: `moved = round((dragStartY - e.y) / (pixels / kSmr4Card))` with
  `pixels = 200 * halves / 2` (line 1264). That is 100 px per card at 1x, 150 at 1.5x, 200 at 2x; the first
  change needs 50 px. Every other 3-value knob in the same theme (filter mode, voice mode, arp mode) moves
  one value per 10 / 15 / 20 px, and the pixel theme's card field is stepped at 10 px
  (`PixelFaceplateView.cpp` line 377, `k.card >= 0` returns true).
- Why: like does not go with like. The same control takes ten times the drag in one theme, and ten times
  the drag of its neighbour knobs (PART above it, OUTPUT below it, both 10 px).
- Fix: line 1290, replace the divisor with `page_model::kStepDragPixels * halves / 2.0f` and use
  `floor(x + 0.5f)` as in line 1302.

### R21-2 (high) Both themes, every knob: the wheel-notch rule never runs on Windows, so the wheel skips or stalls
- JUCE's Windows backend always reports `wheel.isSmooth = false`
  (`D:\000 software projects\eureka-vst\plugin\third_party\JUCE\modules\juce_gui_basics\native\juce_Windowing_windows.cpp`
  lines 2696-2703) and `deltaY = 0.5 * delta / 256`, which is 0.234 for one 120-unit notch.
- Both views only accumulate into `wheelRest` when `isSmooth` is true (`PixelFaceplateView.cpp` 2362-2369,
  `HardwarePanelView.cpp` 1367-1374). On Windows each wheel message is therefore exactly one step whatever
  its size. A precision touchpad or a free-spinning high-resolution wheel sends many small messages
  (delta 1-30 each): a two-finger swipe runs a 3-value knob to its end stop and a 45-value shape list by
  dozens of values (skips). A fast flick that Windows merges into one 240- or 360-unit message moves one
  value instead of two or three (stalls).
- Why: "one value per wheel notch" (M48) holds only for a classic detented wheel turned slowly.
  `kWheelNotch` is dead code on the platform this build targets.
- Fix: accumulate always, in both views: `wheelRest += signedDelta; steps = (int) (wheelRest / kWheelNotch);
  wheelRest -= steps * kWheelNotch;` and apply `steps`. Set `kWheelNotch` in `PageModel.h` line 33 to the
  real notch on Windows, `120 * 0.5f / 256` = 0.234375; with the present 0.2 the 0.034 left over per notch
  would add an extra step every sixth notch.

### R21-3 (medium) Pixel theme, every continuous knob, 1.5x and 2x: drag distance is not scaled with size
- `PixelFaceplateView.cpp` line 2302: `jlimit (1.5, 12.0, 200.0 / stepCount)` has no `zoomHalves / 2.0`
  factor, while the stepped branch (line 2304) and the matrix-row branch (line 2301) both have it, and the
  hardware theme scales its continuous travel (`HardwarePanelView.cpp` line 1264, 200 / 300 / 400 px).
  `dragStartY` and `e.y` are screen pixels (lines 2277, 2307).
- Measured: cutoff 0..127 is 1.56 px per value at every size, so full travel is 200 screen px = 200 canvas
  px at 1x but only 100 canvas px at 2x. At 2x a stepped knob needs 20 px per value and its continuous
  neighbour 1.56 px: ratio 12.8 to 1 instead of the 6.4 to 1 declared at 1x.
- Fix: line 2302, multiply the vertical term by `zoomHalves / 2.0` as the other two branches do.

### R21-4 (medium) Hardware theme, DATA encoder, all sizes: 6 px per step, unscaled, with a dead zone
- `HardwarePanelView.cpp` line 1268: `steps = (dragStartY - e.y) / 6`. No `halves` factor, so it is 6 screen
  px at 1x, 1.5x and 2x (4 and 3 base px at the larger sizes). Integer division truncates toward zero, so
  the zero band is 11 px wide (-5..+5) and every other band 6 px. It also drives stepped parameters at 6 px
  per value while the knob for the same parameter uses 10 / 15 / 20 px.
- Why: one grid is not kept; the same value has two drag distances on one panel and the encoder shrinks
  relative to the panel as the size grows.
- Fix: line 1268, `steps = (int) std::floor ((dragStartY - e.y) / (kStepDragPixels * halves / 2.0f) + 0.5f)`
  (or a declared encoder constant in `PageModel.h`, scaled by `halves / 2`).

### R21-5 (medium) Both themes, long lists, mainly 2x: full travel exceeds the window and the screen
- At 10 px per value the full travel is 480 px for osc range (49 values) and 440 px for osc shape (45) at
  1x; 720 / 660 at 1.5x; 960 / 880 at 2x. The pixel window is 800 px high at 2x, and neither view enables
  unbounded mouse movement (no such call in either file), so on a 1080-line screen the range cannot be
  crossed in one drag; the pointer stops at the top of the screen. The 143-value LFO rate next to them
  crosses in 200 px (pixel) or 400 px (hardware at 2x).
- Why: proportion. Travel runs from 10 px (an on/off) to 960 px, and a 45-value list takes 4.4 times the
  drag of a 143-value one.
- Fix (one of): cap stepped travel, for example `stepPixels = min (kStepDragPixels, 240.0 / (values - 1))`
  at 1x so nothing exceeds 240 px (shape would be 5.5 px per value, still landable); or lower
  `kMaxSteppedChoices` to 32 so shape and modifier inputs go back to 200 px and drop the `_range` exception;
  or call `e.source.enableUnboundedMouseMovement (true)` while a stepped drag is open.

### R21-6 (medium) Output gain: the two themes use different grids (0.5 dB against 0.1 dB)
- Pixel: `stepCount` / `indexOf` / `setIndex` use a fixed 0.5 for any float parameter
  (`PixelFaceplateView.cpp` lines 396, 403, 413): 73 positions, one wheel notch = 0.5 dB, drag lands only
  on halves, and a value set elsewhere (0.3 dB) jumps to the grid on the first notch.
- Hardware: `stepParameter` uses `range.interval` = 0.1 (`HardwarePanelView.cpp` line 1214,
  `PluginParameters.cpp` line 192): one notch = 0.1 dB, 360 notches end to end; drag is continuous.
- Why: the same knob has two different step sizes and two different sets of reachable values.
- Fix: declare one step for the knob in `PageModel.h` (for example `kOutputGainStep = 0.5f`) and use it in
  both views (hardware line 1214 and 1278, pixel 396 / 403 / 413).

### R21-7 (low) Both themes: shift fine-drag differs (4x against 5x)
- Pixel line 2306 multiplies pixels per step by 4.0; hardware line 1311 scales by 0.2 (5x). Fix: one
  constant in `PageModel.h`.

### R21-8 (low) Both themes: smooth-wheel remainder is thrown away and shared between controls
- Lines 2368 (pixel) and 1373 (hardware) set `wheelRest = 0` after a step, so a single event of 1.0 gives
  one step, not five (stall). `wheelRest` is one member per view and is added to before the control under
  the pointer is looked up (hardware line 1369 runs even when `c` is null), so part of a notch made over one
  knob is spent on the next. Fix: as R21-2, and clear `wheelRest` when the control under the pointer changes.

### R21-9 (low) Hardware theme: wheel ignores `isReversed` and horizontal wheels
- Pixel honours `wheel.isReversed` and falls back to `deltaX` (lines 2358-2361); hardware uses raw `deltaY`
  only (line 1366). No effect on Windows (always false / vertical); on macOS with natural scrolling the two
  themes turn opposite ways. Fix: copy the pixel view's lines 2358-2361.

### R21-10 (low) Pixel theme, MULTI page: SMR4 jumper flips on any wheel direction
- `PixelFaceplateView.cpp` line 1153: `h.onWheel = [flip] (int) { flip(); }`. Two notches in one direction
  return to the start; every other 2-value control stops at its end (bools through `setIndex` with jlimit).
  Fix: `[...] (int d) { setJumper (v, d > 0); }`.

### R21-11 (low) Pixel theme, SEQ page: pattern velocity wheel moves 8 per notch on an uneven grid
- Line 1422: `jlimit (0, 127, velocity + 8 * direction)`. Going up reaches 127 from 120; going back gives
  119, 111, ... so values no longer repeat, and it is the only wheel on either theme that moves more than
  one value per notch. The hardware theme has a velocity knob that moves 1 per notch. Fix: step to the next
  multiple of 8 (or 1 per notch with a declared constant).

### R21-12 (low) Both themes: the first stepped value arrives at half a step, and the rule is written twice
- Both drags use `floor (moved / stepPixels + 0.5)` (pixel 2308, hardware 1302): the first change is at
  5 px at 1x, later ones every 10. A 5 px slip during a click changes a mode knob. Consider a full first
  step (`trunc`) so a click needs 10 px to change anything.
- The classifier lives in two wrappers that add their own cases: pixel `isStepped` (card, `maxIndex`, bool
  as named, float excluded) and hardware `steppedValues` (bool returns 2 without calling the rule, no
  `maxIndex`, card handled elsewhere). R21-1 came from this split. Fix: move the type tests into one
  `page_model` function taking the parameter and an optional value count.
- Related, outside this angle and not verified against the engine: the hardware view has no equivalent of
  the pixel view's hardware-range stop (`PixelFaceplateView.cpp` lines 519-530), so with the YAM or PAN MOD
  extra off its shape and destination knobs still step into the added values.
