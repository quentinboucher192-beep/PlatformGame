#!/usr/bin/env python3
"""L'Antichambre, the pictures of two of Bip's cards: assets/ui/outremonde_cartes.png and its clips
(assets/animations/outremonde_cartes.json), 8 frames of 32 x 32 a row, all drawn here, animated (loops), with no randomness:

* 0 salle_eteinte: a room not visited yet, a dark frame where a mote drifts;
* 1 salle_allumee: a room visited, its frame and its air lit in green, breathing;
* 2 case: a slot of the bag, a glint going round its frame;
* 3 case_or: the quick slot, its gold ring turning.

Drawn pixel by pixel (rounded frames, a light going round them); an xK version has the same pixels, K times larger (the cards show them small).

    python3 tools/assetgen/outremonde_cartes.py [--check | --scale 4 --out DIR]
"""
import json
import math
import os
import sys

from PIL import Image

from outremonde_armures import ASSETS, deliver, options

CELL, FRAMES = 32, 8
TAU = 2 * math.pi
NIGHT = (30, 24, 60, 170)
VIOLET = (150, 130, 200, 255)
PALE = (206, 192, 240, 255)
MINT = (143, 232, 160, 255)
LEAF = (143, 232, 160)
GOLD = (255, 209, 102, 255)
SUN = (255, 240, 190, 255)
AMBER = (214, 150, 60, 255)


def within(x, y, inset, rad):
    """Whether a pixel is in the rounded square `inset` from the cell's edge."""
    lo, hi = inset, CELL - 1 - inset
    if not (lo <= x <= hi and lo <= y <= hi):
        return False
    cx = min(max(x, lo + rad), hi - rad)
    cy = min(max(y, lo + rad), hi - rad)
    return (x - cx) ** 2 + (y - cy) ** 2 <= rad * rad + 1


def ring(thick):
    """The pixels of the frame, and those it holds."""
    line, held = [], []
    for y in range(CELL):
        for x in range(CELL):
            if not within(x, y, 1, 4):
                continue
            (held if within(x, y, 1 + thick, max(0, 4 - thick)) else line).append((x, y))
    return line, held


def framed(fill, line, thick=2):
    img = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    px = img.load()
    edge, held = ring(thick)
    for x, y in held:
        px[x, y] = fill
    for x, y in edge:
        px[x, y] = line
    return img, px


def inside(inset):
    return [(x, y) for y in range(CELL) for x in range(CELL) if within(x, y, inset, 2)]


def salle_eteinte(f):
    img, px = framed(NIGHT, VIOLET)
    # A mote of dust drifting across the dark room.
    t = f / FRAMES
    x = 7 + round(17 * t)
    y = 16 + round(4 * math.sin(TAU * t))
    px[x, y] = (150, 130, 200, 200)
    px[(x + 12 - 7) % 18 + 7, 31 - y] = (150, 130, 200, 110)
    return img


def salle_allumee(f):
    t = f / FRAMES
    breath = 0.5 + 0.5 * math.sin(TAU * t)
    img, px = framed(LEAF + (round(92 + 36 * breath),), MINT)
    # The light of the room: a soft heart, and two sparks rising.
    for x, y in inside(4):
        d = math.hypot(x - 15.5, y - 15.5)
        if d < 5.5 + 2.0 * breath:
            px[x, y] = LEAF + (round(150 + 40 * breath),)
    for k in range(2):
        u = (t + 0.5 * k) % 1.0
        sx, sy = (10, 21)[k], 25 - round(18 * u)
        px[sx, sy] = (236, 255, 240, round(255 * (1 - u)))
    return img


def glint(px, thick, at, tones):
    """A light running round a frame: its head at `at` of the turn, its tail behind, one tone a step."""
    for x, y in ring(thick)[0]:
        turn = (math.atan2(y - 15.5, x - 15.5) / TAU - at) % 1.0
        back = int((1.0 - turn) * 40) if turn > 0.5 else 99
        if back < len(tones):
            px[x, y] = tones[back]


def case(f):
    img, px = framed(NIGHT, VIOLET)
    glint(px, 2, f / FRAMES, (PALE, PALE, (186, 170, 226, 255), (168, 150, 214, 255)))
    return img


def case_or(f):
    img, px = framed(NIGHT, GOLD, thick=3)
    for x, y in ring(3)[0]:
        if within(x, y, 3, 2):
            px[x, y] = AMBER
    # The ring turns: two lights opposite each other.
    for half in (0.0, 0.5):
        glint(px, 2, f / FRAMES + half, (SUN, SUN, SUN, (255, 226, 150, 255), (255, 226, 150, 255)))
    return img


ROWS = (("salle_eteinte", salle_eteinte), ("salle_allumee", salle_allumee), ("case", case), ("case_or", case_or))

def clips(names):
    return {name: {"row": r, "count": FRAMES, "fps": 8, "loop": True} for r, name in enumerate(names)}


# The animation files (assets/animations/): this sheet's, and one over the EXISTING sheet of the vif (outremonde_vif.py,
# read by its rows in the game) so that the card « Le vif et les armures » plays its drop, its ring and a plate.
FILES = {
    "animations/outremonde_cartes.json": {"texture": "ui/outremonde_cartes.png", "frameWidth": CELL, "frameHeight": CELL,
                                          "pivot": [CELL // 2, CELL // 2], "clips": clips([name for name, _ in ROWS])},
    "animations/outremonde_cartes_vif.json": {"texture": "ui/outremonde_vif.png", "frameWidth": 32, "frameHeight": 32, "pivot": [16, 16],
                                              "clips": clips(["grains", "goutte", "anneau", "ramure", "rancune"])},
}


def files(a):
    """Writes the animation files, or with --check says whether they are these ones (an xK version has none)."""
    same = True
    for rel, data in FILES.items():
        path = os.path.join(ASSETS, *rel.split("/"))
        if a.check:
            try:
                with open(path, encoding="utf-8") as f:
                    ok = json.load(f) == data
            except (OSError, ValueError):
                ok = False
            print("  %s: %s" % (rel, "up to date" if ok else "DIFFERS from its generator"))
            same = same and ok
        elif a.scale == 1:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                json.dump(data, f, indent=1)
                f.write("\n")
            print("  %s" % path)
    return same


def build(scale=1):
    out = Image.new("RGBA", (CELL * FRAMES, CELL * len(ROWS)), (0, 0, 0, 0))
    for r, (_, row) in enumerate(ROWS):
        for f in range(FRAMES):
            out.paste(row(f), (f * CELL, r * CELL))
    return out.resize((out.width * scale, out.height * scale), Image.NEAREST) if scale != 1 else out


def main():
    a = options("L'Antichambre: the rooms and the bag's slots of Bip's cards.")
    sheet = deliver(build(a.scale), "ui/outremonde_cartes.png", a)
    return 0 if files(a) and sheet else 1


if __name__ == "__main__":
    sys.exit(main())
