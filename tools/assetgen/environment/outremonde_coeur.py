#!/usr/bin/env python3
"""L'Outremonde, « Le Cœur de l'Outremonde »: the scenery of the last region, the chamber where the hidden world beats.

* textures/tiles/heart_stone.png/.json: the walls, « pierre chair », a plum stone, warm and veined; its open top is a
  rose membrane stitched with the eight threads (gold, blue, turquoise, green, coral, sun, violet, white), one stitch
  every 2 pixels, the whole round every 16: tiles meet;
* platform_rows(): the one-way style « braid_ledge », a taut braid of three threads under a plum cord (three cells of
  textures/tiles/platforms.png: left knot, middle, right knot), added there by platforms.py;
* backgrounds/outremonde_coeur/{sky,far,mid,near,fg_spores}.png, 640 x 360: the dark of the chamber and, far away, the
  great heart's glow; the ribs of its vault; the eight threads that come down to it, their beads; the braided roots of
  its floor and the flesh of its roof; spores drifting in front.

    python3 tools/assetgen/environment/outremonde_coeur.py            the x1 files, into assets/
        --scale 4 --out DIR   the same drawing 4 (or 2) times finer, under DIR (same tree as assets/)
        --check               the files of the repository are those drawn here, and hold the format's rules

The canvas, its shapes and the x1 / finer rules are those of outremonde_conduits.py (Toile). The colours keep the walls
darker than the creatures of the region (rose flesh, bright threads): they stand out against them.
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
MAP_COLOR = "#c070d8"

# The flesh-stone of the walls, from its shade to its lit membrane.
CHAIR = ["#1c1024", "#2a1834", "#3a2246", "#4a2c56", "#5c3868", "#74487c", "#9a5e94", "#c884b0", "#f0b8d2"]
VEINE = "#8a3c6c"      # a vein in the stone
PORE = "#221228"       # a pore, the stone's dark
# The eight threads, in the order of the forms (om_kit_coeur.THREADS).
FILS = ["#ffd86a", "#6fb4ff", "#3fe0d0", "#9cf04a", "#ff8a7a", "#f4ee78", "#b48aff", "#f6f0ff"]


def onde(u, h, phase=0.0):
    """A soft wave along u, `h` high, one round every 16 pixels (tiles meet)."""
    return h * 0.5 * (1 + np.sin((u + phase) * 2 * math.pi / TS))


def mur(c, seed=0):
    """The inside of a wall: its middle tone, and inside the tile (its edges stay the middle tone) a vein, a pore or a
    little mottle; the first four are plain, most of a wall."""
    c.rect(0, 0, TS, TS, CHAIR, 3)
    if seed < 4:
        return
    rng = np.random.default_rng(seed)
    kind = seed % 4
    inside = lambda X, Y: (X > 1.5) & (X < TS - 1.5) & (Y > 1.5) & (Y < TS - 1.5)
    if kind == 0:     # a vein, a soft arc
        x0, y0 = 3 + 3 * rng.random(), 4 + 8 * rng.random()
        x1, y1 = 10 + 3 * rng.random(), 4 + 8 * rng.random()
        mx, my = (x0 + x1) / 2, (y0 + y1) / 2 - 2.5

        def f(X, Y):
            m = np.zeros(X.shape, bool)
            for t in np.linspace(0, 1, 24):
                px = (1 - t) ** 2 * x0 + 2 * t * (1 - t) * mx + t * t * x1
                py = (1 - t) ** 2 * y0 + 2 * t * (1 - t) * my + t * t * y1
                m |= (X - px) ** 2 + (Y - py) ** 2 <= (0.5 * c.line) ** 2 + 0.2
            return m & inside(X, Y)
        c.paint((1, 1, TS - 1, TS - 1), f, VEINE, alpha=0.85)
    elif kind == 1:   # a pore, its lit lip
        x, y = 5 + 6 * rng.random(), 5 + 6 * rng.random()
        c.paint((1, 1, TS - 1, TS - 1), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 2.4 ** 2) & inside(X, Y), CHAIR, 4)
        c.disc(x + 0.3, y + 0.3, 1.5, PORE)
    elif kind == 2:   # mottle: two darker blots
        for _ in range(2):
            x, y, r = 4 + 8 * rng.random(), 4 + 8 * rng.random(), 1.6 + 1.2 * rng.random()
            c.paint((1, 1, TS - 1, TS - 1), lambda X, Y, x=x, y=y, r=r: ((X - x) ** 2 + ((Y - y) * 1.4) ** 2 <= r * r) & inside(X, Y),
                    CHAIR, 2)
    else:             # a fold of the stone, lit from above
        y = 5 + 6 * rng.random()
        c.paint((1, 1, TS - 1, TS - 1), lambda X, Y: (np.abs(Y - y - onde(X * 2, 1.2)) < 0.6) & inside(X, Y) & (X > 3) & (X < 13),
                CHAIR, 5)
        c.paint((1, 1, TS - 1, TS - 1), lambda X, Y: (np.abs(Y - y - 1 - onde(X * 2, 1.2)) < 0.6) & inside(X, Y) & (X > 3) & (X < 13),
                CHAIR, 2)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a wall: a rose membrane on top stitched with the eight threads, a dark wet belly, soft sides;
    the corners rounded."""
    top = lambda X: 0.3 + onde(X, 1.2)                 # where the stone starts, from the top of the tile
    belly = lambda X: TS - 0.6 - onde(X, 1.0, 8)       # where it ends at the bottom
    side = lambda Y: 0.2 + onde(Y, 0.9, 4)             # how far in its sides start

    def creux(X, Y):
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < side(Y)
        if droite:
            m |= X > TS - side(Y)
        for on, cx, cy in ((haut and gauche, 5, 5), (haut and droite, TS - 5, 5), (bas and gauche, 5, TS - 5), (bas and droite, TS - 5, TS - 5)):
            if on:
                q = ((X < cx) if cx == 5 else (X > cx)) & ((Y < cy) if cy == 5 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > 25)
        return m

    def ton(X, Y):
        t = np.full(X.shape, 3.0)
        if gauche:
            t = np.where(X < side(Y) + 2.0, 4.0, t)
        if droite:
            t = np.where(X > TS - side(Y) - 2.0, 2.0, t)
        if bas:
            t = np.where(Y > belly(X) - 1.5, 0.0, np.where(Y > belly(X) - 3.5, 1.0, t))
        if haut:
            t = np.where(Y < top(X) + 6.5, 4.0, t)
            t = np.where(Y < top(X) + 4.5, 5.0, t)
            t = np.where(Y < top(X) + 2.5, 6.0, t)
            t = np.where(Y < top(X) + 1.5, 7.0, t)
            t = np.where(Y < top(X) + 0.7, 8.0, t)
        return t

    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), ton(X, Y)), CHAIR)
    if haut:   # the stitches, under the membrane: one of each thread, slanted, every 2 pixels
        for i, col in enumerate(FILS):
            x = 2 * i + 1.0
            c.paint((x - 1, 0, x + 1.2, 9), lambda X, Y, x=x: (np.abs((X - x) - (Y - top(x) - 4.6) * 0.5) < 0.45 * c.line + 0.05)
                    & (np.abs(Y - top(x) - 4.6) < 1.1), col)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a little membrane light, or a little shade, where the wall turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            CHAIR, 6 if top else 1)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what stands on the walls: row 12 is the top of the ground
def d_bourgeon(c, x=8, r=2.6):
    """A heart bud, a little rose bulb sprouting from the membrane, lit on its left."""
    c.paint((x - r - 1, 12 - 2 * r - 2, x + r + 1, 13), lambda X, Y: (((X - x) / r) ** 2 + ((Y - 12.4 + r) / (r * 1.1)) ** 2 <= 1) & (Y < 12.5),
            "#c45a92")
    c.disc(x - r * 0.35, 12.4 - r * 1.45, r * 0.4, "#f6c4dc")
    c.trait(x, 12.4 - 2.1 * r, x + 0.8, 12.4 - 2.1 * r - 1.6, 0.8, "#8a3c6c")


def d_fil(c, col=0):
    """A loose end of thread standing up from a stitch, its tip frayed."""
    a = FILS[col]
    c.trait(7, 12.5, 8.5, 6.5, 1.0, a)
    c.trait(8.5, 6.5, 10.5, 5.2, 0.8, a)
    c.trait(8.5, 6.5, 7.6, 4.8, 0.7, a, alpha=0.8)


def d_perle(c, col=2):
    """A bead fallen from a rosary, half sunk in the membrane."""
    c.disc(8, 11.2, 2.4, FILS[col])
    c.disc(8.4, 11.8, 1.6, "#000000", alpha=0.25)
    c.disc(7.2, 10.3, 0.8, "#ffffff", alpha=0.9)


def d_noeud(c):
    """A knot of two threads, tied on the wall."""
    c.trait(3, 12, 13, 11, 1.0, FILS[6])
    c.trait(4, 10.5, 12, 12.5, 1.0, FILS[0])
    c.disc(8, 11.4, 1.6, "#2a1838")
    c.disc(7.6, 11.0, 0.8, "#b48aff")


def d_spores(c):
    """A tuft of pale spores on thin stalks."""
    for x, h in ((5.5, 4.0), (8.0, 6.0), (10.5, 4.6)):
        c.trait(x, 12.5, x + 0.4, 12.5 - h, 0.7, "#9a5e94")
        c.disc(x + 0.4, 12.5 - h, 1.1, "#f0d8ff")


def d_veines(c):
    """Little veins crawling up out of the stone."""
    for x0, x1, h in ((5, 3.5, 4.5), (8, 9.2, 6.0), (11, 12.6, 4.0)):
        c.trait(x0, 12.5, x1, 12.5 - h, 1.0, "#a04a7e")
        c.disc(x1, 12.5 - h, 0.7, "#e07ab0")


DECORS = [d_bourgeon, lambda c: d_bourgeon(c, 6, 1.8), lambda c: d_fil(c, 0), lambda c: d_fil(c, 2), d_perle,
          d_noeud, d_spores, d_veines]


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


META = {"texture": "textures/tiles/heart_stone.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
CORDE = ["#2a1834", "#4a2c56", "#74487c", "#b07aa8", "#e8b4d4"]


def platform_rows(k=1):
    """« braid_ledge »: its row of the common sheet, (16 k) x (48 k): left knot, middle, right knot. A taut plum cord on
    top (the walkable rows), a braid of three threads under it (gold, turquoise, violet), crossing every 8 pixels; the
    knots at the ends tie them."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS
    # the cord: the first 3 rows, lit on top
    c.paint((0, 0, end, 4), lambda X, Y: ((Y < 3.2) & (X >= 2) & (X < end - 2),
                                          np.where(Y < 1, 4.0, np.where(Y < 2, 3.0, 2.0))), CORDE)
    c.rect(2, 3.2, end - 2, 3.9, CORDE, 0)
    def brin(ph, front_only=False):
        def f(X, Y):
            y = 7.2 + 2.4 * np.sin((X + ph) * 2 * math.pi / TS)
            m = (np.abs(Y - y) < 1.15) & (X >= 4) & (X < end - 4)
            if front_only:
                m &= np.cos((X + ph) * 2 * math.pi / TS) > 0
            # lit on its upper edge
            return m, np.where(Y < y - 0.4, 2.0, np.where(Y < y + 0.5, 1.0, 0.0))
        return f
    strands = [(0.0, ["#a87a20", FILS[0], "#fff0b0"]), (TS / 3, ["#1c8a80", FILS[2], "#b8fff4"]),
               (2 * TS / 3, ["#6a46b0", FILS[6], "#e8dcff"])]
    for ph, ramp in strands:
        c.paint((0, 3, end, 12), brin(ph), ramp)
    for ph, ramp in strands:
        c.paint((0, 3, end, 12), brin(ph, True), ramp)
    for x in (4.0, end - 4.0):   # the knots
        c.disc(x, 5.6, 3.6, CORDE, 1)
        c.disc(x, 5.6, 2.6, CORDE, 2)
        c.disc(x - 0.8, 4.6, 1.0, CORDE, 4)
        c.trait(x, 8.5, x + (1.2 if x < 10 else -1.2), 11.5, 1.0, FILS[0])
        c.trait(x, 8.5, x + (-0.5 if x < 10 else 0.5), 12.0, 0.9, FILS[6])
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#12081a"     # the flesh of the roof: the near plane's fillAbove
FILL_BELOW = "#1a0c22"     # the roots of the floor: the near plane's fillBelow
HX, HY = 330, 176          # where the great heart glows, far away


def degrade(c, stops, k):
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1


def ciel(k):
    """The dark of the chamber, warmer low down; far away the great heart glows, veins of light run out of it."""
    c = Toile(W, H, k, wrap=True)
    degrade(c, [(0, "#0c0612"), (0.45, "#1e0e2a"), (0.8, "#341640"), (1, "#4a1c48")], k)
    rng = np.random.default_rng(119)
    for i in range(14):                       # the veins of light, out of the heart, branching once
        a = 2 * math.pi * (i + 0.4 * rng.random()) / 14
        L = 120 + 160 * rng.random()
        x0, y0 = HX + 30 * math.cos(a), HY + 30 * math.sin(a)
        x1, y1 = HX + L * math.cos(a), HY + L * math.sin(a) * 0.7
        c.trait(x0, y0, x1, y1, 1.6, "#6a2a6e", alpha=0.55)
        b = a + (0.4 if i % 2 else -0.4)
        c.trait((x0 + x1) / 2, (y0 + y1) / 2, (x0 + x1) / 2 + 50 * math.cos(b), (y0 + y1) / 2 + 35 * math.sin(b), 1.0,
                "#6a2a6e", alpha=0.45)
    for r, a in ((96, 0.05), (78, 0.07), (62, 0.1), (48, 0.14)):     # its glow
        c.disc(HX, HY, r, "#e070ff", alpha=a)
    for dx, sx in ((-1, 1), (1, -1)):        # the heart: two lobes and a point, far and soft
        c.disc(HX + 11 * dx, HY - 6, 15, "#b04aa8")
    c.paint((HX - 27, HY - 8, HX + 27, HY + 30), lambda X, Y: (Y >= HY - 6) & (np.abs(X - HX) <= 26 * (1 - (Y - HY + 6) / 34)), "#b04aa8")
    c.disc(HX - 13, HY - 10, 7, "#e48ad8")
    c.disc(HX - 15, HY - 12, 3, "#fbe8ff")
    for _ in range(60):                       # motes of light
        x, y = W * rng.random(), H * rng.random()
        c.disc(x, y, 0.5 + 0.5 * rng.random(), "#f0c8ff", alpha=0.25 + 0.4 * rng.random())
    return c.image()


def cote(c, x, w, colour, top=0, bottom=H):
    """A rib of the vault: a tall arch leaning in from the side, narrower high up."""
    def f(X, Y):
        u = (Y - top) / (bottom - top)
        cx = x + (40 if x < W / 2 else -40) * (1 - u) ** 2
        return (np.abs(X - cx) <= w * (0.45 + 0.55 * u)) & (Y >= top)
    c.paint((x - w - 50, top, x + w + 50, bottom), f, colour)


def loin(k):
    """Far: the ribs of the great vault, dark, and the far floor of braided roots."""
    c = Toile(W, H, k, wrap=True)
    for x, w in ((60, 12), (190, 9), (470, 9), (600, 12)):
        cote(c, x, w, "#22102c", top=10, bottom=330)
    c.paint((0, 0, W, 40), lambda X, Y: Y < 14 + 10 * np.sin(X * 2 * math.pi / 160) ** 2, "#1a0c22")
    c.paint((0, 280, W, H), lambda X, Y: Y > 300 - 8 * np.abs(np.sin(X * 2 * math.pi / 80)), "#28122e")
    return c.image()


def moyen(k):
    """Middle: the eight threads come down from the roof, each with its beads, and bend toward the heart."""
    c = Toile(W, H, k, wrap=True)
    for i, col in enumerate(FILS):
        x0 = 40 + i * 80
        pts = [(x0 + (HX - x0) * 0.6 * t * t, 0 + 300 * t) for t in np.linspace(0, 1, 30)]
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            c.trait(ax, ay, bx, by, 1.6, col, alpha=0.45)
        for t in (0.25, 0.55, 0.8):
            x, y = x0 + (HX - x0) * 0.6 * t * t, 300 * t
            c.disc(x, y, 3.2, col, alpha=0.7)
            c.disc(x - 1, y - 1, 1.0, "#ffffff", alpha=0.6)
    for x in (110, 520):                       # two hanging roots, darker
        c.paint((x - 16, 0, x + 16, 200), lambda X, Y, x=x: (np.abs(X - x - 4 * np.sin(Y / 20)) <= 8 * (1 - Y / 200)) & (Y < 200), "#2c1636")
    return c.image()


def pres(k):
    """Near: the flesh of the roof hangs from the top, the braided roots of the floor fill the bottom; the middle stays
    clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 16, FILL_ABOVE)
    rng = np.random.default_rng(57)
    for i in range(16):                        # the roof's folds, hanging drops of flesh
        x = W * (i + rng.random()) / 16
        long = 24 + 50 * rng.random() ** 1.5
        r = 8 + 10 * rng.random()
        c.paint((x - r - 1, 0, x + r + 1, long + r), lambda X, Y, x=x, r=r, L=long:
                (np.abs(X - x) <= r * np.sqrt(np.clip(1 - (Y / (L + r)) ** 2, 0, 1)) * (1 - 0.6 * Y / (L + r))), FILL_ABOVE)
    for j in range(3):                         # the floor: three roots braided
        ph = j * 40 / 3
        c.paint((0, 300, W, H), lambda X, Y, ph=ph: np.abs(Y - 326 - 10 * np.sin((X + ph) * 2 * math.pi / 40)) < 6, "#26122c")
    c.rect(0, 330, W, H, FILL_BELOW)
    c.paint((0, 300, W, 340), lambda X, Y: np.abs(Y - 326 - 10 * np.sin(X * 2 * math.pi / 40)) < 1.0, "#3e2048")
    return c.image()


def spores(k):
    """Spores in front of everything, hardly there (they drift)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(73)
    for _ in range(40):
        x, y, r = W * rng.random(), 40 + 280 * rng.random(), 0.8 + 1.4 * rng.random()
        c.disc(x, y, r * 2.2, "#f0c8ff", alpha=0.08)
        c.disc(x, y, r, "#fbe8ff", alpha=0.35)
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_spores": spores}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/heart_stone.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_coeur/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/heart_stone.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("braid_ledge")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its braid_ledge is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: braid_ledge: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: braid_ledge: its knots do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_coeur: OK")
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
