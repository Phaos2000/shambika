# r09 - Navigation (both themes)

Scope: how a user knows which page is current, and how to get back.
Checked against the PNGs in `C:\Users\<user>\AppData\Local\Temp\snaps` (pixel) and
`C:\Users\<user>\AppData\Local\Temp\hardware` (hardware), and against
`D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp`,
`HardwarePanelView.cpp`, `PageModel.h/.cpp` (line numbers as of the current working tree).

Not reopened (settled by the user): a second press of EXTRAS returns to the page it was
pressed on; no Escape exit, no BACK key. Confirms U1 in `..\EURYTHMY_REVIEW.md` as fixed:
pixel `toggleExtras()` (PixelFaceplateView.cpp 2147-2150), hardware `selectPage()`
(HardwarePanelView.cpp 298-299).

Only N1 is a decision. N2-N8 are suggestions only.

---

## N1 (DECISION, high) - One home for EXTRAS: keep the key, remove the OPTIONS entry

**What exists now**

| Theme | EXTRAS key | EXTRAS entry inside OPTIONS |
|---|---|---|
| Pixel | SETUP box, right of OPTIONS. 1x: x 540-584, y 69 (`PixelFaceplateView.cpp` 720-725). Seen in `snaps\extras-2x.png` at 2x x 1080-1168, y 138-174, lit. | Yes. Popup row 4, caption "extras", one button showing the summary ("9 OF 10"), 1x x 430-578, y 192 (`drawOptionsPopup`, lines 1955-1961). Seen in `snaps\options-2x.png` at 2x x 862-1154, y 384-420. |
| Hardware | PAGE section, column 12, row 3 (`HardwarePanelView.cpp` 753-755). Seen in `hardware\extras-1h5x.png`, plate centred at (1248, 965), LED green at (1248, 893). | No. `optionsPage()` (lines 999-1037) has THEME, SIZE, OVERSAMPLING, SMR4 JUMPER only. Verified in `hardware\options-1h5x.png`. |

So the duplicate exists only in the pixel theme. The hardware theme already has exactly one home: the key.

**Decision: the key, in both themes. Remove the entry inside the pixel OPTIONS popup.**

Reasons:
1. It is the only home both themes already share. Choosing the OPTIONS entry would mean adding an entry to the hardware OPTIONS page and removing a key from both themes; choosing the key means deleting seven lines in one function.
2. The settled toggle-back depends on a key. "Press EXTRAS again to return" only works if the control that opened the page is still on screen while the page is shown. The key is (it stays lit in the SETUP box / PAGE section). The OPTIONS entry is not: line 1959 closes the popup as it opens the page, so the thing the user pressed has vanished and there is nothing to press again.
3. The key shows state; the entry cannot. On the EXTRAS page the key is the only lit page indicator (pixel: no PAGE button is lit in `snaps\extras-2x.png`; hardware: the EXTRAS LED is the only lit PAGE LED). If the key were removed, the pixel header would show no lit key at all on the EXTRAS page.
4. The entry is unlike its neighbours. Every other OPTIONS row is a set of choices with one lit (zoom, voices, cards, jumper, colours). The "extras" row is a single 148 px button labelled with a reading ("9 OF 10", "HARDWARE", "ALL ON") that neither says it navigates nor can be lit. Like does not go with like.
5. The two controls sit 105 px apart on screen (key bottom at y 87, entry at y 192, same column band x 430-584) and do the same thing. One of them is noise.
6. Nothing is lost: the same summary is printed at the right end of the EXTRAS band on the page itself (`drawExtrasPage`, line 1451-1452; "9 OF 10" at 2x x 1176-1252, y 228 in `snaps\extras-2x.png`).

**Exactly what to remove / change**

`D:\000 software projects\eureka-vst\plugin\source\PixelFaceplateView.cpp`, function `PixelFaceplateView::drawOptionsPopup()`:
- Delete lines 1955-1961 (the comment `// The EXTRAS in one word; the button opens their page.`, the `const auto summary = ...` line, and the whole `row (4, "extras", { summary }, -1, ...)` call).
- Line 1964: `row (5, "colours", ...` becomes `row (4, "colours", ...`.
- Line 1884: `rows = 6` becomes `rows = 5` (popup height 144 -> 122 px at 1x; it then ends at y 219 instead of 241, covering one row less of the page beneath).
- Leave `drawColoursPopup()` alone: it has its own `rows = 9` (line 2035) and its own row indices.

`D:\000 software projects\eureka-vst\plugin\source\PageModel.h`:
- Lines 83-85: the comment calls `extrasSummary` `The OPTIONS "extras" row`. Reword to "The EXTRAS band summary". Keep the function: `drawExtrasPage` (PixelFaceplateView.cpp 1451) still uses it.

Keep unchanged: the pixel key (lines 718-728), `toggleExtras()` (2147-2150), `pageBeforeExtras` bookkeeping in `showPage` (2156-2157), the hardware key (753-755), and `kExtrasKey` in PageModel.h line 47.

`D:\000 software projects\eureka-vst\plugin\tests\editor_snapshot.cpp` lines 539-541: the `options-extras-mixed` snapshot existed to show the summary inside OPTIONS; after the removal it duplicates `options` and can be dropped (lines 539-541: `showOptions`, `snapshot`, `hideOptions`).

---

## Suggestions only (not decisions)

### N2 (suggestion, medium) - hardware, EXTRAS and OPTIONS, all sizes: toggle-back forgets the second half of a two-half page
- Evidence: `HardwarePanelView.cpp` line 281 stores only `pageBeforeExtras = previous` (the page, not `subPage`); line 299 returns with `showPage (pageBeforeExtras, 0)`. From "mod 2/2" (`hardware\mod-modifiers-1h5x.png`, MOD LED orange at (960, 893), LCD "mod 2/2"), pressing EXTRAS twice lands on "mod 1/2", not on the page it was pressed on. The same holds for SEQ 2/2 and MULTI 2/2. The test (`editor_snapshot.cpp` 128-135) only starts from sub-page 0, so it does not catch this.
- Why: the settled rule is "returns to the page it was pressed on"; the view the user left is half of that page.
- Fix: add `int subPageBeforeExtras = 0;` beside `pageBeforeExtras` (`HardwarePanelView.h` line 147); set it at line 281 (`subPageBeforeExtras = subPage;` before `subPage` is overwritten on line 282); line 299 becomes `showPage (pageBeforeExtras, subPageBeforeExtras);`.
- The pixel theme is not affected: its matrix page (`matrixPage`, PixelFaceplateView.cpp 1012-1013) is separate state that `showPage` does not reset.

### N3 (suggestion, medium) - hardware, EXTRAS page, all sizes: two keys with the same plate "EXTRAS" on one screen
- Evidence: `hardware\extras-1h5x.png`: plate "EXTRAS" at (96, 389) under section title "EXTRAS" at (86, 279) is the master on/off switch (`extrasPage`, line 978, label from `extrasRows()` in PageModel.cpp line 28); plate "EXTRAS" at (1248, 965) is the page key (line 755). Both have a green LED. One switches every addition off; the other leaves the page.
- Why: identical lettering on two unlike controls; the user cannot tell from the plate which EXTRAS key is the way back.
- Fix: in `extrasPage` (line 978) draw the master row's plate as `MASTER` (`isMaster ? "MASTER" : row.label`); the section title above it already says EXTRAS.

### N4 (suggestion, medium) - both themes, presets page: the same page has three names and two homes
- Evidence: pixel key "PRESET" inside the PAGE box (PageModel.cpp line 12; `snaps\extras-2x.png` 2x x 546-634, y 138). Hardware key "LIBRARY" inside the PROGRAM section, outside PAGE (`HardwarePanelView.cpp` 763-765; `hardware\library-1x.png` plate at (960, 643)), while the hardware display reads "preset" on that same page (line 622-623 via `pageName`; LCD line 2 in `hardware\library-1x.png` at (265, 106)).
- Why: on the hardware theme the key pressed (LIBRARY) and the page name shown (preset) disagree, so the display does not confirm where the user is; across themes the page is a PAGE key in one and a PROGRAM key in the other.
- Fix (smallest): one name. Either the hardware plate becomes `PRESET` (line 764), or `pageName` (PageModel.cpp line 19) and the pixel key (line 12) become `LIBRARY`. Moving the hardware key into PAGE is a grid change and belongs to r03/r04.

### N5 (suggestion, low) - both themes: the "aside" keys are grouped differently
- Evidence: pixel has PAGE = SYNTH MOD SEQ MULTI PRESET and a separate SETUP box = OPTIONS, EXTRAS (line 720). Hardware has PAGE = SYNTH MOD SEQ MULTI EXTRAS OPTIONS (line 753-755): reversed order (EXTRAS before OPTIONS) and no separate group, although `selectPage` treats exactly these two as a different kind of key (second press = go back, lines 298-299) from the other four (second press = second half, lines 295-297).
- Why: two key behaviours share one section title and one LED row, so the plate gives no hint which keys toggle back.
- Fix: in the hardware theme split the section at line 751 into `section (gr, "PAGE", 8, 4, 3)` and `section (gr, "SETUP", 12, 2, 3)`, and order the two keys OPTIONS, EXTRAS as in the pixel theme (swap the last two entries at line 755). No key moves off its column.

### N6 (suggestion, low) - pixel, MOD page, all sizes: two boxes titled "PAGE" on one screen
- Evidence: `snaps\mod-9-16-2x.png`: header box "PAGE" at 2x (262, 196) and a second box "PAGE" at 2x (20-172, 512-640) holding "1-8" / "9-14" (`PixelFaceplateView.cpp` line 1010, 1x x kLeft, w 76).
- Why: the same title on the plug-in's page selector and on a list pager; "which page am I on" has two answers.
- Fix: line 1010 `sectionBand (kLeft, y, 76, "SLOTS");` (the band's right end already says "SLOTS 9-14 OF 14").

### N7 (suggestion, low) - hardware, all sizes: the second half of a page is signalled only by LED colour
- Evidence: line 760: the page LED is green on the first half and orange on the second; the keys of the three two-half pages (MOD, SEQ, MULTI) look the same as SYNTH, which has one. The display says "mod 2/2" only on the second half (line 624) and only while no control was touched in the last `kTouchMs` (lines 601-602 replace both display lines with the touched control).
- Why: nothing on the first half tells the user a second half exists, and the part LEDs use the same orange for a different meaning (`hardware\synth-1x.png`: part 1 LED orange at (44, 64)).
- Fix: line 624: `lines[1] = name + (twoHalves ? (subPage == 1 ? " 2/2" : " 1/2") : "");` with `twoHalves` true for kMod, kSeq, kMulti (the same test as line 295).

### N8 (suggestion, low) - pixel, OPTIONS popup open: the EXTRAS key needs two clicks
- Evidence: `drawOptionsPopup` line 1885 adds a whole-canvas hit that only closes the popup; hits are tested last-added first (line 605), so it lies over the header keys. With OPTIONS open, a click on EXTRAS (or any page key) closes the popup and does nothing else; the `dialog = Dialog::None;` in the EXTRAS key handler (line 725) is therefore never reached with a popup open.
- Why: the two SETUP keys sit side by side in one box but one swallows the other's first click.
- Fix: leave as is (it is the usual "click outside closes" behaviour) and delete the dead `dialog = Dialog::None;` on line 725; or, if one click is wanted, re-add the two SETUP key hits after line 1886.

---

## Verified as correct (no finding)
- Pixel: the current page is shown by a lit key plus a lit LED above it in the PAGE box (`snaps\options-2x.png`: SYNTH lit, LED at 2x (304, 124)); with OPTIONS open the page key stays lit and OPTIONS is lit as well, so the page underneath is still named.
- Pixel: on EXTRAS the EXTRAS key is lit and no PAGE key is lit (`snaps\extras-2x.png`), consistent with EXTRAS being outside the PAGE box.
- Hardware: the current page is shown by its green LED and by the display's second line ("synth", "extras", "options" in the PNGs).
- Hardware: EXTRAS -> OPTIONS -> OPTIONS returns to the page before EXTRAS, not to EXTRAS (line 280 does not overwrite the stored page when moving between the two aside pages). Consistent with "back to the page it was pressed on".
