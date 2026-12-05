# ADDITIONS page (draft design, for review)

Replaces the step 8 single "additions ON / OFF (HW)" row and the gold cross on each control.
Idea from the user: like OpenMPT's per-module compatibility settings, one central list.

## Behaviour
- OPTIONS gets an ADDITIONS row that opens a popup page on the same grid as the OPTIONS popup.
- One row per addition, each ON/OFF:
  pan, pan modulation, cross-card voice modes (Poly/Cyclic), unison 1-6, YAM shapes,
  voice routing switch (ALL ON 1), separate outputs, colours, later 4P pole-mix modes (4PM, from the filter phase).
- Two buttons: HARDWARE ONLY (all off) and ALL ON.
- The gold cross on each control is removed (user decision Q41): the page is the one place that lists additions.
- An addition switched off hides or disables its control and makes the engine behave as hardware
  (e.g. YAM shapes render silence today in step 8; pan centred; Poly/Cyclic fall back to Per part).

## Open design points (reviewers: attack these)
1. Where the state lives: per-user setting (as step 8 does now) or saved with each multi/preset
   (so a patch made with YAM shapes recalls them)? Or both: per-multi flags, per-user default for new instances.
2. What a disabled addition does to stored values: keep the value but ignore it, or clamp/reset it?
   E.g. a patch using a YAM shape loaded with YAM off; a multi in Poly mode loaded with voice modes off.
3. DAW automation: parameters of a disabled addition stay in the host parameter list (stable IDs) but do nothing?
4. Separate outputs: switching off changes the bus layout; hosts may not allow that at runtime.
5. Colours are cosmetic; does it belong in this list at all?
6. Later: a modulation display (show mod destinations moving / linked) is a separate feature with its own marker.
