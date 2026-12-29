#!/usr/bin/env python3
"""L'Outremonde, étape 3 : what only the Hélico form of Nova clears — sprites/objects/outremonde_helico.png + .json.

    python3 tools/assetgen/environment/outremonde_helico_art.py
    python3 tools/assetgen/environment/outremonde_helico_art.py --scale 4 --out DIR   # the same sheet 4 times finer

Same method as outremonde_boule_art.py (mechanics_art's canvas, grain and light): drawn SS times larger and reduced.
Frames in logical pixels: {"frames": {"name": [x, y, w, h]}}. A new sheet: no existing image is rewritten.

* the dust cloud (« om_poussiere »): dust0..3 (a tile of thick dust, 16x16, tiled across the cloud; the game shows
  them in turn, a frame further on each tile, so that it churns), dust_puff0..2 (a puff blown off it, drawn over it
  while the rotor works at it). Grey-ochre: the game tints it with the place's.
"""
from __future__ import annotations

import argparse
import json
import math
import os

from PIL import Image

from mechanics_art import SS, Canvas, grain

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
SHEET_W = 64
NAME = "outremonde_helico"

FRAMES = [(f"dust{i}", 16, 16) for i in range(4)] + [(f"dust_puff{i}", 8, 8) for i in range(3)]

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


def dust(c: Canvas, i):
    """A tile of thick dust: overlapping billows, lit from the top left, their places turning with the frame so that
    the tiles churn; it fills the whole tile (the cloud is a wall) and wraps at its edges (tiles join)."""
    c.rect(0, 0, 16, 16, (150, 138, 118, 255))
    phase = i * math.pi / 2
    for k in range(7):
        a = phase + k * 2.1
        cx = (3.0 + k * 5.3 + 2.0 * math.cos(a)) % 16
        cy = (2.5 + k * 3.7 + 2.0 * math.sin(a)) % 16
        r = 3.0 + (k % 3) * 0.9
        for ox in (-16, 0, 16):
            for oy in (-16, 0, 16):
                x, y = cx + ox, cy + oy
                c.ellipse(x - r, y - r, x + r, y + r, (120, 108, 92, 255))
                c.ellipse(x - r * 0.85, y - r * 0.9, x + r * 0.6, y + r * 0.5, (176, 164, 142, 255))
                c.ellipse(x - r * 0.6, y - r * 0.75, x - r * 0.05, y - r * 0.2, (206, 196, 176, 255))
    grain(c, 3401 + i, amount=9)


def puff(c: Canvas, i):
    """A puff blown off the cloud, thinning as it flies."""
    a = (1.0, 0.7, 0.4)[i]
    r = 2.2 + i * 0.9
    c.ellipse(4 - r, 4 - r, 4 + r, 4 + r, (190, 178, 156, int(200 * a)))
    c.ellipse(4 - r * 0.6, 4 - r * 0.7, 4 + r * 0.1, 4 - r * 0.1, (222, 214, 196, int(220 * a)))


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    i = int(name[-1]) if name[-1].isdigit() else 0
    if name.startswith("dust_puff"):
        puff(c, i)
    elif name.startswith("dust"):
        dust(c, i)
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
