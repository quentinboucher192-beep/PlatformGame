#!/usr/bin/env python3
"""L'Outremonde, « Le Ciel des épaves »: the scenery of the region of the heights, where a whole fleet sank into the sky and
hangs there in the wind.

* textures/tiles/wreck_plank.png/.json: the walls, the planks of the hulls: bleached wood laid in strakes with dark seams
  and iron nails, a lighter gunwale where they are open on top, broken plank ends where they are open below or aside;
* platform_rows(): the one-way style « wreck_spar », a yard of bleached wood lashed with rope, an iron ring at its middle
  (three cells of textures/tiles/platforms.png: left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_ciel/{sky,far,mid,near,fg_vent}.png, 640 x 360: a pale stormy sky with the sun behind the
  clouds, far hulls hanging small in the haze, a great wreck with its broken mast and torn sail, ropes and chains hanging
  from above and a sea of cloud below; strokes of wind in front drift.

    python3 tools/assetgen/environment/outremonde_ciel.py            the x1 files, into assets/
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
MAP_COLOR = "#a88a64"

# The bleached wood of the hulls, from its seams to its sunlit edge: Nova and the creatures (their sea-green glow) read on it.
BOIS = ["#21181a", "#3a2a26", "#56402f", "#73573d", "#92744f", "#b29266", "#d2b68a", "#efe0bc"]
FER = ["#1c2028", "#343a48", "#5a6474", "#8a94a4", "#c0c8d4"]
CORDE = ["#4a3a28", "#7a6040", "#a88a5e", "#cfb488"]


def scie(u, p, h):
    """A saw of teeth along u, one every `p` pixels, `h` deep (period 16 when p divides 16: tiles meet)."""
    q = np.mod(u, p) / p
    return h * (1 - np.abs(2 * q - 1))


def mur(c, seed=0):
    """The inside of a hull: four strakes of 4 pixels, a dark seam under each, a joint across each strake at a place of its
    own (never on an edge of the tile: tiles meet whatever their neighbours), a nail each side of a joint, a few grains."""
    c.rect(0, 0, TS, TS, BOIS, 3)
    rng = np.random.default_rng(100 + seed)
    for row in range(4):
        y = 4 * row
        c.rect(0, y + 3, TS, y + 4, BOIS, 1)                     # the seam under the strake
        c.rect(1, y, TS - 1, y + 1, BOIS, 4)                     # its upper edge catches the light
        if seed >= 1 and rng.random() < 0.7:                     # a grain along it
            x0 = 2 + 8 * rng.random()
            c.rect(x0, y + 1.6, min(TS - 2, x0 + 3 + 4 * rng.random()), y + 2.4, BOIS, 2)
        if seed >= 4 and rng.random() < 0.55:                    # a joint across it, two nails
            x = 4 + int(8 * rng.random())
            c.rect(x, y + 1, x + 1, y + 3, BOIS, 1)
            for nx in (x - 2, x + 2):
                c.rect(nx, y + 1, nx + 1, y + 2, FER, 2)
        if seed >= 10 and rng.random() < 0.3:                    # a knot
            c.disc(5 + 6 * rng.random(), y + 1.8, 0.7, BOIS, 2)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a hull: a gunwale on top (a lighter rail, flat to walk on), broken plank ends below (teeth, in
    shade), sawn ends aside (lighter, a little ragged); the corners cut."""
    belly = lambda X: TS - 1.5 + scie(X, 4, 1.5)    # where the broken planks end at the bottom
    side = lambda Y: 0.4 + scie(Y + 2, 4, 1.0)       # the sawn ends of the strakes

    def creux(X, Y):  # what is cut away (transparent)
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < 0.5
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < side(Y)
        if droite:
            m |= X > TS - side(Y)
        for on, cx, cy in ((haut and gauche, 2, 2), (haut and droite, TS - 2, 2), (bas and gauche, 3, TS - 3), (bas and droite, TS - 3, TS - 3)):
            if on:
                q = ((X < cx) if cx < 8 else (X > cx)) & ((Y < cy) if cy < 8 else (Y > cy))
                m |= q & ((X - cx) ** 2 + (Y - cy) ** 2 > (4 if cy < 8 else 9))
        return m

    def ton(X, Y):
        t = np.full(X.shape, -1.0)
        if gauche:
            t = np.where(X < side(Y) + 1.5, 5.0, t)
        if droite:
            t = np.where(X > TS - side(Y) - 1.5, 2.0, t)
        if bas:
            t = np.where(Y > belly(X) - 1.0, 1.0, np.where(Y > belly(X) - 3.0, 2.0, t))
        if haut:
            t = np.where(Y < 5.0, 3.0, t)
            t = np.where(Y < 4.0, 1.0, t)                          # the seam under the gunwale
            t = np.where(Y < 3.0, 5.0, t)
            t = np.where(Y < 2.0, 6.0, t)
            t = np.where(Y < 1.6, 7.0, t)
        return t

    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.paint((0, 0, TS, TS), lambda X, Y: (ton(X, Y) >= 0, np.maximum(ton(X, Y), 0)), BOIS)
    if haut:  # the gunwale's nails, every 8 pixels
        for x in (3, 11):
            c.rect(x, 2, x + 1, 3, FER, 3)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a little light, or a little shade, where the hull turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top = y == 0
    c.paint((0, 0, TS, TS), lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= 9) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            BOIS, 6 if top else 1)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what stands on the decks: row 12 is the top of the ground
def d_rouleau(c):
    """A coil of rope."""
    for r, t in ((4.2, 1), (3.2, 2), (2.0, 3)):
        c.paint((3, 6, 13, 13), lambda X, Y, r=r: (((X - 8) / r) ** 2 + ((Y - 10.5) / (r * 0.5)) ** 2 <= 1) & (Y < 12.5), CORDE, t)
    c.rect(6, 10, 10, 11, CORDE, 0)


def d_tonneau(c):
    """A small barrel, upright."""
    c.paint((4, 4, 12, 13), lambda X, Y: (np.abs(X - 8) <= 3.2 + 0.6 * np.sin((Y - 4) / 8.5 * math.pi)) & (Y >= 4) & (Y < 12.5), BOIS, 4)
    c.rect(5, 4, 11, 5, BOIS, 6)
    for y in (6, 10):
        c.rect(4.6, y, 11.4, y + 1, FER, 2)
    c.rect(9.6, 5, 10.4, 12, BOIS, 5)


def d_bitte(c):
    """A mooring bollard of iron."""
    c.rect(6, 7, 10, 12.5, FER, 2)
    c.rect(5, 6, 11, 7.5, FER, 3)
    c.rect(6.5, 8, 7.5, 12, FER, 3)


def d_fanal(c):
    """A lantern left on the deck, its wisp still glowing."""
    c.disc(8, 8.5, 4.5, "#5ff0d8", alpha=0.18)
    c.rect(6, 6, 10, 12, "#7a5626")
    c.rect(6.8, 7, 9.2, 11, "#9ff2e0")
    c.disc(8, 9, 0.9, "#e4fff8")
    c.rect(5.5, 11.5, 10.5, 12.5, "#b88a3a")
    c.rect(6.5, 5, 9.5, 6, "#b88a3a")


def d_seau(c):
    """A bucket on its side."""
    c.paint((3, 7, 13, 13), lambda X, Y: (np.abs(Y - 10) <= 1.8 + (X - 4) * 0.12) & (X >= 4) & (X < 12) & (Y < 12.5), BOIS, 3)
    c.paint((10, 7, 13, 13), lambda X, Y: (((X - 11.5) / 1.2) ** 2 + ((Y - 10) / 2.6) ** 2 <= 1) & (Y < 12.5), BOIS, 1)
    c.rect(6, 8, 7, 12.5, FER, 2)


def d_moignon(c):
    """The stump of a broken plank, standing."""
    c.paint((5, 3, 11, 13), lambda X, Y: (X >= 6) & (X < 10) & (Y >= 4 + scie(X, 2, 1.5)) & (Y < 12.5), BOIS, 4)
    c.rect(6, 5.5, 10, 6.5, BOIS, 2)
    c.rect(8.5, 7, 9.5, 12, BOIS, 5)


def d_boulets(c):
    """A little pile of cannonballs."""
    for x, y in ((5.5, 10.5), (8, 10.5), (10.5, 10.5), (6.8, 8.4), (9.2, 8.4), (8, 6.4)):
        c.disc(x, y, 1.3, FER, 1)
        c.disc(x - 0.4, y - 0.4, 0.5, FER, 3)


def d_plume(c):
    """A gull's feather, pale."""
    c.trait(4, 12, 12, 8, 1.0, "#efe0bc")
    for i in range(5):
        u = 4.8 + i * 1.5
        v = 12 - (u - 4) * 0.5
        c.trait(u, v, u + 0.8, v - 1.8, 0.8, "#d2b68a")


DECORS = [d_rouleau, d_tonneau, d_bitte, d_fanal, d_seau, d_moignon, d_boulets, d_plume]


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


META = {"texture": "textures/tiles/wreck_plank.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« wreck_spar »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A yard of bleached wood,
    round under a flat top, lashed with rope every 16 pixels, an iron ring at each end."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def vergue(X, Y):
        belly = 7.0 - 1.0 * np.clip(5 - X, 0, None) / 2.5 - 1.0 * np.clip(X - (end - 5), 0, None) / 2.5
        inside = (Y >= 0) & (Y < belly) & (X >= 1) & (X < end - 1)
        t = np.where(Y < 1.2, 7.0, np.where(Y < 2.5, 6.0, np.where(Y < belly - 2.5, 4.0, np.where(Y < belly - 1.2, 3.0, 2.0))))
        return inside, t
    c.paint((0, 0, end, TS), vergue, BOIS)
    for x in (8, 24, 40, 56, 72):               # rope lashings, the same in each middle cell (every 16 px)
        c.paint((x - 2, 0, x + 2, 8), lambda X, Y, x=x: (np.abs(X - x) < 1.6) & (Y >= 2) & (Y < 7.2), CORDE, 2)
        c.rect(x - 1.6, 3, x + 1.6, 3.8, CORDE, 0)
        c.rect(x - 1.6, 5, x + 1.6, 5.8, CORDE, 0)
    for x in (3.5, end - 3.5):                   # an iron ring at each end, hanging
        c.disc(x, 9.0, 2.2, FER, 2)
        c.disc(x, 9.0, 1.0, FER, 0)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#1a2632"     # the shade of the wrecks above: the near plane's fillAbove
FILL_BELOW = "#8aa4b4"     # the sea of cloud below: the near plane's fillBelow


def ciel(k):
    """A pale stormy sky, slate high up, pearl low down, the sun hidden behind a bank of cloud, long streaks of wind."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#1e2c3c"), (0.35, "#3a5468"), (0.7, "#7894a4"), (1, "#c4d4d8")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    glow = np.clip(1 - np.hypot(X - 170, Y - 120) / 110, 0, 1) ** 2 * 0.45   # the sun behind the clouds, a soft glow
    if k == 1:
        glow = np.floor(glow * 10 + trame(X, Y)) / 10
    c.a[..., :3] = c.a[..., :3] * (1 - glow[..., None]) + rgb("#fff4d8") * glow[..., None]
    c.disc(170, 120, 22, "#fff8e8", alpha=0.6)
    bank = [(96 + 14 * i, 132 - 9 * math.sin(i / 11 * math.pi) + 3 * ((i * 7) % 3 - 1), 9 + 5 * math.sin(i / 11 * math.pi)) for i in range(12)]
    c.steam(bank, "#9cb2c0", 1.0, melt=3.0)                         # a bank of cloud across the sun, lit on top
    c.steam([(x, y - 3, r * 0.7) for x, y, r in bank[1:-1]], "#c8d8de", 1.0, melt=3.0)
    rng = np.random.default_rng(311)
    for _ in range(26):                                             # long streaks of wind
        x, y, ln = W * rng.random(), 30 + 200 * rng.random(), 30 + 60 * rng.random()
        c.trait(x, y, x + ln, y - 2 * rng.random(), 0.8, "#d8e4ec", alpha=0.18 + 0.12 * rng.random())
    return c.image()


def banc(seed, n, y, dy, r0, r1):
    rng = np.random.default_rng(seed)
    return [(W * (i + 0.3 + 0.5 * rng.random()) / n, y + dy * (rng.random() - 0.5) * 2, r0 + (r1 - r0) * rng.random()) for i in range(n)]


def coque(c, x, y, w, colour, mast=True, tilt=0.0, sail=None):
    """A hull hanging in the sky: a deck line, a belly that narrows to a keel, a stump of mast (tilted), a rag of sail."""
    c.paint((x - w - 2, y - 2, x + w + 2, y + w * 0.6 + 2),
            lambda X, Y: (Y >= y + (X - x) * tilt) & (Y < y + (X - x) * tilt + w * 0.55 * np.sqrt(np.clip(1 - ((X - x) / w) ** 2, 0, 1)))
            & (np.abs(X - x) <= w), colour)
    if mast:
        mx, top = x - w * 0.15, y - w * 1.1
        c.trait(mx, y + (mx - x) * tilt, mx + w * 0.12, top, max(1.0, w * 0.06), colour)
        c.trait(mx - w * 0.35, top + w * 0.25, mx + w * 0.45, top + w * 0.2, max(0.8, w * 0.04), colour)
        if sail:
            c.paint((mx - w * 0.4, top + w * 0.2, mx + w * 0.5, top + w * 0.8),
                    lambda X, Y: (Y >= top + w * 0.24) & (Y < top + w * 0.75 - 0.25 * np.abs(np.sin((X - mx) * 0.6)) * w * 0.2)
                    & (X >= mx - w * 0.33) & (X < mx + w * 0.42), sail, alpha=0.8)


def loin(k):
    """Far: the hulls of the sunken fleet, small in the haze, and a bank of cloud below them."""
    c = Toile(W, H, k, wrap=True)
    for x, y, w, t in ((70, 170, 12, 0.05), (210, 140, 8, -0.08), (330, 186, 16, 0.1), (470, 150, 10, -0.04), (590, 196, 7, 0.12)):
        coque(c, x, y, w, "#4c6474", tilt=t)
    c.steam(banc(71, 15, 262, 10, 18, 34), "#8ca4b2", 0.6, floor=272)
    c.steam(banc(72, 13, 292, 10, 22, 40), "#9cb4c0", 0.75, floor=300)
    return c.image()


def moyen(k):
    """Middle: a great wreck lying over, its broken mast, a torn sail; chains under its keel; clouds below."""
    c = Toile(W, H, k, wrap=True)
    coque(c, 420, 176, 64, "#2e3e4c", tilt=0.12, sail="#56707e")
    for x in (380, 420, 456):                                        # the chains it hangs from, into the cloud below
        c.trait(x, 176 + (x - 420) * 0.12 + 20, x + 6, 300, 1.2, "#2e3e4c")
    coque(c, 120, 214, 28, "#36485a", tilt=-0.1, sail="#5a7484")
    c.steam(banc(81, 10, 286, 14, 26, 50), "#6c8898", 0.85, floor=300)
    c.steam(banc(82, 9, 280, 12, 22, 40), "#a4bcc6", 0.35)
    return c.image()


def pres(k):
    """Near: ropes and chains hang from the wrecks above, the sea of cloud fills the bottom; the middle stays clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 12, FILL_ABOVE)
    rng = np.random.default_rng(91)
    for i in range(16):
        x = W * (i + rng.random()) / 16
        long = 40 + 80 * rng.random() ** 1.4
        if i % 3 == 0:                                                # a chain: links, dark
            for j in range(int(long // 6)):
                c.disc(x, 12 + 6 * j, 2.2, FILL_ABOVE)
                c.disc(x, 12 + 6 * j, 0.9, "#2c3a48")
        else:                                                         # a rope, sagging
            sag = 10 * (rng.random() - 0.5)
            c.trait(x, 0, x + sag, long, 1.6 + rng.random(), FILL_ABOVE)
            if i % 4 == 1:                                            # a frayed end, or a pulley
                c.disc(x + sag, long + 2, 3.0, FILL_ABOVE)
    c.steam(banc(92, 11, 330, 10, 26, 46), "#5e7888", 1.0, floor=338)
    c.steam(banc(93, 9, 318, 8, 20, 36), "#a4bcc6", 0.35)
    c.rect(0, 340, W, H, FILL_BELOW)
    c.rect(0, 338, W, 340, "#5e7888")
    return c.image()


def vent(k):
    """The wind in front of everything: long thin strokes, hardly there (they drift)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(101)
    for _ in range(18):
        x, y, ln = W * rng.random(), 60 + 240 * rng.random(), 40 + 90 * rng.random()
        c.trait(x, y, x + ln, y - 3 * rng.random(), 0.9, "#f0f6f8", alpha=0.12 + 0.08 * rng.random())
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_vent": vent}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/wreck_plank.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_ciel/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/wreck_plank.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("wreck_spar")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its wreck_spar is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: wreck_spar: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: wreck_spar: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_ciel: OK")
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
