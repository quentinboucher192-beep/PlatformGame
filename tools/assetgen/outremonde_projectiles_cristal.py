#!/usr/bin/env python3
"""Outremonde, les Cavernes de cristal: the shot of its guardian, a sheet of its own beside those of the other regions (never
touched). Same format as outremonde_projectiles_nuages.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second, drawn
travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_cristal.py. Nothing
touches the border.

  eclat_prisme  a shard of quartz, a long diamond pointing forward, one white edge on top; it turns on its long axis (its lit facet
                passes from the top to the bottom) and leaves a short glint behind. Thrown by Le Prisme (Éclats de facette, Pluie
                d'éclats) and by the Clignotin's blink.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_cristal.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_cristal.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_cristal.png, 4 times finer (or 2)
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
from om_kit_cristal import Pm, Tm, Toile, dessine  # noqa: E402  (adds the colours of the caves to the kit)

NAME = "outremonde_projectiles_cristal"
MID = (8.5, 8.5)                    # the middle of the 16x16 frame, between pixels 8 and 9... of a pixel grid counted from its corners


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def eclat_prisme():
    """A diamond 11 pixels long and 5 tall, its point to the right; the lit facet goes from the top half to the bottom half and back,
    the white edge with it; a glint of 2 pixels trails behind."""
    frames = []
    for i in range(4):
        lit_top = i in (0, 1)
        thin = i in (1, 3)
        up, dn = ((4, 8), (8, 7 if thin else 6), (13, 8)), ((4, 8), (8, 9 if thin else 10), (13, 8))
        marks = [Pm("#2a8aa6", list(up) + [dn[1]], "éclat"),
                 Pm("#9ef0f6" if lit_top else "#4fc8d8", list(up), "éclat : haut"),
                 Pm("#4fc8d8" if lit_top else "#9ef0f6", list(dn), "éclat : bas"),
                 Tm(1, "#e6fcff", [(5, 7 if lit_top else 9), (10, 7 if lit_top else 9)], "éclat : fil"),
                 Tm(1, "#7ff8ff", [(2, 8), (2, 8)], "lueur")]
        frames.append(frame(marks))
    return frames


CLIPS = [("eclat_prisme", eclat_prisme)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "cristal"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of les Cavernes de cristal.")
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
