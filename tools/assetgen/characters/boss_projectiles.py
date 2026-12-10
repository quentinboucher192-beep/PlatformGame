#!/usr/bin/env python3
"""2.128: the shots of the Phénix and the Liche, drawn by hand until then (game/gameplay/GameRenderer.cpp):
rows appended to sprites/projectiles/projectiles.png (16x16, pivot [8, 8], 4-frame loops, drawn travelling
right), after the shots with behaviours (shot_projectiles.py).

  feather   a feather of light: a white quill, two vanes, its tip white-hot. Pale (the game tints it with the
            light of the Phénix's phase).
  soul      a soul in torment: a pale head of soul fire, two hollow eyes, a wavering tail behind it. Pale
            (tinted with the soul fire of the Liche's phase).
  bone      a bone, ivory, its two knobs (the game spins it); not tinted.

Deterministic (no randomness).  Run from the repository root:
    python3 tools/assetgen/characters/generate.py projectiles   # writes the whole projectile sheet
    python3 tools/assetgen/characters/boss_projectiles.py --check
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
from raster import Canvas, Mat  # noqa: E402

W = H = 16
Hx = hex_rgba

VANE = Mat([Hx('#ffffff'), Hx('#f2f2f2'), Hx('#d6d6d6'), Hx('#ababab')], emissive=True, outline=Hx('#5a5a5a'), name="bp_vane",
           thresholds=[0.84, 0.6, 0.36])
QUILL = Mat([Hx('#ffffff')], emissive=True, outline=None, name="bp_quill")
SOUL = Mat([Hx('#ffffff'), Hx('#eeeeee'), Hx('#cccccc'), Hx('#9e9e9e')], emissive=True, outline=Hx('#6a6a6a'), name="bp_soul",
           thresholds=[0.82, 0.6, 0.36])
TAIL = Mat([Hx('#d8d8d8', 220), Hx('#b4b4b4', 170), Hx('#909090', 120)], emissive=True, outline=None, name="bp_tail",
           thresholds=[0.66, 0.36])
EYE = Mat([Hx('#141828')], outline=None, name="bp_eye")
BONE = Mat([Hx('#f4ecd6'), Hx('#e2d6b8'), Hx('#c4b490'), Hx('#8e7e62')], outline=Hx('#2a2018'), name="bp_bone",
           thresholds=[0.8, 0.58, 0.34])


def feather():
    """A feather pointing +x: a pointed vane (brighter by its quill, darker at its rim), a few barbs
    slanting back, a white quill running its length; it flutters (its rim moves a pixel)."""
    out = []
    for i in range(4):
        sway = [0.0, 0.5, 0.0, -0.5][i]
        cv = Canvas(W, H)
        cv.part()
        cv.poly([(1.0, 8.0), (3.5, 5.0 + sway), (9.0, 4.6 + sway * 0.5), (13.0, 6.2), (15.6, 8.0), (13.0, 9.6), (9.0, 11.0 - sway * 0.5),
                 (3.5, 11.0 - sway)], VANE, shade="bevel", bevel=1.4, base=0.5)
        cv.part(line=False)
        cv.ellipse((9.0, 8.0), 5.0, 1.4, VANE, flat=0.95, decal=True)
        for x in (5.0, 8.0, 11.0):
            cv.line((x - 1.0, 6.0), (x, 7.0), VANE, 0.25, decal=True)
            cv.line((x - 1.0, 10.0), (x, 9.0), VANE, 0.25, decal=True)
        cv.line((1.0, 8.0), (15.0, 8.0), QUILL, 1.0)
        out.append(cv.render())
    return out


def soul():
    out = []
    for i in range(4):
        ph = i * math.pi / 2.0
        cv = Canvas(W, H)
        cv.part(line=False)
        pts = [(10.0, 8.0)] + [(10.0 - 2.2 * k, 8.0 + math.sin(ph + k * 1.1) * (0.4 + 0.45 * k)) for k in range(1, 5)]
        cv.chain(pts, [3.6, 3.0, 2.2, 1.4, 0.7], TAIL, flat=0.5)
        cv.part()
        cv.disc((10.5, 8.0), 3.6, SOUL)
        cv.part(line=False)
        cv.px_set(11, 7, EYE, 0.2, decal=True)
        cv.px_set(11, 9, EYE, 0.2, decal=True)
        cv.px_set(12, 7, EYE, 0.2, decal=True)
        cv.px_set(12, 9, EYE, 0.2, decal=True)
        out.append(cv.render())
    return out


def bone():
    out = []
    for i in range(4):
        cv = Canvas(W, H)
        a = i * math.pi / 4.0
        c, s = math.cos(a), math.sin(a)

        def p(u, v):
            return (8.0 + u * c - v * s, 8.0 + u * s + v * c)
        cv.part()
        cv.capsule(p(-4.0, 0.0), p(4.0, 0.0), 1.2, 1.2, BONE)
        for u in (-5.0, 5.0):
            cv.part(line=False)
            cv.disc(p(u, -1.2), 1.4, BONE)
            cv.disc(p(u, 1.2), 1.4, BONE)
        out.append(cv.render())
    return out


CLIPS = [
    ("feather", feather, 12),
    ("soul", soul, 10),
    ("bone", bone, 12),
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
            got = sheet[y:y + H, k * W:(k + 1) * W]
            if got.shape != f.shape or not np.array_equal(got, f):
                errs.append("%s: frame %d differs from the sheet on disk" % (name, k))
    return errs


if __name__ == "__main__":
    if "--check" in sys.argv[1:]:
        e = check()
        for m in e:
            print("ERROR:", m)
        print("boss_projectiles: %s" % ("OK" if not e else "%d problem(s)" % len(e)))
        sys.exit(1 if e else 0)
