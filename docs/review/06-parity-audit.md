# Reviewer 6: hardware parity audit (2026-11-28)
1. HIGH: new instance not hardware: additions default ON (PluginProcessor.cpp:94) and Voice Mode default index 2 = Poly (PluginParameters.cpp). Poly/Cyclic bypass part allocation (part.cc:354-358 PlayVoice->Trigger): per-part voicing (mono/2x unison/cyclic) and legato ignored. README 185-215 misleading.
2. MED: undeclared addition: Output gain param (-24..+12 dB) + OUT knob (PluginEditor.cpp:649), applied even with additions off (PluginProcessor.cpp:338-345).
3. MED: additions off does not restore hardware ranges: osc shape still 0..44, YAM 38-44 pickable but silent (voice_card.cc:416-430); pan mod destination pickable; editor greys only voice mode/unison/pan (PluginEditor.cpp:481-517).
4. MED: sequence length max 16; hardware 1..32 (controller/parameter.cc 54-56; kNumSteps). Not in README.
5. MED-LOW: README "Not included" incomplete: clock latch (hw default 4, controller/multi.cc:42-66), program change/bank select, MIDI input filter, CC map, copy/paste/undo, randomize.
6. LOW-MED: README says Poly/Cyclic share six voices between parts; code (engine.cc DirectCards/AllocatedNoteOn) limits to the part's own cards; two parts on one channel no longer layer.
7. LOW: Part::Stop (part.cc:415-421) keeps held keys and restarts; firmware Stop (controller/part.cc:627-630) calls AllNotesOff.
8. LOW: PARITY_DECISIONS Q40/Q41 vs code (gold cross still drawn, PluginEditor.cpp 152-165) - expected, pending ADDITIONS page.
9. LOW: Q23 YAM velocity/key tracking to cutoff not implemented.
OK: additions off forces per part/unison 1 (PluginProcessor.cpp:185-188); pan centred (engine.cc ~456); separate outs off; colours default; init_patch and part defaults match firmware; default routing and channels match; Options rows add no hardware menu entries.
