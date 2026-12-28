#!/usr/bin/env python3
"""The raids' arena entries (characters/arena_art.py: sprites/fx/arena_entry_<gigaboss>.png) at ×K, under --out.

    python3 tools/assetgen/x4/arena_x4.py --scale 4 --out DIR [gigaboss …]

arena_art.py draws each image from fields over the 320 × 180 screen (pixel centres XS, YS). Here the same fields are
sampled K × SS times per original pixel (same coordinates, same noise grids), reduced by SS (anti-aliased edges), and
written in 8 bits (the ×1's 16 levels a channel are its pixel-art look; at ×K the steps are smooth). What the ×1
places on whole pixels stays on whole original pixels: the forge's sparks (a soft dot of one pixel), the frost's drips
and the hourglass's glints (picked by pixel centre). Nothing under assets/ is written."""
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

SS = 2


def load(k):
    r = k * SS
    src = open(os.path.join(CHARS, "arena_art.py"), encoding="utf-8").read()
    reps = [
        ("XS, YS = grid(W, H)",
         "R_ = %d\nXS, YS = ((np.mgrid[0:H * R_, 0:W * R_].astype(np.float64) + 0.5) / R_)[::-1]\nPX, PY = np.floor(XS) + 0.5, np.floor(YS) + 0.5" % r),
        ("    xs, ys = grid(w, h)\n    fx, fy", "    xs, ys = (XS, YS) if (w, h) == (W, H) else grid(w, h)\n    fx, fy"),
        ("img = np.zeros((H, W, 4), np.float64)", "img = np.zeros(XS.shape + (4,), np.float64)"),
        ("np.broadcast_to(rgb, (H, W, 3))", "np.broadcast_to(rgb, XS.shape + (3,))"),
        ("np.ones((H, W))", "np.ones(XS.shape)"),
        ("spr = np.zeros((H, W))", "spr = np.zeros(XS.shape)"),
        ("                spr[iy, ix] = 1.0\n                if iy + 1 < H:\n                    spr[iy + 1, ix] = 0.6",
         "                spr = np.maximum(spr, np.clip((0.62 - np.hypot(XS - ix - 0.5, YS - iy - 0.5)) / 0.15, 0, 1))\n"
         "                if iy + 1 < H:\n                    spr = np.maximum(spr, 0.6 * np.clip((0.62 - np.hypot(XS - ix - 0.5, YS - iy - 1.5)) / 0.15, 0, 1))"),
        ("drip = (np.mod(XS * 7.3, 23.0) < 2.0)", "drip = (np.mod(PX * 7.3, 23.0) < 2.0)"),
        ("sparkle = (np.mod(XS * 13 + YS * 7, 37) < 1)",
         "sparkle = (np.mod(PX * 13 + PY * 7, 37) < 1) & (np.hypot(XS - PX, YS - PY) < 0.5)"),
        ('if __name__ == "__main__":', 'if __name__ == "__x4__":'),
    ]
    for a, b in reps:
        assert src.count(a) == 1, a
        src = src.replace(a, b)
    n = src.count("np.zeros((H, W, 4))")
    src = src.replace("np.zeros((H, W, 4))", "np.zeros(XS.shape + (4,))")
    assert n == 2, n
    m = types.ModuleType("arena_art_x4")
    m.__file__ = os.path.join(CHARS, "arena_art.py")
    exec(compile(src, m.__file__, "exec"), m.__dict__)
    # the image as the ×1 builds it (full, then quantize), without the 16 levels, reduced by SS
    def finish(img):
        h, w = img.shape[0] // SS, img.shape[1] // SS
        a = img[..., 3:4]
        pm = np.concatenate([img[..., :3] * a, a], axis=-1).reshape(h, SS, w, SS, 4).mean(axis=(1, 3))
        rgb = np.where(pm[..., 3:4] > 1e-6, pm[..., :3] / np.maximum(pm[..., 3:4], 1e-6), 0.0)
        out = np.clip(np.round(np.concatenate([rgb, pm[..., 3:4]], axis=-1) * 255.0), 0, 255).astype(np.uint8)
        out[out[..., 3] == 0] = 0
        return out
    m.quantize = finish
    return m


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=4)
    ap.add_argument("--out", required=True)
    ap.add_argument("only", nargs="*")
    a = ap.parse_args()
    m = load(a.scale)
    import gigaboss_kit as kit
    for boss in m.RAID:
        if a.only and boss not in a.only:
            continue
        clips = [("close", [m.motif(boss, "close", i) for i in range(m.CLOSE)], {"fps": m.CLOSE / 0.4, "loop": False}),
                 ("open", [m.motif(boss, "open", i) for i in range(m.OPEN)], {"fps": m.OPEN / 0.7, "loop": False})]
        img, _ = kit.pack(clips, m.W * a.scale, m.H * a.scale, max(m.CLOSE, m.OPEN))
        p = os.path.join(a.out, m.FOLDER, "arena_entry_%s.png" % boss)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        Image.fromarray(img, "RGBA").save(p, optimize=True)
        print(p, img.shape[1], img.shape[0], os.path.getsize(p))


if __name__ == "__main__":
    main()
