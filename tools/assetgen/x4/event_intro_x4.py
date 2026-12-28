#!/usr/bin/env python3
"""The events' introductions (tools/assetgen/event_intro.py, assets/ui/events/*.png) at ×K, under --out only.

    python3 tools/assetgen/x4/event_intro_x4.py --scale 4 --out DIR

event_intro.py paints each picture at 2 × 512 and reduces it to its size (256 …). Here it paints at 2·K/… so that the
×K file is still reduced from twice its own size (S = 2K: every length, blur and spark follows S), saved at K times
the size. The moon's crater noise keeps its 64 × 64 cells (the same random draws, the same craters)."""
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
    src = open(os.path.join(GEN, "event_intro.py"), encoding="utf-8").read()
    reps = [("S = 2  # supersampling", "S = 2 * %d  # supersampling" % a.scale),
            ("rng.random((n // 16, n // 16))", "rng.random((64, 64))"),
            ("    img = img.resize(size, Image.LANCZOS)", "    size = (size[0] * %d, size[1] * %d)\n    img = img.resize(size, Image.LANCZOS)" % (a.scale, a.scale)),
            ('if __name__ == "__main__":', 'if __name__ == "__x4__":')]
    for x, y in reps:
        assert src.count(x) == 1, x
        src = src.replace(x, y)
    m = types.ModuleType("event_intro_x4src")
    m.__file__ = os.path.join(GEN, "event_intro.py")
    exec(compile(src, m.__file__, "exec"), m.__dict__)
    m.OUT = os.path.abspath(a.out)
    os.makedirs(m.OUT, exist_ok=True)
    for f in (m.star, m.shooting_star, m.firework, m.coin, m.moon, m.corona, m.comet, m.boss, m.shockwave):
        f()


if __name__ == "__main__":
    main()
