#!/usr/bin/env python3
"""L'Outremonde, « La Mer de nuages »: the scenery of the region under the Racines suspendues (the forest hangs over the void).

* textures/tiles/cloud_bank.png/.json: the walls, dense cloud banks, lit from above, white on top and violet below;
* platform_rows(): the one-way style « cloud_puff », a small flat cloud (three cells of textures/tiles/platforms.png:
  left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_nuages/{sky,far,mid,near,fg_brume}.png, 640 x 360: a dusk sky, its moons, far islands, banks of
  cloud, and the roots of the forest above; the wisps in front drift.

    python3 tools/assetgen/environment/outremonde_nuages.py            the x1 files, into assets/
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

from outremonde_conduits import Toile, mix, rgb, trame

ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets")
TS = 16
W, H = 640, 360
MAP_COLOR = "#a8a6e8"

# The cloud of the walls, from its shade to its lit top: the creatures and Nova stay darker than its middle or brighter.
NUE = ["#2e3566", "#414c86", "#5866a4", "#7382c0", "#93a2d8", "#b6c3ea", "#d8e0f6", "#f4f7ff"]


def bosse(u, r, h):
    """The height of a row of round bumps along u: one every 2 r pixels, `h` high, a hollow at u = 0 (period 16 when
    2 r divides 16: tiles meet)."""
    q = np.mod(u, 2 * r) - r
    return h * np.sqrt(np.clip(1 - (q / r) ** 2, 0, 1))


def mur(c, seed=0):
    """The inside of a bank: its middle tone, two soft round shapes of light and shade inside the tile (its edges stay
    the middle tone: tiles meet whatever their neighbours)."""
    c.rect(0, 0, TS, TS, NUE, 3)
    rng = np.random.default_rng(seed)
    for _ in range(1 if seed >= 4 else 0):  # the first four are most of a wall: plain; the others a puff's lit crown
        x, y, r = 4 + 8 * rng.random(), 9 + 3 * rng.random(), 4.5 + 2 * rng.random()
        c.paint((1, 1, 15, 15), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= r * r) & ((X - x) ** 2 + (Y - y) ** 2 >= (r - 1) ** 2)
                & (Y < y - 1.5) & (X > 1) & (X < 15) & (Y > 1) & (Y < 15), NUE, 4)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a wall: a bright top of round bumps, a shaded belly of bumps, scalloped sides; the corners
    rounded."""
    top = lambda X: 3.6 - bosse(X, 4, 3.6)           # where the cloud starts, from the top of the tile
    belly = lambda X: TS - 2.6 + bosse(X - 4, 4, 2.6)  # where it ends at the bottom

    def creux(X, Y):  # what is cut away (transparent)
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < 2.0 - bosse(Y, 4, 2.0)
        if droite:
            m |= X > TS - 2.0 + bosse(Y, 4, 2.0)
        for on, cx, cy in ((haut and gauche, 5, 5), (haut and droite, TS - 5, 5), (bas and gauche, 5, TS - 5), (bas and droite, TS - 5, TS - 5)):
            if on:
                q = ((X < cx) if cx == 5 else (X > cx)) & ((Y < cy) if cy == 5 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > 25)
        return m

    def ton(X, Y):
        t = np.full(X.shape, 3.0)
        if gauche:
            t = np.where(X < 4.0 - bosse(Y, 4, 2.0), 4.0, t)
        if droite:
            t = np.where(X > TS - 4.0 + bosse(Y, 4, 2.0), 2.0, t)
        if bas:
            t = np.where(Y > belly(X) - 1.5, 1.0, np.where(Y > belly(X) - 4.0, 2.0, t))
        if haut:
            t = np.where(Y < top(X) + 6.0, 4.0, t)
            t = np.where(Y < top(X) + 3.5, 5.0, t)
            t = np.where(Y < top(X) + 2.0, 6.0, t)
            t = np.where(Y < top(X) + 1.0, 7.0, t)
        return t

    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), ton(X, Y)), NUE)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a little light, or a little shade, where the bank turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            NUE, 5 if top else 2)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what stands on the walls: row 12 is the top of the ground
def d_touffe(c, x=8, h=4.0):
    """A small wisp sitting on the bank."""
    for dx, r in ((-2.2, h * 0.55), (0, h * 0.8), (2.4, h * 0.6)):
        c.paint((x + dx - r - 1, 12 - 2 * r - 1, x + dx + r + 1, 13), lambda X, Y, a=x + dx, r=r:
                (((X - a) ** 2 + (Y - 12.5 + r) ** 2 <= r * r) & (Y < 12.5), np.where(Y < 12.5 - r, 7.0, 6.0)), NUE)


def d_pierre(c):
    """A pebble of moonstone, half sunk."""
    c.paint((4, 8, 12, 13), lambda X, Y: (((X - 8) / 3.2) ** 2 + ((Y - 12) / 2.6) ** 2 <= 1) & (Y < 12.5), "#8ea0d0")
    c.paint((4, 8, 12, 13), lambda X, Y: (((X - 8.6) / 2.2) ** 2 + ((Y - 12.4) / 1.6) ** 2 <= 1) & (Y < 12.5), "#5d6a9a")
    c.disc(7, 10.6, 0.8, "#f4f8ff")


def d_plume(c):
    """A feather fallen from the flocks of the archipelago."""
    c.trait(4, 12, 12, 8, 1.0, "#e8e6ff")
    for i in range(5):
        u = 4.8 + i * 1.5
        v = 12 - (u - 4) * 0.5
        c.trait(u, v, u + 0.8, v - 1.8, 0.8, "#c9c6f2")


def d_eclat(c):
    """A pale glint, a star caught in the cloud."""
    c.rect(7.5, 6, 8.5, 12, "#ffffff", alpha=0.85)
    c.rect(5, 8.5, 11, 9.5, "#ffffff", alpha=0.85)
    c.disc(8, 9, 1.2, "#fff6d8")


def d_rosee(c):
    """Three drops of dew."""
    for x, r in ((5, 1.2), (8.5, 1.6), (11.5, 1.0)):
        c.disc(x, 12.4 - r, r, "#9fc4ff")
        c.disc(x - r * 0.35, 12.4 - r * 1.35, r * 0.35, "#f0f8ff")


DECORS = [d_touffe, lambda c: d_touffe(c, 6, 3.0), lambda c: d_touffe(c, 10, 5.0), d_pierre, d_plume, d_eclat, d_rosee,
          lambda c: (d_touffe(c, 4, 2.6), d_touffe(c, 11, 3.4))]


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


META = {"texture": "textures/tiles/cloud_bank.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« cloud_puff »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A small flat cloud,
    white on top, a bumpy belly every 8 pixels."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def nuage(X, Y):
        belly = 9.5 + 1.8 * np.abs(np.sin((X - 2) * math.pi / 8))
        belly = belly - 1.3 * np.clip(6 - X, 0, None) - 1.3 * np.clip(X - (end - 6), 0, None)  # the ends taper under a flat top
        inside = (Y >= 0) & (Y < belly) & (X >= 2) & (X < end - 2)
        t = np.where(Y < 2, 7.0, np.where(Y < 4, 6.0, np.where(Y < belly - 3, 5.0, np.where(Y < belly - 1.5, 4.0, 3.0))))
        return inside, t
    c.paint((0, 0, end, TS), nuage, NUE)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#120f2a"     # the dark of the forest above: the near plane's fillAbove
FILL_BELOW = "#4a3f86"     # the deep of the sea of clouds: the near plane's fillBelow


def ciel(k):
    """Dusk under the forest: indigo high up, rose low down, stars, a great moon and two small ones."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#120f2e"), (0.4, "#26205a"), (0.72, "#55407e"), (1, "#a86c8e")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    rng = np.random.default_rng(235)
    for _ in range(70):
        x, y = W * rng.random(), 200 * rng.random() ** 1.4
        c.disc(x, y, 0.5 + 0.5 * rng.random(), "#fff4e0", alpha=0.5 + 0.5 * rng.random())
    for r, a in ((78, 0.06), (64, 0.08), (54, 0.12)):        # the great moon's halo
        c.disc(462, 96, r, "#d8c8ff", alpha=a)
    c.disc(462, 96, 44, "#efe6d4")
    for x, y, r in ((448, 84, 9), (478, 110, 6), (470, 76, 4), (444, 112, 4)):
        c.disc(x, y, r, "#d6cbb8")
        c.disc(x + r * 0.25, y + r * 0.25, r * 0.7, "#e3d9c6")
    c.paint((410, 46, 512, 146), lambda X, Y: ((X - 462) ** 2 + (Y - 96) ** 2 <= 44 ** 2) & ((X - 478) ** 2 + (Y - 84) ** 2 > 46 ** 2),
            "#2a2350", alpha=0.35)                                 # its shaded side
    for x, y, r in ((128, 58, 11), (566, 196, 6)):
        c.disc(x, y, r * 1.8, "#c8b8ff", alpha=0.1)
        c.disc(x, y, r, "#dcd4ee")
        c.disc(x + r * 0.3, y - r * 0.2, r * 0.75, "#ece6f6")
    return c.image()


def banc(seed, n, y, dy, r0, r1):
    rng = np.random.default_rng(seed)
    return [(W * (i + 0.3 + 0.5 * rng.random()) / n, y + dy * (rng.random() - 0.5) * 2, r0 + (r1 - r0) * rng.random()) for i in range(n)]


def ile(c, x, y, w, colour, roots):
    """A floating island: a flat top, a rock that narrows down, its roots hanging."""
    c.paint((x - w, y - 3, x + w, y + w), lambda X, Y: (Y >= y - 2) & (np.abs(X - x) <= w * (1 - (Y - y) / w) ** 0.8) & (Y < y + w), colour)
    for i in range(roots):
        u = x - w * 0.6 + w * 1.2 * (i + 0.5) / roots
        c.trait(u, y + 2, u + (i % 2 - 0.5) * 2, y + w * 0.7 + 4 * (i % 3), 1.0, colour)


def loin(k):
    """Far: the horizon of the sea of clouds, and the islands of the archipelago, small."""
    c = Toile(W, H, k, wrap=True)
    for x, y, w in ((84, 170, 10), (250, 150, 6), (380, 190, 14), (540, 160, 8)):
        ile(c, x, y, w, "#3b2f66", 4)
    c.steam(banc(31, 15, 262, 10, 18, 34), "#7a5f9e", 0.55, floor=272)
    c.steam(banc(32, 13, 292, 10, 22, 40), "#8e6aa6", 0.7, floor=300)
    return c.image()


def moyen(k):
    """Middle: big banks, their tops caught by the light of the moon; a larger island."""
    c = Toile(W, H, k, wrap=True)
    ile(c, 180, 168, 22, "#2a2152", 6)
    c.steam([(150, 160, 9), (168, 156, 12), (196, 160, 8)], "#6a5ca0", 0.8)
    c.steam(banc(41, 10, 280, 14, 26, 50), "#5c4f96", 0.85, floor=296)
    c.steam(banc(42, 9, 274, 12, 22, 40), "#8a7cc0", 0.35)
    return c.image()


def pres(k):
    """Near: the roots of the forest above hang from the top, the sea of clouds fills the bottom; the middle stays clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 14, FILL_ABOVE)
    rng = np.random.default_rng(51)
    for i in range(18):
        x = W * (i + rng.random()) / 18
        long = 30 + 70 * rng.random() ** 1.5
        c.trait(x, 0, x + 6 * (rng.random() - 0.5), long, 2.6 + 3 * rng.random(), FILL_ABOVE)
        if i % 3 == 0:
            c.trait(x, long * 0.6, x + 14 * (rng.random() - 0.5), long * 0.6 + 26, 1.4, FILL_ABOVE)
    c.steam(banc(52, 11, 330, 10, 26, 46), "#3f3678", 1.0, floor=338)
    c.steam(banc(53, 9, 318, 8, 20, 36), "#6d62a8", 0.35)
    c.rect(0, 340, W, H, FILL_BELOW)
    c.rect(0, 338, W, 340, "#3f3678")
    return c.image()


def brume(k):
    """The wisps in front of everything, low over the sea, hardly there (they drift)."""
    c = Toile(W, H, k, wrap=True)
    for seed, y, a in ((61, 236, 0.08), (62, 262, 0.08)):
        rng = np.random.default_rng(seed)
        puffs = []
        for x in (70, 280, 500):
            x += 60 * rng.random()
            for i in range(7):
                u = i / 6 * 2 - 1
                puffs.append((x + 60 * u, y + 10 * rng.random(), 6 + 14 * (1 - u * u) + 4 * rng.random()))
        c.steam(puffs, "#e6e0ff", a)
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_brume": brume}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/cloud_bank.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_nuages/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/cloud_bank.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("cloud_puff")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its cloud_puff is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: cloud_puff: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: cloud_puff: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_nuages: OK")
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
