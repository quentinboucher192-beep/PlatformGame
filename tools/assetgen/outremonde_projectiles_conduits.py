#!/usr/bin/env python3
"""Outremonde, les Conduits: the region's six shots, a sheet of their own beside the one of the Racines
(outremonde_projectiles.py, delivered: never touched again). Same format: 16x16, pivot [8, 8], 4-frame loops, drawn
travelling right (the game turns them along their flight), with the bestiary's kit (characters/outremonde_common.py).

  rivet       a copper rivet, its shank white-hot at the point; the slot of its head turns (light: blue).
  bille       a ball of steel that rolls: a bright line runs over it, a spark under it (light: blue).
  tortillon   a curl of steam that spins, its tail trailing; no outline, a broken line of shade under it.
  ecrou       a nut of copper that turns on itself under a fixed light, the glow of the pilot in its bore.
  goutte      a drop of scalding water that wobbles, a droplet shaken off behind (light: blue).
  colonne     the head of a jet of steam: a hard front, three tongues that fray behind it.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_conduits.py
                              assets/sprites/projectiles/outremonde_projectiles_conduits.png
                              and assets/animations/outremonde_projectiles_conduits.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_conduits.png, 4 times finer (or 2)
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
from outremonde_common import (PAL, PI, TAU, T, Canvas, TCanvas, arc, fade, finish, math, np, over, pipe,  # noqa: E402
                               polar)

P = PAL["conduits"]
NAME = "outremonde_projectiles_conduits"


def rivet():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        pipe(cv, [(7, 8), (12.5, 8)], 2, P.steel)  # the shank
        cv.part(line=False)
        hot = P.solid(P.pilot)  # its point
        cv.tpoly([(12 - i % 2, 6), (13, 6), (14, 6.9), (14, 9.1), (13, 10), (12 - i % 2, 10)], hot, flat=T[2])
        cv.tpoly([(12, 6.9), (13, 6.5), (14, 6.9), (14, 9.1), (13, 9.5), (12, 9.1)], hot, flat=T[1 - i % 2])
        cv.part()
        half = cv.px < 8
        head = cv.tellipse((8, 8), 5, 4.4, P.copper, flat=T[2], clip=half)
        cv.tellipse((8, 6.6), 4.4, 3, P.copper, flat=T[1], clip=head)
        cv.tellipse((9, 11.5), 6, 1.6, P.copper, flat=T[3], clip=head)
        cv.tcapsule((4.4, 5.6), (7.5, 4.1), 0.7, 0.7, P.copper, flat=T[0], clip=head)
        d = ((1, 0), (0.75, 0.75), (0, 1), (-0.75, 0.75))[i]  # the slot, a quarter turn in four frames
        cv.tline((5.5 - 1.4 * d[0], 7.5 - 1.4 * d[1]), (5.5 + 1.4 * d[0], 7.5 + 1.4 * d[1]), P.copper, T[4], decal=True)
        img = finish(cv)
        if i % 2:  # the air behind it
            air = TCanvas(W, H)
            for y in ((5.5, 9.5) if i == 1 else (7.5,)):
                air.tcapsule((0.5, y), (1.5, y), 0.5, 0.5, P.steam, flat=T[2])
            img = over(fade(finish(air), 0.5), img)
        out.append(img)
    return out


def bille():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        cv.part()
        ball = cv.tdisc((8, 8), 4, P.steel, flat=T[4])
        cv.tdisc((7.6, 7.4), 4, P.steel, flat=T[3], clip=ball)
        cv.tdisc((7.2, 6.6), 3.6, P.steel, flat=T[2], clip=ball)
        u = (-0.8, -0.3, 0.3, 0.8)[i]  # a meridian of the ball, from its left edge to its right one
        pts = [(8 + 3.8 * u * math.cos(a), 8 + 3.8 * math.sin(a)) for a in [PI * (k / 8 - 0.5) for k in range(9)]]
        cv.tchain(pts, [0.55] * 9, P.steel, flat=T[1], clip=ball)
        cv.tchain(arc((8, 8), 3.55, 1.05 * PI, 1.5 * PI, 6), [0.5] * 7, P.steel, flat=T[1], clip=ball)  # its cold edge
        cv.part(line=False)
        cv.tdisc((9, 9), 1.1, P.pilot, flat=T[2], decal=True)
        cv.tdisc((8.5, 8.5), 0.5, P.pilot, flat=T[1], decal=True)
        cv.tdisc((6, 6), 1, P.steel, flat=T[0], decal=True)
        if i == 2:
            cv.tdisc((11.5, 12.5), 0.75, P.bare(P.copper), flat=T[0])
        out.append(finish(cv))
    return out


def tortillon():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        r, a0, dy = (4.0, 4.4, 4.8, 4.4)[i], TAU * i / 4 - 0.3, (0, 1, 0, -1)[i]

        def at(t):  # the curl, from its loose end (0) to its heart (1)
            return polar((9, 8), a0 + 1.2 * TAU * t, r - 2.9 * t ** 1.3)
        curl = [at(k / 30) for k in range(31)]
        rads = [min(0.95, 0.3 + 0.08 * j) for j in range(31)]
        u = (PI / 2 - a0) % TAU / (1.2 * TAU)
        low = at(u)  # where it passes at the bottom: the tail leaves from there
        tail = [low, (6, low[1] - 0.1), (3.5, 11.6 - 0.5 * dy), (1.2, 10.8 - dy)]
        cv.part(line=False)
        # no outline: a thread of shade under it only, broken in two
        under = (cv.py > np.where(cv.px < 5, 9.5, 10.9)) & (cv.px > 1.6) & (cv.px < 12.5) & (abs(cv.px - 5) > 0.9)
        for tone, off, k in ((4, -1 if cv.R == 1 else -0.45, 1.0), (2, 0, 1.0), (1, 0.35, 0.68)):
            for pts, rad in ((tail, [rads[int(30 * u)], 0.9, 0.8, 0.5]), (curl, rads)):
                cv.tchain([(x - max(off, 0), y - off) for x, y in pts], [k * q for q in rad], P.steam, flat=T[tone],
                          clip=under if tone == 4 else None)
        cv.tdisc((9, 8), 1, P.pilot, flat=T[2])
        out.append(finish(cv))
    return out


def ecrou():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        cv.part()
        turn = TAU / 24 * i
        rad, edge = (6.6, 6.6) if cv.R == 1 else (7.15, 7)  # at x1, a longer corner is a lone pixel: a spur
        dist = np.hypot(cv.px - 8, cv.py - 8)
        for k in range(6):
            a = turn + TAU * k / 6
            off = abs((a + 0.72 * PI + PI) % TAU - PI)  # from the light, at the top left
            tone = int(off > 0.18 * PI) + int(off > PI / 2) + int(off > 0.84 * PI)
            cv.tpoly([(8, 8), polar((8, 8), a - TAU / 12, rad), polar((8, 8), a + TAU / 12, rad)], P.copper,
                     flat=T[tone], clip=(dist > 3) & (dist < edge))
        bore = P.solid(P.pilot)
        cv.tdisc((8, 8), 4, bore, flat=T[2], clip=dist > 3)
        cv.tdisc((7.2, 7.2), 3.9, bore, flat=T[3], clip=(dist > 3) & (dist < 4) & (cv.px + cv.py < 13.5))
        out.append(finish(cv))
    return out


def goutte():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        rx, ry, tip = ((4.5, 4.3, 1), (5, 3.9, 2), (4.5, 4.3, 1), (4.2, 4.85, 1))[i]
        x, neck = (9.5, 9, 9.5, 10)[i], 0.4 * (i == 3)
        cv.part()
        drop = [(tip, 7.2), (x - 5.0, 6.9 - neck), (x - 2, 8 - 0.8 * ry), (x, 8 - ry), (x, 8 + ry), (x - 2, 8 + 0.8 * ry),
                (x - 4.6, 8.9 + neck), (tip, 7.8)]

        def lay(m, tone, dx=0.0, dy=0.0, **kw):
            q = cv.tpoly([(a + dx, b + dy) for a, b in drop], m, flat=T[tone], **kw)
            return q | cv.tellipse((x + dx, 8 + dy), rx, ry, m, flat=T[tone], **kw)
        body = lay(P.verdigris, 3)
        lay(P.verdigris, 2, -0.7, -1.0, clip=body)
        lay(P.verdigris, 1, -0.5, -3.6, clip=body)
        cv.part(line=False)
        hx = 9.5
        cv.tellipse((hx, 9), 1.65, 1.2, P.pilot, flat=T[2], decal=True)
        cv.tdisc((hx + 1.5, 6), 1, P.glass, flat=T[0], decal=True)
        # the light through the water, at the bottom right
        cv.tchain(arc((x, 8), rx - 1, 0.12 * PI, 0.33 * PI, 3, ry - 1), [0.45] * 4, P.glass, flat=T[1], decal=True)
        if i >= 2:
            cv.tdisc(((1.5, 5.5), (0.75, 10.5))[i - 2], 0.7, P.bare(P.glass), flat=T[1])
        out.append(finish(cv))
    return out


def colonne():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        cv.part(line=False)
        # the tongues, uneven, each fraying into puffs; a wave from one to the next
        for k, (y, x, w, puffs) in enumerate(((4.3, 5.6, 1.5, (1.2, 0.8)), (7.8, 5.8, 1.9, (1.5, 1.0, 0.6)),
                                              (11.3, 6.2, 1.3, (1.1, 0.7)))):
            def at(u):
                return (u, y + 1.1 * (9 - u) / 8 * math.sin(TAU * (i + k) / 4 - 3 * (9 - u) / 8))
            stem, balls = [at(9 - (9 - x) * j / 4) for j in range(5)], []
            for q in puffs:
                x -= 1.3 * q
                balls.append((at(x), q))
                x -= 0.4 * q
            for tone, off, d in ((2, 0, 0), (1, 0.3, 0.3)):
                cv.tchain([(c, v - off) for c, v in stem], [w - d] * 5, P.steam, flat=T[tone])
                for c, q in balls:
                    if q > d + 0.3:
                        cv.tdisc((c[0], c[1] - off), q - d, P.steam, flat=T[tone])
        b = 0.35 * (i % 2)
        billows = [((8.2, 11.0), 2.3 - b), ((8.4, 4.8), 2.2 + b), ((10.8, 10.3), 2.5 + b),
                   ((10.8, 5.7), 2.8 - b), ((11.7, 8), 3.4)]
        for c, r in billows[2:]:  # the edge, at the front only
            cv.tdisc((c[0] + 0.6, c[1]), r + 0.3, P.steam, flat=T[3], clip=cv.px > 10)
        for j, (c, r) in enumerate(billows):  # each over the last; no rim of the rear ones over the root of the tongues
            cv.tdisc(c, r, P.steam, flat=T[2], clip=None if j > 1 else cv.mat < 0)
            cv.tdisc((c[0] - 0.1, c[1] - 0.4), r - 0.35, P.steam, flat=T[1])
        for c, r in billows[3:]:
            cv.tdisc((c[0] + 0.5, c[1] - 0.6), r - 1.1, P.steam, flat=T[0])
        cv.tcapsule((12.2, 8), (8.3, 8), 1.1, 0.7, P.pilot, flat=T[2])
        cv.tdisc((12.4, 7.8), 0.6, P.pilot, flat=T[1])
        for q in ((3.5, 1.5), (3.5, 14.5)) if i == 1 else ((1.5, 1.5), (1.5, 14.5)) if i == 2 else ():
            cv.tdisc(q, 0.75, P.steam, flat=T[1])
        out.append(finish(cv))
    return out


CLIPS = [("rivet", rivet), ("bille", bille), ("tortillon", tortillon), ("ecrou", ecrou), ("goutte", goutte),
         ("colonne", colonne)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "conduits"
    for name, fn in CLIPS:
        sh.add(name, fn(), fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Conduits.")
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
    for other in ("projectiles", "outremonde_projectiles"):  # the game looks there first
        with open(os.path.join(repo_assets, "animations", other + ".json"), encoding="utf-8") as f:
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
