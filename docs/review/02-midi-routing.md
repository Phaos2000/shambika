# Reviewer 2: MIDI/routing/outputs (2026-11-28)
1. BUG (new in range): stuck notes, sustain held + CC123/All Notes Off in Poly/Cyclic: engine.cc:359 now passes CC64 to parts -> ignore_note_off_messages_ (part.cc:263); Part::AllNotesOff returns early (part.cc:336); callers ResetAllocation (engine.cc:365/374, SetVoiceMode 160-161, Engine::AllNotesOff 410-411) also clears sustained_. Cards stay gated untracked.
2. BUG: CC120/123 on one channel orphans notes on other channels: ResetAllocation for any channel (engine.cc:363-365). Exposed by step 7 split channels.
3. BUG: changing routing while notes sound strands Poly/Cyclic notes: SetVoiceAssignment (engine.cc:107-128) ResetAllocation for all. Fix: release engine-allocated voices before reset.
4. BUG: setAdditions (PluginProcessor.cpp:58) applyLayout overwrites routing (PresetManager.cpp:306-322).
5. PARITY: voice mode default poly (PluginParameters.cpp:113) + additions on -> per-part voicing ignored; mono factory lead plays poly.
Nits: engine sustain single flag for all channels (engine.cc:352), hardware per part; aftertouch doubled value<<1 (engine.cc:276/285/292) vs firmware raw (controller/part.cc:496-525) - old code; voice moving from own output to main drops buffered samples (tiny click).
OK: channel indexing 0=omni; vel-0 note-on; event order; default layout matches init_settings 0x15/0x2a; old projects get all-on-part-1; multi import first-claim rule; bus layouts guarded, mono fold-down.
