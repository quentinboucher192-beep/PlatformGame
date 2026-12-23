#!/usr/bin/env python3
"""Outremonde, la Forge noyée: the region's five shots, a sheet of their own beside those of the three other regions
(outremonde_projectiles.py, _conduits.py, _sables.py: delivered, never touched again). Same format: 16x16, pivot
[8, 8], 4-frame loops, drawn travelling right (the game turns them along their flight), with the bestiary's kit
(characters/outremonde_common.py). Each has the white heat of P.flare or of P.acid, and the black outline of the region.

  goutte_fonte   a drop of molten iron that stretches, lets a droplet go and flattens; its underside a deep red.
  etincelle_fer  a splinter of red-hot iron, four unequal points, flat, turned one way, flat, turned the other.
  larme_scorie   a tear of glassy slag, lying: its point behind, its belly ahead, breathing; a gleam slides back along it.
  creuset_plein  a small crucible, full, that tumbles a quarter turn a frame; green drops leave it.
  limaille       a pinch of filings: three flakes in a triangle that turns, open in the middle, the biggest ahead.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_forge.py
                              assets/sprites/projectiles/outremonde_projectiles_forge.png
                              and assets/animations/outremonde_projectiles_forge.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_forge.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS, H, W  # noqa: E402  (it adds characters/ to the path)
from outremonde_projectiles_sables import dot  # noqa: E402
import outremonde_common as om  # noqa: E402
from outremonde_common import PAL, PI, TAU, T, Canvas, TCanvas, crucible, finish, frame, math, np, polar  # noqa: E402

P = PAL["forge"]
NAME = "outremonde_projectiles_forge"
MELT, RED, DRIP = P.solid(P.flare), P.solid(P.ember), P.solid(P.acid)  # the lights, with the region's outline


def goutte_fonte():
    out = []
    for i in range(4):
        w, h = ((9, 8), (10, 7), (8, 8), (8, 9))[i]
        cv = TCanvas(W, H)
        c, wave = (14 - w / 2, 8 + 0.5 * (h % 2)), (0.5, 0, 0, 0)[i]
        cv.part()
        if i == 2:  # the end of its tail lets go
            cv.tdisc((3, 8), 1.0, MELT, flat=T[2])
        else:
            x, k = (2, 2, 0, 4.5)[i], (0.42, 0.42, 0, 0.28)[i] * h  # torn off at 2, it grows again from a point at 3
            tail = cv.tpoly([(x, c[1] + wave - 0.6), (c[0] - 0.2 * w, c[1] - k), (c[0] - 0.2 * w, c[1] + k), (x, c[1] + wave + 0.6)], RED, flat=T[2])
            cv.put(tail & ~om._moved(tail, 0, 1, cv), T[0], RED)
        cv.part(line=False)
        body = cv.tellipse(c, w / 2, h / 2, MELT, flat=T[1])
        cv.put(body & ~om._moved(body, 0, -2, cv), T[2], MELT)  # its underside: two rows, orange then red
        cv.put(body & ~om._moved(body, 0, -1, cv), T[3], MELT)
        x, y = om._px(c[0] + 1), om._px(c[1] - 1)  # its white heart, on whole pixels
        cv.tellipse((x, y - 0.5 * (h > 7)), 2.1, 1.35 if h > 7 else 1.2, MELT, flat=T[0], decal=True)
        out.append(finish(cv))
    return out


def etincelle_fer():
    out = []
    for i in range(4):
        cv = TCanvas(W, H, rot=(0, PI / 4, 0, -PI / 4)[i], center=(8.5, 8.5))
        o, k, odd = (8.5, 8.5), i == 2, i % 2  # k: a pixel shorter
        cv.part()
        for q, n, m in ((-1, 5, 3.0), (1, 4, 2.3), (2, 5, 3.3), (0, 5, 4.3)):  # up, down, behind, ahead (m: steps along a diagonal)
            cv.tcapsule(o, polar(o, q * PI / 2, m * 2 ** 0.5 if odd else n - k), 1.8 if odd else 1.5, 0.75 if odd else 0.5, MELT, flat=T[1])  # stouter aslant: its steps touch by a side
        core = cv.tellipse(o, 2.7, 2.2, MELT, flat=T[1])
        cv.put(core & ~om._moved(core, 0, -1, cv), T[3 - odd], MELT, decal=True)  # iron: its underside already darker
        t = 1.2 if odd else 1.7
        cv.tpoly([(4.4, 8.5), (7.5, 8.5 - t), (9.5, 8.5 - t), (13 - k, 8.5), (9.5, 8.5 + t), (7.5, 8.5 + t)], MELT, flat=T[0], decal=True)
        cv.part()
        for x, y in ((), ((2, 7), (3, 10)), (), ((2, 9), (3, 6)))[i]:  # two grains left behind
            cv.disc((x + 0.5, y + 0.5), 0.56, MELT, flat=T[2])
        out.append(finish(cv))
    return out


def larme_scorie():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        tip = 8.5 + (0, -1, 0, 1)[i]
        cv.part()
        x, r = (10.4, 10.9, 10.4, 9.9)[i], (3.5, 3.0, 3.5, 4.0)[i]  # its belly breathes, its front always in place
        body = cv.tchain([(2.5, tip), (5, 8.5 + (tip - 8.5) / 2), (8, 8.5), (x, 8.5)], [0.56, 1.1, 2.4, r], P.slag, flat=T[2])
        cv.put(body & (cv.py < 8), T[1], P.slag)  # its upper half, lit
        cv.put(body & (cv.px + cv.py < 13.5), T[1], P.slag)  # its point, too thin for an edge and a shadow: one tone
        cv.put(body & ~om._moved(body, 0, 1, cv) & (cv.px > 5) & (cv.px < 12), T[0], P.slag)
        cv.put(body & ~om._moved(body, 0, -1, cv) & (cv.px > 5), T[3], P.slag)
        cv.put(body & ~om._moved(body, -1, 0, cv) & (cv.px > 12), T[2], RED)  # the front of its belly still red
        cv.tcapsule((9.5 - i, 6.5), (11.5 - i, 6.5), 0.5, 0.5, P.acid, flat=T[1], decal=True)
        if i == 2:  # a splinter of glass leaves it
            cv.part()
            dot(cv, 3, 5, P.slag, 1)
        out.append(finish(cv))
    return out


def creuset_plein():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        ang = i * PI / 2
        at = frame((8 - (0, 1, 0, -1)[i], 8), ang)  # lying, it leaves room for what it loses
        mask, _, _ = crucible(cv, at(0, -3.5), 12, 8.5, P.iron, ang=ang, foot=0.4, fill=1, heat=0.3, belly=2, pits=0)
        if i == 2:  # upside down, the light still comes from below: the red goes under its lip
            cv.put(mask & ~om._moved(mask, 0, -1, cv) & (abs(cv.px - 8) < 4.5), T[2], RED, decal=True)
        cv.part()
        for x, y in ((), ((13, 5), (13, 9)), (), ((2, 10), (2, 6)))[i]:
            dot(cv, x, y, DRIP, 2)
        out.append(finish(cv))
    return out


def limaille():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        # a third of a turn closes the loop: the size of a flake follows its place (small, middling, big), the biggest always ahead
        flakes = []
        for k in range(3):
            a = TAU * ((i - 1.5) / 12 + k / 3)
            s = 1.25 + 1.1 * max(0.0, math.cos(a))
            flakes.append((om._snap(polar((7.5, 8), a, 4.6), 2 if s > 2.2 else 3), a if math.cos(a) > 0 else 0, s))  # a small one behind keeps its four points
        cv.part()
        for (a, _, _), (b, _, _) in zip(flakes, flakes[1:] + flakes[:1]):
            cv.tline(a, b, RED, T[2])
            cv.tline(om.lerp2(a, b, 0.45), om.lerp2(a, b, 0.55), RED, T[3])  # half cold in the middle
        for c, a, s in flakes:
            cv.part()
            cv.tpoly([polar(c, a + q * PI / 2, s) for q in range(4)], MELT, flat=T[1])
            om._dot(cv, c, 1.0 if s > 2.2 else 0.5, MELT, 0, decal=True)
        out.append(finish(cv))
    return out


CLIPS = [("goutte_fonte", goutte_fonte), ("etincelle_fer", etincelle_fer), ("larme_scorie", larme_scorie),
         ("creuset_plein", creuset_plein), ("limaille", limaille)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "forge"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Forge noyée.")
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
    for other in ("projectiles", "outremonde_projectiles", "outremonde_projectiles_conduits", "outremonde_projectiles_sables"):  # the game looks there first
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
