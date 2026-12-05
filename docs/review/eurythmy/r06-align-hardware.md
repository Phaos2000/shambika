# r06: Hardware panel alignment and spacing (plates, LEDs, keys, knobs, labels)

Reviewer r06, read-only. Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp/.h
(working tree: key() line 543, knob() 443, plateLabel() 430, head() 423, render() 689-771, loadGeometry 217-251)
and C:\Users\<user>\AppData\Local\Temp\hardware\*.png (all pages, 1x and 1.5x measured pixel by pixel with
System.Drawing; 2x is 1x doubled, so every 1x offset is doubled there). Coordinates are 1x unless stated.
Margins, row grid, section rules, PART block justification (R03-4), SIZE/VIEW plate line (R03-3) and the library
list are r03's and are not repeated.

## Checked and holding (no finding)

- LED over key: every LED is centred on its key (SYNTH LED x 572..579, key 560..591, both centre 575.5 = colX(8) - 0.5;
  1.5x LED 858..869, key 840..887, centre 863.5). LED-to-key gap 8 px at 1x, 12 at 1.5x, on every page.
- Key plate and knob label share one text line on every row (row 3: SYNTH plate text y 640, VOICING y 640..646;
  1.5x both y 960). Plate text and knob labels are centred on colX exactly at 1x (text widths are 6n - 1, always odd).
- Key cap to plate: 14 px (cap bottom 623, plate top 638); the pressed key sprite drops 1 px (1.5x: 2) as intended.
- PART block, 1x: LED, key cap and number plate share centre y (63.5 / 63.5 / 64), and the three rows (64, 96, 128)
  match the SIZE/VIEW key row (caps 88..103 = PART row 2). LED-key and key-plate gaps 8 / 8.
- Section titles sit 3 px above their rule (PART 38..44, rule 48; OSC 1 182..188, rule 192); 1.5x 4 px.

## Findings

| id | theme | page | sizes | what is wrong (measured) | why it breaks the rule | fix | severity |
|---|---|---|---|---|---|---|---|
| R06-1 | hardware | all (every knob and DATA) | all (1x 2.5 px, 1.5x 2.5 px, 2x 5 px) | The knob sprite's visible disc is not centred on the control point; the disc plus its drop shadow is. Synth OSC 1 SHAPE, centre (64, 224): disc x 45..78, y 205..238 (centre 61.5, 221.5), shadow 79..83 / 239..245. 1.5x (96, 336): disc 68..119 / 308..359, centre 93.5, 333.5. DATA knob (960, 96): disc 941..974 / 77..111, centre 958, 94. Every label is centred on colX (SHAPE 50..78, centre 64; DATA 949..971, centre 960), and every key and LED on colX - 0.5. So each label sits 2.5 px right of its disc, and where a knob stands over a key in one column (MULTI 2/2: POLE MIX / FLAVOUR knobs over the SMR4 JUMPER keys 48..79) disc and key miss by 2 px. 2x: 5 px. | One control point per column is declared (colX), but the knob, the only element drawn with a shadow, is placed by its shadowed box, so knob discs sit on a second, offset grid against labels, keys and LEDs. | Place the disc, not the box: add `int KO;` to Geometry (`g.KO = 2;` in loadGeometry at both sizes; the disc offset is 2.5 at 1x and 1.5x) and draw at `cx - g.HK + g.KO, cy - g.HK + g.KO` in knob() line 453, cardKnob() line 479 and the DATA knob line 723 (disc centres then 63.5 / 95.5 / 960, matching keys). The shadow then ends at colX + 21 / rowY + 23, still over 20 px clear of the next knob (pitch 64) and above the label line (rowY + 2U). Better long-term: regenerate the knob and knobdata sprites with the disc centred in the cell. | medium |
| R06-2 | hardware | header (all pages) | 1x, 1.5x | The logo sits further above its rule than every title above its rule: logo y 20..43, rule 48, gap 4 rows (44..47); titles gap 3 (PART 38..44). 1.5x: logo 30..65, rule 72, gap 6; titles 4 (PART 58..67, OSC 1 274..283 over 288). Cause: render() line 722 uses `g.q (4)`, head() line 427 `g.q (3)`. | The logo is placed as the title of the right block's rule (code comment line 718), so it should keep the title-to-rule distance; two gaps for one relation. | Line 722: `headY - g.q (3) - sprites.logo.getHeight()` (same expression as head()); 1x gap 3, 1.5x 4. If H8's rounding fix changes q(3) at 1.5x, the logo follows automatically. | low |
| R06-3 | hardware | all (PROGRAM section) | all | SAVE has an LED (render() line 767, `Led::Off`) that never lights; it is the only momentary key with one. Every other one-shot key is drawn with `Led::None`: SIZE (line 733), HARDWARE / ALL ON / DEFAULT (992-996), LOAD / UP / DOWN / INIT / RESCAN (1057-1073). Visible as the unlit LED at x 1020..1027, y 592..599 beside LIBRARY's state LED. | Like with like: an LED above a key means "this key holds a state"; SAVE breaks that rule and reads as a latch that is always off. | Line 767: `Led::None`. (If the LED is wanted as hardware likeness, then light it briefly after a save and give the other one-shot keys the same rule; do not keep both rules.) | low |
| R06-4 | hardware | header (all pages) | 1.5x | PART pair gaps are unequal at 1.5x: LED 60..71, key 84..131, plate 143..156, so LED-to-key 12 px but key-to-plate 11 px (1x: 8 / 8). Cause: the plate is placed by its centre `x + g.q (60)` (line 710) = 150, while the gap depends on the plate's half width, which is (9 - 1)/2 + 3 = 7 at 1.5x but 2 + 2 at 1x; q(60) is not tied to key end + q(8). | Same relation (element to element in one cluster) measured two ways; at 1.5x the cluster is not evenly spaced. | Line 710: place the plate by its left edge, `plateLabel` centre `x + g.U + g.KW + g.q (8) + g.PAD + (textWidth (digit) >> 1)` (1x x + 60 as today; 1.5x x + 91 = 151, plate 144..157, gap 12). Fold into R03-4 / H3 if the PART block is rebuilt. | low |

## Counts

medium 1, low 3. No high.

## Not reported (other angles or already listed)

- H1 (ADDITIONS plates overlap, 1x plates touch: VOICE ROUTI/OWN OUTPUT), H2 / R03-3 (SIZE/VIEW plate line),
  H3 / R03-4 (PART LEDs left of keys, block not on columns), H10 (jumper keys without LED): already listed.
- KS (g.KS = q(2), line 229) is set but never used: dead constant, not a visual issue.
