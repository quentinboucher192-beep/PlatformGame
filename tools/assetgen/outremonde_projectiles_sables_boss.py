#!/usr/bin/env python3
"""Outremonde, les Sables creux (1er janvier): the shots of its nine new bosses, a sheet of their own beside those of the other
regions (never touched). Same format as outremonde_projectiles_nuages_boss.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a
second, drawn travelling right (the game turns them along their flight), drawn with the marks of characters/om_kit_sables.py
(flat colours, one outer outline). Nothing touches the border.

  boule_ocre       a pellet of banded ochre sandstone, turning                          (Le Bousier d'ocre)
  eclat_verre      a splinter of molten glass, its hot core glowing orange               (La Scolopendre de verre)
  plume_os         a dry feather with a shaft of bone, quivering                         (Le Charognard des dunes)
  venin            a drop of green venom, its tail behind it                             (Le Céraste)
  tourbillon       a small knot of whirling sand                                         (La Trombe, Le Charognard)
  dard_ambre       an amber sting, a dark point and a glint running along it             (Le Scorpion d'ambre)
  etincelle_verre  a spark of fulgurite: a cyan zigzag with a white heart, flickering    (La Fulgurine)

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_sables_boss.py [--assets DIR]
                              DIR/sprites/projectiles/outremonde_projectiles_sables_boss.png and its JSON (without --assets: assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_sables_boss.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import math
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS, H, W  # noqa: E402  (it adds characters/ to the path)
import outremonde_common as om  # noqa: E402
from outremonde_common import Canvas, np  # noqa: E402
from om_kit_sables import Em, Pm, Px, Tm, Toile, dessine, finish, move, turn  # noqa: E402

NAME = "outremonde_projectiles_sables_boss"
C = (8, 8)


def frame(marks, moves=()):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves)
    return finish(cv)


def boule_ocre():
    """A round pellet of ochre sandstone (10 px), two dark beds across it that turn a quarter of a turn each frame."""
    out = []
    for i in range(4):
        beds = [Tm(1, "#8a4a28", [(4, 7), (8, 6), (12, 7)], "strate"), Tm(1, "#a34a0e", [(4, 10), (8, 10), (12, 11)], "strate")]
        ball = [Em("#c9783c", 3, 3, 12, 12, "boule"), Em("#d98f4c", 4, 4, 10, 9, "boule : reflet"), Em("#eaa85e", 5, 5, 7, 6, "lumière")]
        out.append(frame(ball + beds, moves=[("strate", turn(C, 22 * i))]))
    return out


def eclat_verre():
    """A long splinter of glass pointing right, its hot orange core; the glint at its point flickers."""
    out = []
    for i in range(4):
        s = [Pm("#3fa596", [(2, 8), (7, 6), (13, 8), (7, 10)], "éclat"), Pm("#7fcdb9", [(4, 8), (8, 7), (13, 8), (8, 9)], "éclat : clair"),
             Tm(1, "#ffb347" if i % 2 == 0 else "#ff8a3a", [(5, 8), (10, 8)], "braise"),
             Px("#d6fffa" if i % 2 == 0 else "#7fcdb9", (12, 8), "pointe")]
        out.append(frame(s))
    return out


def plume_os():
    """A dry feather flying point first: a shaft of bone, brown vanes that quiver a pixel."""
    out = []
    for i in range(4):
        w = (0, 1, 0, -1)[i]
        f = [Pm("#b3543a", [(2, 5 + w), (5, 6), (9, 6), (12, 8), (9, 10), (5, 10), (2, 11 - w)], "plume"),
             Pm("#d98062", [(3, 7 + w), (8, 7), (11, 8), (8, 9), (3, 9 - w)], "plume : clair"),
             Tm(1, "#f3e7da", [(2, 8), (12, 8)], "tige"), Px("#d3c2c0", (13, 8), "pointe")]
        out.append(frame(f))
    return out


def venin():
    """A drop of green venom heading right: its round head, its tail behind, a little wobble."""
    out = []
    for i in range(4):
        w = (0, 1, 0, -1)[i]
        d = [Pm("#4fa82a", [(2, 8), (8, 5 + w), (8, 11 - w)], "traîne"), Em("#9cff5a", 7, 5, 12, 10, "goutte"),
             Em("#e8ffd0", 9, 6, 10, 7, "goutte : reflet")]
        out.append(frame(d))
    return out


def tourbillon():
    """A knot of whirling sand: two arcs of sand round a darker eye, turning, a few grains flung off."""
    out = []
    for i in range(4):
        a = math.radians(90 * i)
        arcs = [Em("#8a4a28", 4, 4, 11, 11, "oeil"), Tm(2, "#d98f4c", [(3, 8), (4, 4), (8, 3)], "bras"), Tm(2, "#eaa85e", [(13, 8), (12, 12), (8, 13)], "bras"),
                Em("#c9783c", 6, 6, 9, 9, "coeur")]
        gx, gy = round(8 + 6 * math.cos(a + 0.6)), round(8 + 6 * math.sin(a + 0.6))
        out.append(frame(arcs + [Px("#eaa85e", (gx, gy), "grain")], moves=[("bras", turn(C, 90 * i))]))
    return out


def dard_ambre():
    """An amber sting pointing right: a fat base, a dark curved point; a glint slides along it."""
    out = []
    for i in range(4):
        s = [Pm("#e08a1e", [(2, 7), (5, 5), (9, 6), (13, 8), (9, 10), (5, 11), (2, 9)], "dard"), Pm("#f7b548", [(3, 7), (5, 6), (9, 7), (11, 8), (9, 9), (5, 9), (3, 8)], "dard : clair"),
             Tm(1, "#5a2208", [(11, 8), (13, 8)], "pointe"), Px("#fff0c0", (3 + 2 * i, 7), "lueur")]
        out.append(frame(s))
    return out


def etincelle_verre():
    """A short zigzag of cyan lightning pointing right, its white heart; it flickers (bright, dim) and its kinks shift."""
    out = []
    for i in range(4):
        k = (0, 1, 0, -1)[i]
        bolt = [Tm(2, "#0a9c96", [(3, 8), (6, 5 + k), (9, 10 - k), (13, 7)], "éclair"),
                Tm(1, "#08f0e2" if i % 2 == 0 else "#0a9c96", [(4, 8), (6, 6 + k), (9, 9 - k), (12, 7)], "éclair : coeur"),
                Px("#ffffff", (12, 7), "pointe")]
        out.append(frame(bolt))
    return out


CLIPS = [("boule_ocre", boule_ocre), ("eclat_verre", eclat_verre), ("plume_os", plume_os), ("venin", venin),
         ("tourbillon", tourbillon), ("dard_ambre", dard_ambre), ("etincelle_verre", etincelle_verre)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "sables"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the new bosses of the Sables creux.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/projectiles/%s.png" % NAME)
    ap.add_argument("--assets", help="write the x1 sheet and JSON under this folder instead of assets/")
    ap.add_argument("--contact", help="also a contact sheet, FILE.png")
    a = ap.parse_args()
    repo_assets = om.sheet_mod.ASSETS
    if (a.scale != 1) != bool(a.out):
        om.fail("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out and os.path.abspath(a.out).startswith(repo_assets):
        om.fail("--out must not be under assets/: no xK image in the repository")
    import glob
    for path in glob.glob(os.path.join(repo_assets, "animations", "*projectiles*.json")):  # the game looks there too
        if os.path.basename(path) == NAME + ".json":
            continue
        with open(path, encoding="utf-8") as f:
            twice = set(json.load(f)["clips"]) & {n for n, _ in CLIPS}
        if twice:
            om.fail("already in %s, which would hide them: %s" % (os.path.basename(path), ", ".join(sorted(twice))))
    sh = sheet()
    img = sh.image()
    assert np.array_equal(img, sheet().image()), "not deterministic"
    if a.scale == 1:
        om.sheet_mod.ASSETS = os.path.abspath(a.assets) if a.assets else repo_assets
        sh.save("animations/%s.json" % NAME)
    else:
        Canvas.SCALE, Canvas.SS, om.Sheet.SCALE = a.scale, 2, a.scale
        fine = sheet()
        img = fine.image()
        for (name, fa, _), (_, fb, _) in zip(sh.rows, fine.rows):
            for i, (x, y) in enumerate(zip(fa, fb)):
                if om._likeness(x, y, a.scale) < om.LIKENESS:
                    print("WARNING %s frame %d: %d %% in common with the x1" % (name, i, 100 * om._likeness(x, y, a.scale)))
        path = os.path.join(a.out, sh.texture)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        om.Image.fromarray(img).save(path, optimize=True)
    if a.contact:
        om.contact(img, sh, (0, 0, W, H), a.scale, a.contact)


if __name__ == "__main__":
    main()
