#!/usr/bin/env python3
"""×K render of the decor atlas of Asterion (tools/assetgen/environment/decor_asterion.py), the same drawing finer.

decor_asterion.py draws each sprite from fields over its pixels (masks, distances to curves, radial glows) in
original pixels. Here its source runs with a fine grid: the fields are sampled K times per original pixel (the
coordinates stay in original pixels, so every shape keeps its place and size), the helpers it imports work at the
fine size (masks, shading and its blur, outlines K samples wide, a painted pixel a round dot), and the few lines that
cut the images in original pixels (slices, single rows) are rewritten below. The sprites are laid out at K times
their place in the ×1 atlas (assets/sprites/decor/asterion_decor.json), which stays the description.

Run: python3 tools/assetgen/x4/decor_asterion_x4.py --scale 4 --out DIR  (writes DIR/sprites/decor/asterion_decor.png)
"""
import argparse
import json
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ENV = os.path.join(os.path.dirname(HERE), "environment")
ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), "assets")
sys.path.insert(0, ENV)
sys.path.insert(0, HERE)

import helpers  # noqa: E402

K = 4

# Lines that cut an image in original pixels: (old, new), each found exactly once. _S(a, b): the fine slice of the
# original rows/columns a..b; _P(a): the fine rows/columns of the original row/column a.
PATCHES = [
    ("    h, w = alpha.shape\n    img = new(w, h)\n    img[..., :3] = col(c)[:3]\n    img[..., 3] = dither_alpha(alpha)",
     "    h, w = alpha.shape[0] // _K, alpha.shape[1] // _K\n    img = new(w, h)\n    img[..., :3] = col(c)[:3]\n"
     "    img[..., 3] = dither_alpha(alpha)"),
    ("    h, w = alpha.shape\n    img = new(w, h)\n    img[..., :3] = col(c)[:3]\n    img[..., 3] = (np.clip",
     "    h, w = alpha.shape[0] // _K, alpha.shape[1] // _K\n    img = new(w, h)\n    img[..., :3] = col(c)[:3]\n"
     "    img[..., 3] = (np.clip"),
    ("    cord[:, 9:19] = True", "    cord[:, _S(9, 19)] = True"),
    ("            img[y:y + 2, 10:18] = col(\"#8a4a6a\")", "            img[_S(y, y + 2), _S(10, 18)] = col(\"#8a4a6a\")"),
    ("    img[(yy == 27) & ellipse_mask", "    img[(_ix(yy) == 27) & ellipse_mask"),
    ("        row = m & (yy == y)", "        row = m & (_ix(yy) == y)"),
    ("        hl = m & (np.mgrid[0:h, 0:w][1] == 5)\n        img[hl & (np.roll(m, 2, axis=0))]",
     "        hl = m & (_ix(np.mgrid[0:h, 0:w][1]) == 5)\n        img[hl & (np.roll(m, 2 * _K, axis=0))]"),
    ("    base[2:h - 2, 2:w - 2] = col(\"#1e2c46\", 226)\n    base[2:h - 2, 2] = col(\"#7aa0dc\", 150)\n"
     "    base[2, 2:w - 2] = col(\"#7aa0dc\", 150)\n    base[2:h - 2, w - 3] = col(\"#0e1626\", 230)\n"
     "    base[h - 3, 2:w - 2] = col(\"#0e1626\", 230)",
     "    base[_S(2, h - 2), _S(2, w - 2)] = col(\"#1e2c46\", 226)\n    base[_S(2, h - 2), _P(2)] = col(\"#7aa0dc\", 150)\n"
     "    base[_P(2), _S(2, w - 2)] = col(\"#7aa0dc\", 150)\n    base[_S(2, h - 2), _P(w - 3)] = col(\"#0e1626\", 230)\n"
     "    base[_P(h - 3), _S(2, w - 2)] = col(\"#0e1626\", 230)"),
    ("        base[y:y + 2, 5:w - 5] = col(\"#506ea0\", 200)", "        base[_S(y, y + 2), _S(5, w - 5)] = col(\"#506ea0\", 200)"),
    ("    base[14:h - 14, w // 2] = col(\"#141e32\", 220)", "    base[_S(14, h - 14), _P(w // 2)] = col(\"#141e32\", 220)"),
    ("        base[y, 8:w // 2 - 3] = col(\"#2c3e60\", 230)", "        base[_P(y), _S(8, w // 2 - 3)] = col(\"#2c3e60\", 230)"),
    ("        img[30:33, w - 12:w - 8] = col(on)", "        img[_S(30, 33), _S(w - 12, w - 8)] = col(on)"),
    ("    h, w = img.shape[:2]\n    d, _ = path_field(w, h, pts)", "    h, w = img.shape[0] // _K, img.shape[1] // _K\n    d, _ = path_field(w, h, pts)"),
    ("        img[int(y):h, int(x)] = col(\"#a08264\", 200)\n        img[h - 3:h, int(x) - 1:int(x) + 2] = col(\"#5a4634\")",
     "        img[_S(int(y), h), _P(int(x))] = col(\"#a08264\", 200)\n        img[_S(h - 3, h), _S(int(x) - 1, int(x) + 2)] = col(\"#5a4634\")"),
    ("        img[4:h - 4, x - 1:x + 1] = col(\"#5a3020\")\n    img[0:4, :] = col(\"#3a2a26\")\n    img[1, :] = col(\"#6a564c\")\n"
     "    img[h - 4:h, :] = col(\"#3a2a26\")\n    img[h - 4, :] = col(\"#e08a50\")",
     "        img[_S(4, h - 4), _S(x - 1, x + 1)] = col(\"#5a3020\")\n    img[_S(0, 4), :] = col(\"#3a2a26\")\n"
     "    img[_P(1), :] = col(\"#6a564c\")\n    img[_S(h - 4, h), :] = col(\"#3a2a26\")\n    img[_P(h - 4), :] = col(\"#e08a50\")"),
    ("    img[0:3, 0:w] = col(\"#a8641e\")\n    img[0, 0:w] = col(\"#ffd27a\")",
     "    img[_S(0, 3), _S(0, w)] = col(\"#a8641e\")\n    img[_P(0), _S(0, w)] = col(\"#ffd27a\")"),
]
RX = [
    (r"np\.mgrid\[0:h, 0:w\]", "_MG(h, w)"),
    (r"np\.(zeros|full)\(\(h, w\)", r"np.\1((_K * h, _K * w)"),
]


def _MG(h, w):
    """np.mgrid[0:h, 0:w] sampled K times per pixel: each sample's index-equivalent coordinate (an original pixel's
    samples spread around its index, their centre on its centre)."""
    yy, xx = np.mgrid[0:K * h, 0:K * w].astype(np.float64)
    return np.stack([(yy + 0.5) / K - 0.5, (xx + 0.5) / K - 0.5])


def _ix(v):
    """The original pixel index of a fine coordinate (from _MG)."""
    return np.floor(v + 0.5)


def _S(a, b):
    return slice(K * int(a), K * int(b))


def _P(a):
    return slice(K * int(a), K * (int(a) + 1))


def _grid(h, w):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float64)
    return (yy + 0.5) / K, (xx + 0.5) / K


def f_new(w, h, c=helpers.T):
    return helpers.new(K * int(w), K * int(h), c)


def f_poly_mask(w, h, pts):
    from PIL import Image, ImageDraw
    # supersampled polygon (PIL fills pixels whose centre is inside, like the ×1)
    S = 4
    m = Image.new("L", (K * S * int(w), K * S * int(h)), 0)
    ImageDraw.Draw(m).polygon([(p[0] * K * S, p[1] * K * S) for p in pts], fill=255)
    a = np.asarray(m, np.float32).reshape(K * int(h), S, K * int(w), S).mean(axis=(1, 3))
    return a > 127


def f_ellipse_mask(w, h, cx, cy, rx, ry):
    yy, xx = _grid(K * int(h), K * int(w))
    return ((xx - cx) / max(rx, 0.01)) ** 2 + ((yy - cy) / max(ry, 0.01)) ** 2 <= 1.0


def f_disc_mask(w, h, cx, cy, r):
    return f_ellipse_mask(w, h, cx, cy, r, r)


def f_put(img, x, y, c):
    import fine_ops
    fine_ops.paint_dot(img, int(x), int(y), helpers.col(c), K)


def f_paste(dst, src, ox, oy, wrap_x=False):
    return helpers.paste(dst, src, int(round(K * ox)), int(round(K * oy)), wrap_x=wrap_x)


def f_outline(img, c=None, diagonal=False, wrap_x=False):
    """The ×1 outline (one pixel in the transparent neighbours) K samples wide, round."""
    c = helpers.col(c if c is not None else helpers.P.OUTLINE)
    a = img[..., 3] > 0
    n = a.copy()
    r = K
    offs = [(dy, dx) for dy in range(-r, r + 1) for dx in range(-r, r + 1) if dx * dx + dy * dy <= r * r + (r if diagonal else 0)]
    h, w = a.shape
    for dy, dx in offs:
        s = np.zeros_like(a)
        ys, yd = (slice(0, h - dy), slice(dy, h)) if dy >= 0 else (slice(-dy, h), slice(0, h + dy))
        xs, xd = (slice(0, w - dx), slice(dx, w)) if dx >= 0 else (slice(-dx, w), slice(0, w + dx))
        s[yd, xd] = a[ys, xs]
        n |= s
    out = img.copy()
    out[n & ~a] = c
    return out


def f_shade_mask(mask, ramp, sigma=2.0, ambient=0.45, contrast=0.6, light=(-0.75, -0.66), extra=None,
                 dither_strength=0.45, ox=0, oy=0):
    return helpers.shade_mask(mask, ramp, sigma=sigma * K, ambient=ambient, contrast=contrast, light=light, extra=extra,
                              dither_strength=dither_strength, ox=K * ox, oy=K * oy)


def load(k):
    global K
    K = k
    src = open(os.path.join(ENV, "decor_asterion.py"), encoding="utf-8").read()
    for old, new in PATCHES:
        assert src.count(old) == 1, old
        src = src.replace(old, new)
    for rx, rep in RX:
        src = re.sub(rx, rep, src)
    src = src.replace('if __name__ == "__main__":', "if False:")
    ns = {"__name__": "decor_asterion_x4_src", "__file__": os.path.join(ENV, "decor_asterion.py")}
    head, body = src.split("\nATLAS_W = ", 1)
    exec(compile(head, "decor_asterion.py", "exec"), ns)
    ns.update(_K=K, _MG=_MG, _ix=_ix, _S=_S, _P=_P, new=f_new, poly_mask=f_poly_mask, ellipse_mask=f_ellipse_mask,
              put=f_put, paste=f_paste, outline=f_outline, shade_mask=f_shade_mask)
    exec(compile("\n" * head.count("\n") + "\nATLAS_W = " + body, "decor_asterion.py", "exec"), ns)
    return ns


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=4, choices=(2, 4))
    ap.add_argument("--out", required=True)
    ap.add_argument("--only", nargs="*")
    a = ap.parse_args()
    import fine_ops
    fine_ops.K = a.scale
    ns = load(a.scale)
    meta = json.load(open(os.path.join(ASSETS, "sprites", "decor", "asterion_decor.json")))
    ref = np.asarray(__import__("PIL.Image", fromlist=["Image"]).open(os.path.join(ASSETS, meta["texture"])))
    atlas = np.zeros((ref.shape[0] * K, ref.shape[1] * K, 4), np.uint8)
    for name, (fn, frames, fps, piv, glow) in ns["SPRITES"].items():
        if a.only and name not in a.only:
            continue
        img = fn()
        x, y, fw, fh = meta["sprites"][name]["rect"]
        assert img.shape[:2] == (fh * K, fw * frames * K), (name, img.shape, fw, fh, frames)
        atlas[y * K:(y + fh) * K, x * K:(x + fw * frames) * K] = img
        print(name, img.shape[1] // K, "x", img.shape[0] // K, flush=True)
    p = os.path.join(a.out, meta["texture"])
    os.makedirs(os.path.dirname(p), exist_ok=True)
    from PIL import Image
    Image.fromarray(atlas, "RGBA").save(p, optimize=True)
    print(p)


if __name__ == "__main__":
    main()
