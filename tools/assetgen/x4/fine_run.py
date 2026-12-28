#!/usr/bin/env python3
"""Runs a generator of tools/assetgen/characters (raster.Canvas + sheet.Sheet) at ×K, writing under --out only.

    python3 tools/assetgen/x4/fine_run.py --scale 4 --out DIR module[:function] [args ...]
    python3 tools/assetgen/x4/fine_run.py --scale 1 --out DIR module[:function]   # the ×1, to compare with assets/

The drawing is the generator's own, made K times finer (raster.Canvas.SCALE / SS, sheet.Sheet.SCALE, docs/ASSET_SPEC.md
§ 22); `sheet.ASSETS` points at DIR, so nothing under assets/ is touched (the JSON written there is the ×1 one: the
grid, pivots and boxes never change). The per-pixel touches of effects.put / effects.sparkle are drawn at the fine
size (a soft dot of one original pixel). A generator that writes pixels by index must be checked (x4/check.py)."""
import argparse
import importlib
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
GEN = os.path.dirname(HERE)
sys.path[:0] = [os.path.join(GEN, "characters"), GEN, os.path.join(GEN, "environment")]

import numpy as np  # noqa: E402


def soft_put(k):
    """raster.put at ×k: the original pixel (x, y) as a k × k block whose corners are rounded (no hard square)."""
    yy, xx = np.mgrid[0:k, 0:k]
    d = np.hypot(xx + 0.5 - k / 2, yy + 0.5 - k / 2) / (k / 2)
    cov = np.clip((1.25 - d) / 0.35, 0, 1)

    def put(img, x, y, c):
        x, y = int(x), int(y)
        if not (0 <= y * k < img.shape[0] and 0 <= x * k < img.shape[1]):
            return
        blk = img[y * k:(y + 1) * k, x * k:(x + 1) * k].astype(np.float32)
        c = np.asarray(c, np.float32)
        if c.shape[0] == 3:
            c = np.append(c, 255)
        a = cov[:blk.shape[0], :blk.shape[1], None] * (c[3] / 255)
        out = blk.copy()
        ab = blk[..., 3:4] / 255
        oa = a + ab * (1 - a)
        rgb = (c[:3] * a + blk[..., :3] * ab * (1 - a)) / np.maximum(oa, 1e-6)
        out[..., :3] = rgb
        out[..., 3:4] = oa * 255
        img[y * k:(y + 1) * k, x * k:(x + 1) * k] = np.round(out).astype(np.uint8)
    return put


def setup(k, ss, out):
    import raster
    import sheet
    raster.Canvas.SCALE, raster.Canvas.SS, sheet.Sheet.SCALE = k, ss, k
    sheet.ASSETS = os.path.abspath(out)
    if k > 1:
        p = soft_put(k)
        raster.put = p
        for name in list(sys.modules):
            m = sys.modules[name]
            if m is not None and getattr(m, "put", None) is not None and getattr(m.put, "__module__", "") == "raster":
                m.put = p


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=4)
    ap.add_argument("--ss", type=int, default=2)
    ap.add_argument("--out", required=True)
    ap.add_argument("target")
    ap.add_argument("args", nargs="*")
    a = ap.parse_args()
    import raster  # noqa: F401
    import sheet  # noqa: F401
    setup(a.scale, a.ss if a.scale > 1 else 1, a.out)
    mod, _, fn = a.target.partition(":")
    m = importlib.import_module(mod)
    setup(a.scale, a.ss if a.scale > 1 else 1, a.out)  # again: the modules the import brought in
    getattr(m, fn or "build")(*a.args)


if __name__ == "__main__":
    main()
