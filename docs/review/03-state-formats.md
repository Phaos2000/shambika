# Reviewer 3: state and file formats (2026-11-28)
1. BUG: setAdditions applyLayout wipes routing (PluginProcessor.cpp ~51-62).
2. PARITY + data loss: loadAmbika (PresetManager.cpp ~637) toEngineValues(patch,nullptr) resets part incl. arp settings, sequences, pattern; hardware patch load replaces patch only. Master eureka presets without seq keys also reset sequences.
3. BUG: osc shape choice range grew (WAVEFORM_LAST-1 -> kNumWaveforms-1), host automation stored normalised -> master-recorded automation plays other shapes (Milkman already had larger range).
4. RISK: additions flag per user, not in project.
5. PARITY: Save multi writes JSON .eurekamulti, no .MUL export; .MUL import ignores bpm, groove, knob assignments. JSON round-trip correct.
6. PARITY low: .SEQ import ignores polyphony_mode (byte 15 of 72-byte object from PartData+8); Part-only bundle fails "no patch or sequence"; seq lengths clamped 16 (AmbikaImport.cpp), hw 32.
7. NIT settings file: no inter-process lock; corrupt XML -> next setter rewrites with only its key; 0 = default colour so pure black impossible; constructor opens file 5 times.
8. NIT: initialiseAll does not reset multi_voiceN_output.
OK: no VST3 ID hash collisions (1293 IDs); retired filter models load as 0 (ClampPatchByte 104/105); keep() fills missing IDs; master readState skips Multi node; RIFF/sysex bounds and checksum checks; little-endian reads; .SEQ marks modified; Milkman IDs match; additions off does not clamp values.
