#!/usr/bin/env python3
"""2.186: the textures of the pipes and the hit blocks — sprites/objects/pipes_blocks.png + .json.

    python3 pipes_blocks_art.py                      # the ×1 sheet, installed in assets/sprites/objects
    python3 pipes_blocks_art.py --scale 4 --out DIR  # the same sheet 4 times finer (proposed on the site)

Same method as mechanics_art.py (its canvas, grain and light): drawn SS times larger and reduced. The metal and
the bricks are grey, tinted by the game toward the place's material (game/gameplay/entities/MechanicArt.cpp); the
rune of the blocks and the vine keep their own colours. Frames in logical pixels: {"frames": {"name": [x, y, w, h]}}.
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

FRAMES = (
    [("pipe_lip", 64, 16), ("pipe_body", 56, 16)]
    + [("block_rune", 32, 32), ("block_used", 32, 32)]
    + [(f"brick{i}", 32, 32) for i in range(3)]
    + [("vine_seg", 16, 16), ("vine_top", 16, 16)]
)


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


def cylinder(c: Canvas, x0, x1, y0, y1, base):
    """A round body lit from the left: bands from a highlight to a deep shade."""
    n = 24
    for i in range(n):
        t = (i + 0.5) / n
        light = 1.25 - 0.75 * t + 0.35 * math.exp(-((t - 0.22) ** 2) / 0.01)
        col = tuple(int(min(255, v * light)) for v in base[:3]) + (255,)
        c.rect(x0 + (x1 - x0) * i / n, y0, x0 + (x1 - x0) * (i + 1) / n + 0.05, y1, col)


def pipe_lip(c: Canvas):
    """The mouth's collar: a thick forged ring with its bolts, the opening's dark edge on top."""
    cylinder(c, 0, 64, 1, 16, (168, 170, 182))
    c.rect(0, 0, 64, 2.2, (44, 40, 46, 255))      # the opening seen over the rim
    c.rect(1.5, 2.2, 62.5, 3.0, (226, 228, 238, 255))
    c.rect(0, 14.6, 64, 16, (72, 74, 86, 255))
    grain(c, 1201, amount=9)
    for x in (5, 17, 29, 41, 53):
        c.ellipse(x - 1.4 + 2, 7.4, x + 1.4 + 2, 10.2, (90, 92, 104, 255))
        c.ellipse(x - 0.8 + 2, 7.8, x + 0.4 + 2, 9.0, (236, 238, 246, 255))


def pipe_body(c: Canvas):
    """A length of the pipe (tiled downward): the same round metal, a seam and a weld bead."""
    cylinder(c, 0, 56, 0, 16, (150, 152, 166))
    grain(c, 1202, amount=8)
    c.rect(0, 11.5, 56, 12.4, (96, 98, 112, 255))
    c.rect(0, 12.4, 56, 13.0, (204, 206, 218, 160))
    for x in range(3, 56, 7):
        c.ellipse(x - 0.7, 11.3, x + 0.7, 12.7, (120, 122, 136, 255))


def block_frame(c: Canvas, seed, body, edge):
    c.rect(0, 0, 32, 32, edge, r=2)
    c.rect(2, 2, 30, 30, body, r=1)
    grain(c, seed, amount=12)
    c.rect(2, 2, 30, 3, (255, 255, 255, 70))
    c.rect(2, 29, 30, 30, (0, 0, 0, 80))
    for (x, y) in ((4.5, 4.5), (27.5, 4.5), (4.5, 27.5), (27.5, 27.5)):
        c.ellipse(x - 1.2, y - 1.2, x + 1.2, y + 1.2, (*edge[:3], 255))
        c.ellipse(x - 0.6, y - 0.9, x + 0.3, y, (230, 226, 214, 255))


def star(c: Canvas, cx, cy, r_out, r_in, col, points=4, turn=0.0):
    pts = []
    for i in range(points * 2):
        a = turn + math.pi * i / points - math.pi / 2
        r = r_out if i % 2 == 0 else r_in
        pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
    c.poly(pts, col)


def block_rune(c: Canvas, used):
    """A rune block: a basalt cube in an iron frame; lit, a four-pointed star crystal glows in it (spent: dark)."""
    block_frame(c, 1301 if not used else 1302, (70, 62, 66, 255) if not used else (52, 48, 52, 255), (36, 32, 36, 255))
    if used:
        star(c, 16, 16, 9, 3.2, (88, 80, 84, 255))
        star(c, 16, 16, 6, 2.0, (70, 64, 68, 255))
        shade(c)
        return
    halo = Image.new("RGBA", c.img.size, (0, 0, 0, 0))
    hc = Canvas(32, 32, c.k)
    hc.img = halo
    from PIL import ImageDraw, ImageFilter
    hc.d = ImageDraw.Draw(hc.img)
    hc.ellipse(5, 5, 27, 27, (255, 190, 80, 150))
    hc.img = hc.img.filter(ImageFilter.GaussianBlur(4 * c.k))
    c.img.alpha_composite(hc.img)
    c.d = ImageDraw.Draw(c.img)
    star(c, 16, 16, 10, 3.4, (255, 214, 120, 255))
    star(c, 16, 16, 7, 2.4, (255, 244, 200, 255))
    star(c, 16, 16, 4.5, 1.4, (120, 240, 230, 255), turn=math.pi / 4)  # the cosmic core
    shade(c, top=0.08, bottom=-0.12)


def brick(c: Canvas, seed):
    """Fired bricks in three courses, chipped and cracked: the blocks that break (grey: tinted by the game)."""
    rng = np.random.default_rng(seed)
    c.rect(0, 0, 32, 32, (96, 92, 96, 255))  # the mortar
    for row in range(3):
        y0 = row * 32 / 3 + 0.8
        off = 0 if row % 2 == 0 else -8
        x = off
        while x < 32:
            w = 16
            tint = 1.0 + rng.normal(0, 0.07)
            col = tuple(int(min(255, v * tint)) for v in (196, 188, 186)) + (255,)
            c.rect(max(0.6, x + 0.6), y0, min(31.4, x + w - 0.6), y0 + 32 / 3 - 1.6, col, r=0.8)
            x += w
    grain(c, seed, amount=14)
    for _ in range(int(rng.integers(2, 4))):  # cracks
        x0, y0 = rng.uniform(4, 28), rng.uniform(3, 12)
        pts = [(x0, y0)]
        for _ in range(4):
            x0 += rng.uniform(-3, 3)
            y0 += rng.uniform(2, 5)
            pts.append((x0, min(31, y0)))
        c.line(pts, (60, 54, 58, 220), 0.7)
    c.rect(0, 0, 32, 1.0, (238, 236, 240, 120))
    shade(c)


def vine(c: Canvas, top):
    """A climbing vine (tiled upward): a twisted stem with leaves left and right; the top ends in a bud."""
    stem, dark, leaf = (70, 150, 66, 255), (34, 86, 40, 255), (110, 196, 84, 255)
    y_end = 6 if top else 0
    pts = [(8 + 1.6 * math.sin(t / 16 * math.pi * 2), 16 - t) for t in range(0, 17 - y_end)]
    c.line(pts, dark, 3.4)
    c.line(pts, stem, 2.2)
    for (y, side) in ((12, -1), (5, 1)) if not top else ((12, -1),):
        x = 8 + side * 1.2
        c.poly([(x, y), (x + side * 6.5, y - 3.2), (x + side * 3.0, y + 1.6)], leaf)
        c.line([(x, y), (x + side * 5.2, y - 2.4)], dark, 0.6)
    if top:
        c.ellipse(5.2, 2.0, 10.8, 8.6, leaf)
        c.ellipse(6.4, 3.0, 9.0, 5.6, (190, 236, 150, 255))
        c.ellipse(7.2, 0.6, 9.4, 3.0, (255, 140, 170, 255))  # a flower about to open
    grain(c, 1401 + top, amount=8)


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    if name == "pipe_lip":
        pipe_lip(c)
    elif name == "pipe_body":
        pipe_body(c)
    elif name in ("block_rune", "block_used"):
        block_rune(c, name == "block_used")
    elif name.startswith("brick"):
        brick(c, 1501 + int(name[-1]))
    elif name in ("vine_seg", "vine_top"):
        vine(c, name == "vine_top")
    else:
        raise KeyError(name)
    return c.img


def build(scale):
    rects, height = pack()
    k = scale * SS
    sheet = Image.new("RGBA", (SHEET_W * scale, height * scale), (0, 0, 0, 0))
    for name, (x, y, w, h) in rects.items():
        img = draw(name, k).resize((w * scale, h * scale), Image.LANCZOS)
        sheet.alpha_composite(img, (x * scale, y * scale))
    return sheet, rects


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--out")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    out = a.out or OUT
    os.makedirs(out, exist_ok=True)
    sheet, rects = build(a.scale)
    sheet.save(os.path.join(out, "pipes_blocks.png"), optimize=True)
    if a.scale == 1:
        with open(os.path.join(out, "pipes_blocks.json"), "w", encoding="utf-8") as f:
            json.dump({"texture": "sprites/objects/pipes_blocks.png", "frames": rects}, f, indent=1)
            f.write("\n")
    print(f"pipes_blocks.png ×{a.scale}: {sheet.size[0]}×{sheet.size[1]}, {len(rects)} images -> {out}")


if __name__ == "__main__":
    main()
