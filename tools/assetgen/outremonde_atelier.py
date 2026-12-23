"""The images of the workbench at work and of the greenhouse that grows (L'Outremonde, étape 4, docs/OUTREMONDE.md
« L'établi » and « La serre »), all drawn here, animated, deterministic (no randomness). A sheet of its own: the
furniture's sheet (tools/assetgen/outremonde_base.py) is not touched.

* assets/sprites/objects/outremonde_atelier.png + assets/animations/outremonde_atelier.json: one row a clip, 8 frames
  of 72 x 48 (the furniture's frame), each drawn from the lower left corner of its frame:
    etabli_travail              the workbench while it makes something: the hammer strikes, sparks fly
    serre_fond, serre_devant    the greenhouse in two layers — its glass and its bed of earth, then its frame — so
                                that the game draws between them what grows in it
    plante_1 .. plante_3        a life seed growing (a sprout, a stem, a bud), in the first of the three beds
    plante_mure                 … and ripe: its fruit glows, a vial waits
  The game draws a seed's plant 20 pixels further right a bed (game/outremonde/BaseMonde.cpp).

    python3 tools/assetgen/outremonde_atelier.py
        --scale 4 --out DIR   ONLY the sheet, 4 times finer (or 2), under DIR (same tree as assets/)
"""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import outremonde_objets as oo  # noqa: E402  (the sheets, the animation files)
import outremonde_base as ob    # noqa: E402  (the canvas, the workbench at rest, the colours)

FRAMES = oo.FRAMES
FW, FH = ob.FW, ob.FH
TAU = 2 * math.pi
BED = 20  # pixels between two beds of the greenhouse


def workbench_at_work(t):
    """The workbench of the furniture's sheet, with what its hammer strikes: sparks fly at each stroke, the top glows."""
    c = ob.workbench(t)
    full = ob.Toile(48, 34)                       # room above the top for the sparks
    full.im.alpha_composite(c.im, (0, (34 - 24) * ob.S))
    hit = ((t - 0.125) * 2.0) % 1.0               # two strokes a loop, when the hammer of that drawing is down
    full.shine(27.5, 19.0, 9.0, 4.5, ob.GOLD_L, 150 * (1.0 - hit))
    for k in range(7):                            # the sparks of a stroke: out and up, then they fall and fade
        a = -TAU / 4 + (k - 3) * 0.42
        sp = 5.5 + 2.6 * ((k * 5) % 3)
        x = 27.5 + math.cos(a) * sp * hit * 1.4
        y = 19.0 + math.sin(a) * sp * hit * 1.5 + 9.0 * hit * hit
        r = 0.95 * (1.0 - hit) + 0.25
        if y < 19.5:
            full.ell(x - r, y - r, x + r, y + r, ob.mix(ob.GOLD_L, (255, 143, 90), hit), a=int(255 * (1.0 - hit * 0.75)))
    return full


def greenhouse_back(t):
    c = ob.Toile(72, 48)
    glass = (216, 246, 255)
    c.rect(5, 19, 67, 45, glass, a=70)
    c.poly([(5, 19), (36, 4), (67, 19)], glass, a=70)
    c.rect(4, 42, 68, 48, ob.WOOD, r=1.0)         # the bed of earth
    c.rect(6, 40.5, 66, 43.5, (74, 54, 44), r=1.0)
    for px in (16, 36, 56):                       # three hollows, one a seed
        c.ell(px - 3.2, 40.2, px + 3.2, 42.4, (52, 36, 30))
    return c


def greenhouse_front(t):
    c = ob.Toile(72, 48)
    frame = (63, 167, 201)
    for x in (4, 24.5, 46, 66.5):                 # the posts
        c.rect(x, 19, x + 1.5, 42, frame)
    c.rect(4, 18.2, 68, 19.8, frame)
    c.rect(4, 30, 68, 31, frame, a=200)
    c.line([(4.5, 19), (36, 3.8), (67.5, 19)], frame, 1.6)
    c.line([(36, 4), (36, 19)], frame, 1.0)
    c.line([(20, 11.5), (20, 19)], frame, 0.8)
    c.line([(52, 11.5), (52, 19)], frame, 0.8)
    c.rim()
    c.glint((t * 1.6) % 1.6, 70)
    return c


def plant(t, g):
    """A life seed in the first bed, `g` 0..1 grown; 1: its fruit."""
    c = ob.Toile(72, 48)
    px = 16
    sway = math.sin(TAU * t) * (0.5 + 0.9 * g)
    hgt = 3.5 + 14.5 * g                          # (ripe, its fruit stays under the roof in each of the three beds)
    tipx = px + sway
    c.line([(px, 41), (px + sway * 0.3, 41 - hgt * 0.5), (tipx, 41 - hgt)], (61, 138, 74), 1.3)
    for k in range(int(1 + 3.2 * g)):
        ly = 41 - hgt * (0.3 + 0.2 * k)
        side = 1 if k % 2 else -1
        lx = px + sway * 0.4 * (0.3 + 0.2 * k)
        ln = 2.6 + 2.2 * g
        c.poly([(lx, ly), (lx + side * ln, ly - 2.2), (lx + side * ln * 0.5, ly + 1.2)], (142, 224, 122))
    if g >= 0.99:
        pul = 0.5 + 0.5 * math.sin(TAU * t)
        c.ell(tipx - 2.8, 41 - hgt - 3.6, tipx + 2.8, 41 - hgt + 2.0, ob.mix((255, 143, 163), (255, 220, 228), pul))
        c.rim()
        c.shine(tipx, 41 - hgt - 0.8, 6.0, 6.0, (255, 190, 205), 70 + 70 * pul)
    elif g >= 0.6:
        c.ell(tipx - 1.5, 41 - hgt - 1.8, tipx + 1.5, 41 - hgt + 1.0, (176, 232, 150))  # the bud
        c.rim()
    else:
        c.rim()
    return c


CLIPS = [
    ("etabli_travail", workbench_at_work),
    ("serre_fond", greenhouse_back), ("serre_devant", greenhouse_front),
    ("plante_1", lambda t: plant(t, 0.12)), ("plante_2", lambda t: plant(t, 0.45)), ("plante_3", lambda t: plant(t, 0.8)),
    ("plante_mure", lambda t: plant(t, 1.0)),
]


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the workbench at work, the greenhouse that grows.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/objects/outremonde_atelier.png")
    a = ap.parse_args()
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out:
        out = os.path.realpath(a.out)
        if (out + os.sep).startswith(os.path.realpath(oo.ASSETS) + os.sep):
            sys.exit("--out must not be under assets/: no xK image in the repository")
        oo.K, oo.ASSETS = a.scale, out
    rows = [[draw(f / FRAMES).frame() for f in range(FRAMES)] for _, draw in CLIPS]
    oo.save(oo.sheet(rows, FW, FH), "sprites", "objects", "outremonde_atelier.png")
    oo.save_anim("outremonde_atelier.json", "sprites/objects/outremonde_atelier.png", FW, FH, (0, 48),
                 [(name, r, FRAMES, 8, True) for r, (name, _) in enumerate(CLIPS)])


if __name__ == "__main__":
    main()
