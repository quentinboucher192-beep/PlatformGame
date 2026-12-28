#!/usr/bin/env python3
"""×K version of the raids' seals (assets/sprites/fx/raid_mark_seals.png, tools/assetgen/characters/raid_marks.py):
the same drawings at K times the size, the same frames at the same places.

raid_marks draws them resolution-free (shapes painted with PIL at 4 times the size then reduced, fields over a grid of
pixel centres), in pixels of the original: here its grid gives each fine pixel the point of the original it covers,
its painted masks are drawn K times larger, its soft halos keep their width in pixels of the original, and its arrays
are K times larger. The 16 levels a channel stay.

  python3 tools/assetgen/x4/raid_seals_x4.py --scale 4 --out DIR
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
CHARS = os.path.join(ROOT, "tools", "assetgen", "characters")
for p in (CHARS, os.path.dirname(CHARS)):
    if p not in sys.path:
        sys.path.insert(0, p)
sys.dont_write_bytecode = True

import json  # noqa: E402
import types  # noqa: E402

import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402

SRC = os.path.join(CHARS, "raid_marks.py")


def load(k):
    src = open(SRC, encoding="utf-8").read()
    n = src.count("out = np.zeros((SEAL, SEAL, 4))")
    assert n == 2, n
    src = src.replace("out = np.zeros((SEAL, SEAL, 4))", "out = np.zeros((SEAL * _K, SEAL * _K, 4))")
    mod = types.ModuleType("raid_marks_x%d" % k)
    mod.__file__ = SRC
    exec(compile(src, SRC, "exec"), mod.__dict__)
    orig_drawn, orig_soft = mod.drawn, mod.soft

    def grid(w, h):
        ys, xs = np.mgrid[0:h * k, 0:w * k].astype(np.float64)
        return (xs + 0.5) / k, (ys + 0.5) / k

    def drawn(w, h, paint, ss=4, blur=0.0):
        return orig_drawn(w * k, h * k, lambda d, s: paint(d, s * k), ss, blur * k)

    def soft(mask, radius):
        return orig_soft(mask, radius * k)

    mod.grid, mod.drawn, mod.soft, mod._K = grid, drawn, soft, k
    return mod


def seals(M):
    s = [("ring", M.seal_ring(), {"fps": 1}), ("fill", M.seal_fill(), {"fps": 1, "loop": False})]
    s += [(g, M.glyph(g), {"fps": 1}) for g in M.GLYPHS]
    s += [("carapace", M.carapace(), {"fps": 6}), ("dial", M.dial(), {"fps": 1}), ("hand_m", M.hand(True), {"fps": 1}),
          ("hand_h", M.hand(False), {"fps": 1}), ("portal", M.portal(), {"fps": 10}), ("portal_shut", M.portal_shut(), {"fps": 1}),
          ("lever_off", M.lever(False), {"fps": 1}), ("lever_on", M.lever(True), {"fps": 1}), ("panel", M.panel(), {"fps": 1})]
    return s


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    M = load(a.scale)
    img, meta = M.kit.pack(seals(M), M.SEAL * a.scale, M.SEAL * a.scale, 24)
    ref = json.load(open(os.path.join(ROOT, "assets", "animations", "raid_mark_seals.json"), encoding="utf-8"))
    for clip, m in meta.items():  # the same places as the original's
        r = ref["clips"][clip]
        assert (m["row"], m["count"], m.get("start", 0)) == (r["row"], r["count"], r.get("start", 0)), clip
    p = os.path.join(a.out, "sprites", "fx", "raid_mark_seals.png")
    os.makedirs(os.path.dirname(p), exist_ok=True)
    Image.fromarray(img, "RGBA").save(p, optimize=True)
    print(p)


if __name__ == "__main__":
    main()
