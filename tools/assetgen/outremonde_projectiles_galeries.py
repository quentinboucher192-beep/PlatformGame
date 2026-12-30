#!/usr/bin/env python3
"""Outremonde, les Galeries de poussière: the shots of its creatures and of its guardian, a sheet of its own beside those of the other
regions (never touched). Same format as outremonde_projectiles_nuages.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second,
drawn travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_galeries.py.
Nothing touches the border.

  flocon   a lump of dust, three puffs of grey-beige round a paler core, two motes trailing; it tumbles (the Poudrille's kin: the
           Stridule's ring, the Cocondre's spit, the Tisseur's rain and its last weft).
  fil      a knot of silk with a short strand behind it, white of old linen; it wobbles (the Fileuse's and the Tisseur's cage).
  ecaille  a moth scale, a fawn leaf of powder with a pale edge; it spins a quarter turn each frame (the Phalénuit's crown).
  lueur    a grain of cold light, lavender round a white core, a ring that breathes (the Leurrette's shot).

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_galeries.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_galeries.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_galeries.png, 4 times finer (or 2)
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
from om_kit_galeries import Em, Pm, Tm, Toile, dessine, move, scale, turn  # noqa: E402  (adds the Galeries' colours to the kit)

NAME = "outremonde_projectiles_galeries"
MID = (8.5, 8.5)


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def flocon():
    """A lump of dust 7 pixels wide that tumbles, two motes behind it."""
    lump = [Em("#9c8c78", 6, 6, 10, 10, "boule"), Em("#9c8c78", 8, 5, 11, 9, "boule"), Em("#7a6c5c", 6, 8, 9, 11, "boule"),
            Em("#c4b49a", 7, 6, 9, 8, "boule : clair"), Em("#e6dccb", 8, 6, 8, 6, "boule : clair")]
    motes = [Em("#c4b49a", 3, 7, 4, 7, "trace"), Em("#9c8c78", 2, 10, 3, 10, "trace")]
    return [frame(lump + motes, moves=[(("boule",), turn(MID, 90 * i))]) for i in range(4)]


def fil():
    """A knot of silk and its strand, wobbling up and down by a pixel."""
    out = []
    for i in range(4):
        dy = (0, -1, 0, 1)[i]
        marks = [Tm(1, "#b8b0a4", [(3, 8 - dy), (6, 8)], "brin"), Em("#ddd6ca", 6, 6, 11, 10, "noeud"),
                 Tm(1, "#f6f2ea", [(7, 7), (10, 9)], "noeud : fil"), Tm(1, "#b8b0a4", [(7, 9), (9, 7)], "noeud : fil")]
        out.append(frame(marks, moves=[(("noeud",), move(0, dy * 0.5))]))
    return out


def ecaille():
    """A moth scale, a small leaf of powder, turning a quarter turn each frame."""
    leaf = [Pm("#b08e6e", [(4, 8), (7, 5), (11, 6), (12, 8), (11, 10), (7, 11)], "écaille"),
            Tm(1, "#d8c0a0", [(5, 8), (11, 8)], "écaille : nervure")]
    return [frame(leaf, moves=[(("écaille",), turn(MID, 90 * i))]) for i in range(4)]


def lueur():
    """A grain of cold light whose ring breathes."""
    out = []
    for i in range(4):
        k = (0, 1, 1, 0)[i]
        marks = [Em("#8e96d8", 5 - k, 5 - k, 11 + k, 11 + k, "halo"), Em("#c8d0ff", 6, 6, 10, 10, "grain"), Em("#eef0ff", 7, 7, 9, 9, "grain : coeur")]
        out.append(frame(marks))
    return out


CLIPS = [("flocon", flocon), ("fil", fil), ("ecaille", ecaille), ("lueur", lueur)]

def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "galeries"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of les Galeries de poussière.")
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
