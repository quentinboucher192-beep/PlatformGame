#!/usr/bin/env python3
"""Outremonde, les Racines suspendues: the region's four shots, a SECOND sheet of projectile clips beside
sprites/projectiles/projectiles.png (the game looks here for a clip the first sheet lacks: kMoreProjectiles).
16x16, pivot [8, 8], 4-frame loops, drawn travelling right (the game turns them along their flight), in the palette
and with the pieces of the bestiary's kit (characters/outremonde_common.py).

  samare       a winged seed: the seed leads, its pink blade trails and spins about its axis (light: pink).
  bulle_seve   a bubble of amber sap that wobbles; its rim is its contour (light: amber).
  aigrette     a seed under its parachute of pale filaments, which opens and closes (light: pink).
  pousse       the tip of a root, its point glowing, a bud unfolding on its back (light: amber).

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles.py     assets/sprites/projectiles/outremonde_projectiles.png
                                                         and assets/animations/outremonde_projectiles.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the world's background
"""
import argparse
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "characters"))

import outremonde_common as om  # noqa: E402
from outremonde_common import PAL, PI, T, Canvas, TCanvas, finish, leaf, math, np  # noqa: E402

P = PAL["racines"]
W = H = 16
FPS = 14
GLINT = P.sap_green  # its tone 0 is the region's white, without outline


def dots(cv, m, tone, cells):
    """Pixels of the x1 placed one by one, where a shape would clot; the xK versions draw the shape."""
    for x, y in cells:
        cv.tpx((x, y), m, T[tone])


def samare():
    # Seen flat, the x1 blade is placed pixel by pixel: one pixel at the neck, five at its widest.
    rib = [(9, 6), (8, 6), (7, 6), (6, 5), (5, 5), (4, 5), (3, 5), (2, 6), (1, 6)]
    skin = [(6, 6), (6, 7), (5, 6), (5, 7), (4, 6), (4, 7), (4, 8), (3, 6), (3, 7), (3, 8), (2, 7)]
    edge = [(7, 7), (6, 8), (5, 8), (4, 9), (3, 9), (2, 8), (1, 7)]
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        cv.part(line=False)
        if i % 2 == 0:  # the blade seen flat: its rib along the top edge, then (half a turn) along the bottom one
            if cv.R == 1:
                for cells, tone in ((rib, 2), (skin, 1), (edge, 0), ([(5, 7), (4, 8)], 2)):
                    dots(cv, P.spore, tone, [(x, y if i == 0 else 15 - y) for x, y in cells])
            else:
                def at(x, y):
                    return (x, y if i == 0 else 16 - y)
                top = [at(9.4, 6.2), at(6.5, 5.2), at(4, 4.9), at(2, 5.2)]
                trail = [at(1.0, 6.4), at(1.3, 8.0), at(2.4, 9.5), at(3.8, 10.0), at(5.4, 9.2), at(7.2, 7.8), at(9.4, 6.9)]
                inner = [at(1.7, 6.6), at(2.0, 7.6), at(2.8, 8.7), at(3.8, 9.1), at(5.0, 8.4), at(6.8, 7.1), at(9.4, 6.6)]
                cv.tpoly(top + trail, P.spore, flat=T[0])  # the pale trailing edge
                cv.tpoly(top + inner, P.spore, flat=T[1])
                for a, b in (((6.4, 6.0), (4.2, 8.0)), ((4.6, 5.9), (2.8, 7.6))):
                    cv.tcapsule(at(*a), at(*b), 0.2, 0.2, P.spore, flat=T[2], decal=True)
                cv.tchain([at(9.8, 6.6), at(6.5, 5.6), at(4, 5.3), at(1.6, 5.9)], [0.6, 0.55, 0.5, 0.35], P.spore, flat=T[2])  # the rib
        else:  # edge on: a thin blade, bent by the air
            y = 7.5 + (i == 3)
            pts = [(7.5, y), (5.5, y), (1.5, y - 1 if i == 1 else y + 1)]
            cv.tchain([(9.5, y)] + [(x + 0.3, v + 0.9) for x, v in pts], [0.6, 0.6, 0.6, 0.5], P.spore, flat=T[2])
            cv.tchain(pts, [0.55] * 3, P.spore, flat=T[0])
        cv.part()
        cv.tellipse((11.5, 8), 2.6, 2.1, P.bark)
        cv.part(line=False)
        cv.tdisc((10.5, 7.5), 0.55, P.spore, flat=T[0])
        out.append(finish(cv))
    return out


def bulle_seve():
    out = []
    for c, rx, ry, gx in (((8, 8), 5, 5, 0), ((8.5, 8.5), 5.5, 4.5, 0), ((8, 8), 5, 5, 1), ((8.5, 8.5), 4.5, 5.5, 0)):
        cv = TCanvas(W, H)
        cv.part(line=False)
        cv.tellipse(c, rx, ry, P.sap, flat=T[2])
        band = cv.tellipse(c, rx - 1, ry - 1, P.sap, flat=T[1])
        cv.tellipse(c, rx - 1, ry - 1, P.sap, flat=T[3], clip=band,  # the shade inside the rim, at the bottom right
                    within=lambda x, y, c=c, a=rx + 0.1, b=ry + 0.1: ((x - c[0] + 1.5) / a) ** 2 + ((y - c[1] + 1.5) / b) ** 2 > 1)
        cv.tellipse(c, rx * 0.42, ry * 0.42, P.sap, flat=T[0])
        cv.tdisc((round(c[0] - rx * 0.4) + gx, round(c[1] - ry * 0.4)), 1, GLINT, flat=T[0])
        out.append(finish(cv))
    return out


def aigrette():
    # The x1 filaments above the middle one, pixel by pixel from the hub to the tip (mirrored below): half open,
    # closed, wide open. At least one empty pixel between two neighbours.
    half = (((6, 6), (6, 5), (6, 4), (5, 3), (5, 2), (4, 1)), ((5, 6), (4, 5), (4, 4), (3, 3), (2, 2)), ((3, 5), (2, 4), (1, 4)))
    shut = (((6, 6), (6, 5), (6, 4), (5, 3), (4, 2)), ((5, 6), (4, 5), (3, 4), (2, 3)), ((2, 5), (1, 5)))
    wide = (((6, 6), (6, 5), (6, 4), (5, 3), (5, 2), (5, 1), (4, 0)), ((5, 6), (4, 5), (4, 4), (3, 3), (3, 2), (2, 1)), ((3, 5), (2, 4), (1, 3)))
    hub = (6.5, 7.5)
    tip = P.bare(P.moss)  # its tone 0: the pale wood, without outline
    out = []
    for fan, lit in ((half, 0), (shut, 0), (wide, 0), (half, 1)):
        cv = TCanvas(W, H)
        cv.part(line=False)
        hairs = list(fan) + [[(x, 14 - y) for x, y in f] for f in fan] + [[(x, 7) for x in range(5, -1, -1)]]
        for f in hairs:
            if cv.R == 1:
                dots(cv, GLINT, 0, f)
            else:
                # finer than the x1's pixel, which cannot be: the likeness warning below comes from that alone
                r = 0.5 if f[-1][1] == 7 else 0.38  # the level one fills whole pixels: no grey edges
                cv.tcapsule(hub, (f[-1][0] + 0.5, f[-1][1] + 0.5), r, r, GLINT, flat=T[0])
        for f in hairs:
            cv.tdisc((f[-1][0] + 0.5, f[-1][1] + 0.5), 0.5, tip, flat=T[0])
        cv.tcapsule((9, 7.5), hub, 0.5, 0.5, tip, flat=T[0])  # the stem
        cv.part()
        cv.tellipse((12, 8), 2.1, 1.6, P.bark)
        cv.part(line=False)
        cv.tdisc((10, 8), 1, P.spore, flat=T[0] if lit else T[1])
        cv.tdisc((9.5, 7.5), 0.6, P.spore, flat=T[0])
        out.append(finish(cv))
    return out


def pousse():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        d = i == 3
        cv.part()  # the lower leaf
        cv.tpoly([(8.9, 9.2), (9.2, 10.6 + d), (8.7, 11.7 + d), (6.4, 12.2 + d), (6.8, 10.5 + d)], P.leaf, flat=T[2])
        cv.part()
        body = cv.tpoly([(2, 5), (13, 7.1), (14, 7.5), (13, 8.4), (2, 11), (1.6, 8)], P.bark, flat=T[2])
        cv.tpoly([(1, 4), (5, 4), (14, 7.0), (9, 7.6), (5, 7.1), (1, 6.4)], P.bark, flat=T[1], clip=body)
        cv.tpoly([(1, 12), (5, 12), (14, 8.2), (9, 7.9), (5, 8.9), (1, 9.6)], P.bark, flat=T[3], clip=body)
        cv.tline((2.5, 5.5), (4.5, 5.5), P.bark, T[0], decal=True)  # the light along its back
        for x in (4.5 - i, 8.5 - i):  # its rings slide back to the base: it bores
            cv.tcapsule((x + 0.3, 4), (x - 0.3, 12), 0.5, 0.5, P.bark, flat=T[3], clip=body)
        leaf(cv, (10, 7.2), PI + (0.55, 0.95, 0.75, 0.55)[i], (4.4, 5.0, 4.8, 4.4)[i], 1.2, P.leaf, vein=False)
        cv.part(line=False)
        for k in reversed(range(3 if i == 2 else 2)):  # the glowing point, one pixel longer and wider when it flares
            cv.tpoly([(13 - k, 5), (15, 5), (15, 11), (13 - k, 11)], P.sap, flat=T[k], clip=body)
        if i == 2:
            cv.tdisc((13.6, 8), 0.8, P.sap, flat=T[0])
        for q in {2: ((1, 3), (0, 9)), 3: ((0, 4), (0, 12))}.get(i, ()):  # crumbs of earth
            cv.tdisc((q[0] + 0.5, q[1] + 0.5), 0.5, P.bare(P.bark), flat=T[2])
        out.append(finish(cv))
    return out


CLIPS = [("samare", samare), ("bulle_seve", bulle_seve), ("aigrette", aigrette), ("pousse", pousse)]


def sheet():
    sh = om.Sheet("sprites/projectiles/outremonde_projectiles.png", W, H, [8, 8])
    for name, fn in CLIPS:
        sh.add(name, fn(), fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the region's shots.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/sprites/projectiles/outremonde_projectiles.png")
    ap.add_argument("--assets", help="write the x1 sheet and JSON under this folder instead of assets/")
    ap.add_argument("--contact", help="also a contact sheet, FILE.png")
    a = ap.parse_args()
    repo_assets = om.sheet_mod.ASSETS
    if (a.scale != 1) != bool(a.out):
        om.fail("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out and os.path.abspath(a.out).startswith(repo_assets):
        om.fail("--out must not be under assets/: no xK image in the repository")
    with open(os.path.join(repo_assets, "animations", "projectiles.json"), encoding="utf-8") as f:
        twice = set(json.load(f)["clips"]) & {n for n, _ in CLIPS}
    if twice:
        om.fail("already in the first sheet, which would hide them: %s" % ", ".join(sorted(twice)))
    sh = sheet()
    img = sh.image()
    assert np.array_equal(img, sheet().image()), "not deterministic"
    if a.scale == 1:
        om.sheet_mod.ASSETS = os.path.abspath(a.assets) if a.assets else repo_assets
        sh.save("animations/outremonde_projectiles.json")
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
