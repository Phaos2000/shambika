#!/usr/bin/env python3
# Modified 2026 by Phaos: new file, part of Shambika.
#
# Makes the HELP pictures (plugin/resources/help/<theme>-<name>.png) from the
# plain pages that `ambika_editor_snapshot <dir> --help-shots` writes to
# <dir>/raw: crops them, blows pixel crops up 2x (nearest neighbour, as the
# theme is drawn) and puts numbered circles where the help text's "(n)"
# points. Coordinates are in the raw 1x page (640x400 pixel, 1008x648 panel).
#
#   python3 plugin/tools/help_shots.py <dir>/raw plugin/resources/help

import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

# name: (source page, crop box (x, y, w, h) or None, [(n, x, y), ...])
PIXEL = {
    "overview": ("synth", None, [(1, 112, 97), (2, 236, 12), (3, 112, 14), (4, 574, 97), (5, 300, 118),
                                 (6, 150, 333), (7, 300, 97), (8, 470, 97), (9, 600, 66), (10, 390, 333)]),
    "oscillators": ("synth", (8, 110, 154, 70), [(1, 18, 124), (2, 55, 124), (3, 93, 124), (4, 131, 124)]),
    "mixer": ("synth", (320, 110, 310, 70), [(1, 330, 124), (2, 398, 124), (3, 474, 124), (4, 522, 124),
                                             (5, 560, 124), (6, 598, 124)]),
    "filter": ("synth", (8, 173, 196, 79), [(1, 16, 200), (2, 54, 200), (3, 83, 200), (4, 162, 200),
                                            (5, 104, 177), (6, 172, 177)]),
    "envelopes": ("synth", (8, 180, 546, 144), [(1, 292, 200), (2, 470, 200), (3, 462, 186), (4, 212, 200)]),
    "partsetup": ("synth", (8, 324, 312, 74), [(1, 18, 346), (2, 56, 346), (3, 94, 346), (4, 132, 346),
                                               (5, 170, 346), (6, 210, 346), (7, 284, 346)]),
    "multi": ("multi", None, [(1, 5, 185), (2, 79, 149), (3, 95, 211), (4, 345, 229), (5, 225, 333),
                              (6, 100, 333), (7, 152, 229), (8, 5, 156)]),
    "mod": ("mod", None, [(1, 340, 117), (2, 100, 333)]),
    "seq": ("seq", None, [(1, 170, 172), (2, 262, 117), (3, 300, 117), (4, 108, 117), (5, 130, 189), (6, 115, 333)]),
    "clock": ("multi", (8, 324, 158, 74), [(1, 18, 346), (2, 88, 346), (3, 125, 346)]),
    "library": ("presets", None, [(1, 215, 117), (2, 110, 157), (3, 110, 357), (4, 490, 307), (5, 470, 117),
                                  (6, 180, 135), (7, 590, 357)]),
    "extras": ("extras", None, [(1, 525, 120), (2, 322, 120)]),
    "options": ("options", None, []),
}
PANEL = {
    "overview": ("synth", None, [(1, 166, 34), (2, 478, 50), (3, 960, 36), (4, 975, 104), (5, 254, 156),
                                 (6, 254, 516), (7, 650, 516), (8, 890, 516), (9, 488, 394)]),
    "oscillators": ("synth", (26, 146, 238, 116), [(1, 34, 172), (2, 94, 172), (3, 154, 172), (4, 214, 172)]),
    "mixer": ("synth", (26, 266, 476, 116), [(1, 36, 292), (2, 120, 292), (3, 236, 292), (4, 334, 292),
                                             (5, 394, 292), (6, 454, 292)]),
    "filter": ("synth", (26, 386, 300, 116), [(1, 36, 412), (2, 96, 412), (3, 140, 412), (4, 216, 412),
                                              (5, 140, 486), (6, 196, 394)]),
    "envelopes": [("synth", (326, 386, 116, 116), [(4, 420, 394)]),
                  ("synth", (506, 146, 476, 356), [(1, 572, 156), (2, 812, 156), (3, 880, 198)])],
    "partsetup": ("synth", (26, 506, 476, 116), [(1, 36, 532), (2, 98, 532), (3, 156, 532), (4, 216, 532),
                                                 (5, 276, 532), (6, 336, 532), (7, 456, 532)]),
    "multi": ("multi", None, [(1, 132, 199), (2, 132, 223), (3, 40, 290), (4, 610, 162), (5, 115, 392),
                              (6, 940, 270), (7, 640, 270)]),
    "mod": ("mod", None, [(1, 140, 154), (2, 960, 154)]),
    "seq": ("seq", None, [(1, 45, 175), (2, 222, 175), (3, 522, 175), (4, 700, 154), (5, 120, 274)]),
    "seq2": ("seq-2", None, [(1, 90, 154), (2, 110, 274), (3, 80, 394)]),
    "clock": [("seq", (626, 146, 356, 80), [(1, 812, 175)]),
              ("multi", (506, 262, 476, 70), [(2, 700, 296), (3, 880, 296)])],
    "library": ("presets", None, [(1, 240, 438), (2, 400, 154), (3, 960, 154), (4, 960, 363), (5, 240, 154)]),
    "extras": ("extras", None, [(1, 520, 188), (2, 520, 236)]),
    "options": ("options", None, []),
}


def circle(draw, x, y, n, r, size):
    font = ImageFont.truetype(FONT, size)
    draw.ellipse((x - r - 1, y - r - 1, x + r + 1, y + r + 1), fill=(0, 0, 0))
    draw.ellipse((x - r, y - r, x + r, y + r), fill=(255, 176, 32), outline=(255, 255, 255), width=1)
    draw.text((x, y + 1), str(n), fill=(0, 0, 0), font=font, anchor="mm")


def piece(theme, raw, page, crop, marks):
    image = Image.open(raw / f"{theme}-{page}.png").convert("RGB")
    ox, oy = 0, 0
    if crop:
        x, y, w, h = crop
        image = image.crop((x, y, x + w, y + h))
        ox, oy = x, y
    # Pixel pages are blown up 2x, nearest neighbour, as the theme draws them.
    k = 2 if theme == "pixel" else 1
    if k != 1:
        image = image.resize((image.width * k, image.height * k), Image.NEAREST)
    draw = ImageDraw.Draw(image)
    # A whole page is shown smaller than a crop: bigger circles.
    r, size = (14, 19) if theme == "pixel" and crop is None else (9, 12)
    for n, x, y in marks:
        circle(draw, (x - ox) * k, (y - oy) * k, n, r, size)
    return image


def make(theme, spec, raw, out):
    for name, entry in spec.items():
        # One piece, or several side by side (a list).
        pieces = [piece(theme, raw, *p) for p in (entry if isinstance(entry, list) else [entry])]
        gap = 8
        image = Image.new("RGB", (sum(p.width for p in pieces) + gap * (len(pieces) - 1),
                                  max(p.height for p in pieces)), (0, 0, 0))
        x = 0
        for p in pieces:
            image.paste(p, (x, 0))
            x += p.width + gap
        image = image.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        image.save(out / f"{theme}-{name}.png", optimize=True)


if __name__ == "__main__":
    raw, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    make("pixel", PIXEL, raw, out)
    make("panel", PANEL, raw, out)
