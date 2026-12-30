#!/usr/bin/env python3
"""Outremonde, le Ciel des épaves: the shots of its creatures and of its guardian, a sheet of their own beside those of the other
regions (never touched). Same format as outremonde_projectiles_nuages.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second,
drawn travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_ciel.py. Nothing
touches the border.

  boulet       an iron cannonball with a glint, a thin trail of ghost-smoke behind (Le Canonnet, the broadsides of L'Amiral fantôme)
  tonnelet     a little keg of powder bound with iron, its fuse spitting (Le Poudrin: it lands and blows up, « fuse »)
  feu_follet   a small sea-green wisp, its flame flickering back (Le Lanterneau: it follows Nova slowly)
  rafale       a curl of wind, three strokes of mist that roll forward (La Voilure, the stern wind of L'Amiral fantôme)
  ancre        a little iron anchor turning over and over (L'Amiral fantôme: it bounces on the decks)
  mitraille    a cluster of three iron balls (L'Amiral fantôme's grapeshot)
  boulet_rame  two half-balls joined by a short chain, spinning (L'Amiral fantôme's chain shot, which weaves)

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_ciel.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_ciel.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_ciel.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS, H, W  # noqa: E402  (it adds characters/ to the path)
import outremonde_common as om  # noqa: E402
from outremonde_common import Canvas, np  # noqa: E402
from om_kit_ciel import Em, Pm, Tm, Toile, dessine, finish, turn  # noqa: E402  (adds the colours of the wrecks to the kit)

NAME = "outremonde_projectiles_ciel"
MID = (8.5, 8.5)


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def spin(marks, label, step=90):
    """Four frames of `marks`, the marks labelled `label` turned a quarter (or `step`) each frame round the middle."""
    return [frame(marks, moves=[((label,), turn(MID, step * i))]) for i in range(4)]


def boulet():
    smoke = ["#c4b49a", "#94846e"]
    out = []
    for i in range(4):
        trail = [Tm(1, "#9ff2e0", [(2, 8 + (i % 2)), (4, 8)], "fumée", bare=True), Em(smoke[i % 2], 4, 7, 5, 9, "fumée")]
        ball = [Em("#343a48", 6, 5, 11, 10, "boulet"), Em("#7e8898", 7, 6, 8, 7, "boulet : reflet")]
        out.append(frame(trail + ball))
    return out


def tonnelet():
    keg = [Em("#86694c", 5, 5, 11, 11, "tonnelet"), Tm(1, "#525a6a", [(7, 5), (7, 11)], "tonnelet : cercle"),
           Tm(1, "#525a6a", [(10, 5), (10, 11)], "tonnelet : cercle"), Tm(1, "#e8c060", [(8, 5), (8, 4)], "tonnelet : mèche")]
    out = []
    for i in range(4):
        spark = [Em("#fff0b8" if i % 2 == 0 else "#e8c060", 8, 3, 8, 3, "tonnelet : étincelle")]
        out.append(frame(keg + spark, moves=[(("tonnelet",), turn(MID, 90 * i))]))
    return out


def feu_follet():
    out = []
    for i in range(4):
        tail = [Pm("#2a8a88", [(9, 6), (3 - (i % 2), 8), (9, 11)], "queue"), Pm("#5ff0d8", [(9, 7), (5 - (i % 2), 8 + (i // 2) % 2), (9, 10)], "queue : clair")]
        core = [Em("#5ff0d8", 8, 5, 13, 11, "flamme"), Em("#e4fff8", 9, 6, 11, 9, "flamme : coeur")]
        out.append(frame(tail + core))
    return out


def rafale():
    out = []
    for i in range(4):
        k = i % 2
        strokes = [Tm(1, "#fbf6ea", [(3 + k, 5), (9 + k, 5), (12, 7)], "vent", bare=True), Tm(1, "#e8dcc4", [(2 + k, 8), (11 + k, 8)], "vent", bare=True),
                   Tm(1, "#fbf6ea", [(3 + k, 11), (9 + k, 11), (12, 9)], "vent", bare=True)]
        out.append(frame(strokes))
    return out


def ancre():
    marks = [Tm(1, "#525a6a", [(8, 5), (8, 11)], "ancre"), Tm(1, "#86694c", [(6, 6), (11, 6)], "ancre : jas"),
             Pm("#7e8898", [(5, 9), (6, 11), (8, 12), (10, 11), (12, 9), (10, 10), (8, 10), (6, 10)], "ancre : bras"),
             Em("#7e8898", 7, 3, 9, 4, "ancre : anneau")]
    return spin(marks, "ancre")


def mitraille():
    marks = [Em("#343a48", 4, 4, 8, 8, "balle"), Em("#343a48", 8, 7, 12, 11, "balle"), Em("#525a6a", 4, 9, 7, 12, "balle"),
             Em("#7e8898", 5, 5, 5, 5, "balle : reflet"), Em("#7e8898", 9, 8, 9, 8, "balle : reflet")]
    return spin(marks, "balle")


def boulet_rame():
    marks = [Tm(1, "#7e8898", [(6, 8), (11, 8)], "rame : chaîne"),
             Pm("#343a48", [(4, 6), (6, 6), (6, 11), (4, 11), (3, 8)], "rame : boulet"),
             Pm("#343a48", [(11, 6), (13, 8), (11, 11), (10, 11), (10, 6)], "rame : boulet")]
    return spin(marks, "rame", step=45)


CLIPS = [("boulet", boulet), ("tonnelet", tonnelet), ("feu_follet", feu_follet), ("rafale", rafale), ("ancre", ancre),
         ("mitraille", mitraille), ("boulet_rame", boulet_rame)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "ciel"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of le Ciel des épaves.")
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
    for path in sorted(os.listdir(os.path.join(repo_assets, "animations"))):  # the game looks in the others first
        if "projectiles" not in path or path == NAME + ".json" or not path.endswith(".json"):
            continue
        with open(os.path.join(repo_assets, "animations", path), encoding="utf-8") as f:
            twice = set(json.load(f).get("clips", {})) & {n for n, _ in CLIPS}
        if twice:
            om.fail("already in %s, which would hide them: %s" % (path, ", ".join(sorted(twice))))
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
