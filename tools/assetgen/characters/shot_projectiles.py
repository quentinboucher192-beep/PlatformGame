#!/usr/bin/env python3
"""Projectiles à comportement (docs/ENEMY_FORMAT.md § 3.2): rows appended to sprites/projectiles/projectiles.png
(16x16, pivot [8, 8], 4-frame loops, drawn travelling right), after Singularis's rows (boss_d_projectiles.py).
Made here, deterministic (no randomness at all).

  grenade          a round iron grenade, a cap and a red light that blinks (frames 0-1 lit)
  mine             a flat dome on its base (its bottom 5 px under the middle: it lies on the ground), spikes, a light
  shard_small      a small crystal splinter (the fragments of a split)
  blade_boomerang  a curved two-armed blade, turning (the game spins it too)
  sticky_glob      a blob of green goo that wobbles, two drips
  wave_orb         a blue orb with ripples running round it
  comet            a white-hot head, a tail of blue fire
  bubble           a soap bubble (see-through), its shine, a soft wobble (Nova pops it)

Run from the repository root:
    python3 tools/assetgen/characters/generate.py projectiles   # writes the whole projectile sheet
    python3 tools/assetgen/characters/shot_projectiles.py --check
`--check` renders these rows twice (the same bytes) and compares them with the rows of the sheet on disk, and
checks that animations/projectiles.json names them where they are.
"""
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

from common.palette import hex_rgba  # noqa: E402
from raster import Canvas, Mat, put  # noqa: E402

W = H = 16
TAU = 2 * math.pi
Hx = hex_rgba

IRON = Mat([Hx('#9aa8b8'), Hx('#5f6e80'), Hx('#3a4656'), Hx('#232b38')], outline=Hx('#0b0f1e'), name="sp_iron",
           thresholds=[0.82, 0.58, 0.34])
OLIVE = Mat([Hx('#9fb86a'), Hx('#6d8a42'), Hx('#4a6230'), Hx('#2d3d1e')], outline=Hx('#0b0f1e'), name="sp_olive",
            thresholds=[0.82, 0.58, 0.34])
RED = Mat([Hx('#ffe0d0'), Hx('#ff4d4d'), Hx('#b01e2a')], emissive=True, outline=None, name="sp_red", thresholds=[0.8, 0.45])
DIMRED = Mat([Hx('#7a2430'), Hx('#4a1620')], outline=None, name="sp_dimred", thresholds=[0.5])
CRYSTAL = Mat([Hx('#ffffff'), Hx('#d8f4ff'), Hx('#8fd0f0'), Hx('#4f8fc0')], emissive=True, outline=Hx('#14203a'),
              name="sp_crystal", thresholds=[0.84, 0.6, 0.36])
STEEL = Mat([Hx('#ffffff'), Hx('#d8e2ec'), Hx('#98a8bc'), Hx('#5e6c82')], outline=Hx('#0b0f1e'), name="sp_steel",
            thresholds=[0.84, 0.6, 0.36])
GRIP = Mat([Hx('#ff9a5a'), Hx('#c85a2a'), Hx('#7a3418')], outline=Hx('#0b0f1e'), name="sp_grip", thresholds=[0.7, 0.4])
GOO = Mat([Hx('#e4ffb0'), Hx('#9dff3a'), Hx('#4fbf26'), Hx('#2f7a1a')], outline=Hx('#123a0a'), name="sp_goo",
          thresholds=[0.84, 0.6, 0.36])
ORB = Mat([Hx('#ffffff'), Hx('#a8e8ff'), Hx('#4ab0ff'), Hx('#2060c8')], emissive=True, outline=Hx('#0c1c48'),
          name="sp_orb", thresholds=[0.84, 0.6, 0.36])
RIPPLE = Mat([Hx('#c8f4ff'), Hx('#6cc8ff')], emissive=True, outline=None, name="sp_ripple", thresholds=[0.5])
HEAD = Mat([Hx('#ffffff'), Hx('#fff6d8'), Hx('#ffe08a')], emissive=True, outline=None, name="sp_head", thresholds=[0.7, 0.4])
TAIL = Mat([Hx('#e6f6ff'), Hx('#8fd8ff'), Hx('#4a9cff'), Hx('#3050c8')], emissive=True, outline=None, name="sp_tail",
           thresholds=[0.8, 0.6, 0.35])
FILM = Mat([Hx('#f0fcff', 235), Hx('#a8e4ff', 120), Hx('#7ac8ff', 50)], outline=Hx('#3f7cb8', 210), name="sp_film",
           thresholds=[0.84, 0.62])
SHINE = Mat([Hx('#ffffff', 235)], outline=None, name="sp_shine")


def grenade():
    """Round, a cap on top and its light: lit on frames 0 and 1."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        cv.part()
        cv.disc((8.0, 9.0), 4.6, OLIVE)
        cv.part()
        cv.rect(6, 3, 10, 5, IRON)
        cv.part(line=False)
        cv.line((5.0, 8.0), (11.0, 8.0), IRON, inten=0.3, decal=True)  # its band
        cv.line((5.0, 11.0), (11.0, 11.0), IRON, inten=0.3, decal=True)
        cv.part(line=False)
        if i < 2:
            cv.disc((8.0, 3.5), 1.6, RED)
        else:
            cv.disc((8.0, 3.5), 1.2, DIMRED)
        out.append(cv.render())
    return out


def mine():
    """A dome on a flat base, its bottom at y 13 (it lies there), spikes, a light lit on frames 0 and 1."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        cv.part()
        cv.rect(2, 11, 14, 14, IRON)
        cv.part()
        cv.ellipse((8.0, 11.0), 5.2, 4.2, OLIVE)
        cv.erase(cv.py > 11.5)
        cv.part()
        cv.rect(2, 11, 14, 14, IRON)
        for x in (3.5, 12.5):
            cv.part()
            cv.capsule((x, 10.0), (x + (x - 8.0) * 0.25, 7.5), 0.8, 0.4, IRON, flat=0.75)
        cv.part()
        cv.capsule((8.0, 7.0), (8.0, 4.5), 0.8, 0.4, IRON, flat=0.75)
        cv.part(line=False)
        if i < 2:
            cv.disc((8.0, 9.0), 1.5, RED)
        else:
            cv.disc((8.0, 9.0), 1.1, DIMRED)
        out.append(cv.render())
    return out


def shard_small():
    """A splinter of crystal pointing right, glinting."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        cv.part()
        tw = 1.0 + 0.2 * math.sin(TAU * i / 4)
        cv.poly([(13.0, 8.0), (8.0, 8.0 - 2.4 * tw), (4.0, 8.0), (8.0, 8.0 + 2.0 * tw)], CRYSTAL, bevel=1.0, base=0.66)
        img = cv.render()
        if i % 2 == 0:
            put(img, 10, 7, Hx('#ffffff'))
        else:
            put(img, 7, 8, Hx('#ffffff'))
        out.append(img)
    return out


def blade_boomerang():
    """Two curved arms of steel round a grip, turning a quarter turn over the loop."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        rot = TAU * i / 16
        for arm in (0.0, math.pi * 0.62):
            a0 = rot + arm
            pts = []
            for k in range(5):
                t = k / 4.0
                ang = a0 + 0.55 * t
                r = 1.5 + 5.6 * t
                pts.append((8.0 + math.cos(ang) * r, 8.0 + math.sin(ang) * r))
            cv.part()
            cv.chain(pts, [1.9, 1.8, 1.5, 1.1, 0.5], STEEL)
        cv.part()
        cv.disc((8.0, 8.0), 1.7, GRIP)
        out.append(cv.render())
    return out


def sticky_glob():
    """A blob of goo that wobbles, two drips under it."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        s = math.sin(TAU * i / 4)
        cv.part()
        cv.ellipse((8.5, 7.5), 5.0 + 0.5 * s, 4.2 - 0.4 * s, GOO)
        cv.part()
        cv.capsule((6.0, 10.0), (5.8, 12.2 + 0.6 * (i % 2)), 1.2, 0.8, GOO)
        cv.part()
        cv.capsule((10.5, 10.5), (10.6, 13.0 - 0.6 * (i % 2)), 1.0, 0.7, GOO)
        cv.part(line=False)
        cv.disc((7.0, 6.0), 1.1, GOO, flat=1.0, decal=True)
        out.append(cv.render())
    return out


def wave_orb():
    """A blue orb, a ripple running round it."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        cv.part()
        cv.disc((8.0, 8.0), 4.4, ORB)
        cv.part(line=False)
        cv.disc((7.0, 7.0), 1.4, ORB, flat=1.0, decal=True)
        cv.part(line=False)
        for k in range(3):
            a = TAU * i / 4 + TAU * k / 3
            cv.px_set(8.0 + math.cos(a) * 6.2, 8.0 + math.sin(a) * 6.2, RIPPLE, inten=0.9)
            cv.px_set(8.0 + math.cos(a + 0.3) * 6.2, 8.0 + math.sin(a + 0.3) * 6.2, RIPPLE, inten=0.3)
        out.append(cv.render(outline=False))
    return out


def comet():
    """A white-hot head and a flickering tail of blue fire behind it (to the left)."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        cv.part(line=False)
        for k, (r0, ln, inten) in enumerate(((3.6, 10.0, 0.3), (2.6, 8.0, 0.55), (1.5, 6.0, 0.8))):
            wob = 0.6 * math.sin(TAU * i / 4 + k * 1.3)
            cv.capsule((11.0, 8.0), (11.0 - ln - (i % 2), 8.0 + wob), r0, 0.5, TAIL, flat=inten)
        cv.part(line=False)
        cv.disc((11.5, 8.0), 2.6, HEAD)
        out.append(cv.render(outline=False))
    return out


def bubble():
    """A see-through bubble, its shine, a soft wobble."""
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        s = math.sin(TAU * i / 4)
        rx, ry = 5.6 + 0.3 * s, 5.6 - 0.3 * s
        d = np.sqrt(((cv.px - 8.0) / rx) ** 2 + ((cv.py - 8.0) / ry) ** 2)
        cv.part()
        cv.put(d <= 1.0, d, FILM)  # its film: bright at its rim, clear inside
        img = cv.render()
        for x, y in ((5, 5), (6, 5), (5, 6)):
            put(img, x, y, SHINE.ramp[0])
        put(img, 10, 11, SHINE.ramp[0])
        out.append(img)
    return out


CLIPS = [
    ("grenade", grenade, 8),
    ("mine", mine, 6),
    ("shard_small", shard_small, 14),
    ("blade_boomerang", blade_boomerang, 16),
    ("sticky_glob", sticky_glob, 8),
    ("wave_orb", wave_orb, 12),
    ("comet", comet, 14),
    ("bubble", bubble, 6),
]
NAMES = [c for c, _, _ in CLIPS]


def add_rows(sheet):
    for name, fn, fps in CLIPS:
        sheet.add(name, fn(), fps=fps, loop=True)


def frames():
    return [(name, fn()) for name, fn, _ in CLIPS]


def check():
    """Two renders give the same pixels, and the sheet on disk holds them where its JSON says."""
    from PIL import Image

    errs = []
    a, b = frames(), frames()
    for (n, fa), (_, fb) in zip(a, b):
        if any((x != y).any() for x, y in zip(fa, fb)):
            errs.append("%s: two renders differ (not deterministic)" % n)
    repo = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
    meta = json.load(open(os.path.join(repo, "assets", "animations", "projectiles.json"), encoding="utf-8"))
    sheet = np.array(Image.open(os.path.join(repo, "assets", "sprites", "projectiles", "projectiles.png")).convert("RGBA"))
    for name, fr in a:
        clip = meta.get("clips", {}).get(name)
        if not clip:
            errs.append("%s: not in animations/projectiles.json (python3 tools/assetgen/characters/generate.py projectiles)" % name)
            continue
        if clip.get("count") != len(fr):
            errs.append("%s: %s frames in the JSON, %d drawn" % (name, clip.get("count"), len(fr)))
        y = clip["row"] * H
        for k, f in enumerate(fr):
            disk = sheet[y:y + H, k * W:(k + 1) * W]
            if disk.shape != f.shape or (disk != f).any():
                errs.append("%s: frame %d is not the generator's output (regenerate)" % (name, k))
                break
    return errs


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        e = check()
        print("\n".join(e) or "OK")
        sys.exit(1 if e else 0)
    print(__doc__)
