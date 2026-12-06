# Phase 2 decisions (from the Review window, tab Eureka)

- Q19 (missing original features): add ragas/microtuning, NRPN, groove and latch after the cleanup; leave out the CC map (all parameters are already exposed to the host).
- Q21 (colour wheel and random palettes): take, adapted to the pixel faceplate.
- Q11 (phase 2 plan approval): dismissed by the user without an answer; phase 2 not approved. (2026-12-06: done, phase 2 shipped; see D:\000 software projects\eureka-vst\work\audit-20261205\LOOSE_ENDS.md and D:\000 software projects\eureka-vst\docs\AUDIT_REFINE_20261205.md)
- Q18 (Ambika SVF filter): commission a schematic-based model later, as its own phase after the cleanup.
- Q17 (VCA response): researched. On the SVF card the firmware pin is tied to ground, so it applies the correction table; that table cancels the SSM2164's exponential curve, so the card's overall loudness response is meant to be linear. The 4-pole and SMR-4 cards use linear VCAs and no table. Our linear response therefore matches both; no change. Possible later refinement: model the SSM2164 curve plus the table exactly, to reproduce any small mismatch between them. Sources: https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/technotes/ , voicecard\voicecard.cc lines 45-69.
- Q16 (arpeggio start after restart): hardware behaviour (starts on the second held note).
- Q15 (default routing): hardware default (part 1 = voices 1,3,5 on channel 1; part 2 = voices 2,4,6 on channel 2), with an options-menu setting to switch back to the current all-six-on-part-1 default.
- Q14 (voice modes): keep the extra modes (Cyclic/Poly across all six cards, Unison 1-6), but label each one in the interface and README as not on the hardware.
- Q12 (Ripples): left out for now. Research: Ripples (original analog version) is a Mutable Instruments module by Emilie Gillet. Gillet stated it uses the same filter core as the Ambika 4P card and the Shruthi 4-Pole Mission board (SSM2164/V2164 + LM13700), minus the pole mixing; the 4P exposes only the 4-pole low-pass output. Milkman's code is Tyler Coy's software circuit model of Ripples from VCV Rack's Audible Instruments, not Milkman's own design. Open: how closely Coy's model matches the hardware, and whether the 4P board's component values and resonance/cutoff scaling match Ripples (to be checked against a readable 4P schematic). Sources: https://synth-diy.org/pipermail/synth-diy/2013-November/103875.html , https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/ , https://mutable-instruments.net/modules/ripples1
- Q22 (pan, and all non-hardware additions generally): keep pan. Mark every addition not on the hardware (pan, extra voice modes, colour wheel, routing switch etc.) with one small symbol instead of text, and add a menu option that switches all these additions on or off together (off = hardware-only behaviour).
- Q23 (YAM): keep. Take Milkman's 7 YAM oscillator shapes (added after the 38 stock shapes) and add YAM's velocity and key tracking to filter cutoff from the YAM source; mark as not on hardware.

## Filter models (Review answers, 2026-11-28)

- Q37 oversampling for 4P/SMR4: measure CPU first (1x/2x/4x per voice), then decide.
- Q36 SMR4: expose the hardware 2-pole jumper as an option (hardware feature, not an addition).
- Q35 4P: LP4 by default (hardware); also offer the Shruthi 4-Pole Mission 15 pole-mix modes and 4 flavours as a marked addition (off with additions OFF).
- Q33 no hardware: verify against published material only (MI ambika_filters.mp3 demo, forum/YouTube recordings, any published frequency-response plots); the filter build phase starts by collecting these.
- Q34/Q38 card selection: per voice (as hardware), plus a "set all voices" button; card per voice saved with the multi.
- Q40/Q41 additions: central ADDITIONS page in OPTIONS (per-addition ON/OFF, HARDWARE ONLY, ALL ON), gold cross on controls dropped. Draft: docs\ADDITIONS_PAGE_DESIGN.md. Modulation display is a separate later feature.

## After the phase 2 review (Review answers, 2026-11-28)

- Q45 order: phase 3a first (fix bugs 1-8 and parity items 9-15 from docs\review\SUMMARY.md, tests first), then the ADDITIONS page with per-project flags, then themes.
- Q46 Output gain knob: keep as a listed addition; with it off the gain is 0 dB.

## Themes (Review answers, 2026-11-28)

- Q49 hardware theme size: fit to window, keeping the panel proportions.
- Q50 hardware theme screen: the plug-in's own pages drawn in LCD style first; exact firmware pages later.
- Q51 theme choice: per-user setting only (not saved with projects).
- Q47 hardware theme default screen colour: yellow-green on black (stock Ambika LCD); Optrex green, blue and black/white also selectable.
- Q48 old vector GUI: keep as a theme inside the one plug-in, ported to the parity parameters; the second VST3 build goes away.

- Q63: no panel photo available; the themes build researches published photos of the Ambika front panel to get the printed legends right (record sources in the TECH-WIKI front-panel note).
- Q61: no strict 8-knob replica theme; all parameters stay exposed. The general GUI theme takes the black plastic/acrylic hardware panel as its visual reference. The strict replica is reference only.
- Q62: user could not see the glare in the mockup (drawn by script; may not render in the built-in preview). Themes build: keep glare subtle and check it renders; show it to the user in the built plug-in.
- Q57: all five LCD colours stay selectable (yellow-green default, Optrex green, blue, black/white, OLED yellow). Optrex green gets the same dark bezel as the others, no white frame (fixed in mockups/themes/lcd.js).
- Q64/Q65: the page and switch for features not on the hardware is named EXTRAS and has its own key (replaces the name "additions" in the UI).

- M14 (2026-11-28): glare too strong; reduced to about a third in mockups/themes/lcd.js gloss(); the plug-in uses this lower level.

- Q66 (2026-11-28): scope = VIEW key beside DATA encoder, preview drawn in the LCD dots, tap latches / hold peeks, off by default; declared non-hardware exception. No floating window.
- Q68 (2026-11-28): EXTRAS switch and voices option (allOnPart1Setting) become host parameters.
- Q67 (2026-11-28): page keys take over knob rows 0-2 only (PART row, part keys, LCD, page/program keys fixed); add SEQ key; PRESETS list window (declared exception); OPTIONS popup (non-hardware, includes theme row); shared page model reused by every theme.
- Q70 (2026-11-28): filter build goes first, before the EXTRAS code and the themes build.
- Q73 (2026-11-28): filter whistle pitch at full resonance: keep circuit behaviour by default; correction offered as an EXTRAS switch, off by default.
- Q75 (2026-11-28): filter cards: the three official Mutable Instruments cards only (SVF, 4P with 4PM modes, SMR4); no third-party ladder or Polivoks cards.
- Q74 (2026-11-28, closes Q37): filter oversampling 2x by default; 4x as a quality setting in OPTIONS.
- Themes-mockups session, 2026-11-28 (user, typed there): plug-in renamed "Shambika"; logo = eight-petalled lotus (mockups\themes\sprites\logo.png); host plug-in ID kept unless the user says otherwise; credit Eureka and Mutable Instruments Ambika. Rename includes the pixel faceplate logo, CMakeLists company name/bundle ID (lines 201-202), and adding LICENSE plus GPL v3 dated modification notices.
- Same: hardware sprite theme has three fixed sizes 1x/1.5x/2x (window snaps); Q49 free fit does not apply to it. Mockups committed 814e8e8.
- Same: order after filters: EXTRAS, themes build (with the Shambika rename and licence housekeeping), then one general audit (bugs, parity, CPU, the three sizes, functionality), then build and ship. Shipping (push/release) still needs a typed yes in the parent chat.
- 2026-11-28 (typed in parent chat): vendor/company name is "Phaos". Themes build sets CMakeLists COMPANY_NAME to Phaos and bundle ID to com.phaos.shambika (replacing Tootable Instruments / com.tootableinstruments.eureka, lines 201-202); host plug-in ID unchanged.
- Q79-Q81 cutoff pitch: keep the schematic value (Q81 dismissed, default kept). The +3 semitone figure for SVF/4P is a simulation estimate only.

## Copy, paste, swap and undo (audit item 33, approved 2026-12-06: match the hardware)
- Follows controller/storage.h Copy/Paste/Swap and storage.cc Snapshot/PreviousVersion/NextVersion: one clipboard plus one previous clipboard per object type (PATCH, SEQUENCE, PROGRAM, MULTI), one version history per part and object (one for the multi). Paste, swap, INIT and loading over unsaved changes store a version first. VERSIONS keys: COPY | SWAP | PASTE | << | >> | KEEP, on the library page in both themes.
- Declared differences: clipboard and versions last as long as the plug-in instance (the hardware keeps them on the SD card); no shift (hold S8) shortcuts on the editing pages; no EXIT key, because the keys sit on the library page instead of a separate VERSIONS page; the object follows the library's type filter (ALL = PROGRAM, the hardware default); << enters the version history and steps back in one press (the hardware's page entry takes a snapshot first, then << steps back).
