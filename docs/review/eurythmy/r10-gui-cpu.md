# r10 - GUI CPU in the Shambika editor (read-only review)

Scope: `D:\000 software projects\eureka-vst\plugin\source` (PluginEditor, PixelFaceplateView, PixelGfx, HardwarePanelView, Scope, and what they call per frame). Nothing was built, run or measured: every cost below is an estimate from reading the code, and should be confirmed with a profiler before and after each fix. Line numbers are from the working tree on branch `ambika-parity` on 2026-11-29.

Counts: 2 high, 6 medium, 6 low. The hardware-panel theme is by far the more expensive of the two; the pixel theme is already built around a dirty-rectangle scheme and is mostly fine.

## How a frame happens

- One timer for the whole editor: `PluginEditor.cpp:19` `startTimerHz (30)` (restarted at `PluginEditor.cpp:61-63` on a theme switch). `timerCallback` (`PluginEditor.cpp:92-96`) calls `tick()` on the one theme view. There are no other timers in `source`.
- Pixel theme tick (`PixelFaceplateView.cpp:162-174`): hashes every host parameter plus voice LEDs, sequencer steps and message timeouts (`176-199`). If the hash is unchanged and less than 1 second has passed, it returns. Otherwise `refresh()` (`206-251`): redraws the whole 640x400 16-colour canvas in memory, compares it row by row with what is on screen, converts only the changed rectangle to the zoomed image and calls `repaint (area)` for only that rectangle. `paint` (`118-124`) is a plain image blit. This is a sound design.
- Hardware theme tick (`HardwarePanelView.cpp:363-372`): same kind of hash (`341-361`). On any change it sets `dirty` and calls `repaint()` with no rectangle, so the whole window is invalidated. `paint` (`1118-1127`) then redraws the entire panel from scratch (`render()`, `688-770`) and blits the whole image.
- Both views are opaque (`PixelFaceplateView.cpp:97`, `HardwarePanelView.cpp:130`), so the editor's own `fillAll` (`PluginEditor.cpp:77`) costs nothing.

## High

### H1. Hardware theme: any change redraws the whole panel and repaints the whole window
- Where: `HardwarePanelView.cpp:363-372` (tick), `1118-1127` (paint), `688-770` (render); every mouse handler also does `dirty = true; repaint();` (for example `1173`, `1232`, `1324`).
- What triggers it: any parameter change (host automation, a knob drag picked up by the next tick, so 30 full redraws per second while dragging), each voice LED going on or off (`352-353`), each sequencer step on the SEQ page (`354-356`), the 2.5 second touch timeout (`359`). While notes play, this fires many times per second.
- What one redraw does: fills the 1088x672 plate (1632x1008 at 1.5x), draws about 60 knob/key/LED sprites, draws every label one dot at a time through `juce::Graphics::fillRect` (`drawText`, `388-420`; roughly 15-25 thousand 1x1 rectangle fills per frame), draws the character display as 3200 `setColour` + `fillRect` pairs (`669-684`), rebuilds the control list with a `std::function` each, and rebuilds the accessibility proxies (see M2).
- Estimated cost: 3-8 ms per redraw at 1x, more at 1.5x, plus the full-window blit (0.7 to 2.9 million pixels). At 30 per second that is a noticeable share of one core, and it arrives in bursts that follow the music: these are the spikes.
- Fix (cheap, in order):
  1. Split static from dynamic. Keep a second image `staticLayer` holding plate, screws, section heads, labels and key plates; rebuild it only when page, sub-page, edited part, size or the MOD list changes. `render()` then starts with `gr.drawImageAt (staticLayer, 0, 0)` and draws only knob sprites, LEDs and the display.
  2. Repaint only what changed: in `tick()` when only voice LEDs changed, call `repaint (ledArea * scale)`; when one parameter changed, `repaint` that control's `area` plus the display rectangle. Keep the full `repaint()` for page changes.
- Severity: high.

### H2. Hardware theme at 2x: a new 2176x1344 image is allocated and filled on every redraw
- Where: `HardwarePanelView.cpp:41-58` (`doubled`), called at `1124` on every dirty paint.
- Cost: about 11.7 MB allocated, written and freed per redraw. Allocations of that size go straight to the operating system, so each frame also pays for fresh page faults (about 2900 pages). Estimated 4-10 ms per redraw on top of H1, and the cost is spiky by nature.
- Fix: keep `scaledCanvas` allocated (reallocate only when its size changes, in `loadGeometry`, `251`), and make `doubled` write into the existing image. Better, once H1's partial repaint exists, double only the changed rectangle. Two lines for the first step: change `doubled (canvas)` to `doubleInto (scaledCanvas, canvas)` and allocate `scaledCanvas` next to `canvas` at line 251.
- Severity: high (only at 2x, which is the comfortable size on most monitors).

## Medium

### M1. Hardware theme: text and display drawn dot by dot through the general-purpose renderer
- Where: `HardwarePanelView.cpp:388-420` (`drawText`), `669-684` (character display), `660-666` (VIEW scope dots).
- Cost: each 1x1 `fillRect` goes through clip tests and the software renderer's rectangle path; roughly 0.1-0.2 microseconds each, 20-30 thousand per frame, so 2-5 ms. This is the bulk of H1.
- Fix: H1's static layer removes the labels from the per-frame path. For the display, write the 200x16 dots straight into the canvas with `juce::Image::BitmapData` (as `PixelGfx.cpp:645-656` already does), or fill the display background once in the "off" colour and draw only the lit dots via one `juce::RectangleList<int>` and a single `gr.fillRectList`.

### M2. Hardware theme: accessibility proxies rebuilt inside every paint
- Where: `HardwarePanelView.cpp:140-208` (`syncAccessibility`), called from `render()` at `768`, which runs inside `paint`.
- Cost: for each of roughly 60-80 controls: two `toLowerCase` strings, a title concatenation, three to five `std::function` objects (heap allocations for the ones capturing strings), then `setInfo`. Estimated 0.1-0.3 ms per redraw. It also adds and removes child components and changes their bounds from inside `paint` (`142-151`, `159`), which makes JUCE schedule a further repaint.
- Fix: skip it unless the control layout changed. Compute a cheap signature in `render()` (control count plus a hash of areas and labels) and call `syncAccessibility()` only when it differs from the last one. The value lambdas read the parameter live, so they do not need refreshing each frame.

### M3. "Is the preset modified?" recomputed on every redraw, in both themes
- Where: `PresetManager.cpp:808-811` (`isModified`) calls `captureValues` (`PresetManager.cpp:179-189`). Callers: `PixelFaceplateView.cpp:660` (every header draw), `PixelFaceplateView.cpp:745`, and the hardware display at about `HardwarePanelView.cpp:621-622`.
- Cost: for every engine parameter of the part it builds the host id string (`PluginParameters.cpp:23-30`, with a five-entry rename loop of string compares), looks it up by name in the parameter tree, and pushes into a vector that was not reserved. A few hundred string builds and lookups: estimated 0.1-0.4 ms per redraw.
- Fix: in `captureValues` add `values.reserve (NumParameters())` and use cached pointers instead of name lookups (the processor already caches them per part at `PluginProcessor.cpp:194-200`; give `PresetManager` the same table at construction). Or cache the boolean in the view and recompute only when the tick's parameter hash changes.

### M4. Pixel theme: heavy string work per knob on every canvas redraw
- Where: `PixelFaceplateView.cpp:498-547` (`knob`), `549-586` (`isAdditionControl`, `isAddition`), `83-89` (`findParameterInfo`).
- What happens per knob, per redraw: `engineIdOf` twice (`519`, `529`, each allocating a string), a linear scan of the whole engine parameter table with string compares (`85-87`), `isAddition` up to three times (`538` directly and again inside `isAdditionControl`), and each `isAddition` builds 18 voice id strings (`572-577`) and formats the parameter's current value as text (`580`). With about 45 knobs on the SYNTH page that is several thousand string allocations per redraw. In addition `render()` can draw the canvas twice (`264-268`) and `focusParameter` three times (`2230`, `2240`). The page lambdas also take `std::function` and `juce::String` by value (`808-826`).
- Estimated cost: 1-3 ms per refresh. Acceptable for a one-off, but it runs for every automation step, every LED change and every drag step.
- Fix: build one lookup table in the constructor, `std::unordered_map<const juce::RangedAudioParameter*, Meta>` with `engineId`, `const ParameterInfo*`, the long name, and the addition class (whole control, YAM shape knob, mod destination knob, none). `knob()` and `isAddition()` then do one map lookup; only the two value-dependent cases (YAM shape, pan target) need the current value, and they can compare the integer index instead of the text.

### M5. Pixel theme: each drag step draws the canvas twice
- Where: `PixelFaceplateView.cpp:2306` queues `refresh()` via `triggerAsyncUpdate` (handled at `201-204`); then the next timer tick (`167-173`) sees a changed parameter hash, because `refresh()` never updates `timerStateHash`, and calls `refresh()` again. The second pass finds no pixel difference but still pays the full canvas redraw (M4).
- Fix: at the end of `refresh()` add `timerStateHash = shownStateHash(); timerRefreshTime = juce::Time::getMillisecondCounter();`. This halves the work during drags, wheel moves and clicks.
- Note on the brief's question about `triggerAsyncUpdate` storms: there are none. The only two call sites are `2286` and `2306`; `juce::AsyncUpdater` coalesces them into one callback per message-loop pass, and the comment at `2305` shows this was deliberate.

### M6. Preset folder scanned from disk on ordinary clicks
- Where: `HardwarePanelView.cpp:713` (clicking a PART key calls `rescan()`), `286` (showing the LIBRARY page), `1044`, `1051`, `1072`; `rescan()` is `304-317` and calls `PresetManager::scan()` (`PresetManager.cpp:159`), which reads and parses every preset file. In the pixel theme, the `<` and `>` program keys go through `PresetManager::neighbour` (`PresetManager.cpp:813-816`), which also calls `scan()`.
- Cost: grows with the size of the library; tens of milliseconds with a few hundred presets, on the message thread: a visible hitch on each click.
- Fix: remove `rescan()` from the PART key handler at line 713 (changing the edited part does not change the files on disk); for tag filtering keep the full list in memory and filter it, without re-reading the disk; cache `scan()` results in `PresetManager` and invalidate on save, delete, import and the RESCAN key.

## Low

- L1. Parameter hash at 30 Hz: `PixelFaceplateView.cpp:180-186`, `HardwarePanelView.cpp:345-351`. One virtual `getValue()` per host parameter (all six parts), estimated 5-30 microseconds per tick. Fine as it is; could read the cached raw atomics instead.
- L2. Pixel theme forces a full canvas redraw once per second even when nothing changed (`PixelFaceplateView.cpp:169`, the `< 1000` test). About 1-3 ms once a second; harmless, and removable once the hash is trusted.
- L3. Colours popup (only while open): the 1x overlay image is reallocated and the colour wheel recomputed with `atan2` per pixel on every canvas redraw (`PixelFaceplateView.cpp:2042`, `2073-2083`); the zoomed overlay is reallocated on every refresh (`135`); its area is repainted on every refresh even when unchanged (`212-213`); and `drawOverlay` uses per-pixel `getPixelColour`/`setPixelColour` (`PixelGfx.cpp:324-326`). Fix: build the wheel once per popup opening and redraw only the marker; skip `buildOverlay` when the overlay content did not change.
- L4. Scope curve, pixel theme (`PixelFaceplateView.cpp:893-934`, `Scope.cpp:22-119`): one vector allocation (`Scope.cpp:25`), a few id strings (`37-41`, `69-78`), for the filter view one `FilterResponse` + `pow` + decibel conversion per column, about 300 columns (`Scope.cpp:57-64`), and a second vector for the halo (`PixelFaceplateView.cpp:925-933`). It is computed only when the canvas is redrawn, never on its own timer, and only on the SYNTH page. Estimated 20-150 microseconds. Fix if wanted: cache the level vector keyed on kind, index and the handful of values it reads.
- L5. Scope in the hardware theme (VIEW key, `HardwarePanelView.cpp:627-668`): same curve at 200 columns; the value callback builds an id string and does a by-name parameter lookup on each call (`648-651`); then 3200 `setColour` + `fillRect` pairs (`660-666`). Covered by M1's fix.
- L6. `Canvas::toImage` allocates a small `std::vector<int>` per call (`PixelGfx.cpp:642`), and every canvas redraw rebuilds `hits` with a `std::function` each (`PixelFaceplateView.cpp:466-472`). Small; a member scratch vector would remove the first.

Checked and found fine: images are not rescaled per frame in the pixel theme (the zoomed image is cached and only the changed rectangle is converted, `PixelFaceplateView.cpp:245-250`); sprites in the hardware theme are loaded once per size (`HardwarePanelView.cpp:239-250`) and drawn unscaled; the plate background of the pixel theme is cached (`plateCache`, `278`, built at `313-341`).

## M49 growth over time ("more sluggish the longer it plays")

Short answer: I found nothing in the reviewed code that grows without bound. The causes that fit the report are load that rises with musical activity, not a leak. Each item below says what was checked and where.

### Ruled out

- Denormals. `PluginProcessor.cpp:395` has `juce::ScopedNoDenormals noDenormals;` as the first statement of `processBlock`, and the whole engine render runs inside it on the same thread (`PluginProcessor.cpp:444-463`; no worker threads exist in `source` or `engine`). The filter smoothing also snaps to its target so it cannot decay forever (`D:\000 software projects\eureka-vst\plugin\engine\ambika_filters.h:353-360`). Not verified: whether SaviHost calls anything other than `processBlock` on the audio thread; if a bypass path were added later it would need the same guard.
- Listeners. There is no `addListener`, `addParameterListener` or any `Listener` subclass anywhere in `source`; both themes poll through the hash. Nothing can accumulate on page or theme switches.
- Timers. Exactly one, in the editor (`PluginEditor.cpp:19`); a theme switch stops and restarts the same timer (`61-63`) and destroys the old view (`35-39`).
- Child components. The only dynamic children are the hardware theme's accessibility proxies, and their number is trimmed to the current control count on every render (`HardwarePanelView.cpp:142-151`).
- Containers. `hits` and `knobs` are cleared per redraw (`PixelFaceplateView.cpp:273-274`), `controls` likewise (`HardwarePanelView.cpp:690`), `library` is cleared before each scan (`HardwarePanelView.cpp:306`), the scope vector is a local (`Scope.cpp:25`), the engine's resampler buffers are sized once (`engine\resampler.cc:40`, `54`), and the processor's buffers only grow if the host exceeds its announced block size (`PluginProcessor.cpp:397-402`).
- Pile-up of repaints or async updates. `repaint` calls merge into one paint per message-loop pass, `triggerAsyncUpdate` coalesces, and the JUCE timer does not queue missed ticks.
- Sequencer clock catch-up loop (`engine\engine.cc:560-578`): bounded by the song position; no backlog.

### Likely explanations the code does support

1. GUI redraw rate follows the music (H1, H2). Voice LED bits and sequencer steps are part of the hash (`PixelFaceplateView.cpp:188-192`, `HardwarePanelView.cpp:352-356`). The LED test is `voiceLevel (v) > 8`, so a voice whose level hovers near 8 during a long release or under tremolo flips the bit repeatedly, each flip costing a full panel redraw in the hardware theme. The more voices are ringing, the more redraws: it feels like slowing down "as it plays". Fix: H1 and H2, plus hysteresis on the LED test (on above 8, off below 4).
2. Memory churn at 2x in the hardware theme (H2): about 11.7 MB allocated and freed per redraw. Over minutes this does not leak, but it keeps the process's working set churning and competes with the audio thread for memory bandwidth.
3. Preset library size (M6): `scan()` cost grows with the number of saved presets, so a long session with many saves makes PART and program-step clicks progressively slower. This is the only thing found that genuinely grows during a session.
4. Not verified, outside this review's scope: whether the engine's cost per block depends on how many voices are sounding. I found no "skip silent voice" path in `engine\engine.cc` or `engine\voice_card.cc`, which suggests the cost is constant, but I did not read the render loop in full.

### Suggested one-minute test to separate GUI from audio

Play the same held pattern for a few minutes twice in SaviHost: once with the editor window open on the hardware theme at 2x, once with the pixel theme at 1x (or the editor closed if the host allows). If the slowdown appears only in the first run, it is items 1 and 2 above; if it appears in both, the cause is in the audio engine and item 4 needs a proper look.
