# Eurythmy reviewer brief (read-only)

Project: Shambika VST3 (D:\000 software projects\eureka-vst\plugin). Two themes:
- Pixel faceplate: source\PixelFaceplateView.cpp/.h, drawing helpers source\PixelGfx.cpp/.h.
  Canvas is 640 x 400 pixels, drawn at 1x, 1.5x, 2x.
- Hardware panel: source\HardwarePanelView.cpp/.h (sprite panel on a column/row grid g.colX/g.rowY).
Shared page model: source\PageModel.cpp/.h. Pages: 0 synth, 1 mod, 2 multi, 3 presets, 4 seq, 5 extras.

Snapshots (PNG, current build):
- Pixel: C:\Users\<user>\AppData\Local\Temp\snaps\<page>-<1x|1h5x|2x>.png
- Hardware: C:\Users\<user>\AppData\Local\Temp\hardware\<page>-<size>.png
List the folders to find every page, popup and list state.

The rule (eurythmy, Vitruvius): the design reads as one coherent, well-proportioned
whole. Every part aligns to one declared grid and proportion, like goes with like,
parts are grouped by function. It is a requirement, not polish.

Your job: review ONLY your angle, adversarially. For each finding give:
id (your prefix + number), theme, page, size(s), what is wrong with pixel coordinates
or measurements, why it breaks the rule, a concrete fix (file and constant or line),
and severity (high / medium / low). Verify each finding against both the PNG and the
code; drop anything you cannot verify. No style preferences without a measurement.

Read-only: do NOT edit any file except your own findings file. Write the findings to
D:\000 software projects\eureka-vst\docs\review\eurythmy\<your file>.md
Your final reply: at most 8 lines, the count by severity and the top 3 findings.
Already fixed in the current build (verify, do not re-report unless still wrong): pixel FILTER hole after FILTER
(VOICE LFO moves to x 206 on a 35 pitch, maker's print centred over rows 1-2),
pixel logo enlarged to 16 px high; EXTRAS toggles back on a second press (settled).
Also already listed in ..\EURYTHMY_REVIEW.md (H1-H10, P2-P14): confirm or refine them
only if they fall in your angle; mark such entries "confirms Hn/Pn".
