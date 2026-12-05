# Reviewer 4: editor/GUI (2026-11-28)
1. BUG: clicking the already-lit voices option resets routing: PluginEditor.cpp:1623-1633 calls setAllVoicesOnPart1 every click -> applyLayout (PluginProcessor.cpp:42-49, PresetManager.cpp:306-322) writes default voice parts + 6 MIDI channels. Also i==0 path with additions off.
2. BUG: additions off->on destroys custom routing when all-on-part-1 set: setAdditions (PluginProcessor.cpp:51-61) calls applyLayout on flip; original routing never restored.
3. BUG: shared process palette wrong after editor reopen: applyTint (PluginEditor.cpp:152-165) applies on first render with instance's stale colours (loaded once, PluginProcessor.cpp:94-97); setColours/setAdditions only write file. Two instances diverge; popup selection lies.
4. RISK: additions not saved with project; per-instance copy, only read at construction (processBlock 186-188, 283-288).
5. NIT: YAM shapes, pan mod target, ALL ON 1 still selectable with additions off; isAdditionControl greys only voice mode/unison/pan (504-510); OUT button stays lit while audio goes to main (1085-1094); voices row shows stored not effective.
6. NIT: OPTIONS/colours popup at y=96 covers lower half of SETUP label (92-103).
7. NIT: DEFAULT (1636-1640) not gated by additions; erases saved colours when clicked while off.
8. NIT: Multi page key-range text "ch16 c#-1" overlaps keyboard bars at keysX+102 (1153-1170).
OK: palette only on message thread; atomics for seq/voice state; destructor stops timer/cancels update/ends drag; modal popups block input; overlay mapping exact at 1/1.5/2/3x; no repaint loop; Seq page bit order and click cycle correct; Seq page grouping matches hardware (controller/ui.cc:87-91).
