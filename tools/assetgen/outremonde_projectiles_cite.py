#!/usr/bin/env python3
"""Outremonde, la Cité des engrenages: the region's six shots, a sheet of their own beside those of the other regions
(outremonde_projectiles.py, _conduits.py, _sables.py, _forge.py, _lacs.py: delivered, never touched again). Same format: 16x16,
pivot [8, 8], 4-frame loops at 14 frames a second, drawn travelling right (the game turns them along their flight), with the kit of
the region (characters/om_kit_cite.py): the marks of tools/assetgen/characters/atelier_outremonde/cite/fiches/_projectiles.md, flat
colours of _style.md, one outline of 1 px #0d0b12. They move by NOTCHES like the beasts that throw them: no frame in between.

  tintement       a thick arc of sound, its belly ahead, a diamond inside it (Tocsine).
  grelot_sourd    a round brass bell that no longer rings, its slot turning a quarter turn a frame (Syncope).
  picot_tournant  a small steel L, a stop pin, turning a quarter turn a frame round its middle (Quadrille).
  timbre_fele     a small brass bell fallen from the arch, mouth ahead, its clapper swinging (L'Horloge sans aiguilles).
  dent_de_compte  a tooth of the count wheel, its diamond tip beating, a chip trailing behind (L'Horloge sans aiguilles).
  treizieme_coup  the stroke too many: the two diamonds of the heart, out of the bell, beating in turn (L'Horloge sans aiguilles).

Every frame keeps an empty pixel all round (the game turns them to any angle): where a mark of the fiche would reach the border it
is brought back by the least (see each function).

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_cite.py
                              assets/sprites/projectiles/outremonde_projectiles_cite.png
                              and assets/animations/outremonde_projectiles_cite.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_cite.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS, H, W  # noqa: E402  (it adds characters/ to the path)
import om_kit_cite as kit  # noqa: E402
from om_kit_cite import (ACIER, CENTRE, COEUR, CONTOUR, EMAIL, FRAPPE, LAITON, VIOLET, Canvas, Pm, Px, Tm, cadre, decale,  # noqa: E402
                         dessine, felure, finish, losange, np, tourne)

om = kit.om
NAME = "outremonde_projectiles_cite"
C = (8, 8)  # the middle of a frame: what turns turns round it


def frame(marks, moves=()):
    cv = cadre(W, H)
    dessine(cv, marks, moves)
    return finish(cv)


def tintement():
    """The arc of the fiche runs from y 2 to 14 in a stroke of 3 px: its ends brought in to y 4 and 12, the rest with them (else
    the outline would touch the border). 1: it goes 1 px forwards and opens (its ends 1 px further forwards than its belly); 2: held; 3: back, the
    diamond white."""
    out = []
    for i in range(4):
        go, op = (0, 1, 1, 0)[i], (0, 1, 1, 0)[i]
        arc = [(5 + go + op, 4), (10 + go, 6), (11 + go, 8), (10 + go, 10), (5 + go + op, 12)]
        inner = [(x - 1, y) for x, y in arc]  # its inner rim, inside the stroke: a pixel of void kept round the diamond
        out.append(frame([Tm(3, VIOLET[3], arc, "arc"), Tm(1, CENTRE, inner, "arc, doublure"),
                          Pm(CENTRE if i == 3 else COEUR, losange(6, 6, 2, 2), "losange")]))
    return out


def grelot_sourd():
    """The fiche's bell fills the rows 2 to 14 and its outline would touch the border: 1 px shorter (rows 2 to 13, its shadow and
    its slot with it). The bell stays lit from the side (its shadow below, its light edge up at the back); the slot and the diamond turn a quarter
    turn a frame, by a notch: slot down, left, up, right."""
    out = []
    for i in range(4):
        turn = tourne(C, 90 * i)
        out.append(frame([Pm(LAITON[3], [(6, 2), (10, 2), (13, 5), (13, 10), (10, 13), (6, 13), (3, 10), (3, 5)], "coupe"),
                          Pm(LAITON[2], [(4, 11), (12, 11), (10, 13), (6, 13)], "ombre"),
                          Tm(1, LAITON[4], [(5, 4), (8, 2)], "arête"),
                          Tm(2, CONTOUR, [(8, 8), (8, 12)], "fente"),
                          Pm(COEUR, losange(8, 6, 2, 2), "losange"), Px(CENTRE, (8, 8), "centre")],
                         [(("fente", "losange", "centre"), turn)]))
    return out


def picot_tournant():
    """A quarter turn a frame round (8, 8), by a notch: 0, 90, 180, 270 degrees."""
    out = []
    for i in range(4):
        out.append(frame([Pm(ACIER[3], [(4, 7), (11, 7), (11, 9), (4, 9)], "barre"),
                          Pm(ACIER[2], [(4, 5), (6, 5), (6, 11), (4, 11)], "talon"),
                          Tm(1, ACIER[4], [(4, 5), (6, 5)], "arête du talon"), Tm(1, ACIER[4], [(7, 7), (9, 7)], "arête de la barre"),
                          Pm(COEUR, [(10, 7), (12, 7), (12, 9), (10, 9)], "pointe"), Px(CENTRE, (11, 8), "point")],
                         [("*", tourne(C, 90 * i))]))
    return out


def timbre_fele():
    """The fiche's clapper (half axes 2 at x 12) would reach x 14 and its outline the border: the whole bell drawn 1 px back; its bottom (row 14) 1 px higher, for the same reason.
    The clapper: middle, up (y 6), middle, down (y 10)."""
    out = []
    for i in range(4):
        y = (8, 6, 8, 10)[i]
        out.append(frame([Pm(LAITON[3], [(3, 5), (6, 3), (11, 2), (13, 4), (13, 12), (11, 13), (6, 12), (3, 11)], "coupe"),
                          Pm(LAITON[2], [(4, 11), (13, 11), (11, 13), (6, 12)], "ombre"),
                          Tm(1, EMAIL[3], [(13, 3), (13, 12)], "lèvre"),
                          felure([(12, 6), (9, 7), (8, 9)]),
                          Pm(COEUR, losange(12, y - 2, 2, 2), "battant"), Px(CENTRE, (12, y), "centre du battant")],
                         [("*", decale(-1, 0))]))
    return out


def dent_de_compte():
    """The fiche's tip (half axes 3 at x 11) would reach x 14: drawn at x 10, on the front edge of the tooth. « +1 px » is HIGHER
    (_style.md), and the chip of frame 3 at (0, 7) would touch the border: at (1, 7)."""
    out = []
    for i in range(4):
        up = (0, 1, 0, 1)[i]
        chip = [[], [], [Px(VIOLET[3], (1, 8), "éclat", nu=True)], [Px(VIOLET[3], (1, 7), "éclat", nu=True)]][i]
        out.append(frame([Pm(ACIER[3], [(3, 4), (10, 6), (10, 10), (3, 12)], "dent"),
                          Pm(ACIER[1], [(3, 4), (4, 4), (4, 12), (3, 12)], "arrière"),
                          Tm(1, ACIER[4], [(5, 5), (10, 6)], "arête"),
                          Pm(COEUR, losange(10, 5 - up, 3, 3), "bout"), Pm(CENTRE, losange(10, 7 - up, 1, 1), "centre")] + chip))
    return out


def treizieme_coup():
    """The two diamonds (half axes 5, at y 5 and 11) cut at 1 px from the border (rows 2 to 13: the outline on 1 and 14); the arc
    behind is the fiche's in frame 3 (« l'arc recule d'1 px »), 1 px further forwards in the others."""
    out = []
    for i in range(4):
        back = 1 if i == 3 else 0
        top = [(6, 2), (10, 2), (13, 5), (8, 10), (3, 5)]
        low = [(8, 6), (13, 11), (11, 13), (5, 13), (3, 11)]
        out.append(frame([Tm(1, VIOLET[2], [(4 - back, 3), (2 - back, 8), (4 - back, 13)], "arc", nu=True),
                          Pm(FRAPPE if i == 2 else COEUR, low, "losange du bas"),
                          Pm(FRAPPE if i == 0 else COEUR, top, "losange du haut"),
                          Pm(CENTRE, losange(8, 3, 2, 2), "centre du haut"), Pm(CENTRE, losange(8, 9, 2, 2), "centre du bas")]))
    return out


CLIPS = [("tintement", tintement), ("grelot_sourd", grelot_sourd), ("picot_tournant", picot_tournant),
         ("timbre_fele", timbre_fele), ("dent_de_compte", dent_de_compte), ("treizieme_coup", treizieme_coup)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "cite"
    allowed = {tuple(om.hex_rgba(c)[:3]) for c in kit.STYLE}
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
            if Canvas.SCALE == 1:
                if not set(np.unique(f[..., 3])) <= {0, 255}:
                    om.fail("%s frame %d has partial alpha at x1" % (name, i))
                cols = {tuple(int(v) for v in px[:3]) for px in f[f[..., 3] > 0]}
                if not cols <= allowed:
                    om.fail("%s frame %d has colours outside _style.md: %s" % (name, i, sorted(cols - allowed)[:4]))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Cité des engrenages.")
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
        if not os.path.exists(path):
            continue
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
