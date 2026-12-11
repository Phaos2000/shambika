#!/usr/bin/env python3
# Modified 2026 by Phaos: new file, part of Shambika.
"""Builds the art of the HARDWARE skin: the real Ambika's look (glossy black
acrylic, white silkscreen print, black knurled knobs with a white line,
bicolour LEDs, the yellow-green 40x2 LCD) on the skin's own layout.

    make_hardware_skin.py <guides dir> <skin dir>

<guides dir> is the output of `ambika_editor_snapshot <dir> --skin-guides`
(layout.json: every section's size and title on each page); <skin dir> holds
skin.json, whose "layout" says where each section goes. The silkscreen is
drawn round each section where the layout puts it. Needs Pillow.
"""
import json, math, os, sys
from PIL import Image, ImageDraw, ImageFilter

W, H = 1008, 648  # set from the skin layout in main()
SS = 4  # supersampling for smooth edges
NAMES = ["synth", "mod", "multi", "library", "seq"]

def plate(scale):
    w, h = round(W * scale), round(H * scale)
    img = Image.new("RGB", (w, h))
    top, bottom = (24, 25, 28), (7, 8, 9)
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        base = [round(top[i] + (bottom[i] - top[i]) * t) for i in range(3)]
        for x in range(w):
            # A soft diagonal glare across the upper left, as on glossy acrylic.
            d = (x / w * 0.55 + y / h) - 0.42
            glare = max(0.0, 1.0 - abs(d) / 0.16) ** 2 * 9
            px[x, y] = tuple(min(255, round(c + glare)) for c in base)
    d = ImageDraw.Draw(img)
    e = max(1, round(scale))
    d.rectangle([0, 0, w - 1, h - 1], outline=(46, 48, 52), width=e)
    d.rectangle([e, e, w - 1 - e, h - 1 - e], outline=(2, 2, 3), width=e)
    return img

def print_layer(scale, frames, titles, dividers):
    """White silkscreen: section outlines with the top line broken by the title."""
    s = scale * SS
    layer = Image.new("L", (round(W * s), round(H * s)), 0)
    d = ImageDraw.Draw(layer)
    lw = max(1, round(scale)) * SS
    ink = 205
    for (x, y, fw, fh) in frames:
        x0, y0, x1, y1 = (x + 0.5) * s, (y + 8) * s, (x + fw - 0.5) * s, (y + fh - 0.5) * s
        r = 5 * s
        gaps = sorted([((tx - 4) * s, (tx + tw + 4) * s) for (tx, ty, tw) in titles
                       if x <= tx <= x + fw and abs(ty - (y + 5)) <= 2])
        # Top edge in pieces round the titles.
        cur = x0 + r
        for g0, g1 in gaps + [(x1 - r, x1 - r)]:
            if g0 > cur:
                d.line([(cur, y0), (g0, y0)], fill=ink, width=lw)
            cur = max(cur, g1)
        d.line([(x0 + r, y1), (x1 - r, y1)], fill=ink, width=lw)
        d.line([(x0, y0 + r), (x0, y1 - r)], fill=ink, width=lw)
        d.line([(x1, y0 + r), (x1, y1 - r)], fill=ink, width=lw)
        for (cx, cy, a0) in [(x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90)]:
            d.arc([cx - r, cy - r, cx + r, cy + r], a0, a0 + 90, fill=ink, width=lw)
    for (x0, x1, y, gap0, gap1) in dividers:
        for a, b in [(x0, gap0), (gap1, x1)]:
            d.line([(a * s, y * s), (b * s, y * s)], fill=ink, width=lw)
    return layer.resize((round(W * scale), round(H * scale)), Image.LANCZOS)

FIXED = {"PART": (26, 26, 148, 116), "DISPLAY": (178, 44, 624, 80), "SETUP": (806, 26, 176, 116)}

def place(layout, page, half, sid):
    for key in (page + "-" + str(half), page):
        p = layout.get("pages", {}).get(key, {})
        if sid in p:
            return p[sid]
    return layout["modules"].get(sid)

def background(items, layout, page, half, scale):
    """The plate with a silkscreen outline round every section where the layout puts it."""
    img = plate(scale)
    sections = {i["id"]: (i["x"], i["y"], i["w"], i["h"]) for i in items if i["kind"] == "frame" and i["group"] == "frames"}
    sections.update(FIXED)
    src_titles = [(i["x"], i["y"], i["w"]) for i in items if i["group"] == "frame-titles"] + [(32, 29, 23)]
    frames, titles, dividers = [], [], []
    for sid, (x, y, w, h) in sections.items():
        p = place(layout, page, half, sid)
        k = p[2] if len(p) > 2 else 1.0
        dx, dy = p[0], p[1]
        if sid == "DISPLAY":
            continue  # the LCD draws its own bezel
        frames.append((dx, dy, round(w * k), round(h * k)))
        for (tx, ty, tw) in src_titles:
            if x <= tx <= x + w and abs(ty - (y + 5)) <= 3:
                titles.append((dx + round((tx - x) * k), dy + round((ty - y) * k), round(tw * k)))
        if sid == "SETUP":  # the line under the logo, broken by SETUP
            titles_gap = (dx + 2, dx + 6 + 29 + 4)
            dividers.append((dx + 4, dx + w - 4, dy + 48, titles_gap[0], titles_gap[1]))
    ink = print_layer(scale, frames, titles, dividers)
    white = Image.new("RGB", img.size, (236, 236, 232))
    img.paste(white, (0, 0), ink)
    return img

def knob_frame(size, angle, pointer=True):
    s = size * SS
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    c = s / 2
    R = s * 0.47
    # Shadow, knurled skirt, cap.
    d.ellipse([c - R, c - R + s * 0.03, c + R, c + R + s * 0.03], fill=(0, 0, 0, 150))
    d.ellipse([c - R, c - R, c + R, c + R], fill=(22, 22, 24, 255))
    for k in range(36):
        a = angle + k * math.tau / 36
        d.line([(c + math.cos(a) * R * 0.86, c + math.sin(a) * R * 0.86),
                (c + math.cos(a) * R * 0.99, c + math.sin(a) * R * 0.99)], fill=(48, 48, 52, 255), width=max(1, s // 48))
    rc = R * 0.78
    for i in range(24):  # cap: a slight dome, lit from above
        t = i / 23
        r = rc * (1 - t * 0.9)
        v = round(26 + 22 * t)
        off = -rc * 0.12 * t
        d.ellipse([c - r, c - r + off, c + r, c + r + off], fill=(v, v, v + 2, 255))
    if pointer:
        d.line([(c + math.cos(angle) * rc * 0.25, c + math.sin(angle) * rc * 0.25),
                (c + math.cos(angle) * R * 0.97, c + math.sin(angle) * R * 0.97)], fill=(244, 244, 240, 255), width=max(2, s // 16))
    return im.resize((size, size), Image.LANCZOS)

def knob_strip(size, frames=31):
    strip = Image.new("RGBA", (size, size * frames), (0, 0, 0, 0))
    for f in range(frames):
        a = math.radians(-225 + 270 * f / (frames - 1))  # 7 o'clock to 5 o'clock
        strip.paste(knob_frame(size, a), (0, f * size))
    return strip

def led(size, colour):
    s = size * SS
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.ellipse([0, 0, s - 1, s - 1], fill=(10, 10, 10, 255))
    m = s * 0.12
    d.ellipse([m, m, s - 1 - m, s - 1 - m], fill=colour + (255,))
    if colour[0] + colour[1] + colour[2] > 200:  # lit: a hot centre and a glint
        k = s * 0.3
        hot = tuple(min(255, v + 80) for v in colour)
        d.ellipse([k, k, s - 1 - k, s - 1 - k], fill=hot + (255,))
    g = s * 0.22
    d.ellipse([g, g * 0.8, g * 2.1, g * 1.9], fill=(255, 255, 255, 110))
    return im.resize((size, size), Image.LANCZOS)

def main():
    guides, out = sys.argv[1], sys.argv[2]
    global W, H
    guide = json.load(open(os.path.join(guides, "layout.json")))["panel"]
    layout = json.load(open(os.path.join(out, "skin.json")))["layout"]
    W, H = layout["width"], layout["height"]
    images = os.path.join(out, "images")
    os.makedirs(images, exist_ok=True)
    for name, items in guide.items():
        page, half = name.rsplit("-", 1)
        for scale, suffix in [(1, "_1x"), (1.5, "_1h5x")]:
            background(items, layout, page, int(half), scale).save(
                os.path.join(images, "background-" + name + suffix + ".png"), optimize=True)
    for scale, suffix in [(1, "_1x"), (1.5, "_1h5x")]:
        k = round(48 * scale)
        knob_strip(k).save(os.path.join(images, "knob" + suffix + ".png"), optimize=True)
        knob_frame(k, 0, pointer=False).save(os.path.join(images, "knobdata" + suffix + ".png"))
        l = round(8 * scale)
        led(l, (28, 30, 24)).save(os.path.join(images, "ledoff" + suffix + ".png"))
        led(l, (70, 230, 60)).save(os.path.join(images, "ledorange" + suffix + ".png"))   # lit: green
        led(l, (240, 50, 30)).save(os.path.join(images, "ledactivity" + suffix + ".png"))  # notes: red
        led(l, (240, 50, 30)).save(os.path.join(images, "ledred" + suffix + ".png"))

if __name__ == "__main__":
    main()
