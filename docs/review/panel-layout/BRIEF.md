# Panel layout review: brief for the 10 reviewers

## What the user said (2026-11-29)
On the hardware-theme synth page: "it is dreary, but also the spacing is really weird and incoherent. suggestion: each 'module' should be outlined." They asked for a deep adversarial review. Outlining is a suggestion to argue for or against, not a given.

## Product
Shambika: a VST3 port of the Mutable Instruments Ambika synth. Repo D:\000 software projects\eureka-vst, branch ambika-parity. Two themes: pixel faceplate (plugin\source\PixelFaceplateView.cpp) and hardware panel (plugin\source\HardwarePanelView.cpp/.h, sprites in plugin\resources\hardware, 16-colour palette built by mockups\themes\sprites\make_sprites.js).

## Hard rules
- READ-ONLY on plugin\ (another session is editing it). Do not build. Do not commit. Write only your own file in D:\000 software projects\eureka-vst\docs\review\panel-layout\.
- Width budget: the user's screens give 1024 x 728 usable pixels. The panel is 1088 x 672 at 1x (sizes 1x, 1.5x, 2x; 0.75x and fit-to-screen are being added). A layout that needs more width is out. Say how your proposal reads at 0.75x (816 x 504): the 5x7 pixel font becomes about 4x5 px.
- Bash is broken on this machine; use PowerShell or node scripts if you must compute anything. No Python.
- The user's design rule ("eurythmy", D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md): one declared grid and proportion, like goes with like, parts grouped by function. Talk in ordinary words, no jargon or codenames.

## Pictures (current state, rendered from the real code today)
- D:\000 software projects\eureka-vst\docs\review\panel-layout\current\hardware\synth-1x.png (the page complained about; also mod, mod-modifiers, seq, seq-arp, multi, multi-cards, library, extras, options, view, mod-list-*; each at 1x, 1h5x, 2x)
- Pixel theme: ...\current\snaps\*.png (synth-1x.png etc.)
- User's own screenshots: ...\user-screenshot-panel.png (their window is narrower than 1088, so the right edge is cut: MIXER's CRUSH is clipped by the window, not the layout) and ...\user-screenshot-lcd.png.

## Geometry of the hardware panel at 1x (from HardwarePanelView.cpp/.h)
- Unit U = 16 px. Panel 68 x 42 units = 1088 x 672.
- 16 knob columns: centre x = colX(c) = (4 + 4c) * 16 = 64, 128, ... 1024. Pitch 64 px.
- Knob sprite 48 x 48, so the gap between neighbouring knobs is 16 px.
- Knob rows: centre y = rowY(r) = (14 + 8r) * 16 = 224, 352, 480 (page rows 0-2) and 608 (row 3, PART SETUP and the PAGE/PROGRAM keys, fixed on every page). Row pitch 128 px.
- Section header: a 1 px white rule from colX(first) - 24 to colX(last) + 24 at y = rowY - 32; the title (5x7 font, 6 px advance, caps) sits 3 px above the rule (text top at rowY - 42).
- So two neighbouring sections on one row are separated by a 16 px break in the rule, exactly the same 16 px as the gap between two knobs inside a section.
- Knob label: centred, text top at rowY + 32 (8 px below the knob's bottom edge at rowY + 24), bottom at rowY + 39.
- Vertical: rule to knob top = 8 px; label bottom to the next row's title top = 128 - 42 - 39 = 47 px; label bottom to the next rule = 57 px.
- Top block (fixed on all pages): PART (6 keys, two columns), the 40x2 LCD from colX(3)-24 = 232 wide 39 U = 624 px, 80 px high, centred at y = 96; the logo, SIZE key, DATA knob and VIEW key at columns 13-15.
- Synth page today:
  - row 0: OSC 1 (cols 0-3), OSC 2 (4-7), MIXER (8-15, eight knobs: BALANCE XMOD AMOUNT SUB SUB LVL NOISE FUZZ CRUSH)
  - row 1: FILTER (0-4: CUTOFF RESO MODE ENV 2 LFO 2), VOICE LFO (5-6), ENV 1 (7-10), LFO 1 (11-13); cols 14-15 empty
  - row 2: ENV 2 (0-3), LFO 2 (4-6), ENV 3 (7-10), LFO 3 (11-13), OUT (14-15, one knob GAIN at 14)
  - row 3: PART SETUP (0-7: VOICING LEGATO VOLUME PAN GLIDE OCTAVE TUNE SPREAD), PAGE (8-11), SETUP (12-13: OPTIONS EXTRAS), PROGRAM (14-15: LIBRARY SAVE)
- Every control is a sprite blitted at integer positions; the panel redraws to an image only when state changes.

## Earlier review rounds (read them; say why they still left the panel incoherent instead of repeating them)
- D:\000 software projects\eureka-vst\docs\review\EURYTHMY_REVIEW.md
- D:\000 software projects\eureka-vst\docs\review\eurythmy\ (BRIEF.md, ANGLES.md, r01-r21; r03, r06, r17-r21 are about the hardware panel)

## Hardware reference
The real Ambika front panel: 40x2 LCD, six-ish knobs and a row of switches with LEDs; parameters reached by pages. Real synths group modules with outlined boxes, silkscreen bands, tinted zones, or rules (Prophet-5, Jupiter-8, Minimoog, OB-6, Shruthi, Ambika). Answer from your knowledge; no web access is needed.

## Scope widened by the user (2026-11-29, after round 1 started)
- MOD page: "the mod page is also stupidly designed. 14 x 3 knobs or something that could be laid out on a list or something? absurd". Today it is 14 modulation slots shown as 3 rows of 14 knobs (source, destination, amount), plus LIST/HALF keys (HardwarePanelView.cpp modPage ~930; pictures current\hardware\mod-*, mod-modifiers-*, mod-list-*). Wanted: a list or mod-matrix table (rows of SOURCE > DESTINATION with an amount bar or knob), with editing by mouse (click/drag), mouse wheel, the DATA knob and keys, still reading as hardware.
- EVERY hardware page redesigned as one system: SYNTH, MOD, SEQ, MULTI, LIBRARY, OPTIONS, EXTRAS and the save dialog. User: "ridiculously dreary and obnoxious layout". Their screenshots: user-screenshot-extras.png (keys float top-left, lower half empty, rules end at random x), user-screenshot-library.png (list box, TAGS row and ACTIONS column share no edges; dead gap; INIT/RESCAN float), user-screenshot-options.png (four tiny groups at the top, about 70% empty).
- Needed: one grid, one module frame, a fill rule for sparse pages (what fills or how the page shrinks), and a fit within 1024 px wide (the user's screen is 1024 x 728 usable; 1088 today does not fit).

- MULTI page (M57): "surely there is better ux than this". Screenshot user-screenshot-multi.png: MULTI 1/2 is six rows of 6 knobs (VOICE TO PART, FILTER CARD, OUTPUT, MIDI CHANNEL, KEY LOW, KEY HIGH); knob angles say nothing about discrete values, labels repeat VOICE 1-6 / PART 1-6. Same fault as MOD: knobs for discrete per-voice and per-part settings. Wanted: tables with readable values (voice table: part, filter card, output; part table: MIDI channel, key range...), key ranges as bars on a keyboard strip, editing by click, drag, wheel and DATA knob. Check SEQ for the same fault.

## Binding constraint from the user (M58)
"basically i love the art and style and font and logo, but the layout sucks so far". Keep the existing art: knob, key and LED sprites, the LCD, the fonts, the logo, the 16-ink palette and the overall look. Do not propose a new visual style, new colours, textures or fonts. Fix "dreary" through layout, grouping, hierarchy and module framing built from the existing visual language (outlines or panels in the existing greys and rule style), and tables or lists instead of knob grids where values are discrete.

## Output (round 1)
Write D:\000 software projects\eureka-vst\docs\review\panel-layout\r1-NN-<angle>.md with:
1. Findings, ranked, each with measured pixel numbers and the file:line or picture it comes from.
2. One concrete proposal: exact grid (unit, columns, pitches, gutters, margins), module placement per row for the synth page (and what it does to the other pages), how modules are marked (boxes / bands / tints / rules / none), with pixel coordinates precise enough that someone can draw it without asking. It must fit 1088 x 672 and keep the fixed top block and row 3 unless you argue to change them.
3. What would break your own proposal.
Return to the caller a summary of at most 200 words.
