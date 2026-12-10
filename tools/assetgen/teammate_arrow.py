#!/usr/bin/env python3
"""2.131: the arrows toward the teammates out of view (co-op and raids, docs/COOP.md « Les flèches
vers les coéquipiers »), drawn on the screen border, turned toward the teammate and tinted in its
colour by the game (game/gameplay/TeamArrows.cpp).

One sheet, assets/ui/teammate_arrow.png: three cells of 128 px in a row, deterministic (no
randomness; drawn four times larger with Pillow's ImageDraw, averaged down by numpy, premultiplied):

* cell 0, a teammate in play: a beacon (a disc with a point toward the teammate) in light grey, so
  the game's tint gives it the teammate's colour; a dark outline (dark under any tint), a soft glow,
  a light rim and, in its disc, a dark well with a ring and a dot (the same whichever way it turns).
* cell 1, a teammate down (its soul waits to be revived): the same beacon, ghostly (its body half
  see-through, a bright rim, no glow) with an empty dark well where the game draws cell 2.
* cell 2, the revival's cross, white with a dark outline, as large as the well of cell 1: drawn
  upright (never turned) over it, in the same square, never tinted.

The disc's centre is the cell's centre (the game turns the arrow around it and draws the cross
there); the point reaches the right edge.

    python3 tools/assetgen/teammate_arrow.py           # writes the sheet
    python3 tools/assetgen/teammate_arrow.py --check   # 0: the file on disk is the generator's

`--check` renders the sheet twice (the same pixels) and compares them with the file on disk
(tests/test_team_arrows.cpp runs it)."""
import io
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
PNG = os.path.join(REPO, "assets", "ui", "teammate_arrow.png")
CELL = 128
S = 4  # supersampling
BIG = CELL * S
OUTLINE = (10, 12, 28)
R = 31.0        # the disc's radius (final pixels)
TIP = 121.0     # the point's x (final pixels), on the axis y = 64


def beacon(d, grow, fill):
    """The beacon's silhouette (disc and point) on a BIG canvas, `grow` final pixels wider."""
    c = CELL / 2.0
    r = R + grow
    tip = TIP + grow * 1.6
    dist = tip - c
    th = math.acos(min(1.0, r / dist))  # the tangents from the point to the disc
    pts = [(tip, c)]
    steps = 48
    for k in range(steps + 1):  # around the disc's back, from one tangent to the other
        a = th + (2.0 * math.pi - 2.0 * th) * k / steps
        pts.append((c + r * math.cos(a), c + r * math.sin(a)))
    d.polygon([(x * S, y * S) for x, y in pts], fill=fill)


def layer(draw_fn):
    img = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    draw_fn(ImageDraw.Draw(img))
    return img


def disc(d, r, fill, cx=CELL / 2.0, cy=CELL / 2.0):
    d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], fill=fill)


def ring(d, r, width, fill):
    c = CELL / 2.0
    d.ellipse([(c - r) * S, (c - r) * S, (c + r) * S, (c + r) * S], outline=fill, width=int(width * S))


def shaded(img, top, bottom):
    """A light from above: the body's grey from `top` to `bottom` (its alpha kept)."""
    a = np.asarray(img).astype(np.float32)
    ramp = np.linspace(top, bottom, BIG, dtype=np.float32)[:, None]
    for ch in range(3):
        a[..., ch] = np.where(a[..., 3] > 0, ramp, a[..., ch])
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def reduce(img):
    arr = np.asarray(img).astype(np.float32) / 255.0
    rgb, al = arr[..., :3] * arr[..., 3:4], arr[..., 3:4]
    rgb = rgb.reshape(CELL, S, CELL, S, 3).mean(axis=(1, 3))
    al = al.reshape(CELL, S, CELL, S, 1).mean(axis=(1, 3))
    rgb = np.where(al > 1e-6, rgb / np.maximum(al, 1e-6), 0.0)
    return np.clip(np.round(np.concatenate([rgb, al], axis=-1) * 255.0), 0, 255).astype(np.uint8)


def ally():
    glow = layer(lambda d: beacon(d, 7.0, (255, 255, 255, 150))).filter(ImageFilter.GaussianBlur(5 * S))
    out = Image.alpha_composite(Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0)), glow)
    out = Image.alpha_composite(out, layer(lambda d: beacon(d, 3.2, OUTLINE + (255,))))
    body = shaded(layer(lambda d: beacon(d, 0.0, (255, 255, 255, 255))), 255, 196)
    out = Image.alpha_composite(out, body)
    # A light rim along the upper edge: the body a little smaller, darker, over a white one.
    inner = shaded(layer(lambda d: beacon(d, -3.0, (255, 255, 255, 255))), 232, 178)
    out = Image.alpha_composite(out, inner)
    # The well: dark, a ring and a dot (the same whichever way the arrow turns).
    out = Image.alpha_composite(out, layer(lambda d: disc(d, 16.5, OUTLINE + (255,))))
    out = Image.alpha_composite(out, layer(lambda d: disc(d, 14.0, (70, 72, 84, 255))))
    out = Image.alpha_composite(out, layer(lambda d: ring(d, 10.5, 3.0, (250, 250, 250, 255))))
    out = Image.alpha_composite(out, layer(lambda d: disc(d, 4.6, (255, 255, 255, 255))))
    return reduce(out)


def soul():
    out = Image.alpha_composite(Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0)), layer(lambda d: beacon(d, 3.2, OUTLINE + (255,))))
    # The rim bright and whole, the body inside half see-through (a ghost of the other).
    out = Image.alpha_composite(out, layer(lambda d: beacon(d, 0.0, (255, 255, 255, 255))))
    hollow = layer(lambda d: beacon(d, -4.5, (0, 0, 0, 255)))
    a = np.asarray(out).astype(np.float32)
    h = np.asarray(hollow).astype(np.float32)[..., 3] / 255.0
    a[..., 3] *= 1.0 - 0.62 * h  # the body: 38 % of the rim's opacity
    a[..., :3] = a[..., :3] * (1.0 - 0.18 * h[..., None])
    out = Image.fromarray(np.clip(np.round(a), 0, 255).astype(np.uint8), "RGBA")
    # Its empty well (the cross, cell 2, is drawn over it upright).
    out = Image.alpha_composite(out, layer(lambda d: disc(d, 22.0, OUTLINE + (255,))))
    out = Image.alpha_composite(out, layer(lambda d: disc(d, 19.5, (54, 56, 70, 235))))
    return reduce(out)


def cross():
    def plus(d, arm, half, fill):
        c = CELL / 2.0
        d.rectangle([(c - half) * S, (c - arm) * S, (c + half) * S, (c + arm) * S], fill=fill)
        d.rectangle([(c - arm) * S, (c - half) * S, (c + arm) * S, (c + half) * S], fill=fill)
    out = Image.alpha_composite(Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0)), layer(lambda d: plus(d, 17.0, 6.4, OUTLINE + (255,))))
    body = shaded(layer(lambda d: plus(d, 14.4, 3.8, (255, 255, 255, 255))), 255, 214)
    return reduce(Image.alpha_composite(out, body))


def render():
    sheet = np.zeros((CELL, CELL * 3, 4), np.uint8)
    for i, cell in enumerate((ally(), soul(), cross())):
        sheet[:, i * CELL:(i + 1) * CELL] = cell
    buf = io.BytesIO()
    Image.fromarray(sheet, "RGBA").save(buf, format="PNG", optimize=False)
    return buf.getvalue(), sheet


def main():
    png, sheet = render()
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        _, sheet2 = render()
        if not np.array_equal(sheet, sheet2):
            print("teammate_arrow: not deterministic")
            return 1
        try:
            disk = np.asarray(Image.open(PNG).convert("RGBA"))
        except OSError as e:
            print("teammate_arrow: %s" % e)
            return 1
        if disk.shape != sheet.shape or not np.array_equal(disk, sheet):
            print("teammate_arrow: the file on disk is not the generator's (run it)")
            return 1
        print("teammate_arrow: ok")
        return 0
    os.makedirs(os.path.dirname(PNG), exist_ok=True)
    with open(PNG, "wb") as f:
        f.write(png)
    print("wrote assets/ui/teammate_arrow.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())
