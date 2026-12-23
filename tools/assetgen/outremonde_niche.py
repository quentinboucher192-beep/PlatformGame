"""L'Outremonde, étape 5, « La niche et les deux objets de compagnon » (docs/OUTREMONDE.md) : what the niche, the whistle
and the collar show in the world — a sheet of its own (no existing sheet is touched), 64-px frames, a row per effect,
painted with the shapes of outremonde_compagnons.py.

    assets/sprites/companions/outremonde_niche.png
    assets/animations/outremonde_niche.json

    sleep     a companion resting at the niche: three « z » rising, one after the other (a loop)
    call      the whistle: rings of sound leaving Nova, two notes (once)
    arrive    the companion called arrives: a ring of light, sparks (once)
    collar    a collar put on: the collar turning round, its medal flashing (once)
    worn      the collar a companion wears, drawn over it: the band under its chin, the medal glinting (a loop)
    more      « +1 » to « +9 »: the companions asleep in the niche beyond those it shows (still frames, 10 a second)

    python3 tools/assetgen/outremonde_niche.py [--check | --scale 4 --out DIR]

--scale 2 or 4 writes a finer sheet under DIR, never under assets/: the game reads the x1 sheet.
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from PIL import Image

import outremonde_compagnons as oc

ROOT = oc.ROOT
F = oc.F
COLS = 10


def zed(cx, cy, r, a):
    """A « z »: two bars and the stroke between them."""
    top = oc.box(cx, cy - r, r, r * 0.22, 0, r * 0.2)
    bottom = oc.box(cx, cy + r, r, r * 0.22, 0, r * 0.2)
    slash = oc.box(cx, cy, r * 1.3, r * 0.22, -math.atan2(2 * r, 2 * r * 0.9), r * 0.2)
    return np.minimum(np.minimum(top, bottom), slash), a


def sleep(i, n):
    img = oc.blank()
    for j in range(3):
        u = ((i / n) + j / 3.0) % 1.0  # each « z » rises and fades in turn
        r = 2.6 + 3.4 * u
        cx, cy = -10 + 22 * u + 3 * math.sin(u * 6.28), 18 - 38 * u
        a = min(1.0, u * 5.0) * (1.0 - u) ** 0.6
        d, _ = zed(cx, cy, r, a)
        oc.over(img, (20, 24, 60), oc.edge(d - 1.3) * a * 0.85)
        oc.over(img, (190, 225, 255), oc.edge(d) * a)
    return img


def note(img, cx, cy, s, a):
    head = np.hypot((oc.X - cx) / 1.25, oc.Y - cy) - 3.0 * s
    stem = oc.box(cx + 3.2 * s, cy - 6.5 * s, 0.75 * s, 6.5 * s)
    flag = oc.box(cx + 5.6 * s, cy - 11.5 * s, 2.6 * s, 1.1 * s, 0.5, 0.8)
    d = np.minimum(np.minimum(head, stem), flag)
    oc.over(img, (16, 30, 54), oc.edge(d - 1.2) * a * 0.9)
    oc.over(img, (57, 240, 216), oc.edge(d) * a)


def call(i, n):
    img = oc.blank()
    t = (i + 0.5) / n
    ang = np.arctan2(oc.Y, oc.X)
    for j in range(3):  # rings of sound, one behind the other, open toward the right and the left
        u = t * 1.25 - j * 0.2
        if u <= 0 or u >= 1:
            continue
        r = 6 + 18 * u  # (with its glow: inside the cell)
        side = np.clip(1.25 - np.abs(np.sin(ang)) * 1.9, 0, 1)
        a = (1 - u) ** 0.8
        oc.add(img, (57, 240, 216), oc.edge(oc.ring(0, 0, r, 3.4), 2.0) * side * a * 0.45)
        oc.over(img, (214, 250, 246), oc.edge(oc.ring(0, 0, r, 1.5)) * side * a)
    rise = 6 * t  # (the notes stay inside the cell)
    fade = min(1.0, t * 4) * (1 - t) ** 0.5
    note(img, -13, -6 - rise, 1.0, fade)
    note(img, 9, -11 - rise * 0.8, 0.85, fade * 0.9)
    return img


def arrive(i, n):
    img = oc.blank()
    t = (i + 0.5) / n
    oc.add(img, (255, 244, 200), oc.glow(0, 0, 24) * 0.7 * (1 - t) ** 2)
    r = 6 + 20 * t ** 0.7
    oc.add(img, (120, 240, 255), oc.edge(oc.ring(0, 0, r, 4.0), 2.2) * (1 - t) * 0.6)
    oc.over(img, (235, 255, 255), oc.edge(oc.ring(0, 0, r, 1.6)) * (1 - t) ** 0.7)
    for j in range(6):
        a = j * math.pi / 3 + 0.4 + t * 1.2
        d = 8 + 19 * t
        s = 4.6 * (1 - t) + 0.6
        oc.over(img, (255, 236, 150), oc.edge(oc.star(math.cos(a) * d, math.sin(a) * d, s, 4, 0.3, a)) * (1 - t) ** 0.5)
    return img


def collar(i, n):
    img = oc.blank()
    t = (i + 0.5) / n
    a = min(1.0, t * 5) * min(1.0, (1 - t) * 3.5)
    squash = 0.34 + 0.1 * math.sin(t * math.pi)  # the collar seen from a little above, settling
    band = np.abs(np.hypot(oc.X, (oc.Y - 2) / squash) - 17) - 2.6
    back = np.where(oc.Y < 2, band, 99.0)
    front = np.where(oc.Y >= 2, band, 99.0)
    oc.add(img, (255, 159, 208), oc.glow(0, 2, 26) * 0.35 * a)
    oc.over(img, (120, 50, 96), oc.edge(back - 1.0) * a * 0.9)
    oc.over(img, (200, 110, 165), oc.edge(back) * a)
    oc.over(img, (60, 20, 50), oc.edge(front - 1.2) * a)
    oc.over(img, (255, 159, 208), oc.edge(front) * a)
    oc.over(img, (255, 214, 236), oc.edge(np.where(oc.Y >= 2, np.abs(np.hypot(oc.X, (oc.Y - 3) / squash) - 17) - 0.8, 99.0)) * a * 0.8)
    # Its medal, in front, and the light that crosses it.
    my = 2 + 17 * squash + 4.5
    oc.over(img, (110, 70, 20), oc.edge(oc.disc(0, my, 5.6)) * a)
    oc.over(img, (242, 195, 107), oc.edge(oc.disc(0, my, 4.4)) * a)
    oc.over(img, (255, 240, 190), oc.edge(oc.disc(-1.2, my - 1.3, 1.5)) * a)
    flash = max(0.0, 1 - abs(t - 0.45) * 5)
    if flash > 0:
        oc.add(img, (255, 255, 255), oc.edge(oc.star(0, my, 6 + 9 * flash, 4, 0.16, math.pi / 4)) * flash)
    for j in range(5):  # sparks leaving the band
        ang = j * 2 * math.pi / 5 + t * 2
        d = 19 + 8 * t
        oc.over(img, (255, 236, 200), oc.edge(oc.star(math.cos(ang) * d, 2 + math.sin(ang) * d * squash * 1.6, 2.6 * (1 - t) + 0.4, 4, 0.3, ang)) * a)
    return img


def worn(i, n):
    """The band seen from the front (the body it goes round is 40 px wide, its centre 6 px above the frame's) and the
    medal under it; a glint crosses the medal once a loop."""
    img = oc.blank()
    t = i / n
    band = np.abs(np.hypot(oc.X, (oc.Y + 9) / 0.42) - 19.5) - 2.3
    band = np.where(oc.Y > -9, band, 99.0)  # its front half only: the rest is behind the body
    oc.over(img, (60, 20, 50), oc.edge(band - 1.3))
    oc.over(img, (255, 159, 208), oc.edge(band))
    oc.over(img, (255, 220, 238), oc.edge(np.where(oc.Y > -9, np.abs(np.hypot(oc.X, (oc.Y + 10) / 0.42) - 19.5) - 0.7, 99.0)) * 0.8)
    sway = math.sin(t * 2 * math.pi) * 1.2
    my = 3.6
    oc.over(img, (110, 70, 20), oc.edge(oc.disc(sway, my, 5.2)))
    oc.over(img, (242, 195, 107), oc.edge(oc.disc(sway, my, 4.0)))
    oc.over(img, (255, 240, 190), oc.edge(oc.disc(sway - 1.1, my - 1.2, 1.4)))
    glint = max(0.0, 1 - abs(t - 0.5) * 6)
    if glint > 0:
        oc.add(img, (255, 255, 255), oc.edge(oc.star(sway, my, 4 + 6 * glint, 4, 0.18, math.pi / 4)) * glint)
    return img


# « + » and the digits 1 to 9 on a 3 × 5 grid.
GLYPHS = {
    "+": ["...", ".#.", "###", ".#.", "..."],
    "1": [".#.", "##.", ".#.", ".#.", "###"],
    "2": ["###", "..#", "###", "#..", "###"],
    "3": ["###", "..#", "###", "..#", "###"],
    "4": ["#.#", "#.#", "###", "..#", "..#"],
    "5": ["###", "#..", "###", "..#", "###"],
    "6": ["###", "#..", "###", "#.#", "###"],
    "7": ["###", "..#", ".#.", ".#.", ".#."],
    "8": ["###", "#.#", "###", "#.#", "###"],
    "9": ["###", "#.#", "###", "..#", "###"],
}


def more(i, n):
    """« +N » (N = i + 1; the tenth frame empty) on a round dark plate."""
    img = oc.blank()
    if i >= 9:
        return img
    oc.over(img, (10, 14, 30), oc.edge(oc.disc(0, 0, 26)) * 0.92)
    oc.over(img, (57, 240, 216), oc.edge(oc.ring(0, 0, 25, 1.6)) * 0.9)
    cell = 6.0
    for k, ch in enumerate("+" + str(i + 1)):
        ox = -cell * 3.5 + k * cell * 4
        for row, line in enumerate(GLYPHS[ch]):
            for col, c in enumerate(line):
                if c == "#":
                    oc.over(img, (226, 236, 245), oc.edge(oc.box(ox + (col + 0.5) * cell, (row - 2) * cell, cell * 0.56, cell * 0.56)))  # (a little over its cell: no seam)
    return img


ROWS = [
    ("sleep", sleep, 10, 6.0, True),
    ("call", call, 8, 14.0, False),
    ("arrive", arrive, 8, 16.0, False),
    ("collar", collar, 10, 10.0, False),
    ("worn", worn, 10, 5.0, True),
    ("more", more, 10, 10.0, False),
]


def options():
    ap = argparse.ArgumentParser(description="The sheet of the niche, the whistle and the collar (L'Outremonde, étape 5).")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes (same tree as assets/)")
    ap.add_argument("--check", action="store_true", help="compare with the files, write nothing")
    a = ap.parse_args()
    assets = os.path.join(ROOT, "assets")
    if a.check and a.out:
        sys.exit("--check reads assets/: no --out, no --scale with it")
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out and (os.path.realpath(a.out) + os.sep).startswith(os.path.realpath(assets) + os.sep):
        sys.exit("--out must not be under assets/: no xK image in the repository")
    return a


def main():
    a = options()
    oc.setup(a.scale)
    side = F * a.scale
    sheet = Image.new("RGBA", (COLS * side, len(ROWS) * side), (0, 0, 0, 0))
    clips = {}
    for row, (name, paint, count, fps, loop) in enumerate(ROWS):
        for i in range(count):
            sheet.paste(oc.finish(paint(i, count)), (i * side, row * side))
        clips[name] = {"row": row, "count": count, "fps": fps, "loop": loop}
    anim = {"texture": "sprites/companions/outremonde_niche.png", "frameWidth": F, "frameHeight": F, "pivot": [F // 2, F // 2]}
    text = "{\n" + "".join('  "%s": %s,\n' % (k, json.dumps(v)) for k, v in anim.items()) + '  "clips": {\n'
    text += ",\n".join('    "%s": %s' % (k, json.dumps(v)) for k, v in clips.items()) + "\n  }\n}\n"
    png = os.path.join(a.out or os.path.join(ROOT, "assets"), "sprites", "companions", "outremonde_niche.png")
    path = os.path.join(ROOT, "assets", "animations", "outremonde_niche.json")
    if a.check:
        try:
            with Image.open(png) as was:
                same = was.size == sheet.size and was.convert("RGBA").tobytes() == sheet.tobytes()
            with open(path, encoding="utf-8") as f:
                same = same and f.read() == text
        except OSError:
            same = False
        print("  sprites/companions/outremonde_niche.png: %s" % ("up to date" if same else "DIFFERS from its generator"))
        sys.exit(0 if same else 1)
    os.makedirs(os.path.dirname(png), exist_ok=True)
    sheet.save(png, optimize=True)
    if a.scale == 1:  # the xK sheets are read with the x1 frames
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print(png, sheet.size, "-", len(clips), "clips")


if __name__ == "__main__":
    main()
