#!/usr/bin/env python3
"""Outremonde, les Jardins à l'envers: the shots of its creatures and of its guardian, a sheet of its own beside those of the other
regions (never touched). Same format as outremonde_projectiles_racines_roles.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second, drawn
travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_jardins.py. Nothing
touches the border.

  goutte_montante  a drop of dew that falls upward: drawn travelling right, its round end forward, a pale highlight, a short
                   streak behind; it wobbles. La Bruinelle and Le Jardinier renversé (shots with a negative gravity).
  petale           a sharp rose petal spinning on itself, a white edge. The blade of La Fauchette, the crown of the Jardinier.
  graine_lourde    a heavy seed of soil with a green sprout that grows frame after frame (it takes root: an enemy shot
                   « mine »). La Pendeloque and the Jardinier.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_jardins.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_jardins.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_jardins.png, 4 times finer (or 2)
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
from outremonde_common import Canvas, finish, np  # noqa: E402
from om_kit_jardins import Em, Pm, Tm, Toile, dessine, move, scale, turn  # noqa: E402  (adds the Jardins colours to the kit)

NAME = "outremonde_projectiles_jardins"
MID = (8.5, 8.5)                    # the middle of the 16x16 frame, between pixels 8 and 9... of a pixel grid counted from its corners


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def goutte_montante():
    """A drop 6 pixels long, its round head forward (right), a point behind, a highlight; it stretches and wobbles."""
    drop = [Pm("#5cc0e0", [(4, 8), (8, 6), (11, 7), (12, 8), (11, 10), (8, 11)], "goutte"),
            Pm("#9ff0ff", [(6, 8), (9, 7), (11, 8), (9, 10)], "goutte : clair"),
            Em("#e8fdff", 9, 7, 10, 7, "goutte : reflet"),
            Tm(1, "#9ff0ff", [(2, 8), (3, 8)], "traînée")]
    return [frame(drop, moves=[(("goutte",), scale(MID, s, 2.0 - s))]) for s in (1.0, 1.08, 1.0, 0.92)]


def petale():
    """A pointed petal 9 pixels long, rose with a white edge, turning a quarter each frame."""
    leaf = [Pm("#d8608e", [(4, 8), (8, 5), (13, 8), (8, 11)], "pétale"),
            Pm("#ff9cc4", [(6, 8), (8, 6), (11, 8), (8, 10)], "pétale : clair"),
            Tm(1, "#ffe4ee", [(5, 7), (8, 5)], "pétale : fil")]
    return [frame(leaf, moves=[(("pétale",), turn(MID, 45 * i))]) for i in range(4)]


def graine_lourde():
    """A round seed of soil, a ring of darker soil; its green sprout comes out and grows, frame after frame."""
    seed = [Em("#6c4c3c", 5, 7, 11, 13, "graine"), Em("#9a7458", 6, 8, 9, 11, "graine : clair")]
    out = []
    for k in (0, 1, 2, 2):
        sprout = [Tm(1, "#5aa886", [(8, 7), (8, 5 - k)], "pousse")] + ([Pm("#9fe0b8", [(8, 5 - k), (11, 4 - k), (10, 6 - k)], "pousse : feuille")] if k else [])
        out.append(frame(seed + sprout))
    return out


CLIPS = [("goutte_montante", goutte_montante), ("petale", petale), ("graine_lourde", graine_lourde)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "jardins"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of les Jardins à l'envers.")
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
    for other in ("projectiles", "outremonde_projectiles", "outremonde_projectiles_conduits", "outremonde_projectiles_sables",
                  "outremonde_projectiles_forge", "outremonde_projectiles_lacs", "outremonde_projectiles_racines_roles",
                  "outremonde_projectiles_nuages", "outremonde_projectiles_berger"):  # the game looks there first
        path = os.path.join(repo_assets, "animations", other + ".json")
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                twice = set(json.load(f)["clips"]) & {n for n, _ in CLIPS}
            if twice:
                om.fail("already in %s, which would hide them: %s" % (other, ", ".join(sorted(twice))))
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
