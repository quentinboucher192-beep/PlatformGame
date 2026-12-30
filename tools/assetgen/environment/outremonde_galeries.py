#!/usr/bin/env python3
"""L'Outremonde, « Les Galeries de poussière »: the scenery of the region of dust and silk, in the dark.

* textures/tiles/packed_dust.png/.json: the walls, dust packed in thin layers, grey-brown, a fringe of loose dust on top,
  threads of silk hanging under them; here and there a cocoon, a wing of a moth, a burrow;
* platform_rows(): the one-way style « silk_beam », a beam of packed dust bound in silk (three cells of
  textures/tiles/platforms.png: left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_galeries/{sky,far,mid,near,fg_poussiere}.png, 640 x 360: the dark of the galleries, the mouths
  of far tunnels with a cold glow deep inside, pillars of dust and their webs, great webs hanging from the top and drifts
  of dust at the bottom; motes of dust drift in front.

    python3 tools/assetgen/environment/outremonde_galeries.py            the x1 files, into assets/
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
MAP_COLOR = "#c4b49a"

# The packed dust of the walls, from its shade to its lit top: the creatures (pale dust, cold glow) stay apart from it.
POUSSIERE = ["#1a1612", "#2a241e", "#3a322a", "#4b4137", "#5e5245", "#766857", "#93846f", "#b4a68e"]
SOIE = ["#5c5866", "#8a8696", "#c4c0cc", "#ecebf0"]
LUEUR = "#c8d0ff"


def strates(Y, seed=0):
    """The layers of the dust: a tone a little lighter or darker every 3 or 4 rows, the same at every x (16-periodic in y:
    the tiles meet)."""
    k = np.floor(np.mod(Y, TS)).astype(int)
    table = np.array([0, 0, 0.6, 0, -0.5, 0, 0, 0.5, 0, 0, -0.5, 0, 0.6, 0, 0, -0.4], np.float32)
    return table[np.mod(k + 5 * seed, TS)]


def mur(c, seed=0):
    """The inside of a wall: its layers, and (variants) a few grains; its edges stay plain layers (tiles meet whatever
    their neighbours)."""
    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), 3.0 + strates(Y)), POUSSIERE)
    rng = np.random.default_rng(seed)
    for _ in range(0 if seed < 4 else 3):  # the first four are most of a wall: plain layers; the others a few grains
        x, y = 2 + 12 * rng.random(), 2 + 12 * rng.random()
        c.rect(math.floor(x), math.floor(y), math.floor(x) + 1, math.floor(y) + 1, POUSSIERE, 5 if rng.random() < 0.5 else 1)


def v_cocon(c):
    """A cocoon caught in the dust, pale, its silk wound round."""
    mur(c, 5)
    c.paint((4, 3, 12, 13), lambda X, Y: (((X - 8) / 3.0) ** 2 + ((Y - 8) / 4.4) ** 2 <= 1,
                                           np.where(X < 7.5, 2.0, 1.0) + np.where(np.mod(Y + X * 0.4, 3) < 1, 0.0, 0.0)), SOIE)
    for y in (5.5, 8.0, 10.5):
        c.trait(5.6, y, 10.4, y + 1.2, 0.8, SOIE, 3)


def v_aile(c):
    """The wing of a moth, long dead, its scales gone grey."""
    mur(c, 6)
    c.paint((2, 3, 14, 13), lambda X, Y: ((X - 3) * 0.55 + 2 > np.abs(Y - 8) * 1.1) & (X < 13.5) & (X > 3), "#6e6458")
    c.trait(3.5, 8, 13, 5.5, 0.8, "#93846f")
    c.trait(3.5, 8, 12.5, 10.5, 0.8, "#93846f")
    c.disc(10, 8, 1.2, "#3a322a")


def v_terrier(c):
    """A burrow: a small dark hole, its rim pressed lighter."""
    mur(c, 7)
    c.disc(8, 8.5, 3.6, POUSSIERE, 5)
    c.disc(8, 8.7, 2.8, POUSSIERE, 0)
    c.disc(7.2, 7.8, 0.6, LUEUR, alpha=0.8)  # two eyes in the dark
    c.disc(9.0, 7.8, 0.6, LUEUR, alpha=0.8)


def v_lichen(c):
    """A few dots of a lichen that glows cold."""
    mur(c, 8)
    for x, y, r in ((4, 5, 0.9), (6, 6.5, 0.7), (11, 10, 1.0), (12.5, 11.5, 0.6), (10, 12, 0.6)):
        c.disc(x, y, r + 0.8, LUEUR, alpha=0.25)
        c.disc(x, y, r, LUEUR)


def v_fil(c):
    """A thread of silk across the layers."""
    mur(c, 9)
    c.trait(2, 3, 14, 13, 0.7, SOIE, 2, alpha=0.8)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(11)] + [v_cocon, v_aile, v_terrier, v_lichen, v_fil]


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a wall: on top a fringe of loose dust, lit; under it threads of silk and dust hanging; on the
    sides the layers stand out, a little shade; the corners cut round."""
    top = lambda X: 1.0 + 0.8 * np.sin(X * math.pi / 4) ** 2         # where the dust starts (period 4: tiles meet)
    belly = lambda X: TS - 1.0 - 1.0 * (np.mod(np.floor(X), 8) == 3) - 1.0 * (np.mod(np.floor(X), 16) == 11)

    def creux(X, Y):
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < 0.5 + 0.8 * (np.mod(np.floor(Y), 4) == 1)
        if droite:
            m |= X > TS - 0.5 - 0.8 * (np.mod(np.floor(Y), 4) == 3)
        for on, cx, cy in ((haut and gauche, 4, 4), (haut and droite, TS - 4, 4), (bas and gauche, 4, TS - 4), (bas and droite, TS - 4, TS - 4)):
            if on:
                q = ((X < cx) if cx == 4 else (X > cx)) & ((Y < cy) if cy == 4 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > 16)
        return m

    def ton(X, Y):
        t = 3.0 + strates(Y)
        if gauche:
            t = np.where(X < 3.0, 4.0 + strates(Y), t)
        if droite:
            t = np.where(X > TS - 3.0, 2.0 + strates(Y), t)
        if bas:
            t = np.where(Y > belly(X) - 1.0, 1.0, np.where(Y > belly(X) - 3.0, 2.0, t))
        if haut:
            t = np.where(Y < top(X) + 4.0, 4.0, t)
            t = np.where(Y < top(X) + 2.0, 6.0, t)
            t = np.where(Y < top(X) + 1.0, 7.0, t)
        return t

    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), ton(X, Y)), POUSSIERE)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0
    if bas:  # a thread of silk under the dust, at a place every tile has (x = 6): it ends inside the tile
        c.trait(6.5, belly(np.array([6.5]))[0] - 0.5, 6.5, TS - 0.6, 0.6, SOIE, 1, alpha=0.9)


def coin(c, which):
    """An inner corner: a little lit dust, or a little shade, where the wall turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            POUSSIERE, 6 if top else 1)


# -- what stands on the walls: row 12 is the top of the ground
def d_tas(c, x=8, h=3.0):
    """A small heap of dust."""
    c.paint((x - 2 * h - 1, 12 - h - 1, x + 2 * h + 1, 13), lambda X, Y: ((Y >= 12.5 - h * (1 - ((X - x) / (2 * h)) ** 2)) & (Y < 12.5),
            np.where(Y < 12.5 - h * 0.6, 7.0, 6.0)), POUSSIERE)


def d_cocon(c):
    """A cocoon on the ground, fastened by two threads."""
    c.paint((4, 5, 12, 13), lambda X, Y: ((((X - 8) / 3.4) ** 2 + ((Y - 9.5) / 2.8) ** 2 <= 1) & (Y < 12.5),
                                           np.where(Y < 8.5, 3.0, 2.0)), SOIE)
    c.trait(4.6, 11, 2.5, 12.3, 0.6, SOIE, 2)
    c.trait(11.4, 11, 13.5, 12.3, 0.6, SOIE, 2)


def d_toile(c):
    """A small web from the ground, two threads and their rungs."""
    c.trait(3, 12, 8, 4, 0.6, SOIE, 2, alpha=0.85)
    c.trait(13, 12, 8, 4, 0.6, SOIE, 2, alpha=0.85)
    for t in (0.35, 0.65):
        c.trait(3 + 5 * t, 12 - 8 * t, 13 - 5 * t, 12 - 8 * t, 0.5, SOIE, 1, alpha=0.8)


def d_champignon(c):
    """A pale mushroom, its cap glowing a little."""
    c.rect(7.5, 8, 8.5, 12.5, "#b4a68e")
    c.paint((4.5, 5, 11.5, 9), lambda X, Y: (((X - 8) / 3.2) ** 2 + ((Y - 8.4) / 2.6) ** 2 <= 1) & (Y < 8.6), "#d8d4ec")
    c.disc(8, 7.0, 3.6, LUEUR, alpha=0.18)


def d_ecaille(c):
    """Scales fallen from the moths, a little glint."""
    for x, y in ((5, 11.6), (8.5, 12), (11, 11.4)):
        c.paint((x - 2, y - 2, x + 2, y + 1), lambda X, Y, x=x, y=y: (((X - x) / 1.6) ** 2 + ((Y - y) / 0.9) ** 2 <= 1) & (Y < 12.5), "#a89c8a")
    c.disc(8.2, 11.6, 0.5, "#eef0ff")


def d_lueur(c):
    """Three dots of the cold lichen."""
    for x, r in ((5, 0.8), (8, 1.1), (11.5, 0.7)):
        c.disc(x, 12 - r, r + 1.0, LUEUR, alpha=0.22)
        c.disc(x, 12 - r, r, LUEUR)


DECORS = [d_tas, lambda c: d_tas(c, 5, 2.2), lambda c: (d_tas(c, 4, 1.8), d_tas(c, 11, 2.6)), d_cocon, d_toile,
          d_champignon, d_ecaille, d_lueur]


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


META = {"texture": "textures/tiles/packed_dust.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« silk_beam »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A beam of packed dust,
    its top lit, bound every 8 pixels by a band of silk; the ends wound round, a thread hanging from each."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def poutre(X, Y):
        inside = (Y >= 0) & (Y < 7) & (X >= 2) & (X < end - 2)
        t = np.where(Y < 1, 7.0, np.where(Y < 2, 6.0, np.where(Y < 5, 4.0 + strates(Y) * 0.5, 2.0)))
        return inside, t
    c.paint((0, 0, end, TS), poutre, POUSSIERE)
    for x in range(4, end - 2, 8):   # the bands of silk (period 8: the middle tiles with itself)
        c.rect(x, 1, x + 1.5, 7, SOIE, 2)
        c.rect(x, 1, x + 1.5, 2, SOIE, 3)
    for x in (2, end - 4):           # the ends, wound round, and their threads
        c.rect(x, 0.5, x + 2, 8, SOIE, 1)
        c.trait(x + 1, 8, x + 1, 13, 0.6, SOIE, 2, alpha=0.9)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the planes
FILL_ABOVE = "#0a0908"     # the dark of the vault: the near plane's fillAbove
FILL_BELOW = "#2a241e"     # the drifts of dust: the near plane's fillBelow


def ciel(k):
    """The dark of the galleries: almost black high up, a brown haze of dust low down, motes caught in the dark."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#0a0908"), (0.45, "#141110"), (0.8, "#221d18"), (1, "#2e2720")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    rng = np.random.default_rng(95)
    for _ in range(90):
        x, y = W * rng.random(), H * rng.random()
        c.disc(x, y, 0.4 + 0.4 * rng.random(), "#b4a68e", alpha=0.15 + 0.25 * rng.random())
    return c.image()


def arche(c, x, y, w, h, colour, glow):
    """The mouth of a tunnel: a round arch of darker dust, a cold glow deep inside."""
    c.paint((x - w - 2, y - h - 2, x + w + 2, H), lambda X, Y: ((((X - x) / w) ** 2 + ((Y - y) / h) ** 2 <= 1) | ((np.abs(X - x) <= w) & (Y >= y))), colour)
    if glow:
        for r, a in ((w * 0.7, 0.08), (w * 0.45, 0.12), (w * 0.22, 0.2)):
            c.disc(x, y + h * 0.3, r, LUEUR, alpha=a)


def loin(k):
    """Far: the wall at the end of the gallery, the mouths of its tunnels, a cold glow deep in two of them."""
    c = Toile(W, H, k, wrap=True)
    c.paint((0, 150, W, H), lambda X, Y: Y >= 190 + 14 * np.sin(X * 2 * math.pi / W * 3) + 8 * np.sin(X * 2 * math.pi / W * 7), "#1c1814")
    for x, y, w, h, g in ((70, 210, 26, 30, True), (230, 200, 18, 22, False), (380, 215, 34, 36, True), (540, 205, 22, 26, False)):
        arche(c, x, y, w, h, "#0c0a09", g)
    c.rect(0, 300, W, H, "#1c1814")
    return c.image()


def pilier(c, x, w, colour, light):
    """A pillar of packed dust from floor to vault, wider at its foot and at its head, its layers lit on one side."""
    c.paint((x - 2 * w, 0, x + 2 * w, H), lambda X, Y: np.abs(X - x) <= w * (1 + 0.8 * ((Y - H / 2) / (H / 2)) ** 4), colour)
    for y in range(8, H, 11):
        c.trait(x - w * 0.9, y, x - w * 0.2, y + 1, 1.0, light, alpha=0.5)


def toile(c, x, y, r, colour, alpha, rays=7):
    """A web: its rays, its rings."""
    for i in range(rays):
        a = math.pi * (0.1 + 0.8 * i / (rays - 1))
        c.trait(x, y, x + r * math.cos(a), y + r * math.sin(a), 0.7, colour, alpha=alpha)
    for f in (0.35, 0.6, 0.85):
        for i in range(rays - 1):
            a0, a1 = math.pi * (0.1 + 0.8 * i / (rays - 1)), math.pi * (0.1 + 0.8 * (i + 1) / (rays - 1))
            c.trait(x + r * f * math.cos(a0), y + r * f * math.sin(a0), x + r * f * math.cos(a1), y + r * f * math.sin(a1), 0.6,
                    colour, alpha=alpha * 0.8)


def dune(c, y, amp, waves, colour, alpha=1.0, crest=None):
    """A drift of dust along the whole width: a soft line of crests (whole waves: it wraps), solid below; its crest lit."""
    prof = lambda X: y - amp * (0.6 * np.sin(X * 2 * math.pi / W * waves[0]) + 0.4 * np.sin(X * 2 * math.pi / W * waves[1] + 1.3))
    c.paint((0, y - amp - 2, W, H), lambda X, Y: Y >= prof(X), colour, alpha=alpha)
    if crest:
        c.paint((0, y - amp - 2, W, y + amp + 4), lambda X, Y: (Y >= prof(X)) & (Y < prof(X) + 1.5), crest, alpha=alpha * 0.6)


def moyen(k):
    """Middle: pillars of dust holding the vault, webs between them, a bank of dust low down."""
    c = Toile(W, H, k, wrap=True)
    for x, w in ((110, 14), (330, 18), (520, 12)):
        pilier(c, x, w, "#221d18", "#3a322a")
    toile(c, 220, 30, 90, "#5c5866", 0.45)
    toile(c, 430, 20, 70, "#5c5866", 0.4)
    dune(c, 292, 10, (3, 7), "#221d18", crest="#4b4137")
    return c.image()


def pres(k):
    """Near: the vault and its great webs at the top, the drifts of dust at the bottom; the middle stays clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 12, FILL_ABOVE)
    c.paint((0, 0, W, 40), lambda X, Y: Y < 12 + 10 * np.abs(np.sin(X * math.pi / 40)) ** 3, FILL_ABOVE)
    rng = np.random.default_rng(97)
    for i in range(14):                       # threads hanging from the vault, a cocoon at the end of some
        x = W * (i + rng.random()) / 14
        long = 30 + 60 * rng.random() ** 1.4
        c.trait(x, 10, x, long, 0.8, "#4a4652", alpha=0.8)
        if i % 3 == 0:
            c.paint((x - 5, long - 2, x + 5, long + 12), lambda X, Y, x=x, l=long: ((X - x) / 3.4) ** 2 + ((Y - l - 5) / 5.5) ** 2 <= 1, "#4a4652")
    toile(c, 40, 6, 70, "#6e6a78", 0.5, rays=6)
    toile(c, 600, 6, 60, "#6e6a78", 0.5, rays=6)
    dune(c, 326, 9, (2, 5), FILL_BELOW, crest="#5e5245")
    c.rect(0, 342, W, H, FILL_BELOW)
    return c.image()


def poussiere(k):
    """The motes of dust in front of everything, hardly there (they drift)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(98)
    for _ in range(60):
        x, y = 4 + (W - 8) * rng.random(), H * rng.random()
        c.disc(x, y, 0.6 + 0.8 * rng.random(), "#e6dccb", alpha=0.25 + 0.3 * rng.random())
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_poussiere": poussiere}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/packed_dust.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_galeries/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/packed_dust.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("silk_beam")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its silk_beam is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: silk_beam: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: silk_beam: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--contact", help="a PNG of the material, the platform and the planes, x3, to look at")
    o = ap.parse_args()
    if o.contact:
        planes = [np.array(Image.open(io.BytesIO(d)).convert("RGBA")) for r, d in files(1).items() if "backgrounds" in r]
        comp = np.zeros((H, W, 4), np.float32)
        for p in planes:
            al = p[..., 3:] / 255.0
            comp = comp * (1 - al) + p.astype(np.float32) * al
        sheet = Image.fromarray(tuiles(1)).resize((16 * TS * 3, 4 * TS * 3), Image.NEAREST)
        plat = Image.fromarray(platform_rows(1)).resize((48 * 3, 16 * 3), Image.NEAREST)
        out = Image.new("RGBA", (max(W, sheet.width), H + sheet.height + plat.height + 20), "#000000")
        out.paste(Image.fromarray(comp.astype(np.uint8)), (0, 0))
        out.paste(sheet, (0, H + 10))
        out.paste(plat, (0, H + sheet.height + 20))
        out.save(o.contact)
        return 0
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_galeries: OK")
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
