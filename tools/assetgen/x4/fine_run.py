#!/usr/bin/env python3
"""Runs a generator of tools/assetgen/characters (raster.Canvas + sheet.Sheet) at ×K, writing under --out only.

    python3 tools/assetgen/x4/fine_run.py --scale 4 --out DIR module[:function] [args ...]
    python3 tools/assetgen/x4/fine_run.py --scale 1 --out DIR module[:function]   # the ×1, to compare with assets/

The drawing is the generator's own, made K times finer (raster.Canvas.SCALE / SS, sheet.Sheet.SCALE, docs/ASSET_SPEC.md
§ 22); `sheet.ASSETS` points at DIR, so nothing under assets/ is touched (the JSON written there is the ×1 one: the
grid, pivots and boxes never change). The per-pixel helpers are replaced by x4/fine_ops.py (coordinates in original
pixels, drawn at the fine size). A generator that writes pixels by index itself needs its own fix: compare each
frame with the ×1 (reduced) before proposing it."""
import argparse
import importlib
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
GEN = os.path.dirname(HERE)
sys.path[:0] = [HERE, os.path.join(GEN, "characters"), GEN, os.path.join(GEN, "environment")]

def setup(k, ss, out):
    import raster
    import sheet
    raster.Canvas.SCALE, raster.Canvas.SS, sheet.Sheet.SCALE = k, ss, k
    orig = os.path.join(os.path.dirname(GEN.rstrip(os.sep).rsplit(os.sep, 1)[0]), "assets")
    for m in list(sys.modules.values()):  # every module that took sheet.ASSETS by value
        if m is not None and isinstance(getattr(m, "ASSETS", None), str) and os.path.abspath(m.ASSETS) == orig:
            m.ASSETS = os.path.abspath(out)
    if k > 1:
        import fine_ops
        fine_ops.install(k)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=4)
    ap.add_argument("--ss", type=int, default=2)
    ap.add_argument("--out", required=True)
    ap.add_argument("target")
    ap.add_argument("args", nargs="*")
    a = ap.parse_args()
    if a.scale > 1:
        import src_fix
        src_fix.install([r"boss_.*", r"bosses_.*", r"gigaboss_kit", r"drakonys_.*"],
                        [os.path.join(GEN, "characters")])
    import raster  # noqa: F401
    import sheet  # noqa: F401
    setup(a.scale, a.ss if a.scale > 1 else 1, a.out)
    mod, _, fn = a.target.partition(":")
    m = importlib.import_module(mod)
    setup(a.scale, a.ss if a.scale > 1 else 1, a.out)  # again: the modules the import brought in
    getattr(m, fn or "build")(*a.args)


if __name__ == "__main__":
    main()
