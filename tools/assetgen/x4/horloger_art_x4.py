#!/usr/bin/env python3
"""×K versions of the Horloger's film sheets that were only ×2 (assets/stories/horloger/: dechirure, dechirure_lueur,
dome, main_cote_paume, main_cote_doigts, manipule, regard): the same drawings (tools/assetgen/environment/
story_horloger_art.py, run as it is but on a grid K times finer), the same frames at the same places.

The module is executed with its little tools replaced by fine ones: a pixel of the original is K×K pixels, `grid`
gives each fine pixel the coordinates of the point of the original it covers, the masks (polygons, lines, ellipses) are
drawn at K times the size, outlines and edges are K pixels wide (one pixel of the original), value noise samples the
same lattice, single pixels become round dots. Every random draw is the original's, in the same order.

  python3 tools/assetgen/x4/horloger_art_x4.py --scale 4 --out DIR [names…]
"""
import argparse
import json
import math
import os
import re
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ENV = os.path.join(ROOT, "tools", "assetgen", "environment")
if ENV not in sys.path:
    sys.path.insert(0, ENV)
sys.dont_write_bytecode = True

import numpy as np  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

import story_asterion as A  # noqa: E402
import helpers as H  # noqa: E402

SRC = os.path.join(ENV, "story_horloger_art.py")
ASSETS = os.path.join(ROOT, "assets")
NAMES = ("dechirure", "dechirure_lueur", "dome", "main_cote_paume", "main_cote_doigts", "manipule", "regard")


def load(k):
    src = open(SRC, encoding="utf-8").read()
    patches = [
        # the old man's watch chain, the torch's sparks, the tear's shards: single pixels → round dots
        ("            img[int(y), int(x)] = C(BRASS[5] if j % 6 else BRASS[7])",
         "            _dot(img, int(x), int(y), C(BRASS[5] if j % 6 else BRASS[7]))"),
        ("                        img[int(sy), int(sx)] = C(\"#fff2c0\" if rng.random() < 0.5 else CYAN[5])",
         "                        _dot(img, int(sx), int(sy), C(\"#fff2c0\" if rng.random() < 0.5 else CYAN[5]))"),
        # the silhouette pasted into the bench scene: its size and place in pixels of the original
        ("    mh, mw = man.shape[:2]\n    x0, y0 = (w - mw) // 2, h - mh\n    sub = img[y0:y0 + mh, x0:x0 + mw]",
         "    mh, mw = man.shape[0] // _K, man.shape[1] // _K\n    x0, y0 = (w - mw) // 2, h - mh\n"
         "    sub = img[y0 * _K:(y0 + mh) * _K, x0 * _K:(x0 + mw) * _K]"),
    ]
    for old, new in patches:
        assert src.count(old) == 1, old[:60]
        src = src.replace(old, new)
    # one pixel of the original is K fine pixels: the rims of the silhouette and the hands
    src, n = re.subn(r"~np\.roll\(m, (-?)1, ([01])\)", r"~np.roll(m, \1_K, \2)", src)
    assert n >= 4, n
    # a fine image's size in pixels of the original
    a = "    X, Y = grid(img.shape[1], img.shape[0])\n    val = 0.55 + bias"
    assert src.count(a) == 1
    src = src.replace(a, "    X, Y = grid(img.shape[1] // _K, img.shape[0] // _K)\n    val = 0.55 + bias")
    # the arrays of the drawings used here, at the fine size (the dome's worlds, the tear's depths, the face)
    for a in ("out = np.zeros((CH, CW, 3)", "b = np.zeros((CH, CW)", "inside = np.zeros((TH, TW, 3)", "face = np.ones((h, w)"):
        assert src.count(a) == 1, a
        src = src.replace(a, re.sub(r"\(\((\w+), (\w+)", r"((\1 * _K, \2 * _K", a))
    mod = types.ModuleType("story_horloger_art_x%d" % k)
    mod.__file__ = SRC
    code = compile(src, SRC, "exec")
    exec(code, mod.__dict__)
    P1 = types.ModuleType("story_horloger_art_x1")  # the original, for the draws that depend on its pixels
    P1.__file__ = SRC
    exec(compile(open(SRC, encoding="utf-8").read(), SRC, "exec"), P1.__dict__)
    _fine(mod, k, P1)
    return mod, P1


def _disk(k):
    return [(dy, dx) for dy in range(-k, k + 1) for dx in range(-k, k + 1) if 0 < dx * dx + dy * dy <= k * k + 0.5]


def _fine(P, k, P1):
    C = P.C
    D = _disk(k)
    off = (k - 1) / 2.0  # a point of the original drawn by PIL at x lands on the fine block of x

    def blank(w, h):
        return np.zeros((h * k, w * k, 4), np.float32)

    def grid(w, h):
        yy, xx = np.mgrid[0:h * k, 0:w * k].astype(np.float32)
        return (xx + 0.5) / k, (yy + 0.5) / k

    def dilate(m):
        out = m.copy()
        for dy, dx in D:
            out |= np.roll(np.roll(m, dy, 0), dx, 1)
        return out

    def erode(m):
        out = m.copy()
        for dy, dx in D:
            out &= np.roll(np.roll(m, dy, 0), dx, 1)
        return out

    def edge(m):
        return m & ~erode(m)

    def lit_edge(m):
        return m & ~np.roll(np.roll(m, k, 0), k, 1)

    def dark_edge(m):
        return m & ~np.roll(np.roll(m, -k, 0), -k, 1)

    def poly_mask(w, h, pts):
        im = Image.new("L", (w * k, h * k), 0)
        ImageDraw.Draw(im).polygon([(float(x) * k + off, float(y) * k + off) for x, y in pts], fill=255)
        return np.array(im) > 0

    def line_mask(w, h, pts, width=1):
        im = Image.new("L", (w * k, h * k), 0)
        ImageDraw.Draw(im).line([(float(x) * k + off, float(y) * k + off) for x, y in pts], fill=255, width=int(width) * k,
                                joint="curve" if k > 1 else None)
        return np.array(im) > 0

    def outline(img, m, h=P.INK, a=255):
        o = dilate(m) & ~m
        img[o] = C(h, a)

    def add_glow(img, m, color, radius, strength=1.0):
        """The original's soft light: its distance field (to every third pixel of the original mask, as it does), read
        at the fine pixels' own coordinates."""
        h1, w1 = m.shape[0] // k, m.shape[1] // k
        m1 = m.reshape(h1, k, w1, k).any(axis=(1, 3))
        X, Y = grid(w1, h1)
        d = np.full(X.shape, 1e9, np.float32)
        ys, xs = np.nonzero(m1)
        for y, x in zip(ys[::3], xs[::3]):
            d = np.minimum(d, (X - x - 0.5) ** 2 + (Y - y - 0.5) ** 2)
        a = np.clip(1.0 - np.sqrt(d) / radius, 0, 1) ** 2 * 255 * strength
        c = C(color)
        keep = a > img[..., 3]
        img[keep, :3] = c[:3]
        img[keep, 3] = np.maximum(img[keep, 3], a[keep])

    def _dot(img, x, y, c):
        """A pixel (x, y) of the original as a round dot of radius 0.62 (antialiased over its edge)."""
        H_, W_ = img.shape[0] // k, img.shape[1] // k
        if not (0 <= x < W_ and 0 <= y < H_):
            return
        y0, y1, x0, x1 = max(0, (y - 1) * k), min(H_ * k, (y + 2) * k), max(0, (x - 1) * k), min(W_ * k, (x + 2) * k)
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        r = np.hypot((xx + 0.5) / k - x - 0.5, (yy + 0.5) / k - y - 0.5)
        cov = np.clip((0.62 - r) * k + 0.5, 0, 1)
        sub = img[y0:y1, x0:x1]
        a = cov * (c[3] if len(c) > 3 else 255)
        new_a = a + sub[..., 3] * (1 - cov)
        put = new_a > 0
        mix = np.where(put, a / np.maximum(new_a, 1e-6), 0)[..., None]
        sub[..., :3] = np.where(put[..., None], c[:3] * mix + sub[..., :3] * (1 - mix), sub[..., :3])
        sub[..., 3] = new_a

    class _A(types.SimpleNamespace):
        pass

    def value_noise(w, h, cell, seed):
        """helpers.fbm(w, h, cell, 4 octaves, wrap) at K times the size: each octave's lattice is the original's (its
        cell the original's, K times larger), sampled at the fine pixels."""
        total = np.zeros((h * k, w * k), np.float32)
        amp, norm, cx = 1.0, 0.0, cell
        for o in range(4):
            c = max(1, int(cx))
            total += amp * H.value_noise(w * k, h * k, c * k, c * k, seed + o * 101, True, True)
            norm += amp
            amp *= 0.5
            cx /= 2
        return total / norm

    proxy = _A(**{n: getattr(A, n) for n in dir(A) if not n.startswith("__")})
    proxy.value_noise = value_noise

    def _joint_gear(img, p, r, turn, m_all):
        g = P.gear(int(r), 8, 4, turn, td=2, glass=True, seed=5)
        gh, gw = g.shape[0] // k, g.shape[1] // k
        x0, y0 = int(round(p[0] - gw / 2)), int(round(p[1] - gh / 2))
        H_, W_ = img.shape[:2]
        X0, Y0 = x0 * k, y0 * k
        sy0, sx0 = max(0, -Y0), max(0, -X0)
        sy1, sx1 = min(g.shape[0], H_ - Y0), min(g.shape[1], W_ - X0)
        if sy1 <= sy0 or sx1 <= sx0:
            return
        gs = g[sy0:sy1, sx0:sx1]
        on = gs[..., 3] > 0
        dst = img[Y0 + sy0:Y0 + sy1, X0 + sx0:X0 + sx1]
        dst[on] = gs[on]
        m_all[Y0 + sy0:Y0 + sy1, X0 + sx0:X0 + sx1] |= on

    def tear_glow(openness, frame):
        """The tear's light: the halo around its fine edge, the shards leaping from the original's edge pixels (the
        same draws), each a run of round dots."""
        base = P.tear(openness, frame)[..., 3] > 0
        img = blank(P.TW, P.TH)
        if openness <= 0:
            return P.u8(img)
        add_glow(img, edge(base), P.CYAN[3], 10, 0.8 * min(1.0, openness * 1.5))
        base1 = P1.tear(openness, frame)[..., 3] > 0
        rng = np.random.default_rng(1300 + frame)
        ys, xs = np.nonzero(P1.edge(base1))
        for i in rng.choice(len(xs), size=min(len(xs), 10), replace=False) if len(xs) else []:
            x, y = int(xs[i]), int(ys[i])
            dx = 1 if x > P.TW / 2 else -1
            for j in range(int(rng.integers(2, 6))):
                xx = x + dx * j
                if 0 <= xx < P.TW:
                    _dot(img, xx, y, C(P.CYAN[5], 230 - j * 35))
        return P.u8(img)

    for name, fn in dict(blank=blank, grid=grid, dilate=dilate, edge=edge, lit_edge=lit_edge, dark_edge=dark_edge,
                         poly_mask=poly_mask, line_mask=line_mask, outline=outline, add_glow=add_glow, _dot=_dot,
                         _joint_gear=_joint_gear, tear_glow=tear_glow, _K=k).items():
        setattr(P, name, fn)
    P.A = proxy


def frames(P, name):
    """{clip: [frames]} as story_horloger.build_assets draws them."""
    if name in ("dechirure", "dechirure_lueur"):
        fn = P.tear if name == "dechirure" else P.tear_glow
        opening = [0.06, 0.16, 0.3, 0.46, 0.62, 0.78, 0.9, 1.0]
        closing = [0.85, 0.66, 0.46, 0.28, 0.12, 0.03, 0.0]
        return {"ouverture": [fn(o, i) for i, o in enumerate(opening)], "vibre": [fn(1.0, 10 + i) for i in range(6)],
                "fermeture": [fn(o, 20 + i) for i, o in enumerate(closing)],
                "faille_ouverture": [fn(o * 0.34, 30 + i) for i, o in enumerate(opening)],
                "faille": [fn(0.34, 40 + i) for i in range(6)],
                "faille_fermeture": [fn(o * 0.34, 50 + i) for i, o in enumerate(closing)]}
    if name == "dome":
        rng = np.random.default_rng(4242)
        flick = [[float(rng.choice([0.2, 0.28, 0.45, 0.6])) for _ in range(6)] for _ in range(4)]
        return {"eteint": [P.dome([0.2] * 6, 0, 0.1)], "vacille": [P.dome(f, i, 0.3 + 0.15 * i) for i, f in enumerate(flick)],
                "eveil": [P.dome([1.0 if j < i else 0.2 for j in range(6)], i, 0.2 + 0.13 * i) for i in range(1, 8)],
                "allume": [P.dome([1.0] * 6, i, 1.0) for i in range(4)]}
    if name in ("main_cote_paume", "main_cote_doigts"):
        i = 0 if name == "main_cote_paume" else 1
        curl = [0.0, 0.12, 0.24, 0.36, 0.48, 0.6, 0.72, 0.84, 0.94, 1.0]
        sides = [P.side_hand(c)[i] for c in curl]
        return {"ouverte": [sides[0]], "ferme": sides, "serre": [sides[-1]]}
    if name == "manipule":
        return {"travaille": [P.tinker(f) for f in range(10)]}
    if name == "regard":
        return {"clos": [P.gaze(0.06, 0)], "ouvre": [P.gaze(o, 0) for o in (0.12, 0.3, 0.5, 0.72, 0.9, 1.0)],
                "tournent": [P.gaze(1.0, i) for i in range(8)]}
    raise KeyError(name)


def sheet(P, name, k):
    meta = json.load(open(os.path.join(ASSETS, "animations", "stories", "horloger_%s.json" % name), encoding="utf-8"))
    one = Image.open(os.path.join(ASSETS, meta["texture"]))
    fw, fh = meta["frameWidth"] * k, meta["frameHeight"] * k
    out = np.zeros((one.height * k, one.width * k, 4), np.uint8)
    fr = frames(P, name)
    seen = set()
    for clip, c in meta["clips"].items():
        if clip not in fr:
            continue
        row = c["row"]
        assert len(fr[clip]) == c["count"], (name, clip)
        if row in seen:
            continue
        seen.add(row)
        for i, f in enumerate(fr[clip]):
            assert f.shape[:2] == (fh, fw), (name, clip, f.shape)
            out[row * fh:(row + 1) * fh, i * fw:(i + 1) * fw] = f
    return Image.fromarray(out, "RGBA"), meta["texture"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--out", required=True)
    ap.add_argument("names", nargs="*")
    a = ap.parse_args()
    P, _ = load(a.scale)
    for name in a.names or NAMES:
        img, tex = sheet(P, name, a.scale)
        p = os.path.join(a.out, tex)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        img.save(p, optimize=True)
        print(p, flush=True)


if __name__ == "__main__":
    main()
