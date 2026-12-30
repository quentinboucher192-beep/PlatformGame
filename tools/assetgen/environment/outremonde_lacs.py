#!/usr/bin/env python3
"""L'Outremonde, « Les Lacs du dessous »: the scenery of the drowned caves under the Forge (pale limestone, still water).

* textures/tiles/pale_limestone.png/.json: the walls, a limestone gnawed by the water, lit from above (the light of the
  region always comes from the top), pores and flutes, its belly darker where the water has licked it;
* platform_rows(): the one-way style « calcite_ledge », a shelf of calcite with a fringe of small stalactites (three
  cells of textures/tiles/platforms.png: left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_lacs/{sky,far,mid,near,fg_gouttes}.png, 640 x 360: the vault of a cave lit by shafts from above,
  far pillars over a lake, nearer columns, the stalactites of the ceiling and the still water at the bottom; drops and
  mist drift in front (the plane scrolls).

The region's signs (docs/OUTREMONDE.md, « Les Lacs du dessous »): milky grey mauve and gnawed limestone, the light from
above; the coral is kept for the hearts: no red, no pink in these drawings.

    python3 tools/assetgen/environment/outremonde_lacs.py            the x1 files, into assets/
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
MAP_COLOR = "#7fb0c8"

# The limestone, from its wet shade to its lit top (grey mauve to bone): Nova and the creatures read against its middle.
CALCAIRE = ["#22202e", "#34303f", "#4a4554", "#615b6a", "#7a7482", "#958f9a", "#b4afb4", "#d6d2cc"]
EAU = ["#0e1a26", "#14283a", "#1d3a50", "#2a5068", "#3d6a82", "#5a879c", "#86aab8", "#c4dce2"]


def vague(u, p, h):
    """A gnawed edge along u: a smooth bump `h` high, period `p` (a divisor of 16: tiles meet)."""
    return h * (0.5 - 0.5 * np.cos(2 * math.pi * u / p))


def mur(c, seed=0):
    """The inside of the rock: its middle tone, flutes of the water running down, a few pores (none touching the edges:
    tiles meet whatever their neighbours)."""
    c.rect(0, 0, TS, TS, CALCAIRE, 3)
    rng = np.random.default_rng(seed + 17)
    if seed >= 4:  # the first four are most of a wall: plain
        x = 3 + 10 * rng.random()
        c.trait(x, 2, x + rng.random() - 0.5, 14, 1.0, CALCAIRE, 2)  # a flute
        c.trait(x + 0.8, 2.5, x + 0.8, 13, 0.6, CALCAIRE, 4)
    for _ in range(seed % 3):
        x, y, r = 3 + 10 * rng.random(), 3 + 10 * rng.random(), 0.8 + 0.8 * rng.random()
        c.disc(x, y, r, CALCAIRE, 1)  # a pore
        c.disc(x - r * 0.4, y - r * 0.5, r * 0.4, CALCAIRE, 5)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a wall: a lit top, bitten into soft bumps; a wet belly; flaked sides; the corners rounded."""
    top = lambda X: 1.6 - vague(X, 8, 1.2)            # where the rock starts, from the top of the tile
    belly = lambda X: TS - 1.4 + vague(X - 4, 16, 1.2)  # where it ends at the bottom

    def creux(X, Y):  # what is cut away (transparent)
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < 1.2 - vague(Y, 8, 1.0)
        if droite:
            m |= X > TS - 1.2 + vague(Y, 8, 1.0)
        for on, cx, cy in ((haut and gauche, 3, 3), (haut and droite, TS - 3, 3), (bas and gauche, 3, TS - 3), (bas and droite, TS - 3, TS - 3)):
            if on:
                q = ((X < cx) if cx == 3 else (X > cx)) & ((Y < cy) if cy == 3 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > 9)
        return m

    def ton(X, Y):
        t = np.full(X.shape, 3.0)
        if gauche:
            t = np.where(X < 3.5 - vague(Y, 8, 1.2), 4.0, t)
        if droite:
            t = np.where(X > TS - 3.5 + vague(Y, 8, 1.2), 2.0, t)
        if bas:
            t = np.where(Y > belly(X) - 1.5, 0.0, np.where(Y > belly(X) - 4.0, 1.0, t))
        if haut:
            t = np.where(Y < top(X) + 5.0, 4.0, t)
            t = np.where(Y < top(X) + 3.0, 5.0, t)
            t = np.where(Y < top(X) + 1.8, 6.0, t)
            t = np.where(Y < top(X) + 0.9, 7.0, t)
        return t

    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), ton(X, Y)), CALCAIRE)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a little light, or a little shade, where the rock turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            CALCAIRE, 5 if top else 1)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what stands on the walls: row 12 is the top of the ground
def d_stalagmite(c, x=8, h=5.0):
    """A small stalagmite, pale at its tip."""
    c.paint((x - 3, 12 - h - 1, x + 3, 13), lambda X, Y: (np.abs(X - x) <= 2.4 * (Y - (12.5 - h)) / h) & (Y < 12.5) & (Y > 12.5 - h),
            CALCAIRE, 5)
    c.trait(x - 0.4, 12.5 - h + 1, x - 0.4, 12, 0.6, CALCAIRE, 7)


def d_galet(c):
    """A pebble worn smooth by the water."""
    c.paint((4, 8, 12, 13), lambda X, Y: (((X - 8) / 3.4) ** 2 + ((Y - 12) / 2.2) ** 2 <= 1) & (Y < 12.5), CALCAIRE, 4)
    c.disc(7, 10.8, 0.8, CALCAIRE, 7)


def d_perle(c):
    """A cave pearl in its little cup."""
    c.paint((4, 9, 12, 13), lambda X, Y: (((X - 8) / 3.6) ** 2 + ((Y - 12.6) / 1.6) ** 2 <= 1) & (Y < 12.5), CALCAIRE, 2)
    c.disc(8, 10.6, 1.6, "#e8e6ee")
    c.disc(7.5, 10.1, 0.6, "#ffffff")


def d_flaque(c):
    """A puddle left in a hollow, a gleam of the light above."""
    c.rect(3, 11.5, 13, 12.5, EAU, 4)
    c.rect(5, 11.5, 8, 12, EAU, 7)


def d_mousse(c):
    """A pale moss of the dark, three tufts."""
    for x, h in ((5, 1.6), (8, 2.4), (11, 1.4)):
        c.disc(x, 12.5 - h * 0.5, h * 0.7, "#8fa8a0")
        c.disc(x - 0.3, 12.2 - h * 0.7, h * 0.3, "#c4d6cc")


DECORS = [d_stalagmite, lambda c: d_stalagmite(c, 5, 3.0), lambda c: d_stalagmite(c, 11, 6.0), d_galet, d_perle, d_flaque,
          d_mousse, lambda c: (d_stalagmite(c, 4, 2.6), d_galet(c))]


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


META = {"texture": "textures/tiles/pale_limestone.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« calcite_ledge »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A shelf of calcite,
    its top lit, a fringe of small stalactites under it every 8 pixels."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def dalle(X, Y):
        dent = 6.5 + 3.5 * np.clip(1 - np.abs(np.mod(X - 4, 8) - 4) / 2.2, 0, None)  # a stalactite every 8 pixels
        dent = dent - 0.8 * np.clip(6 - X, 0, None) - 0.8 * np.clip(X - (end - 6), 0, None)  # the ends taper under a flat top
        inside = (Y >= 0) & (Y < dent) & (X >= 1.5) & (X < end - 1.5)
        t = np.where(Y < 1.5, 7.0, np.where(Y < 3, 6.0, np.where(Y < 5, 4.0, np.where(Y < dent - 1.5, 3.0, 2.0))))
        return inside, t
    c.paint((0, 0, end, TS), dalle, CALCAIRE)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#0c1018"     # the dark of the vault: the near plane's fillAbove
FILL_BELOW = "#0e1a26"     # the deep of the lake: the near plane's fillBelow


def ciel(k):
    """The vault of the cave: dark at the top, a little light coming down in shafts, the haze over the water low down."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#0c1018"), (0.45, "#162232"), (0.8, "#22384a"), (1, "#30505e")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    for x, w, a in ((96, 26, 0.06), (300, 40, 0.07), (470, 22, 0.05), (580, 30, 0.06)):  # the shafts from above
        c.paint((x - w - 60, 0, x + w + 60, H), lambda X, Y, x=x, w=w: np.abs(X - x - Y * 0.18) < w * (0.4 + Y / H),
                "#b8d4dc", alpha=a)
    rng = np.random.default_rng(199)
    for _ in range(40):  # motes of calcite caught in the light
        c.disc(W * rng.random(), 40 + 220 * rng.random(), 0.5 + 0.4 * rng.random(), "#dce8ea", alpha=0.3 + 0.4 * rng.random())
    return c.image()


def pilier(c, x, w, y0, y1, colour):
    """A column of limestone from the vault to the water: wider at both ends, waisted in its middle."""
    def f(X, Y):
        u = (Y - y0) / max(1, y1 - y0)
        half = w * (0.55 + 0.45 * (2 * u - 1) ** 2)
        return (np.abs(X - x) <= half) & (Y >= y0) & (Y <= y1)
    c.paint((x - w - 1, y0, x + w + 1, y1 + 1), f, colour)


def stalactites(c, seed, n, y, long0, long1, w0, w1, colour):
    rng = np.random.default_rng(seed)
    for i in range(n):
        x, lg, w = W * (i + rng.random()) / n, long0 + (long1 - long0) * rng.random() ** 1.5, w0 + (w1 - w0) * rng.random()
        c.paint((x - w - 1, y - 1, x + w + 1, y + lg + 1),
                lambda X, Y, x=x, lg=lg, w=w: (np.abs(X - x) <= w * (1 - (Y - y) / lg)) & (Y >= y - 1) & (Y <= y + lg), colour)


def eau(c, y, colour, reflet, alpha=1.0):
    """The still water from y down: its line, a few long gleams of the light above."""
    c.rect(0, y, W, H, colour, alpha=alpha)
    rng = np.random.default_rng(int(y))
    for _ in range(9):
        x, l = W * rng.random(), 20 + 50 * rng.random()
        c.rect(x, y + 3 + 18 * rng.random(), x + l, y + 4 + 18 * rng.random(), reflet, alpha=0.35 * alpha)
    c.rect(0, y, W, y + 1, reflet, alpha=0.6 * alpha)


def loin(k):
    """Far: the end of the lake, slim pillars in the haze."""
    c = Toile(W, H, k, wrap=True)
    for x, w in ((60, 7), (190, 4), (300, 9), (430, 5), (560, 8)):
        pilier(c, x, w, 0, 262, "#243446")
    stalactites(c, 71, 26, 0, 18, 60, 3, 6, "#1c2838")
    eau(c, 262, "#1c3040", "#6c8ea0")
    return c.image()


def moyen(k):
    """Middle: thick columns, a ledge of rock sinking into the lake, their feet in the water."""
    c = Toile(W, H, k, wrap=True)
    for x, w in ((140, 16), (390, 22), (600, 12)):
        pilier(c, x, w, 0, 290, "#1a2634")
    c.paint((200, 250, 340, 292), lambda X, Y: Y >= 292 - 42 * np.clip(1 - np.abs(X - 270) / 70, 0, 1) ** 0.6, "#1a2634")
    stalactites(c, 81, 14, 0, 30, 90, 5, 10, "#16202c")
    eau(c, 290, "#142838", "#5a7c90")
    return c.image()


def pres(k):
    """Near: the stalactites of the ceiling hang from the top, the water fills the bottom; the middle stays clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 12, FILL_ABOVE)
    stalactites(c, 91, 16, 10, 24, 80, 6, 14, FILL_ABOVE)
    eau(c, 326, "#10202e", "#4a6a7e")
    c.rect(0, 344, W, H, FILL_BELOW)
    return c.image()


def gouttes(k):
    """In front of everything: a thin mist over the water and drops falling from the vault, hardly there (they drift)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(101)
    puffs = []
    for x in (60, 260, 470):
        x += 60 * rng.random()
        for i in range(7):
            u = i / 6 * 2 - 1
            puffs.append((x + 60 * u, 300 + 8 * rng.random(), 6 + 12 * (1 - u * u) + 4 * rng.random()))
    c.steam(puffs, "#d8e8ee", 0.07)
    for _ in range(14):
        x, y = W * rng.random(), 30 + 220 * rng.random()
        c.trait(x, y, x, y + 4, 0.8, "#cfe4ea", alpha=0.35)
        c.disc(x, y + 4.5, 0.9, "#e8f4f6", alpha=0.45)
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_gouttes": gouttes}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/pale_limestone.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_lacs/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/pale_limestone.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("calcite_ledge")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its calcite_ledge is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: calcite_ledge: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: calcite_ledge: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_lacs: OK")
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
