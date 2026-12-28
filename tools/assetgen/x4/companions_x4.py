#!/usr/bin/env python3
"""The companions' sheets (characters/companion_art.py) at ×K: the same distance fields sampled K times finer.

    python3 tools/assetgen/x4/companions_x4.py --scale 4 --out DIR   # DIR/sprites/companions/companion_*.png

companion_art.py draws each frame from distance fields over a 160 × 160 grid; here the grid holds K × K samples per
original pixel (same coordinates, same shapes, lengths and outline widths in original pixels) and the default
anti-aliasing edge of `cover` is one fine pixel instead of one original pixel. Nothing under assets/ is written."""
import argparse
import os
import sys
import types

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
CHARS = os.path.join(os.path.dirname(HERE), "characters")
sys.path[:0] = [CHARS, os.path.dirname(HERE)]

import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402


def load(k):
    src = open(os.path.join(CHARS, "companion_art.py"), encoding="utf-8").read()
    reps = [("X, Y = W.grid(F, F)", "FK = F * %d\nX, Y = ((np.mgrid[0:FK, 0:FK].astype(np.float64) + 0.5) / %d)[::-1]" % (k, k)),
            ("def cover(sd, soft=1.0):", "def cover(sd, soft=1.0 / %d):" % k)]
    for a, b in reps:
        assert src.count(a) == 1, a
        src = src.replace(a, b)
    n = src.count("np.zeros((F, F")
    src = src.replace("np.zeros((F, F", "np.zeros((FK, FK")
    assert n >= 4, n
    m = types.ModuleType("companion_art")
    m.__file__ = os.path.join(CHARS, "companion_art.py")
    sys.modules["companion_art"] = m
    exec(compile(src, m.__file__, "exec"), m.__dict__)
    return m


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=4)
    ap.add_argument("--out", required=True)
    ap.add_argument("only", nargs="*")
    a = ap.parse_args()
    CA = load(a.scale)
    import gigaboss_kit as kit
    for name, fw, fh, pivot, folder, clips, columns in CA.sheets():
        if a.only and name not in a.only:
            continue
        img, _meta = kit.pack(clips, fw * a.scale, fh * a.scale, columns)
        p = os.path.join(a.out, folder, name + ".png")
        os.makedirs(os.path.dirname(p), exist_ok=True)
        Image.fromarray(img, "RGBA").save(p, optimize=True)
        print(p, img.shape[1], img.shape[0])


if __name__ == "__main__":
    main()
