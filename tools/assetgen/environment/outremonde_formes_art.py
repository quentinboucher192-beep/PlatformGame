#!/usr/bin/env python3
"""L'Outremonde, étape 3 : what only a form of Nova passes — sprites/objects/outremonde_formes.png + .json.

    python3 tools/assetgen/environment/outremonde_formes_art.py
    python3 tools/assetgen/environment/outremonde_formes_art.py --scale 4 --out DIR   # the same sheet 4 times finer

Same method as mechanics_art.py (its canvas, grain and light): drawn SS times larger and reduced. Frames in logical
pixels: {"frames": {"name": [x, y, w, h]}}. Each object has its tiles and a short animation (four images):

* the crack (« crevice », the Mini's): crack0..2 (a tile of the passage: the dark of the rock between two broken
  lips), crack_dust0..3 (motes drifting in it);
* the pipe (the same passage, in metal): tube0..1 (a length, a collar), tube_air0..3 (the draught in it);
* the wire (« wire », the Mini's): wire0..3 (a length, a spark running along it), wire_post;
* soft earth (« soft_earth », the Foreuse's): earth0..2 (a tile), earth_dug0..1 (the tunnel left behind),
  earth_fall0..3 (a tile crumbling).
"""
from __future__ import annotations

import argparse
import json
import math
import os

import numpy as np
from PIL import Image

from mechanics_art import SS, Canvas, grain, shade

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
SHEET_W = 128
NAME = "outremonde_formes"

FRAMES = (
    [(f"crack{i}", 16, 16) for i in range(3)]
    + [(f"crack_dust{i}", 16, 16) for i in range(4)]
    + [(f"tube{i}", 16, 16) for i in range(2)]
    + [(f"tube_air{i}", 16, 16) for i in range(4)]
    + [(f"wire{i}", 16, 8) for i in range(4)]
    + [("wire_post", 8, 16)]
    + [(f"earth{i}", 16, 16) for i in range(3)]
    + [(f"earth_dug{i}", 16, 16) for i in range(2)]
    + [(f"earth_fall{i}", 16, 16) for i in range(4)]
)

DARK = (10, 9, 20, 255)


def pack():
    x = y = row_h = 0
    rects = {}
    for name, w, h in FRAMES:
        if x + w > SHEET_W:
            x, y, row_h = 0, y + row_h, 0
        rects[name] = [x, y, w, h]
        x += w
        row_h = max(row_h, h)
    return rects, y + row_h


def crack(c: Canvas, seed):
    """The passage through the rock: its dark, and the two broken lips (grey: the game tints them with the place's
    stone). The lips keep to the two rows at the top and the bottom: the Mini's 10 px always show between them."""
    rng = np.random.default_rng(seed)
    c.rect(0, 0, 16, 16, DARK)
    c.rect(0, 5, 16, 11, (18, 16, 34, 255))
    for top in (True, False):
        pts = [(0, 0 if top else 16)]
        x = 0.0
        while x < 16:
            depth = rng.uniform(1.0, 3.2)
            pts.append((x, depth if top else 16 - depth))
            x += rng.uniform(1.6, 3.4)
        pts.append((16, rng.uniform(1.0, 2.6) if top else 16 - rng.uniform(1.0, 2.6)))
        pts.append((16, 0 if top else 16))
        c.poly(pts, (150, 146, 156, 255))
        edge = [p for p in pts[1:-1]]
        c.line(edge, (224, 222, 232, 255) if not top else (84, 80, 92, 255), 0.5)
    grain(c, seed, amount=10)


def crack_dust(c: Canvas, i):
    """Motes in the passage, drifting to the right and blinking (drawn over the tiles)."""
    rng = np.random.default_rng(77)
    for n in range(5):
        x = (rng.uniform(0, 16) + i * 4.0 * (0.6 + 0.2 * n)) % 16
        y = rng.uniform(5.0, 11.0) + math.sin((i + n) * math.pi / 2) * 0.6
        a = int(90 + 120 * abs(math.sin((i + n * 1.7) * math.pi / 4)))
        r = 0.45 if n % 2 else 0.3
        c.ellipse(x - r, y - r, x + r, y + r, (210, 236, 255, a))


def tube(c: Canvas, collar):
    """A length of a narrow pipe seen in cut: its dark inside, a metal wall above and under it; a collar every few
    tiles (bolted ring)."""
    c.rect(0, 0, 16, 16, DARK)
    c.rect(0, 4.5, 16, 11.5, (20, 20, 40, 255))
    for y0, y1, lit in ((0, 3, True), (13, 16, False)):
        base = (158, 162, 178) if lit else (118, 122, 140)
        for s in range(6):
            t = (s + 0.5) / 6
            k = 1.2 - 0.55 * t if lit else 0.85 + 0.3 * t
            c.rect(0, y0 + (y1 - y0) * s / 6, 16, y0 + (y1 - y0) * (s + 1) / 6 + 0.05, tuple(int(min(255, v * k)) for v in base) + (255,))
    c.rect(0, 3, 16, 3.5, (40, 40, 58, 255))
    c.rect(0, 12.5, 16, 13, (40, 40, 58, 255))
    if collar:
        for y0, y1 in ((0, 4.2), (11.8, 16)):
            c.rect(5, y0, 11, y1, (196, 200, 214, 255), r=0.6)
            c.rect(5, y0, 5.8, y1, (236, 238, 246, 255))
            c.rect(10.2, y0, 11, y1, (96, 100, 116, 255))
        for cy in (2.0, 14.0):
            c.ellipse(7.2, cy - 0.8, 8.8, cy + 0.8, (90, 94, 108, 255))
            c.ellipse(7.5, cy - 0.6, 8.2, cy + 0.1, (240, 242, 250, 255))
    grain(c, 2101 + collar, amount=7)


def tube_air(c: Canvas, i):
    """The draught: short streaks sliding to the right."""
    for n, y in enumerate((6.0, 8.0, 10.0)):
        x = (n * 5.5 + i * 4.0) % 16
        a = 150 - 30 * n
        c.line([(x, y), (x + 3.5, y)], (170, 222, 255, a), 0.45)
        if x + 3.5 > 16:
            c.line([(x - 16, y), (x - 12.5, y)], (170, 222, 255, a), 0.45)


def wire(c: Canvas, i):
    """A taut wire (the top of the frame is where the Mini walks): two twisted strands, a spark running along."""
    c.line([(0, 1.2), (16, 1.2)], (60, 64, 80, 255), 1.1)
    c.line([(0, 0.9), (16, 0.9)], (176, 184, 204, 255), 0.5)
    for x in range(0, 16, 4):
        c.line([(x + 1, 1.5), (x + 3, 0.7)], (100, 106, 126, 255), 0.35)
    sx = 2.0 + i * 4.0
    c.ellipse(sx - 2.2, -1.0, sx + 2.2, 3.4, (120, 236, 255, 70))
    c.ellipse(sx - 1.0, 0.1, sx + 1.0, 2.2, (190, 250, 255, 210))
    c.ellipse(sx - 0.45, 0.65, sx + 0.45, 1.6, (255, 255, 255, 255))


def wire_post(c: Canvas):
    """Where a wire is tied: an eye bolt in the rock."""
    c.rect(2.6, 2.0, 5.4, 16, (104, 108, 124, 255), r=0.6)
    c.rect(2.6, 2.0, 3.4, 16, (176, 180, 196, 255))
    c.ellipse(1.2, 0.2, 6.8, 5.0, (150, 156, 174, 255))
    c.ellipse(2.8, 1.5, 5.2, 3.7, (24, 22, 40, 255))
    c.ellipse(1.8, 0.6, 4.0, 2.2, (232, 236, 246, 200))
    grain(c, 2201, amount=7)


def earth(c: Canvas, seed):
    """Soft earth: loose brown soil, clods and small stones, a few roots."""
    rng = np.random.default_rng(seed)
    c.rect(0, 0, 16, 16, (128, 88, 54, 255))
    for _ in range(14):
        x, y, r = rng.uniform(0, 16), rng.uniform(0, 16), rng.uniform(0.9, 2.2)
        shade_ = rng.uniform(0.8, 1.2)
        col = tuple(int(min(255, v * shade_)) for v in (140, 98, 60)) + (255,)
        c.ellipse(x - r, y - r * 0.8, x + r, y + r * 0.8, col)
        c.ellipse(x - r * 0.6, y - r * 0.7, x + r * 0.2, y - r * 0.2, (176, 130, 84, 200))
    for _ in range(4):
        x, y, r = rng.uniform(1, 15), rng.uniform(1, 15), rng.uniform(0.5, 1.0)
        c.ellipse(x - r, y - r, x + r, y + r, (196, 186, 170, 255))
        c.ellipse(x - r * 0.5, y - r * 0.7, x + r * 0.1, y - r * 0.1, (240, 234, 222, 255))
    for _ in range(2):
        x, y = rng.uniform(2, 14), rng.uniform(2, 12)
        pts = [(x, y)]
        for _ in range(3):
            x += rng.uniform(-2.5, 2.5)
            y += rng.uniform(1.0, 2.2)
            pts.append((x, y))
        c.line(pts, (84, 54, 34, 255), 0.55)
    grain(c, seed, amount=14)
    shade(c, top=0.06, bottom=-0.08)


def earth_dug(c: Canvas, seed):
    """What the drill leaves: the dark of a tunnel, scratches of its bit, crumbs."""
    rng = np.random.default_rng(seed)
    c.rect(0, 0, 16, 16, (38, 26, 22, 255))
    for _ in range(7):
        x, y = rng.uniform(0, 16), rng.uniform(0, 16)
        c.line([(x, y), (x + rng.uniform(2, 5), y + rng.uniform(-1.2, 1.2))], (58, 40, 30, 255), 0.5)
    for _ in range(5):
        x, y, r = rng.uniform(0, 16), rng.uniform(0, 16), rng.uniform(0.4, 0.9)
        c.ellipse(x - r, y - r, x + r, y + r, (86, 60, 40, 255))
    grain(c, seed, amount=8)


def earth_fall(c: Canvas, i):
    """A tile giving way: clods flying apart, smaller and fainter at each image."""
    rng = np.random.default_rng(2301)
    t = (i + 1) / 4.0
    for _ in range(9):
        ang = rng.uniform(0, 2 * math.pi)
        dist = rng.uniform(1.5, 7.0) * t
        r = rng.uniform(0.9, 2.0) * (1.0 - 0.6 * t)
        x, y = 8 + math.cos(ang) * dist, 8 + math.sin(ang) * dist * 0.8 + 2.5 * t * t
        a = int(255 * (1.0 - 0.75 * t))
        c.ellipse(x - r, y - r * 0.8, x + r, y + r * 0.8, (146, 102, 62, a))
        c.ellipse(x - r * 0.6, y - r * 0.7, x + r * 0.1, y - r * 0.2, (188, 142, 94, a))


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    i = int(name[-1]) if name[-1].isdigit() else 0
    if name.startswith("crack_dust"):
        crack_dust(c, i)
    elif name.startswith("crack"):
        crack(c, 2001 + i)
    elif name.startswith("tube_air"):
        tube_air(c, i)
    elif name.startswith("tube"):
        tube(c, i == 1)
    elif name == "wire_post":
        wire_post(c)
    elif name.startswith("wire"):
        wire(c, i)
    elif name.startswith("earth_dug"):
        earth_dug(c, 2401 + i)
    elif name.startswith("earth_fall"):
        earth_fall(c, i)
    elif name.startswith("earth"):
        earth(c, 2501 + i)
    else:
        raise KeyError(name)
    return c.img


def build(scale=1):
    rects, height = pack()
    k = scale * SS
    sheet = Image.new("RGBA", (SHEET_W * scale, height * scale), (0, 0, 0, 0))
    for name, (x, y, w, h) in rects.items():
        img = draw(name, k).resize((w * scale, h * scale), Image.LANCZOS)
        sheet.alpha_composite(img, (x * scale, y * scale))
    return sheet, rects


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1)
    ap.add_argument("--out", help="with --scale 2 or 4: the folder that receives sprites/objects/" + NAME + ".png")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    sheet, rects = build(a.scale)
    if a.scale > 1:  # the same sheet K times finer (docs/ASSET_OVERRIDES.md § 8): the image alone, the frames are the ×1's
        out = os.path.join(a.out, "sprites", "objects")
        os.makedirs(out, exist_ok=True)
        sheet.save(os.path.join(out, NAME + ".png"), optimize=True)
        print(f"{NAME}.png ×{a.scale}: {sheet.size[0]}×{sheet.size[1]} -> {out}")
        return
    os.makedirs(OUT, exist_ok=True)
    sheet.save(os.path.join(OUT, NAME + ".png"), optimize=True)
    with open(os.path.join(OUT, NAME + ".json"), "w", encoding="utf-8") as f:
        json.dump({"texture": f"sprites/objects/{NAME}.png", "frames": rects}, f, indent=1)
        f.write("\n")
    print(f"{NAME}.png: {sheet.size[0]}×{sheet.size[1]}, {len(rects)} images -> {OUT}")


if __name__ == "__main__":
    main()
