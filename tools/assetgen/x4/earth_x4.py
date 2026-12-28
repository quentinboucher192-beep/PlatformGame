#!/usr/bin/env python3
"""×K versions of the online globe's Earth (assets/online/earth_day.png, earth_night.png; tools/globegen): the same
generators at K times the size.

tools/globegen draws them resolution-free: polygons and lines of the geographic data covered with supersampling,
blurs and noise in degrees on the sphere. Here they run with W, H K times larger; only the coasts' and borders' widths,
given in pixels, are K times wider (the same width on the globe). earth_day is written RGBA (opaque), as the site's
×K versions are.

It needs a copy of tools/globegen where `npm ci` and `node extract.js <copy>/build` have run (its downloaded data):

  python3 -I tools/assetgen/x4/earth_x4.py --globegen DIR --scale 4 --out DIR
"""
import argparse
import json
import os
import sys
from pathlib import Path


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--globegen", required=True)
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--out", required=True)
    ap.add_argument("--night-only", action="store_true", help="only earth_night.png (its land mask computed alone)")
    a = ap.parse_args()
    g = Path(a.globegen).resolve()
    sys.path.insert(0, str(g))
    import geo_raster as gr
    import earth_day
    import earth_night
    from PIL import Image

    k = a.scale
    for m in (earth_day, earth_night):
        m.W, m.H = m.W * k, m.H * k
    line_coverage = gr.line_coverage

    coverage = gr.coverage
    # The supersampling of the masks, in pixels of the original, is kept or exceeded with half the samples a fine pixel
    # (×4: 2 × 2 a fine pixel, 64 a pixel of the original instead of 16); at ×4 the original's would need over 4 GB a mask.
    def fewer(ss):
        return max(1, ss // 2) if k >= 4 else ss

    def wide(lines, W, H, width_px, ss=4, skip=None):
        return line_coverage(lines, W, H, width_px * k, ss=fewer(ss), skip=skip)

    gr.line_coverage = wide
    gr.coverage = lambda polys, W, H, ss=4: coverage(polys, W, H, ss=fewer(ss))
    # 32-bit fields (at ×4 the 64-bit ones need more than 14 GB): the generators' own arithmetic, half the memory
    import numpy as np
    for name in ("fbm", "sphere_xyz", "coverage", "sphere_blur", "line_coverage"):
        f = getattr(gr, name)
        setattr(gr, name, (lambda f: lambda *x, **kw: np.asarray(f(*x, **kw), np.float32))(f))
    # the cities' light: a splat per pixel, K² times more pixels: the same light per area (its thresholds are absolute)
    splat = earth_night._splat
    earth_night._splat = lambda lon, lat, w: splat(lon, lat, w * k * k)
    col = earth_day.col
    earth_day.col = lambda *rgb: col(*rgb).astype(np.float32)
    out = Path(a.out) / "online"
    out.mkdir(parents=True, exist_ok=True)
    geo = json.loads((g / "build" / "geo.json").read_text(encoding="utf-8"))
    def log(*x):
        print(*x, flush=True)

    if a.night_only:
        land = gr.coverage(geo["land"], earth_day.W, earth_day.H, ss=4)
    else:
        land = earth_day.build(geo, out, log)
    earth_night.build(g / "build" / "cities.f32", land, out, log)
    if k > 1 and not a.night_only:
        Image.open(out / "earth_day.png").convert("RGBA").save(out / "earth_day.png", optimize=True)
    for n in ("earth_night.png",) if a.night_only else ("earth_day.png", "earth_night.png"):
        print(out / n, Image.open(out / n).size)


if __name__ == "__main__":
    main()
