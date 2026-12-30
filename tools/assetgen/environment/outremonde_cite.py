#!/usr/bin/env python3
"""L'Outremonde, « La Cité des engrenages »: its terrain material, its one-way platform and its background.

* textures/tiles/brass_cobble.png/.json: the street itself, packed setts and dressed masonry with dark joints, a kerb of
  long slabs on every walkable top, here and there a riveted brass plate or a piece of cracked enamel. Same atlas as
  every material (tiles.py). The light comes FROM THE SIDE, warm, from the left (the street lamps): each sett has its
  left edge lit, the left face of a wall a line of lamp light, the right one a cold rim.
* platform_rows(): the style « gear_catwalk » (a catwalk of steel and brass, its side girder open in cross braces), the
  three cells of its row of textures/tiles/platforms.png; platforms.py puts them there.
* backgrounds/outremonde_cite/{sky,far,mid,abyss,near,fg_suie}.png: a deserted city of clockmakers under the ground,
  steel grey: roofs, clock towers with no face and no hands, bells, great wheels in the far shadow (spokes, a few broken
  stubs, never a crown of teeth), street lamps in warm halos, and the soot that drifts (abyss behind, fg_suie in front).

Everything is a drawing in logical pixels, sampled at the scale asked: x4 is the same drawing with finer lines (grain,
thinner joints), never an enlargement. Deterministic. The sampling grid and the noise are La Forge noyée's
(outremonde_forge.py): its --check guards them for both.

    python3 tools/assetgen/environment/outremonde_cite.py                        x1, into assets/
        --scale 4 --out DIR     the same files 4 times finer under DIR (and tiles/gear_catwalk.png, the platform's row)
        --check                 the files of assets/ are the ones this script makes
"""
import argparse
import os
import sys

sys.dont_write_bytecode = True

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from helpers import ASSETS, bayer, col, load_png  # noqa: E402
from outremonde_forge import Grid, capsule, noise  # noqa: E402
from PIL import Image  # noqa: E402

MATERIAL = "brass_cobble"
PLATFORM = "gear_catwalk"
BG = "backgrounds/outremonde_cite"
MAP_COLOR = "#9a8a5c"           # tarnished brass: far from the Forge's slag, the Sables' ochre and the Conduits' blue
OUT = "#0d0b12"                 # the outline of the region (its creatures' too)
LAMP = "#e8b878"                # the street lamps' light

# The setts: a warm grey, lighter than the steel-grey rooms (#1d2128 to #2c323c) so that the ground stands out.
STONE = ["#121216", "#1b1a1e", "#252327", "#312e2f", "#3e3a38", "#4c4743", "#5c564f", "#6e675d", "#837b6d", "#9a9080"]
BRASS = ["#1a140d", "#2a2015", "#4f3c22", "#7d6236", "#a3854b", "#c4a868"]
STEEL = ["#13171e", "#1c222c", "#384353", "#5d6b80", "#8393a8", "#a9b6c6"]
ENAMEL = ["#3d3a38", "#726d66", "#9d978c", "#b9b3a6", "#cbc6ba"]
CRACK = "#4a443f"
LIT = ["#4c4743", "#6e604c", "#96805c", "#bf9e6c", "#e8b878"]      # stone toward the lamp light: lit faces only


def glow(g, m, h, colour, D=None, levels=10):
    """Light of `colour` laid OVER what is drawn where m, by h (0..1), in `levels` steps (dithered by D)."""
    h = np.clip(np.where(m, h, 0.0), 0, 1)
    if D is not None:
        h = np.floor(h * levels + D) / levels
    else:
        h = np.round(h * levels) / levels
    h = np.clip(h, 0, 1).astype(np.float32)
    c = np.array(col(colour)[:3], np.float32)
    a0 = g.a
    a1 = a0 + h * (1 - a0)
    pre = g.rgb * a0[..., None] * (1 - h[..., None]) + c * h[..., None]
    g.rgb = np.where(a1[..., None] > 0, pre / np.maximum(a1, 1e-6)[..., None], g.rgb)
    g.a = a1


# ------------------------------------------------------------------------------------------------- the terrain tiles
# Three courses of setts in a cell of 16: (top, bottom) of each, and where its setts start (periodic every 16).
COURSES = [(0.0, 5.0), (5.0, 10.0), (10.0, 16.0)]
CUTS = [(2.0, 10.0), (0.0, 6.0, 11.0), (4.0, 12.0)]
KERB_CUTS = (6.0,)              # the kerb: one long slab a cell, its joint never under a sett's
TONES = [5.0, 4.4, 4.6, 5.2, 4.2, 4.8, 4.5]                       # the 7 setts of a cell, by id


def setts(g, kerb=False):
    """The setts of a cell: (tone, id, along, down, width, height, joint). kerb: the first course is a kerb."""
    X, Y = g.X % 16, g.Y % 16
    shape = X.shape
    ident, lx, ly = np.zeros(shape, int), np.zeros(shape, np.float32), np.zeros(shape, np.float32)
    w, h = np.ones(shape, np.float32), np.ones(shape, np.float32)
    n = 0
    for r, (top, bottom) in enumerate(COURSES):
        cuts = KERB_CUTS if (kerb and r == 0) else CUTS[r]
        sel = (Y >= top) & (Y < bottom)
        cs = list(cuts) + [cuts[0] + 16]
        for i in range(len(cuts)):
            a, b = cs[i], cs[i + 1]
            m = sel & (((X - a) % 16) < (b - a))
            ident[m], lx[m], ly[m] = n, ((X - a) % 16)[m], (Y - top)[m]
            w[m], h[m] = b - a, bottom - top
            n += 1
    jw = 1.0 if g.k == 1 else 0.6
    ex, ey = np.minimum(lx, w - jw - lx), np.minimum(ly, h - jw - ly)
    if g.k > 1:                                         # rounded worn corners, where the pixels can say it
        ex, ey = ex + 0.15, ey + 0.15
        e = np.minimum(np.minimum(ex, ey), 1.0 - np.hypot(np.minimum(ex, 1.0) - 1.0, np.minimum(ey, 1.0) - 1.0))
    else:
        e = np.minimum(ex, ey)
    joint = e <= 0
    tone = np.array(TONES + [4.8] * 4, np.float32)[np.minimum(ident, 10)]
    edge = 1.0 if g.k == 1 else 0.6
    # the lamp is on the left: a lit left edge, a lit top, the right edge and the foot in the shade
    tone = tone + np.where(lx < edge, 1.2, 0.0) + np.where(ly < edge, 0.5, 0.0)
    tone = tone - np.where(w - jw - lx < edge, 0.8, 0.0) - np.where(h - jw - ly < edge, 0.6, 0.0)
    if g.k > 1:
        tone = tone + 0.9 * (noise(X, Y, 1, 1, 16, 16, 51) - 0.5) + 0.7 * (noise(X, Y, 3, 2, 16, 16, 52) - 0.5)
        tone = tone + 0.5 * np.clip(1.0 - np.hypot((lx - w / 2) / (w / 2), (ly - h / 2) / (h / 2)), 0, 1)   # a worn crown
    return np.where(joint, 1.0 if g.k > 1 else 0.6, tone), ident, lx, ly, w, h, joint


def tile(k, mask=15, detail=None):
    """One cell. mask: the sides where the same material goes on (1 up, 2 right, 4 down, 8 left)."""
    g = Grid(16, 16, k)
    X, Y = g.X, g.Y
    full = np.ones(X.shape, bool)
    far = np.full(X.shape, 99.0, np.float32)
    dt, dr = far if mask & 1 else Y, far if mask & 2 else 16 - X
    db, dl = far if mask & 4 else 16 - Y, far if mask & 8 else X
    solid = full.copy()
    for a, b in ((dt, dl), (dt, dr), (db, dl), (db, dr)):              # rounded where two open sides meet
        solid &= ~((a < 2) & (b < 2) & (np.hypot(a - 2, b - 2) > 2.0))
    kerb = dt is Y
    tone, ident, lx, ly, w, h, joint = setts(g, kerb)
    fine = 1.0 if k == 1 else 0.6
    if kerb:
        # the kerb: long dressed slabs, a lit top, a dark line under them
        top = (Y < 5) & ~joint
        tone = np.where(top, 6.2 + np.where(lx < fine, 1.4, 0.0) - np.where(w - fine - lx < fine, 0.9, 0.0), tone)
        if k > 1:
            tone = tone + np.where(top, 0.6 * (noise(X, Y, 2, 0.5, 16, 16, 53) - 0.5), 0.0)
        tone = np.where(top & (Y < (2.0 if k == 1 else 1.6)), 7.6, tone)
        tone = np.where(top & (Y >= 4 - fine), 3.6, tone)
        tone = tone - np.where((Y >= 5) & (Y < 6.2) & ~joint, 0.8, 0.0)     # the shade the kerb casts
    g.paint(full, tone, STONE)
    if detail:
        detail(g, ident, lx, ly, joint)
    if kerb:
        g.paint((Y < (1.0 if k == 1 else 0.75)) & ~joint, 9.0, STONE)        # the worn edge of the kerb, the brightest
    # the open sides: a line of lamp light on a left face, a cold rim on a right one, the underside in the shade
    side_lo, side_hi = (1.0, 2.0) if k == 1 else (0.75, 1.35)
    g.paint((dl >= side_lo) & (dl < side_hi) & (dt > 1), np.where(joint, 2.0, 3.0), LIT)
    g.paint((dl >= side_hi) & (dl < side_hi + fine) & ~joint & (dt > 1), 1.0, LIT)
    g.paint((dr >= side_lo) & (dr < side_hi) & (dt > 1), np.where(joint, 2.4, 3.0), STEEL)
    g.paint((db >= side_lo) & (db < side_hi) & (dl >= side_lo) & (dr >= side_lo), np.where(joint, 1.4, 2.0), STEEL)
    g.paint((db >= side_hi) & (db < side_hi + 2) & ~joint, np.maximum(tone - 1.2, 1.0), STONE)
    line = np.minimum(np.minimum(dl, dr), np.minimum(db, dt)) < (1.0 if k == 1 else 0.75)
    for a, b in ((dt, dl), (dt, dr), (db, dl), (db, dr)):
        line |= (a < 2) & (b < 2) & (np.hypot(a - 2, b - 2) > 1.2)
    if kerb:
        line &= ~((Y < 1.0) & (dl >= 1.0) & (dr >= 1.0))          # the kerb's own edge is the top of the ground
    g.paint(line, 0, [OUT, OUT])
    g.a[~solid] = 0
    return g.image()


def corner(k, which):
    """The overlay of a full cell whose diagonal neighbour is empty: the kerb runs on into it, or the shade turns."""
    g = Grid(16, 16, k)
    X = g.X if which in ("TL", "BL") else 16 - g.X
    fine = 1.0 if k == 1 else 0.6
    if which in ("TL", "TR"):
        end = np.hypot(np.maximum(X - 2.4, 0), np.maximum(g.Y - 2.6, 0))
        m = (X < 4.2) & (g.Y < 5) & (end < 2.2)
        g.paint(m, np.where(g.Y < (2.0 if k == 1 else 1.6), 7.0, 5.4), STONE)
        g.paint(m & (g.Y < fine), 8.4, STONE)
        g.paint(m & (X < fine) if which == "TL" else m & (X < fine), 3.0 if which == "TL" else 2.6, LIT if which == "TL" else STONE)
        g.paint((X < fine) & (g.Y < fine), 0, [OUT, OUT])
    else:
        d = np.hypot(X, 16 - g.Y)
        g.paint(d < 3.2, 2.0, STONE)
        g.paint(d < 2.2, 2.0, STEEL)
        g.paint(d < (1.2 if k == 1 else 0.8), 0, [OUT, OUT])
    return g.image()


def variants(k):
    """The 16 full cells: plain setts first (0-3, most of a wall), then what the street keeps. Nothing on an edge,
    and never a crack in the stone: a cracked floor is a thing to break here; only the enamel is crazed."""
    thin = 0.5 if k == 1 else 0.3

    def paint(f):
        return lambda g, ident, lx, ly, joint: f(g, g.X, g.Y, ident, lx, ly, joint)

    def chip(x, y):
        @paint
        def f(g, X, Y, ident, lx, ly, joint):
            d = np.abs(X - x) * 0.7 + np.abs(Y - y + 0.3 * (X - x))
            g.paint((d < 1.1) & ~joint, 3.0, STONE)
            g.paint((d < 1.1) & (X > x + 0.1) & ~joint, 5.8, STONE)
        return f

    def sett(ident_, tone, lit=1.6):            # one sett not like the others: a darker or a paler stone
        @paint
        def f(g, X, Y, ident, lx, ly, joint):
            m = (ident == ident_) & ~joint
            t = tone if k == 1 else tone + 0.8 * (noise(X, Y, 1.5, 1, 16, 16, 61) - 0.5)
            g.paint(m, t, STONE)
            g.paint(m & (lx < (1.0 if k == 1 else 0.6)), tone + lit, STONE)
        return f

    def hole(ident_):                           # a sett gone: the bed of sand under it, in the dark
        @paint
        def f(g, X, Y, ident, lx, ly, joint):
            m = (ident == ident_) & ~joint
            g.paint(m, 1.2, STONE)
            g.paint(m & (ly < (1.0 if k == 1 else 0.7)), 0, [OUT, OUT])
            g.paint(m & (lx > 2.0) & (ly > 2.4), 2.2, STONE)
        return f

    def plate(x0, y0, x1, y1, rivets=True):     # a plate of tarnished brass riveted over the stone
        @paint
        def f(g, X, Y, ident, lx, ly, joint):
            m = (X >= x0) & (X < x1) & (Y >= y0) & (Y < y1)
            t = 2.1 + np.where(X < x0 + (1.0 if k == 1 else 0.6), 1.2, 0.0) - np.where(X >= x1 - (1.0 if k == 1 else 0.6), 1.0, 0.0)
            t = t - np.where(Y >= y1 - (1.0 if k == 1 else 0.6), 0.8, 0.0)
            if k > 1:
                t = t + 0.7 * (noise(X, Y, 2, 1, 16, 16, 62) - 0.5)
            g.paint(m, t, BRASS)
            g.paint((X >= x0 - thin * 2) & (X < x1 + thin * 2) & (Y >= y1) & (Y < y1 + thin * 2) & ~m, 1.6, STONE)    # its shade
            if rivets:
                for x, y in ((x0 + 1.5, y0 + 1.5), (x1 - 1.5, y0 + 1.5), (x0 + 1.5, y1 - 1.5), (x1 - 1.5, y1 - 1.5)):
                    r = 0.6 if k == 1 else 0.55
                    g.paint(np.hypot(X - x, Y - y) < r, 4.6, BRASS)
                    if k > 1:
                        g.paint((np.hypot(X - x, Y - y) < r) & (X > x) & (Y > y), 2.2, BRASS)
        return f

    @paint
    def enamel(g, X, Y, ident, lx, ly, joint):  # a plaque of enamel set in the wall, crazed once, bent twice
        m = (X >= 4.0) & (X < 12.0) & (Y >= 5.0) & (Y < 11.0)
        g.paint(m, 1.2 + np.where(X < 4 + thin * 2, 1.0, 0.0) - np.where(Y >= 11 - thin * 2, 0.9, 0.0), ENAMEL)
        g.paint((X >= 3.4) & (X < 12.6) & (Y >= 4.4) & (Y < 11.6) & ~m, 0.0, BRASS)        # its brass frame
        g.paint((X >= 3.4) & (X < 4.0) & (Y >= 4.4) & (Y < 11.6), 3.6, BRASS)
        path = np.minimum(np.minimum(capsule(X, Y, (5.0, 5.0), (7.4, 7.6), thin / 2), capsule(X, Y, (7.4, 7.6), (6.6, 9.4), thin / 2)),
                          capsule(X, Y, (6.6, 9.4), (9.8, 11.0), thin / 2))
        g.paint(m & (path < 0), 0, [CRACK, CRACK])

    @paint
    def grate(g, X, Y, ident, lx, ly, joint):   # a drain of polished steel, its slots open on the dark
        m = (X >= 4.0) & (X < 12.0) & (Y >= 6.0) & (Y < 11.0)
        g.paint(m, 1.8 + np.where(Y < 6 + thin * 2, 1.0, 0.0), STEEL)
        for x in (5.4, 7.4, 9.4):
            g.paint(m & (X >= x) & (X < x + (1.0 if k == 1 else 0.9)) & (Y >= 7.0) & (Y < 10.0), 0.4, STEEL)
        g.paint((X >= 4.0) & (X < 4 + thin * 2) & m, 3.4, STEEL)

    @paint
    def soot(g, X, Y, ident, lx, ly, joint):
        d = np.hypot(X - 8.2, (Y - 7.0) * 1.7) + (noise(X, Y, 2, 2, 16, 16, 63) - 0.5) * 4.5   # a streak, run down a wall
        d = d + 8 * np.clip(np.maximum(np.abs(X - 8), np.abs(Y - 8)) - 5.6, 0, 9)      # never as far as an edge
        g.paint((d < 5.6) & ~joint, 3.9, STONE)
        g.paint((d < 3.2) & ~joint, 3.2, STONE)

    @paint
    def ring(g, X, Y, ident, lx, ly, joint):    # a mooring ring of steel on its staple
        g.paint(capsule(X, Y, (7.0, 6.0), (9.0, 6.0), 0.9) < 0, 2.4, STEEL)
        d = np.abs(np.hypot((X - 8) / 1.0, (Y - 9.0) / 1.25) - 2.2)
        g.paint(d < (0.6 if k == 1 else 0.45), np.where(X < 8, 3.2, 1.8), STEEL)

    @paint
    def patch(g, X, Y, ident, lx, ly, joint):   # setts relaid smaller, a patch of a newer street
        m = (X >= 3.0) & (X < 13.0) & (Y >= 5.0) & (Y < 13.0)
        sx, sy = (X - 3.0) % 2.5, (Y - 5.0 + np.where(((X - 3.0) // 2.5) % 2 == 1, 1.25, 0)) % 2.5
        jw = 0.7 if k == 1 else 0.45
        j = (sx > 2.5 - jw) | (sy > 2.5 - jw)
        if k == 1:
            j = (np.floor(X) % 3 == 2) | (np.floor(Y + np.where(np.floor(X / 3) % 2 == 1, 1, 0)) % 3 == 2)
        g.paint(m, np.where(j, 1.0, 4.4 + np.where((sx < 0.8) & ~j, 1.0, 0.0)), STONE)

    @paint
    def shards(g, X, Y, ident, lx, ly, joint):  # chips of enamel pressed into the joints
        for x, y, s in ((5.0, 9.6, 1.1), (9.6, 4.8, 0.9), (11.0, 10.2, 1.2)):
            d = np.abs(X - x) + np.abs(Y - y) * 1.4
            g.paint(d < s, np.where(X < x, 2.2, 1.2), ENAMEL)

    @paint
    def rivets(g, X, Y, ident, lx, ly, joint):  # a row of brass rivets left from a sign taken down
        for x in (4.5, 8.0, 11.5):
            g.paint(np.hypot(X - x, Y - 8) < (0.9 if k == 1 else 0.75), np.where(X < x, 4.6, 2.6), BRASS)
            g.paint(np.hypot(X - x - 0.4, Y - 8.9) < 0.6, 1.4, STONE)

    def both(*fs):
        return lambda *a: [f(*a) for f in fs]

    cells = [
        None, chip(6.5, 3.0), chip(10.5, 12.5), sett(3, 3.6), sett(5, 6.0, 1.0), hole(4), plate(3, 4, 13, 12), enamel,
        grate, soot, ring, patch, shards, rivets, both(soot, plate(5, 6, 11, 10, False)), sett(0, 3.4),
    ]
    return [tile(k, 15, d) for d in cells]


# ------------------------------------------------------------------------------------------------ on top of the ground
def decor(k):
    """The 8 overlays of a floor (16 x 16, the ground at y = 12): what a deserted street keeps. Low, never a danger,
    and nothing that could be taken for a creature of the region (no bell, no post, no spring standing)."""
    G = 12.0
    line = 1.0 if k == 1 else 0.7
    fine = 1.0 if k == 1 else 0.6
    cells = []

    def cell(f):
        g = Grid(16, 16, k)
        f(g, g.X, g.Y)
        g.outline(line, OUT)
        g.a[g.Y > G + 1.0] = 0
        cells.append(g.image())

    def grain(g, tone, seed):
        return tone + (0.8 * (noise(g.X, g.Y, 1, 1, 16, 16, seed) - 0.5) if k > 1 else 0.0)

    @cell
    def loose(g, X, Y):                         # three setts that came loose
        for x, w, h, t, tilt in ((3.4, 2.2, 2.6, 5.0, 0.0), (8.6, 2.6, 2.2, 4.4, 0.25), (12.6, 1.8, 1.8, 5.4, -0.2)):
            top = G - h + (X - x) * tilt
            m = (np.abs(X - x) < w) & (Y > top) & (Y < G + 1)
            g.paint(m, grain(g, np.where(X < x - w + fine, t + 1.6, np.where(Y - top < fine, t + 1.0, t)), 70 + int(x)), STONE)

    @cell
    def enamel_bits(g, X, Y):                   # the scales of an enamel sign, fallen
        for x, w, t in ((4.0, 2.6, 2.0), (8.8, 2.0, 3.0), (12.2, 2.4, 1.6)):
            m = (np.abs(X - x) + (G + 0.4 - Y) * 1.6 < w) & (Y < G + 1)
            g.paint(m, np.where(X < x, t + 1.0, t), ENAMEL)

    @cell
    def plate_down(g, X, Y):                    # a brass plate fallen flat, one rivet still in it
        m = (X > 2.4) & (X < 13.6) & (Y > G - 1.6) & (Y < G + 1)
        g.paint(m, grain(g, np.where(Y < G - 1.6 + fine, 4.4, np.where(X < 2.4 + fine, 3.8, 2.6)), 71), BRASS)
        g.paint(np.hypot(X - 10.6, Y - G + 0.6) < (0.6 if k == 1 else 0.5), 5.0, BRASS)

    @cell
    def soot_drift(g, X, Y):                    # soot heaped by a draught against nothing
        top = G - 2.4 * np.exp(-((X - 7.0) / 3.6) ** 2) - 1.2 * np.exp(-((X - 11.5) / 1.8) ** 2) + 0.4
        m = (Y > top) & (np.abs(X - 8) < 6.6) & (Y < G + 1)
        g.paint(m, grain(g, np.where(Y - top < fine, 4.0, 2.6), 72), STONE)

    @cell
    def rim(g, X, Y):                           # a piece of a spoked wheel lying flat: rim and a spoke, no teeth
        rim_ = (np.abs(np.hypot(X - 9, Y - G - 4.0) - 7.0) < (0.6 if k == 1 else 0.7)) & (X < 10.6)    # broken off
        spoke = capsule(X, Y, (9.0, G + 1.0), (5.2, G - 1.2), 0.5) < 0
        m = (rim_ | spoke) & (Y < G + 1)
        g.paint(m, grain(g, np.where(X < 8, 4.2, 3.0), 73), BRASS)

    @cell
    def rubble(g, X, Y):                        # masonry fallen from a cornice
        for x, r, t in ((5.2, 2.6, 4.6), (10.0, 3.2, 4.0)):
            d = np.abs(X - x) * 0.9 + np.abs(Y - G + r * 0.5)
            m = (d < r * 1.2) & (Y > G - r * 1.4) & (Y < G + 1)
            g.paint(m, grain(g, np.where(X < x - r * 0.4, t + 1.4, np.where(Y < G - r * 0.7, t + 0.6, t - 0.6)), 74), STONE)

    @cell
    def washers(g, X, Y):                       # steel washers and a nut, spilt
        for x, w in ((4.6, 1.8), (8.0, 1.4), (11.6, 2.0)):
            m = (np.abs(X - x) < w) & (Y > G - 1.2) & (Y < G + 1)
            g.paint(m, np.where(X < x - w + fine, 4.4, 2.6), STEEL)
            g.paint(m & (np.abs(X - x) < 0.45) & (Y < G), 0, [OUT, OUT])
        m = (np.abs(X - 8.2) < 1.2) & (Y > G - 3.2) & (Y < G - 1.0)
        g.paint(m, np.where(X < 7.6, 4.0, 2.4), STEEL)

    @cell
    def rail(g, X, Y):                          # a length of rail torn from the street, a little bent
        top = G - 1.8 - 0.8 * np.exp(-((X - 9.4) / 2.2) ** 2)
        m = (X > 1.6) & (X < 14.4) & (Y > top) & (Y < G + 1)
        g.paint(m, np.where(Y - top < fine, 4.6, np.where(Y > G - 0.4, 1.6, 2.6)), STEEL)

    assert len(cells) == 8
    return cells


def tiles(k):
    n = 16 * k
    atlas = np.zeros((4 * n, 16 * n, 4), np.uint8)
    rows = [[tile(k, m) for m in range(16)], variants(k), [corner(k, w) for w in ("TL", "TR", "BL", "BR")], decor(k)]
    for r, cells in enumerate(rows):
        for c, img in enumerate(cells):
            atlas[r * n:(r + 1) * n, c * n:(c + 1) * n] = img
    return atlas


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """The style « gear_catwalk »: its row of platforms.png, 48 x 16 (x k): left cap, middle (tiles with itself), right cap.
    A catwalk: a deck of polished steel (the walkable top, its edge lit), under it the side girder of brass that serves
    as its low railing, open in cross braces, riveted at each node; at both ends a brass knee that goes to the wall."""
    g = Grid(80, 16, k)
    X, Y = g.X, g.Y
    m, e = X % 16, np.minimum(X, 80 - X)
    fine = 1.0 if k == 1 else 0.6
    w = 0.3 if k == 1 else 0.45                         # half the width of a brace
    # the deck
    deck = (Y < 3.0) & (e > 1)
    tone = np.where(Y < fine, 5.0, np.where(Y < 2.0, 3.0, 1.6))
    if k > 1:
        tone = tone + 0.5 * (noise(m, Y, 2, 0.5, 16, 16, 81) - 0.5)
    g.paint(deck, tone, STEEL)
    g.paint(deck & (Y >= fine) & (np.minimum(m, 16 - m) < (0.5 if k == 1 else 0.3)), 1.2, STEEL)      # its plates
    # the girder: two chords, posts every 16, a cross in every bay of 8
    top_c = (Y >= 3.0) & (Y < 4.6) & (e > 1.6)
    bot_c = (Y >= 10.0) & (Y < 11.6) & (e > 2.6)
    bay = m % 8
    posts = (np.minimum(m, 16 - m) < 0.75 + (0.0 if k == 1 else -0.1)) & (Y >= 3.0) & (Y < 11.6) & (e > 2.6)
    d1 = np.abs((bay - 0.0) - (Y - 4.6) * 8 / 5.4) * 5.4 / np.hypot(8, 5.4)
    d2 = np.abs((8.0 - bay) - (Y - 4.6) * 8 / 5.4) * 5.4 / np.hypot(8, 5.4)
    braces = ((d1 < w) | (d2 < w)) & (Y >= 4.6) & (Y < 10.0) & (e > 3.0)
    girder = top_c | bot_c | posts | braces
    t = np.where(top_c, np.where(Y < 3.0 + fine, 2.0, 3.4), np.where(bot_c, np.where(Y < 10 + fine, 3.8, 2.4), 3.0))
    t = t + np.where(posts & (np.minimum(m, 16 - m) < 0.4) & ~(top_c | bot_c), 1.0, 0.0)
    if k > 1:
        t = t + 0.5 * (noise(m, Y, 1, 1, 16, 16, 82) - 0.5)
    g.paint(girder, t, BRASS)
    # the lamp's line on the left flank of the braces that lean so
    g.paint(braces & (d2 < w) & ((8.0 - bay) - (Y - 4.6) * 8 / 5.4 < 0) & (e > 3.0), 4.4, BRASS)
    for nx, ny in ((0, 3.8), (8, 3.8), (0, 10.8), (8, 10.8)):          # the rivets at the nodes
        r = np.hypot(np.minimum(np.abs(m - nx), np.abs(m - nx - 16)), Y - ny)
        g.paint((r < (0.7 if k == 1 else 0.6)) & (e > 2.6), 5.0, BRASS)
    # the knees at both ends: a brass plate from the deck down to the wall, two rivets, a lit edge on the left one
    knee = (e > 1) & (e < 6.0) & (Y >= 3.0) & (Y < 14.0 - 1.7 * (e - 1))
    g.paint(knee, np.where(e < 1 + fine, np.where(X < 40, 4.4, 1.6), 2.6), BRASS)
    for yy in (5.0, 8.0):
        g.paint(knee & (np.hypot(e - 2.6, Y - yy) < (0.7 if k == 1 else 0.6)), 4.8, BRASS)
    g.paint(deck & (e <= 2.4), np.where(Y < fine, 5.0, 2.6), STEEL)
    g.outline(1.0 if k == 1 else 0.7, OUT)
    # open: the room is seen through the girder (finer, the outline stays round the bars)
    inner = (Y >= (4.6 if k == 1 else 4.6 + fine)) & (Y < 10.0) & (e > 3.0) & ~girder
    near_bar = np.zeros_like(inner)
    r = 0 if k == 1 else max(1, int(round(0.7 * k * g.ss)))         # x1: the holes open right to the bars
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy <= r * r:
                near_bar |= np.roll(np.roll(girder, dy, 0), dx, 1)
    g.a[inner & ~near_bar] = 0
    img = g.image()
    n = 16 * k
    return np.concatenate([img[:, 0:n], img[:, 2 * n:3 * n], img[:, 4 * n:5 * n]], 1)


# ------------------------------------------------------------------------------------------------- the background
W, H = 640, 360
SKY = ["#0f1116", "#13161c", "#171a21", "#1b1f26", "#1f232b", "#232830", "#282d36", "#2c323c", "#323843"]
FAR = ["#121419", "#161920", "#1a1e25", "#1f232b", "#242931", "#2a2f38", "#30363f"]
MID = ["#0d0f13", "#111318", "#15181e", "#1a1d24", "#1f232a", "#262a32", "#2e333c"]
NEAR = ["#07080b", "#0a0b0f", "#0e1014", "#121419", "#181b21", "#20242b"]
SOOT = "#3a3f48"


def wrap(X, x):
    return (X - x + W / 2) % W - W / 2


def dith(k, n):
    return np.tile(bayer(n, n, n), (H * k // n, W * k // n))


def skyline(X, seed, base, lo, hi, wmin, wmax):
    """A row of roofs, periodic every W: (the roof's height at X, the building's id, along it, its width)."""
    r = np.random.default_rng(seed)
    edges, x = [], 0.0
    while x < W - wmin:
        edges.append(x)
        x += r.uniform(wmin, wmax)
    edges.append(float(W))
    n = len(edges) - 1
    heights = r.uniform(lo, hi, n)
    kinds = r.integers(0, 4, n)                         # 0 flat, 1 gable, 2 mansard, 3 hipped with a chimney
    u = (X + 0.5 * edges[1]) % W                       # x = 0 in the middle of a house: no wall on the seam
    i = np.clip(np.searchsorted(np.array(edges), u, side="right") - 1, 0, n - 1)
    left, width = np.array(edges)[i], np.diff(np.array(edges))[i]
    along = u - left
    c = np.abs(along / width - 0.5) * 2                 # 0 in the middle, 1 at the walls
    hgt = heights[i]
    kind = kinds[i]
    roof = np.where(kind == 1, hgt + 0.35 * width * (1 - c),
                    np.where(kind == 2, hgt + np.where(c < 0.7, 14.0, 14.0 * (1 - c) / 0.3),
                             np.where(kind == 3, hgt + 0.2 * width * np.clip(1.2 - c, 0, 1), hgt)))
    chimney = (kind == 3) & (np.abs(along - width * 0.72) < 2.5)
    roof = np.where(chimney, np.maximum(roof, hgt + 0.2 * width * 0.6 + 9), roof)
    return base - roof, i, along, width


def tower(X, Y, x, top, base, half, spire, arches=3):
    """A clock tower with no face: a shaft, a belfry open in `arches` arches (never two: two would make a pair of eyes),
    a pointed roof. (mask, belfry openings)."""
    dx = wrap(X, x)
    shaft = (np.abs(dx) < half) & (Y > top) & (Y < base)
    cornice = (np.abs(dx) < half + 2) & (np.abs(Y - top - 2) < 2)
    roof = (Y <= top) & (Y > top - spire) & (np.abs(dx) < (half + 1) * (Y - (top - spire)) / spire)
    finial = (np.abs(dx) < 0.8) & (Y <= top - spire + 0.5) & (Y > top - spire - 7)
    belfry = np.zeros(X.shape, bool)
    pitch = 2 * half / arches
    hw = pitch * (0.32 if arches > 1 else 0.36)
    for i in range(arches):
        bx = dx - (-half + pitch * (i + 0.5))
        belfry |= (np.abs(bx) < hw) & (Y > top + 8) & (Y < top + 28) & ((Y > top + 8 + hw) | (np.hypot(bx, Y - top - 8 - hw) < hw))
    return shaft | cornice | roof | finial, belfry & shaft


def wheel(X, Y, x, y, radius, spokes, phase, stubs, seed):
    """A great spoked wheel in the far shadow: rim, hub, spokes, and a few BROKEN stubs at uneven places (no crown)."""
    dx, dy = wrap(X, x), Y - y
    rr = np.hypot(dx, dy)
    a = np.arctan2(dy, dx)
    rim = (rr < radius) & (rr > radius * 0.86)
    hub = rr < radius * 0.14
    sp = np.zeros(X.shape, bool)
    for s in range(spokes):
        t = phase + s * 2 * np.pi / spokes
        sp |= (np.abs(np.sin(a - t)) * rr < radius * 0.035 + 1.0) & (np.cos(a - t) > 0) & (rr < radius * 0.9)
    r = np.random.default_rng(seed)
    st = np.zeros(X.shape, bool)
    for t in r.uniform(0, 2 * np.pi, stubs):
        size = r.uniform(0.05, 0.11) * radius
        st |= (np.abs(np.sin(a - t)) * rr < size * 0.6) & (np.cos(a - t) > 0) & (rr >= radius * 0.95) & (rr < radius + size)
    return rim | hub | sp | st, rr


def sky(k):
    """The vault of the cave over the city, steel grey, soot in it, the far lamps warming its foot."""
    g = Grid(W, H, k, 1, 0.5)                                        # half tones, even at x1: a calm wall, no grain
    X, Y = g.X, g.Y
    D = dith(k, 8)
    smoke = 0.6 * noise(X, Y, 90, 30, W, H, 101) + 0.4 * noise(X, Y, 40, 14, W, H, 102)
    t = 1.0 + 6.0 * np.clip((Y - 20) / 280, 0, 1) ** 1.2 + 1.6 * (smoke - 0.5)
    # the rock of the vault, hardly there: long seams leaning the same way
    seam = np.abs(((X + 0.55 * Y) % 80) - 40) < 1.2
    t = t - np.where(seam & (Y < 150) & (noise(X, Y, 30, 20, W, H, 103) > 0.5), 0.8, 0.0)
    g.paint(g.a == 0, t, SKY, D)
    for x, a in ((70, 0.20), (250, 0.14), (430, 0.22), (580, 0.12)):    # the lamps of the city, far, in the soot
        glow(g, g.a > 0, a * np.exp(-(wrap(X, x) / 120) ** 2 - ((Y - 300) / 70) ** 2), LAMP, D)
    return g.image()


def far(k):
    """The far city: great wheels in the shadow over the roofs, two faceless clock towers, a dome, a few lamps."""
    g = Grid(W, H, k, 1, 0.5)
    X, Y = g.X, g.Y
    D = dith(k, 4)
    fine = 1.0 if k == 1 else 0.5
    haze = np.clip((Y - 160) / 160, 0, 1)
    # the wheels, behind everything, barely darker than the vault
    for x, y, rad, sp, ph, st, seed in ((150, 150, 104, 6, 0.3, 3, 201), (470, 196, 76, 5, 1.1, 2, 202), (612, 118, 46, 4, 0.7, 2, 203)):
        m, rr = wheel(X, Y, x, y, rad, sp, ph, st, seed)
        g.paint(m, 3.4 + 1.6 * haze, FAR, D)
        g.paint(m & (wrap(X, x) < 0) & (rr > rad * 0.86) & (rr < rad * 0.86 + 1.2 * fine * 2), 4.6 + 1.6 * haze, FAR, D)
    # the roofs
    sk, ident, along, width = skyline(X, 211, 300, 30, 90, 18, 46)
    roofs = Y > sk
    t = 2.0 + 2.4 * haze
    g.paint(roofs, t, FAR, D)
    g.paint(roofs & (along < 1.2 * fine * 2), t + 1.2, FAR, D)                    # the lamp side of each house
    # the towers and a dome
    for x, top, half, spire in ((96, 118, 13, 38), (352, 92, 16, 46)):
        m, bel = tower(X, Y, x, top, 330, half, spire)
        g.paint(m, 1.8 + 2.0 * haze, FAR, D)
        g.paint(m & (wrap(X, x) < -half + 1.4 * fine * 2) & (Y > top), 3.2 + 2.0 * haze, FAR, D)
        g.paint(bel, 3.0, FAR, D)
        g.paint(bel & (Y > top + 22), 3.6, FAR, D)
    dx = wrap(X, 520)
    dome = (np.hypot(dx, (Y - 214) * 1.25) < 40) & (Y < 214) | ((np.abs(dx) < 40) & (Y >= 214)) & (Y < 330)
    dome |= (np.abs(dx) < 1.0) & (Y < 184) & (Y > 166)
    g.paint(dome, 2.2 + 2.0 * haze, FAR, D)
    g.paint(dome & (dx < -10) & (dx > -40) & (np.hypot(dx, (Y - 214) * 1.25) > 38.4), 3.6, FAR, D)
    ribs = dome & (Y < 214) & (np.abs(((np.arctan2(Y - 214, dx) * 6 / np.pi) % 1) - 0.5) < 0.04)
    g.paint(ribs, 1.4 + 2.0 * haze, FAR, D)
    # a few lamps still lit, far down the streets
    r = np.random.default_rng(212)
    for x in r.uniform(0, W, 9):
        y = r.uniform(270, 312)
        d = np.hypot(wrap(X, x), Y - y)
        glow(g, g.a > 0, 0.55 * np.exp(-(d / 9) ** 2), LAMP, D, 8)
        g.paint(d < 1.0 * fine + 0.2, 0, ["#d8ac70", "#d8ac70"])
    return g.image()


def mid(k):
    """The near streets: tall houses with cornices and dark windows, a belfry with its bell, an arcade across, and the
    street lamps along the quay, each in its halo. The lamp light comes from the left: the left flanks are lit."""
    g = Grid(W, H, k, 1, 0.5)
    X, Y = g.X, g.Y
    D = dith(k, 4)
    fine = 1.0 if k == 1 else 0.5
    haze = np.clip((Y - 200) / 140, 0, 1)
    sk, ident, along, width = skyline(X, 301, 318, 70, 160, 34, 74)
    houses = Y > sk
    t = 1.6 + 1.6 * haze
    g.paint(houses, t, MID, D)
    # cornices under every roof line and one floor down
    for off in (0, 26):
        band = houses & (np.abs(Y - (sk + 6 + off)) < 1.6)
        g.paint(band, t + 1.0, MID, D)
        g.paint(houses & (Y >= sk + 7.6 + off) & (Y < sk + 7.6 + off + fine), t - 0.8, MID, D)
    # windows: tall, dark, in rows; a few with a dim warm pane
    wx = (along - 6) % 12
    wy = (Y - sk - 14) % 26
    win = houses & (along > 5) & (width - along > 5) & (wx < 5) & (wy > 6) & (wy < 19) & (Y < 300)
    g.paint(win, 0.4, MID, D)
    g.paint(win & (wx < 1.0 * fine * 2), t + 0.6, MID, D)
    r = np.random.default_rng(302)
    lit = r.random(97) < 0.07
    wid = (ident * 31 + np.floor((along - 6) / 12).astype(int) * 7 + np.floor((Y - sk - 14) / 26).astype(int)) % 97
    g.paint(win & lit[wid] & (wy > 12), 0.6, ["#2a241e", "#463826", "#5a4630"], D)
    # the lamp side
    g.paint(houses & (along < 1.6 * fine * 2) & (Y > sk + 2), t + 2.0, MID, D)
    # a belfry with its bell
    x0, top, half = 214, 96, 22
    m, bel = tower(X, Y, x0, top, 330, half, 30, arches=1)
    g.paint(m, 2.0 + 1.6 * haze, MID, D)
    g.paint(m & (wrap(X, x0) < -half + 1.6 * fine * 2) & (Y > top), 4.2, MID, D)
    g.paint(bel, 0.3, MID, D)
    u = wrap(X, x0)
    tb = np.clip((Y - top - 15) / 11, 0, 1)                            # the bell, hung in its arch: crown, waist, lip
    flare = 3.2 + 1.2 * tb + 3.8 * tb ** 5
    crown = np.hypot(u / 3.4, (Y - top - 15.4) / 2.6) < 1
    bell = ((Y > top + 15) & (Y < top + 26) & (np.abs(u) < flare)) | crown | ((np.abs(u) < 1.0) & (Y > top + 11) & (Y <= top + 13.4))
    bell |= (Y >= top + 26) & (Y < top + 27.2) & (np.abs(u) < 8.4)
    g.paint(bell, 1.4, BRASS, D)
    g.paint(bell & (u < -flare + 1.4 * fine * 2) & (Y > top + 15), 2.8, BRASS, D)
    g.paint((np.abs(u) < half * 0.9) & (Y > top + 10.4) & (Y < top + 11.4), 0.8, MID, D)      # its beam
    # the arcade across the street, on thin arches
    ax = wrap(X, 430)
    run = (np.abs(ax) < 96) & (Y > 206) & (Y < 216)
    legs = (np.abs(ax) < 96) & (Y >= 216) & (Y < 330) & ~((np.abs(((ax + 96) % 32) - 16) < 12) &
                                                      ((Y > 228) | (np.hypot(((ax + 96) % 32) - 16, Y - 228) < 12)))
    g.paint(run | legs, 2.4 + 1.4 * haze, MID, D)
    g.paint(run & (Y < 206 + fine), 4.4, MID, D)
    # the quay: a parapet and the lamps on it
    quay = Y > 318 + 1.5 * np.sin(X * 2 * np.pi / W * 3)
    g.paint(quay, 1.4, MID, D)
    g.paint(quay & (Y < 321 + 1.5 * np.sin(X * 2 * np.pi / W * 3)), 3.2, MID, D)
    for x in (40, 200, 360, 520):
        dx = wrap(X, x)
        post = ((np.abs(dx) < 1.0) & (Y > 282) & (Y < 320)) | ((np.abs(dx) < 2.2) & (Y > 312) & (Y < 320))
        post |= (np.abs(dx) < 2.6) & (Y > 276) & (Y <= 282) & (np.abs(dx) < 2.6 - (282 - Y) * 0.2)
        g.paint(post, 0.6, MID, D)
        glow(g, g.a > -1, 0.42 * np.exp(-(np.hypot(dx, Y - 279) / 26) ** 2), LAMP, D, 10)
        g.paint((np.abs(dx) < 1.6) & (Y > 277) & (Y < 281.5), 0, ["#f2d29a", "#f2d29a"])
    return g.image()


def abyss(k):
    """The soot that drifts through the streets: a low bank, thicker at its foot. Meant to drift (the layer's scroll)."""
    g = Grid(W, H, k, 1, 0.5)
    X, Y = g.X, g.Y
    D = dith(k, 8)
    n = 0.55 * noise(X, Y, 64, 18, W, H, 401) + 0.3 * noise(X, Y, 24, 9, W, H, 402) + 0.15 * noise(X, Y, 8, 4, W, H, 403)
    body = np.clip((Y - 226) / 90, 0, 1) ** 1.3
    a = np.clip(body * (0.35 + 0.9 * (n - 0.35)), 0, 0.62)
    a = np.where(Y > 340, np.maximum(a, 0.5 * np.clip((Y - 340) / 20, 0, 1)), a)
    lvl = np.floor(a * 10 + D) / 10
    g.rgb[...] = np.array(col(SOOT)[:3], np.float32)
    lit = 0.25 * np.clip(1 - np.abs(wrap(X, 300)) / 260, 0, 1) * np.clip((Y - 240) / 60, 0, 1)
    g.rgb = g.rgb * (1 - 0.6 * lit[..., None]) + np.array(col(LAMP)[:3], np.float32) * 0.6 * lit[..., None]
    g.a = np.clip(lvl, 0, 1).astype(np.float32)
    return g.image()


def near(k):
    """Close to us, almost black: a riveted beam across the top with chains hanging, a tall street lamp with its halo,
    the balustrade of a quay along the bottom."""
    g = Grid(W, H, k, 1, 0.5)
    X, Y = g.X, g.Y
    fine = 1.0 if k == 1 else 0.5
    D = dith(k, 4)
    t = 1.6 + 1.2 * np.clip((Y - 220) / 120, 0, 1)
    beam = Y < 18 + 2 * np.sin(X * 2 * np.pi / W)
    knees = np.zeros(X.shape, bool)
    for x in (110, 430):
        dx = wrap(X, x)
        # a curved knee under the beam on each side of a hanger
        knees |= (np.abs(dx) < 30) & (Y < 48) & (np.hypot(np.abs(dx) - 30, Y - 48) > 28) | ((np.abs(dx) < 3) & (Y < 52))
    chains = np.zeros(X.shape, bool)
    for x, length in ((250, 96), (284, 62), (560, 120)):
        dx = wrap(X, x)
        link = (Y > 18) & (Y < 18 + length) & np.where(((Y - 18) // 5) % 2 == 0,
                                                       np.abs(np.abs(dx) - 1.5) < 0.6 * fine + 0.3, np.abs(dx) < 0.6 * fine + 0.2)
        chains |= link
        chains |= (np.abs(dx) < 2.6) & (Y >= 18 + length) & (Y < 18 + length + 4)
    # the balustrade: a rail, balusters, a plinth
    rail = (Y > 300) & (Y < 306)
    bal_x = (X % (W / 36)) - W / 72                      # 36 balusters: the plane wraps
    baluster = (Y >= 306) & (Y < 340) & (np.abs(bal_x) < 2.2 + 1.6 * np.exp(-((Y - 322) / 6) ** 2) - 1.0 * np.exp(-((Y - 312) / 3) ** 2))
    plinth = Y >= 338
    # the street lamp
    lx_ = wrap(X, 520)
    pole = (np.abs(lx_) < 2.2 + np.clip((Y - 280) / 20, 0, 1) * 2.4) & (Y > 150) & (Y < 340)
    arm = (Y > 146) & (Y < 150) & (lx_ > -16) & (lx_ < 2)
    lantern = (np.abs(lx_ + 14) < 4.4 - np.clip(Y - 160, 0, 10) * 0.12) & (Y > 151) & (Y < 166)
    cap = (np.abs(lx_ + 14) < 5.4 - (154 - Y) * 0.9) & (Y > 147) & (Y <= 154)
    ring = (np.abs(lx_) < 4.0) & (np.abs(Y - 236) < 2.2)
    m = beam | knees | chains | rail | baluster | plinth | pole | arm | cap | lantern
    g.paint(m, t, NEAR, D)
    g.paint(beam & (Y > 13) & (Y < 13 + fine), t + 1.2, NEAR, D)
    g.paint(beam & (np.abs(((X % (W / 26)) - W / 52)) < 1.0) & (np.abs(Y - 8) < 1.0), t + 1.6, NEAR, D)     # rivets
    g.paint(rail & (Y < 301 + fine), t + 2.0, NEAR, D)
    g.paint(baluster & (bal_x < -1.0) & (bal_x > -1.0 - 1.4 * fine), t + 1.4, NEAR, D)
    g.paint(pole & (lx_ < -1.6) & (lx_ > -1.6 - 1.4 * fine - np.clip((Y - 280) / 20, 0, 1) * 2.4), t + 1.6, NEAR, D)
    g.paint(ring, 3.0, BRASS, D)
    g.paint(ring & (lx_ < -2.0), 4.0, BRASS, D)
    glow(g, np.ones(X.shape, bool), 0.5 * np.exp(-(np.hypot(lx_ + 14, Y - 160) / 30) ** 2), LAMP, D, 12)
    g.paint(lantern & (np.abs(lx_ + 14) < 3.0), 0, ["#f2d29a", "#f2d29a"])
    g.paint(lantern & (np.abs(lx_ + 14) < 1.0) & (Y > 155) & (Y < 163), 0, ["#fbe8c0", "#fbe8c0"])
    return g.image()


def fg_suie(k):
    """In front of everything and moving with the world: flakes of soot and a few thin wisps, hardly there."""
    g = Grid(W, H, k, 1, 0.5)
    X, Y = g.X, g.Y
    D = dith(k, 8)
    wisp = 0.6 * noise(X, Y, 70, 12, W, H, 501) + 0.4 * noise(X, Y, 22, 6, W, H, 502)
    band = np.exp(-((Y - 150) / 70) ** 2)
    a = np.clip((wisp - 0.62) * 0.9, 0, 0.16) * band
    g.rgb[...] = np.array(col("#4a4f58")[:3], np.float32)
    g.a = (np.floor(a * 20 + D) / 20).astype(np.float32)
    r = np.random.default_rng(503)
    fl = np.zeros(X.shape, bool)
    for x, y, s in zip(r.uniform(0, W, 70), r.uniform(40, 320, 70), r.uniform(0.5, 1.2, 70)):
        fl |= (np.abs(wrap(X, x)) < s) & (np.abs(Y - y) < s * 0.7)
    g.rgb[fl] = np.array(col("#262a31")[:3], np.float32)
    g.a[fl] = 0.85
    return g.image()


PLANES = [("sky", sky), ("far", far), ("mid", mid), ("abyss", abyss), ("near", near), ("fg_suie", fg_suie)]


# ------------------------------------------------------------------------------------------------------------ files
META = {"texture": f"textures/tiles/{MATERIAL}.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


def images(k):
    yield f"textures/tiles/{MATERIAL}.png", tiles(k)
    for name, draw in PLANES:
        yield f"{BG}/{name}.png", draw(k)


def json_text():
    import json
    return json.dumps(META, indent=2, ensure_ascii=False) + "\n"


def generate():
    """The x1 files, into assets/ (the step of generate.py)."""
    done = [os.path.join(ASSETS, f"textures/tiles/{MATERIAL}.json")]
    with open(done[0], "w", encoding="utf-8") as f:
        f.write(json_text())
    for rel, img in images(1):
        done.append(os.path.join(ASSETS, rel))
        os.makedirs(os.path.dirname(done[-1]), exist_ok=True)
        Image.fromarray(img, "RGBA").save(done[-1], optimize=True)
    return done


def sheet_row_ok():
    """The row « gear_catwalk » of the shared sheet (platforms.py puts it there) is the one drawn here."""
    import json
    row = json.load(open(os.path.join(ASSETS, "textures/tiles/platforms.json"), encoding="utf-8"))["styles"].get(PLATFORM)
    return row is not None and np.array_equal(load_png("textures/tiles/platforms.png")[row * 16:(row + 1) * 16], platform_rows(1))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="write under this folder instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if a.scale > 1 and (a.check or not a.out):
        ap.error("--scale 2 or 4 needs --out DIR (never assets/), without --check")
    if a.out and os.path.realpath(a.out).startswith(os.path.realpath(ASSETS)):
        ap.error("--out is never assets/")
    root = a.out or ASSETS
    meta = os.path.join(root, f"textures/tiles/{MATERIAL}.json")
    bad = []
    if a.check:
        if not os.path.exists(meta) or open(meta, encoding="utf-8").read() != json_text():
            bad.append(meta)
    else:
        os.makedirs(os.path.dirname(meta), exist_ok=True)
        with open(meta, "w", encoding="utf-8") as f:
            f.write(json_text())
    todo = list(images(a.scale))
    if a.scale > 1:
        todo.append((f"textures/tiles/{PLATFORM}.png", platform_rows(a.scale)))     # its row, for platforms.png x4
    for rel, img in todo:
        path = os.path.join(root, rel)
        if a.check:
            if not os.path.exists(path) or not np.array_equal(load_png(rel), img):
                bad.append(path)
            continue
        os.makedirs(os.path.dirname(path), exist_ok=True)
        Image.fromarray(img, "RGBA").save(path, optimize=True)
        print(path)
    if a.check and not sheet_row_ok():
        bad.append(f"textures/tiles/platforms.png: its {PLATFORM} (generate.py platforms)")
    for p in bad:
        print("not what the script makes:", p)
    if a.check and not bad:
        print("OK")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
