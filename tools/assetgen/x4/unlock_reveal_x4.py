#!/usr/bin/env python3
"""The openings' textures (tools/assetgen/unlock_reveal.py: ui/reveal/*.png, ui/map/portal_*.png) at ×K, under --out.

    python3 tools/assetgen/x4/unlock_reveal_x4.py --scale 4 --out DIR    # DIR/reveal/…, DIR/map/…

The same painting at S = 2K (every length, bevel and blur follows S; the dust puff, painted at 512 and blurred by 6,
at 512K and 6K), saved at K times the size; the same random draws (the dust's balls and noise)."""
import argparse
import os
import sys
import types

sys.dont_write_bytecode = True
GEN = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=4)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    k = a.scale
    src = open(os.path.join(GEN, "unlock_reveal.py"), encoding="utf-8").read()
    reps = [("S = 2  # supersampling", "S = 2 * %d  # supersampling" % k),
            ('    path = os.path.join(ROOT, "assets", "ui", rel)', '    path = os.path.join(OUT, rel)\n    size = (size[0] * %d, size[1] * %d)' % (k, k)),
            ("    n = 512\n    y, x = np.mgrid", "    n = 512 * %d\n    y, x = np.mgrid" % k),
            ("GaussianBlur(6)", "GaussianBlur(6 * %d)" % k),
            ('if __name__ == "__main__":', 'if __name__ == "__x4__":')]
    for x, y in reps:
        assert src.count(x) == 1, x
        src = src.replace(x, y)
    m = types.ModuleType("unlock_reveal_x4src")
    m.__file__ = os.path.join(GEN, "unlock_reveal.py")
    m.OUT = os.path.abspath(a.out)
    exec(compile(src, m.__file__, "exec"), m.__dict__)
    for f in (m.rays, m.frame, m.plate, m.portal_ring, m.portal_dust):
        f()


if __name__ == "__main__":
    main()
