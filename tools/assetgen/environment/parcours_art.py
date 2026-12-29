#!/usr/bin/env python3
"""Les parcours : the tilted bounce surface and the aimed boost pad — sprites/objects/parcours.png + .json.

    python3 tools/assetgen/environment/parcours_art.py
    python3 tools/assetgen/environment/parcours_art.py --scale 4 --out DIR   # the same sheet 4 times finer

Same method as outremonde_boule_art.py (mechanics_art's canvas, grain and light): drawn SS times larger and reduced,
from explicit seeds (the same sheet at every run). Frames in logical pixels: {"frames": {"name": [x, y, w, h]}}.
The game turns every frame along its object (game/gameplay/entities/Parcours.cpp, MechanicEntities.cpp).

* the bounce surface (« bounce_slope »): slope0..2 (a length of its plate, 16x8, drawn level: a springy membrane on
  each face, coils between them), slope_end (its cap, the left one; flipped for the right), slope_ring0..3 (the
  membrane ringing where it was struck, laid over the plate), slope_arrow0..3 (the chevron on its face, pointing up:
  the way it throws, pulsing);
* the aimed boost pad (« boost_pad », « angle »): turbo0..3 (a chevron of flame pointing right, running).
"""
from __future__ import annotations

import argparse
import json
import os

from PIL import Image

from mechanics_art import SS, Canvas, grain, mix

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
SHEET_W = 64
NAME = "parcours"

FRAMES = (
    [(f"slope{i}", 16, 8) for i in range(3)]
    + [("slope_end", 8, 8)]
    + [(f"slope_ring{i}", 16, 8) for i in range(4)]
    + [(f"slope_arrow{i}", 8, 8) for i in range(4)]
    + [(f"turbo{i}", 16, 16) for i in range(4)]
)

PINK = (246, 196, 255)
VIOLET = (190, 92, 236)
DEEP = (78, 34, 112)
GLOW = (57, 240, 216)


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


def slope(c: Canvas, i):
    """A length of the plate seen from the side: a lit membrane on top and under, a coil between them; a seam of
    turquoise on one variant, a patch on another."""
    c.rect(0, 0.0, 16, 1.0, PINK + (255,))
    c.rect(0, 1.0, 16, 2.2, VIOLET + (255,))
    c.rect(0, 2.2, 16, 5.8, DEEP + (255,))
    c.rect(0, 5.8, 16, 7.0, VIOLET + (255,))
    c.rect(0, 7.0, 16, 8.0, mix(PINK, VIOLET, 0.5) + (255,))
    # The coil: a zigzag between the two membranes.
    pts = [(x, 2.6 if k % 2 == 0 else 5.4) for k, x in enumerate([0.5 + 2.5 * j for j in range(7)])]
    c.line(pts, (226, 214, 236, 255), 0.7)
    if i == 1:
        c.rect(0, 1.3, 16, 1.8, GLOW + (200,))
    if i == 2:
        c.ellipse(5.0, 0.2, 11.0, 2.0, mix(PINK, (255, 255, 255), 0.5) + (255,))
    grain(c, 4201 + i, amount=7)


def slope_end(c: Canvas):
    """The cap at its end: a rounded bolt of metal that holds the two membranes."""
    c.rect(1.0, 0.0, 8.0, 8.0, (120, 120, 140, 255), r=2.5)
    c.rect(1.8, 0.8, 7.2, 3.2, (196, 196, 214, 255), r=1.0)
    c.ellipse(3.0, 2.6, 6.0, 5.6, (62, 60, 80, 255))
    c.ellipse(3.6, 3.0, 5.0, 4.4, (230, 230, 240, 255))
    grain(c, 4211, amount=6)


def slope_ring(c: Canvas, i):
    """The membrane ringing: a light that spreads from the middle and fades (laid over the plate)."""
    spread = (2.5, 4.5, 6.5, 8.0)[i]
    a = (1.0, 0.8, 0.5, 0.25)[i]
    c.ellipse(8 - spread, -1.0, 8 + spread, 2.4, PINK + (int(230 * a),))
    c.ellipse(8 - spread, 5.6, 8 + spread, 9.0, PINK + (int(230 * a),))
    c.rect(8 - spread * 0.6, 2.4, 8 + spread * 0.6, 5.6, (255, 255, 255, int(110 * a)))


def slope_arrow(c: Canvas, i):
    """The chevron over its face, pointing away from it (up): it bobs and pulses."""
    dy = (0.0, -0.6, -1.0, -0.6)[i]
    a = (0.55, 0.8, 1.0, 0.8)[i]
    c.poly([(1.0, 6.0 + dy), (4.0, 2.4 + dy), (7.0, 6.0 + dy), (5.6, 6.0 + dy), (4.0, 4.2 + dy), (2.4, 6.0 + dy)], PINK + (int(255 * a),))
    c.poly([(2.0, 6.0 + dy), (4.0, 3.6 + dy), (6.0, 6.0 + dy), (5.6, 6.0 + dy), (4.0, 4.2 + dy), (2.4, 6.0 + dy)], (255, 255, 255, int(200 * a)))


def turbo(c: Canvas, i):
    """A chevron of flame pointing right, its tail flickering (the four frames run along the pad's aim)."""
    tail = (3.0, 1.5, 2.5, 0.8)[i]
    c.poly([(tail, 2.0), (9.0, 2.0), (15.0, 8.0), (9.0, 14.0), (tail, 14.0), (8.0, 8.0)], GLOW + (110,))
    c.poly([(tail + 2.0, 4.0), (9.0, 4.0), (13.0, 8.0), (9.0, 12.0), (tail + 2.0, 12.0), (8.5, 8.0)], (150, 255, 240, 220))
    c.poly([(9.5, 6.0), (12.0, 8.0), (9.5, 10.0), (10.2, 8.0)], (255, 255, 255, 255))


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    i = int(name[-1]) if name[-1].isdigit() else 0
    if name.startswith("slope_ring"):
        slope_ring(c, i)
    elif name.startswith("slope_arrow"):
        slope_arrow(c, i)
    elif name == "slope_end":
        slope_end(c)
    elif name.startswith("slope"):
        slope(c, i)
    elif name.startswith("turbo"):
        turbo(c, i)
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
