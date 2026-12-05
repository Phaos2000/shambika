# Reviewer 5: real-time safety (2026-11-28)
1. BUG HIGH: audio thread hang in YAM oscillator: yam_oscillator.cc:86-96 CALCULATE_DIVISION_FACTOR loops forever when divisor 0 (while div_table_index<128 <<=1). Called from RenderPolyBlepPwm:142, Saw:186, CSaw:227 with phase_increment_.integral. Integral reaches 0 after >=14 halvings in voice_card.cc RenderOscillators (~390-430): very low note + range -36 + negative pitch mod/bend. Only YAM (additions on). Fix: clamp divisor >=1 or clamp pitch/increment.
2. BUG (preview): yam_oscillator.cc:319 `parameter_ <<= 1` mutates member; harmless in voice (reset each block) but preview.cc RenderOscillatorPreview calls set_parameter once + Render ~70x -> overflows to 0, fmfb preview shows sine. Fix: local copy.
3. NIT: vectors left/right/voiceScratch resized in processBlock if host exceeds announced block (PluginProcessor.cpp:265-270).
4. NIT: additions atomic read several times per block; one-block disagreement.
5. NIT: preset/multi load applied param by param; one block may mix old/new.
6. NIT: voice leaving own output drops resampler tail (click).
OK: per-thread RNG; editor atomics only; OPTIONS setters on message thread; prepareToPlay resets; note sink reset; resampler 44.1-192k; zero blocks; clock divider nonzero; seq/arp index clamped; ScopedNoDenormals; no strings/locks/logs/exceptions in processBlock; bus views no alloc.
