#!/usr/bin/env python3
"""L'Outremonde, « Les Jardins à l'envers »: the scenery of the garden that grew from the ceiling, where the rain rises.

* textures/tiles/hanging_loam.png/.json: the walls, beds of dark violet loam whose grass and flowers grow on their UNDERSIDE
  (the garden is upside down): bare earth and pebbles on top, a fringe of moss, blades and little flowers hanging below;
* platform_rows(): the one-way style « garden_trellis », a beam of trellis wood, leaves hanging under it (three cells of
  textures/tiles/platforms.png: left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_jardins/{sky,far,mid,near,fg_pluie}.png, 640 x 360: a sea-green dusk, a whole garden hanging from
  the top (upturned trees, beds, a bower), flowers growing down; in front, the rain that rises (it scrolls upward).

    python3 tools/assetgen/environment/outremonde_jardins.py            the x1 files, into assets/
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
MAP_COLOR = "#5aa886"

# The loam of the walls, from its shade to its lit top; MOSS, the grass that hangs under them; the creatures stay apart.
TERRE = ["#1c1420", "#2a1e2c", "#3a2a3a", "#4c3848", "#5e4858", "#74606c", "#8e7a82", "#a8969a"]
MOUSSE = ["#10261e", "#1a3a2c", "#265440", "#357060", "#4a8c74", "#68a88a", "#8ccaa6", "#b4e6c4"]
FLEURS = ("#ff9cc4", "#e07cff", "#9ff0ff", "#ffe4ee")


def vague(u, p, h):
    """A soft row of bumps along u, period p (a divisor of 16: tiles meet), h high."""
    return h * (0.5 + 0.5 * np.cos(2 * math.pi * u / p))


def mur(c, seed=0):
    """The inside of a bed: its middle tone, a few pebbles and roots inside the tile (its edges stay the middle tone)."""
    c.rect(0, 0, TS, TS, TERRE, 3)
    rng = np.random.default_rng(seed)
    if seed >= 4:  # the first four are most of a wall: plain
        x, y = 3 + 10 * rng.random(), 3 + 10 * rng.random()
        if seed % 2:
            c.paint((x - 2, y - 2, x + 2, y + 2), lambda X, Y: ((X - x) ** 2 / 3.2 + (Y - y) ** 2 / 2.0 <= 1), TERRE, 5)
            c.paint((x - 2, y - 2, x + 2, y + 2), lambda X, Y: ((X - x + 0.6) ** 2 + (Y - y + 0.5) ** 2 <= 0.5), TERRE, 6)
        else:
            c.trait(x, y, min(14, x + 3), min(14, y + 3), 0.9, TERRE, 1)
            c.trait(min(14, x + 3), min(14, y + 3), min(14, x + 3), min(14, y + 5), 0.9, TERRE, 1)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a bed: bare earth on top (a lit edge), moss on the sides, and under it the garden that hangs:
    a fringe of moss, blades of grass hanging, now and then a little flower."""
    top = lambda X: 0.6 + vague(X, 8, 0.6)
    fringe = lambda X: TS - 6.0 + vague(X - 2, 8, 1.6)     # where the moss starts, from the top of the tile
    tips = lambda X: TS - vague(X, 4, 1.4) - vague(X - 1, 16, 0.4)   # where the blades end

    def creux(X, Y):
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > tips(X)
        if gauche:
            m |= X < 0.6 + vague(Y, 8, 0.6)
        if droite:
            m |= X > TS - 0.6 - vague(Y, 8, 0.6)
        for on, cx, cy in ((haut and gauche, 3, 3), (haut and droite, TS - 3, 3), (bas and gauche, 3, TS - 3), (bas and droite, TS - 3, TS - 3)):
            if on:
                q = ((X < cx) if cx == 3 else (X > cx)) & ((Y < cy) if cy == 3 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > 9)
        return m

    def ton(X, Y):
        t = np.full(X.shape, 3.0)
        mo = np.full(X.shape, -1.0)
        if gauche:
            t = np.where(X < 3.0, 4.0, t)
        if droite:
            t = np.where(X > TS - 3.0, 2.0, t)
        if haut:
            t = np.where(Y < top(X) + 3.0, 5.0, t)
            t = np.where(Y < top(X) + 1.5, 7.0, t)
        if bas:
            mo = np.where(Y > fringe(X), np.where(Y > fringe(X) + 3.5, 3.0, 4.0), mo)
            mo = np.where((Y > fringe(X)) & (np.mod(X, 4) < 1.0), 5.0, mo)   # a lit blade every 4 pixels
        return t, mo

    def earth(X, Y):
        t, mo = ton(X, Y)
        return mo < 0, t

    def moss(X, Y):
        t, mo = ton(X, Y)
        return mo >= 0, np.maximum(mo, 0)
    c.paint((0, 0, TS, TS), earth, TERRE)
    c.paint((0, 0, TS, TS), moss, MOUSSE)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a little light, or a little shade, where the bed turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            TERRE, 5 if top else 1)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what lies on the beds: row 12 is the top of the ground. The garden grows underneath: on top, only what has fallen.
def d_caillou(c, x=8):
    """A pebble, half sunk."""
    c.paint((x - 4, 8, x + 4, 13), lambda X, Y: (((X - x) / 3.0) ** 2 + ((Y - 12) / 2.4) ** 2 <= 1) & (Y < 12.5), TERRE, 6)
    c.disc(x - 1, 10.8, 0.7, TERRE, 7)


def d_petale(c, x=8, col="#ff9cc4"):
    """A petal fallen upward... and stuck there."""
    c.paint((x - 3, 9, x + 3, 13), lambda X, Y: (((X - x) / 2.6) ** 2 + ((Y - 11.6) / 1.1) ** 2 <= 1), col)


def d_goutte(c):
    """Two drops of the rain that rises, just leaving the ground."""
    for x, y in ((6, 9.5), (10.5, 7.5)):
        c.paint((x - 2, y - 3, x + 2, y + 2), lambda X, Y, x=x, y=y: ((X - x) ** 2 + (Y - y) ** 2 <= 1.4) |
                ((Y < y) & (Y > y - 2.6) & (np.abs(X - x) < (Y - y + 2.6) * 0.45)), "#9ff0ff")


def d_pousse(c):
    """A sprout bent down by the upside-down sky: it grows toward the floor it came from."""
    c.trait(8, 12.5, 8, 8, 0.9, MOUSSE, 5)
    c.trait(8, 8, 10.5, 9.5, 0.9, MOUSSE, 6)


def d_tige(c):
    """A stalk broken off a hanging flower."""
    c.trait(4, 12, 12, 11, 0.9, MOUSSE, 4)
    c.disc(12.5, 11, 1.3, "#e07cff")


DECORS = [d_caillou, lambda c: d_caillou(c, 5), d_petale, lambda c: d_petale(c, 10, "#ffe4ee"), d_goutte, d_pousse, d_tige,
          lambda c: (d_caillou(c, 4), d_petale(c, 11, "#e07cff"))]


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


META = {"texture": "textures/tiles/hanging_loam.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
BOIS = ["#2a1c16", "#44302c", "#6c4c3c", "#9a7458", "#c8a888"]


def platform_rows(k=1):
    """« garden_trellis »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A beam of trellis
    wood, lit on top, a lath crossing under it every 8 pixels, leaves hanging from it."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def poutre(X, Y):
        inside = (Y >= 0) & (Y < 5) & (X >= 1) & (X < end - 1)
        t = np.where(Y < 1.2, 4.0, np.where(Y < 3, 3.0, 2.0))
        return inside, t
    c.paint((0, 0, end, TS), poutre, BOIS)
    for x0 in range(4, end - 2, 8):   # the laths, crossed under the beam
        c.trait(x0 - 2.5, 5, x0 + 2.5, 10, 0.9, BOIS, 1)
        c.trait(x0 + 2.5, 5, x0 - 2.5, 10, 0.9, BOIS, 2)
    for x0 in range(2, end - 2, 8):   # a leaf hanging every 8 pixels
        c.paint((x0 - 2, 4, x0 + 3, 14), lambda X, Y, x0=x0: (((X - x0) / 1.8) ** 2 + ((Y - 10) / 3.2) ** 2 <= 1), MOUSSE, 4)
        c.trait(x0, 5, x0, 12, 0.6, MOUSSE, 6)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#0c1a18"     # the dark of the beds above: the near plane's fillAbove
FILL_BELOW = "#10221e"     # the floor of the garden below: the near plane's fillBelow


def ciel(k):
    """A sea-green dusk, lighter low down where the rain comes from; motes of dew."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#0c1a1c"), (0.45, "#163a3a"), (0.8, "#2a5e58"), (1, "#5a8e7c")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    rng = np.random.default_rng(238)
    for _ in range(60):
        x, y = W * rng.random(), 120 + 240 * rng.random()
        c.disc(x, y, 0.5 + 0.5 * rng.random(), "#c8fff4", alpha=0.3 + 0.4 * rng.random())
    for r, a in ((70, 0.05), (50, 0.08), (36, 0.1)):        # a pale glow far below, where the rain rises from
        c.disc(220, 330, r, "#9ff0ff", alpha=a)
    return c.image()


def arbre(c, x, y, h, colour, rng):
    """An upturned tree hanging from the top: its roots up at y, its trunk going down, its crown a cloud of leaves below."""
    c.trait(x, y, x + (rng.random() - 0.5) * 6, y + h * 0.6, 2.0 + h * 0.04, colour)
    for i in range(3):
        c.trait(x, y + 2, x + (i - 1) * h * 0.25, y - 4, 1.2, colour)
    cx, cy = x + (rng.random() - 0.5) * 6, y + h * 0.7
    c.steam([(cx + (i - 2) * h * 0.1, cy + (rng.random() - 0.3) * h * 0.15, h * (0.12 + 0.08 * rng.random())) for i in range(5)],
            colour, 1.0)


def loin(k):
    """Far: a row of small upturned trees hanging from a strip of earth, high up; the rest open."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 30, "#10282a")
    rng = np.random.default_rng(311)
    for i in range(9):
        arbre(c, W * (i + 0.2 + 0.6 * rng.random()) / 9, 28, 40 + 30 * rng.random(), "#18383a", rng)
    return c.image()


def moyen(k):
    """Middle: hanging beds with their flowers growing down, and a bower of trellis between them."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(312)
    for x, y, w in ((90, 70, 70), (330, 96, 90), (540, 60, 60)):
        c.paint((x - w, y - 20, x + w, y + 14), lambda X, Y, x=x, y=y, w=w: (Y < y + 6 * np.cos((X - x) / w * 1.4)) & (np.abs(X - x) < w) & (Y > y - 20), "#1e3e3a")
        for j in range(int(w / 6)):
            u = x - w + 4 + j * 12 * rng.random() + j * 2
            if abs(u - x) < w - 4:
                L = 10 + 26 * rng.random()
                c.trait(u, y + 4, u + (rng.random() - 0.5) * 4, y + L, 1.2, "#2a5a50")
                c.disc(u, y + L + 1.5, 2.2, ("#7a4870", "#5a3e78", "#3e6a78")[j % 3])
    for x in (210, 450):   # two arches of trellis, upside down: their feet up
        c.trait(x - 24, 40, x - 24, 120, 2.0, "#2a3a34")
        c.trait(x + 24, 40, x + 24, 120, 2.0, "#2a3a34")
        c.paint((x - 26, 110, x + 26, 150), lambda X, Y, x=x: (np.abs(np.hypot(X - x, Y - 120) - 24) < 1.2) & (Y > 120), "#2a3a34")
    return c.image()


def pres(k):
    """Near: vines and hanging grass from the top, upturned flowers; tall blades at the bottom bent by the rising rain."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 12, FILL_ABOVE)
    rng = np.random.default_rng(313)
    for i in range(22):
        x = W * (i + rng.random()) / 22
        L = 24 + 80 * rng.random() ** 1.4
        c.trait(x, 0, x + 8 * (rng.random() - 0.5), L, 1.6 + 2 * rng.random(), FILL_ABOVE)
        if i % 2 == 0:
            c.paint((x - 6, L - 4, x + 8, L + 10), lambda X, Y, x=x, L=L: (((X - x) / 4.5) ** 2 + ((Y - L - 3) / 5.5) ** 2 <= 1), "#3a2440")
    for i in range(30):
        x = W * (i + rng.random()) / 30
        hgt = 14 + 30 * rng.random()
        c.trait(x, H, x + 4 * (rng.random() - 0.5), H - hgt, 2.0, "#183028")
    c.rect(0, 348, W, H, FILL_BELOW)
    return c.image()


def pluie(k):
    """The rain that rises, in front of everything: thin pale streaks, hardly there (the plane scrolls upward)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(314)
    for _ in range(90):
        x, y, L = W * rng.random(), H * rng.random(), 4 + 6 * rng.random()
        if y - L > 1:
            c.trait(x, y, x, y - L, 0.8, "#c8fff4", alpha=0.35)
            c.disc(x, y - L, 0.9, "#e8fdff", alpha=0.45)
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_pluie": pluie}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/hanging_loam.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_jardins/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/hanging_loam.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("garden_trellis")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its garden_trellis is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: garden_trellis: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: garden_trellis: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_jardins: OK")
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
