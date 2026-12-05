# Round 4 extra items from the decision audit (decided by eureka-parent, 2026-11-29)

Background: D:\000 software projects\eureka-vst\mockups\snapshots\decision-audit\AUDIT.md
User rule behind these: no smoothing or blur anywhere ("smooth resampling always looks blurry").

1. UA-024 (hardware 0.75x): remove 0.75x from the OPTIONS SIZE row. Keep it only as the automatic fallback when 1x does not fit the screen (nextFittingSize/fitToScreen). No other change.
2. UA-038 (Windows 125%/175%): no smooth resampling.
   - Pixel theme: read the host scale and pick the canvas zoom in physical pixels so each canvas pixel is a whole number of screen pixels; draw at the matching logical size.
   - Hardware theme: at 150% use the native 1.5x drawing; other fractional scales stay nearest-neighbour as today.
3. A19-4 (pixel 1.5x): keep 1.5x as it is (sharp). Do not average down.
4. UA-082 (pixel MOD page): show all 14 slots on one page at a 13 px pitch, drop the PAGE box (1-8 / 9-14), move NOTES into the top display or the help line. Header must read the real slot range.
5. A14-5 (pixel top strip): OPTIONS and EXTRAS get LEDs (withLed = true, PixelFaceplateView.cpp ~883-903); the face no longer lights up when active. Action keys (<, >, SAVE, SAVE..., INIT) stay without LEDs.
6. UA-056/A17-2 (pixel SEQ velocity): keep the 7 px width; extend the velocity hit area to the full row height (y+12 to about y+53).

Check each with 1x and 2x snapshots in both themes and list them in the round-4 report.
