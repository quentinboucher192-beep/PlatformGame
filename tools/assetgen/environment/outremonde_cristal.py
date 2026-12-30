#!/usr/bin/env python3
"""L'Outremonde, « Les Cavernes de cristal »: the scenery of the region where Nova arrives with the Ombre form (prisms, lasers,
barriers of plasma).

* textures/tiles/crystal_rock.png/.json: the walls, a slate cave rock cut in flat facets, its top edge a saw of lit facets,
  quartz veins inside; small crystals grow on its top (the top decor row);
* platform_rows(): the one-way style « crystal_ledge », a slab of quartz with short points under it (three cells of
  textures/tiles/platforms.png: left cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_cristal/{sky,far,mid,near,fg_eclats}.png, 640 x 360: the dark of a cavern lit from below by its
  crystals, far columns of crystal, great clusters with lit edges, points hanging from the vault and rising from the floor;
  glints drift in front.

    python3 tools/assetgen/environment/outremonde_cristal.py            the x1 files, into assets/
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
MAP_COLOR = "#5a5590"

# The rock of the walls, from its shade to its lit facet: the creatures (quartz, amethyst, plasma) read against its middle.
ROCHE = ["#16142a", "#1f1c36", "#2a2646", "#363158", "#45405f", "#5a5580", "#7a76a0", "#a8a4c8"]
QUARTZ = ["#1b4f6e", "#2a8aa6", "#4fc8d8", "#9ef0f6", "#e6fcff"]
AMETHYST = ["#3c2470", "#6440a6", "#9468d6", "#c9a2f2", "#f0dcff"]


def scie(u, p, h):
    """A saw along u: teeth `p` pixels wide (p divides 16: tiles meet), `h` high, a hollow at u = 0."""
    q = np.mod(u, p) / p
    return h * (1 - np.abs(2 * q - 1))


def poly(pts):
    """The mask function of a polygon (even-odd rule)."""
    xs, ys = np.array([p[0] for p in pts], float), np.array([p[1] for p in pts], float)

    def f(X, Y):
        inside = np.zeros(X.shape, bool)
        j = len(pts) - 1
        for i in range(len(pts)):
            yi, yj, xi, xj = ys[i], ys[j], xs[i], xs[j]
            cross = ((yi > Y) != (yj > Y)) & (X < (xj - xi) * (Y - yi) / ((yj - yi) if yj != yi else 1e-9) + xi)
            inside ^= cross
            j = i
        return inside
    return f


def box_of(pts, pad=1):
    return (min(p[0] for p in pts) - pad, min(p[1] for p in pts) - pad, max(p[0] for p in pts) + pad, max(p[1] for p in pts) + pad)


def facettes(c, pts, cols):
    """A crystal: the polygon `pts` (its first point the tip), split along its axis into a lit left half and a shaded right
    half, `cols` = (shade, light)."""
    tip = pts[0]
    base = ((pts[1][0] + pts[-1][0]) / 2, (pts[1][1] + pts[-1][1]) / 2)
    whole = poly(pts)
    c.paint(box_of(pts), whole, cols[0])
    left = poly([tip] + [p for p in pts[1:] if p[0] <= base[0]] + [base])
    c.paint(box_of(pts), lambda X, Y: whole(X, Y) & left(X, Y), cols[1])


def mur(c, seed=0):
    """The inside of a wall: its middle tone; facet lines and, on some, a vein of quartz inside the tile (its edges stay
    the middle tone: tiles meet whatever their neighbours)."""
    c.rect(0, 0, TS, TS, ROCHE, 3)
    rng = np.random.default_rng(seed + 7)
    if seed % 4 == 1:
        x, y = 3 + 9 * rng.random(), 3 + 9 * rng.random()
        c.trait(x, y, x + 3, y + 2.5, 0.9, ROCHE, 2)
        c.trait(x + 3, y + 2.5, x + 5, y + 1, 0.9, ROCHE, 4)
    if seed % 8 == 5:
        x, y = 5 + 5 * rng.random(), 5 + 5 * rng.random()
        c.paint((x - 3, y - 3, x + 3, y + 3), poly([(x, y - 2.5), (x + 1.6, y), (x, y + 2.5), (x - 1.6, y)]), QUARTZ, 1)
        c.paint((x - 3, y - 3, x + 3, y + 3), poly([(x, y - 2.5), (x, y + 2.5), (x - 1.6, y)]), QUARTZ, 2)
    if seed % 8 == 3:
        x, y = 5 + 5 * rng.random(), 5 + 5 * rng.random()
        c.paint((x - 3, y - 3, x + 3, y + 3), poly([(x, y - 2), (x + 1.4, y), (x, y + 2), (x - 1.4, y)]), AMETHYST, 1)


def cadre(c, haut, droite, bas, gauche):
    """The open sides of a wall: a top of lit facets cut in a saw, a shaded belly, angled sides; the corners cut."""
    top = lambda X: scie(X, 8, 2.0)                   # where the rock starts, from the top of the tile
    belly = lambda X: TS - scie(X - 4, 8, 1.6)        # where it ends at the bottom

    def creux(X, Y):  # what is cut away (transparent)
        m = np.zeros(X.shape, bool)
        if haut:
            m |= Y < top(X)
        if bas:
            m |= Y > belly(X)
        if gauche:
            m |= X < scie(Y, 8, 1.4)
        if droite:
            m |= X > TS - scie(Y, 8, 1.4)
        for on, cx, cy in ((haut and gauche, 0, 0), (haut and droite, TS, 0), (bas and gauche, 0, TS), (bas and droite, TS, TS)):
            if on:
                m |= np.abs(X - cx) + np.abs(Y - cy) < 3
        return m

    def ton(X, Y):
        t = np.full(X.shape, 3.0)
        if gauche:
            t = np.where(X < 2.5 + scie(Y, 8, 1.4), 5.0, t)
        if droite:
            t = np.where(X > TS - 2.5 - scie(Y, 8, 1.4), 2.0, t)
        if bas:
            t = np.where(Y > belly(X) - 1.5, 1.0, np.where(Y > belly(X) - 3.5, 2.0, t))
        if haut:
            lit = np.mod(X, 8) < 4                        # the left face of each tooth catches the light
            t = np.where(Y < top(X) + 5.0, 4.0, t)
            t = np.where(Y < top(X) + 3.0, np.where(lit, 6.0, 5.0), t)
            t = np.where(Y < top(X) + 1.2, np.where(lit, 7.0, 6.0), t)
        return t

    c.paint((0, 0, TS, TS), lambda X, Y: (np.ones(X.shape, bool), ton(X, Y)), ROCHE)
    n = c.n
    X, Y = np.meshgrid((np.arange(TS * n) + 0.5) / n, (np.arange(TS * n) + 0.5) / n)
    c.a[creux(X, Y)] = 0


def coin(c, which):
    """An inner corner: a lit facet, or a shaded one, where the wall turns."""
    mur(c)
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    c.paint((0, 0, TS, TS), lambda X, Y: (np.abs(X - x) + np.abs(Y - y) <= 4) & (X > 0) & (X < TS) & (Y > 0) & (Y < TS),
            ROCHE, 5 if y == 0 else 2)


VARIANTES = [lambda c, i=i: mur(c, i) for i in range(16)]


# -- what stands on the walls: row 12 is the top of the ground
def d_pointe(c, x=8, h=6.0, w=2.0, ramp=QUARTZ):
    """A crystal point growing out of the rock."""
    facettes(c, [(x, 12.5 - h), (x + w, 12.5), (x - w, 12.5)], (ramp[1], ramp[3]))
    c.trait(x - 0.3, 12.5 - h + 1.2, x - 0.3, 12.5 - h + 2.2, 0.7, ramp[4])


def d_grappe(c):
    """Three points of amethyst, the middle one tallest."""
    for x, h, w in ((5, 4.0, 1.6), (11, 3.5, 1.5), (8, 7.0, 2.0)):
        d_pointe(c, x, h, w, AMETHYST)


def d_galet(c):
    """A pebble of the cave, half sunk."""
    c.paint((4, 8, 12, 13), lambda X, Y: (((X - 8) / 3.2) ** 2 + ((Y - 12) / 2.2) ** 2 <= 1) & (Y < 12.5), ROCHE, 5)
    c.paint((4, 8, 12, 13), lambda X, Y: (((X - 8.8) / 2.0) ** 2 + ((Y - 12.4) / 1.4) ** 2 <= 1) & (Y < 12.5), ROCHE, 4)


def d_lueur(c):
    """A glint of light caught on the rock."""
    c.rect(7.5, 7, 8.5, 12, "#e6fcff", alpha=0.8)
    c.rect(5.5, 9, 10.5, 10, "#e6fcff", alpha=0.8)
    c.disc(8, 9.5, 1.0, "#ffffff")


def d_eclats(c):
    """Shards fallen on the ground."""
    for x, h in ((5, 1.5), (9, 2.2), (12, 1.2)):
        c.paint((x - 2, 9, x + 2, 13), poly([(x - 1.4, 12.5), (x + 0.2, 12.5 - h), (x + 1.4, 12.5)]), QUARTZ, 3)


DECORS = [d_pointe, lambda c: d_pointe(c, 6, 4.0, 1.6), lambda c: d_pointe(c, 10, 8.0, 2.2), d_grappe, d_galet, d_lueur, d_eclats,
          lambda c: (d_pointe(c, 4, 3.0, 1.4, AMETHYST), d_pointe(c, 11, 5.0, 1.8))]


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


META = {"texture": "textures/tiles/crystal_rock.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« crystal_ledge »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A slab of quartz, a white
    edge on top, short points under it every 8 pixels."""
    c = Toile(5 * TS, TS, k)
    end = 5 * TS

    def dalle(X, Y):
        under = 7.0 + scie(X - 4, 8, 4.0)
        under = under - 1.5 * np.clip(6 - X, 0, None) - 1.5 * np.clip(X - (end - 6), 0, None)  # the ends taper under a flat top
        inside = (Y >= 0) & (Y < under) & (X >= 1) & (X < end - 1)
        t = np.where(Y < 1.5, 4.0, np.where(Y < 3.5, 3.0, np.where(Y < 6, 2.0, np.where(np.mod(X, 8) < 4, 2.0, 1.0))))
        return inside, t
    c.paint((0, 0, end, TS), dalle, QUARTZ)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# --------------------------------------------------------------------------------------------------------- the sky
FILL_ABOVE = "#0e0c1c"     # the dark of the vault: the near plane's fillAbove
FILL_BELOW = "#1c1a34"     # the floor of crystals: the near plane's fillBelow


def ciel(k):
    """The dark of the cavern: near black at the top, a violet then teal glow low down, where the crystals light it."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#0b0a18"), (0.45, "#17142e"), (0.75, "#28204a"), (1, "#1f4058")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    rng = np.random.default_rng(113)
    for _ in range(46):                                  # far glints in the dark: crystals too far to see
        x, y = W * rng.random(), 60 + 260 * rng.random()
        c.disc(x, y, 0.5 + 0.4 * rng.random(), "#9ef0f6" if rng.random() < 0.6 else "#c9a2f2", alpha=0.35 + 0.4 * rng.random())
    for x, y, r in ((160, 250, 70), (470, 280, 90)):     # two pools of light low down
        for rr, a in ((r, 0.05), (r * 0.7, 0.06), (r * 0.45, 0.08)):
            c.disc(x, y, rr, "#4fc8d8", alpha=a)
    return c.image()


def colonne(c, x, y, w, h, shade, light, lean=0.0):
    """A column of crystal standing on y: a point on top, flat faces."""
    pts = [(x + lean, y - h), (x + w / 2, y - h + w * 0.8), (x + w / 2, y), (x - w / 2, y), (x - w / 2, y - h + w * 0.8)]
    facettes(c, pts, (shade, light))


def loin(k):
    """Far: columns of crystal, dim, along the bottom of the cavern."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(31)
    for i in range(22):
        x = W * (i + rng.random()) / 22
        colonne(c, x, 330, 8 + 10 * rng.random(), 50 + 90 * rng.random(), "#1d1a36", "#2a2550", lean=4 * (rng.random() - 0.5))
    c.rect(0, 328, W, H, "#1d1a36")
    return c.image()


def moyen(k):
    """Middle: great clusters of crystal, their left faces lit, a few glowing."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(41)
    for g in range(5):
        cx = W * (g + 0.2 + 0.6 * rng.random()) / 5
        for j in range(5):
            x = cx + 46 * (rng.random() - 0.5)
            h = 60 + 110 * rng.random()
            w = 14 + 16 * rng.random()
            glow = rng.random() < 0.25
            colonne(c, x, 342, w, h, "#24365a" if glow else "#29254a", "#3e7a9a" if glow else "#3c3768", lean=10 * (rng.random() - 0.5))
    c.rect(0, 340, W, H, "#29254a")
    return c.image()


def pres(k):
    """Near: points hanging from the vault, points rising from the floor; the middle stays clear."""
    c = Toile(W, H, k, wrap=True)
    c.rect(0, 0, W, 12, FILL_ABOVE)
    rng = np.random.default_rng(51)
    for i in range(16):
        x = W * (i + rng.random()) / 16
        long = 24 + 70 * rng.random() ** 1.5
        w = 10 + 14 * rng.random()
        pts = [(x, 12 + long), (x - w / 2, 10), (x + w / 2, 10)]
        c.paint(box_of(pts), poly(pts), FILL_ABOVE)
        c.paint(box_of(pts), poly([(x, 12 + long), (x - w / 2, 10), (x, 10)]), "#191630")
    for i in range(14):
        x = W * (i + rng.random()) / 14
        colonne(c, x, 346, 12 + 16 * rng.random(), 26 + 50 * rng.random(), FILL_BELOW, "#2a3e60", lean=6 * (rng.random() - 0.5))
    c.rect(0, 344, W, H, FILL_BELOW)
    return c.image()


def eclats_fg(k):
    """The glints in front of everything, small and hardly there (they drift)."""
    c = Toile(W, H, k, wrap=True)
    rng = np.random.default_rng(61)
    for _ in range(18):
        x, y, r = W * rng.random(), 120 + 200 * rng.random(), 1.5 + 2 * rng.random()
        c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), poly([(x, y - r), (x + r * 0.6, y), (x, y + r), (x - r * 0.6, y)]),
                "#e6fcff", alpha=0.25)
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "near": pres, "fg_eclats": eclats_fg}


def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/crystal_rock.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_cristal/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/crystal_rock.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
        row = json.load(f)["styles"].get("crystal_ledge")
    if row is not None:
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its crystal_ledge is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: crystal_ledge: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: crystal_ledge: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_cristal: OK")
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
