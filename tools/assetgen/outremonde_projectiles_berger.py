#!/usr/bin/env python3
"""Outremonde, la Mer de nuages (2.237): the shots of the Berger des lunes, a sheet of their own beside those of the other regions
(never touched). 32x32 frames (the great moon is 28 pixels across), pivot [16, 16], 4-frame loops (the game plays them at 14
frames a second and turns them along their flight), drawn travelling right with the Berger's colours
(characters/outremonde_berger_des_lunes.py). Nothing touches the border.

  agnelune     a little moon in its wool of cloud (about 12 px), rolling: a quarter turn each frame
  lune_pleine  the great slow moon (about 28 px): its craters, its pale halo that breathes
  eclat_lune   a splinter of moon (about 6 px) once a full moon has broken, spinning a quarter turn each frame
  etoile       a drop of star falling (about 8 px): a bright head, a trail behind it, a twinkle

Run from the repository root:

    python3 tools/assetgen/outremonde_projectiles_berger.py [--assets DIR]
                              DIR/sprites/projectiles/outremonde_projectiles_berger.png and its JSON (without --assets: into assets/)
        --scale 4 --out DIR   ONLY DIR/sprites/projectiles/outremonde_projectiles_berger.png, 4 times finer (or 2)
        --contact FILE.png    also an enlarged contact sheet on the region's background
"""
import argparse
import json
import math
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from outremonde_projectiles import FPS  # noqa: E402  (it adds characters/ to the path)
import outremonde_common as om  # noqa: E402
from outremonde_common import PI, TAU, T, Canvas, TCanvas, fade, finish, np, polar  # noqa: E402
from outremonde_berger_des_lunes import CLOUD, MIST, MOON, SILVER, STAR, VOID, full_moon, puff, star  # noqa: E402

NAME = "outremonde_projectiles_berger"
W = H = 32
MID = (16.0, 16.0)


def agnelune():
    """The flock thrown at Nova: wool round a little moon, rolling forward (clockwise) a quarter turn a frame."""
    out = []
    for i in range(4):
        cv = TCanvas(W, H, rot=TAU * i / 4, center=MID)
        cv.part()
        for k in range(7):
            a = TAU * k / 7 - PI / 2
            puff(cv, polar(MID, a, 4.0), 2.0, CLOUD, 2 if k in (0, 1, 6) else 3)
        cv.part()
        cv.tdisc(MID, 3.6, MOON, flat=T[0])
        cv.part(line=False)
        cv.tdisc((17.0, 17.0), 2.8, MOON, flat=T[2], decal=True)
        cv.tdisc((15.6, 15.6), 2.6, MOON, flat=T[0], decal=True)
        cv.tpx((15.0, 15.0), VOID, T[3], decal=True)
        cv.tpx((17.0, 15.0), VOID, T[3], decal=True)
        out.append(finish(cv, 1))
    return out


def lune_pleine():
    """The great moon: 25 pixels inside its outline and a halo of mist behind it that breathes; a glint goes round its rim."""
    out = []
    for i in range(4):
        k = 0.5 + 0.5 * math.cos(TAU * i / 4)
        glow = TCanvas(W, H)
        glow.part(line=False)
        glow.tdisc(MID, 14.2 + 0.8 * k, MIST, flat=T[3])
        glow.tdisc(MID, 13.4 + 0.6 * k, MIST, flat=T[2])
        cv = TCanvas(W, H)
        full_moon(cv, MID, 12.2, 1)
        cv.part(line=False)
        for a, r in ((-2.4, 0.9), (-2.0, 0.6)):
            cv.tdisc(polar(MID, a, 9.0), r * 2.0, MOON, flat=T[0], decal=True)
        q = polar(MID, -2.2 + TAU * i / 4, 10.6)
        cv.tpx((q[0] - 0.5, q[1] - 0.5), STAR, T[0], decal=True)
        out.append(om.over(fade(finish(glow, 1), 0.85), finish(cv, 1)))
    return out


def eclat_lune():
    """A splinter of the moon that broke: a pale sliver, its edge lit, spinning."""
    out = []
    for i in range(4):
        cv = TCanvas(W, H, rot=TAU * i / 4, center=MID)
        cv.part()
        pts = [(19.5, 15.5), (15.5, 13.0), (12.8, 16.5), (16.0, 18.6)]
        cv.tpoly(pts, MOON, flat=T[1])
        cv.part(line=False)
        cv.tpoly([(19.5, 15.5), (15.5, 13.0), (15.0, 15.0)], MOON, flat=T[0], decal=True)
        cv.tpoly([(12.8, 16.5), (16.0, 18.6), (15.5, 16.8)], MOON, flat=T[3], decal=True)
        out.append(finish(cv, 1))
    return out


def etoile():
    """A drop of star: a head of light travelling right, its trail behind, a twinkle that comes and goes."""
    out = []
    for i in range(4):
        cv = TCanvas(W, H)
        cv.part(line=False)
        cv.tcapsule((10.0, 16.0), (19.0, 16.0), 0.5, 1.6, STAR, flat=T[3])
        cv.tcapsule((13.5, 16.0), (19.5, 16.0), 0.4, 1.1, STAR, flat=T[1])
        cv.part()
        cv.tdisc((20.0, 16.0), 1.9, SILVER, flat=T[1])
        cv.part(line=False)
        cv.tdisc((20.0, 16.0), 1.2, STAR, flat=T[0])
        if i % 2 == 0:
            star(cv, (20.0, 16.0), 3 if i == 0 else 2, 0)
        else:
            for dx, dy in ((1, 1), (-1, -1), (1, -1), (-1, 1)):
                cv.tpx((20 + dx * 2, 16 + dy * 2), STAR, T[2])
        cv.tpx((12.0 - i, 14.0 + (i % 2) * 4), STAR, T[1])
        out.append(finish(cv, 1))
    return out


CLIPS = [("agnelune", agnelune), ("lune_pleine", lune_pleine), ("eclat_lune", eclat_lune), ("etoile", etoile)]


def sheet():
    sh = om.Sheet("sprites/projectiles/%s.png" % NAME, W, H, [16, 16])
    sh.region = "nuages"
    for name, fn in CLIPS:
        frames = fn()
        for i, f in enumerate(frames):  # an empty pixel all round, whatever the angle it is turned to
            if f[0, :, 3].any() or f[-1, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any():
                om.fail("%s frame %d touches its border" % (name, i))
        sh.add(name, frames, fps=FPS, loop=True)
    return sh


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the sheet of the shots of the Berger des lunes.")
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
                  "outremonde_projectiles_nuages"):  # the game looks there first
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
