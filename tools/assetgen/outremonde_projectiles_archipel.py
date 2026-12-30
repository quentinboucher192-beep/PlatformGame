#!/usr/bin/env python3
"""Outremonde, l'Archipel des lunes (30 décembre): the shots of its creatures and of its guardian, a sheet of its own beside those of
the other regions (never touched). Same format as outremonde_projectiles_nuages.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames
a second, drawn travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_archipel.py.
Nothing touches the border.

  lunette   a little moon of regolith, a crater, a rim of light that turns round it: sown by La Lunule (it brakes, hangs in the
            void, then bursts), thrown by La Fileuse d'orbites (it bounces from rock to rock, it circles her)
  hamecon   a hook of comet gold with a spark at its eye, rocking: cast by L'Hameçonne, it follows Nova; a blow breaks it
  comete    a head of opal ice and a tail of gold that flickers: spat by Le Cométon, slow then faster, a trail of ice behind
  motte     a ball of moon dust with a fuse of gold that sparkles: lobbed by La Cratérelle, it settles and waits (a mine)

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_archipel.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_archipel.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_archipel.png, 4 times finer (or 2)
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
from om_kit_archipel import Em, Pm, Px, Tm, Toile, dessine, turn  # noqa: E402  (adds the Archipel colours to the kit)

NAME = "outremonde_projectiles_archipel"
MID = (8.5, 8.5)                    # the middle of the 16x16 frame, between pixels 8 and 9... of a pixel grid counted from its corners


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def lunette():
    """A moon 7 pixels across, a crater, and a rim of light that runs round it a quarter turn each frame."""
    moon = [Em("#958e7a", 5, 5, 11, 11, "lune : ombre"), Em("#ddd8c4", 5, 5, 10, 10, "lune"), Em("#958e7a", 8, 7, 9, 8, "lune : cratère")]
    rim = [Tm(1, "#f6f3e6", [(6, 5), (9, 5)], "reflet")]
    return [frame(moon + rim, moves=[(("reflet",), turn(MID, 90 * i))]) for i in range(4)]


def hamecon():
    """A hook of gold, its point back, a spark at its eye; it rocks."""
    hook = [Tm(1, "#f0a04a", [(11, 6), (11, 10), (9, 12), (6, 12), (5, 10)], "crochet"), Tm(1, "#ffd27a", [(11, 6), (11, 9)], "crochet : clair"),
            Px("#b8642a", (5, 9), "crochet : pointe"), Em("#fff4d6", 10, 4, 12, 6, "oeil")]
    return [frame(hook, moves=[(("crochet", "oeil"), turn(MID, d))]) for d in (-15, 0, 15, 0)]


def comete():
    """A head of ice in front, a tail of gold behind that flickers."""
    out = []
    for i in range(4):
        k = (0, 1, 0, -1)[i]
        tail = [Pm("#b8642a", [(9, 6), (2, 7 + k), (4, 8), (2, 10 - k), (9, 10)], "queue"),
                Pm("#ffd27a", [(9, 7), (4, 8), (9, 9)], "queue : vive")]
        head = [Em("#57aeb4", 8, 5, 13, 11, "tête : ombre"), Em("#b8eee6", 8, 5, 12, 10, "tête"), Px("#e4fbf6", (10, 6), "tête : reflet")]
        out.append(frame(tail + head))
    return out


def motte():
    """A ball of dust and its fuse of gold that sparkles."""
    out = []
    for i in range(4):
        ball = [Em("#6a6456", 4, 6, 11, 13, "motte : ombre"), Em("#bdb6a0", 4, 6, 10, 12, "motte"), Em("#958e7a", 6, 9, 7, 10, "motte : grain"),
                Tm(1, "#b8642a", [(8, 6), (10, 4)], "mèche")]
        spark = [Px("#fff4d6" if i % 2 == 0 else "#ffd27a", (11, 3), "étincelle")]
        if i % 2 == 0:
            spark.append(Px("#ffd27a", (12, 2), "étincelle"))
        out.append(frame(ball + spark))
    return out


CLIPS = [("lunette", lunette), ("hamecon", hamecon), ("comete", comete), ("motte", motte)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "archipel"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of l'Archipel des lunes.")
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
