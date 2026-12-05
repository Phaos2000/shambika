# Reviewer 7: tests and baseline (2026-11-28)
Render compare is bit-exact (render_baseline.cpp:121); manifests match (check-step1==baseline-step0; check-step2..9==baseline-step2). Gap: jmax(0,NaN)=0 (line 120) so NaN passes; manifests not compared.
1. Step 2 baseline renewal reason false: no factory program uses a synced LFO rate. 12 changed programs (081 089 094 097 099 101 102 104 112 115 118 127) all use Seq1/Seq2/Arp Step as mod source -> real cause is those sources becoming live. Unchecked vs hardware. 127 peak 0.011 -> 0.177 (16x). 090/091/114 also use them but did not change: unexplained.
2. Renders never exercise: transport playing (no playhead, PluginProcessor.cpp:297-310); arp (all 128 arp_mode 0); seq import (all .PRO share init part block); step 7 routing (applyLayout(true) render_baseline.cpp:43); separate outputs (2ch buffer); additions OFF (setting not pinned, read from user file PluginProcessor.cpp:94); YAM (unused); only 48k/512/ch1/vel100.
3. Test cannot fail: preset_test.cpp:362-375 compares byte 16 = 0xff = engine default (part.h:87).
4. .SEQ test circular (fixture written with importer's own layout, preset_test.cpp ~330-356); no real hardware .SEQ, no malformed cases; size guard PresetManager.cpp:622 untested.
5. Old-project migration untested: keep() fallback (PluginProcessor.cpp:421-437); filter_model=3 in DAW state (only JSON preset at preset_test.cpp:209).
6. preset_test machine-dependent: no settings redirect (unlike editor_snapshot.cpp:78); initialiseAll applies user's all-on-part-1 (PresetManager.cpp:303); check at preset_test.cpp:147.
7. GUI snapshot not a CTest test (CMakeLists.txt:333); PNGs not compared.
8. Additions OFF: only YAM->none tested (engine_test.cc:717-732).
9. Voice-output test can skip silently (plugin_host_test.cpp:160 if on param found by name); only voice 1.
10. YAM tests weak (rms>0.01, pitch within 6 Hz of 220, engine_test.cc:751).
Ranked missing tests: (1) verify Seq/Arp-step modulation vs hardware/firmware emulation for 081-127; (2) second render pass: default routing, additions ON/OFF, pinned settings; (3) renders with playing transport, loop/jump, arp/pattern on; (4) old-build state load; (5) fix tautological seq test + malformed .SEQ/.PRO; (6) temp settings file for preset_test/render tool; (7) per-voice/mono-bus output tests, hard fail on missing param, host with fewer channels; (8) fail on non-finite samples and manifest mismatch; (9) 44.1/96k, odd block sizes; (10) snapshot reference images in CTest.
