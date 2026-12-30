#!/usr/bin/env python3
"""Outremonde, la Mer de nuages (2.240): the shots of its three bosses, a sheet of their own beside those of the other regions
(never touched). Same format as outremonde_projectiles_racines_roles.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a
second, drawn travelling right (the game turns them along their flight), drawn with the marks of characters/om_kit_nuages.py
(flat colours, one outer outline). Nothing touches the border.

  fil_noir         a stretch of the Fileciel's black line, upright (its sweep stacks them over its lane: one line across the
                   room), a glint running down it                                                          (Le Fileciel)
  etincelle_orage  a spark of the storm: a yellow zigzag with a white heart, flickering                     (L'Éclairaie)
  goutte_brume     a drop of pale mist, its tail behind it, wobbling                                       (La Mère-Brume)
  bulle_brume      a slow bubble of mist (12 px), its light going round it: one blow bursts it             (La Mère-Brume, Brumeline)

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_nuages_boss.py [--assets DIR]
                              DIR/sprites/projectiles/outremonde_projectiles_nuages_boss.png and its JSON (without --assets: assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_nuages_boss.png, 4 times finer (or 2)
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
from om_kit_nuages import Em, Pm, Px, Tm, Toile, dessine, move, turn  # noqa: E402

NAME = "outremonde_projectiles_nuages_boss"


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def fil_noir():
    """An upright stretch of black line from top to bottom (rows 2..13), a glint sliding down it."""
    out = []
    for i in range(4):
        line = [Tm(2, "#232846", [(7, 3), (8, 7), (7, 12)], "fil"), Tm(1, "#5c6898", [(8, 4), (8, 11)], "fil : reflet")]
        y = 4 + 2 * i
        out.append(frame(line + [Px("#c6cfe8", (8, y), "lueur"), Px("#f4f2ff", (8, min(11, y + 1)), "lueur")]))
    return out


def etincelle_orage():
    """A short zigzag of lightning pointing right, its white heart; it flickers (bright, dim) and its kinks shift."""
    out = []
    for i in range(4):
        k = (0, 1, 0, -1)[i]
        bolt = [Tm(2, "#f0b43c", [(3, 8), (6, 5 + k), (9, 10 - k), (13, 7)], "éclair"),
                Tm(1, "#ffe066" if i % 2 == 0 else "#f0b43c", [(4, 8), (6, 6 + k), (9, 9 - k), (12, 7)], "éclair : coeur"),
                Px("#fffbe0", (12, 7), "pointe")]
        out.append(frame(bolt))
    return out


def goutte_brume():
    """A drop of mist heading right: its round head, its tail behind, a little wobble."""
    out = []
    for i in range(4):
        w = (0, 1, 0, -1)[i]
        drop = [Pm("#b4b0ec", [(3, 8), (8, 5 + w), (8, 11 - w)], "traîne"), Em("#dcd8f8", 7, 5, 12, 10, "goutte"),
                Em("#f4f2ff", 9, 6, 11, 8, "goutte : reflet")]
        out.append(frame(drop))
    return out


def bulle_brume():
    """A bubble of mist, 12 px across: a pale ring, a fainter inside, a glint going round it a quarter each frame."""
    out = []
    for i in range(4):
        a = math.radians(-135 + 90 * i)
        gx, gy = round(8 + 3.6 * math.cos(a)), round(8 + 3.6 * math.sin(a))
        bub = [Em("#8a84d0", 2, 2, 13, 13, "bulle"), Em("#b4b0ec", 3, 3, 12, 12, "bulle"), Em("#dcd8f8", 5, 5, 10, 10, "bulle : dedans"),
               Em("#f4f2ff", gx - 1, gy - 1, gx, gy, "lueur")]
        out.append(frame(bub))
    return out


CLIPS = [("fil_noir", fil_noir), ("etincelle_orage", etincelle_orage), ("goutte_brume", goutte_brume), ("bulle_brume", bulle_brume)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "nuages"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the bosses of the Mer de nuages.")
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
