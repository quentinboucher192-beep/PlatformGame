#!/usr/bin/env python3
"""Outremonde, les Lacs du dessous: the region's six shots, a sheet of their own beside those of the four other regions
(outremonde_projectiles.py, _conduits.py, _sables.py, _forge.py: delivered, never touched again). Same format: 16x16, pivot
[8, 8], 4-frame loops, drawn travelling right (the game turns them along their flight), with the bestiary's kit
(characters/outremonde_common.py). Each has a warm heart, a BEAN off its centre (a round one in the middle is an eye).

  bulle_fond      a bubble of the deep, hollow, the dark water seen through it; it swells wide, then high.
  larme_blanche   a heavy tear of calcite, its hard point behind; it stretches, loses a grain, flattens.
  bulle_berceuse  a bladder of milk, big and soft, that sags then puffs up.
  perle_caverne   a cave pearl, hard and round, that rolls: its warm spot goes over the front, its growth lines opposite.
  embrun_pale     a streak of foam, level, a long thread and a short one trailing from it, two warm drops far behind.
  lait_de_lune    a clot of moonmilk, thick, the only heart nearly all white, that thins into its own trail.

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_lacs.py
                              assets/sprites/projectiles/outremonde_projectiles_lacs.png
                              and assets/animations/outremonde_projectiles_lacs.json
        --assets DIR          the same two files under DIR instead of assets/
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_lacs.png, 4 times finer (or 2)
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
from outremonde_common import PAL, PI, TAU, T, Canvas, TCanvas, finish, math, np  # noqa: E402

P = PAL["lacs"]
NAME = "outremonde_projectiles_lacs"
GLOW, AIR = P.solid(P.flare), P.solid(P.water)  # the lights and the water, with the region's outline


def egg(cv, x, y, w, h, m, tone, **kw):
    """An ellipse that fills the box of pixels (x, y, w, h)."""
    return cv.tellipse((x + w / 2, y + h / 2), w / 2, h / 2, m, flat=T[tone], **kw)


def drop(cv, x0, c, x1, y, r, m, tone, s=1.0, up=False):
    """A soft body of one contour, lying along y (standing, `up`: along x): thickest at `c` (r on either side), round up to x1, thinning
    to x0; s 1: a drop with hollow flanks, 0: an egg, between: a pear. `y` may be an array: a body that leans."""
    a, b = (cv.py, cv.px) if up else (cv.px, cv.py)
    u = np.clip(np.where(a < c, (a - c) / (c - x0), (a - c) / (x1 - c)), -1, 1)
    egg_ = np.sqrt(1 - u * u)
    half = r * np.where(u < 0, (1 - s) * egg_ + s * (1 + np.cos(PI * u)) / 2, egg_)
    end = np.clip(a - x0, 0, 0.55)
    half = np.where(u < 0, np.maximum(half, np.sqrt(end * (1.1 - end))), half)  # its thin end: one pixel, rounded at xK
    return cv.put((abs(b - y) <= half) & (abs(u) < 1), T[tone], m)


def bean(cv, x, y, r=1.4, low=2):
    """The warm heart: its large pouch at the pixel corner (x, y), its small one below and behind (`low`: their tone, coral), its light above."""
    big = cv.tdisc((x, y), r, GLOW, flat=T[low], decal=True)
    cv.tellipse((x - r + 0.1, y + r - 0.1), 1.05, 1.05, GLOW, flat=T[low], decal=True)
    d = 0.5 * (r == 2)
    cv.tdisc((x + d, y - d), 1.05 + d, GLOW, flat=T[1], decal=True, clip=big)


def lit(cv, mask, m, under=1):
    """The light from above: its first row clear, its last `under` rows in the shade."""
    cv.put(mask & ~om._moved(mask, 0, 1, cv), T[0], m)
    cv.put(mask & ~om._moved(mask, 0, -under, cv), T[3], m)


def bulle_fond():
    out = []
    for i in range(4):
        x, y, w, h = ((3, 3, 10, 10), (2, 4, 12, 8), (3, 3, 10, 10), (4, 2, 8, 12))[i]
        cv = TCanvas(W, H)
        cv.part()
        body = egg(cv, x, y, w, h, AIR, 0)
        cv.put(body & (cv.py > y + 0.7 * h), T[1], AIR)
        egg(cv, x + 1, y + 1, w - 2, h - 2, AIR, 3, decal=True)
        bean(cv, 10 - (i == 3), 9 - (i == 1))
        gx, gy = ((5, 5), (4, 6), (6, 5), (6, 4))[i]
        dot(cv, gx, gy, GLOW, 1, decal=True)
        dot(cv, gx + 1, gy - 1, GLOW, 0, decal=True)
        img = finish(cv)
        img[(img[..., :3] == P.water.ramp[3][:3]).all(-1), 3] = 153  # the water behind, seen through it
        out.append(img)
    return out


def larme_blanche():
    out = []
    for i in range(4):
        x0, c, x1, y, r = ((2, 9.5, 13, 8.5, 3.5), (2, 10, 14, 8.5, 2.6), (2, 9.5, 13, 8.5, 3.5), (3.5, 9.7, 13, 8, 4.4))[i]
        cv = TCanvas(W, H)
        cv.part()
        body = drop(cv, x0, c, x1, y, r, P.tuf, 2)
        cv.tellipse((c - 1, y - 0.75 * r), 4.6, 0.95 * r, P.tuf, flat=T[1], clip=body)  # what the light reaches
        cv.tdisc((c - 0.5, y + 0.15 * r), 0.8, P.tuf, flat=T[2])  # its edge, gnawed
        lit(cv, body & (cv.px > 5), P.tuf)
        ring = abs(np.hypot((cv.px - c - 0.5) / 3.5, (cv.py - y) / (r + 0.3)) - 1) < 0.15
        cv.put(body & ring & (cv.px < c), T[3], P.tuf)  # a ring of its growth, round as it is
        bean(cv, x1 - 2, 9 - (i == 1))
        if i == 2:
            cv.part()
            dot(cv, 2, 5, P.tuf, 0)
        out.append(finish(cv))
    return out


def bulle_berceuse():
    out = []
    for i in range(4):
        top, foot, r, lean = ((3, 13, 6, 0.1), (5, 14, 6, 0.15), (3, 13, 6, -0.1), (2, 13, 5.5, 0))[i]
        cv = TCanvas(W, H)
        cv.part()
        x = 8 - (i == 3) / 2 + lean * (cv.py - foot + 4)  # a full bag: narrow above, all its weight below
        body = drop(cv, top, foot - 4, foot, x, r, P.flesh, 1, s=0.08, up=True)
        cv.put(body & ~om._moved(body, 0, -3, cv), T[2], P.flesh)
        lit(cv, body, P.flesh)
        bean(cv, 10, foot - 4 - (i == 3), 2)
        dot(cv, (5, 5, 7, 5)[i], top + 2, GLOW, 0, decal=True)
        out.append(finish(cv))
    return out


def perle_caverne():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        a = (-PI / 4, 0, PI / 4, -PI / 2)[i]
        cv.part()
        body = egg(cv, 3, 3, 10, 10, P.nacre, 2)
        cv.tellipse((6.5, 5), 6, 4.4, P.nacre, flat=T[1], clip=body)  # what the light reaches
        lit(cv, body, P.nacre)
        turn = (np.arctan2(cv.py - 8, cv.px - 8) - a - PI) % TAU  # a growth line, the same five pixels at every angle; never below, level: it would smile
        cv.put(body & (abs(np.hypot(cv.px - 8, cv.py - 8) - 2.75) < 0.5) & (turn > 0.15) & (turn < 1.87), T[3], P.nacre, decal=True)
        c = om._snap((8 + 2.9 * math.cos(a), 8 + 2.9 * math.sin(a)), 2)
        bean(cv, *c)
        out.append(finish(cv))
    return out


def embrun_pale():
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        tip, back = (13, 14, 13, 12)[i], i == 2
        cv.part()
        body = drop(cv, 6, tip - 3.5, tip, 8.5, 2.5, P.flesh, 1)
        # two threads that trail from it, level (aslant they are fins, and it a fish), never alike (it would be a rocket)
        body = body | cv.tcapsule((5.5, 6.5), (tip - 3.5, 6.5), 0.35, 0.6, P.flesh, flat=T[1])
        body = body | cv.tcapsule((8, 10.5), (tip - 3.5, 10.5), 0.35, 0.55, P.flesh, flat=T[2])
        cv.put(body & ~om._moved(body, 0, 1, cv), T[0], P.flesh)
        cv.tchain([(8.5, 8.5), (tip - 2.7, 8.5), (tip - 1.5, 8.5)], [0.4, 1.4, 0.56], GLOW, flat=T[1], decal=True)
        cv.part()
        dot(cv, 3 - back, 3, GLOW, 2)
        dot(cv, 5 - back, 12, GLOW, 2)
        out.append(finish(cv))
    return out


def lait_de_lune():
    out = []
    for i in range(4):
        x0, c, r = ((2, 9.4, 4.8), (2, 9.6, 3.9), (3, 9.4, 4.8), (3, 10, 5.5))[i]
        cv = TCanvas(W, H)
        cv.part()
        body = drop(cv, x0, c, 14, 8.5, r, P.nacre, 1)
        cv.put(body & (cv.px < 7 + 1.2 * np.sin(2.1 * cv.py + i)), T[2], P.nacre)  # its trail: the same paste, duller, no seam
        cv.put(body & ~om._moved(body, 0, -2, cv), T[2], P.nacre)
        lit(cv, body & (cv.px > 5), P.nacre)
        bean(cv, 11, 8, 2, low=1)
        dot(cv, 9, 6, GLOW, 2, decal=True)
        out.append(finish(cv))
    return out


CLIPS = [("bulle_fond", bulle_fond), ("larme_blanche", larme_blanche), ("bulle_berceuse", bulle_berceuse),
         ("perle_caverne", perle_caverne), ("embrun_pale", embrun_pale), ("lait_de_lune", lait_de_lune)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [8, 8])
    sh.region = "lacs"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Lacs du dessous.")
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
                  "outremonde_projectiles_forge"):  # the game looks there first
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
