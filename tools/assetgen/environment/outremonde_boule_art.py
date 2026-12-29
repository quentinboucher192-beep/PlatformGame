#!/usr/bin/env python3
"""L'Outremonde, étape 3 : what only the Boule form of Nova takes — sprites/objects/outremonde_boule.png + .json.

    python3 tools/assetgen/environment/outremonde_boule_art.py
    python3 tools/assetgen/environment/outremonde_boule_art.py --scale 4 --out DIR   # the same sheet 4 times finer

Same method as outremonde_formes_art.py (mechanics_art's canvas, grain and light): drawn SS times larger and reduced.
Frames in logical pixels: {"frames": {"name": [x, y, w, h]}}. A new sheet: no existing image is rewritten.

* the gutter (« om_gouttiere »): rail0..2 (a length of its channel, 16x8, drawn level: the game turns it along the
  line — the top of the frame is where the ball rests), rail_light0..3 (the light that runs along it), strut (a leg
  under a slope, tiled downward);
* the flap (« om_battant »): flap_top (its first tile, under the hinge), flap0..1 (a tile of its plate), flap_hinge
  (the bar it hangs from). Grey metal: the game tints it with the place's.
"""
from __future__ import annotations

import argparse
import json
import os

from PIL import Image

from mechanics_art import SS, Canvas, grain

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
SHEET_W = 64
NAME = "outremonde_boule"

FRAMES = (
    [(f"rail{i}", 16, 8) for i in range(3)]
    + [(f"rail_light{i}", 8, 8) for i in range(4)]
    + [("strut", 8, 16)]
    + [("flap_top", 16, 16)]
    + [(f"flap{i}", 16, 16) for i in range(2)]
    + [("flap_hinge", 16, 8)]
)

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


def rail(c: Canvas, i):
    """A length of the channel, seen from the side: a lit lip where the ball rests, the trough under it, a dark
    underside; a rivet on some lengths, a turquoise seam on one."""
    c.rect(0, 0.0, 16, 1.2, (232, 236, 246, 255))
    c.rect(0, 1.2, 16, 2.6, (150, 158, 178, 255))
    c.rect(0, 2.6, 16, 4.4, (98, 106, 128, 255))
    c.rect(0, 4.4, 16, 5.2, (44, 48, 66, 255))
    if i == 1:
        c.ellipse(7.1, 2.3, 8.9, 4.1, (60, 64, 82, 255))
        c.ellipse(7.3, 2.4, 8.3, 3.3, (236, 240, 250, 255))
    if i == 2:
        c.rect(0, 2.9, 16, 3.5, GLOW + (190,))
        c.rect(0, 3.5, 16, 3.8, (20, 120, 116, 200))
    grain(c, 3101 + i, amount=6)


def rail_light(c: Canvas, i):
    """The light that runs along the channel: a mote, blinking."""
    a = (0.55, 1.0, 0.75, 0.4)[i]
    c.ellipse(0.6, 0.6, 7.4, 7.4, GLOW + (int(60 * a),))
    c.ellipse(2.2, 2.2, 5.8, 5.8, (150, 255, 240, int(190 * a)))
    c.ellipse(3.2, 3.2, 4.8, 4.8, (255, 255, 255, int(255 * a)))


def strut(c: Canvas):
    """A leg under a slope: a thin post, a cross brace (tiled downward)."""
    c.rect(3.0, 0, 5.0, 16, (104, 112, 134, 255))
    c.rect(3.0, 0, 3.6, 16, (186, 194, 212, 255))
    c.rect(4.5, 0, 5.0, 16, (58, 62, 82, 255))
    c.line([(1.0, 5.0), (7.0, 11.0)], (82, 90, 112, 255), 0.5)
    c.ellipse(3.2, 7.2, 4.8, 8.8, (214, 220, 234, 255))


def flap(c: Canvas, kind):
    """A tile of the hanging plate: riveted metal, lit from the left, a chevron that says « push ». `kind` 0, 1: a
    tile of the plate; 2: its first tile, strapped to the hinge."""
    c.rect(2.0, 0, 14.0, 16, (132, 140, 162, 255))
    c.rect(2.0, 0, 3.4, 16, (222, 228, 240, 255))
    c.rect(12.6, 0, 14.0, 16, (70, 76, 98, 255))
    c.rect(3.4, 0, 12.6, 0.6, (88, 94, 116, 255))
    for cy in (3.0, 13.0):
        for cx in (5.0, 11.0):
            c.ellipse(cx - 0.8, cy - 0.8, cx + 0.8, cy + 0.8, (64, 70, 90, 255))
            c.ellipse(cx - 0.6, cy - 0.7, cx + 0.2, cy + 0.0, (236, 240, 250, 255))
    if kind == 1:  # the chevron: the side a ball pushes it from, either way
        c.line([(6.0, 5.5), (8.0, 8.0), (6.0, 10.5)], GLOW + (230,), 0.6)
        c.line([(10.0, 5.5), (8.0, 8.0), (10.0, 10.5)], GLOW + (230,), 0.6)
    if kind == 2:
        for cx in (5.0, 11.0):
            c.rect(cx - 1.2, 0, cx + 1.2, 6.0, (188, 194, 212, 255), r=0.5)
            c.rect(cx - 1.2, 0, cx - 0.5, 6.0, (240, 244, 252, 255))
    grain(c, 3201 + kind, amount=7)


def flap_hinge(c: Canvas):
    """The bar the plate hangs from, a cap at each end."""
    c.rect(0.5, 2.6, 15.5, 5.4, (112, 120, 142, 255), r=1.2)
    c.rect(0.5, 2.6, 15.5, 3.4, (226, 232, 244, 255), r=0.6)
    c.rect(0.5, 4.8, 15.5, 5.4, (58, 62, 84, 255), r=0.4)
    for cx in (2.0, 14.0):
        c.ellipse(cx - 1.6, 2.2, cx + 1.6, 5.8, (84, 90, 112, 255))
        c.ellipse(cx - 1.0, 2.6, cx + 0.2, 3.8, (240, 244, 252, 255))


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    i = int(name[-1]) if name[-1].isdigit() else 0
    if name.startswith("rail_light"):
        rail_light(c, i)
    elif name.startswith("rail"):
        rail(c, i)
    elif name == "strut":
        strut(c)
    elif name == "flap_top":
        flap(c, 2)
    elif name == "flap_hinge":
        flap_hinge(c)
    elif name.startswith("flap"):
        flap(c, i)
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
