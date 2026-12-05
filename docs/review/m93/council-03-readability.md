# Council member 3: readability and information hierarchy

Screens read: D:\000 software projects\eureka-vst\mockups\snapshots\m75\after\hardware\ (synth, mod, multi, seq) and ...\pixel\ (synth, mod-1-8).

## 1. Recommended plan

Option B, made strict: colour means "this is live / this is yours right now", and nothing else. One accent hue, taken from the panel's own LCD lime, marks the current state on every page: the selected choice in a button group, value bars and amount bars, the edited part's key-range bar, the mod-matrix row being edited, and the label of the control last touched (for the 2.5 s the LCD shows it). The existing LED meanings stay exactly as they are (green = edited part / current page, orange = note or tie activity), and red is kept for one job only: unsaved or destructive. Section identity is already carried by frames and title bars (common region beats colour, per the eurythmy note), so colouring sections (A) or knob caps (C) adds paint that says nothing the layout does not already say, and it would make the true state signals harder to find. The panel gets visibly more colour, because on any page there are a dozen or more live values and selections, but every coloured pixel answers a question.

What the eye should find, in order: (1) which part is being edited (LED + LCD, already there); (2) the current value of what you just touched (LCD + accent label); (3) what is switched on in each group (accent chip); (4) how much is applied (accent bars); (5) everything else, grey.

## 2. Where colour goes, and where it must not

Hardware theme (D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp)
- YES: the "on" chip in every button group (LP/BP/HP, OFF/ON, FREE/ENV>LFO, MIX/OWN, SVF/4P/SMR4, KEYS/ARPEGGIO/PATTERN, PER PART/CYCLIC/POLY). Today these are near-white #F6F6F2 fills, which read as "brightest thing on the panel" with no hue; swap to accent fill with dark text.
- YES: mod-matrix AMOUNT bars (today grey #7A7E85) and the centre tick; the edited part's bar in KEY RANGES (today white); the selected/edited matrix row highlight as a 1 px accent edge, not a full fill.
- YES: last-touched control's legend text, for kTouchMs (2500 ms), then back to grey.
- NO: frame title bars, panel plate, knob bodies and caps, knob pointer lines (the pointer is the value; keep it white for maximum contrast), static legends, LED housings, page/program buttons themselves (their LED already says which is current), the logo.
- NO: rows with amount 0 in the mod matrix; they stay greyed, so "coloured bar" = "this routing is doing something".

Pixel theme (D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp, PixelGfx.cpp)
- It is not greyscale: red title bars (#5A1008 / #FF3A2A), teal selection and scope (#2F8F78 / #5FF0C8). The readability fault is that the loudest colour (red) sits on the least informative thing, the section titles, which never change.
- YES: keep teal as the single "live" accent and apply it the same way as above (on-chip, amount bars, edited row, touched label). It already does this in the mod matrix; extend it to LP/BP/HP, FREE/E>LFO, OFF/ON and the part/page buttons.
- Change: tone title bars down to the dark red #5A1008 with grey #C0C0C0 text, keeping red as theme identity but below the teal in loudness. Bright #FF3A2A then belongs to unsaved/destructive only (as on hardware).
- NO: teal on static labels or knob bodies; no new hues.

## 3. Palette (hardware; existing kInks quoted)

Existing greys: #000000 outline, #0A0B0D plate, #131518 held, #1C1F23 field, #272A2E body, #474A50 lit, #7A7E85 grey, #F6F6F2 legend, #FFFFFF. Existing colour: LCD #0B0F04 back, #1B2607 off, #B4E61E on; LED green #3CDC3C, orange #F09A1E, red #D83A2A.

| Hex | Role | Note |
|---|---|---|
| #B4E61E | Accent: selected chip fill, value/amount bar, edited key-range bar, touched legend | = existing kLcdOn, so panel and display speak one colour |
| #0B0F04 | Text on accent chips | = existing kLcdBack; contrast about 13:1 |
| #3D4D12 | Accent track: bar background, unselected-but-available hint, row edge at rest | new; lime at roughly 30 % on the #1C1F23 field |
| #F09A1E | Activity only (LEDs: note flash, tie) | unchanged; never used for selection |
| #D83A2A | Unsaved (* in LCD title, SAVE legend while dirty), destructive confirm | existing ink 15, now given one meaning |
| #7A7E85 / #F6F6F2 | Everything static | unchanged |

Pixel theme: accent #5FF0C8 on #0F2E28 text; track #2F8F78; titles #5A1008; alert #FF3A2A. No additions.

## 4. Scores (readability view)

- A, colour by section: 4/10. Sections are already grouped by frames and headers; hue on titles, bars and LEDs makes four or five colours that mean "where", which blurs the colours that mean "what is on", and LEDs in section hues would destroy the green/orange state code.
- B, one accent for everything active: 8/10. Directly encodes state, matches the LCD, scales to every page; needs the strict rules above (no accent on static items, LEDs untouched) to score higher.
- C, coloured knob caps by section: 3/10. Knobs are the most numerous object, so this is the loudest change and carries the least information; coloured caps also cut contrast with the white pointer that shows the value.

## 5. Risks

- Lime accent next to the green LEDs could read as two slightly different greens. Mitigation: LEDs are small round sprites, accent is flat chips and bars; if it still clashes, shift the LED green sprite toward #B4E61E rather than adding a third green.
- Colour-only state: keep the existing non-colour cues (chip fill vs outline, bar length, LED on/off) so the panel still reads in greyscale or for colour-blind users; lime vs grey is a strong lightness step, which helps.
- Accent creep: future features will want "a bit of colour" for labels or headers. Write the rule into the design notes: accent = live state only; anything else is a defect.
- Too much accent on dense pages (MULTI table with 6 columns of chips) can turn into a lime wall. Mitigation: in tables, selected chip = accent text and 1 px accent edge on the field colour, not full fill; full fill only in the synth page button groups.
- User expectation: they asked for "more colour"; B adds colour by state, so a mostly-default patch looks greyer than a busy one. Show a mockup with a typical patch before deciding.
