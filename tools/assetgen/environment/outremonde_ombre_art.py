#!/usr/bin/env python3
"""L'Outremonde, étape 3 : what only the Ombre form of Nova passes — sprites/objects/outremonde_ombre.png + .json.

    python3 tools/assetgen/environment/outremonde_ombre_art.py
    python3 tools/assetgen/environment/outremonde_ombre_art.py --scale 4 --out DIR   # the same sheet 4 times finer

Same method as outremonde_boule_art.py (mechanics_art's canvas, grain and light): drawn SS times larger and reduced.
Frames in logical pixels: {"frames": {"name": [x, y, w, h]}}. A new sheet: no existing image is rewritten.

* the grate (« om_grille »): grille_top (its first tile, under the lintel), grille0..1 (a tile of its bars, tiled
  downward), grille_glint0..3 (a glint that runs down a bar: the game draws it over the tiles in turn). Grey iron:
  the game tints it with the place's.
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
NAME = "outremonde_ombre"

FRAMES = [("grille_top", 16, 16)] + [(f"grille{i}", 16, 16) for i in range(2)] + [(f"grille_glint{i}", 4, 8) for i in range(4)]

BARS = (2.5, 7.0, 11.5)  # the bars' left edges (each 2 px wide): gaps of 2.5 px, a shadow's width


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


def bar(c: Canvas, x, y0, y1):
    """One iron bar, lit from the left: a light edge, its body, a dark edge."""
    c.rect(x, y0, x + 2.0, y1, (118, 124, 142, 255))
    c.rect(x, y0, x + 0.6, y1, (214, 220, 234, 255))
    c.rect(x + 1.4, y0, x + 2.0, y1, (52, 56, 74, 255))


def grille(c: Canvas, kind):
    """A tile of the grate: three bars and a cross band riveted to them. `kind` 0, 1: a tile (the band high or low);
    2: its first tile, the lintel across its top."""
    for x in BARS:
        bar(c, x, 0, 16)
    band = (3.0, 11.0)[kind] if kind < 2 else 12.0
    c.rect(1.0, band, 15.0, band + 2.2, (96, 102, 122, 255), r=0.4)
    c.rect(1.0, band, 15.0, band + 0.6, (220, 226, 238, 255))
    c.rect(1.0, band + 1.6, 15.0, band + 2.2, (44, 48, 64, 255))
    for x in BARS:
        c.ellipse(x + 0.2, band + 0.4, x + 1.8, band + 2.0, (70, 74, 94, 255))
        c.ellipse(x + 0.4, band + 0.5, x + 1.1, band + 1.2, (240, 244, 252, 255))
    if kind == 2:
        c.rect(0, 0, 16, 4.0, (104, 110, 130, 255), r=0.6)
        c.rect(0, 0, 16, 1.0, (226, 232, 244, 255))
        c.rect(0, 3.2, 16, 4.0, (40, 44, 60, 255))
        for cx in (3.0, 13.0):
            c.ellipse(cx - 1.0, 1.0, cx + 1.0, 3.0, (64, 68, 88, 255))
            c.ellipse(cx - 0.6, 1.2, cx + 0.2, 2.0, (240, 244, 252, 255))
    grain(c, 3301 + kind, amount=6)


def glint(c: Canvas, i):
    """A glint on a bar's light edge, travelling down: brightest in the middle frames."""
    a = (0.45, 1.0, 0.8, 0.35)[i]
    y = 1.0 + i * 1.6
    c.ellipse(0.4, y, 3.6, y + 4.0, (255, 255, 255, int(70 * a)))
    c.ellipse(1.2, y + 0.8, 2.8, y + 3.2, (255, 255, 255, int(220 * a)))


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    i = int(name[-1]) if name[-1].isdigit() else 0
    if name == "grille_top":
        grille(c, 2)
    elif name.startswith("grille_glint"):
        glint(c, i)
    elif name.startswith("grille"):
        grille(c, i)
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
