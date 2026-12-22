#!/usr/bin/env python3
"""Outremonde, les Sables creux: the region's seven shots, a sheet of their own beside those of the Racines and of the
Conduits (outremonde_projectiles.py, outremonde_projectiles_conduits.py: delivered, never touched again). Same format:
16x16, pivot [8, 8], 4-frame loops, with the bestiary's kit (characters/outremonde_common.py). The game turns every
shot along its flight, its right side ahead: the two that go straight up or down are drawn as they are seen, then laid
on their side (`aim`).

  note_sel       a ring of salt, nine facets and three crystals that turn, the light of the heart in its middle; two flakes glint.
  motte_lourde   a clod of wet sand that squashes and stretches, a drop hanging from it (no light: it is heavy).
  jet_sable      a short geyser, seen rising: its point leads (on the sheet: to the right), its foot spreads.
  bouffee        a ball of powder, three billows that roll, a spark in the middle.
  petale_gypse   a blade of a sand rose that rolls about its axis: 5, 3, 1, 3 pixels high.
  jarre          a small jar of terracotta that tumbles, a quarter turn a frame, its powder running out.
  filet_sable    a trickle of sand, seen falling: its round head leads (on the sheet: to the right), three grains behind.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_sables.py
                              assets/sprites/projectiles/outremonde_projectiles_sables.png
                              and assets/animations/outremonde_projectiles_sables.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_sables.png, 4 times finer (or 2)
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
from outremonde_common import PAL, PI, TAU, T, Canvas, TCanvas, finish, math, np, polar, urn  # noqa: E402

P = PAL["sables"]
NAME = "outremonde_projectiles_sables"
SAND = P.lined(P.dust, "#4a2418")  # the soft outlines: a shot of sand, a shot of powder
GLOW = P.lined(P.flare, "#4a2418")
POWDER = P.lined(P.brine, "#5d4a5e")
SALT, SHINE = P.solid(P.brine), P.solid(P.flare)


def aim(img, up):
    """A shot drawn upright, as it is seen going up (or down), laid with its front to the right for the game to turn."""
    return np.ascontiguousarray(np.rot90(img, -1 if up else 1))


def dot(cv, x, y, m, tone, **kw):
    """The pixel (x, y); a disc as wide at xK."""
    return cv.tdisc((x + 0.5, y + 0.5), 0.56, m, flat=T[tone], **kw)


def note_sel():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        cv.part()
        cv.tdisc((8, 8), 3.2, P.hole, flat=T[4])  # its hole
        ring = np.hypot(cv.px - 8, cv.py - 8) > 2.7
        for k in range(12):  # nine facets, then a crystal on one in three: a third of a turn closes the loop
            a = TAU * (i / 12 + (k / 9 if k < 9 else k / 3))
            wide, base, tip = (TAU / 18, 5.6, 5.6) if k < 9 else (0.36, 5.0, 6.9)
            off = abs((a + 0.75 * PI + PI) % TAU - PI)  # from the light, at the top left
            tone = 0 if off < 0.3 * PI else 1 if off < 0.6 * PI else 2
            for side in (-1, 1):  # the two sides of its edge: a light one, a dark one
                t = tone + (side > 0)
                cv.tpoly([(8, 8), polar((8, 8), a + side * wide, base), polar((8, 8), a, tip)], SHINE if t == 0 else SALT, flat=T[t], clip=ring)
        cv.part(line=False)
        cv.tdisc((8, 8), 1.9, P.fulgur, flat=T[3], clip=~ring)  # its light on the walls of the hole
        cv.tdisc((8, 8), 1.2, P.fulgur, flat=T[2])
        dot(cv, 7, 7, P.fulgur, 1)
        for x, y in ((), ((13, 2), (2, 13)), (), ((2, 2), (13, 13)))[i]:
            dot(cv, x, y, P.flare, 0)
        out.append(finish(cv))
    return out


def motte_lourde():
    out = []
    for i in range(4):
        w, h = ((10, 9), (9, 10), (10, 9), (11, 8))[i]
        cv = TCanvas(W, H, center=(8, 10), scale=(w / 10, h / 9))
        side = 1 if i < 2 else -1
        cv.part()
        cv.chain([(8 + 2 * side, 9.6), (8 + 2.5 * side, 11.8), (8 + 2.5 * side, 13.5)], [2.4, 1.0, 0.56], P.sandstone, flat=T[3])  # the drop
        cv.part(line=False)
        lumps = [((7, 5.2), 3.2, 3.2), ((10, 5.8), 2.8, 2.9), ((8, 8), 5, 3.6)]
        body = np.zeros(cv.mat.shape, bool)
        for c, rx, ry in lumps:
            body |= cv.tellipse(c, rx, ry, P.sandstone, flat=T[3])
        for (x, y), rx, ry in lumps:  # wet: the light holds on the top of each lump only
            cv.tellipse((x - 0.5, y - 1.6), rx - 0.3, ry - 0.7 - (ry > 3.5), P.sandstone, flat=T[2], clip=body)
        for (x0, y0), (x1, y1), tone in (((4.5, 6.8), (7.5, 6.3), 3), ((4, 9.6), (8, 9.2), 2), ((10, 8.4), (12, 8.2), 2)):  # its beds, broken
            cv.tcapsule((x0, y0), (x1, y1), 0.5, 0.5, P.sandstone, flat=T[tone], decal=True, clip=body)
        cv.put(body & ~om._moved(body, 0.6, 1, cv) & (cv.py < 7) & (cv.px < 11), T[0], P.sandstone)
        for x, y in ((9, 4), (5, 7), (9, 9)):
            dot(cv, x, y, P.sandstone, 4, decal=True)
        dot(cv, 7.5 + 2.5 * side, 11, P.sandstone, 2, decal=True)  # the drop, lit on its left
        dot(cv, 7.5 - 2.5 * side, 12.6, P.dust, 1)  # a grain let go
        out.append(finish(cv))
    return out


def jet_sable():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        top, sway = (3, 2, 1, 2)[i], (0.4, 0, -0.4, 0)[i]
        low = cv.py < 14
        cv.part()
        cv.tpoly([(2.9, 14), (3.5, 13.3), (4.4, 12.5), (5.5, 10.5), (10.5, 10.5), (11.6, 12.5), (12.5, 13.3), (13.1, 14)], SAND, flat=T[2], clip=low)
        column = [(8, 12), (8 - sway, 8.5), (8 + sway, top + 3), (8 + sway, top + 0.7)]
        body = cv.tchain(column, [2.8, 2.4, 2.6, 0.8], SAND, flat=T[1], clip=low)
        for side in (-1, 1):  # a billow on each side, half a turn apart: they climb
            x, y = 8 + side * 2.2, 10.5 - 2 * ((i + side + 1) % 4)
            body |= cv.tcapsule((x, y - 0.8), (x, y + 0.8), 1.4, 1.4, SAND, flat=T[1])
        cv.put(body & ~om._moved(body, -0.9, 0, cv), T[2], SAND)
        cv.tchain([(x - 0.8, y) for x, y in column], [1.9, 1.5, 1.7, 0.5], SAND, flat=T[0])
        cv.tchain([(7.6 + 2 * (x - 8), y) for x, y in column], [0.5, 0.8, 1.2, 0.6], GLOW, flat=T[2])  # its core
        cv.tchain(column[2:], [1.1, 0.6], GLOW, flat=T[1])
        for x, y in ((9, 9), (6, 11)):  # darker grains carried up
            dot(cv, x, top + 3 + (y - 2 * i) % (10 - top), SAND, 2, decal=True)
        cv.part(line=False)
        for side, k in ((-1, i), (1, (i + 3) % 4)):  # a sheaf on each side, an image apart: it leaves the head, falls back
            for x, y in (((3, 2), (4, 1)), ((4, 2), (5, 3)), ((5, 4), (5, 5)), ((5, 7),))[k]:
                dot(cv, 7.5 + side * (x + 0.5), y, P.dust, 0)
        out.append(aim(finish(cv), True))
    return out


def bouffee():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        r = (5.5, 6, 5.5, 5)[i]
        balls = [(polar((8, 8), TAU * (i / 4 + k / 3) - 2.2, r - q), q) for k, q in enumerate((0.66 * r, 0.58 * r, 0.5 * r))]
        balls.sort(key=lambda b: b[0][0] + b[0][1], reverse=True)  # the one in the light over the others
        cv.part()
        for (x, y), q in balls:
            cv.tdisc((x, y), q, POWDER, flat=T[3])
            cv.tdisc((x - 0.5, y - 0.6), q - 0.4, POWDER, flat=T[1], clip=cv.mat >= 0)
            cv.tdisc((x - 0.9, y - 1.0), q - 1.7, POWDER, flat=T[0], clip=cv.mat >= 0)
        x, y = ((9.5, 8.5), (7.5, 7.5), (8.5, 7.5), (7.5, 8.5))[i]  # the spark, in the hollow between them: it flickers
        for dx, dy, tone in ((), ((0, 1, 3),), ((-1, 0, 3), (0, -1, 2)), ((1, 0, 3),))[i]:
            cv.tcapsule((x, y), (x + dx, y + dy), 0.8, 0.56, P.fulgur, flat=T[tone], decal=True)
        cv.tdisc((x, y), 0.7, P.fulgur, flat=T[1 if i == 2 else 2], decal=True)
        cv.part(line=False)
        for x, y in (((1, 6),), ((1, 11),), ((1, 5), (2, 12)), ((2, 4), (1, 9)))[i]:  # powder left behind
            dot(cv, x, y, P.brine, 1)
        out.append(finish(cv))
    return out


def petale_gypse():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        h = (2.6, 1.6, 0.56, 1.6)[i]
        cv.part()
        if i == 2:  # edge on: it flashes
            cv.tpoly([(2.6, 8.5), (6.5, 7.2), (9, 7.2), (14.9, 8.5), (10, 9.2), (5, 9.2)], SHINE, flat=T[0])
        else:  # one face, then the other, in its own shade; its heel is cut askew, its point comes down by steps
            blade = [(2, 8.5), (3.5, 8.5 - h), (7.5, 8.5 - h), (13, 8.5 - 0.56 * h), (14.9, 8.5), (13, 8.5 + 0.56 * h), (9, 8.5 + h), (5.5, 8.5 + h)]
            body = cv.tpoly(blade, SALT, flat=T[1 if i < 3 else 2])
            cv.put(body & (cv.py > 9), T[3], SALT)
            cv.put(body & ~om._moved(body, 0, 1, cv) & (cv.py < 8.9), T[0 if i < 3 else 1], SHINE if i < 3 else SALT)
            cv.tcapsule((3.5, 8.5), (10.5, 8.5), 0.5, 0.5, SALT, flat=T[4], decal=True)
        out.append(finish(cv))
    return out


def jarre():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        ux, uy = ((1, 0), (0, 1), (-1, 0), (0, -1))[i]
        c = (8 - 1.5 * ux + 0.5 * abs(uy), 8 - 1.5 * uy + 0.5 * abs(ux))
        _, mouth = urn(cv, c, TAU * i / 4, 11, 4.6, P.clay)
        cv.part(line=False)
        for d, lag, r in ((0.5, 0, 0.56), (0.5, 1, 0.56), (1.5, 1, 0.56), (1.5, 3, 0.56)):  # its powder, left behind by the turn
            cv.tdisc((mouth[0] + d * ux + lag * uy, mouth[1] + d * uy - lag * ux), r, P.brine, flat=T[0 if lag else 1])
        out.append(finish(cv))
    return out


def filet_sable():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        top, fat = 14 - (10, 12, 13, 11)[i], (2.6, 2.4, 2.3, 2.5)[i]  # the longer, the thinner
        wave = (0, 1, 0, -1)[i]  # its tail sways
        cv.part()
        for tone, r, dy, y0 in ((2, fat, 0, 0), (0, fat, -1.3, 0), (3, fat - 1.2, -1.2, 5)):  # a thread, then the drop it ends in
            m = GLOW if tone == 3 else SAND
            cv.tchain([(8.5 + wave, top + 0.5 + y0), (8.5, 6.5 + y0 / 4), (8.5, 8.8), (8.5, 14 - fat + dy)], [0.56, 0.2 + 0.4 * r, 0.8 * r, r],
                      m, flat=T[tone if m is SAND else 2], clip=cv.mat >= 0 if dy else None)
        dot(cv, 7, 10, GLOW, 1)
        dot(cv, 8, 6 - i % 4 // 2, SAND, 1, decal=True)
        dot(cv, 9, 10 - i, SAND, 2, decal=True)
        cv.part(line=False)
        for k, x in enumerate((5, 11, 12)):
            dot(cv, x, 1 + (7 + 3 * k - 2 * i) % 8, P.flare, 1)
        out.append(aim(finish(cv), False))
    return out


CLIPS = [("note_sel", note_sel), ("motte_lourde", motte_lourde), ("jet_sable", jet_sable), ("bouffee", bouffee),
         ("petale_gypse", petale_gypse), ("jarre", jarre), ("filet_sable", filet_sable)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "sables"
    for name, fn in CLIPS:
        sh.add(name, fn(), fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Sables creux.")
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
    for other in ("projectiles", "outremonde_projectiles", "outremonde_projectiles_conduits"):  # the game looks there first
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
