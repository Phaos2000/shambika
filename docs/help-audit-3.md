# Help audit 3 (2026-12-06)

Third, systematic pass over plugin/resources/help/help.txt. Unlike the first two
read-throughs, Help was split into atomic claims (every number, range, default,
label in each theme, gesture, menu path and behaviour), and each claim was traced
to the code line that proves it. Where it mattered the behaviour was run, not
read: small harnesses linked to libambika_engine.a (and to the ui_test objects
for the library and clipboard) measured envelope times, LFO rates, modulation
maths, voice allocation, arpeggiator directions, latch, groove, program/bank
handling and NRPN. A reverse sweep listed every parameter, control, menu item,
list value and EXTRA in both themes and checked Help covers it, and the Ambika
manual was decided item by item (KEPT / TRANSLATED / NOT-ON-PLUGIN / MISSING).

## Totals

| Area | Claims | OK | IMPRECISE | WRONG | MISSING | UNVERIFIABLE | Run |
|---|---|---|---|---|---|---|---|
| Panel, editing, OPTIONS, EXTRAS, not on the plug-in | 105 | 79 | 23 | 2 | 0 | 1 | 8 |
| Oscillators, mixer, filter | 77 | 63 | 9 | 1 | 1 | 3 | 35 |
| Envelopes, LFOs, modulation, part setup | 88 | 78 | 8 | 2 | 0 | 0 | 29 |
| Sequencer, clock, MIDI | 73 | 65 | 6 | 2 | 0 | 0 | 23 |
| Multi page, library | 80 | 58 | 22 | 0 | 0 | 0 | 19 |
| **Total** | **423** | **343** | **68** | **7** | **1** | **4** | **114** |

Manual items found MISSING from Help: 18 (3 + 2 + 5 + 4 + 4), all added.
Reverse sweep: 3 visible things in the panel area and several in the other areas
that Help did not explain, all added.

The seven WRONG claims: the S1 to S8 "knobs" (they are switches); the LFO RATE
wheel pause between synced and free rates (the views never cross modes); vowel's
"14 vowels and 2 consonants" (9 formant sets, from the manual); voice LFOs
drifting apart (they run in step in Shambika); the depth recipe using wheel2 for
the mod wheel; the 20677-step longest cycle (29, 31, 32 = 28768 with lengths up to
32, the manual's error); song position "as on the hardware" (the firmware has none).

## What was changed

- help.txt: 80 edits, all listed with old and new text in the area reports below.
- Extras.cpp: the PAN, VOICING, GLOBAL UNISON, VOICE LAYOUT, 4P MODES and LEVEL
  MATCH descriptions (shown in EXTRAS and in Help) corrected: PAN off still lets
  a PAN MOD slot move a voice; LEVEL MATCH also raises 4P self-oscillation;
  "voice cards" jargon replaced by "voices".
- "EXTRAS > ROUTING" read "EXTRAS > VOICE LAYOUT" in both themes (the switch's
  real name).
- Two stale code comments (YAM shapes off; the default voice layout).
- Pictures regenerated in both themes: byte-identical to the committed ones (no
  layout change), callout numbers unchanged.

## Left as code issues (behaviour, not Help text; Help now describes what happens)

- MODE keys stay active on the 4P card although it ignores them.
- Voice LFOs have no per-voice drift (the hardware's drift is analog).
- VERSIONS acts on the TYPE filter's type, so a load stored under another type
  needs TYPE set to it for <<; a multi load on a fresh instance stores no version;
  the MULTI version does not hold OUT GAIN; TO PART stores no version.
- An inverted key range is drawn as one key (panel) or not at all (pixel); the
  panel draws range bars for two parts only.
- The panel lights no step knob for steps 17 to 32 (the pixel theme does).
- CC124 to CC127 are dropped; VST3 cannot carry MIDI clock (a format limit).
- Host parameter names differ from panel labels (Portamento / GLIDE, Crossmod /
  XMOD, 4P Mode / POLE MIX); the host shows "env~lfo" for the TRIG value.
- On the 4P with 4P MODES on and the notch pole mix, MODE HP vs LP differs
  slightly (0.006); every other case is bit-identical.
- ClampPatchByte clamps a negative byte to the maximum (low priority).

## Not verifiable in the cloud

Whether hosts pass F1, Space and Tab to the plug-in; Cmd-click on a Mac; the size
strike-through (depends on the screen); AU MIDI clock pass-through and a real
standalone MIDI clock input; realtime program loading in a VST3 host (the Linux
host test cannot load the bundle; the offline path was checked instead).

## Tests after the changes (Linux, xvfb)

All 50 ctest tests pass (engine, preset, VST3 host, knob feel, every UI and
editor_snapshot test incl. ambika_ui_help), plus ui_test --release-interactions
(0 failures), --clipboard (69 checks) and preset_test with AMBIKA_AUDIT=1.

---

The five area reports follow: claims table with evidence (path:line, READ or
RUN, verdict), reverse sweep, manual table, fixes, code issues.


## Help audit 3: panel-ui

Area: topics WELCOME, THE PANEL, EXTRAS (with %EXTRAS% text from Extras.cpp), OPTIONS, NOT ON THE PLUG-IN; InfoOverlay navigation; logo clicks.
Help file: `plugin/resources/help/help.txt` (line numbers below are help.txt lines). Source paths are relative to `plugin/`.
RUN harnesses: `<scratch>/panel-ui-scratch/` (`level_match.cc`, `whistle.cc`, `pan.cc` linked to `build/libambika_engine.a` with the ambika_engine_test flags in `flags.txt`; `wheel.cc` compiles `source/KnobFeel.h` against a 10-line juce stub in `fakejuce/`).

### Claims table

| # | Help line (short) | claim | evidence path:line | READ/RUN | verdict | note |
|---|---|---|---|---|---|---|
| 1 | WELCOME l.17 | six-voice hybrid plug-in based on the Ambika | engine/engine.h kNumVoices; PluginProcessor | READ | OK | |
| 2 | l.19 | 2 digital osc, sub or click, noise, fuzz, crush, card filter + VCA | common/patch.h:246-262 | READ | OK | |
| 3 | l.19 | 3 env, 3 part LFOs, 1 voice LFO, 14 slots, 4 modifiers, arp, pattern, 2 sequences | common/patch.h:240-241 | READ | OK | |
| 4 | l.21 | "where the hardware has **knobs S1 to S8** and an encoder" | manual.md:96-106 (S1-S8 are switches; knobs are P) | READ | WRONG | S1-S8 are switches |
| 5 | l.21 | hardware-only topics left out, see NOT ON THE PLUG-IN | help.txt:346 | READ | OK | |
| 6 | l.24 | topic list on the left, click picks | source/InfoOverlay.cpp:533-544 | READ | OK | all 16 topics fit (346 px / 13 px pixel; 32-char titles panel) |
| 7 | l.24 | scroll: wheel, bar, Up/Down, PgUp/PgDn/Space, Home/End | InfoOverlay.cpp:770-830 | READ | OK | wheel = 3 lines/notch; bar track click pages 3/4 |
| 8 | l.25 | Left/Right, Tab/Shift-Tab change topic | InfoOverlay.cpp:833-836 | READ | OK | Help mode only (ignored in ABOUT) |
| 9 | l.25 | Escape, CLOSE, F1 close help | InfoOverlay.cpp:505-514, 823-824 | READ | OK | |
| 10 | l.26 | F1 opens help from anywhere | HardwarePanelView.cpp:4734-4738; PixelFaceplateView.cpp:4238-4241 | READ | OK | first key test in both views; host may eat F1 (unverifiable) |
| 11 | l.26 | the logo opens ABOUT | HardwarePanelView.cpp:1793-1814; PixelFaceplateView.cpp:1157 | READ | OK | |
| 12 | l.27 | circled numbers match the text | tools/help_shots.py:20-61 | READ | OK | overview panel 1-9, pixel 1-10 match bullets |
| 13 | l.30 | voice = mono generator, six | engine.h | READ | OK | |
| 14 | l.32 | part: own sound/arp/seq, one channel or omni, key range | engine.h:50-58 | READ | OK | |
| 15 | l.34 | program = patch + part settings + sequences + arp | PresetManager.cpp captureValues | READ | OK | |
| 16 | l.34 | multi = 6 programs + voice/channel/key setup + clock + EXTRAS | PresetManager.cpp:374-392 | READ | IMPRECISE | also each voice's output (MIX/OWN) and filter card / POLE MIX / FLAVOUR, and the voice layout option |
| 17 | PANEL (1) | PART: part being edited; every page shows it | HardwarePanelView.cpp:1754-1789; PixelFaceplateView.cpp:1178-1186 | READ | OK | panel LEDs (lit = edited, flashing = playing) not explained, see sweep |
| 18 | panel (2) | display: part, program, last control + value | HardwarePanelView.cpp:1583-1632 | READ | OK | also page name and a `*` for unsaved changes (not explained) |
| 19 | pixel (2) | left: last control + neighbours; right: program name + tags | PixelFaceplateView.cpp:1158-1170, 1249-1312 | READ | OK | right shows `*` too, and messages (toasts) |
| 20 | panel (3) | logo click: ABOUT | HardwarePanelView.cpp:1812 | READ | OK | |
| 21 | panel (3) | Shift-click: display becomes a scope of the section touched last; again: back | HardwarePanelView.cpp:1805-1806, 1645-1700 | READ | OK | osc1/osc2/filter/env/lfo/voice lfo, else the mix |
| 22 | panel (3) | Ctrl-click (Cmd on Mac): pixel theme | HardwarePanelView.cpp:1807-1811; PluginEditor.cpp:46 | READ | OK | `isCommandDown` = Ctrl on Win/Linux, Cmd on Mac |
| 23 | pixel (3) | logo opens ABOUT (only) | PixelFaceplateView.cpp:1157 | READ | OK | |
| 24 | (4) | SETUP: OPTIONS and EXTRAS | HardwarePanelView.cpp:1865-1878; PixelFaceplateView.cpp:1220-1237 | READ | OK | |
| 25 | (5) | the page | | READ | OK | |
| 26 | panel (6) | PART SETUP labels VOICING..SPREAD | HardwarePanelView.cpp:1822-1832 | READ | OK | |
| 27 | pixel (6) | PART row | PixelFaceplateView.cpp:1475-1478 | READ | IMPRECISE | on the SYNTH page only (drawSynthPage); labels VOICE, LEG, OCT |
| 28 | panel (7) | PAGE: SYNTH, MOD, SEQ (again: PATT), MULTI | HardwarePanelView.cpp:1844-1862, 1100, 1124-1128, 562-573 | READ | OK | |
| 29 | pixel (7) | PAGE: SYNTH, MOD, SEQ, MULTI, PRESET | PageModel.cpp:20-26 | READ | OK | |
| 30 | panel (8) | PREV/NEXT: previous/next program **in the preset folder** | HardwarePanelView.cpp:2026-2047; PresetManager.cpp:415-433, 2112-2132 | READ | IMPRECISE | steps every program of scan(): built-in (ROM) + folder, in name order, wrapping |
| 31 | panel (8) | wheel **over the box** does the same | HardwarePanelView.cpp:4615-4619, 1881-1887 | READ | IMPRECISE | only PREV and NEXT carry section "program"; the name window (programStatus, 1925) is never drawn |
| 32 | panel (8) | LIBRARY opens the library, SAVE saves | HardwarePanelView.cpp:1889-1896 | READ | OK | Shift-click = save as (LIBRARY > Saving says so) |
| 33 | pixel (8) | < > previous/next program in the folder | PixelFaceplateView.cpp:4481-4495 | READ | IMPRECISE | as #30 |
| 34 | pixel (8) | SAVE, INIT (part or all parts) | PixelFaceplateView.cpp:1212-1215, 3234-3241 | READ | OK | |
| 35 | panel (9) | OUT: GAIN, -24..+12 dB | PluginParameters.cpp:203-206; HardwarePanelView.cpp:2229-2230 | READ | IMPRECISE | range OK; knob is on the SYNTH page only (synthPage), not on every page |
| 36 | (9) | works with EXTRAS > OUT GAIN on; off = 0 dB | PluginProcessor.cpp:886-887, 1126 | READ | OK | |
| 37 | pixel (9) | OUT knob | PixelFaceplateView.cpp:1240-1243 | READ | OK | in the header, every page |
| 38 | pixel (10) | SCOPE of section touched last, named right of strip | PixelFaceplateView.cpp:1480-1486 | READ | IMPRECISE | SYNTH page only |
| 39 | Editing l.59 | drag a knob up or down | HardwarePanelView.cpp:4470-4483; PixelFaceplateView.cpp:4047-4051 | READ | OK | |
| 40 | l.59 | Shift: fine steps | KnobFeel.h:98-99 | RUN | IMPRECISE | only knobs with >18 values (and LFO free rates); 16-value knob: 208 px with or without Shift; 128-value: 253 px -> 1249 px |
| 41 | l.60 | wheel: about 1/32 of range per notch | KnobFeel.h:155-162 | RUN | IMPRECISE | true for >18 values (cutoff 4, reso 2, OUT 11 steps); knobs with <=18 values, RANGE and lists: 1 step (FILTER MODE: 1 step = half its range) |
| 42 | l.60 | Shift + wheel: one step | KnobFeel.h:157 | RUN | OK | |
| 43 | l.60 | LFO RATE: wheel stops at the synced/free border; pause, then go on | HardwarePanelView.cpp:3667-3670, 4660-4663; PixelFaceplateView.cpp:754-762, 803-811 | RUN+READ | WRONG | both themes limit the knob, wheel and drag to the current mode (M91); crossing needs the SYNC key. The pause rule (KnobFeel.h:177-183) exists but no view reaches it |
| 44 | l.61 | double-click knob or bar: default | HardwarePanelView.cpp:4554-4576; PixelFaceplateView.cpp:4140-4155 | READ | OK | panel SYNC rate resets inside its mode |
| 45 | l.62 | list: click to pick, or wheel | HardwarePanelView.cpp:4655-4656; PixelFaceplateView.cpp:2683-2693 | READ | OK | one entry per notch |
| 46 | l.62 | long lists open on groups (osc/LFO shapes, sources, destinations) | PageModel.cpp:122-138; HardwarePanelView.cpp:5108-5116, 5032-5039 | READ | OK | voice LFO shape (4 values) is flat |
| 47 | l.62 | open list: Up/Down move, Enter picks, Escape closes | HardwarePanelView.cpp:4866-4904; PixelFaceplateView.cpp:4298-4330 | READ | IMPRECISE | on the groups level Enter/Right opens the group, Left goes back; panel also PgUp/PgDn |
| 48 | l.63 | row of lit keys = choice | | READ | OK | wheel ignored |
| 49 | panel l.64 | number cell: drag, wheel, up/down arrows, double-click default | HardwarePanelView.cpp:1440-1462, 4322-4336, 4557 | READ | OK | arrows repeat when held; double-click on the number, not the arrows |
| 50 | panel l.65 | arrows move a frame | HardwarePanelView.cpp:4911-4914, 4980-5014 | READ | OK | |
| 51 | panel l.65 | + and - step the framed value | HardwarePanelView.cpp:4915-4927 | READ | OK | `=` also steps up |
| 52 | panel l.65 | Enter presses the framed key | HardwarePanelView.cpp:4928-4940 | READ | OK | |
| 53 | panel l.65 | 1 to 6 choose the part | HardwarePanelView.cpp:4941-4948 | READ | OK | |
| 54 | l.66 | encoder and shortcut keys not needed | | READ | OK | |
| 55 | EXTRAS (1) | HARDWARE: every extra off | PluginProcessor.cpp:271-278 | READ | IMPRECISE | also releases BYPASS ALL |
| 56 | (1) | ALL ON: all on | same | READ | IMPRECISE | also releases BYPASS ALL |
| 57 | (1) | BYPASS ALL: hardware sound, switches kept | PluginProcessor.cpp:256-267, 267 | READ | OK | |
| 58 | (1) | SAVE AS DEFAULT: switches + voice layout = start for new instances and INIT ALL | PluginProcessor.cpp:285-294, 369-378; PresetManager.cpp:1573 | READ | OK | BYPASS state saved too |
| 59 | (2) | one switch per extra | HardwarePanelView.cpp:2690-2706; PixelFaceplateView.cpp:2136-2177 | READ | OK | |
| 60 | %EXTRAS% | labels PAN, PAN MOD, VOICING, GLOBAL UNISON, YAM, VOICE LAYOUT, OWN OUTS, OUT GAIN, 4P MODES, RESO TUNE, LEVEL MATCH, SMOOTH LFOS, same in both themes | Extras.cpp:12-47; InfoOverlay.cpp:370-380; HardwarePanelView.cpp:2698; PixelFaceplateView.cpp:2167 | READ | OK | panel draws upper(label) = same text |
| 61 | PAN | "Off: every voice is centred" | voice_card.cc:336, 358 | RUN | IMPRECISE | with PAN off and PAN MOD on, a pan slot still moves the voice (pan.cc: L/R -122 dB) |
| 62 | PAN MOD | modulation moves sound; off: ignored | voice_card.cc:358 | RUN | OK | |
| 63 | VOICING | cyclic/poly across cards; off: own voices, own VOICING | PluginProcessor.cpp:1200-1210 | READ | OK | "voice cards" is jargon (Help says voices) |
| 64 | GLOBAL UNISON | stacks cards per note in cyclic/poly; off: one | PluginProcessor.cpp:1204-1206 | READ | OK | jargon "cards" |
| 65 | YAM | YAM waves + filter velo/key; off: stock fallback, kept | engine.cc:39, 273; PageModel.cpp:15-18 | READ | OK | |
| 66 | VOICE LAYOUT | enables ALL ON 1; off: INIT ALL splits 1/2 | PresetManager.cpp:1588-1613 | READ | OK | "cards", "Parts" capitalised |
| 67 | OWN OUTS | own outputs; off: main mix | PluginProcessor.cpp:1664, 1724 | READ | OK | |
| 68 | OUT GAIN | master volume; off 0 dB | PluginProcessor.cpp:886, 1126 | READ | OK | |
| 69 | 4P MODES | Mission modes on 4P; off: 4-pole LP | ambika_filters.h:1336-1337; engine.cc:304 | READ | IMPRECISE | FLAVOUR is gated too (Help FILTER says so) |
| 70 | RESO TUNE | SMR4 and 4P self-osc tuned to cutoff; off original | ambika_filters.h:545-554 | RUN | OK | whistle.cc: SVF unchanged; 4P 1864->1824 Hz, SMR4 2232->2328 Hz at cutoff 90 |
| 71 | LEVEL MATCH | balances SVF LP and SMR4 levels, reducing peaks | ambika_filters.h:1415-1523 | RUN | IMPRECISE | level_match.cc at reso 63: SVF -2.6 dB, SMR4 +4.0 dB (raised, not reduced), **4P +7.3 dB** (4P MODES off) - the 4P card is not named |
| 72 | SMOOTH LFOS | synced LFOs after the first sweep; off: jump per tick, as hardware | part.cc:622-645; controller/part.cc:600-612 | READ | OK | firmware divides by zero for later LFOs; engine copies it |
| 73 | EXTRAS l.320 | BYPASS ALL turns all off; all off = hardware | PluginProcessor.cpp:256-265 | READ | OK | |
| 74 | l.320 | switches saved with project and multis | PluginParameters.cpp:208-215; PresetManager.cpp:391, 724-741 | READ | OK | |
| 75 | l.320 | Escape closes the page | HardwarePanelView.cpp:4906-4910; PixelFaceplateView.cpp:4343-4347 | READ | OK | a click outside or the key again also closes |
| 76 | OPTIONS | THEME: PANEL or PIXEL | HardwarePanelView.cpp:2735-2742; PixelFaceplateView.cpp:3301-3305 | READ | OK | |
| 77 | pixel | SIZE 1X 1.5X 2X 3X, too big struck through | PixelFaceplateView.cpp:3306-3322 | READ | OK | a click on a too-big size gives the largest that fits |
| 78 | panel | SIZE 1X 1.5X 2X, too big struck through | HardwarePanelView.cpp:2744-2760, 3496-3497 | READ | OK | |
| 79 | panel | KNOB VALUES on/off | HardwarePanelView.cpp:2762-2770 | READ | OK | |
| 80 | both | OVERSAMPLING/OVERSAMP 2X 4X, saved with project, default for new | PluginProcessor.cpp:309-316, 349, 2005, 2040 | READ | OK | |
| 81 | panel | VOICE LAYOUT SPLIT 1/2 / ALL ON 1 (needs extra), applies now, = INIT > ALL PARTS | HardwarePanelView.cpp:2788-2806; PluginProcessor.cpp:246-254 | READ | IMPRECISE | ALL ON 1 also sets every part to omni (PresetManager.cpp:1612) |
| 82 | pixel | VOICES same, = INIT > INIT ALL PARTS | PixelFaceplateView.cpp:3328-3340, 3241 | READ | IMPRECISE | as #81 |
| 83 | panel | INIT: PART / ALL PARTS | HardwarePanelView.cpp:2808-2834 | READ | IMPRECISE | key reads "PART 1".."PART 6" (the edited part's number) |
| 84 | panel | ALL CARDS and SMR4 JUMPER (4-POLE/2-POLE) | HardwarePanelView.cpp:2836-2880 | READ | OK | |
| 85 | pixel | CARDS and JUMPER | PixelFaceplateView.cpp:3343-3376 | READ | OK | |
| 86 | pixel | COLOURS CHOOSE/DEFAULT | PixelFaceplateView.cpp:3381-3398 | READ | OK | |
| 87 | panel | PRESET FOLDER CHOOSE/DEFAULT, FILES line shows it | HardwarePanelView.cpp:2882-2914 | READ | OK | |
| 88 | pixel | PRESETS CHOOSE/DEFAULT, path at bottom | PixelFaceplateView.cpp:3402-3418, 3426-3431 | READ | OK | |
| 89 | both | PROGRAM RX, saved with project | PluginProcessor.cpp:2006, 2105 | READ | OK | default ON |
| 90 | both | IMPORT AS STOCK/YAM | HardwarePanelView.cpp:2925-2934 | READ | IMPRECISE | also saved with the project (PluginProcessor.cpp:2007, 2106), not said |
| 91 | both | INFO: HELP and ABOUT | HardwarePanelView.cpp:2937-2948; PixelFaceplateView.cpp:3424 | READ | IMPRECISE | panel row is named SHAMBIKA under the INFO heading; pixel caption "info" |
| 92 | l.343 | hardware prefs (MIDI filters and thru, LED, help) do not apply | manual.md:1187-1250 | READ | IMPRECISE | omits snap and auto backup; PROGRAM RX is the plug-in form of the program-change filter |
| 93 | l.343 | Escape closes the panel | HardwarePanelView.cpp:4906; PixelFaceplateView.cpp:4300-4304 | READ | OK | |
| 94 | pixel labels | THEME, SIZE, OVERSAMP, VOICES, CARDS, JUMPER, COLOURS, PRESETS, PROGRAM RX, IMPORT AS, INFO | PixelFaceplateView.cpp:3259 | READ | IMPRECISE (case) | drawn in lower case ("theme", "oversamp"...); spelling matches |
| 95 | NOT ON | SD card, layout | | READ | OK | |
| 96 | NOT ON | firmware updates, emergency, factory reset | | READ | OK | |
| 97 | NOT ON | power, connectors, voicecards | | READ | OK | |
| 98 | NOT ON | no MIDI out/thru/SysEx send | PluginProcessor.h:55; CMakeLists.txt:454 | READ | OK | |
| 99 | NOT ON | SysEx not received; load .syx | PluginProcessor.cpp (no sysex handling) | READ | OK | |
| 100 | NOT ON | startup multi: new instances start from starting programs | PluginProcessor.cpp:369-378 | READ | IMPRECISE | they also take the SAVE AS DEFAULT extras and voice layout (and the oversampling default) |
| 101 | NOT ON | MIDI clock BPM ext | | - | UNVERIFIABLE (other area) | left to the clock auditor |
| 102 | NOT ON | encoder shortcuts S1/S8; shift shortcuts | manual.md:194, 248, 1094, 1103 | READ | OK | |
| 103 | NOT ON | system preferences: see OPTIONS | | READ | OK | |
| 104 | Not yet | performance page (S7) | PageModel.cpp:20-31 | READ | OK | |
| 105 | Not yet | RANDOMIZE | grep: none | READ | OK | |

### Reverse sweep

| Item (theme) | where in code | Help covers? |
|---|---|---|
| PART key LEDs: lit = edited part, flash/orange while its voices play (panel) | HardwarePanelView.cpp:1759-1765 | No (manual LP1-LP6 equivalent). MISSING |
| `*` after the program name = unsaved changes (both) | HardwarePanelView.cpp:1612-1613; PixelFaceplateView.cpp:1158-1159, 1254 | No. MISSING |
| Page name on the idle display (panel), "n of m presets" (pixel library) | HardwarePanelView.cpp:1614-1617; PixelFaceplateView.cpp:1256-1260 | No; minor |
| "EXTRA off" under a greyed knob (panel), greyed knob (pixel) for a control whose EXTRA is off | HardwarePanelView.cpp:1435-1436; PixelFaceplateView.cpp:812-815 | Only per control (OUT, PAN...). MISSING general rule |
| Number-cell arrows repeat when held (panel) | HardwarePanelView.cpp:4322-4336 | No; minor |
| Open list: Right/Enter opens a group, Left back, PgUp/PgDn (panel) | HardwarePanelView.cpp:4871-4890 | Partly (#47) |
| OPTIONS/EXTRAS foot line explains the line under the mouse (panel) | HardwarePanelView.cpp:3930-3946, 3389-3397 | No; minor |
| OPTIONS/EXTRAS close on a click outside or on their key again (both) | HardwarePanelView.cpp:2066-2080, 570-571; PixelFaceplateView.cpp:1223-1235, 2125 | Only Escape |
| EXTRAS strip summary HARDWARE / ALL ON / "n OF 12" (pixel) | PixelFaceplateView.cpp:2124-2127; PageModel.cpp:140-151 | No. MISSING (pixel) |
| EXTRAS description box (pixel), lcdNote in the foot (panel) | PixelFaceplateView.cpp:2214-2236; HardwarePanelView.cpp:2702 | No; minor |
| EXTRAS "SET ALL" row name and "ADDITIONS" heading (panel) | HardwarePanelView.cpp:2675-2689 | (1) names the four keys, not the row; fine |
| OPTIONS headings VIEW / SOUND / FILES / INFO (panel) | HardwarePanelView.cpp:2733, 2774, 2883, 2940 | FILES yes, INFO yes (row is SHAMBIKA, #91) |
| OPTIONS INIT key "PART n" (panel) | HardwarePanelView.cpp:2813 | Named PART (#83) |
| SAVE Shift-click = save as (both) | HardwarePanelView.cpp:1894-1896; PixelFaceplateView.cpp:1212 | Yes (LIBRARY > Saving) |
| SYNC key on LFO RATE limits wheel/drag (both) | see #43 | ENVELOPES (3) names SYNC; Editing values contradicts it |
| InfoOverlay HELP / ABOUT keys at the top, hint "WHEEL / ARROWS SCROLL ESC CLOSES", track click pages | InfoOverlay.cpp:503-525, 780-785 | CLOSE only; fine |
| F1 while ABOUT is shown closes it (does not switch to HELP) | InfoOverlay.cpp:823 | Minor |
| Dead UI code: DATA encoder control ("data" label never set), VIEW peek (viewPressTime never set), programStatus never called, pixel LFO border tick unreachable | HardwarePanelView.cpp:4339, 4499, 1925; PixelFaceplateView.cpp:868-874 | Not visible; code note |

### Manual table

| Manual item | Verdict | Help place / note |
|---|---|---|
| Overview: 6-voice poly, 6 monos, in between | KEPT | WELCOME |
| Hybrid: analog filter + wavetables, FM, phase modulation | KEPT | WELCOME |
| 6 voices with individual outputs | TRANSLATED | PARTS (2) OWN + EXTRAS OWN OUTS |
| 2 osc, 36 algorithms; sub/transient; overdrive, crush | KEPT | WELCOME, OSCILLATORS, MIXER |
| 4-pole or 2-pole multimode analog filter + VCA | TRANSLATED | FILTER (card models) |
| 3 ADSR, 3 part LFOs, 1 voice LFO; 14 slots, 4 modifiers; arp, note seq, 2 step seqs | KEPT | WELCOME |
| Flexible voice mapping | KEPT | WELCOME, PARTS |
| SD storage with undo history | TRANSLATED | LIBRARY, VERSIONS; NOT ON (SD) |
| Connections: SD slot | NOT-ON-PLUGIN | NOT ON (Help says) |
| MIDI in | TRANSLATED (implicit, host MIDI) | MIDI |
| MIDI out: thru / sequencer notes / SysEx dumps | NOT-ON-PLUGIN | NOT ON (Help says; producesMidi false) |
| Mix out / individual outs | TRANSLATED | PARTS (2) |
| AC power | NOT-ON-PLUGIN | NOT ON |
| Terminology voice / part / patch / program / multi | KEPT | Words used here (#16 multi imprecise) |
| LCD shows 8 parameters of the page | TRANSLATED | panel (2) display; pixel (2) left display shows the section's controls |
| Encoder E | TRANSLATED | Editing values l.66 + panel keyboard |
| Page LEDs L1-L8 | TRANSLATED | page keys have LEDs; not described (minor) |
| Switches S1-S8 | TRANSLATED | PAGE keys; but WELCOME calls S1-S8 knobs (#4) |
| Part/voice LEDs LP1-LP6 | MISSING | panel PART LEDs do this; Help silent (fix F8) |
| Status LED LS (LFO rate / beats) | NOT-ON-PLUGIN | Help silent; harmless |
| Editing: pages by switch, S5/S6/S7 table | TRANSLATED | PAGE keys; S7 under Not yet |
| Knob turn shows the long name for a while | TRANSLATED | panel (2) / pixel (2) |
| Press S1 again for the mixer page | TRANSLATED | only SEQ has a second page (panel), Help says so |
| Encoder: scroll params, click to edit, fine-tune after a knob | TRANSLATED | panel keyboard frame and +/-; wheel with Shift |
| S8 + encoder = steps of 8 | NOT-ON-PLUGIN | NOT ON (encoder shortcuts) |
| System prefs inpt filter (SysEx, program, NRPN, CC) | TRANSLATED / NOT-ON | PROGRAM RX = program filter (say so, F16); SysEx not received (NOT ON); NRPN always on; CC editing "Not yet" |
| outp mode thru/sequencer/controllr/full | NOT-ON-PLUGIN | OPTIONS l.343 + NOT ON |
| help (long name display) | NOT-ON-PLUGIN | OPTIONS l.343 |
| snap | MISSING (as not-on) | not named in OPTIONS l.343 (F16) |
| leds | NOT-ON-PLUGIN | OPTIONS l.343 |
| auto backup | MISSING (as not-on) | not named (F16) |
| Save current multi as startup | TRANSLATED | NOT ON l.355 (#100 imprecise) |
| Firmware update via SD, about page version, ports | NOT-ON-PLUGIN | NOT ON; ABOUT shows the plug-in version (InfoOverlay.cpp:640-643), Help says only "credits" |
| Emergency update S8/S7 at power-up | NOT-ON-PLUGIN | NOT ON |
| Factory reset (S1 at power-up) | NOT-ON-PLUGIN | NOT ON |
| SysEx sending ("send" in the library, manual 1123-1129) | NOT-ON-PLUGIN | NOT ON l.353 |
| Memory card layout, backups (.PA~), clipboard/history files | NOT-ON-PLUGIN | NOT ON l.350 |
| RIFF file format | TRANSLATED | LIBRARY > Ambika files (import) |
| "as on the hardware" checks in area | - | SMOOTH LFOS hardware step: matches firmware controller/part.cc:600-612 (READ). VOICING off "as on the hardware": per-part voicing (PluginProcessor.cpp:1202). |

### Proposed fixes (old -> new, ready to paste)

F1 (WRONG, WELCOME l.21)
- old: `This help is the Ambika manual rewritten for the plug-in: where the hardware has knobs S1 to S8 and an encoder, you click, drag and use the mouse wheel.`
- new: `This help is the Ambika manual rewritten for the plug-in: where the hardware has eight knobs, the switches S1 to S8 and an encoder, you click, drag and use the mouse wheel.`

F2 (IMPRECISE, Words l.34)
- old: `... A multi is all six programs plus the voice, channel and key range setup, the clock and the EXTRAS switches: the whole instrument.`
- new: `... A multi is all six programs plus the voice setup (the part, output and filter card of each voice), the channels and key ranges, the clock and the EXTRAS switches: the whole instrument.`

F3 (WRONG + IMPRECISE, Editing values l.60)
- old: `- The mouse wheel steps any value under the pointer: about a thirty-second of its range per notch, or one step with Shift. On an LFO RATE it stops at the border between synced and free rates; pause, then go on.`
- new: `- The mouse wheel steps any value under the pointer. A knob with many values moves about a thirty-second of its range per notch, or one step with Shift; a knob with few values, and a list, moves one step. An LFO RATE stays within the synced or the free rates: SYNC switches between them.`

F4 (IMPRECISE, l.59)
- old: `- Drag a knob up or down. Hold Shift for fine steps.`
- new: `- Drag a knob up or down. Hold Shift for finer steps on a knob with many values.`

F5 (MISSING, add after l.63)
- `panel| - A greyed control with EXTRA OFF under it belongs to an EXTRA that is off. Turn it on in EXTRAS to use it.`
- `pixel| - A greyed control belongs to an EXTRA that is off. Turn it on in EXTRAS to use it.`

F6 (IMPRECISE, l.62)
- old: `... In an open list Up and Down move, Enter picks, Escape closes.`
- new: `... In an open list Up and Down move, Right or Enter opens a group, Left goes back to the groups, Enter picks, Escape closes.`

F7 (MISSING, (2) both themes)
- panel old: `panel| - (2) The display: the part, its program, and the control you touched last with its value.`
- panel new: `panel| - (2) The display: the part, its program (a * marks unsaved changes), the page, and the control you touched last with its value.`
- pixel old: `pixel| - (2) The displays: on the left the control you touched last and its neighbours; on the right the part's program name and tags.`
- pixel new: `pixel| - (2) The displays: on the left the control you touched last and its neighbours; on the right the part's program name (a * marks unsaved changes) and tags.`

F8 (MISSING, (1) panel)
- old: `- (1) PART: the part you are editing. Every page shows this part's settings.`
- new: `panel| - (1) PART: the part you are editing; its light is on. The light of another part flashes while that part plays. Every page shows the edited part's settings.` and `pixel| - (1) PART: the part you are editing. Every page shows this part's settings.`

F9 (IMPRECISE, page placement)
- `pixel| - (6) PART: voicing, ...` -> `pixel| - (6) PART, on the SYNTH page: voicing, legato, volume, pan, glide, octave, tune and spread.`
- `pixel| - (10) SCOPE: the curve ...` -> `pixel| - (10) SCOPE, on the SYNTH page: the curve of the section you touched last (oscillator, filter, envelope or LFO), named on the right of its strip.`
- `panel| - (9) OUT: GAIN, the master volume, -24 to +12 dB. ...` -> `panel| - (9) OUT, on the SYNTH page: GAIN, the master volume, -24 to +12 dB. It works with EXTRAS > OUT GAIN on; off, the output stays at 0 dB.`

F10 (IMPRECISE, (8) PREV/NEXT)
- panel old: `panel| - (8) PROGRAM: PREV and NEXT load the previous or next program in the preset folder (the mouse wheel over the box does the same), LIBRARY opens the library, SAVE saves.`
- panel new: `panel| - (8) PROGRAM: PREV and NEXT load the previous or next program of the library, in name order, built-in programs included (the mouse wheel over PREV or NEXT does the same). LIBRARY opens the library, SAVE saves.`
- pixel old: `pixel| - (8) PROGRAM: < and > load the previous or next program in the preset folder, SAVE saves, ...`
- pixel new: `pixel| - (8) PROGRAM: < and > load the previous or next program of the library, in name order, built-in programs included. SAVE saves, INIT puts the part (or all parts) back to the starting program.`

F11 (IMPRECISE, EXTRAS (1))
- old: `- (1) HARDWARE turns every extra off; ALL ON turns them all on; BYPASS ALL ...`
- new: `- (1) HARDWARE turns every extra off; ALL ON turns them all on (both also release BYPASS ALL); BYPASS ALL plays like the Ambika but keeps each switch for later; SAVE AS DEFAULT makes the current switches (and the voice layout) the start for new instances and for initialising all parts.`

F12 (MISSING, EXTRAS l.320, closing and pixel strip)
- old: `... The switches are saved with the project and with multis. Escape closes the page.`
- new: `... The switches are saved with the project and with multis. Escape, a click outside the page or the EXTRAS key closes it.`
- add: `pixel| The strip shows HARDWARE, ALL ON, or how many extras are on. The box at the bottom explains the switch you touched last.`
- add: `panel| The line at the top of the page explains the line under the mouse.`

F13 (IMPRECISE, OPTIONS INIT panel)
- old: `panel| - INIT: PART puts the edited part back to the starting program; ALL PARTS starts everything again (see LIBRARY > Saving).`
- new: `panel| - INIT: PART (with the edited part's number) puts that part back to the starting program; ALL PARTS starts everything again (see LIBRARY > Saving).`

F14 (IMPRECISE, VOICE LAYOUT / VOICES)
- panel old: `... Choosing one sets the voices now; it is also what INIT > ALL PARTS gives.`
- panel new: `panel| - VOICE LAYOUT: SPLIT 1/2 (as the hardware) or ALL ON 1 (needs EXTRAS > VOICE LAYOUT; it also sets every part to omni). Choosing one sets the voices now; it is also what INIT > ALL PARTS gives.`
- pixel new: `pixel| - VOICES: SPLIT 1/2 (as the hardware) or ALL ON 1 (needs EXTRAS > VOICE LAYOUT; it also sets every part to omni). Choosing one sets the voices now; it is also what INIT > INIT ALL PARTS gives.`

F15 (IMPRECISE, IMPORT AS)
- old: `- IMPORT AS: STOCK or YAM firmware for Ambika files.`
- new: `- IMPORT AS: STOCK or YAM firmware for Ambika files, saved with the project.`

F16 (IMPRECISE/MISSING, INFO and closing sentence)
- old: `- INFO: HELP (this help) and ABOUT (the credits).`
- new: `panel| - SHAMBIKA, under INFO: HELP (this help) and ABOUT (the version and credits).` and `pixel| - INFO: HELP (this help) and ABOUT (the version and credits).`
- old: `These are the plug-in's own settings. The hardware's system preferences (MIDI filters and thru, LED and help settings) do not apply. Escape closes the panel.`
- new: `These are the plug-in's own settings. The hardware's system preferences (MIDI output and thru, snap, LEDs, help text and auto backup) do not apply; PROGRAM RX takes the place of its program change filter. Escape, a click outside the panel or the OPTIONS key closes it.`

F17 (IMPRECISE, NOT ON l.355)
- old: `- Saving the current multi as the one the unit starts with: new instances start from the starting programs; save a multi, or a default preset in your host.`
- new: `- Saving the current multi as the one the unit starts with: new instances start from the starting programs, with the EXTRAS and voice layout saved by SAVE AS DEFAULT; save a multi, or a default preset in your host.`

### Code issues (need a code change, not a Help edit)

1. %EXTRAS% text comes from `source/Extras.cpp:12-47`. Proposed description strings (plain style, accurate):
   - PAN: `"Stereo position of each part. Off: voices stay centred unless PAN MOD moves them"` (RUN: pan.cc)
   - VOICING: `"Lets notes share the voices of several parts (CYCLIC and POLY). Off: each part plays its own voices with its own VOICING"`
   - GLOBAL UNISON: `"Stacks several voices on each note in CYCLIC and POLY. Off: one voice per note"`
   - VOICE LAYOUT: `"Allows the ALL ON 1 voice layout in OPTIONS. Off: INIT ALL PARTS puts voices 1, 3 and 5 on part 1 and 2, 4 and 6 on part 2"`
   - OWN OUTS: `"Lets each voice play through its own output. Off: every voice goes to the main mix"`
   - 4P MODES: `"4-Pole Mission modes and flavours on 4P cards. Off: 4-pole low-pass"`
   - LEVEL MATCH: `"Evens out the filter cards: lowers the SVF low-pass at high resonance, raises the SMR4, and raises the 4P self-oscillation while 4P MODES is off. Off: original modeled levels"` (RUN: level_match.cc). The FILTER topic (help.txt l.167, "LEVEL MATCH evens out the level of SVF low-pass and SMR4") has the same gap; pass to the filter auditor. Also engine.h:59 comment ("self-oscillation at one level on every card") no longer matches the SVF/SMR4 branches.
2. Wrong EXTRA name in UI text: `HardwarePanelView.cpp:2804` `"enable EXTRAS > ROUTING first"` and `PixelFaceplateView.cpp:3334` `"Turn on EXTRAS > ROUTING ..."` -> `VOICE LAYOUT`.
3. Dead code that suggests features which do not exist: `c->label == "data"` paths (HardwarePanelView.cpp:4339, 4631; no control has that label), VIEW peek (`viewPressTime`, 4499, never set non-zero), `programStatus` (1925, never called), comment at 1791 ("the logo, SIZE, the DATA knob and VIEW"), pixel LFO border tick (PixelFaceplateView.cpp:868-874, feelOf never returns LfoRate while maxIndex>=0) and `knob_feel::wheelTarget`'s pause stop (KnobFeel.h:177-183), unreachable from both views.
4. Pixel OPTIONS captions are drawn lower case (`PixelFaceplateView.cpp:3259`) while Help writes them in capitals like every other label; either accept the Help convention or capitalise them.

### Unverifiable items

- F1, Space, Tab and arrow keys reaching the plug-in: depends on the host's key handling (not testable here).
- Cmd-click on a Mac (no Mac build); reading of `isCommandDown` says OK.
- "A size too big for the screen is struck through": depends on the display; logic read only.
- NOT ON "MIDI clock as BPM ext": belongs to the clock area.

## Help audit, area "sound" (OSCILLATORS, MIXER, FILTER)

Help file: plugin/resources/help/help.txt lines 93-166. Manual: manual.md 251-613.
Harnesses (built against build/libambika_engine.a with the ambika_engine_test flags): <scratch>/sound-scratch/sound_test.cc (main), mode4p.cc, notepitch.cc, sync.cc. Results quoted below as "RUN: ...".
Abbreviations: HPV = plugin/source/HardwarePanelView.cpp, PFV = plugin/source/PixelFaceplateView.cpp, PM = plugin/source/PageModel.{h,cpp}, PP = plugin/source/PluginParameters.cpp, VC = plugin/engine/voice_card.cc, PRM = plugin/engine/parameters.cc, AF = plugin/engine/ambika_filters.h, OSC = voicecard/oscillator.{h,cc}.

### Claims table

| # | Help line (short) | claim | evidence path:line | READ/RUN | verdict | note |
|---|---|---|---|---|---|---|
| O1 | # OSC 1 and OSC 2 | section titles OSC 1 / OSC 2 in both themes | HPV:2142-2147; PFV:1375 | READ | OK | pictures agree |
| O2 | (1) SHAPE | label SHAPE, both themes | HPV:2143; PFV:1376 | READ | OK | |
| O3 | (1) | waveforms change with PARAM (families) | OSC.cc:113-470 | READ | OK | |
| O4 | (2) PARAM | label PARAM, morphs the wave | HPV:2143; PFV:1376 | READ | OK | |
| O5 | (3) RANGE | label RANGE; -24..+24 semitones | PRM:231-232; controller/parameter.cc:372-373 | RUN | OK | RUN: clamp 40->24, -40->-24; +24 = +23.998 st, -24 = -24.02 st, +12 = +11.997 |
| O6 | (4) TUNE | label TUNE; -64..+64 | PRM:233-234 | RUN | OK | RUN: 100 clamps to 64 |
| O7 | (4) | +-64 = half a semitone | VC:466 (pitch += detune, 128/semitone) | RUN | OK | RUN: +64 = +0.498 st, -64 = -0.504 st |
| O8 | Osc 2 starts | RANGE -12, TUNE 12 | PRM:24; controller/part.cc:42 | RUN | OK | RUN: default patch osc2 square/32/-12/12 |
| O9 | Osc 2 starts | slightly detuned octave below | | RUN | OK | RUN: -11.92 st from osc 1 |
| W1 | Names as the list shows them | list text = names as written (lower case) | HPV:5208 (upper); PFV:2733 (toUpperCase) | READ | IMPRECISE | both lists show CAPITALS; lower case is what the display shows (HPV:784, PFV:526). Lists also open on groups CLASSIC/DIGITAL/NOISE/WAVETABLE/YAM (PM.cpp:126), not mentioned |
| W2 | the box on the panel shortens long ones | only panel shortens | HPV:1326 and PFV:902 both fitValue(..,5); PM.cpp:153-191 | READ | IMPRECISE | pixel well shortens too, to 5 capitals (LPZSAW -> LPZSW, PKZPULSE -> PKZP.) |
| W3 | none | silence; for filter self-oscillation | OSC.cc:57 | READ | OK | |
| W4 | saw | band-limited, PARAM shifts part of the wave up | OSC.cc:113-145 | READ | OK | |
| W5 | square | PARAM = PW; 0 = wavetable, >0 two saws | OSC.h:106-111; OSC.cc:65-111 | READ | OK | |
| W6 | square | for basses pwm is beefier | manual | READ | OK | |
| W7 | triangle | band-limited, fine above C5, PARAM clips the bottom | OSC.cc:146-158 | READ | OK | |
| W8 | sine | PARAM shifts bottom up as on saw | OSC.cc:131-140 (same loop as saw) | READ | OK | |
| W9 | zsaw | PD saw, sine->saw->ruined amp | OSC.cc:161; manual | READ | OK | |
| W10 | lp/pk/bp/hpzsaw | resonant filter on saw, PARAM cutoff | OSC.cc:172, 483-486 | READ | OK | |
| W11 | ..zpulse | same on trapezoid pulse | OSC.cc:195, 487-490 | READ | OK | |
| W12 | ztriangle | two hard-synced oscs, PARAM ratio | OSC.cc:227; manual | READ | OK | |
| W13 | pad | 4 detuned saws, PARAM detune, not band-limited, best below C5 | OSC.cc:370-392 | READ | OK | |
| W14 | fm | PARAM depth; RANGE = modulator ratio, not pitch | VC:463-465; OSC.cc:253-261 | RUN | IMPRECISE | RUN: range 0/+12/-12 keep pitch (0.000 st); only -12..+12 matter (offset clamped at 24/48) |
| W15 | 8bits | bitwise ops on a saw | OSC.cc:282-288 | READ | OK | |
| W16 | pwm | naive pulse, aliasing, PARAM width | OSC.cc:362-367 | READ | OK | |
| W17 | noise | 0-63 adds highs, 63-127 removes lows | OSC.cc:395-424 | READ | OK | switch is at 64 |
| W18 | vowel | PARAM sweeps 14 vowels and 2 consonants | voicecard/resources.cc:886-895; voicecard/resources/waveforms.py:167-176; OSC.cc:290-300 | READ | WRONG | the table holds 9 formant sets: 7 voiced, the last 2 with noise (consonants). "14+2" is a manual error |
| W19 | Wavetables list | 17 names male..wavquence | PRM:71-73; controller/resources/strings.py:119-135 | READ | OK | spelling identical to firmware |
| W20 | | PARAM scans up to 16 single-cycle waves | waveforms.py:222-255; OSC.cc:426-460 | READ | OK | 16-step tables actually blend 17 entries; keep |
| W21 | wavquence | every wave in memory; use seq/random | OSC.cc:463-470 | READ | OK | one wave per PARAM value, no blend |
| W22 | YAM on | list adds 7 yam_ shapes, names | PRM:75-76; HPV:187; PFV:736 | READ | OK | |
| W23 | YAM off | plays a stock shape, keeps its choice | yam_oscillator.h:56-66; VC:459 | RUN | IMPRECISE | RUN: all 7 render bit-identical to square/saw/triangle/square/fm/saw/vowel. Help does not say which, nor that the display shows the stock name (HPV:784, 1606 "yam off: ... saved"; PFV:509 "(yam off)") |
| W24 | YAM shapes | (no description) | yam_oscillator.h:12-19 | READ | MISSING | names only, no word on what they do; yam_fmfb uses RANGE as ratio (VC:463, RUN 0.000 st) |
| M1 | (1) BALANCE | label BALANCE panel / BAL pixel | HPV:2149; PFV:1380 | READ | OK | |
| M2 | (1) | osc 1 against osc 2, 0..63 | PRM:237; VC:545-546 | RUN | OK | RUN: clamp 99->63; at 0 osc 2 inaudible (diff 0); at 63 ~1% osc 1 left |
| M3 | (2) XMOD, AMOUNT | labels | HPV:2149-2150; PFV:1380 | READ | OK | |
| M4 | (3) SUB, SUB LVL | labels SUB / SUB LVL (pixel SUB LV) | HPV:2150-2151; PFV:1381 | READ | OK | |
| M5 | (4) NOISE | white noise level | VC:615-630 | RUN | OK | |
| M6 | (5) FUZZ | overdrive | VC:631-634 | RUN | OK | |
| M7 | (6) CRUSH | sample-rate reduction, 0..31 | PRM:249; analog.cc:58-63 | RUN | OK | RUN: clamp 50->31; 1/15/31 all change output |
| M8 | pixel line | BAL, SUB LV on pixel | PFV:1380-1381 | READ | OK | |
| X1 | off | mixed, AMOUNT nothing | VC:597-601 | RUN | OK | RUN: amount 0 vs 63 identical |
| X2 | sync | osc 2 synced to osc 1, AMOUNT nothing | VC:508 | RUN | OK | RUN: amount no effect; osc2 +7 locks to osc1 pitch (-0.002 st). Not said: with osc 1 = none there is no sync (RUN +7.000 st) |
| X3 | ringmod | AMOUNT blends dry/ring | VC:552-564 | RUN | OK | |
| X4 | xor | AMOUNT blends dry/XOR | VC:565-575 | RUN | OK | |
| X5 | fold | AMOUNT how much | VC:576-585 | RUN | OK | |
| X6 | bits | AMOUNT how much | VC:586-596 | RUN | OK | 8 steps |
| X7 | names | off, sync, ringmod, xor, fold, bits | PRM:82; controller/resources/strings.py:158-163 | READ | OK | |
| S1 | squ1, tri1, pul1 | square/tri/25% pulse, 1 oct below osc 1 | engine/voice_card.h:58+; voicecard/sub_oscillator.h:38-55 (0x40 = 25%) | RUN | OK | RUN: -12.00 st; follows osc 1 RANGE (osc1 +12 -> sub at note) |
| S2 | squ2... | two octaves below | | RUN | OK | RUN: -24.00 st |
| S3 | click..pop | short transient at note start | VC:606-613 | RUN | OK | RUN: rms 0-50 ms 0.007-0.041, 300-500 ms <0.0005 |
| S4 | | sub or click, not both | VC:608 (one list, one branch) | READ | OK | |
| F1 | (1) CUTOFF | label; 0..127 | HPV:2225; PFV:1388; PRM:251 | RUN | OK | clamp 200->127 |
| F2 | | follows keyboard 1:1 | VC:327-328; AF:1527 (2 bytes per semitone) | RUN | OK | RUN self-oscillation, notes 36-72: SVF, 4P, SMR4 (both RESO TUNE states) all +12.00 st per octave |
| F3 | | negative note mod to frequency reduces it | VC:352-366 | RUN | IMPRECISE | RUN: -63 cancels it fully (0.00 st per octave); worth saying |
| F4 | (2) RESO | label; 0..63 | PRM:253 | RUN | OK | |
| F5 | (3) MODE | LP, BP, HP chips | HPV:2107-2118 (upper); PFV:895, 902 | READ | OK | |
| F6 | (3) | only SVF has the modes | AF:1573-1585 | RUN | OK | RUN: SVF LP/BP/HP differ; 4P and SMR4 bit-identical (4P notch + HP: 0.006 residual) |
| F7 | (3) | SMR4 always LP, as on hardware | manual 591-594 | RUN | OK | |
| F8 | (3) | BP and HP struck through | HPV:2112-2118; PFV:932-946; PM.cpp:60-71 | READ | IMPRECISE | only when every voice of the part is SMR4; on the 4P card MODE stays live though it does nothing (see Code issues) |
| F9 | (3) | 4P: POLE MIX chooses response | AF:1468-1474 | RUN | OK | RUN: lp4 vs hp2 differ only with 4P MODES on |
| F10 | (4) ENV 2, LFO 2 | labels; 0..63; negative via MOD | PRM:257-260; VC:389-392 | RUN | OK | |
| F11 | panel (5) CARD | list under MODE, all voices, MIXED, per voice on MULTI | HPV:2157-2222; PM.h:155-157 | READ | IMPRECISE | list also offers SMR4 2-POLE, box shows SMR4P/SMR2P (PM.h:120, PM.cpp:166); not explained |
| F12 | pixel (5) CARD | first name in strip | PFV:1394-1427 | READ | IMPRECISE | same as F11 |
| F13 | 4p (6) | POLE MIX, FLAVOUR greyed unless 4P MODES and a 4P voice | HPV:2165; PFV:1403 | READ | OK | |
| F14 | YAM VCF | MOD page, VELO, KEY -63..+63 | HPV:2342-2348; PFV:1652-1661; PRM:364-365 | RUN | OK | RUN: ignored with YAM off, heard with it on; clamp -90 -> -63 |
| C1 | SVF | 2-pole SV, LP/BP/HP | AF:1573 | RUN | OK | |
| C2 | SMR4 | 4-pole LP, JUMPER 24/12 dB | PM.h:142-143; engine.h:165-169 | RUN | OK | RUN: 2-pole differs (rms 0.010 vs 0.024 at cutoff 50) |
| C3 | 4P | pole mix list, flavour list, 4-pole LP otherwise | PP:73-76 | RUN | OK | RUN: modes off -> pole mix/flavour no effect |
| C4 | 4P | lp4 liquid matched to recordings | | - | UNVERIFIABLE | |
| C5 | panel line | OPTIONS > ALL CARDS, SMR4 JUMPER | HPV:2836, 2865 | READ | OK | |
| C6 | pixel line | OPTIONS > CARDS, JUMPER | PFV:3259 | READ | OK | drawn lower case ("cards", "jumper"); Help capitalises all captions, consistent with OPTIONS topic |
| C7 | | models matched by ear/recordings | | - | UNVERIFIABLE | |
| C8 | RESO TUNE | tunes SMR4 and 4P self-oscillation | Extras.cpp:36-38; AF:545-554 | RUN | OK | RUN: SVF unchanged, 4P and SMR4 change |
| C9 | LEVEL MATCH | evens out SVF LP and SMR4 | AF:1415-1525; Extras.cpp:39-41 | RUN | IMPRECISE | RUN: also raises 4P at high resonance (rms 0.087 -> 0.20 at reso 63); SVF BP untouched (OK) |
| C10 | oversampling | OPTIONS, 2x or 4x | engine.h:184-189; HPV:2780; PFV:3323 | RUN | OK | RUN: 2x vs 4x both play, differ slightly |
| C11 | | 4x smoother at high reso, more CPU | | - | UNVERIFIABLE | |

### Reverse sweep

| Item (code) | Where | In Help? |
|---|---|---|
| osc1/2 shape, parameter, range, tune | PRM:223-235 | yes, OSCILLATORS |
| shape list groups CLASSIC, DIGITAL, NOISE, WAVETABLE, YAM (cascading list) | PM.cpp:126; HPV:5102; PFV:2722 | no (fix A). vowel sits in WAVETABLE (code issue 5) |
| "yam off: <shape> saved" (panel LCD) / "(yam off)" (pixel value) | HPV:1605-1606; PFV:507-509 | no (fix D) |
| shown value of a YAM shape with YAM off = stock name | HPV:784; PFV:525 | no (fix D) |
| mix balance/operator/amount/sub shape/sub level/noise/fuzz/crush | PRM:237-249 | yes, MIXER |
| xmod names, sub names | PRM:81-89 | yes |
| filter cutoff/reso/mode/env/lfo | PRM:251-260 | yes |
| MODE fixed to LP on SMR4, note "low-pass only, as on the hardware" | HPV:2112-2118; PFV:1383-1390, 948-949 | yes (F8) |
| CARD / POLE MIX / FLAVOUR part cells, MIXED, "-" when no voice | HPV:2157-2222; PFV:1394-1427 | yes; "SMR4 2-POLE" entry and SMR4P/SMR2P not (fix F); "-" (no voice plays the part) not (minor) |
| per-voice SVF/4P/SMR4/POLE MIX/FLAVOUR/JUMPER rows on MULTI | HPV:2481-2560; PFV:3122-3145 | referred to ("MULTI page"); detail is MULTI-area |
| OPTIONS ALL CARDS / SMR4 JUMPER / OVERSAMPLING (panel), cards / jumper / oversamp (pixel) | HPV:2780-2870; PFV:3259-3330 | yes |
| EXTRAS YAM, 4P MODES, RESO TUNE, LEVEL MATCH | Extras.cpp:24-41 | yes (LEVEL MATCH imprecise, fix E) |
| YAM VCF VELO / KEY | HPV:2342-2348; PFV:1652-1661 | yes (FILTER and MOD topics) |
| host automation names: Osc Mix, Crossmod, Crossmod Amount, Sub Osc Waveform, Sub Osc Level, Env 2 > Cutoff, LFO 2 > Cutoff, Filter Mode, Voice N Filter Card, Voice N 4P Mode (= POLE MIX), Voice N 4P Flavour, YAM Velocity > Cutoff, YAM Key > Cutoff | PRM:227-260, 364-365; PP:150-162 | no: Help never maps panel labels to host names ("4P Mode" vs POLE MIX, "Crossmod" vs XMOD). Belongs to MIDI > Automation (other area) |
| default extras all off; oversampling default 2x | engine.h:65; PluginProcessor.cpp:349 | 2x default not said (optional) |

### Manual table (manual.md 251-613)

| Manual item | Status | Note |
|---|---|---|
| Parts edited, voices inherit | KEPT | WELCOME/PARTS topics |
| Signal flow: osc 1+2 combined by mix/sync/ring/xor/fold/bits | KEPT | XMOD list |
| Sub-osc linked to osc 1 | KEPT | SUB |
| Click generator; sub and click exclusive | KEPT | SUB, RUN |
| Mix of modulator, sub/click, noise | KEPT | MIXER |
| Fuzz, then sample reduction | KEPT | MIXER |
| 12-bit DAC into analog VCF/VCA | TRANSLATED | WELCOME "model of an Ambika voicecard's analog filter and VCA" |
| Osc pitch always tracks note; -63 note->osc pitch disables it | NOT KEPT, correctly | RUN (notepitch.cc): -63 to osc 1 leaves 9.05 st/oct, to osc 1+2 11.2 st/oct; firmware identical (voicecard/voice.cc:363,376). Help silent; fine |
| Cutoff tracks note 1:1; negative note mod attenuates | KEPT | F2/F3 RUN |
| LFO 2 / Env 2 hard-wired to filter | KEPT | FILTER (4), ENVELOPES topic |
| Default routing table | TRANSLATED (other area) | MOD/MIDI topics mention slots 11-14 |
| wave/para/rang/tune | KEPT | |
| rang -36..+36 | TRANSLATED (corrected) | firmware and plug-in are -24..+24 (controller/parameter.cc:373); Help right, manual wrong |
| tune -64..+64 = +-0.5 st | KEPT | RUN |
| none | KEPT | |
| saw (+ basses/brass, band-limited) | KEPT | usage hints dropped |
| square (PW, 0 vs >0 flavours, pwm for bass) | KEPT | |
| triang (clip, band-limited, fine above C5) | KEPT | LCD name "triang" vs list "triangle": Help uses the list name |
| sine (joke) | TRANSLATED | Help states the real behaviour |
| zsaw | KEPT | |
| lp/pk/bp/hpzsaw | KEPT | |
| zpulse family (+ pkzpulse note) | KEPT | pkzpulse remark dropped, fine |
| ztriangle | KEPT | |
| pad (4 saws, detune, not band-limited) | KEPT | |
| fm (depth; range = modulator ratio) | KEPT | ratio range -12..+12 not said (fix C) |
| 8bits | KEPT | |
| pwm | KEPT | |
| noise (LP/HP 1-pole) | KEPT | |
| vowel "14 vowels and 2 consonants" | KEPT, but WRONG | firmware data: 7 + 2 (fix B) |
| Wavetables: scan, 0/64/127 example, up to 16 waves | KEPT | |
| Wavetable description table | MISSING (optional) | fix G offers one line |
| wavquence: not with LFOs, use seq/random | KEPT | |
| Mixer: mix, nois, sub, wave, xmod, amnt, fuzz, crsh | KEPT | names translated to BALANCE, NOISE, SUB LVL, SUB, XMOD, AMOUNT, FUZZ, CRUSH |
| Sub names sq1/tr1/pl1... | TRANSLATED | plug-in and firmware strings are squ1/tri1/pul1 (controller/resources/strings.py:165-170); Help right |
| Click descriptions (click, glitch skipping CD, blow noise burst slow attack, metal, pop) | MISSING (optional) | Help lumps them; fix H |
| Crossmod table (off/sync/ring/xor/fold/bits, what amount does) | KEPT | manual "ring" = plug-in "ringmod" |
| Filter freq/reso/mode, SVF only, SMR4 always LP | KEPT | |
| env2/lfo2, negative via matrix | KEPT | |

### Proposed fixes (old -> new, ready to paste)

A (W1, W2). OSCILLATORS > The waveforms, line 1
- old: `Names as the list shows them; the box on the panel shortens long ones.`
- new: `Names as the display shows them. The list shows them in capitals, grouped as CLASSIC, DIGITAL, NOISE, WAVETABLE (vowel and the wavetables) and YAM, and the box under SHAPE shortens long ones to five letters (LPZSAW reads LPZSW).`

B (W18).
- old: `- vowel: formant synthesis; PARAM sweeps 14 vowels and 2 consonants.`
- new: `- vowel: formant synthesis. PARAM sweeps through seven vowel sounds, then two noisy consonants.`

C (W14).
- old: `- fm: two-operator FM. PARAM is the modulation depth; RANGE sets the modulator ratio instead of the pitch.`
- new: `- fm: two-operator FM. PARAM is the modulation depth. RANGE sets the modulator ratio instead of the pitch; only -12 to +12 make a difference.`

D (W23, W24).
- old: `With EXTRAS > YAM on, the list also offers the shapes of the YAM firmware (yam_square, yam_saw, yam_triangle, yam_qpwm, yam_fmfb, yam_csaw, yam_vowel2). With YAM off, a patch that uses one plays a stock shape instead and keeps its choice.`
- new: `With EXTRAS > YAM on, the list also offers the shapes of the YAM firmware: yam_square (a square whose PARAM width keeps the level), yam_saw (PARAM adds a second saw edge), yam_triangle (PARAM folds the triangle), yam_qpwm (four detuned pulses; PARAM sets the detune and the width), yam_fmfb (fm with feedback above PARAM 64; RANGE is the ratio, as on fm), yam_csaw (a CS-80 style saw with a notch) and yam_vowel2 (vowel without its noise). With YAM off, a patch that uses one keeps its choice but plays and shows a stock shape: square for yam_square and yam_qpwm, saw for yam_saw and yam_csaw, and triangle, fm and vowel for the others.`

E (C9). FILTER > Filter cards, last paragraph, second sentence
- old: `Two EXTRAS change the filters: RESO TUNE tunes the SMR4 and 4P self-oscillation to the cutoff pitch, and LEVEL MATCH evens out the level of SVF low-pass and SMR4.`
- new: `Two EXTRAS change the filters: RESO TUNE tunes the SMR4 and 4P self-oscillation to the cutoff pitch, and LEVEL MATCH evens out the levels of the cards: it tames the SVF low-pass resonance peak, levels the SMR4, and raises the 4P self-oscillation at high resonance.`

F (F8, F11, F12, F3).
- old: `- (1) CUTOFF: filter frequency, 0 to 127. It follows the keyboard 1:1; to reduce that, send a negative note modulation to frequency in the MOD page.`
- new: `- (1) CUTOFF: filter frequency, 0 to 127. It follows the keyboard 1:1; to reduce that, send a negative note modulation to frequency in the MOD page (-63 cancels it).`
- old: `- (3) MODE: LP, BP or HP. Only the SVF card has these modes. On the SMR4 card it is always low-pass, as on the hardware (BP and HP are struck through); on the 4P card POLE MIX chooses the response.`
- new: `- (3) MODE: LP, BP or HP. Only the SVF card has these modes. The SMR4 card is always low-pass, as on the hardware: when every voice of the part has it, BP and HP are struck through. The 4P card ignores MODE; POLE MIX chooses its response.`
- old: `panel| - (5) CARD (the list under MODE): the filter card of every voice playing this part, set at once. It reads MIXED when they differ; set single voices on the MULTI page.`
- new: `panel| - (5) CARD (the list under MODE): the filter card of every voice playing this part, set at once: SVF, 4P, SMR4 or SMR4 2-POLE (the SMR4 with its jumper on 2-pole; the box reads SMR4P or SMR2P). It reads MIXED when they differ; set single voices on the MULTI page.`
- old: `pixel| - (5) CARD (the first name in the strip): the filter card of every voice playing this part, set at once. It reads MIXED when they differ; set single voices on the MULTI page.`
- new: `pixel| - (5) CARD (the first name in the strip): the filter card of every voice playing this part, set at once: SVF, 4P, SMR4 or SMR4 2-POLE (the SMR4 with its jumper on 2-pole; the key reads SMR4P or SMR2P). It reads MIXED when they differ; set single voices on the MULTI page.`

G (optional, wavetables). Append after the Wavetables bullet:
- new: `male and female are vocal formants (male for low octaves), choir a Depeche Mode-like voice, tampura, bowed, cello, vibes, slap and epiano come from instrument samples, organ is drawbar mixes, waves 16 basic shapes, digital and the drones PPG-style tables, metallic D50 waves and bell a Depeche Mode bell.`

H (optional, X2 and clicks).
- old: `- sync: mixed, oscillator 2 synced to oscillator 1. AMOUNT does nothing.`
- new: `- sync: mixed, oscillator 2 synced to oscillator 1 (which must not be none). AMOUNT does nothing.`
- old: `- click, glitch, blow, metal, pop: a short transient at the start of each note instead of a sub-oscillator. It is a sub or a click, not both.`
- new: `- click, glitch, blow, metal, pop: a short transient at the start of each note instead of a sub-oscillator: a click, a skipping-CD glitch, a noise burst with a slow attack, a high metallic click, or a low pop for kicks. It is a sub or a click, not both.`

### Code issues (not Help text)

1. MODE on the 4P card: does nothing (RUN, F6) but its chips stay live in both themes; only an all-SMR4 part strikes them (HPV:2112 `lpOnly = smr4 && ...`; PFV:1383-1390 via PM.cpp:60 `partOnSmr4`). Suggest striking/greying MODE on 4P too (with a note "the 4P card uses POLE MIX"), or keep and rely on fix F.
2. LEVEL MATCH descriptions disagree with the engine: Extras.cpp:39-41 says SVF low-pass and SMR4 only; engine.h:59 says "self-oscillation at one level on every card"; AF:1415-1445/1519 also boosts 4P (RUN). %EXTRAS% in Help comes from Extras.cpp, so the EXTRAS page repeats the omission. Suggest: "Evens out filter levels: tames the SVF low-pass peak, levels the SMR4, raises the 4P whistle. Off: original modelled levels".
3. Stale comment engine/voice_card.h:185-186: "YAM shapes: off renders them as the hardware would an unknown shape (silence)" - the code plays a stock fallback (yam_oscillator.h:56-66; RUN).
4. ClampPatchByte (PRM:428-434): for an unsigned range, a wrapped negative byte clamps to the maximum, not 0. RUN: Env 2 byte -10 -> 63, YAM VELO -5 -> 63. Only reachable from damaged or foreign patch bytes; low priority.
5. Shape list groups (PM.cpp:126): WAVETABLE starts at index 20 = vowel, so vowel is listed as a wavetable. Probably DIGITAL 5..20 (16) and WAVETABLE 21..37 (17) was meant; fix A describes the current state.
6. 4P with 4P MODES on, pole mix notch: MODE HP vs LP gives a small output difference (max 0.006, mode4p.cc); every other pole mix/card is bit-identical. Something in the 4P/Mission path reads the SVF mode byte; worth a look.

### Unverifiable items

- C4 4P lp4 liquid "matched to recordings of a real card; the other modes and flavours are still being checked" (no recordings here).
- C7 "models, matched by ear and against recordings of real cards".
- C11 "4x is smoother at high resonance and costs more CPU" (RUN only shows 2x and 4x differ slightly; no CPU/quality measurement made).
- Manual tonal descriptions (zsaw "ruined amp", pad "best below C5", triangle "fine above C5") - follow the firmware, which the plug-in runs unchanged (generated/oscillator_stock_flash.cc includes voicecard/oscillator code).

## Counts

Claims: 77 (OK 63, IMPRECISE 9, WRONG 1, MISSING 1, UNVERIFIABLE 3). RUN 35, READ 39, not checkable 3.
Manual items: 38 (KEPT 29, KEPT-but-wrong 1 (vowel), TRANSLATED 5, NOT KEPT correctly 1, MISSING optional 2).

## Third Help audit: area "mod"

Help topics: ENVELOPES AND LFOS (help.txt 168-188), MODULATION (190-217), PART SETUP (219-233).
Manual: manual.md 614-883 (Envelopes and LFOs, Voice LFO, Modulation matrix and modifiers, Keyboard and tuning).
Probes (scratch, not in repo): <scratch>/mod-scratch/mod_probe.cc, l2e.cc, modoff.cc, attn.cc, glide.cc, lag.cc. They are built with the ambika_engine_test flags and linked to build/libambika_engine.a. RUN = measured with these probes, READ = code reading.

Abbreviations: HP = plugin/source/HardwarePanelView.cpp, PX = plugin/source/PixelFaceplateView.cpp, PM = plugin/source/PageModel.cpp, PRM = plugin/engine/parameters.cc, VC = plugin/engine/voice_card.cc, PT = plugin/engine/part.cc, EX = plugin/source/Extras.cpp, FW-P = controller/part.cc, FW-V = voicecard/voice.cc, FW-PAR = controller/parameter.cc.

Global note on case: Help writes value names in lower case (env 1, mod. 1, frequency, tri). Both themes draw them in upper case: HP:1407 `upper (valueText (p))`, PX:1557 `fitValue` (upper case), PM:184. This is a Help-wide convention. Not flagged per line.

### Claims table

| # | Help line (short) | claim | evidence | READ/RUN | verdict | note |
|---|---|---|---|---|---|---|
| 1 | (1) ENV 1 to 3 | panel box titles ENV 1..3, knobs ATTACK DECAY SUSTAIN RELEASE | HP:2236-2242 | READ | OK | |
| 2 | (1) | range 0 to 127 each | PRM:265-272, FW-PAR:534 | READ | OK | |
| 3 | (1) | times about 1 ms to 66 s | lut_res_env_portamento_increments: value 0 = 1.0 ms, 127 = 66.8 s; attack 127 peaks at 66.58 s, release 127 ends at 66.58 s | RUN | OK | |
| 4 | (1) | env 2 wired to filter (FILTER > ENV 2) | VC:390-391 (filter_env x ENV_2); HP:2226 label "ENV 2" | READ | OK | |
| 5 | (1) | env 3 to VCA = slot 11 of starting patch | PRM init_patch = FW-P:68 `MOD_SRC_ENV_3, MOD_DST_VCA, 63` (11th row) | READ | OK | |
| 6 | (2) LFO 1 to 3 | SHAPE, RATE, TRIG | HP:2243-2256; PX:1439-1442 | READ | OK | panel RATE reads "SYNC RATE" while synced (HP:2248): not in Help, see F3 |
| 7 | (3) SYNC | SYNC key exists in both themes | HP:2249-2252 (key "SYNC"); PX:1443-1455 (head strip "SYNC") | READ | OK | |
| 8 | (3) | synced values 1/1 to 1/96 | PRM:375-380; ticks 96..1 (controller_tables midi_clock_tick_per_step) | RUN | OK | 1/4 at 120 BPM = 2.00 cycles/s (RUN); "1/4 = one cycle a beat" from the manual is missing, see F3 |
| 9 | (3) | free rates 0 to 127, 0.06 Hz to 100 Hz | rate 0 = 0.0598 Hz, 127 = 99.99 Hz, measured on part LFO 1 and voice LFO | RUN | OK | |
| 10 | (4) VOICE LFO | one per voice, SHAPE and RATE | HP:2227-2228; PX:1461-1462; VC:265-269 | READ | OK | range (0..127, 0.06-100 Hz) not given, see F4 |
| 11 | pixel line | env shares box with LFO of same number | PX:1438 "ENVELOPE n + LFO n" | READ | OK | |
| 12 | pixel line | labels ATK, DEC, SUS, REL | PX:1439-1440 | READ | OK | |
| 13 | pixel line | SYNC sits in its strip | PX:1443-1451 | READ | OK | |
| 14 | TRIG, pixel | keys read FREE, E>LFO, L>ENV | PX:927 optionText -> PX:900-902 shortValue -> PM:173-174 gives "E~LFO", "L~ENV"; '~' is drawn as a right arrow (PixelGfx.h:65 kArrow, PixelGfx.cpp:65/85/120) | READ | IMPRECISE | the key shows an arrow, not ">". Help's own font draws '~' as the same arrow (InfoOverlay.cpp:115 text5; :239 char_lcd 0x7E). F1 |
| 15 | TRIG bullets | panel names FREE, ENV>LFO, LFO>ENV | PRM:115 "env~lfo"/"lfo~env"; HP:3716 upper, HP:1275 fitValue room 8 -> "ENV~LFO"; CharLcd.cpp A00 0x7E = right arrow | READ | IMPRECISE | as 14. F1 |
| 16 | TRIG | FREE: LFO runs on its own | PT:841-848 (only SLAVE resets) | READ | OK | |
| 17 | TRIG | ENV>LFO: each new note restarts LFO | PT:839-846 RetriggerLfos, called PT:757-758, PT:358 | READ | OK | |
| 18 | TRIG | LFO>ENV: env of same number restarts at end of each cycle | PT:822-834 | RUN | IMPRECISE | it restarts that envelope in every voice of the part, held or not: with LFO 3 on LFO>ENV the voices sound with no key held (RUN l2e: VCA 222 2-5 s after release vs 0 with FREE). Same in firmware FW-P:812-824. F1 |
| 19 | Part or voice LFO | part LFO shared by all voices; can follow tempo | PT:805-837 (one Lfo per part), PT:192 | READ | OK | |
| 20 | Part or voice LFO | voice LFO runs separately in each voice "with a little drift between them" | VC:163 ZeroFill, VC:269 same increment for every voice, nothing per voice | RUN | WRONG | six voice LFOs identical: abs(voice n - voice 1) max 0 over 20 s, two notes 1.3 s apart (mod_probe VoiceLfoDrift). They differ only if lfo 4 rate is modulated per voice. F2, code note C1 |
| 21 | Part or voice LFO | only voice LFO rate in the matrix | PRM:110 destination "lfo 4" only; VC:334,438 | READ | OK | |
| 22 | shapes | part LFO list tri, sqr, s&h, ramp, sine..stp2 (20) | PRM:85-90; FW-PAR:569 | READ | OK | order and spelling match |
| 23 | shapes | s&h = random | common/lfo.h S_H Random::GetByte | READ | OK | |
| 24 | shapes | ramp rising | common/lfo.h `value = phase_ >> 8` | READ | OK | |
| 25 | shapes | voice LFO tri, sqr, s&h, ramp | PRM:275 max LFO_WAVEFORM_RAMP; VC:266; FW-PAR:590 | READ | OK | |
| 26 | smooth para | first synced LFO sweeps, later ones jump once per tick (24/beat) | PT:676-697; firmware tick-duration reset | RUN | OK | 1/4 at 120 BPM: LFO1 512 changes/s, LFO2/3 61 changes/s (about 48 ticks/s) |
| 27 | smooth para | "Shambika does the same" | PT:693-695 (0xffff on zero divide, as AVR) | RUN | OK | |
| 28 | smooth para | EXTRAS > SMOOTH LFOS makes every synced LFO sweep | EX:45 label "SMOOTH LFOS"; PluginProcessor.cpp:1195-1197; PT:692 | RUN | OK | smooth on: LFO2/3 483 changes/s |
| 29 | MOD (1) | slots 1 to 14 | HP:2263; PX:1537 | READ | OK | |
| 30 | MOD (1) | SOURCE, DESTINATION, AMOUNT labels | HP:2263 heads SLOT/SOURCE/DESTINATION/AMOUNT (cell labels "DEST"); PX:1605 SOURCE/DEST, k.label AMOUNT | READ | OK | pixel table has no column heads; label shown on focus |
| 31 | MOD (1) | amount -63 to +63 | PRM:284-285 | READ | OK | |
| 32 | MOD (1) | click a name for its list; drag the bar | HP:2283-2286,2290; PX:1580-1632 | READ | OK | |
| 33 | MOD (2) | MODIFIERS 1 to 4, IN 1, IN 2, OP | HP:2321-2335 (box MODIFIERS, heads IN 1/OP/IN 2); PX:1643-1648 (boxes MODIFIER n, IN 1/OP/IN 2) | READ | OK | |
| 34 | MOD (2) | result is source mod. 1 to 4 | VC:295-308 MOD_SRC_OP_1+i; PRM:98 "mod. 1".."mod. 4" | READ | OK | |
| 35 | panel line | grey slot = amount 0 | HP:2273 rowInk | READ | OK | |
| 36 | panel line | box under modifiers spells out selected slot | HP:2337-2346 | READ | OK | |
| 37 | pixel line | bar at centre line = amount 0 | PX:1563-1572 | READ | OK | |
| 38 | YAM line | EXTRAS > YAM shows YAM VCF beside modifiers; VELO, KEY; -63 to +63 | HP:2347-2353 (panel: under the slot readout, in the modifiers column); PX:1652-1661; PRM:338-339 VELO 0..63, KEY -63..63 | READ | IMPRECISE | range -63..+63 is KEY only (VELO is 0 to 63); on panel it is under the modifiers, not beside. F12 |
| 39 | Sources | list and order env 1..= 256 | PRM:95-101, range to MOD_SRC_CONSTANT_256 PRM:280; PM:107-109 | READ | OK | |
| 40 | Sources | afttch channel or polyphonic | PT:293-321 | READ | OK | |
| 41 | Sources | wheel2 = CC2 breath, pedal = CC4, mwheel = CC1 | PT:33-35, 253-261 | READ | OK | |
| 42 | Sources | noise new value about 1000/s | VC:259 once per block | RUN | OK | 976.5 new values/s (block rate 980.4 Hz) |
| 43 | Sources | random new at each note | VC:229 (inside the retrigger branch) | READ | OK | not renewed on a legato (overlapping) mono note; fine |
| 44 | Sources | modifier inputs add = 128 .. = 4 | PRM:290-293 range to MOD_SRC_LAST-1; FW-PAR:632 | READ | OK | |
| 45 | Destinations | list and order param 1 .. vca | PRM:106-110; PM:117-120 | READ | OK | |
| 46 | Destinations | osc 1+2 coarse, vibrato fine | VC:454-455 (about +-4 and +-0.5 semitones) | READ | OK | |
| 47 | Destinations | attack, decay, release act on all envelopes | VC:421-432 | READ | OK | |
| 48 | Destinations | xmod does nothing with XMOD off or sync | VC:545-603 (MIX_PARAM used only by ring, xor, fold, bits) | READ | OK | |
| 49 | Destinations | pan offered with EXTRAS > PAN MOD | PM:122-123; VC:358; EX:15 label "PAN MOD" | READ | OK | works without EXTRAS > PAN (VC:336 uses centre) |
| 50 | Bipolar | lfo 1-4, bender, note bipolar | VC:362-366 | READ | OK | |
| 51 | Bipolar | LFO amount 30 on cutoff 80 -> 50 to 110 | lfo1 0/128/255 -> 50.0/80.0/109.5 (note 64, ENV2/LFO2 depth 0) | RUN | OK | |
| 52 | Bipolar | env amount 20: 80 up to 120 and back | env1 253 -> 119.5; after release 80.0 | RUN | OK | |
| 53 | Bipolar | PWM: PARAM = amount | VC:317 + VC:365 (+-amount in PARAM units) | READ | OK | |
| 54 | Bipolar | vca slots multiply | =128 at 63 -> 119; two slots -> 60 (from 236) | RUN | OK | |
| 55 | Bipolar | negative amount turns source upside down | VC:373-376; =128 at -63 -> 118 | RUN | OK | |
| 56 | Bipolar | no vca slot: VCA open, voice sounds all the time | VC:312; released voice keeps VCA 236 | RUN | OK | |
| 57 | Slot 14 | always scaled by mod wheel | VC:346-349; wheel 0/128/254 -> +0/+39.5/+77.5 of +79.5 | RUN | OK | |
| 58 | Slot 14 | pixel marks it x WHEEL | PX:1576-1577 | READ | OK | panel has no mark (C4) |
| 59 | Slot 14 | starting patch lfo 4 -> osc 1+2 amount 16 | FW-P:72 = PRM init_patch | READ | OK | manual says "vibr"; firmware and plug-in use osc 1+2 |
| 60 | Operators | off: no output | VC:273-275 `continue`: output keeps last value | RUN | IMPRECISE | max(=256,=256)=255, then op off: still 255 after 100 blocks (modoff.cc). F6 |
| 61 | Operators | add | VC:292 `(x>>1)+(y>>1)` | RUN | IMPRECISE | it is the average: (200,100)->150, (255,255)->254. F5 |
| 62 | Operators | prod, attn, max, min, xor | VC:286-294 | RUN | OK | attn (200,100)->156, (100,200)->106, centred on 128 |
| 63 | Operators | >= and <= high when in 1 above / below in 2 | VC:284-290 | RUN | OK | equal inputs: >= gives 0, <= gives 255 |
| 64 | Operators | qtz: = 4 gives 4 steps | VC:296-302 | RUN | OK | = 8 gives 8, = 16 gives 16 |
| 65 | Operators | lag smoothed by low-pass set by in 2 | VC:303-308 = FW-V:229-234 | RUN | IMPRECISE | truncation: with = 4 output from a 255 input stops at 128, with = 8 at 170, = 16 at 204, = 256 at 252. Optional F7 |
| 66 | depth recipe | "mod wheel or a pedal ... mod. 1 = lfo 2 attn wheel2" | PT:256-258 wheel2 = CC2 breath; VC:288 attn centred on 128; VC:366 mod sources unipolar | RUN | WRONG | wheel2 is neither the mod wheel nor the pedal. Also mod. 1 adds the slot amount as an offset: cutoff 80, amount 30, wheel 0 -> 110 fixed; wheel full -> 80 to 140 (attn.cc). F8 |
| 67 | PART SETUP, pixel line | box PART, labels VOICE, LEG, OCT | PX:1475-1478 | READ | OK | |
| 68 | PART SETUP | panel box PART SETUP, labels VOICING LEGATO VOLUME PAN GLIDE OCTAVE TUNE SPREAD | HP:1826-1829 | READ | OK | |
| 69 | (1) VOICING | mono, poly, 2x unison, cyclic | PRM:126; PT:688-756 | READ | OK | firmware CHAIN dropped (part.h:36-37), not in the manual either |
| 70 | (1) | EXTRAS > VOICING shares voices across parts | EX:18 label "VOICING" | READ | OK | |
| 71 | (2) LEGATO | off: every note retriggers | VC:224-232 (`!part_.legato`) | READ | OK | |
| 72 | (2) | on, mono: overlapping note no retrigger and glides; lone note jumps | PT:697-706 legato flag; VC:224,233-235 | READ | OK | |
| 73 | (2) | other voicings: on turns glide off | PT:741-754 Trigger(...,0); VC:233 | READ | OK | firmware same FW-V:153,161 |
| 74 | (3) VOLUME | 0 to 127, scales VCA | PRM:316; VC:312 | READ | OK | |
| 75 | (4) PAN | -64 to +63 | PRM:317; part byte 0..127 | RUN | OK | |
| 76 | (4) | works with EXTRAS > PAN; off centred | VC:336; RUN pan CV 128 for every pan with extra off, 0/128/255 with it on | RUN | OK | |
| 77 | (5) GLIDE | 0 to 63 | PRM:322; FW-PAR:696 | READ | OK | time not given: 63 = 0.74 s, same for any interval. Optional F10 |
| 78 | (5) | in poly each voice glides from last note it played | VC:233-245 per-voice pitch_value_ | RUN | OK | a voice that never played jumps (glide.cc) |
| 79 | (6) | OCTAVE -2 to +2 | PRM:318 | READ | OK | |
| 80 | (6) | TUNE -127..+127 up to one semitone | PT:723 tuning added in 1/128 semitone; RUN +-0.992 semitone | RUN | OK | |
| 81 | (6) | change reaches next note only | PT:714-725 at trigger; RUN octave +1 while held: unchanged | RUN | OK | |
| 82 | (7) SPREAD | 0 to 40 | PRM:319 | READ | OK | |
| 83 | (7) | thick in mono and 2x unison | PT:700-704, 744-745 | READ | OK | |
| 84 | (7) | poly: each voice tuned "a little" differently | PT:751 `voice_index * spread` | RUN | IMPRECISE | voice n is (n-1) x spread higher: spread 40 puts voice 6 1.56 semitones sharp (v2 +40, v3 +80 units RUN). F9 |
| 85 | RAGA line | scale is on the SEQ page | HP:2441 head "RAGA"; PX:1964 box SCALE, knob RAGA | READ | OK | |
| 86 | Scales | equal, just, pythagorean, 1/4 eb, 1/4 e, 1/4 ea, then ragas | PRM:131-137; PT:609-641 | READ | OK | |
| 87 | Scales | 1/4 notes a quarter tone low | PT:612-614 (-64 = half a semitone) | READ | OK | |
| 88 | Scales | keys not in raga do nothing | PT:206-209, 727-732; RUN gunakri D: 0 triggers | RUN | OK | manual says the last note retriggers; firmware FW-P:319,334 ignores too, so Help is right |

Totals: 88 claims. OK 78, IMPRECISE 8 (14, 15, 18, 38, 60, 61, 65, 84), WRONG 2 (20, 66), UNVERIFIABLE 0. RUN-verified 29, READ 59. MISSING (from reverse sweep and manual): panel SYNC RATE label, 1/4 example, voice LFO range, glide time (optional), bageshree = kafi (optional).

### Reverse sweep

| Item (code) | Theme | Help covers? | Note |
|---|---|---|---|
| ENV ATTACK/DECAY/SUSTAIN/RELEASE (ATK/DEC/SUS/REL) | both | yes, (1) and pixel line | |
| LFO SHAPE list with groups BASIC, WAVETABLE (PM:146) | both | yes (shapes); groups via THE PANEL "open on their groups" | |
| LFO RATE knob, label "SYNC RATE" while synced (HP:2248) | panel | no | F3 |
| RATE knob border mark between synced and free (PX:869-874) | pixel | partly (THE PANEL wheel line) | fine |
| SYNC key | both | yes (3) | |
| TRIG (FREE / ENV~LFO / LFO~ENV, pixel FREE / E~LFO / L~ENV) | both | yes, with ">" | F1 |
| VOICE LFO SHAPE, RATE | both | yes (4), no range | F4 |
| Mod slot SOURCE/DEST/AMOUNT, slot number cell (panel click selects) | both | yes | |
| Source list groups ENVELOPES, LFOS, MODIFIERS, SEQUENCER, PERFORMANCE, VOICE, CONSTANT (PM:105-110) | both | not named | not needed |
| Destination groups OSCILLATORS, MIXER, FILTER, ENVELOPES, LFO & VCA, EXTRA (PM:117-124) | both | not named | not needed |
| Panel hint text "CLICK A NAME: ITS LIST. / WHEEL STEPS IT. / GREY = AMOUNT 0, NOT IN USE. / MODIFIER OUT = SOURCE MOD 1-4" (HP:2356-2359) | panel | yes in substance | |
| Pixel header "SLOTS 1-14 OF 14", "x WHEEL" | pixel | yes | |
| MODIFIERS (panel) / MODIFIER 1..4 boxes (pixel), IN 1, OP, IN 2 | both | yes | |
| YAM VCF: VELO (0..63), KEY (-63..63) | both | yes | F12 |
| PART SETUP / PART: VOICING (VOICE), LEGATO (LEG), VOLUME, PAN, GLIDE, OCTAVE (OCT), TUNE, SPREAD | both | yes | |
| RAGA (SEQ page; pixel box SCALE) | both | yes | |
| EXTRAS: PAN, PAN MOD, VOICING, YAM, SMOOTH LFOS | both | yes, names match EX:12-46 | |
| LFO 2 and 3 sent at half the control rate, LFO 1 at full rate (PT:812-815) | engine | no | firmware comment only, not in manual. Not needed |
| Bageshree plays the kafi notes (PT:631, FW resources.cc:941) | engine | no | optional F11 |
| Host automation names: "Portamento" (UI GLIDE), "Voicing", "LFO n Waveform" (UI SHAPE), "LFO n Trigger" with values "env~lfo"/"lfo~env" (PRM:263-273, 115, 316-323) | host | not in this area | C2 |
| Firmware CHAIN voicing | - | no | not in manual, not on plug-in; fine |

### Manual table

| Manual item (lines) | Status | Note |
|---|---|---|
| 3 envelopes, 3 part LFOs, 1 voice LFO (618-619) | KEPT | WELCOME and (1)-(4) |
| Part LFO shared by the part's voices (621-622) | KEPT | |
| Voice LFO per voice, "small amount of detuning/dephasing" (624-625) | KEPT but wrong for plug-in | RUN: no drift. F2 |
| Tremolo / vibrato / gated strings examples (627-640) | TRANSLATED | condensed into "Part LFO or voice LFO?" |
| Only voice LFO in matrix, only part LFOs sync (642-646) | KEPT | |
| Virus / Blofeld background (648-655) | left out | fine |
| lfo/eg selector knob (660-665) | TRANSLATED | every control on screen |
| env2 to cutoff, env3 to VCA by default (662-665) | KEPT | (1) |
| rate 1/1-1/96 relative to tempo or ext clock; 1/4 = one cycle per quarter note (666-670) | KEPT, example MISSING | F3 |
| 0.06 Hz (0) to 100 Hz (127) (670-671) | KEPT | RUN |
| wave list (672-673, 692-699) | KEPT | |
| trig free / env->lfo / lfo->env (674-679) | KEPT | arrow label F1 |
| attack/decay/release 1 ms to 66 s, sustain level (680-685) | KEPT | RUN |
| Voice LFO cannot sync, 0.06-100 Hz (703-711) | MISSING (range) | F4 |
| 14 cords srce/dest/amnt (713-724) | KEPT | |
| example env3 -> vca 63 (726-730) | KEPT | slot 11 |
| sources 1-17 (732-752) | TRANSLATED | long names; aftr->afttch, mwhl->mwheel, whl2->wheel2 (CC2, breath), pdal->pedal (CC4), nois->noise (RUN 976/s) |
| destinations 1-17 (754-775) | TRANSLATED | |
| bipolar example 80 +- 30, env 80 -> 120 (777-790) | KEPT | RUN |
| PWM tip (786-790) | KEPT | |
| LFOs, bend, note bipolar (793-795) | KEPT | |
| last slot attenuated by mod wheel, init lfo4 -> vibr 16 (797-815) | KEPT/TRANSLATED | Help correctly says osc 1+2 (firmware init_patch), manual says vibr |
| modifiers in1/in2/oper (817-824) | KEPT | |
| off (830) | KEPT, IMPRECISE | holds last value. F6 |
| add (831) | KEPT, IMPRECISE | average. F5 |
| prd, attn, max, min, xor (832-836) | KEPT | label "prod" (PRM:120) |
| greater or equal / less or equal (837-840) | KEPT | |
| qtz with = 4 (841-846) | KEPT | RUN |
| lag with = 4, smoothing (847-851) | KEPT | squashes the top, F7 optional |
| volume, scales VCA CV (858-861) | KEPT | |
| mode mono / poly / 2x unison (862-870) | KEPT | plus cyclic |
| legato only in mono (871-877) | TRANSLATED (corrected) | Help: in other voicings legato turns glide off, as code and firmware do |
| portamento only in mono (878-879) | TRANSLATED (corrected) | Help: in poly each voice glides; code VC:233-245 and FW-V:151-170 |
| octave, sounding note unaffected (880-882) | KEPT | RUN |
| tune +-1 semitone (883) | KEPT | RUN |
| spread, thick mono, depth in poly (884-887) | KEPT, IMPRECISE | F9 |
| raga list (888-899) | KEPT | |
| notes outside raga retrigger the previous note (898-899) | TRANSLATED (corrected) | Help "do nothing" matches plug-in (RUN) and firmware AcceptNote |

### Proposed fixes (old -> new, ready to paste)

F1 (TRIG labels and LFO>ENV behaviour; '~' prints as the same right arrow the keys show, in both Help themes)
- old: `pixel| On this theme the keys read FREE, E>LFO and L>ENV.`
  new: `pixel| On this theme the keys read FREE, E~LFO and L~ENV.`
- old: `- ENV>LFO: each new note restarts the LFO.`
  new: `- ENV~LFO: each new note restarts the LFO.`
- old: `- LFO>ENV: the envelope of the same number restarts at the end of each LFO cycle.`
  new: `- LFO~ENV: the envelope of the same number restarts at the end of each LFO cycle, in every voice of the part, even with no key held. With LFO 3 on LFO~ENV the part keeps sounding, as on the hardware.`

F2 (voice LFO drift)
- old: `A part LFO is shared ... The voice LFO runs separately in each voice with a little drift between them: use it for vibrato and richness. Only the voice LFO (lfo 4) has its rate in the modulation matrix.`
  new: `A part LFO is shared by all voices of the part: use it for tremolo or gating, where every note must move together. It can follow the tempo. The voice LFO runs separately in each voice: use it for vibrato and richness. On the hardware the voice LFOs drift a little apart; in Shambika they run in step unless their rate changes from note to note (patch random, velo or note to lfo 4). Only the voice LFO (lfo 4) has its rate in the modulation matrix.`

F3 (SYNC, panel label and example)
- old: `- (3) SYNC: the LFO rate follows the tempo (1/1 to 1/96). Off: free rates 0 to 127, from 0.06 Hz to 100 Hz.`
  new: `- (3) SYNC: the LFO rate follows the tempo, from 1/1 (one cycle a bar) to 1/96; 1/4 is one cycle a beat. Off: free rates 0 to 127, from 0.06 Hz to 100 Hz.`
- add after it: `panel| While SYNC is lit, the knob reads SYNC RATE.`

F4 (voice LFO range)
- old: `- (4) VOICE LFO: one LFO per voice, SHAPE and RATE.`
  new: `- (4) VOICE LFO: one LFO per voice, SHAPE and RATE (0 to 127, 0.06 Hz to 100 Hz). It never follows the tempo.`

F5 + F6 (modifier off and add)
- old: `- off: no output.`
  new: `- off: the modifier stops. mod. 1 to 4 keeps the last value it had (0 if never used).`
- old: `- add, prod (product), attn (in 1 made bipolar, times in 2), max, min, xor.`
  new: `- add (half the sum, so it stays in range), prod (product), attn (in 1 made bipolar, times in 2), max, min, xor.`

F7 (lag, optional)
- old: `- lag: in 1 smoothed by a low-pass set by in 2. Good for smoothing square or s&h LFOs.`
  new: `- lag: in 1 smoothed by a low-pass set by in 2. Good for smoothing square or s&h LFOs. As on the hardware, a small in 2 also lowers the top: with = 4 the output never rises above about half.`

F8 (depth recipe)
- old: `To let the mod wheel or a pedal set an LFO's depth, use a modifier: mod. 1 = lfo 2 attn wheel2, then patch mod. 1 where you want it.`
  new: `To let the mod wheel (or wheel2, or pedal) set an LFO's depth, use a modifier: mod. 1 = lfo 2 attn mwheel, then patch mod. 1 where you want it. mod. 1 only adds, so it also raises the setting by the slot's amount: turn the knob down by as much.`

F9 (spread in poly)
- old: `- (7) SPREAD: ... Thick in mono and 2x unison, where voices share a note; in poly each voice is tuned a little differently.`
  new: `- (7) SPREAD: detunes the part's voices against each other, 0 to 40. Thick in mono and 2x unison, where voices share a note. In poly and cyclic each voice is tuned higher than the one before it by the spread: 40 is about a third of a semitone a step.`

F10 (glide time, optional)
- old: `- (5) GLIDE: portamento time, 0 to 63. In poly, each voice glides from the last note it played.`
  new: `- (5) GLIDE: portamento time, 0 to 63 (up to about 0.75 s, whatever the interval). In poly, each voice glides from the last note it played.`

F11 (raga, optional)
- append to the Scales paragraph: `As on the hardware, bageshree plays the same notes as kafi.`

F12 (YAM VCF line)
- old: `With EXTRAS > YAM on, YAM VCF appears beside the modifiers: VELO sends velocity to the cutoff and KEY adds keyboard tracking (-63 to +63).`
  new: `With EXTRAS > YAM on, YAM VCF appears with the modifiers: VELO sends velocity to the cutoff (0 to 63) and KEY adds keyboard tracking (-63 to +63).`

### Code issues (not Help text)

- C1: voice LFOs (VC:163, 269, 438) start at phase 0 in every voice and share one increment, so the six voice LFOs are sample-identical. The hardware's per-card drift is absent. Either keep Help honest (F2), or add a small per-voice phase/rate offset (that would change the sound vs current presets).
- C2: host-visible value text for "LFO n Trigger" is the raw "env~lfo" / "lfo~env" (PRM:115 via PluginParameters.cpp:116-122): DAWs show a tilde, not an arrow. Suggest host text "env>lfo" / "lfo>env" and keep '~' only for the faceplate font. Host names also differ from faceplate labels (Portamento vs GLIDE, Waveform vs SHAPE, Trigger vs TRIG). Not wrong, but MIDI > Automation Help may want to mention it.
- C3: firmware-faithful quirks verified by RUN (not bugs to fix, documentation only): LFO~ENV retriggers envelopes of idle voices (l2e.cc); modifier "off" freezes its output; "lag" truncation caps the output (lag.cc); a modifier output is unipolar in the matrix.
- C4 (optional parity): the panel MOD page does not mark slot 14 as wheel-scaled; the pixel theme prints "x WHEEL" (PX:1577).

### Unverifiable items

- Amount of drift between voice LFOs on real hardware (manual: "small"); not measurable from source.
- "Thick" / "richness" are sound judgements; mechanism verified, not the taste.
- Hardware rendering of the LFO~ENV on idle voices was not checked on a unit; firmware source FW-P:812-824 has the same code, so READ-equal.

## Audit: seq-clock-midi (Help topics SEQUENCER, CLOCK AND TEMPO, MIDI)

Help file: `plugin/resources/help/help.txt` lines 235-271 (SEQUENCER, CLOCK AND TEMPO) and 302-312 (MIDI).
Paths below are relative to ``. Harnesses and raw output: `<scratch>/seq-scratch/`
(`seq_harness.cc` + `seq_harness.out`: engine linked to `build/libambika_engine.a`; `host_seq.cpp`: hosts the built
VST3 like `plugin_host_test.cpp`, linked with the same objects; `dbg.cc`). Nothing in the repo or build dir was changed;
ninja/cmake were not run.

Abbreviations: HPV = plugin/source/HardwarePanelView.cpp, PFV = plugin/source/PixelFaceplateView.cpp,
PP = plugin/source/PluginProcessor.cpp, PPar = plugin/source/PluginParameters.cpp, PM = plugin/source/PresetManager.cpp,
eng = plugin/engine/engine.cc, part = plugin/engine/part.cc / part.h, par = plugin/engine/parameters.cc,
fw = original firmware (controller/...).

### Claims table

| # | Help line (short) | claim | evidence path:line | READ/RUN | verdict | note |
|---|---|---|---|---|---|---|
| S1 | panel (1) MODE | three modes labelled STEP SEQ, ARPEGGIO, PATTERN | par:155; HPV:2411-2419, 3709-3717 (chips = upper of value names), 1275 fitValue room 8 keeps full words; panel-seq.png | READ | OK | |
| S2 | panel/pixel (1) | STEP SEQ: only step sequences run, keys heard directly | part.h:176 sequencing(); eng:536-545 | READ | OK | |
| S3 | (1) | ARPEGGIO: held keys are arpeggiated | part.cc:517-552 | RUN | OK | seq_harness.out "Directions" |
| S4 | (1) | PATTERN: held key plays note pattern transposed from C4 | part.cc:472 (`note - 60`); engine_test "pattern: steps transposed by the key" | RUN | OK | |
| S5 | pixel (1) | labels STPSQ, ARP, PATT, knob label MODE | PageModel.cpp:162 (ARP, PATT), 183-190 (vowel drop: "step seq"->STPSQ); PFV:1928; pixel-seq.png | READ | OK | |
| S6 | panel (2) | labels DIRECTION, OCTAVE, PATTERN | HPV:2411 | READ | OK | |
| S7 | pixel (2) | labels DIR, OCT, PATTERN | PFV:1928-1929 | READ | OK | |
| S8 | (2) | OCTAVE 1 to 4 | par:329, 491; part.cc:154; fw parameter.cc:717-720 | READ | OK | Help does not say what it does (octaves spanned) |
| S9 | (2) | directions up, down, up&down, played, random, chord (order and spelling) | par:159-161 | READ+RUN | OK | behaviour RUN, matches fw part.cc:959-995 line for line; meanings of played/chord not explained (see fixes) |
| S10 | (2) | PATTERN is the rhythm | part.cc:505-511; controller_tables 22 patterns | READ | OK | count (22) not given |
| S11 | panel (2) | rhythm shown under the row | HPV:2425-2433 ("PATTERN n:  X.X.") | READ | OK | |
| S12 | pixel (2) | rhythm drawn in the ARP PATTERN box | PFV:1930-1953 | READ | OK | playing step is highlighted (not said) |
| S13 | panel (3) / pixel (3) | label DIVIDER / STEP | HPV:2411; PFV:1929 | READ | OK | |
| S14 | (3) | DIVIDER = length of a step | part.cc:388 (midi_clock_tick_per_step[arp_divider]) | READ | OK | |
| S15 | (3) | 1/16 by default | part.h:96 (`arp_divider = 10`), par:166-169 index 10 = "1/16"; fw part.cc:94 | RUN | OK | seq_harness "divider idx 10" |
| S16 | (3) | use 1/12 and 12 steps for triplets | par:166-169 | READ | IMPRECISE | "12 steps" = a LENGTH of 12; say so |
| S17 | panel (4) | LENGTH box: SEQ 1, SEQ 2, NOTES | HPV:2436-2451 | READ | OK | |
| S18 | pixel (4) | LENGTH: SEQ 1, SEQ 2, PATT | PFV:1925-1926 | READ | OK | |
| S19 | (4) | lengths 1 to 32 | par:338-340, 498; part.h:67; fw parameter.cc:738-756 | READ | OK | |
| S20 | panel (4) | BPM and RAGA share the box | HPV:2441-2445 | READ | OK | |
| S21 | (5) | SEQUENCE 1 and 2, one knob per step | HPV:2456-2457; PFV:1990-2003 | READ | OK | |
| S22 | (5) | step values 0 to 255 | par:342-348, 505-506 | READ | OK | |
| S23 | (5) | patch seq. 1 / seq. 2 in MOD page | par:115 ("seq. 1", "seq. 2") | READ | OK | |
| S24 | pixel (6) | PATTERN: drag knob = note; click name cycles rest/note/tie, tie shown "T"; bar = velocity | PFV:2005-2075 | READ | OK | rest shows "REST" |
| S25 | pixel | CLOCK box (BPM), SCALE box (RAGA) top right | PFV:1963-1964 | READ | OK | |
| S26 | panel | press SEQ again; PATT legend lights | HPV:925-930, 1126, 1860 | READ | OK | legend tinted, LED turns blue |
| S27 | panel seq2 (1) | NOTES, dash for a rest | HPV:2375, 776-781 | READ | OK | |
| S28 | panel seq2 (2) | VELOCITY | HPV:2376 | READ | OK | 0-127 (par:353) |
| S29 | panel seq2 (3) | GATE: click cycles rest -> note -> tie | HPV:2377-2401 (set gate=!tie, tie=gate&&!tie) | READ | OK | |
| S30 | panel seq2 (3) | light off/orange/blue for rest/note/tie | HPV:457-458 (ledOn = "ledorange", ledActivity = theme blue), 2385; panel-seq2.png step 12 blue | READ | OK | |
| S31 | Lengths over 16 | hardware has memory for 16 steps per sequence | fw part.h:110-116 | READ | OK | |
| S32 | Lengths over 16 | seq 1 steps 17-32 are seq 2 steps 1-16 and the reverse | part.h:128-131; fw part.h:115-116 | RUN | OK | seq_harness "seq1 17-32 = seq2 1-16 and reverse: yes"; engine_test "32 steps" |
| S33 | Lengths over 16 | pattern over 16 plays seq 1 then seq 2 values as note/velocity pairs | part.h:132-149 | RUN | OK | also: a value of 128+ sets gate (note byte) / tie (velocity byte); not said |
| S34 | Lengths over 16 | Shambika keeps this behaviour | as S32-S33 | RUN | OK | |
| S35 | Lengths over 16 | pages show only steps 1-16 | HPV:2361-2372; PFV:1985-2003 | READ | OK | pixel lights the borrowed knob for steps 17-32 (PFV:1968-1984); panel lights nothing (HPV:2365-2370) |
| S36 | Lengths over 16 | longest non-repeating: 23, 29, 31 = 20677 steps | lcm(23,29,31)=20677 but lcm(29,31,32)=28768 with lengths up to 32 (par:340) | RUN | WRONG | manual's trivia is wrong; maximum of lcm(a,b,c), a,b,c<=32 is 28768 (29, 31, 32) |
| C1 | Clock intro | hardware follows MIDI clock with BPM = ext | fw multi.h:260, parameter.cc:202-206 | READ | OK | |
| C2 | host plays | arp, sequences, synced LFOs follow host tempo and song position | PP:1674-1712; eng:144-176; engine_test "seq 1: starts at the step under the song position", "synced LFO: restarts with the song position" | RUN | OK | |
| C3 | host stopped | MIDI clock reaching the plug-in drives it, if the host passes it on | PP:1771-1791, MidiClock.h; eng:178-208 | RUN | IMPRECISE | engine follows pulses (RUN 200 ms at 150 bpm, pauses without pulses). But VST3 has no MIDI clock events: JUCE VST3 event conversion (third_party/JUCE/.../juce_VST3Common.h:1509-1545) carries notes, poly pressure, sysex, CCs only. RUN: clock sent to the hosted VST3 was ignored (host_seq "MIDI clock 150 bpm": still 0.5 s steps). Only the standalone app (and AU hosts that pass it) can deliver clock. |
| C4 | host stopped | Start, Continue, Stop work as on the hardware | MidiClock.h:38-46; eng:189-208; fw multi.h:227-229, multi.cc:184-203 | RUN (engine) | OK | Continue = Start (restart at step 1) unless a song position came first |
| C5 | host stopped | song position works as on the hardware | MidiClock.h:27-31, 38-40 comment "Explicit SPP is a DAW compatibility extension"; fw has no SPP handling (grep) | READ | WRONG | hardware ignores Song Position; plug-in addition |
| C6 | otherwise | internal clock runs while you play, at the host's tempo | eng:522-533 (first key starts), PP:1680-1683 | READ | OK | |
| C7 | otherwise | BPM knob used only when host gives no tempo | PP:1680-1701 | RUN | OK | host_seq: no playhead -> BPM 60 gives 0.5 s steps |
| C8 | pixel (1) | BPM 40 to 240 | PPar:192-193 | READ | OK | default 120 |
| C9 | pixel (1) | BPM in CLOCK box of MULTI and SEQ pages | PFV:1818-1825, 1963 | READ | OK | |
| C10 | panel (1) | BPM in LENGTH box of SEQ page | HPV:2441-2443 | READ | OK | (not on panel MULTI page: HPV:2614) |
| C11 | pixel (2) | labels GROOVE, AMNT | PFV:1822-1823 | READ | OK | |
| C12 | panel (2) | GROOVE, AMOUNT under INTERNAL CLOCK on MULTI page | HPV:2608-2622 | READ | OK | |
| C13 | (2) | templates swing, shuffle, push, lag, human, monkey | PPar:194-196; eng:95-102 | READ | OK | meanings not given (manual gives them) |
| C14 | (2) | amount 0 to 127 | PPar:197-198; eng:128 | READ | OK | |
| C15 | (2) | nothing happens at amount 0 | eng:699 | RUN | OK | seq_harness "amt 0" straight |
| C16 | (2) | (implied) groove shapes the clock | eng:697-713 only `free_running_` | RUN | IMPRECISE | groove bends only the internal clock; host transport and MIDI clock play straight (RUN: "tpl 0 amt 127 host" 250/250 ms, ext clock 200 ms flat). The panel tooltip says so (HPV:2620-2621), Help does not. |
| C17 | (3) | LATCH label (both themes) | HPV:2614; PFV:1824 | READ | OK | default 4 (PPar:200, fw multi.cc:52) not stated |
| C18 | (3) | LATCH 0 to 8 beats | PPar:199-200; eng:129 | READ | OK | |
| C19 | (3) | internal clock keeps running that many beats after all keys released | eng:684-693 (`idle_ticks_ > release*24`) = fw multi.cc:170-178 | RUN | OK | latch 1: 0.3 s gap kept, 0.6 s gap restarted (120 bpm) |
| C20 | (3) | 0 restarts it at every chord change | as C19 | RUN | OK | latch 0, gap 0.05 s: restarted |
| M1 | Channels | each part listens to its channel or omni (MULTI page) | PPar:181-185; eng mappings receive_channel | READ | OK | |
| M2 | Channels | velocity, aftertouch, bend, wheel, CC2, CC4 are mod sources | part.cc:251-260; par:115-117 | READ | OK | |
| M3 | Channels | they do nothing until patched, except velocity->VCA and bend->pitch (slots 12, 13) | par:49-52 (slots 12,13) | READ | IMPRECISE | the mod wheel also acts unpatched: it always scales slot 14 (voice_card.cc:346-348 = fw voice.cc:270-272), giving vibrato in the starting patch (par:52). MOD topic says so; MIDI line contradicts it. |
| M4 | Channels | CC64 sustains | part.cc:263-275 = fw part.cc:379-392 | READ | OK | |
| M5 | Programs | CC0 0-25 program banks A-Z, 26-51 multi banks | PP:1338-1346; PM:543-550 | RUN | OK | host_seq offline: CC0=1 then PC loads nothing (bank B empty); bank select is global across channels (as fw midi_dispatcher.h:77-79) |
| M6 | Programs | "As on the hardware" | fw midi_dispatcher.h:111-150 | READ | OK | |
| M7 | Programs | PC loads a program into every part on that channel | PP:1265-1275, 1345; PM:668-683 | RUN | OK | PC 11 ch2 -> part 2 only |
| M8 | Programs | multi bank PC loads all parts | PM:676 | READ | OK | (empty multi slot RUN: nothing loaded) |
| M9 | Programs | bank A empty slot falls back to factory program of same number | PM:649-660; 128 factory files controller/data/programs | RUN | OK | PC 7 -> 007.PRO with no MIDI Banks folder |
| M10 | Programs | right-click program/multi in library -> MIDI SLOT | HPV:4146-4148; PFV:3861; MidiSlotMenu.h:20-23 | READ | OK | the slot stores a copy (PM:572-637); ROM programs only into program banks |
| M11 | Programs | host program list = MIDI slot 000-127, bank last chosen, like PC on channel 1 | PP:1355-1376 | RUN | IMPRECISE | correct (CC0=0, host program 20 -> 020.PRO), but the list has a 129th entry "Current setup" (PluginProcessor.h:61, PP:1357) which loads nothing |
| M12 | Programs | OPTIONS > PROGRAM RX turns reception off, per project | PP:1323-1331, 1338, 1366, 2006, 2105; HPV:2910; PFV:3422 | READ | OK | also blocks the host list; pixel caption is lower-case "program rx" (all pixel OPTIONS captions are) |
| M13 | Programs | loading is not sample-accurate | PP:1393-1424 (timer) | READ | OK | offline render uses a prepared bank in the audio thread (PP:640-690); harmless |
| M14 | Automation | every sound and setup control is a host parameter | PPar:85-212 | READ | OK | |
| M15 | Automation | part controls six times, named P1 to P6 | PPar:92, 110 | RUN | OK | "P1 Cutoff", "P2 Volume" found by name |
| M16 | Automation | hardware NRPN edits the part on its channel, as on the hardware | PP:393-424, 1455-1516 vs fw parameter.cc:302-348, part.cc:393-428 | RUN | OK | NRPN 112=50 on ch2 set part 2 volume 50, CC96 incremented to 51 |
| M17 | Automation | patch-editing CCs (MIDI chart CC list) not received | PP:1437-1446; part.cc:251-281 | RUN | IMPRECISE | true, but the hardware's CC list also edits part settings: CC5 glide, CC7 volume, CC68 legato, CC94 tune, CC95 spread, CC102-107 arp/seq mode, direction, octave, pattern, divider, voicing (fw parameter.cc:275-300 + part params 42-57). RUN: CC7=10 left volume unchanged. "patch editing" undersells it. |

### Reverse sweep

| Item (code) | Where | Help covers? |
|---|---|---|
| Arp/Seq Mode, Arp Direction, Arp Octaves, Arp Pattern, Arp/Seq Step (host names) | par:325-333 | yes (SEQUENCER (1)-(3)); host names differ ("Arp/Seq Step" = DIVIDER/STEP) - fine |
| Seq 1/2/Pattern Length | par:337-341 | yes (4) |
| Seq 1/2 Step 1-16 | par:342-349 | yes (5) |
| Pattern Note/Velocity/Gate/Tie 1-16 | par:351-361 | yes (panel seq2, pixel (6)) |
| 22 arp rhythms named 1-22 | par:369-376, controller_tables.h:21 | partly: count not given |
| Meaning of played and chord directions | part.cc:524-544 | NO (manual explains) |
| Arpeggio starts on its 2nd note after a (re)start (hardware quirk) | part.cc:522-524; fw part.cc:886+ | NO (RUN: up from keys 60/64/67 plays 64 67 60...) |
| Playing-step lights over step knobs (panel, pixel) | HPV:2365-2370; PFV:1966-2003 | NO |
| Pixel: steps 17-32 light the borrowed knob | PFV:1966-1984 | NO |
| Pixel: ARP PATTERN box highlights the playing step; number in band | PFV:1932-1950 | partly |
| Panel LCD on SEQ page: seq 1/2 (and note/vel) bar graphs | panel-seq.png, panel-seq2.png | NO (minor) |
| Panel hints "CLICK A VALUE, THEN DRAG OR WHEEL", "STEPS PLAYED PER LANE" | HPV:2434, 2452 | n/a (self-explaining) |
| BPM / Groove / Groove Amount / Clock Latch (host names) | PPar:192-200 | yes (CLOCK AND TEMPO) |
| LATCH default 4, BPM default 120 | PPar:193, 200 | NO (minor) |
| Groove = internal clock only | eng:697-713; HPV:2621 tooltip | NO (see C16) |
| Groove template meanings | eng:95-102 | NO (manual explains) |
| MIDI clock auto-detect, 0.5 s timeout after Stop before internal clock returns; pause on missing pulses | MidiClock.h:34-37; PP:1703-1708 | partly ("MIDI clock reaching the plug-in drives it") |
| Song Position Pointer (plug-in addition) | MidiClock.h:27-31 | mis-described as hardware (C5) |
| VST3 cannot carry MIDI clock | JUCE juce_VST3Common.h:1509-1545 | NO (C3) |
| Per-part MIDI channel "omni"/1-16 | PPar:181-185 | yes (MIDI, MULTI) |
| CC1/2/4/64 | part.cc:251-281 | yes |
| CC120/121/123 (all sound off, reset controllers, all notes off) | eng:602-625 | no (standard; fine) |
| CC124-127 channel-mode messages: ignored (hardware: omni off sets channel, omni on sets omni, mono/poly on sets voicing: fw multi.h:191-217, part.cc:574-582) | eng:621-623 default | NO |
| CC32 ignored | PP:1444 | no (fine) |
| CC6/38/96/97/98/99 NRPN | PP:1455-1516 | yes (no protocol details) |
| NRPN always received (hardware has an NRPN RX system switch, fw part.cc:425) | PP:1455 | NO (OPTIONS says system prefs do not apply - acceptable) |
| Bank select is global, not per channel | PP:1287-1291 | NO (as hardware; minor) |
| CC0 52-127: following PC ignored | PP:1344 | NO (minor) |
| Host program list entry 128 "Current setup" | PP:1357; PluginProcessor.h:61 | NO (M11) |
| MIDI SLOT submenus: "Select PROGRAM bank (CC0 0-25)", "ROM fallback", "ROM: name", "Empty", "Invalid occupied slot"; slot = copy in <preset folder>/MIDI Banks/Programs|Multis/<letter>/NNN | MidiSlotMenu.h:28-62; PM:543-551 | partly (where slots live, copy semantics not said) |
| OPTIONS PROGRAM RX (panel "PROGRAM RX", pixel "program rx") | HPV:2910; PFV:3422 | yes |

### Manual table (manual.md 884-1043, 1337-1506)

| Manual item | Verdict | Note |
|---|---|---|
| Sequencer: 2 step sequences up to 32, routable as mod sources | KEPT | S19-S23 |
| 1 note pattern up to 32 | KEPT | |
| All parts follow one global clock; each part its own subdivision and lengths (polyrhythm) | MISSING | Help never says the clock is shared and DIVIDER/lengths are per part |
| 3 modes step seq / arpeggio / pattern, pattern original pitch at C4 | KEPT | S1-S5 |
| a/seq, dire, rang, patt, grid, len1/len2/lenp | TRANSLATED | MODE, DIRECTION/DIR, OCTAVE/OCT, PATTERN, DIVIDER/STEP, LENGTH |
| Directions incl. "played follows the order keys were played", "chord retriggers the whole chord at each step" | MISSING | names kept, meanings lost |
| rang (manual says "Arpeggiator direction", a typo) | TRANSLATED | OCTAVE 1-4; meaning (octaves spanned) not said |
| grid 1/16 default (x0x), 1/12 + 12 steps for triplets, SID-style fast arps | KEPT (partly) | S15-S16; SID trivia dropped (fine) |
| Memory sharing over 16 steps (len 18 example, 32/32, notes over 16 scramble seq 1) | KEPT | S31-S34; manual's "last 16 steps of seq 1 will be the first 2 steps of seq 2" is a manual typo, Help is right |
| Sequence editor: columns, encoder scroll | TRANSLATED | knob rows / panel PATT sub-page |
| Velocity knob ccw = mute, middle = tie | TRANSLATED | GATE keys (panel), click name (pixel) |
| Dots marking where shorter sequences restart | NOT-ON-PLUGIN | replaced by playing-step lights, which Help does not mention |
| Trivia 20677 steps (23/29/31), 1 hour at 86 bpm | KEPT, but WRONG | S36: 29/31/32 gives 28768 |
| Multi settings saved in a multi | KEPT | WELCOME "A multi is ... the clock" |
| bpm, "ext" for MIDI clock | TRANSLATED | CLOCK AND TEMPO + NOT ON THE PLUG-IN "MIDI clock as BPM ext" |
| groove templates with meanings (swing 1/8 pairs, shuffle 1/16 pairs, push, lag, human, monkey) | MISSING (meanings) | names kept |
| groove only with amnt non-zero | KEPT | C15 |
| amnt | KEPT | |
| ltch: beats the internal clock keeps running; 0 restarts each chord; 1 beat keeps flow if chord changes < 1 beat | KEPT | C19-C20 RUN |
| Performance page (S7), customisation, encoder C4 note | NOT-ON-PLUGIN | Help "Not yet: The performance page (S7)" |
| MIDI implementation chart link | NOT-ON-PLUGIN | fine |
| Program changes: program to parts on that channel, multi to all; banks 0-25 / 26-51; examples | KEPT | M5-M9 RUN |
| External clock needs tempo = ext | TRANSLATED | but see C3 (VST3 cannot carry clock) |
| Wheel/breath/foot/aftertouch need patching; use a modifier for LFO depth | KEPT | MIDI + MOD topics (modifier example in MOD) |
| CC page: synthesis parameters by CC, 0-127 scaled to full range | NOT-ON-PLUGIN | Help says not received + "Not yet"; wording too narrow (M17) |
| NRPN: 0-111 patch, 112-192 part data; MSB+LSB for signed / >127, 2's complement; example tuning -13 = NRPN 114 | KEPT (behaviour) / MISSING (how-to) | M16 RUN; Help gives no address map or MSB/LSB rule, so a user cannot use it without the manual |
| SysEx dumps, requests, PEEK/POKE | NOT-ON-PLUGIN | NOT ON THE PLUG-IN: SysEx over MIDI not received, .syx files load in library |

### Proposed fixes (old -> new, ready to paste)

1. Lengths over 16, last line (S36, WRONG)
   - old: `The longest pattern that never repeats: 23, 29 and 31 steps, which is 20677 steps.`
   - new: `The longest cycle before everything repeats: lengths 29, 31 and 32, which is 28768 steps. (The hardware manual gives 23, 29 and 31, which is only 20677.)`

2. CLOCK AND TEMPO, MIDI clock bullet (C3, C5)
   - old: `- While the host is stopped, MIDI clock reaching the plug-in drives it, if the host passes it on. Start, Continue, Stop and song position work as on the hardware.`
   - new: `- While the host is stopped, MIDI clock reaching the plug-in drives it. The VST3 format cannot carry MIDI clock, so in practice this is the standalone app (or an AU host that passes clock on). Start, Continue and Stop work as on the hardware: Continue starts again from step 1. Song position, which the hardware ignores, is also followed.`

3. CLOCK AND TEMPO, groove (C16, C13). Replace both theme lines:
   - old (pixel): `pixel| - (2) GROOVE and AMNT: swing, shuffle, push, lag, human or monkey, and how much (0 to 127). Nothing happens while the amount is 0.`
   - new (pixel): `pixel| - (2) GROOVE and AMNT: swing (uneven pairs of eighths), shuffle (uneven pairs of sixteenths), push, lag, human (humanised) or monkey (humanised and shuffled), and how much (0 to 127). Nothing happens while the amount is 0. The groove bends only the internal clock: the host's tempo and MIDI clock play straight.`
   - old (panel): `panel| - (2) GROOVE and AMOUNT, under INTERNAL CLOCK on the MULTI page: swing, shuffle, push, lag, human or monkey, and how much (0 to 127). Nothing happens while AMOUNT is 0.`
   - new (panel): `panel| - (2) GROOVE and AMOUNT, under INTERNAL CLOCK on the MULTI page: swing (uneven pairs of eighths), shuffle (uneven pairs of sixteenths), push, lag, human (humanised) or monkey (humanised and shuffled), and how much (0 to 127). Nothing happens while AMOUNT is 0. The groove bends only the internal clock: the host's tempo and MIDI clock play straight.`

4. CLOCK AND TEMPO, LATCH (C17, optional)
   - old: `- (3) LATCH: how many beats (0 to 8) the internal clock keeps running after you release all keys, so the arpeggio does not restart at each chord change. 0 restarts it every time, as many vintage synths do.`
   - new: `- (3) LATCH: how many beats (0 to 8, 4 at first) the internal clock keeps running after you release all keys, so the arpeggio does not restart at each chord change. 0 restarts it every time, as many vintage synths do.`

5. SEQUENCER (2), directions and octave (S8, S9, manual MISSING). Replace the two theme lines:
   - old (panel): `panel| - (2) DIRECTION, OCTAVE (1 to 4) and PATTERN of the arpeggiator. Directions: up, down, up&down, played, random, chord. PATTERN is the rhythm, shown under the row.`
   - new (panel): `panel| - (2) DIRECTION, OCTAVE and PATTERN of the arpeggiator. Directions: up, down, up&down, played (in the order you pressed the keys), random, chord (the whole chord at each step). OCTAVE: how many octaves the arpeggio climbs, 1 to 4. PATTERN is the rhythm, one of 22, shown under the row.`
   - old (pixel): `pixel| - (2) DIR, OCT (1 to 4) and PATTERN of the arpeggiator. Directions: up, down, up&down, played, random, chord. PATTERN is the rhythm, drawn in the ARP PATTERN box.`
   - new (pixel): `pixel| - (2) DIR, OCT and PATTERN of the arpeggiator. Directions: up, down, up&down, played (in the order you pressed the keys), random, chord (the whole chord at each step). OCT: how many octaves the arpeggio climbs, 1 to 4. PATTERN is the rhythm, one of 22, drawn in the ARP PATTERN box.`
   - add after the (5) bullet (both themes): `As on the hardware, an arpeggio that starts again begins on its second note.`

6. SEQUENCER (3), triplets (S16). Both theme lines, same edit:
   - old: `... 1/16 by default; use 1/12 and 12 steps for triplets.`
   - new: `... 1/16 by default; for triplets use 1/12 and a LENGTH of 12.`

7. SEQUENCER, shared clock and step lights (manual MISSING, reverse sweep). Add after the (5) bullet:
   - new: `Each part has its own DIVIDER and lengths, but all parts follow the same clock, so parts can run against each other in different meters. The light over a step knob shows the step playing.`
   - optional pixel-only add: `pixel| Past step 16 the light moves to the knob whose value the step borrows (see Lengths over 16).`

8. Lengths over 16, note pattern sentence (S33, optional precision)
   - old: `A note pattern over 16 steps plays the values of sequence 1 (then sequence 2) as notes, two values per step: note and velocity.`
   - new: `A note pattern over 16 steps plays the values of sequence 1 (then sequence 2) as notes, two values per step: note and velocity. A value of 128 or more also turns on the step's note (first value) or tie (second value).`

9. MIDI, Channels and notes (M3)
   - old: `... they do nothing until patched in the MOD page, except velocity on the VCA and bend on pitch in the starting patch (slots 12 and 13). The hold pedal (CC64) sustains notes.`
   - new: `... they do nothing until patched in the MOD page, except velocity on the VCA and bend on pitch in the starting patch (slots 12 and 13), and the mod wheel, which always scales slot 14 (vibrato in the starting patch). The hold pedal (CC64) sustains notes.`

10. MIDI, host program list (M11)
   - old: `The host's program list (MIDI slot 000 to 127) loads a slot of the bank last chosen, as a program change on channel 1 would.`
   - new: `The host's program list (MIDI slot 000 to 127) loads a slot of the bank last chosen, as a program change on channel 1 would; its last entry, Current setup, loads nothing. A slot holds a copy of the preset, kept in the MIDI Banks folder inside the preset folder: saving the preset again does not change the slot.`

11. MIDI, CCs not received (M17, reverse sweep CC124-127)
   - old: `Its patch editing control changes (the CC list of its MIDI chart) are not received: use NRPN or automation.`
   - new: `The control changes of its MIDI chart, which edit the sound and part settings (for example CC7 volume and CC5 glide), are not received: use NRPN or automation. Omni and mono/poly mode messages (CC124 to CC127) are ignored too.`

12. MIDI, NRPN how-to (manual MISSING). Add after the NRPN sentence:
   - new: `NRPN numbers 0 to 111 address the patch, 112 to 127 the part settings and 128 to 191 the sequences, in the hardware's byte order. Send the number with CC99 and CC98, then the value with CC6 and CC38: CC6 = 1 adds 128, for values above 127; negative values count down from 256. CC96 and CC97 step the value up or down.`

### Code issues (not Help text)

1. VST3 build cannot receive MIDI clock at all (JUCE VST3 event list has no clock/start/stop/SPP: third_party/JUCE/modules/juce_audio_processors_headless/format_types/juce_VST3Common.h:1509-1545). The whole MidiClockFollower path (MidiClock.h, PP:1771-1791) is reachable only from the standalone app and AU. Not a bug, but worth knowing; Help must not promise it in DAWs (fix 2).
2. Panel SEQ page lights no step when a sequence plays steps 17-32 (HPV:2365-2370 compares only i == playing, 0-15); the pixel theme lights the borrowed knob (PFV:1966-1984). Minor theme inconsistency.
3. Channel-mode messages CC124-127 are dropped (eng:621-623 default case; Part::ControlChange has no case); the hardware handles Omni Off/On (sets the part channel) and Mono/Poly On (sets voicing), fw multi.h:191-217, part.cc:574-582. Either implement or document (fix 11).
4. `ambika_plugin_host_test --program-check` FAILS on Linux headless (5 failures, also with the real HOME): the hosted plug-in's own timer (PP:488, delivery in PP:1385-1424) needs its message loop, which the test pumps only on Windows (plugin_host_test.cpp:855-867). Same in my harness: realtime program changes and NRPN publishing never complete. `--offline-program-check` passes, and offline delivery verified every bank/program claim. Test-harness limitation, not a plug-in bug, but the test should be marked Windows-only or pump the loop.
5. Low confidence: in offline (prepared-bank) delivery, `getCurrentProgram()` stayed 128 after a program change on MIDI channel 1 (host_seq offline run), while the realtime path updates the selector for channel 1 (PP:1340-1343). Only matters if a host displays the current program during an offline bounce.

### Unverifiable items

- AU hosts passing MIDI clock to the instrument (no macOS here).
- Standalone app MIDI clock from a real MIDI input (not run; JUCE standalone forwards all MIDI, by reading).
- Realtime (message-thread) program loading and NRPN publishing to the host could not be exercised headless on Linux (code issue 4); behaviour verified through the offline path and the engine instead.
- Exact on-screen glyph rendering of panel drop-down texts (UP&DOWN etc.) not checked beyond the screenshots in plugin/resources/help.

### Run log (summary)

- seq_harness (engine): directions with keys 67, 60, 64, octave 1/2 (all six match firmware algorithm; up starts on 2nd note); divider default index 10 (1/16); latch 0/1/4 restart behaviour; groove free vs host (host straight); external clock 150 bpm -> 200 ms steps, groove ignored, pause without pulses, Stop releases keys; memory sharing; lcm values.
- ambika_engine_test (existing binary): arp, count-in, pattern, 32-step sharing, song position, latch, groove tables, external clock all PASS.
- host_seq offline (built VST3): PC 7 ch1 -> 007.PRO (bank A ROM fallback), PC 11 ch2 -> part 2 only, CC0=1/26 + PC on empty slots -> nothing, CC0 on ch3 applies to ch1 PC (global bank), host program 20 -> 020.PRO, host program 128 -> nothing, NRPN 112=50 on ch2 -> part 2 volume 50, CC96 -> 51, CC7 ignored.
- host_seq clock (built VST3, realtime): BPM knob 60 with no playhead -> 0.5 s steps; MIDI clock 150 bpm ignored by the VST3; swing 127 at 60 bpm -> 0.62/0.38 s.

## Area audit: multi-library (PARTS AND VOICES, LIBRARY)

Help: plugin/resources/help/help.txt lines 69-91 (PARTS AND VOICES) and 273-300 (LIBRARY).
Paths below are relative to plugin unless they start with controller/.
Short names: HPV = source/HardwarePanelView.cpp, PFV = source/PixelFaceplateView.cpp, PM = source/PresetManager.cpp, SC = source/StorageClipboard.h, PP = source/PluginProcessor.cpp, PPar = source/PluginParameters.cpp, PS = source/PresetSort.h, ENG = engine/engine.cc.

Run harnesses (scratch dir <scratch>/multi-scratch/):
- alloc_test.cc: engine voice allocation, linked to build/libambika_engine.a, ambika_engine_test flags. 13 checks, 0 failures. Output reproduced in notes.
- lib_test.cpp (build.sh): processor + PresetManager + StorageClipboard, linked to the ambika_ui_test objects. It follows the view code paths (HPV:640-657 and PFV:4462-4479 for LOAD, the INIT lambdas). 3 FAIL results, all of them Help or code findings (see C-1, C-2, C-3).
- The existing `ambika_ui_test --clipboard` (69 checks, 0 failures) and `ambika_preset_test` (OK) were also run.
- The help pictures panel-multi.png, pixel-multi.png, panel-library.png and pixel-library.png were checked for the label text drawn.

### Claims table

| # | Help line (short) | claim | evidence | READ/RUN | verdict | note |
|---|---|---|---|---|---|---|
| 1 | 72 intro | hardware voice allocation page is S6 | manual.md:204 | READ | OK | |
| 2 | 72 | MULTI page shows all six voices and parts | HPV:2467-2611; PFV:1683-1897 | READ | OK | |
| 3 | 73 panel (1) | label VOICES (box), row PART | HPV:2467, 2481 | READ+png | OK | |
| 4 | 74 pixel (1) | labels VOICE 1..6, PART | PFV:1690, 1739 | READ+png | OK | |
| 5 | 73/74 | values: a part or off | PPar:138-144 ("off","part 1".."part 6") | READ | OK | |
| 6 | 73/74 | a voice belongs to one part only | one choice param per voice, PPar:141; ENG SetVoiceAssignment | READ | OK | Unlike the hardware, picking a part takes the voice from its old part. You do not de-assign first. |
| 7 | 73/74 | more voices = more polyphony | Part::AssignVoices | READ | OK | |
| 8 | 75 (2) | OUTPUT labels MIX / OWN | HPV:2505 (panel row "OUTPUT"); PFV:1708-1709 (pixel has no OUTPUT label, only the MIX/OWN keys) | READ+png | IMPRECISE | The pixel theme has no "OUTPUT" text. |
| 9 | 75 | MIX = main output, OWN = own output | PP:1655-1666 | READ | OK | |
| 10 | 75 | OWN needs EXTRAS > OWN OUTS | PP:1664; Extras.cpp label "OWN OUTS" | READ | OK | |
| 11 | 75 | greyed (panel) / struck through (pixel) while off | HPV:2505-2506 (chipCell enabled flag); PFV:1710-1711 | READ+png | OK | |
| 12 | 75 | needs host bus enabled | PP:1659-1665 | READ | OK | Otherwise the voice stays in the main mix. |
| 13 | 76 panel (3) | label FILTER, cards SVF/4P/SMR4 | HPV:2481, 2496, 2510 | READ+png | OK | |
| 14 | 76 | POLE MIX and FLAVOUR rows | HPV:2541-2544 | READ | IMPRECISE | Greyed unless the voice has the 4P card and EXTRAS > 4P MODES is on. Help does not say. |
| 15 | 76 | JUMPER 24 or 12 dB | HPV:2551 ("24","12"), 2564 | READ | OK | Greyed unless the voice has the SMR4 card. |
| 16 | 77 pixel (3) | label CARD, SVF/4P/SMR4 | PFV:1744, 1748 (Buttons) | READ+png | OK | |
| 17 | 77 | the arrow opens the card settings: POLE MIX/FLAVOUR or jumper | PFV:1757-1774, 3088-3150 | READ | IMPRECISE | For a 4P card it opens only with EXTRAS > 4P MODES on. Otherwise you get a notice. |
| 18 | 78 panel (4) | box PARTS: MIDI channel omni/1-16, lowest/highest key | HPV:2573, 2581-2589; PPar:181-185 | READ+png | OK | Rows read MIDI CHANNEL, KEY LOW, KEY HIGH. |
| 19 | 78/79 | parts share a channel: split by ranges, layer with same range | ENG:515-545; engine.h:76-84 | RUN | OK | alloc_test default checks |
| 20 | 79 pixel (4) | box MIDI CHANNELS AND KEY RANGES; channel click opens list | PFV:1828, 1846-1861 | READ+png | OK | |
| 21 | 79 | range drawn as a bar with the program name | PFV:1863-1873 | READ+png | IMPRECISE | An inverted range draws no lit keys at all (see code issue K-2). |
| 22 | 80 panel (5) | KEY RANGES: drag a bar end | HPV:2627-2669, 4365-4372, 4464-4472 | READ+png | IMPRECISE | Only the first two parts that have voices get a bar (HPV:2642 `shown < 2`). An inverted range draws as one key (HPV:2649). |
| 23 | 81 pixel (5) | PART 1..6 boxes, LOW and HIGH | PFV:1883-1895 | READ+png | OK | |
| 24 | 82 (6) | clock and groove | HPV:2608-2624 (INTERNAL CLOCK: GROOVE, AMOUNT, LATCH); PFV:1813-1824 (CLOCK: BPM, GROOVE, AMNT, LATCH) | READ+png | OK | |
| 25 | 83 (7) | needs EXTRAS > VOICING | PP:1202-1203; Extras.cpp "VOICING" | READ | OK | |
| 26 | 83 | a note can take any voice of the parts that receive its channel and key; each plays its own part's sound | ENG:406-415, 530-541 | RUN | OK | cyclic over parts 1+2 on one channel: voices 1 2 3 4 5 6 1 2 |
| 27 | 83 | a part that arpeggiates or plays its pattern keeps to its own voices | ENG:447-453 (PartNoteOn allowed = own voices); part.h:176 | RUN | OK | Step sequencer mode counts as playing direct (sequencing() = arp mode not STEP). |
| 28 | 83 | CYCLIC: voices 1 to 6 in turn | ENG:462-477 | RUN | IMPRECISE | It skips voices that may not play the note, goes on from where it stopped, and cuts a voice that is still sounding. |
| 29 | 83 | POLY: free voice "played longest ago", else voice of oldest note | ENG:478-497, 383 (age set at release) | RUN | IMPRECISE | It takes the voice that has been free longest. A voice used long ago but released just now is not chosen (RUN: after releasing voice 1, the next note took voice 4). The oldest-note steal is OK (RUN). |
| 30 | 83 | G.UNISON stacks that many voices; needs EXTRAS > GLOBAL UNISON | ENG:469; PP:1204-1205; PPar:190-191 (1..6) | RUN | IMPRECISE | Works only in CYCLIC and POLY (RUN: PER PART + 3 still gave one voice per part). The stacked voices are detuned by the part's SPREAD (part.cc:356). Pixel greys G.UNI in PER PART (PFV:1785). |
| 31 | 83 | PER PART or VOICING off: each part uses its own voices and VOICING, as the hardware | PP:1202; ENG:542-545 | READ | OK | It is not said that in CYCLIC/POLY the parts' VOICING is ignored. |
| 32 | 83 | panel labels: VOICE ALLOCATION, values CYCLIC/POLY/PER PART, G.UNISON | HPV:2606, 2614, 2617; PPar:188-189; PageModel fitValue upper-cases | READ+png | OK | The cell itself reads ALLOCATION. |
| 33 | 84 pixel | keys read PART, CYCL, POLY; G.UNI | PageModel.cpp:162; PFV:883-895, 1784-1785 | READ+png | OK | The keys are labelled MODE (PFV:1784). |
| 34 | 85 pixel (8) | EDIT opens SYNTH page for that voice's part | PFV:1712-1719 | READ | OK | |
| 35 | 87 | inverted range plays the keys outside, as hardware | engine.h:79-84 = controller/multi.h:47-52 | RUN | OK | Both end keys play too (RUN: low 72 / high 48 plays 40, 48, 72, 80 and not 49, 60, 71). |
| 36 | 89 | as hardware: voices 1/3/5 on part 1 (ch 1), 2/4/6 part 2 (ch 2) | PPar:141-144, 185; controller/multi.cc:42-49 | RUN | OK | Parts 3-6 default to channels 3-6, as on the hardware. |
| 37 | 89 | ALL ON 1 needs EXTRAS > VOICE LAYOUT, set in OPTIONS | HPV:2790-2806; PFV:3330-3339; PM:1588-1614 | RUN | IMPRECISE | ALL ON 1 also sets every part to omni (RUN: channels 0 0 0 0 0 0). SPLIT 1/2 sets channels 1-6 again. |
| 38 | 91 | PART keys choose the edited part | HPV:1753; PFV PART box | READ | OK | |
| 39 | 276 | presets in Documents/Shambika/Presets unless OPTIONS; host saves state | PresetManager.h:140-142 | READ | OK | |
| 40 | 277 pixel | library = PRESET page | PFV page key PRESET (png) | READ+png | OK | |
| 41 | 278 (1) | TYPE: ALL, PATCH, SEQ, PROG, MULTI | PS:94-101, 107 | READ+png | OK | The panel draws no "TYPE" label on that row (only the list column is headed TYPE). The pixel band reads SEARCH / TYPE. |
| 42 | 278 | PATCH = sound only | PM:26-31 (TARGET_PATCH) | READ | OK | |
| 43 | 278 | SEQ = sequences and arpeggiator only | AmbikaImport.cpp:306-315; PM:26-31 | RUN | IMPRECISE | A SEQ also carries the part's VOICING (byte 15 of the hardware's sequence object), as on the hardware, but not the SEQ MODE. RUN: VOICING restored by a SEQ load. |
| 44 | 278 | PROG = a whole part | PM:1309 applyFilter, 1409 captureFilter | RUN | IMPRECISE | A program also stores and sets the filter card, 4P mode and flavour of the part's voices (RUN: SMR4 on voice 1 came back with the program). |
| 45 | 278 | MULTI = all parts and voice setup | PM:374-393 | READ | OK | It also holds channels, key ranges, clock, cards and EXTRAS (WELCOME says so). OUT GAIN is not included. |
| 46 | 279/280 (2) | click selects; double-click, Enter, LOAD loads into edited part; multi into all | HPV:4535-4551, 640-657, 4874-4878; PFV:2329-2330, 4362-4366 | READ | OK | |
| 47 | 279/280 | Up/Down move; Escape clears selection | HPV:4858-4873; PFV:4350-4378 | READ | OK | |
| 48 | 279/280 | click a heading to sort | HPV:3195-3215; PFV:2370-2377; PS:46-58 | READ | OK | PRESET toggles A-Z / Z-A, AUTHOR toggles, TAGS and TYPE pick their order. |
| 49 | 280 pixel | DETAILS box describes the selected preset | PFV:2410-2448 | READ+png | OK | |
| 50 | 281 panel (3) | ACTIONS keys LOAD, TO PART, FOLDER, INIT, RESCAN, EDIT, DELETE, IMPORT, SAVE AS | HPV:3273-3313 | READ+png | OK | |
| 51 | 281 | TO PART: Ambika file into part, .MUL into all | HPV:711-727; PM:1219+ | READ | OK | Stores no version (no snapshot call), unlike LOAD. |
| 52 | 281 | INIT: edited part to starting program | HPV:3283-3289 | READ | OK | |
| 53 | 281/282 | EDIT: name, tags, author | PresetEditPopup.h; HPV:2947-2960 | READ | OK | Greyed for ROM presets. |
| 54 | 281/282 | DELETE press twice (SURE? on pixel), file to trash | HPV:672-690; PFV:2523, 4637-4664 | READ | OK | ROM presets cannot be deleted. |
| 55 | 281 | IMPORT: Ambika files into library | HPV:730-748; PM:1950-1999 | READ | OK | They go into an "Imported" subfolder, tagged Ambika. |
| 56 | 282 pixel (3) | PRESET: LOAD, EDIT, DELETE, FOLDER, RESCAN, SAVE AS | PFV:2508-2530 | READ+png | OK | |
| 57 | 283 (4) | VERSIONS for the edited part | HPV:3318-3332; PFV:2455-2482 | READ | IMPRECISE | MULTI has one history for the whole instrument. |
| 58 | 283 | one clipboard per type shared by all parts | SC:121-155, 287-291 | RUN | OK | ui_test --clipboard |
| 59 | 283 | SWAP exchanges part and clipboard | SC:142-153 | RUN | OK | With an empty clipboard it only copies ("COPIED ... (CLIPBOARD WAS EMPTY)"). |
| 60 | 283 | << >> undo/redo; << keeps state so >> returns | SC:175-185 | RUN | OK | ui_test --clipboard |
| 61 | 283 | KEEP stores current state as a version | SC:240-242 | RUN | OK | |
| 62 | 283 | PASTE, SWAP, INIT and a load over unsaved changes store a version first, so << brings it back | SC:130-153, 259-263; HPV:649, 3286, 2821, 2826; PFV:4471, 3236, 3243; PM:409-413 | RUN | IMPRECISE | The version goes into the history of the type loaded or INIT'd. So << brings it back only when TYPE shows that type. RUN: TYPE ALL then << after a PATCH load gave "NO EARLIER VERSION", while TYPE PATCH restored it. INIT ALL PARTS needs TYPE MULTI. A multi load on an instance where no multi was loaded yet stores nothing (RUN, see C-2). TO PART stores nothing. |
| 63 | 283 | PREV and NEXT do not | HPV:2026-2047; PFV:4481-4495 | READ | OK | |
| 64 | 283 | type = TYPE filter, ALL = PROG | SC:61-64 | READ | OK | |
| 65 | 283 | clipboards and versions are not saved | SC header; ui_test check | RUN | OK | |
| 66 | 284 pixel | strip shows type, part, version | PFV:2463-2465 ("PROGRAM PT1 V0"; MULTI has no part) | READ+png | OK | |
| 67 | 285 panel (5) | TAGS, ORIGIN (ALL, USER, ROM, AMBIKA), SEARCH (name, tags, author) | HPV:3071-3140; PS:207-226 | READ+png | IMPRECISE | The panel draws no "ORIGIN" label, only the row ALL USER ROM AMBIKA. The search also matches the comment and the MIDI slot (HPV:600-604). One tag at a time on the panel. |
| 68 | 285 | click SEARCH, type, Enter or Escape | HPV:4840-4855 | READ | OK | Enter or Escape ends typing and keeps the text. At most 16 characters. |
| 69 | 286 pixel (5) | TAGS filter; ORIGIN in strip cycles ALL/USER/ROM/AMBIKA | PFV:2382-2404, 4417-4419 | READ+png | IMPRECISE | You can light several tags; a preset must have all of them. |
| 70 | 287 pixel (6) | just type to search; Escape clears it | PFV:4367-4383 | READ | IMPRECISE | With a preset selected, the first Escape clears the selection and the second clears the search. |
| 71 | 288 pixel (7) | IMPORT AMBIKA FILES: TO PART / TO LIBRARY | PFV:2534-2540 | READ+png | OK | |
| 72 | 291/292 | SAVE overwrites the program file; ROM, imported or unsaved opens the dialog/page | HPV:1894-1896; PFV:1212, 4497-4507; PS:150-156 | READ | OK | |
| 73 | 291/292 | Shift-click SAVE or SAVE AS: type, name (16 letters), tags, author; Tab moves | HPV:5481-5600, 4798-4801; PFV:2560-2613, 4317-4329 | READ | IMPRECISE | Panel names take A-Z, 0-9, space and - only (HPV:5483, 4789). An existing name turns SAVE AS into REPLACE (press again) (HPV:5703-5707; PFV:4732-4737). The dialog's own SAVE writes the current file of the chosen type. None of this is in Help. |
| 74 | 294 | right-click or Shift-F10: LOAD, EDIT, DELETE (own only), MIDI SLOT (programs, multis) | HPV:4041-4050, 4198, 4765-4779; PFV:3758-3767, 3894, 4269-4283 | READ | IMPRECISE | The wording could read as if LOAD were for your own presets only. DELETE asks CONFIRM DELETE or CANCEL. |
| 75 | 296 panel | OPTIONS > INIT: PART / ALL PARTS | HPV:2813-2830 | READ | IMPRECISE | The key reads "PART n" (HPV:2817). |
| 76 | 296/297 | ALL PARTS: every part, routing, key ranges, clock, outputs, EXTRAS default; cards stay | PM:1537-1586 | RUN | IMPRECISE | It also resets VOICE ALLOCATION, G.UNISON, channels (via the layout) and the 4P POLE MIX and FLAVOUR (RUN: polemix 5 -> 0; card kept). The VOICE LAYOUT option is kept. |
| 77 | 297 pixel | INIT popup keys INIT PART / INIT ALL PARTS | PFV:3227-3245 ("INIT PART n") | READ | OK | |
| 78 | 296/297 | either stores a version, so << brings it back | HPV:2821, 2826; PFV:3236, 3243 | RUN | IMPRECISE | INIT ALL PARTS is stored as a MULTI version: << works with TYPE MULTI, not ALL (RUN). OUT GAIN does not come back (RUN; not in multiParameterIds). |
| 79 | 300 | .PAT .SEQ .PRO .MUL and .syx load or import | AmbikaImport.h:62; PM:1219+, 1950+ | READ | OK | |
| 80 | 300 | IMPORT AS = YAM for YAM firmware files | PM:77, 1286, 1993 | READ | IMPRECISE | The setting is read when you load or import. An imported file keeps the setting it was imported with. |

### Reverse sweep

| item (theme) | code | Help covers? |
|---|---|---|
| Voice PART list (off, part 1-6), both | PPar:138-144 | yes (1) |
| Voice OUTPUT MIX/OWN, both | PPar:147-148 | yes (2) |
| Voice card SVF/4P/SMR4, both; POLE MIX, FLAVOUR, JUMPER (panel rows / pixel arrow list "JUMPER 24 db 4-pole / 12 db 2-pole", "POLE MIX", "FLAVOUR") | HPV:2481-2569; PFV:3088-3150 | yes (3), conditions missing (claims 14, 17) |
| Pixel voice display: part and program name per voice; two LEDs (voice sounding, voice on its own output) | PFV:1693-1702 | NO |
| Pixel EDIT key lit for voices of the edited part | PFV:1707 | partly (8) |
| PARTS MIDI CHANNEL / KEY LOW / KEY HIGH (panel); p1-p6 rows ch / lo hi / program name (pixel) | HPV:2581-2589; PFV:1836-1873 | yes (4) |
| Key range bars, max two parts (panel) | HPV:2642 | partly (claim 22) |
| Hint "DRAG A BAR END TO SET KEY LOW / HIGH" (panel) | HPV:2667 | yes (5) |
| ALLOCATION list per part/cyclic/poly; G.UNISON 1-6; pixel MODE keys PART/CYCL/POLY, G.UNI knob, value box "per part / unison -", description box | HPV:2614-2619; PFV:1779-1808 | yes (7), the pixel description box and the "(off)" line are not mentioned |
| INTERNAL CLOCK GROOVE/AMOUNT/LATCH (panel), CLOCK BPM/GROOVE/AMNT/LATCH (pixel) | HPV:2608-2624; PFV:1813-1824 | yes (6) -> CLOCK AND TEMPO |
| Library TAGS (panel: ALL + 14 standard tags, one at a time; pixel: standard + library tags up to 16, several at once) | HPV:3071-3093; PFV:2088-2096, 2386-2402 | partly |
| ORIGIN ALL/USER/ROM/AMBIKA | HPV:3094-3116; PFV:2382-2388 | yes |
| SEARCH (panel cell "NAME TAG AUTHOR", max 16 characters; pixel field, max 60 characters); also matches comment and MIDI slot | HPV:3119-3140; PS:207-226 | partly |
| Library count "N PRESETS" and messages line (panel); band "N PRESETS" (pixel) | HPV:3155-3159; PFV:2273 | no (harmless) |
| Pixel band "SORT NAME A-Z" etc. | PFV:2259-2260 | no (harmless) |
| Loaded preset marked by a dot, "*" when changed; MIDI slot prefix before the name | HPV:3224-3232; PFV:2306-2316 | NO |
| Panel AUTHOR column sorts A-Z/Z-A | PS:51-58 | yes ("click a heading") |
| ACTIONS / PRESET keys | HPV:3273-3313; PFV:2508-2530 | yes |
| Pixel PRESET band "READ ONLY" for ROM presets | PFV:2507 | no (harmless) |
| VERSIONS keys COPY SWAP PASTE << >> KEEP, messages ("NO EARLIER VERSION", "CLIPBOARD EMPTY: NOTHING PASTED") | SC:200-245 | yes |
| IMPORT AMBIKA FILES TO PART / TO LIBRARY (pixel) | PFV:2534-2540 | yes |
| Save page/dialog: TYPE PATCH/SEQUENCE/PROGRAM/MULTI, NAME, TAGS (14 keys), EXTRA TAGS, AUTHOR, CURRENT: name*, SAVE, SAVE AS/REPLACE, CANCEL | HPV:5481-5615; PFV:2560-2613 | partly (claim 73) |
| Context menu LOAD / EDIT / DELETE -> CANCEL / CONFIRM DELETE / MIDI SLOT | PFV:3858-3860; HPV:4148 | yes |
| OPTIONS > INIT PART n / ALL PARTS; pixel INIT popup | HPV:2813-2830; PFV:3227-3245 | yes |
| Imported files: "Imported" subfolder, tag Ambika, origin AMBIKA, SAVE opens the dialog | PM:1953, 1990; PS:103-111, 150-156 | partly (Saving) |
| EXTRAS VOICING, GLOBAL UNISON, VOICE LAYOUT, OWN OUTS | Extras.cpp | yes (named correctly) |

### Manual table (manual.md 202-250, 1044-1186)

| manual item | status | note |
|---|---|---|
| Voice allocation page on S6: select part, assign voices | TRANSLATED | line 72; part selection by the PART keys (line 91) |
| First knob selects the part; LP1-LP6 LEDs show it | TRANSLATED | PART keys and their lights |
| chan: MIDI channel, omni, parts share a channel for split/dual | KEPT | lines 78-79 |
| low/high: key range, split example C- .. B3 / C4 .. G9 | KEPT | example not repeated (fine); inverted range added (line 87, RUN, same as firmware multi.h:47-52) |
| Lower row shows and assigns voices 1/2, 3/4, 5/6 | TRANSLATED | one PART list per voice |
| A voice can only be used by one part; de-assign first; boot 1,3,5 / 2,4,6 | KEPT / TRANSLATED | line 89 (RUN). No de-assign step: picking a part moves the voice. Help could say so (fix F-3). |
| Assigning causes data shuffling and note resets, not live | MISSING | Plug-in: the notes of the parts that lose or gain the voice stop; other parts keep playing (Part::AssignVoices; RUN: part 2 kept its note when voice 5 moved from part 1 to part 3). Fix F-3. |
| S1 + encoder changes part | NOT-ON-PLUGIN | Help NOT ON THE PLUG-IN, encoder shortcuts |
| Library on SD card, I/O error page | NOT-ON-PLUGIN | line 276 and NOT ON THE PLUG-IN |
| Display "pt 1 program .A000 junon": object, bank/number, dot = changed since stored | TRANSLATED / MISSING | Type = TYPE row. Bank/number = MIDI slots (MIDI topic). The changed mark is "*" after the loaded preset's number; Help does not say (fix F-12). |
| Commands init, send, save, versions, more, exit | TRANSLATED | ACTIONS; send and system settings NOT-ON-PLUGIN (stated) |
| S1 cycles patch / sequence / program / multi | TRANSLATED | TYPE row. Sequence carries VOICING on both (fix F-9). |
| 3328 slots (26 banks x 128) | TRANSLATED | folder without slots; MIDI slots in MIDI topic |
| Load: encoder steps and loads, S8 fast, bank change | TRANSLATED | list + LOAD, PREV/NEXT (programs only) |
| init / randomize the selected object, with confirmation | TRANSLATED / MISSING | Hardware INIT works on the selected type (patch, sequence, program or multi, controller/ui_pages/library.cc:376-393). The plug-in has INIT PART (whole program) and INIT ALL PARTS only. Help does not say there is no patch-only or sequence-only INIT (fix F-14). RANDOMIZE is under "Not yet". |
| send as SysEx | NOT-ON-PLUGIN | stated |
| Save: choose bank, number, name; save/cancel | TRANSLATED | Saving section (name, tags, author) |
| Overwrite keeps a backup copy on the card | NOT-ON-PLUGIN, should say | The plug-in overwrites after REPLACE; there is no backup (fix F-13) |
| Version manager: copy, swap, paste, 4 clipboards, <<, >>, keep, exit | KEPT | line 283 (RUN), apart from the version-type precision (fix F-10) |
| "<< retrieves a creation after loading a preset over it" | KEPT with condition | true only with TYPE on the loaded type (RUN, fix F-10) |

### Proposed fixes (old -> new, ready to paste)

F-1 (line 76, panel)
old: `panel| - (3) FILTER: the filter card fitted to each voice (SVF, 4P or SMR4), with the 4P card's POLE MIX and FLAVOUR and the SMR4 card's JUMPER (24 or 12 dB). See FILTER.`
new: `panel| - (3) FILTER: the filter card fitted to each voice (SVF, 4P or SMR4), with the 4P card's POLE MIX and FLAVOUR (greyed unless EXTRAS > 4P MODES is on) and the SMR4 card's JUMPER (24 or 12 dB). See FILTER.`

F-2 (line 77, pixel)
old: `... The arrow beside it opens the card's own settings: the 4P card's POLE MIX and FLAVOUR, or the SMR4 card's jumper. See FILTER.`
new: `... The arrow beside it opens the card's own settings: the 4P card's POLE MIX and FLAVOUR (with EXTRAS > 4P MODES on), or the SMR4 card's jumper. See FILTER.`

F-3 (lines 73 and 74, the end of both)
old: `A voice belongs to one part only; give a part more voices for more polyphony.`
new: `A voice belongs to one part only: choosing a part takes it from its old one. Give a part more voices for more polyphony. A change stops the notes of the parts concerned.`

F-4 (line 75, pixel has no OUTPUT label)
old: `- (2) OUTPUT: MIX sends ...`
new: `panel| - (2) OUTPUT: MIX sends ...` (line unchanged) plus `pixel| - (2) MIX sends the voice to the main output; OWN to its own output. OWN needs EXTRAS > OWN OUTS (struck through while that is off) and a host that has the plug-in's extra outputs enabled. The two lights beside the voice's display show that it is playing and that it is on its own output.`

F-5 (line 80, panel)
old: `panel| - (5) KEY RANGES: drag the end of a bar to set a part's lowest and highest key.`
new: `panel| - (5) KEY RANGES: drag the end of a bar to set a part's lowest and highest key. Only the first two parts that have voices get a bar; set the others in PARTS.`

F-6 (line 83, VOICE ALLOCATION; replace the CYCLIC, POLY and G.UNISON sentences)
old: `CYCLIC: notes step through voices 1 to 6 in turn. POLY: a note takes the free voice played longest ago, or, with none free, the voice of the oldest note. G.UNISON stacks that many voices on each note; it needs EXTRAS > GLOBAL UNISON.`
new: `CYCLIC: each note takes the next voice in order 1 to 6, even if it is still playing. POLY: a note takes the voice that has been free longest, or, with none free, the voice of the oldest note. In CYCLIC and POLY the parts' VOICING is not used. G.UNISON (CYCLIC and POLY only) stacks that many voices on each note, detuned by the part's SPREAD; it needs EXTRAS > GLOBAL UNISON.`

F-7 (line 89)
old: `For all six voices on part 1, turn on EXTRAS > VOICE LAYOUT and choose ALL ON 1 in OPTIONS.`
new: `For all six voices on part 1, turn on EXTRAS > VOICE LAYOUT and choose ALL ON 1 in OPTIONS; every part then listens to all channels (omni).`

F-8 (line 79 pixel, optional, needs code issue K-2 for the display)
add: `A range whose lowest key is above its highest key is not drawn; its keys still play.` (only if K-2 is not fixed)

F-9 (line 278)
old: `- (1) TYPE: ALL, PATCH (sound only), SEQ (sequences and arpeggiator only), PROG (a whole part) or MULTI (all parts and the voice setup).`
new: `- (1) TYPE: ALL, PATCH (sound only), SEQ (sequences and arpeggiator, with the part's VOICING, as on the hardware), PROG (a whole part, with the filter card of its voices) or MULTI (all parts and the voice setup).`
(panel only, if wanted: `panel| The TYPE keys are the row under SEARCH.`)

F-10 (line 283, replace the version-storing sentence)
old: `PASTE, SWAP, INIT and a load from the library over unsaved changes store a version first, so << brings it back; PREV and NEXT do not. The type is the TYPE filter's (ALL means PROG).`
new: `The type is the TYPE filter's (ALL means PROG); MULTI has one history for all parts. PASTE, SWAP, INIT and a load from the library over unsaved changes store a version of the type they change first: set TYPE to that type (MULTI for a multi or INIT ALL PARTS) and << brings it back. PREV, NEXT and TO PART do not store a version.`

F-11 (line 285 panel, line 286 pixel, line 287 pixel)
old: `panel| - (5) TAGS, ORIGIN (ALL, USER, ROM, AMBIKA) and SEARCH (name, tags, author) filter the list. Click SEARCH, type, then Enter or Escape.`
new: `panel| - (5) TAGS (one at a time), the origin row (ALL, USER, ROM, AMBIKA) and SEARCH (name, tags, author, comment) filter the list. Click SEARCH, type, then Enter or Escape.`
old: `pixel| - (5) TAGS filter the list. Click ORIGIN in the strip to cycle ALL, USER, ROM and AMBIKA.`
new: `pixel| - (5) TAGS filter the list: light several to find presets that have them all. Click ORIGIN in the strip to cycle ALL, USER, ROM and AMBIKA.`
old: `pixel| - (6) SEARCH: just type, on this page, to search names, tags and authors. Escape clears it.`
new: `pixel| - (6) SEARCH: just type, on this page, to search names, tags, authors and comments. Escape clears the selection first, then the search.`

F-12 (new sentence after line 280, both themes)
add: `A dot marks the preset loaded in the edited part, and a * after it means you have changed it since.`

F-13 (Saving, lines 291/292, append to both)
add: `If the name is taken, SAVE AS turns into REPLACE: press it again to overwrite. There is no backup copy.`
panel only: `panel| Names use the letters A to Z, digits, space and -.`

F-14 (lines 296/297, both themes)
old: `... (every part, the voice routing and key ranges, the clock, the outputs, and the EXTRAS as saved with SAVE AS DEFAULT; the filter cards stay). Either stores a version first, so VERSIONS << brings it back.`
new: `... (every part, the voice routing, channels and key ranges, the voice allocation, the clock, the outputs, the 4P modes, and the EXTRAS as saved with SAVE AS DEFAULT; the filter cards stay). INIT PART is stored as a PROG version and INIT ALL PARTS as a MULTI version, so VERSIONS << brings it back with that TYPE; OUT GAIN does not come back. There is no INIT for the patch or the sequence alone.`
panel only: replace `OPTIONS > INIT offers PART` with `OPTIONS > INIT offers PART 1 to 6 (the edited part)`.

F-15 (line 294)
old: `Right-click a preset (or select it and press Shift-F10) for LOAD, EDIT and DELETE (your own presets only) and MIDI SLOT (programs and multis).`
new: `Right-click a preset (or select it and press Shift-F10) for LOAD, EDIT and DELETE (not for ROM presets; DELETE asks again) and MIDI SLOT (programs and multis).`

F-16 (line 300)
old: `... Set OPTIONS > IMPORT AS to YAM for files made with the YAM firmware.`
new: `... Imported files go to the Imported folder with the tag Ambika (origin AMBIKA). Set OPTIONS > IMPORT AS to YAM before you load or import files made with the YAM firmware; an imported file keeps the setting it was imported with.`

### Code issues

- K-1: The UI names an EXTRA that does not exist: "enable EXTRAS > ROUTING first" (HPV:2804) and "Turn on EXTRAS > ROUTING to put every voice on part 1" (PFV:3334). The extra is labelled VOICE LAYOUT (Extras.cpp). Change both to VOICE LAYOUT.
- K-2: An inverted key range (low above high), which Help line 87 documents, is drawn wrong in both themes. The panel draws one key at LOW (HPV:2649, `jmax (low, high)`). The pixel theme lights no key at all (PFV:1870). The range still plays (RUN).
- K-3: Panel KEY RANGES draws bars for at most two parts with voices (HPV:2642 `shown < 2`). The box has room for only two.
- C-2: PresetManager::isMultiModified returns false while no multi has been loaded (PM:409-413, `! currentMulti.snapshot.empty() &&`). On a fresh instance, loading a multi over edited parts stores no MULTI version, so << cannot bring the edits back (RUN). The hardware stores a version whenever the multi has user changes (controller/storage.h:120-125).
- C-1 (design, Help fix F-10): a library load stores its version under the loaded type, but VERSIONS acts on the TYPE filter's type. With TYPE ALL, << after loading a patch, sequence or multi says NO EARLIER VERSION (RUN). Another option is to have VERSIONS follow the type of the last load while TYPE is ALL.
- C-3: The MULTI version does not include OUT GAIN (PM:374-393), but INIT ALL PARTS resets it (PM:1550). << after INIT ALL PARTS leaves OUT GAIN at 0 dB (RUN).
- TO PART (HPV:711-727, PFV:4666-4684) stores no version before replacing the part. The hardware never needed one, but LOAD does store one, so this is inconsistent.
- Minor: the comment at PPar:135-136 says "default: all on part 1", but the code gives the 1/3/5 and 2/4/6 layout.

### Unverifiable items

- The OWN output needs a host that has enabled the plug-in's extra buses. Only the code was read (PP:1659-1665); there was no host here.
- FOLDER (reveal in the file manager) and DELETE moving to the system trash were read only.
- The Shift-F10 and right-click menus were read only. They were not driven through the views.
