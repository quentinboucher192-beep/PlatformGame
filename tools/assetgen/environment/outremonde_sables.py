#!/usr/bin/env python3
"""The scenery of « Les Sables creux », a region of L'Outremonde (docs/OUTREMONDE.md): dunes under the ground, full of
buried rooms. All drawn here, deterministic (fixed seeds):

* textures/tiles/hollow_sandstone.png + .json: packed sandstone in slanting beds under loose sand (ASSET_SPEC section 7);
* backgrounds/outremonde_sables/{sky,far,mid,near,abyss,fg_dust}.png: a hall under the sand, 640 x 360 a plane;
* platform_rows(): the row « sand_shelf » of the shared sheet textures/tiles/platforms.png (written by platforms.py).

    python3 tools/assetgen/environment/outremonde_sables.py            the x1 files, in assets/
        --scale 4 --out DIR   the same drawings 4 times finer (or 2), under DIR (same tree as assets/)
        --check               nothing written: the files in assets/ are those this script makes

Every shape is drawn once, in pixels of the x1 image, on a canvas of palette indices several times finer. The x1 takes the
index covering most of each pixel (flat tones, no blur); the x4 averages the canvas (the same shapes, smooth edges), with
the finest strokes that a x1 pixel cannot hold. No turquoise anywhere: it belongs to the hearts of the creatures.
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from helpers import ASSETS, bayer, col, fbm1d, rng, smoothstep, value_noise  # noqa: E402

TAU = 2 * math.pi
MATERIAL = "hollow_sandstone"
FOLDER = "backgrounds/outremonde_sables"
MAP_COLOR = "#c98f4e"
PLANES = ("sky", "far", "mid", "near", "abyss", "fg_dust")
FILL = "#1e121a"        # the rock of the near plane, carried on above and below it (ambiance: fillAbove, fillBelow)


# ------------------------------------------------------------------------------------------------------- the canvas
class Canvas:
    """w x h pixels of palette indices, `s` times finer underneath; index 0 is empty. `wrap`: drawn again a period aside."""

    def __init__(self, w, h, s, palette, wrap=None):
        self.w, self.h, self.s, self.wrap = w, h, s, wrap
        self.names = {n: i + 1 for i, n in enumerate(palette)}
        self.colors = np.array([(0, 0, 0, 0)] + [col(c) for c in palette.values()], np.float32)
        self.im = Image.new("L", (w * s, h * s), 0)
        self.d = ImageDraw.Draw(self.im)

    def shifts(self):
        return (0,) if not self.wrap else (-self.wrap, 0, self.wrap)

    def poly(self, pts, c):
        for k in self.shifts():
            self.d.polygon([((x + k) * self.s, y * self.s) for x, y in pts], fill=self.names[c])

    def rect(self, x0, y0, x1, y1, c):
        for k in self.shifts():
            box = [round((x0 + k) * self.s), round(y0 * self.s), round((x1 + k) * self.s) - 1, round(y1 * self.s) - 1]
            if box[2] >= box[0] and box[3] >= box[1]:
                self.d.rectangle(box, fill=self.names[c])

    def ell(self, x, y, rx, ry, c):
        for k in self.shifts():
            self.d.ellipse([(x + k - rx) * self.s, (y - ry) * self.s, (x + k + rx) * self.s, (y + ry) * self.s], fill=self.names[c])

    def line(self, pts, width, c):
        for k in self.shifts():
            self.d.line([((x + k) * self.s, y * self.s) for x, y in pts], fill=self.names[c], width=max(1, round(width * self.s)), joint="curve")

    def grid(self):
        """The coordinates (in x1 pixels) of the middle of each fine pixel."""
        return ((np.arange(self.w * self.s) + 0.5) / self.s)[None, :], ((np.arange(self.h * self.s) + 0.5) / self.s)[:, None]

    def idx(self):
        return np.array(self.im)

    def put(self, idx):
        self.im = Image.fromarray(idx)
        self.d = ImageDraw.Draw(self.im)

    def paint(self, mask, c):
        idx = self.idx()
        idx[np.broadcast_to(mask, idx.shape)] = self.names[c]
        self.put(idx)

    def swap(self, mask, table):
        """Under `mask`, each tone of `table` becomes another one (a shade or a light laid over what is drawn)."""
        lut = np.arange(256, dtype=np.uint8)
        for a, b in table.items():
            lut[self.names[a]] = self.names[b] if b else 0
        idx = self.idx()
        self.put(np.where(mask, lut[idx], idx))

    def rim(self, width, c):
        """An outline of its own shape, `width` pixels, around what is drawn."""
        a = np.pad(self.idx() > 0, self.s * 2)
        grown = np.zeros_like(a)
        r = width * self.s
        for i in range(24):
            grown |= np.roll(a, (round(r * math.sin(TAU * i / 24)), round(r * math.cos(TAU * i / 24))), (0, 1))
        self.paint((grown & ~a)[self.s * 2:-self.s * 2, self.s * 2:-self.s * 2], c)

    def render(self, k):
        """RGBA floats, k pixels for one of the x1."""
        idx, b = self.idx(), self.s // k
        cells = idx.reshape(self.h * k, b, self.w * k, b)
        if k == 1:
            votes = np.stack([(cells == i).sum(axis=(1, 3)) for i in range(len(self.colors))])
            return self.colors[votes.argmax(0)]
        out = np.zeros((self.h * k, self.w * k, 4), np.float32)
        for i in np.unique(idx):
            out += (cells == i).mean(axis=(1, 3), dtype=np.float32)[..., None] * self.colors[i] * np.float32([self.colors[i][3] / 255.0] * 3 + [1.0])
        out[..., :3] /= np.maximum(out[..., 3:] / 255.0, 1e-6)
        return out


def rgba8(img):
    img = np.clip(img + 0.5, 0, 255).astype(np.uint8)
    img[img[..., 3] == 0] = 0
    return img


def grid_out(w, h, k):
    return ((np.arange(w * k) + 0.5) / k)[None, :], ((np.arange(h * k) + 0.5) / k)[:, None]


def steps(a, k, n):
    """An amount 0..1 in `n` steps, dithered: visible pixels at x1, unseen at x4."""
    n = n if k == 1 else 96
    return np.clip(np.floor(a * n + bayer(*a.shape, 4 if k == 1 else 8)) / n, 0.0, 1.0)


def veil(img, k, c, a, n=7):
    """`img` mixed towards the colour `c` by the field `a`."""
    q = steps(np.broadcast_to(a, img.shape[:2]), k, n)[..., None]
    img[..., :3] += (np.float32(col(c)[:3]) - img[..., :3]) * q
    return img


# -------------------------------------------------------------------------------------------------------- the tiles
TS, SS = 16, 16
ROCK = {"w0": "#1a0d14", "w1": "#331b22", "w2": "#482827", "wm": "#522f28", "w3": "#5c3629", "w4": "#70442f", "w5": "#8a5a3a", "o1": "#5f392a"}
SAND = {"s0": "#4c2c26", "s1": "#6f4830", "s2": "#8d6342", "s3": "#a67d56", "s4": "#b89168"}
WOOD = {"b0": "#23141b", "b1": "#3b2527", "b2": "#543631", "b3": "#6e4a3c"}
CLAY = {"c0": "#401d20", "c1": "#643028", "c2": "#824434"}
SALT = {"v1": "#4c3642", "v2": "#665060"}
TILE = {**ROCK, **SAND, **WOOD, **CLAY, **SALT}
DARKER = {"w5": "w3", "w4": "wm", "w3": "w2", "wm": "w1", "o1": "w1", "w2": "w1", "w1": "w0"}
LIGHTER = {"w1": "w2", "w2": "w3", "wm": "w4", "w3": "w4", "o1": "w4", "w4": "w5"}


def tile():
    return Canvas(TS, TS, SS, TILE)


def wave(x, *waves):
    """A line of period 16: (height, cycles, phase) each."""
    return sum(a * np.sin(TAU * n * x / 16 + p) for a, n, p in waves)


def beds(cv, k, shift=0.0, slip=0.0, bare=False, trough=None, seed=0):
    """The slanting beds: straight, half a pixel down for each one across, a thick one and a thin one every 8 pixels, so
    that they run on over the whole wall (period 16 both ways). The middle of a tile varies, its edges stay (tiles that
    differ and still join): beds moved by `shift` pixels, broken in two halves `slip` pixels apart, their joints worn away
    (`bare`), an old channel cut in them and filled again (`trough`: x, y, half width, depth), its grains (`seed`)."""
    x, y = cv.grid()
    hold = smoothstep(0.5, 6, np.minimum(x, 16 - x)) * smoothstep(0.5, 6, np.minimum(y, 16 - y))
    crack = 8.6 - 0.35 * (y - 8)
    q = (y - x / 2 - 4.8 + wave(x, (0.45, 1, 0.4), (0.25, 3, 1.0)) + hold * (shift + slip * np.sign(x - crack))) % 8
    out = np.full(q.shape, cv.names["wm"], np.uint8)
    out[(q > 0.8) & (q < 5.1)] = cv.names["w3"]
    seen = (hold < 0.3) | (not bare)
    out[seen & (q >= 0.8) & (q < 1.7) & (np.sin(TAU * x / 16 + 4.0) > 0.3)] = cv.names["w4"]
    out[seen & (q < 0.85)] = cv.names["w2"]
    out[seen & (q < 0.85) & (np.sin(TAU * x / 16 - 1.2) > 0.5)] = cv.names["w1"]
    out[seen & (np.abs(q - 5.1) < 0.45) & (np.sin(TAU * x / 16 + 5.6) > 0.1)] = cv.names["w2"]
    if trough:
        cx, cy, rx, ry = trough
        r = np.hypot((x - cx) / rx, (y - cy) / ry)
        cut = (r < 1) & (y > cy)
        out[cut] = cv.names["o1"]
        out[cut & (np.floor(r * ry / 1.7) % 2 == 1)] = cv.names["w3"]
        out[cut & (r > 1 - 0.85 / ry) & (np.abs(x - cx) < 0.7 * rx)] = cv.names["w2"]
    if slip:
        out[(np.abs(x - crack) < 0.45) & (y > 3) & (y < 13)] = cv.names["w2"]
    cv.put(out)
    # The grains: a few worth a pixel, and the sand itself, which only the x4 holds. The same ones along the edges.
    edge, own = rng(700), rng(701 + seed)
    for i in range(4 if k == 1 else 214):
        big = i < 4
        gx, gy = own.uniform(2.5, 13.5, 2) if big else edge.uniform(0, 16, 2)
        r = 0.5 if big else edge.uniform(0.12, 0.2)
        if big:
            gx, gy = math.floor(gx) + 0.5, math.floor(gy) + 0.5
        elif 1.5 < gx < 14.5 and 1.5 < gy < 14.5:
            gx, gy = own.uniform(1.5, 14.5, 2)
        cv.swap((np.abs((x - gx + 8) % 16 - 8) <= r) & (np.abs((y - gy + 8) % 16 - 8) <= r), LIGHTER if i % 2 else DARKER)
    return cv


def lip_depth(x):
    return 4.5 + wave(x, (0.9, 1, 0.6), (0.55, 2, 2.4))


def sand_top(cv, k, depth=None):
    """The loose sand on an exposed top: its lit crest, two ripples, its shadow on the rock and a thread that runs down."""
    x, y = cv.grid()
    full = lip_depth(x)
    d = full if depth is None else np.minimum(full, depth)
    live = d > 0.35
    cv.swap(live & (y < d + 1.1), DARKER)
    cv.paint(live & (y < d), "s1")
    cv.paint(live & (y < d - 1.2), "s2")
    ripple = 1.9 + wave(x, (0.5, 1, 1.0))
    cv.paint(live & (y < d - 1.2) & (np.abs(y - ripple - 0.6) < 0.5) & (np.sin(TAU * x / 16 + 0.7) > 0.25), "s1")
    cv.paint(live & (y < np.minimum(d, 1.0)), "s3")
    cv.paint(live & (y < np.minimum(d, 1.0)) & (np.sin(TAU * x / 16 + 4.4) > 0.55), "s4")
    if k > 1:
        cv.paint(live & (np.abs(y - 2.7 - wave(x, (0.45, 2, 3.0))) < 0.14) & (y < d - 0.6), "s3")
    if depth is None:
        for at, end in ((4.6, 8.4), (12.2, 6.6)):
            cv.paint((np.abs(x - at) < 0.52) & (y >= d - 0.5) & (y < end), "s1")


def cell(mask, k):
    """The autotile of a neighbour mask (1 up, 2 right, 4 down, 8 left)."""
    cv = beds(tile(), k)
    x, y = cv.grid()
    up, right, down, left = (not mask & b for b in (1, 2, 4, 8))
    # The ends of the beds: an uneven face, worn back at each joint.
    ledge = 0.95 + 0.9 * np.exp(-((y - 4.8) / 1.0) ** 2) + 0.9 * np.exp(-((y - 12.8) / 1.0) ** 2)
    under = 1.0 + 0.45 * (1 + wave(x, (1.0, 2, 1.2)))
    if left:
        cv.swap(x < ledge + 1.25, LIGHTER)
        cv.swap((x >= ledge + 1.25) & (x < ledge + 2.2) & (np.sin(TAU * y / 8 + 1) > 0), LIGHTER)
    if right:
        cv.swap(16 - x < ledge + 2.9, DARKER)
        cv.swap(16 - x < ledge + 1.2, DARKER)
    if down:
        cv.swap(16 - y < under + 3.0, DARKER)
        cv.swap(16 - y < under + 1.3, DARKER)
    if left:
        cv.paint(x < ledge, "w0")
    if right:
        cv.paint(16 - x < ledge, "w0")
    if down:
        cv.paint(16 - y < under, "w0")
    if up:
        sand_top(cv, k)
        for side, dx, n in ((left, x, 9.0), (right, 16 - x, 7.0)):   # it spills over the edge
            if side:
                cv.paint((dx < 2.0) & (y > 2) & (y < n - 1.6 * dx), "s1")
                cv.paint((dx < 1.0) & (y > 1) & (y < n - 2.5), "s2")
    cut = np.zeros((TS * SS, TS * SS), bool)
    for a, b, dx, dy in ((up, left, x, y), (up, right, 16 - x, y), (down, left, x, 16 - y), (down, right, 16 - x, 16 - y)):
        if a and b:
            cut |= dx + dy < 2.2
    idx = cv.idx()
    idx[cut] = 0
    cv.put(idx)
    return cv


def inner(which, k):
    """What a full tile shows at a corner whose diagonal neighbour is empty: the sand that ends against the wall, or the
    shadow of the corner of a ceiling."""
    cv = beds(tile(), k)
    x, y = cv.grid()
    before = cv.idx()
    kx = x if which in ("TL", "BL") else 16 - x
    if which in ("TL", "TR"):
        sand_top(cv, k, depth=lip_depth(x * 0) + 0.6 - 0.75 * kx)
    else:
        cv.swap(kx + 16 - y < 4.6, DARKER)
        cv.swap(kx + 16 - y < 2.6, DARKER)
    idx = cv.idx()
    idx[idx == before] = 0
    cv.put(idx)
    return cv


# ---- the sixteen interiors: eleven of bare beds, five that hold something (a full tile out of eleven)
def lens(cv, k):
    """A pocket of loose sand."""
    cv.poly([(1.8, 11.2), (4.6, 9.2), (9.4, 8.8), (12.6, 10.6), (9.6, 12.4), (4.2, 12.6)], "w2")
    cv.poly([(3.0, 11.2), (5.2, 9.9), (9.0, 9.6), (11.4, 10.7), (9.0, 11.8), (4.6, 11.9)], "s0")
    cv.poly([(4.6, 11.0), (7.0, 10.3), (9.8, 10.6), (8.8, 11.4), (5.6, 11.5)], "s1")


def bricks(cv, k):
    """A course and a half of a buried wall."""
    for x, y, w, c in ((6, 3, 4, "c0"), (11, 3, 3, "w2"), (8, 6, 4, "c0"), (5, 6, 2, "w2")):
        cv.rect(x, y, x + w, y + 2, c)
        cv.rect(x, y, x + w - 1, y + 0.45, "c1" if c == "c0" else "w4")
    cv.rect(6, 5, 13, 5.5, "w2")


def shell(cv, k):
    cv.ell(10, 10, 3.4, 3.2, "w2")
    cv.ell(10, 10, 2.8, 2.6, "v1")
    pts = [(10 + (0.3 + 0.32 * a) * math.cos(a), 10 + (0.28 + 0.3 * a) * math.sin(a)) for a in np.linspace(0, 2.4 * math.pi, 60)]
    cv.line(pts, 0.7, "v2")
    if k > 1:
        for i in range(12):
            a = TAU * i / 12
            cv.line([(10 + 2.0 * math.cos(a), 10 + 1.8 * math.sin(a)), (10 + 2.7 * math.cos(a), 10 + 2.5 * math.sin(a))], 0.18, "w2")


def shards(cv, k):
    for pts, c in (([(3, 9), (6.6, 7.4), (7.4, 9.8), (4.8, 11)], "c1"), ([(9.4, 11.4), (12.2, 10.6), (12, 13), (10.2, 13.2)], "c0")):
        cv.poly([(x + 0.5, y + 0.7) for x, y in pts], "w2")
        cv.poly(pts, c)
    cv.line([(3.6, 9.0), (6.4, 7.9)], 0.7, "c2")


def corbel(x, y, w, h, n=3):
    """The doorways of the buried rooms: straight jambs, then a roof of stones set in step by step."""
    d, up = w / 2, h * 0.42
    pts = [(x - d, y), (x - d, y - h + up)]
    for i in range(1, n + 1):
        e = d * (1 - i / (n + 0.6))
        pts += [(pts[-1][0], y - h + up * (1 - i / n)), (x - e, y - h + up * (1 - i / n))]
    return pts + [(2 * x - a, b) for a, b in reversed(pts)]


def niche(cv, k):
    """The head of a doorway full of sand, the rest under the beds."""
    cv.poly(corbel(6.5, 13, 7, 8.4), "w2")
    cv.poly([(3.9, 13), (3.9, 9.6), (5.6, 9.0), (9.1, 10.8), (9.1, 13)], "s0")
    cv.poly([(3.9, 10.6), (3.9, 9.6), (5.6, 9.0), (8.0, 10.2)], "s1")
    cv.rect(2, 3, 11, 4, "w4")


# What is drawn, and the line of the beds that pass in front of its foot (x -> y).
HELD = {5: (lens, None), 7: (bricks, None), 10: (shell, lambda x: 11.6 + 0.3 * (x - 10)), 13: (shards, None),
        15: (niche, lambda x: 11.4 + 0.3 * (x - 6))}
FORMS = [{}, dict(shift=1.9), dict(shift=-1.8, bare=True), dict(shift=3.0, bare=True), dict(slip=1.3),
         dict(trough=(8.4, 6.6, 6.4, 4.2)), dict(shift=-2.6), dict(shift=1.4, trough=(7.4, 8.6, 5.6, 3.6))]
# The first four tiles make three walls out of four; the others go through the forms again.
FORM_OF = [0, 1, 2, 3, 5, 0, 4, 6, 7, 1, 0, 4, 6, 2, 1, 0]


def interior(m, k):
    cv = beds(tile(), k, seed=m, **FORMS[FORM_OF[m]])
    if m in HELD:
        draw, front = HELD[m]
        rock = cv.idx()
        draw(cv, k)
        if front:
            x, y = cv.grid()
            cv.put(np.where(y > front(x), rock, cv.idx()))
    return cv


# ---- what lies on the sand: 16 x 16, the ground at y = 12, its last four rows over the tile
def mound(cv, x0, x1, h, c="s1", light="s2", foot=13.2):
    n, xs = 24, np.linspace(x0, x1, 25)
    pts = [(x, 12.4 - h * math.sin(math.pi * i / n) ** 1.3) for i, x in enumerate(xs)]
    cv.poly(pts + [(x1 - 0.8, foot), (x0 + 0.8, foot)], c)
    cv.poly(pts[4:16] + [(x, y + 1.1) for x, y in reversed(pts[4:16])], light)


def buried(cv):
    """The outline, then nothing under the sand: only the mound drawn next lies on the tile below."""
    cv.rim(0.9, "w0")
    idx = cv.idx()
    idx[round(12 * cv.s):] = 0
    cv.put(idx)


def d_dune(cv, k):
    mound(cv, 1, 15, 4.2)
    cv.line([(8.5, 9.7), (11.5, 10.6)], 0.8, "s0")
    cv.line([(4.5, 11.2), (8, 11.4)], 0.8, "s0")


def d_jar(cv, k):
    put = lambda q: tilted(q, 8, 12, 0.2)  # noqa: E731
    cv.poly(put([(6.2, 13), (4.2, 10), (4.4, 7.6), (6.6, 5.6), (9.6, 5.6), (11.8, 7.6), (12, 10), (10, 13)]), "c0")
    cv.poly(put([(6.2, 13), (4.2, 10), (4.4, 7.6), (6.6, 5.6), (7.8, 5.6), (6.4, 8), (6.6, 10.6), (8, 13)]), "c1")
    cv.rect(8.4, 3.4, 10.6, 6.2, "c0")
    cv.rect(7.4, 2.6, 11.8, 3.8, "c1")
    buried(cv)
    mound(cv, 1.5, 14.5, 1.8)


def d_reeds(cv, k):
    for x, tip, h in ((4.5, 2.5, 6.5), (6.5, 6.0, 9.5), (8.5, 9.8, 8.0), (10.5, 13.4, 5.6)):
        cv.line([(x, 12.6), (x + 0.3 * (tip - x), 12.4 - 0.6 * h), (tip, 12.4 - h)], 0.95, "b2")
        cv.ell(tip, 12.4 - h, 0.9, 1.5, "s1")
    mound(cv, 2.5, 13, 1.4)


def d_post(cv, k):
    cv.poly([(5.2, 12.8), (7.0, 2.4), (8.4, 1.4), (9.0, 3.0), (10.6, 2.6), (9.2, 12.8)], "b1")
    cv.poly([(5.2, 12.8), (7.0, 2.4), (8.4, 1.4), (8.4, 3.0), (6.8, 12.8)], "b2")
    cv.line([(6.0, 7.4), (10.0, 6.6)], 1.0, "s2")
    cv.line([(5.8, 9.0), (9.8, 8.4)], 1.0, "s1")
    buried(cv)
    mound(cv, 2.5, 13.5, 1.6)


def d_steps(cv, k):
    cv.poly([(2, 12.8), (2.6, 9.2), (6, 9.6), (6.3, 6.6), (10.2, 7.2), (10.4, 4.6), (13.6, 5.2), (12.8, 12.8)], "w2")
    for a, b in (((2.6, 9.6), (6, 10.0)), ((6.3, 7.0), (10.2, 7.6)), ((10.4, 5.0), (13.6, 5.6))):
        cv.line([a, b], 0.95, "w5")
    cv.line([(9.6, 8.6), (13, 9.2)], 0.8, "w1")
    buried(cv)
    mound(cv, 1, 11, 1.8)


def d_ripples(cv, k):
    mound(cv, 1, 9.5, 2.2)
    mound(cv, 7, 15, 1.6, "s0", "s1")
    cv.ell(11.4, 11.4, 1.5, 1.1, "w1")
    cv.ell(11.2, 11.1, 0.9, 0.55, "w4")


def d_shell(cv, k):
    cv.ell(8, 10.4, 5.0, 4.8, "v1")
    cv.line([(8 + (0.3 + 0.5 * a) * math.cos(a + 2.4), 10.4 + (0.3 + 0.48 * a) * math.sin(a + 2.4)) for a in np.linspace(0, 2.6 * math.pi, 60)], 0.95, "v2")
    buried(cv)
    mound(cv, 1.0, 15, 2.4)


def d_slab(cv, k):
    """A flat stone, half under the sand."""
    cv.poly([(3.4, 13), (4.0, 9.8), (6.4, 8.8), (12.0, 9.2), (13.0, 10.6), (12.8, 13)], "w2")
    cv.poly([(4.0, 9.8), (6.4, 8.8), (12.0, 9.2), (12.8, 10.3), (7.0, 10.2)], "w4")
    if k > 1:
        cv.line([(9.4, 9.4), (9.0, 11.6)], 0.2, "w1")
    buried(cv)
    mound(cv, 1, 11, 1.5)


DECOR = [d_dune, d_jar, d_reeds, d_post, d_steps, d_ripples, d_shell, d_slab]


def tiles(k):
    out = np.zeros((4 * TS * k, 16 * TS * k, 4), np.float32)

    def at(row, c, cv):
        out[row * TS * k:(row + 1) * TS * k, c * TS * k:(c + 1) * TS * k] = cv.render(k)

    for m in range(16):
        at(0, m, cell(m, k))
        at(1, m, interior(m, k))
    for i, w in enumerate(("TL", "TR", "BL", "BR")):
        at(2, i, inner(w, k))
    for i, f in enumerate(DECOR):
        cv = tile()
        f(cv, k)
        at(3, i, cv)
    return rgba8(out)


def tiles_json():
    return {"texture": f"textures/tiles/{MATERIAL}.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
            "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# ------------------------------------------------------------------------------------------------------ the platform
def sand_shelf(k=1):
    """A shelf of sandstone left in the air, sand on it that runs down between its beds, a peg of wood under it: a strip of
    five cells (left end, middle three times, right end), as the styles of platforms.py."""
    w = 5 * TS
    cv = Canvas(w, TS, SS, TILE)
    x, y = cv.grid()
    end = np.minimum(x, w - x)
    under = np.minimum(6.7 + wave(x, (0.8, 1, 0.6), (0.6, 3, 2.0)), 2.4 + 1.1 * np.maximum(end - 1, 0))
    body = (end > 1) & (y < under)
    cv.paint(body, "w3")
    lean = (x + 1.5 * y) % 16
    cv.paint(body & ((np.abs(lean - 4) < 0.85) | (np.abs(lean - 12.5) < 0.85)), "w1")
    cv.paint(body & (lean > 4.9) & (lean < 8.4), "w4")
    if k > 1:
        cv.paint(body & (np.abs(lean - 10) < 0.2), "w2")
    cv.swap(body & (y > under - 1.4), DARKER)
    cover = np.minimum(2.7 + wave(x, (0.5, 1, 2.0), (0.4, 2, 0.4)), 1.6 + 0.8 * np.maximum(end - 1, 0))
    cv.paint(body & (y < cover), "s1")
    cv.paint(body & (y < np.minimum(cover, 2.0)), "s2")
    cv.paint(body & (y < 1.0), "s3")
    cv.paint(body & (y < 1.0) & (np.sin(TAU * x / 16 + 4.4) > 0.55), "s4")
    for i in range(1, 4):                       # the peg, periodic in the middle cells
        px = 16 * i + 8
        cv.poly([(px - 2, 6), (px + 2, 6), (px + 1.5, 10), (px - 1.5, 10)], "b1")
        cv.poly([(px - 2, 6), (px - 0.6, 6), (px - 0.6, 10), (px - 1.5, 10)], "b2")
    cv.rim(1.0, "w0")
    for i in range(5):                          # threads of sand over its edge, no outline (what falls below: the emitter sand_fall)
        px = 16 * i + 2.5
        if i:
            cv.rect(px - 0.5, 2, px + 0.5, 9.0, "s1")
    return rgba8(cv.render(k))


def platform_rows(k=1):
    """{style: its row of the shared sheet, 48 x 16 (x k): left end, middle, right end}."""
    s, c = sand_shelf(k), TS * k
    return {"sand_shelf": np.concatenate([s[:, 0:c], s[:, 2 * c:3 * c], s[:, 4 * c:5 * c]], axis=1)}


# --------------------------------------------------------------------------------------------------- the background
BW, BH, BS = 640, 360, 8


def plane(palette):
    return Canvas(BW, BH, BS, palette, wrap=BW)


def line_of(seed, cell_, amp, base, n=BW * BS):
    """A slow line of period 640: a height for each column of the fine canvas."""
    return (base + amp * (2 * fbm1d(n, cell_ * BS, 3, seed) - 1))[None, :]


def strata(cv, table, seed, height=26.0, gap=15.0, width=1.1, share=0.6):
    """The slanting beds of the far masses: thin lines of a neighbouring tone over the tones of `table`."""
    x, y = cv.grid()
    y = y + 5 * np.sin(TAU * x / BW + seed) + 2 * np.sin(TAU * 3 * x / BW + 2 * seed)
    n = np.floor(y / height).astype(int)
    t = y / height - n
    way = np.where(n % 2 == 0, 1.0, -1.0)
    u = (x - way * 1.5 * height * t ** 1.5 + 37 * n) % gap
    slope = 2.25 * t ** 0.5
    keep = value_noise(BW * BS, BH * BS, 80 * BS, 24 * BS, seed) < share
    cv.swap((((u < width * np.sqrt(1 + slope ** 2)) & (t < 0.92)) | (t * height < width)) & keep, table)


def fine(cv, table, seed, share=0.10, joints=None):
    """What only the finer images hold, at a low contrast: sand grains on the tones of `table`, and the joints of a masonry
    (`joints`: height of a course, length of a stone) that come and go."""
    x, y = cv.grid()
    cell = 0.375 * cv.s                              # a grain: three eighths of a pixel
    grain = rng(seed).random((int(cv.h * cv.s / cell) + 1, int(cv.w * cv.s / cell) + 1))
    iy, ix = (np.arange(cv.h * cv.s) / cell).astype(int), (np.arange(cv.w * cv.s) / cell).astype(int)
    mask = grain[iy][:, ix] < share
    if joints:
        course, stone = joints
        n = np.floor(y / course)
        kept = value_noise(BW * BS, BH * BS, 20 * BS, 12 * BS, seed + 1) < 0.62
        mask = mask | (((y % course < 0.3) | ((x + stone * 0.37 * n) % stone < 0.3)) & kept)
    cv.swap(mask, table)


def sky(k):
    """The bottom of the hall: no sky, a wall of beds lost in the dust, a little warmer where the light comes down."""
    ramp = np.float32([col(c)[:3] for c in ("#170c15", "#1f121c", "#291824", "#33202b", "#3f2930", "#4c3235", "#5a3c39")])
    x, y = grid_out(BW, BH, k)
    glow = (0.5 + 0.5 * np.cos(TAU * (x - 350) / BW)) ** 1.5
    t = 0.16 + 0.5 * smoothstep(20, 235, y) - 0.34 * smoothstep(265, 350, y) + 0.3 * glow * np.exp(-((y - 195) / 88) ** 2)
    yy = y + 9 * np.sin(TAU * x / BW + 0.8) + 3 * np.sin(TAU * 2 * x / BW)
    band = np.floor(yy / 34)
    t = t + 0.05 * np.sin(band * 2.4) - 0.05 * (yy / 34 - band < 0.07)
    t = np.clip(t, 0, 1) * (len(ramp) - 1)
    if k == 1:
        t = np.floor(t + bayer(BH, BW, 4) * 0.98)
    i = np.clip(np.floor(t).astype(int), 0, len(ramp) - 2)
    img = np.full((BH * k, BW * k, 4), 255.0, np.float32)
    img[..., :3] = ramp[i] + (ramp[i + 1] - ramp[i]) * (t - i)[..., None]
    if k > 1:
        img[..., :3] += (bayer(BH * k, BW * k, 8) - 0.5)[..., None]
    return rgba8(img)


def tilted(pts, x, y, a):
    c, s = math.cos(a), math.sin(a)
    return [(x + (px - x) * c - (py - y) * s, y + (px - x) * s + (py - y) * c) for px, py in pts]


def heap(cv, x, y, w, h, c, light=None):
    """The cone that a thread of sand builds: hollow slopes, its left one lit."""
    us = np.linspace(-1, 1, 41)
    top = [(x + u * w, y - h * (1 - abs(u)) ** 1.45) for u in us]
    cv.poly(top + [(x + w, y + 60), (x - w, y + 60)], c)
    if light:
        cv.line([(px, py + 0.9) for (px, py), u in zip(top, us) if -0.92 < u <= 0], 1.8, light)


def far(k):
    """The buried town, cut open: storeys of rooms with stepped doorways, leaning, half filled with sand."""
    cv = plane({"a": "#22131d", "b": "#291821", "e": "#3b2329", "d": "#33202a", "l": "#432a2d", "r": "#54362f"})
    for x, w, top, lean, storeys in ((112, 170, 128, -0.035, 3), (322, 118, 168, 0.06, 2), (520, 190, 104, 0.02, 3)):
        foot, h = 292, (292 - top) / storeys
        for n in range(storeys):
            half, y1 = w / 2 - 15 * n, foot - n * h
            put = lambda pts: tilted(pts, x, foot, lean)  # noqa: E731,B023
            cv.poly(put([(x - half, y1), (x - half + 5, y1 - h), (x + half - 5, y1 - h), (x + half, y1)]), "a")
            cv.poly(put([(x - half - 3, y1 - h - 4), (x + half + 1, y1 - h - 4), (x + half - 2, y1 - h + 3), (x - half + 1, y1 - h + 3)]), "b")
            cv.poly(put([(x - half - 3, y1 - h - 4), (x + half - 20, y1 - h - 4), (x + half - 20, y1 - h - 2.6), (x - half - 3, y1 - h - 2.6)]), "e")
            doors = max(1, int((2 * half - 14) // 38))
            for i in range(doors):
                dx, dw = x + (i - (doors - 1) / 2) * 36, 17 + 3 * ((i + n) % 2)
                floor = y1 - 5
                cv.poly(put(corbel(dx, floor, dw + 6, h * 0.66 + 3)), "b")
                cv.poly(put(corbel(dx, floor, dw, h * 0.66)), "d")
                d, fill = dw / 2, h * (0.14 + 0.09 * ((i * 2 + n) % 3))
                cv.poly(put([(dx - d, floor), (dx - d, floor - fill), (dx - d * 0.2, floor - fill * 0.9), (dx + d, floor - 2), (dx + d, floor)]), "l")
    x, y = cv.grid()
    roof = line_of(21, 80, 15, 46) + 5 * np.floor(3 * np.sin(TAU * 4 * x / BW + 1)) / 3
    cv.paint(y < roof, "a")
    cv.paint((y < roof) & (y > roof - 1.6), "b")
    strata(cv, {"a": "b"}, 3, share=0.45)
    for sx, y0, y1 in ((219, 40, 236), (418, 40, 252)):
        cv.rect(sx - 0.8, y0, sx + 0.8, y1, "r")
        heap(cv, sx, 286, 62, 286 - y1, "d", "l")
    dune = line_of(22, 160, 12, 276)
    cv.paint(y > dune, "d")
    cv.paint((y > dune) & (y < dune + 2.2), "l")
    if k > 1:
        fine(cv, {"a": "b"}, 71, 0.03, (5.0, 10.0))
        fine(cv, {"d": "l", "l": "d"}, 73, 0.05)
    img = cv.render(k)
    ox, oy = grid_out(BW, BH, k)
    return rgba8(veil(img, k, "#3a232c", 0.12 + 0.5 * smoothstep(150, 300, oy) + 0 * ox))


def pillar(cv, x, top, waist, foot, ywaist, y1=306):
    """A pillar in the shape of an hourglass, its beds ending in steps: what the sand has left of the rock."""
    left, right = [], []
    for y in np.arange(-6, y1 + 0.1, 0.5):
        t = (ywaist - y) / (ywaist + 6) if y < ywaist else (y - ywaist) / (y1 - ywaist)
        half = waist + ((top if y < ywaist else foot) - waist) * abs(t) ** 1.9
        for side, seq in ((-1, left), (1, right)):
            bed = (y + side * 4) / 13
            seq.append((x + side * (half + 3.0 * (1 - (bed - math.floor(bed)))), y))
    cv.poly(left + right[::-1], "a")
    cv.poly(left + [(px + 2.0 + 0.10 * (x - px), y) for px, y in reversed(left)], "c")
    cv.poly([(px - 0.42 * (px - x), y) for px, y in right] + right[::-1], "s")


def mid(k):
    """The hall itself: hourglass pillars, threads of sand that fall from the roof on their cones, the props of an old dig."""
    cv = plane({"a": "#1d1019", "b": "#26161f", "c": "#36212a", "s": "#180d15", "w": "#2e1c20", "wl": "#452d2b",
                "d": "#2c1a21", "l": "#3d2628", "r": "#6b4635", "rl": "#80573f"})
    x, y = cv.grid()
    roof = line_of(31, 160, 16, 34) + 4 * np.floor(2.5 * np.sin(TAU * 5 * x / BW + 0.4)) / 2.5
    cv.paint(y < roof, "a")
    for args in ((62, 58, 14, 46, 182), (302, 44, 9, 34, 160), (470, 70, 18, 54, 192)):
        pillar(cv, *args)
    # The dig: two props under a lintel that holds the roof.
    for px in (566, 622):
        cv.poly([(px - 3.5, 306), (px - 2.5, 78), (px + 2.5, 78), (px + 3.5, 306)], "w")
        cv.poly([(px - 3.5, 306), (px - 2.5, 78), (px - 1.0, 78), (px - 1.6, 306)], "wl")
    for a, b in (((566, 122), (590, 82)), ((622, 122), (598, 82))):
        cv.line([a, b], 3.4, "w")
    for y0, over in ((72, 16), (60, 6)):
        cv.rect(562 - over, y0, 626 + over, y0 + 7, "w")
        cv.rect(562 - over, y0, 626 + over, y0 + 1.4, "wl")
    cv.rect(576, -5, 612, 61, "a")
    cv.rect(560, 212, 628, 216, "w")
    cv.rect(560, 212, 628, 213.2, "wl")
    strata(cv, {"a": "b"}, 7, height=30, gap=19, share=0.7)
    for sx, y1, w in ((176, 226, 74), (384, 246, 52)):
        cv.poly([(sx - 13, -5), (sx - 11, 26), (sx - 2, 45), (sx + 2, 45), (sx + 12, 24), (sx + 14, -5)], "a")
        cv.rect(sx - 1.1, 42, sx + 1.1, y1 + 2, "r")
        cv.rect(sx - 0.5, 42, sx + 0.2, y1 + 2, "rl")
        heap(cv, sx, 300, w, 300 - y1, "d", "l")
    dune = line_of(32, 160, 10, 296)
    cv.paint(y > dune, "d")
    cv.paint((y > dune) & (y < dune + 1.8), "l")
    if k > 1:
        fine(cv, {"a": "b", "c": "b", "d": "l", "s": "a", "b": "a"}, 75, 0.06)
        for px, at in ((564.6, 0.2), (567.4, -0.3), (620.7, 0.4), (623.6, -0.1)):    # the veins of the props
            cv.line([(px + at * math.sin(y0 / 17), y0) for y0 in range(84, 300, 4)], 0.25, "wl" if at < 0 else "b")
        for y0 in (63.5, 65.2, 75.4, 77.3):
            cv.line([(560 + 4 * i, y0 + 0.3 * math.sin(i * 1.7 + y0)) for i in range(18)], 0.25, "wl")
    img = cv.render(k)
    ox, oy = grid_out(BW, BH, k)
    return rgba8(veil(img, k, "#30201f", 0.55 * smoothstep(215, 330, oy) + 0 * ox, 6))


def urn(cv, x, y, h, lean, c="a", light="b"):
    """A jar as tall as Nova, fallen in the sand."""
    half = [(0.22, -1.0), (0.23, -0.92), (0.15, -0.89), (0.16, -0.78), (0.36, -0.64), (0.43, -0.46), (0.36, -0.2), (0.2, 0.0)]
    pts = [(x + u * h, y + v * h) for u, v in half]
    put = lambda q: tilted(q, x, y, lean)  # noqa: E731
    cv.poly(put(pts + [(2 * x - a, b) for a, b in reversed(pts)]), c)
    cv.line(put([(2 * x - a + 1, b) for a, b in pts]), 1.3, light)
    cv.line(put([(x - 0.42 * h, y - 0.52 * h), (x + 0.42 * h, y - 0.52 * h)]), 1.2, light)


def near(k):
    """Close by, the darkest: slabs of the roof, dunes with jars and a doorway swallowed by the sand. The middle is empty."""
    cv = plane({"a": FILL, "b": "#2f1d24", "e": "#432a26"})
    x, y = cv.grid()
    # The roof: beds that overhang one another, in steps.
    for seed, base, amp in ((41, 26, 34), (42, 14, 30)):
        roof = line_of(seed, 80, amp, base)
        roof = np.floor(roof / 9) * 9 + 1.5 * np.sin(TAU * 9 * x / BW)
        cv.paint(y < roof, "a")
        cv.paint((y < roof) & (y > roof - 1.3), "b")
    for args in ((132, 334, 52, -0.22), (560, 338, 50, 0.2)):
        urn(cv, *args)
    # The top of a doorway, its lintel out of the sand.
    lean = lambda q: tilted(q, 352, 342, -0.09)  # noqa: E731
    cv.poly(lean([(320, 342), (323, 252), (316, 252), (316, 242), (388, 242), (388, 252), (381, 252), (384, 342)]), "a")
    cv.poly(lean([(316, 242), (388, 242), (388, 243.4), (316, 243.4)]), "e")
    hole = corbel(352, 342, 40, 84)
    gap = Image.new("1", cv.im.size)
    ImageDraw.Draw(gap).polygon([(a * BS, b * BS) for a, b in lean(hole)], fill=1)
    idx = cv.idx()
    idx[np.array(gap)] = 0
    cv.put(idx)
    cv.line(lean(hole[:9]), 1.2, "b")
    # Props left leaning.
    for a, b in (((452, 334), (464, 250)), ((482, 334), (492, 274)), ((30, 334), (18, 264))):
        cv.line([a, b], 5, "a")
        cv.line([(a[0] - 2, a[1]), (b[0] - 2, b[1])], 1.2, "b")
    dune = line_of(43, 160, 14, 312) + 2 * np.sin(TAU * 6 * x / BW)
    cv.paint(y > dune, "a")
    cv.paint((y > dune) & (y < dune + 1.4), "e")
    for off, share in ((7, 0.2), (14, -0.1)):
        cv.paint((np.abs(y - dune - off) < 0.6) & (np.sin(TAU * 7 * x / BW + off) > share), "b")
    if k > 1:
        fine(cv, {"a": "b", "e": "b"}, 77, 0.05)
    return rgba8(cv.render(k))


def abyss(k):
    """The dust that hangs over the floor: nothing above, thick at the bottom (carried on by fillBelow)."""
    x, y = grid_out(BW, BH, k)
    puff = value_noise(BW * k, BH * k, 160 * k, 40 * k, 51) * 0.6 + value_noise(BW * k, BH * k, 80 * k, 20 * k, 52) * 0.4
    a = np.clip(smoothstep(130, 345, y) ** 1.5 * (0.62 + 0.6 * puff) + 0 * x, 0, 1)
    img = np.zeros((BH * k, BW * k, 4), np.float32)
    img[..., :3] = col("#4a2c25")[:3]
    img[..., 3] = 255 * steps(np.where(y > 346, 1.0, 0.8 * a), k, 6)
    return rgba8(img)


def fg_dust(k):
    """The dust in the air, over the actors: thin veils and grains, moved by the level's « scroll »."""
    cv = plane({"g": "#c0966c70", "h": "#d8b08a90", "f": "#a87c5848"})
    r = rng(61)
    for i in range(54):
        x, y, c = r.uniform(0, BW), r.uniform(4, BH - 4), "gghf"[i % 4]
        if c == "f":
            cv.line([(x, y), (x + r.uniform(4, 9), y + r.uniform(0.3, 1.2))], 0.95, c)
        else:
            x, y = math.floor(x), math.floor(y)
            cv.ell(x + 0.5, y + 0.5, 0.56, 0.56, c)
    img = cv.render(k)
    x, y = grid_out(BW, BH, k)
    n = value_noise(BW * k, BH * k, 160 * k, 30 * k, 62) * 0.65 + value_noise(BW * k, BH * k, 80 * k, 12 * k, 63) * 0.35
    a = 26 * steps(smoothstep(0.55, 0.85, n) + 0 * x, k, 3)
    img[..., :3] = np.where(img[..., 3:] > 0, img[..., :3], col("#b58a62")[:3])
    img[..., 3] = np.maximum(img[..., 3], a)
    return rgba8(img)


# ----------------------------------------------------------------------------------------------------------- output
def outputs(k):
    yield f"textures/tiles/{MATERIAL}.png", tiles(k)
    for name in PLANES:
        yield f"{FOLDER}/{name}.png", globals()[name](k)


def seams(rel, img):
    """The wrap of a plane may not step more than its own neighbouring columns do."""
    f = img.astype(np.float32) * [1, 1, 1, 0] * img[..., 3:] / 255.0 + img * [0, 0, 0, 1]
    step = np.abs(np.roll(f, -1, axis=1) - f).mean(axis=(0, 2))
    assert step[-1] <= np.percentile(step, 99), f"{rel}: a seam ({step[-1]:.2f})"


def check():
    """The files of assets/ this script would write otherwise."""
    bad = []
    for rel, img in outputs(1):
        path = os.path.join(ASSETS, rel)
        if not os.path.exists(path) or not np.array_equal(np.array(Image.open(path).convert("RGBA")), img):
            bad.append(rel)
    path = os.path.join(ASSETS, f"textures/tiles/{MATERIAL}.json")
    if not os.path.exists(path) or json.load(open(path, encoding="utf-8")) != tiles_json():
        bad.append(f"textures/tiles/{MATERIAL}.json")
    # Its row of the shared sheet (platforms.py puts it there).
    row = json.load(open(os.path.join(ASSETS, "textures/tiles/platforms.json"), encoding="utf-8"))["styles"].get("sand_shelf")
    sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
    if row is None or not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)["sand_shelf"]):
        bad.append("textures/tiles/platforms.png: its sand_shelf (generate.py platforms)")
    return bad


def generate(k=1, root=ASSETS):
    files = []
    for rel, img in outputs(k):
        if not rel.startswith("textures/"):
            seams(rel, img)
        files.append(os.path.join(root, rel))
        os.makedirs(os.path.dirname(files[-1]), exist_ok=True)
        Image.fromarray(img).save(files[-1], optimize=k == 1)
        print(files[-1], f"{img.shape[1]}x{img.shape[0]}", flush=True)
    if k == 1:
        files.append(os.path.join(root, f"textures/tiles/{MATERIAL}.json"))
        with open(files[-1], "w", encoding="utf-8") as f:
            f.write(json.dumps(tiles_json(), indent=2) + "\n")
    return files


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1)
    ap.add_argument("--out", help="another folder than assets/ (needed by --scale 2 or 4)")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if (a.scale > 1 and not a.out) or (a.out and os.path.realpath(a.out).startswith(os.path.realpath(ASSETS))):
        ap.error("--scale 2 or 4 needs --out DIR; DIR is outside assets/")
    if a.check:
        bad = check()
        print("\n".join(["Not what this script makes:"] + bad) if bad else "OK: the files are those this script makes")
        return 1 if bad else 0
    generate(a.scale, a.out or ASSETS)
    return 0


if __name__ == "__main__":
    sys.exit(main())
