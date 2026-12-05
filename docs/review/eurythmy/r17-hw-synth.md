# r17: Hardware panel SYNTH page plus VIEW

Reviewer r17, read-only. Sources: D:\000 software projects\eureka-vst\plugin\source\HardwarePanelView.cpp
(working tree: loadGeometry 216-254, drawLcd 577-687, render 689-771, synthPage 788-838) and
C:\Users\<user>\AppData\Local\Temp\hardware\synth-<1x|1h5x|2x>.png and view-<1x|1h5x|2x>.png (written 01:19,
complete). Display dots measured by decoding the PNGs (lit-dot rows and columns); 1x unless stated.

## Checked and holding (no finding)

- Display text block and VIEW trace share one field: lit dots x 266..821 at 1x, 399..1232 at 1.5x, 532..1643 at 2x
  (exactly x1.5 and x2). Inside the window, left 18 / right 17.5 px; top 5 / bottom 5 (1.5x 8 / 9).
- VIEW trace keeps the dots in their character cells (broken every 5 dots, an 8 px step across the line gap at 1x,
  2x x 1355 y 185 -> 198). This is declared in the comment at lines 630-631 and follows the real LCD, so it is not reported.
- VIEW key: LED green when on (2x 2048, 152), cap pressed by 1 px, plate stays; the LED is centred on the key like every
  row key.
- Row 1 and row 2 rules: ENV 1 / LFO 1 and ENV 3 / LFO 3 both span 488..920 (cols 7-13); VOICE LFO and ENV 2 / LFO 2 both
  end at 472. The FILTER section has no hole (verified, U3).
- Every synth knob sits on colX / rowY; labels centred on colX (text widths odd).

## Findings

| id | theme | page | sizes | what is wrong (measured) | why it breaks the rule | fix | severity |
|---|---|---|---|---|---|---|---|
| R17-1 | hardware | VIEW (any page) | all | With VIEW on, the display shows only the curve: `scope::levels` fills `caption` (line 646-653) and drawLcd returns at line 671 without using it. view-1x.png: the whole 200 x 16 dot field is trace (lit x 266..821, both lines), with no word for what is shown, and the idle lines "part 2  Vox Choir*" / "synth" are gone. The pixel theme prints the same caption in its SCOPE band (PixelFaceplateView.cpp lines 887-891). With nothing touched the curve is `Kind::Mix` (line 633), so it is unnamed exactly when it is most ambiguous. | A display whose content cannot be identified on the display itself; the two themes show the same scope with and without its label, so like is not drawn like. | drawLcd: keep line 1 for text, print `caption` (lower case, as other display text) in line 1 and draw the trace in line 2 only (`dotsH = 8`, `ty + CHY` offset); or keep 16 rows and print `caption` over columns 0-9 of line 1, starting the trace at column 10 (`dotsW = 30 * 5`). | medium |
| R17-2 | hardware | synth | all | ENV n / LFO n is one section with one rule (line 825: `section (..., col, 7, r)`, 1x 488..920 for ENV 1) over two functions: ATTACK..RELEASE (cols 7-10) and SHAPE / RATE / SYNC (cols 11-13), with no gutter or second title. On the same row FILTER (cols 0-4) and VOICE LFO (cols 5-6) are the same kind of neighbour pair and get two rules with the 16 px gutter (FILTER ends 344, VOICE LFO starts 360). The code itself names the halves apart: section names "env n" (line 826) and "lfo n" (line 831), shown on the display and used by VIEW to pick the envelope or the LFO curve. | Two adjacent function groups drawn by two different rules on one page; the rule says grouping follows function, and the panel's own display already splits them. | Lines 825: replace with `section (gr, "ENV " + n, col, 4, r); section (gr, "LFO " + n, col + 4, 3, r);` (both on the column grid, gutter 16 by construction, no knob moves). r08's lettering point (titles as on the instrument) is kept: the titles stay ENV n and LFO n. | medium |
| R17-3 | hardware | synth | all | Like controls stacked under unlike ones in cols 5-6: row 1 VOICE LFO SHAPE x 384, RATE x 448; directly below, row 2 ENV 2 / LFO 2 has RATE at 384 and SYNC at 448 (its SHAPE is at 320, under FILTER LFO 2). So "SHAPE" sits over "RATE" and "RATE" over "SYNC" (2x labels y 774 / 1030 at x 768 and 896). Everywhere else on the page a knob type stacks on its own type (ENV 1 over ENV 3, cols 7-13, all seven match). | Like should go with like on the column grid; the one place two LFOs stack, their parameters are one column out of step. | VOICE LFO cannot move left (FILTER needs cols 0-4) and moving it right breaks ENV 1 over ENV 3. Fix: declare the offset in a comment at line 820, and apply R17-2, whose separate "LFO 2" title below makes the step read as two sections rather than one misaligned column. | low |
| R17-4 | hardware | synth display, VIEW | 1.5x | Display line pitch does not scale: `g.CHY = big ? 32 : 22` (line 234). Measured lit rows: 1x lines 77-92 / 99-114 (pitch 22, gap 6); 2x 154-185 / 198-229 (44, 12, exactly double); 1.5x 116-139 / 148-171 (pitch 32, gap 8, should be 33 and 9). Every other display quantity is a multiple of DOT (`CHX = 7 * g.DOT`, line 233) and scales by exactly 1.5. | One quantity off the declared proportion at one size; the 1.5x display is 1.45x tall in its line spacing. | Line 234: `g.CHY = 11 * g.DOT;` (22 at 1x, 33 at 1.5x). The text block (CHY + 8 DOT = 57) still centres in the 72 px window at 1.5x (top 7, bottom 8). | low |

Note on R17-3: there is no clean move on the 16-column grid (any shift of VOICE LFO either breaks ENV 1 over ENV 3 or opens
a hole in row 1), so its fix is the declaration plus R17-2; it is listed because it is measured, not as a call for a move.

## Counts

high 0, medium 2, low 2.

## Not reported (already listed or other angles)

- OUT rule over an empty column (H4, R03-5, R04-5): still open, line 836 is still `section (gr, "OUT", 14, 2, 2)`.
- Row 1 cols 14-15 empty (R01-4); SIZE / DATA / VIEW plate line (H2, R03-3); untitled SIZE / DATA / VIEW group (R04-6);
  logo gap (R06-2); SAVE LED (R06-3); knob disc offset (R06-1); PART block (H3, R03-4, R06-4); margins (H7, R03-1);
  header rule pitch (R03-2); display wording and case (R08-1, R08-3); "ENV 1 / LFO 1" vs pixel title (R08); VIEW
  scope cost (r10).
- A focused knob's label becomes a white plate identical to a key plate (knob() line 456): no snapshot shows a focused
  knob, so it could not be verified against a PNG and is dropped.
