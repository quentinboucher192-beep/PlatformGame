#!/usr/bin/env python3
"""Outremonde, les Racines suspendues (second wave « à rôle »): the three shots of the new species, a sheet of their own beside those
of the other regions (outremonde_projectiles.py, _conduits.py, _sables.py, _forge.py, _lacs.py: never touched). Same format: 16x16,
pivot [8, 8], 4-frame loops at 14 frames a second, drawn travelling right (the game turns them along their flight), one row per shot in
the order of the fiche (characters/atelier_outremonde/racines_roles/fiches/_projectiles.md), drawn with the marks of the kit
characters/om_kit_racines2.py (flat colours, one outer outline). Nothing touches the border: an empty pixel all round, the fiche's
drawings pulled in by one or two pixels where they reached it.

  drupe    a stone fruit lobbed high, its stalk and leaf going round it (top, right, bottom, left).    (Baliveau, L'Écorcé)
  volute   a slow open loop of pollen, a spiral of a turn and a quarter whose mouth turns a quarter each frame, a grain trailing.  (Volubile)
  ligule   a dart of a hawkweed petal, point forward, its back cut in three teeth; it twists (frames 1 and 3), shows its dark side (2).
                                                                                                           (L'Épervière, twice)

DORMANT: no sheet of it is in assets/ and no definition uses it until the integration after 2.200.0. Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_racines_roles.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_racines_roles.png and its JSON
                              (without --assets: into assets/, for the integration only)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_racines_roles.png, 4 times finer (or 2)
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
from om_kit_racines2 import Em, Pm, Px, Tm, Toile, dessine, move, scale, turn  # noqa: E402

NAME = "outremonde_projectiles_racines_roles"
MID = (8.5, 8.5)                    # the middle of the 16x16 frame, between pixels 8 and 9... of a pixel grid counted from its corners


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def drupe():
    """The fiche's fruit (E 4,4 12,12; 5,5 11,11; 6,6 9,9; its white point 7,7), its stalk and leaf pulled two pixels in."""
    body = [Em("#8a4a1c", 4, 4, 12, 12, "fruit"), Em("#e08a2c", 5, 5, 11, 11, "fruit"), Em("#ffc24a", 6, 6, 9, 9, "fruit"),
            Px("#fff2b0", (7, 7), "fruit")]
    stalk = [Tm(1, "#2f9a5c", [(8, 4), (8, 3)], "queue"), Pm("#6fd58a", [(9, 3), (11, 3), (10, 4)], "feuille")]
    return [frame(body + stalk, moves=[(("queue", "feuille"), turn((8, 8), 90 * i))]) for i in range(4)]


def volute():
    """An open ring: a spiral of a turn and a quarter (radius 5 down to 2) round the middle, its outer edge lighter, its end 2x2 pale;
    its mouth faces right, down, left, up; a pale grain trails behind, on the side away from the mouth."""
    c = (8.0, 8.0)
    n = 20
    spiral = [(c[0] + (5 - 3 * k / n) * math.cos(math.radians(20 + 450 * k / n)), c[1] + (5 - 3 * k / n) * math.sin(math.radians(20 + 450 * k / n)))
              for k in range(n + 1)]
    edge = [(c[0] + 5.2 * math.cos(math.radians(a)), c[1] + 5.2 * math.sin(math.radians(a))) for a in range(30, 200, 20)]
    end = spiral[-1]
    marks = [Tm(2, "#c2408c", spiral, "spirale"), Tm(1, "#ff7cc0", edge, "arête"),
             Em("#ffe0f2", round(end[0]) - 1, round(end[1]) - 1, round(end[0]), round(end[1]), "bout")]
    out = []
    for i in range(4):
        oy = (0, 1, 0, -1)[i]                         # the mouth's way up or down; the grain goes the other way, behind
        grain = Px("#ffe0f2", (2, 8 - 4 * oy), "grain")
        out.append(frame(marks + [grain], moves=[(("spirale", "arête", "bout"), turn(c, 90 * i))]))
    return out


def ligule():
    """The fiche's petal pulled into the frame (13 pixels long, from x 2 to x 13), its back in three teeth of 2 pixels."""
    marks = [Pm("#e08a2c", [(2, 6), (4, 6), (5, 5), (12, 6), (13, 8), (12, 10), (5, 11), (4, 10), (2, 10), (3, 9), (2, 8), (3, 7)], "pétale"),
             Pm("#ffc24a", [(4, 8), (6, 6), (11, 7), (12, 8), (6, 9)], "dessus"),
             Tm(1, "#fff2b0", [(6, 8), (11, 8)], "nervure")]
    twist = [("*", scale(MID, 1, 4 / 7))]
    return [frame(marks), frame(marks, moves=twist), frame(marks, cols={"dessus": "#8a4a1c"}), frame(marks, moves=twist)]


CLIPS = [("drupe", drupe), ("volute", volute), ("ligule", ligule)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "racines"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Racines suspendues, second wave.")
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
                  "outremonde_projectiles_forge", "outremonde_projectiles_lacs"):  # the game looks there first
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
