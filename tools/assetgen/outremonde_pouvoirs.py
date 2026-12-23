#!/usr/bin/env python3
"""L'Outremonde, its powers (docs/OUTREMONDE_POUVOIRS.md): the frame of a power Nova carries, in the tab « Pouvoirs » of
the pause.

* assets/ui/outremonde_pouvoirs.png: one row, 8 frames of 32 x 32 — a gold ring with four corners, a glint crossing it.
  It does not float (a frame going up and down around an icon would tremble).

    python3 tools/assetgen/outremonde_pouvoirs.py                        the x1 sheet of the repository
    python3 tools/assetgen/outremonde_pouvoirs.py --scale 4 --out DIR    the x4 version (never under assets/)

The shapes, the outline and the sheet are those of outremonde_objets.py: the same hand.
"""

import argparse
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import outremonde_objets as om  # noqa: E402

WORN = ('<rect x="1.5" y="1.5" width="21" height="21" rx="4" fill="none" stroke="C1" stroke-width="2"/>'
        '<path d="M1 6V3.5A2.5 2.5 0 0 1 3.5 1H6M18 1h2.5A2.5 2.5 0 0 1 23 3.500V6M23 18v2.500A2.500 2.500 0 0 1 20.500 23H18'
        'M6 23H3.500A2.500 2.500 0 0 1 1 20.500V18" fill="none" stroke="C2" stroke-width="1.4"/>')
ROWS = [("porte", WORN, "#f2c36b", "#ffe9b8")]


def frames(svg, c1, c2):
    """The 8 frames of a frame: still, a glint crosses it."""
    big = om.ICON * om.SS
    base = om.outlined(om.draw_shape(svg, c1, c2, big), om.SS)
    alpha = base.getchannel("A")
    out = []
    for f in range(om.FRAMES):
        t = f / om.FRAMES
        glint = Image.new("L", (big, big), 0)
        gx = -0.5 * big + 2.0 * big * t
        ImageDraw.Draw(glint).polygon([(gx, 0), (gx + big * 0.22, 0), (gx + big * 0.22 - big * 0.5, big), (gx - big * 0.5, big)], fill=200)
        glint = ImageChops.multiply(glint.filter(ImageFilter.GaussianBlur(om.SS * 1.2)), alpha)
        lit = Image.alpha_composite(base, Image.merge("RGBA", (Image.new("L", (big, big), 255),) * 3 + (glint,)))
        cell = Image.new("RGBA", (om.CELL * om.SS, om.CELL * om.SS), (0, 0, 0, 0))
        off = (om.CELL - om.ICON) * om.SS // 2
        cell.alpha_composite(lit, (off, off))
        out.append(cell.resize((om.CELL * om.K, om.CELL * om.K), Image.LANCZOS))
    return out


def main():
    ap = argparse.ArgumentParser(description="Outremonde: the frame of a power carried.")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes: OUT/ui/outremonde_pouvoirs.png")
    a = ap.parse_args()
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out:
        out = os.path.realpath(a.out)
        if (out + os.sep).startswith(os.path.realpath(om.ASSETS) + os.sep):
            sys.exit("--out must not be under assets/: no xK image in the repository")
        om.K, om.ASSETS = a.scale, out
    om.save(om.sheet([frames(svg, c1, c2) for _, svg, c1, c2 in ROWS]), "ui", "outremonde_pouvoirs.png")


if __name__ == "__main__":
    main()
