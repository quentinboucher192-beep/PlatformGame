#!/usr/bin/env python3
"""Outremonde, le Cœur de l'Outremonde: the shots of its creatures and of its guardian, a sheet of its own beside those of the other
regions (never touched). Same format as outremonde_projectiles_nuages.py: 16x16, pivot [8, 8], 4-frame loops at 14 frames a second,
drawn travelling right (the game turns them along their flight), drawn with the marks of the kit characters/om_kit_coeur.py.
Nothing touches the border.

  fil_coeur    a short braid of two threads (turquoise and green) whipping like a thrown string, its head a small knot: thrown by
               La Tisseline (it slows) and by Le Cœur lui-même (Fils tendus);
  perle_huit   a round bead of one of the eight threads with a white glint, the colour going round the eight from frame to frame:
               the beads of Le Chapelet and of Le Cœur lui-même (Ronde des huit);
  goutte_coeur a drop of orchid light, pointed at its back, a white core: the rain of Le Cœur lui-même (Gouttes de cœur).

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_coeur.py --assets DIR
                              DIR/sprites/projectiles/outremonde_projectiles_coeur.png and its JSON
                              (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_coeur.png, 4 times finer (or 2)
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
from om_kit_coeur import Em, Pm, Tm, Toile, dessine, THREADS, ORDER  # noqa: E402  (adds the Heart's colours to the kit)

NAME = "outremonde_projectiles_coeur"
MID = (8.5, 8.5)                    # the middle of the 16x16 frame, between pixels 8 and 9... of a pixel grid counted from its corners


def frame(marks, moves=(), cols=None):
    cv = Toile(W, H)
    dessine(cv, marks, moves=moves, cols=cols)
    return finish(cv)


def fil_coeur():
    """A braid of two threads, 9 pixels long, whipping (its wave moves along it), a knot of 3x3 at its head."""
    out = []
    for i in range(4):
        a = [(3 + k, 8 + (1 if (k + i) % 4 < 2 else -1) * (k % 2)) for k in range(9)]
        b = [(3 + k, 8 - (1 if (k + i) % 4 < 2 else -1) * (k % 2)) for k in range(9)]
        out.append(frame([Tm(1, THREADS["turquoise"], a, "fil"), Tm(1, THREADS["vert"], b, "fil"),
                          Em("#4a3058", 11, 7, 13, 9, "noeud"), Em(THREADS["blanc"], 12, 7, 12, 7, "noeud : reflet")]))
    return out


def perle_huit():
    """A bead 7 pixels round, its colour going round the eight threads two at a frame, a glint."""
    out = []
    for i in range(4):
        col = THREADS[ORDER[2 * i]]
        out.append(frame([Em("#2e1c3a", 4, 4, 12, 12, "anneau"), Em(col, 5, 5, 11, 11, "perle"),
                          Em(THREADS[ORDER[2 * i + 1]], 7, 9, 10, 11, "perle : ombre"), Em("#f6f0ff", 6, 6, 7, 7, "reflet")]))
    return out


def goutte_coeur():
    """A drop pointed at its back (left), round at its head, its core white, a trail flickering behind."""
    out = []
    for i in range(4):
        tail = [Tm(1, "#dc94b4", [(2, 8 + (i % 2) - (i // 2) % 2), (4, 8)], "traîne")]
        out.append(frame(tail + [Pm("#e070ff", [(4, 8), (9, 5), (12, 6), (13, 8), (12, 10), (9, 11)], "goutte"),
                                 Em("#fbe8ff", 9, 7, 11, 9, "goutte : coeur")]))
    return out


CLIPS = [("fil_coeur", fil_coeur), ("perle_huit", perle_huit), ("goutte_coeur", goutte_coeur)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "coeur"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of le Cœur de l'Outremonde.")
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
