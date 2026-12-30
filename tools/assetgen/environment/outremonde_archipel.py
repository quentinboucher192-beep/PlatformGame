#!/usr/bin/env python3
"""L'Outremonde, « L'Archipel des lunes »: the scenery of the little moons that float in the void past the Mer de nuages.

* textures/tiles/moon_regolith.png/.json: the walls, the pale rock of a small moon, dusted with regolith on top, its
  belly in the shade of the void, pitted with craters;
* platform_rows(): the one-way style « moon_shard », a flat slab of moonstone hanging in the void, a seam of opal under
  its top (three cells of textures/tiles/platforms.png: left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_archipel/{sky,far,mid,near,fg_poussiere}.png, 640 x 360: the night of the void, its stars and a
  band of galaxy, far moons, a great ringed moon, the rocks that drift at the top and the bottom; star dust in front.

    python3 tools/assetgen/environment/outremonde_archipel.py            the x1 files, into assets/
        --scale 4 --out DIR   the same drawing 4 (or 2) times finer, under DIR (same tree as assets/)
        --check               the files of the repository are those drawn here, and hold the format's rules

The canvas, its shapes and the x1 / finer rules are those of outremonde_conduits.py (Toile).
"""
import argparse
import io
import json
import math
import os
import sys

sys.dont_write_bytecode = True

import numpy as np
from PIL import Image

from outremonde_conduits import Toile, rgb, trame

ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets")
TS = 16
W, H = 640, 360
MAP_COLOR = "#bdb6a0"
MATERIAL, STYLE, FOLDER = "moon_regolith", "moon_shard", "outremonde_archipel"

# The rock of a small moon, from the shade of its belly to the dust lit on its top (the creatures' regolith, darker).
ROC = ["#2a2a30", "#3e3c40", "#57544f", "#6f6a60", "#8a8474", "#a8a18c", "#c8c2aa", "#ece8d6"]
OPALE = ["#367a88", "#57aeb4", "#86d8d2", "#e4fbf6"]


def rugueux(u, seed, h):
    """A rough edge along u: a sum of three waves whose periods divide 16 (tiles meet), `h` deep at most."""
    a, b, c = (0.5 + 0.5 * math.sin(seed * k) for k in (1.7, 2.3, 3.1))
    return h * (0.45 * (1 + np.sin(u * math.pi / 8 + a * 6)) / 2 + 0.35 * (1 + np.sin(u * math.pi / 4 + b * 6)) / 2
                + 0.2 * (1 + np.sin(u * math.pi / 2 + c * 6)) / 2)


def cratere(c, x, y, r):
    """A small crater: its shaded hollow, its rim lit on the far side (the light comes from above)."""
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), lambda X, Y: ((X - x) / r) ** 2 + ((Y - y) / (r * 0.8)) ** 2 <= 1, ROC, 4)
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), lambda X, Y: (((X - x) / (r - 0.8)) ** 2 + ((Y - y + 0.3) / (r * 0.8 - 0.8)) ** 2 <= 1),
            ROC, 2)
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), lambda X, Y: (((X - x) / (r - 0.8)) ** 2 + ((Y - y + 0.3) / (r * 0.8 - 0.8)) ** 2 <= 1)
            & (Y > y + r * 0.15), ROC, 3)


def mur(c, seed=0):
    """The inside of the rock: its middle tone, a few grains; craters on the variants (inside the tile: its edges stay
    the middle tone, whatever its neighbours)."""
    c.rect(0, 0, TS, TS, ROC, 3)
    rng = np.random.default_rng(300 + seed)
    for _ in range(5):
        x, y = 2 + 12 * rng.random(), 2 + 12 * rng.random()
        c.rect(math.floor(x), math.floor(y), math.floor(x) + 1, math.floor(y) + 1, ROC, 2 if rng.random() < 0.6 else 4)
    if seed >= 6:      # the first six are most of a wall: plain; the others pitted
        cratere(c, 5 + 6 * rng.random(), 5 + 6 * rng.random(), 2.4 + 1.6 * rng.random())
    if seed >= 12:
        cratere(c, 4 + 2 * rng.random(), 11 + 2 * rng.random(), 1.8)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a wall: a rough top under a bright dust, a dark belly, rough sides; the corners rounded."""
    top = lambda X: rugueux(X, 1, 1.5)            # where the rock starts, from the top of the tile
    belly = lambda X: TS - rugueux(X, 2, 1.7)     # where it ends at the bottom
    lft = lambda Y: rugueux(Y, 3, 1.1)
    rgt = lambda Y: TS - rugueux(Y, 4, 1.1)

    def creux(X, Y):  # what is cut away (transparent)
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < lft(Y)
        if droite:
            m |= X > rgt(Y)
        for on, cx, cy in ((haut and gauche, 3, 3), (haut and droite, TS - 3, 3), (bas and gauche, 3, TS - 3), (bas and droite, TS - 3, TS - 3)):
            if on:
                q = ((X < cx) if cx == 3 else (X > cx)) & ((Y < cy) if cy == 3 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > 9)
        return m

    def ton(X, Y):
        t = np.full(X.shape, 3.0)
        if gauche:
            t = np.where(X < lft(Y) + 1.5, 4.0, t)
        if droite:
            t = np.where(X < rgt(Y) - 1.5, t, 2.0)
        if bas:
            t = np.where(Y > belly(X) - 1.5, 0.0, np.where(Y > belly(X) - 4.0, 1.0, np.where(Y > belly(X) - 6.0, 2.0, t)))
        if haut:
            t = np.where(Y < top(X) + 5.0, 4.0, t)
            t = np.where(Y < top(X) + 3.0, 5.0, t)
            t = np.where(Y < top(X) + 1.8, 6.0, t)
            t = np.where(Y < top(X) + 0.9, 7.0, t)
        return t

    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), ton(X, Y)), ROC)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a little dust, or a little shade, where the rock turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            ROC, 5 if top else 1)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what stands on the walls: row 12 is the top of the ground
def d_galet(c, x=8, r=3.2):
    """A pebble of moonrock."""
    c.paint((x - r - 1, 12 - 2 * r, x + r + 1, 13), lambda X, Y: (((X - x) / r) ** 2 + ((Y - 12.5) / (r * 1.0)) ** 2 <= 1) & (Y < 12.5), ROC, 4)
    c.paint((x - r - 1, 12 - 2 * r, x + r + 1, 13), lambda X, Y: (((X - x + 0.6) / (r * 0.6)) ** 2 + ((Y - 12.5 + r * 0.7) / (r * 0.3)) ** 2 <= 1), ROC, 6)


def d_cristal(c):
    """A small spike of opal grown out of the rock."""
    c.paint((5, 4, 11, 13), lambda X, Y: (Y < 12.5) & (np.abs(X - 8) <= (Y - 4.5) * 0.36) & (Y > 4.5), OPALE, 1)
    c.paint((5, 4, 11, 13), lambda X, Y: (Y < 12.5) & (X - 8 <= 0) & (8 - X <= (Y - 4.5) * 0.36 - 0.8) & (Y > 6), OPALE, 2)
    c.rect(7, 7, 8, 9, OPALE, 3)


def d_poussiere(c):
    """A small drift of regolith."""
    c.paint((2, 9, 14, 13), lambda X, Y: (Y < 12.5) & (Y > 12.5 - 3.4 * np.clip(1 - ((X - 8) / 5.5) ** 2, 0, 1)), ROC, 6)
    c.paint((2, 9, 14, 13), lambda X, Y: (Y < 10.8) & (Y > 12.5 - 3.4 * np.clip(1 - ((X - 8) / 5.5) ** 2, 0, 1)), ROC, 7)


def d_trou(c):
    """A tiny crater at the edge of the top."""
    c.paint((3, 10, 13, 13), lambda X, Y: (((X - 8) / 4.2) ** 2 + ((Y - 12.4) / 1.6) ** 2 <= 1) & (Y < 12.5), ROC, 5)
    c.paint((3, 10, 13, 13), lambda X, Y: (((X - 8) / 2.8) ** 2 + ((Y - 12.6) / 1.0) ** 2 <= 1) & (Y < 12.5), ROC, 2)


def d_etoile(c):
    """A pale glint, a fallen star resting on the dust."""
    c.rect(7.5, 7, 8.5, 12, "#ffffff", alpha=0.8)
    c.rect(5.5, 9, 10.5, 10, "#ffffff", alpha=0.8)
    c.disc(8, 9.5, 1.1, "#fff4d6")


DECORS = [d_galet, lambda c: d_galet(c, 5, 2.2), d_cristal, d_poussiere, d_trou, d_etoile,
          lambda c: (d_galet(c, 4, 2.0), d_galet(c, 11, 2.8)), lambda c: (d_poussiere(c), d_galet(c, 10, 1.8))]


def tile(k, draw):
    c = Toile(TS, TS, k)
    draw(c)
    return c.image()


def tuiles(k):
    """The sheet of the material (docs/ASSET_SPEC.md section 7)."""
    s = TS * k
    atlas = np.zeros((4 * s, 16 * s, 4), np.uint8)

    def cell(col, row, img):
        atlas[row * s:(row + 1) * s, col * s:(col + 1) * s] = img

    for m in range(16):
        def f(c):
            mur(c)
            if m != 15:
                cadre(c, not m & 1, not m & 2, not m & 4, not m & 8)
        cell(m, 0, tile(k, f))
    for i, v in enumerate(VARIANTES):
        cell(i, 1, tile(k, v))
    for i, w in enumerate(("TL", "TR", "BL", "BR")):
        cell(i, 2, tile(k, lambda c: coin(c, w)))
    for i, d in enumerate(DECORS):
        cell(i, 3, tile(k, d))
    return atlas


META = {"texture": f"textures/tiles/{MATERIAL}.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« moon_shard »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A flat slab of
    moonstone, dust on its top, a seam of opal under it, its underside broken in teeth every 8 pixels."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def dalle(X, Y):
        belly = 8.5 + 2.2 * np.abs(np.sin((X - 2) * math.pi / 8)) ** 2
        belly = belly - 1.2 * np.clip(6 - X, 0, None) - 1.2 * np.clip(X - (end - 6), 0, None)
        inside = (Y >= 0) & (Y < belly) & (X >= 1.5) & (X < end - 1.5)
        t = np.where(Y < 1.5, 7.0, np.where(Y < 3, 5.0, np.where(Y < belly - 2.5, 3.0, np.where(Y < belly - 1.2, 2.0, 1.0))))
        return inside, t
    c.paint((0, 0, end, TS), dalle, ROC)
    c.paint((0, 0, end, TS), lambda X, Y: (Y >= 4) & (Y < 5) & (X >= 3) & (X < end - 3), OPALE, 1)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#0a1018"     # the night above: the near plane's fillAbove
FILL_BELOW = "#151a22"     # the drifting rocks below: the near plane's fillBelow


def ciel(k):
    """The night of the void: teal-black, a band of galaxy across it, many stars, a comet."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#060a12"), (0.45, "#0e1a26"), (0.8, "#163040"), (1, "#1f3a4a")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    # The galaxy: a soft band across, from low left to high right (it wraps: its slope is one period over the width).
    band = lambda X, Y: np.abs(Y - (250 - 70 * np.sin(X / W * 2 * math.pi)))
    for w, a, col in ((48, 0.06, "#5e7f8f"), (30, 0.07, "#86d8d2"), (14, 0.08, "#e4fbf6")):
        c.paint((0, 0, W, H), lambda X, Y, w=w: c.fondu(X, Y, w - band(X, Y), 10), col, alpha=a)
    rng = np.random.default_rng(239)
    for _ in range(140):
        x, y = W * rng.random(), H * 0.9 * rng.random()
        c.disc(x, y, 0.5 + 0.4 * rng.random(), "#f6f3e6", alpha=0.4 + 0.6 * rng.random())
    for x, y in ((70, 40), (300, 22), (520, 70), (410, 180)):    # four brighter stars, a cross each
        c.rect(x - 2, y - 0.5, x + 3, y + 0.5, "#ffffff", alpha=0.7)
        c.rect(x, y - 2.5, x + 1, y + 2.5, "#ffffff", alpha=0.7)
    for i in range(30):                                             # the comet, its tail behind it
        u = i / 29
        c.disc(180 - 60 * u, 64 + 18 * u, 2.4 * (1 - u) + 0.4, "#ffd27a", alpha=0.6 * (1 - u))
    c.disc(180, 64, 2.2, "#fff4d6")
    return c.image()


def lune(c, x, y, r, ramp, craters, seed):
    """A moon lit from the high left: its disc, its shaded side, a few craters."""
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), lambda X, Y: (X - x) ** 2 + (Y - y) ** 2 <= r * r,
            ramp[1])
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1),
            lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= r * r) & ((X - x + r * 0.45) ** 2 + (Y - y + r * 0.45) ** 2 > (r * 1.15) ** 2), ramp[2])
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1),
            lambda X, Y: ((X - x + r * 0.3) ** 2 + (Y - y + r * 0.3) ** 2 <= (r * 0.45) ** 2), ramp[0], alpha=0.5)
    rng = np.random.default_rng(seed)
    for _ in range(craters):
        a, d = 2 * math.pi * rng.random(), r * 0.7 * math.sqrt(rng.random())
        cr = r * (0.08 + 0.12 * rng.random())
        c.disc(x + d * math.cos(a), y + d * math.sin(a), cr, ramp[2], alpha=0.8)
        c.disc(x + d * math.cos(a) - cr * 0.3, y + d * math.sin(a) - cr * 0.3, cr * 0.6, ramp[3], alpha=0.8)


def loin(k):
    """Far: the small moons of the archipelago, scattered, pale and cold."""
    c = Toile(W, H, k, wrap=True)
    pale = ["#8aa0a8", "#6a8088", "#4a5e68", "#3a4c56"]
    for i, (x, y, r) in enumerate(((60, 120, 9), (180, 200, 5), (250, 96, 13), (360, 230, 7), (470, 150, 10), (580, 210, 6))):
        lune(c, x, y, r, pale, 3, 10 + i)
    return c.image()


def moyen(k):
    """Middle: the great ringed moon, the ring's far half behind it, its near half in front."""
    c = Toile(W, H, k, wrap=True)
    ramp = ["#ddd8c4", "#958e7a", "#5e5a50", "#bdb6a0"]
    x, y, r = 430, 150, 58
    ring = lambda X, Y, a, b: ((X - x) / a) ** 2 + ((Y - y) / b) ** 2 <= 1
    c.paint((x - 120, y - 40, x + 120, y + 40), lambda X, Y: ring(X, Y, 110, 22) & ~ring(X, Y, 92, 16) & (Y < y), "#57aeb4", alpha=0.6)
    lune(c, x, y, r, ramp, 9, 21)
    c.paint((x - 120, y - 40, x + 120, y + 40), lambda X, Y: ring(X, Y, 110, 22) & ~ring(X, Y, 92, 16) & (Y >= y), "#86d8d2", alpha=0.75)
    lune(c, 120, 96, 22, ["#bdb6a0", "#6f6a60", "#3e3c40", "#8a8474"], 5, 22)   # a smaller one, nearer the top left
    return c.image()


def roche(c, x, y, w, h, colour, up):
    """A drifting rock: a lumpy flat-ish shape; `up` is its lit side (the top, or none for the rocks above)."""
    def f(X, Y):
        e = ((X - x) / w) ** 2 + ((Y - y) / h) ** 2
        return e <= 1 + 0.18 * np.sin(X * 0.7) * np.cos(Y * 0.9)
    c.paint((x - w - 2, y - h - 2, x + w + 2, y + h + 2), f, colour)
    if up:
        c.paint((x - w - 2, y - h - 2, x + w + 2, y + h + 2),
                lambda X, Y: f(X, Y) & ~(((X - x) / w) ** 2 + ((Y - y + 2) / h) ** 2 <= 1), up)


def pres(k):
    """Near: rocks drifting at the top of the view, a crowd of them at the bottom; the middle stays clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 10, FILL_ABOVE)
    rng = np.random.default_rng(71)
    for i in range(9):
        x = W * (i + rng.random()) / 9
        roche(c, x, 10 + 8 * rng.random(), 14 + 18 * rng.random(), 6 + 6 * rng.random(), FILL_ABOVE, None)
    for i in range(12):
        x = W * (i + rng.random()) / 12
        roche(c, x, 330 + 10 * rng.random(), 22 + 22 * rng.random(), 10 + 8 * rng.random(), "#222830", "#3a4048")
    c.rect(0, 344, W, H, FILL_BELOW)
    for i in range(10):
        x = W * (i + rng.random()) / 10
        roche(c, x, 318 + 14 * rng.random(), 4 + 5 * rng.random(), 3 + 3 * rng.random(), "#2c323a", "#4a5058")
    return c.image()


def poussiere(k):
    """The star dust in front of everything, fine and sparse (it drifts)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(81)
    for _ in range(46):
        x, y = W * rng.random(), H * rng.random()
        c.disc(x, y, 0.6 + 0.6 * rng.random(), "#e4fbf6", alpha=0.25 + 0.25 * rng.random())
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_poussiere": poussiere}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {f"textures/tiles/{MATERIAL}.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/{FOLDER}/{name}.png"] = png(f(k))
    if k == 1:
        out[f"textures/tiles/{MATERIAL}.json"] = (json.dumps(META, indent=2) + "\n").encode()
    return out


def generate():
    """The x1 files, into the repository (the step of generate.py)."""
    done = []
    for rel, data in files(1).items():
        path = os.path.normpath(os.path.join(ASSETS, rel))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        done.append(path)
    return done


def check():
    """The repository's files are those drawn here, and their rules (the seams of the walls, the platform's top)."""
    errs = []
    for rel, data in files(1).items():
        path = os.path.join(ASSETS, rel)
        if not os.path.exists(path):
            errs.append(f"missing {rel}")
        elif rel.endswith(".json"):
            if json.load(open(path)) != json.loads(data):
                errs.append(f"{rel}: not the one drawn here")
        elif not np.array_equal(np.array(Image.open(path)), np.array(Image.open(io.BytesIO(data)))):
            errs.append(f"{rel}: not the one drawn here")
    with open(os.path.join(ASSETS, "textures/tiles/platforms.json")) as f:
        row = json.load(f)["styles"].get(STYLE)
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append(f"platforms.png: its {STYLE} is not the one drawn here (generate.py platforms)")
    for k in (1, 4):
        a, s = tuiles(k), TS * k

        def cell(m, row=0):
            return a[row * s:(row + 1) * s, m * s:(m + 1) * s]
        if (a[s:2 * s, :, 3] < 255).any() or (cell(15)[..., 3] < 255).any():
            errs.append(f"x{k}: an inside is not opaque")
        for m in range(16):   # two joined tiles show the same edge: the seams
            h, v = cell((m & 5) | 10), cell((m & 10) | 5)
            if (m & 2 and not np.array_equal(cell(m)[:, -1], h[:, -1])) or (m & 8 and not np.array_equal(cell(m)[:, 0], h[:, 0])) or \
               (m & 4 and not np.array_equal(cell(m)[-1], v[-1])) or (m & 1 and not np.array_equal(cell(m)[0], v[0])):
                errs.append(f"x{k}: mask {m} does not meet its neighbours")
            b, i = cell(15), cell(m, 1)
            if not all(np.array_equal(b[e], i[e]) for e in (np.s_[0], np.s_[-1], np.s_[:, 0], np.s_[:, -1])):
                errs.append(f"x{k}: inside {m} does not meet its neighbours")
        p = platform_rows(k)
        if (p[:2 * k, 2 * k:-2 * k, 3] == 0).any():
            errs.append(f"x{k}: {STYLE}: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: {STYLE}: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_archipel: OK")
        return 1 if errs else 0
    if o.out is None:
        if o.scale > 1:
            ap.error("--scale needs --out: the game's own files are x1")
        print("\n".join(generate()))
        return 0
    for rel, data in files(o.scale).items():
        path = os.path.join(o.out, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
