# Adversarial reviews: oscilloscope placement (Q59) and secondary pages (Q58) on the hardware-panel theme

## Q59 scope - JUCE implementation check
- The "scope" is a parameter-driven preview (osc/filter/LFO/envelope), drawn on the message thread from atomic parameter loads (PluginEditor.cpp:810-899, 358-367); no audio samples cross threads. It depends on the editor's focused section (PluginEditor.cpp:816), so a pop-up needs a link back to the view (lifetime hazard).
- Snap/follow: ComponentMovementWatcher does not see host window moves in VST3; only timer polling of getScreenBounds works, which lags/jitters; per-monitor DPI differs per peer.
- Z-order: an unowned desktop window floats above everything or falls behind the host; fixing needs Win32 owner code.
- Lifetime: pop-up must be owned by the view, destroyed first, rebuilt on theme switch; never destroyed inside its own close handler.
- Multi-instance: process-global palette (PixelGfx.cpp:211) and global settings keys would put every instance's pop-up in the same place.
- Focus stealing from host/editor; standalone behaves differently; snapshot test cannot capture a second window.
- Size: owned non-snapping pop-up 150-250 lines; snap/follow +150 lines + Win32, still fragile. Docking inside the panel (LCD page or side strip) about 50 lines, none of these risks. Verdict: drop the pop-up, or owned non-snapping pop-up off by default; prefers docking.


---

# Synthesis of all ten reviews (2026-11-28)

## Q59: the "scope"

- All five reviews: `drawScope` (D:\000 software projects\eureka-vst\plugin\source\PluginEditor.cpp, about lines 801-919) is not an audio oscilloscope. It previews the focused section from its parameters (oscillator wave, filter response 20 Hz-20 kHz, ADSR curve, LFO shape). It is not an EXTRAS feature and changes no sound.
- All five reject a pop-up that snaps to the main window: JUCE cannot see host frame moves (timer polling lags); z-order needs a Win32 owned window; Bitwig runs plug-ins out of process; the pop-up steals host shortcuts; mixed DPI breaks snapping; Ableton hides plug-in windows on track change. Cost: 150-250 lines for an owned pop-up, about 150 more plus Win32 code to follow the main window.
- Leaving it out is acceptable only if the hardware theme still offers the curve somewhere; "switch theme" does not count, since the theme is a per-user setting.
- Recommended: a VIEW key with LED beside the DATA encoder (column 15, LCD row) that draws the preview in the LCD's own dots (200 x 16). Tap latches, hold peeks; off by default; no window resize. Declared non-hardware exception.
- Side finding: no AccessibilityHandler anywhere in the source.

## Q58: MOD, MULTI, PRESETS, OPTIONS pages

- Four of five: page keys take over knob rows 0-2 only (16 x 3 = 48 cells). PART row, part keys, LCD and page/program keys stay fixed, as on the hardware (keys re-assign the pots; a second press goes to the sub-page).
- MOD: 14 slot columns x (source, destination, amount); the 4 modifiers on a second sub-page.
- SEQ: missing from the mockup keys. Add a SEQ key: 16 steps x 3 rows; length and arpeggiator on a sub-page.
- MULTI: column layout fits in 14 columns.
- PRESETS: tag keys in row 0; list window (declared exception) with action keys in rows 1-2; LCD shows bank, slot, name and search text; PREV/NEXT step presets.
- OPTIONS: canvas popup or LCD, marked non-hardware; needs a theme row.
- Rejected: LCD + encoder only (cannot hold search, tags, text entry; hides MOD; keep for the later firmware-page port, Q50); separate window (z-order, focus, DPI); drawer or lower bay (breaks the 1.62:1 proportion; hosts resize badly).
- Red team: the additions/EXTRAS switch (`std::atomic<bool>`, `setAdditions`, PluginProcessor.h about lines 87-90 and 118) and the voices option (`allOnPart1Setting`) are not host parameters, which breaks "all parameters exposed". Recommend making both host parameters.
- Lift a shared page model (page order, parameter IDs per page, preset list state, dialogs, keyPressed) out of the pixel editor so every theme reuses it.
- Comparable plug-ins (u-he Repro, Arturia) keep secondary pages inside the main window.
