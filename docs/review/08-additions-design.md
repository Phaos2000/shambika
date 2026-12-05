# Reviewer 8: ADDITIONS page design (2026-11-28)
Key: step 8 stores the additions switch only per user (eureka.settings), not in getStateInformation (PluginProcessor.cpp ~94, ~399): projects sound different on another machine. Bug regardless of page.
OpenMPT: compatibility flags are stored per module file, set on load from the source tracker; flags belong to the song.
Recommendations:
1. Flags in instance state + multi files; per-user setting only the default for new/Init instances; old states without flags get the user's current setting.
2. Keep stored values, ignore while off; show "(off)"; never clamp.
3. Parameter IDs/ranges never change; flags are not host params; on change call updateHostDisplay(withNonParameterStateChanged).
4. Never change bus layout; separate outputs off = voices to main mix (directMask already does).
5. Colours off the list; per-user OPTIONS setting.
6. Mod display separate, view-only.
Code: atomic<uint32_t> bitmask with AdditionId enum; save flags by name; kStateVersion 4; Engine::SetAdditions(mask); split pan vs pan-mod in pan_cv (engine.cc ~456); voice_card set_yam(bool); editor isAddition -> optional<AdditionId>; delete additionMark/GOLD; OPTIONS row 3 opens page; PresetManager reads/writes multi flags; tests for flag round-trip; README.
Edge: voice-mode/unison/routing flag change releases sounding notes first (SetVoiceMode with held notes unverified - test); pan glides; Poly with modes off plays per part, shows "poly (off)"; allVoicesOnPart1 per-user (PluginProcessor.cpp 42-61) should become per-multi.
Discoverability: OPTIONS summary "HARDWARE"/"ALL ON"/"5/7"; status-line hint on focus; greying; README list; notice naming the row when a loaded patch uses a disabled addition.
