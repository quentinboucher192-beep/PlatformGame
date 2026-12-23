#!/usr/bin/env python3
"""L'Outremonde, « La Forge noyée »: its terrain material, its one-way platform and its background.

* textures/tiles/drowned_slag.png/.json: fire bricks laid in herringbone, black with soot, under a skin of cooled slag
  that ran down and froze. Same atlas as every material (tiles.py). The light comes FROM BELOW: the undersides glow a
  dull red, nothing else in the game is lit that way.
* platform_rows(): the style « forge_grate » (the fire bars of a furnace), the three cells of its row of
  textures/tiles/platforms.png; platforms.py puts them there.
* backgrounds/outremonde_forge/{sky,far,mid,abyss,near}.png: a drowned hall, arcades, bottle kilns with the marks of
  the tides of lava, the swell itself, and the pillars close to us.

Everything is a drawing in logical pixels, sampled at the scale asked: x4 is the same drawing with finer lines (grain,
thinner joints), never an enlargement. Deterministic.

    python3 tools/assetgen/environment/outremonde_forge.py                       x1, into assets/
        --scale 4 --out DIR     the same files 4 times finer under DIR (and tiles/forge_grate.png, the platform's row)
        --check                 the files of assets/ are the ones this script makes
"""
import argparse
import os
import sys

sys.dont_write_bytecode = True

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from helpers import ASSETS, bayer, col, load_png  # noqa: E402
from PIL import Image  # noqa: E402

MATERIAL = "drowned_slag"
PLATFORM = "forge_grate"
BG = "backgrounds/outremonde_forge"
MAP_COLOR = "#8f8478"           # the cooled slag: far from basalt's and forge_metal's browns, and from the roots
OUT = "#0b0607"

BRICK = ["#100909", "#1b100f", "#251614", "#301c17", "#3b241d", "#4c3026", "#61402f"]
SLAG = ["#0f0a0b", "#1b1314", "#2c2121", "#433533", "#66544f", "#8f7a70", "#b8a392"]
EMBER = ["#2a0f0c", "#4a180f", "#742612", "#a03a18"]


# ---------------------------------------------------------------------------------------------- sampling and colours
class Grid:
    """The points of a drawing of w x h logical pixels: the centres of its pixels at scale k (ss: sub-samples)."""

    def __init__(self, w, h, k, ss=None, step=None):
        self.k, self.ss = k, ss if ss is not None else (2 if k > 1 else 1)
        self.step = step or (1.0 if k == 1 else 0.5)
        n = k * self.ss
        self.X, self.Y = np.meshgrid((np.arange(w * n, dtype=np.float32) + 0.5) / n, (np.arange(h * n, dtype=np.float32) + 0.5) / n)
        self.rgb = np.zeros(self.X.shape + (3,), np.float32)
        self.a = np.zeros(self.X.shape, np.float32)

    def paint(self, m, tone, ramp, dither=None):
        """The colours of `ramp` at the indices `tone`, where `m`, by steps of `self.step`."""
        tone = np.broadcast_to(np.asarray(tone, np.float32), self.X.shape)[m]
        step = self.step
        pal = np.array([col(c)[:3] for c in ramp], np.float32)
        t = np.clip(tone, 0, len(ramp) - 1) / step
        t = np.floor(t + (0.5 if dither is None else dither[m])) * step
        t = np.clip(t, 0, len(ramp) - 1)
        i = np.minimum(t.astype(int), len(ramp) - 2)
        f = (t - i)[:, None]
        self.rgb[m] = pal[i] * (1 - f) + pal[i + 1] * f
        self.a[m] = 1.0

    def outline(self, width, colour=OUT):
        """A line of `width` logical pixels around what is drawn, outside it."""
        n = self.k * self.ss
        r = max(1, int(round(width * n)))
        solid = self.a > 0
        wide = solid.copy()
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if 0 < dx * dx + dy * dy <= r * r:
                    sh = np.zeros_like(solid)
                    ys, xs = slice(max(0, dy), solid.shape[0] + min(0, dy)), slice(max(0, dx), solid.shape[1] + min(0, dx))
                    yo, xo = slice(max(0, -dy), solid.shape[0] + min(0, -dy)), slice(max(0, -dx), solid.shape[1] + min(0, -dx))
                    sh[ys, xs] = solid[yo, xo]
                    wide |= sh
        m = wide & ~solid
        self.rgb[m] = col(colour)[:3]
        self.a[m] = 1.0

    def image(self):
        s = self.ss
        h, w = self.a.shape
        pre = (self.rgb * self.a[..., None]).reshape(h // s, s, w // s, s, 3).mean((1, 3))
        a = self.a.reshape(h // s, s, w // s, s).mean((1, 3))
        rgb = pre / np.maximum(a, 1e-6)[..., None]
        return np.dstack([np.round(rgb), np.round(a * 255)]).astype(np.uint8) * (a > 0)[..., None].astype(np.uint8)


def noise(X, Y, cx, cy, px, py, seed):
    """Smooth value noise 0..1 of cells cx x cy, periodic every px x py (multiples of the cells)."""
    nx, ny = int(round(px / cx)), int(round(py / cy))
    lat = np.random.default_rng(seed).random((ny, nx)).astype(np.float32)
    u, v = X / cx, Y / cy
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    fu, fv = u - i, v - j
    fu, fv = fu * fu * (3 - 2 * fu), fv * fv * (3 - 2 * fv)
    g = lambda di, dj: lat[(j + dj) % ny, (i + di) % nx]  # noqa: E731
    return (g(0, 0) * (1 - fu) + g(1, 0) * fu) * (1 - fv) + (g(0, 1) * (1 - fu) + g(1, 1) * fu) * fv


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def capsule(X, Y, a, b, r):
    """Signed distance to a thick line (negative inside)."""
    vx, vy = b[0] - a[0], b[1] - a[1]
    t = np.clip(((X - a[0]) * vx + (Y - a[1]) * vy) / max(vx * vx + vy * vy, 1e-6), 0, 1)
    return np.hypot(X - a[0] - t * vx, Y - a[1] - t * vy) - r


# ------------------------------------------------------------------------------------------------- the terrain tiles
TONES = {0: 3.0, 1: 2.2, 2: 3.4, 3: 2.6, 4: 2.2, 5: 3.0, 6: 2.6, 7: 1.9}    # the soot of the 8 bricks of a tile


def bricks(g):
    """Herringbone of bricks 8 x 4, periodic every 16 x 16: (tone, brick id, along, across, joint)."""
    X, Y = g.X % 16, g.Y % 16
    i, j = np.floor(X / 4).astype(int), np.floor(Y / 4).astype(int)
    d = (i - j) % 4
    flat = d < 2                                        # lying bricks (two cells wide), else standing ones
    bx, by = np.where(flat, i - d, i), np.where(flat, j, np.where(d == 3, j, j - 1))
    lx, ly = X - bx * 4, Y - by * 4                     # in the brick, from its top left corner
    lx, ly = np.where(lx < 0, lx + 16, lx), np.where(ly < 0, ly + 16, ly)
    w, h = np.where(flat, 8, 4), np.where(flat, 4, 8)
    ident = np.where(flat, by % 4, 4 + bx % 4)
    jw = 1.0 if g.k == 1 else 0.7
    ex, ey = np.minimum(lx, w - jw - lx), np.minimum(ly, h - jw - ly)      # the joint: right and under each brick
    if g.k > 1:                                         # worn corners, only there when the pixels can say it
        ex, ey = ex + 0.12, ey + 0.12
        e = np.minimum(np.minimum(ex, ey), np.hypot(np.minimum(ex, 0.9) - 0.9, np.minimum(ey, 0.9) - 0.9) * -1 + 0.9)
    else:
        e = np.minimum(ex, ey)
    joint = e <= 0
    tone = np.vectorize(TONES.get, otypes=[np.float32])(ident)
    low = h - jw - ly                                   # lit from below: the lower edge clear, the upper one in the dark
    tone = tone + np.where(low < 1, 0.7, 0.0) - np.where((ly < 1) & ~flat, 0.6, 0.0)
    if g.k > 1:
        tone = tone + 1.1 * (noise(X, Y, 1, 1, 16, 16, 5) - 0.5) + 0.9 * (noise(X, Y, 4, 2, 16, 16, 6) - 0.5)
        tone = tone - np.where(noise(X, Y, 0.5, 0.5, 16, 16, 7) > 0.93, 1.2, 0.0)      # the pits of the fire
    return np.where(joint, 0.5 if g.k > 1 else 0.0, tone), ident, lx, ly, joint


# the frozen drips of the slag, periodic: (x, radius, how low)
DRIPS = [(3.4, 1.3, 6.4), (10.4, 1.7, 9.0), (13.4, 0.9, 5.4)]
LIP = 3.3


def slag_field(X, Y, drips, lip=LIP):
    s = Y - lip
    for x, r, low in drips:
        dx = X - x
        bulb = np.hypot(dx, Y - low + r + 0.25) - r - 0.25                  # a drop, heavier at its end
        neck = np.maximum(np.abs(dx) - 0.78 * r, Y - low + r)
        s = smin(s, np.minimum(bulb, neck), 1.6)
    return s


def paint_slag(g, m, s, drips):
    """The slag where s < 0: a clear skin on top, black glass under it, a gloss on each drip, no light on it from below."""
    X, Y = g.X, g.Y
    inside = m & (s < 0)
    tone = np.where(Y < (1.0 if g.k == 1 else 0.8), 5.2, np.where(Y < 2, 3.9, 2.2))
    tone = np.where((s > -1.0) & (Y >= 2), 1.2, tone)
    if g.k > 1:
        tone = tone + np.where(Y < 2.6, 1.6, 0.7) * (noise(X, Y, 2, 0.5, 16, 16, 11) - 0.5)
        tone = np.where((s > -0.45) & (Y >= 1.6), 0.3, tone)
    else:
        tone = np.where((Y < 1) & ((np.floor(X) % 7) == 4), 6, tone)
    g.paint(inside, tone, SLAG)
    w = 0.5 if g.k == 1 else 0.24
    for x, r, low in drips:
        g.paint(inside & (np.abs(X - x + 0.38 * r) < w) & (Y > 2) & (Y < low - 1.3 * r), 3.4 if r > 1.2 else 2.6, SLAG)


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
    tone, ident, lx, ly, joint = bricks(g)
    for d, gain in ((dl, 1.7), (dr, 1.3)):
        tone = tone + np.where((d < 2.2) & ~joint, gain, 0.0) - np.where((d >= 2.2) & (d < 4) & ~joint, 0.3, 0.0)
    tone = tone + np.where((db < 6) & (db >= 3) & ~joint, 0.8 * (6 - db) / 3, 0.0)
    drips = list(DRIPS)
    if dt is Y:
        if dl is X:
            drips = [(1.7, 1.5, 11.0)] + drips[1:]
        if dr is not far:
            drips = drips[:-1] + [(14.3, 1.4, 8.4)]
        # the drips of the cells next door, where the slag goes on: the same edge whatever the mask
        beside = [(x - 16, r, low) for x, r, low in DRIPS if dl is not X] + [(x + 16, r, low) for x, r, low in DRIPS if dr is far]
        s = slag_field(X, Y, sorted(drips + beside))
        tone = tone - np.where((s >= 0) & (s < 1.3), 1.1, 0.0)          # its shadow on the bricks
    g.paint(full, tone, BRICK)
    if detail:
        detail(g, ident, lx, ly, joint)
    # the light from below: a red line along the underside, then the bricks it warms
    g.paint((db < 2.1) & ~joint, 2.4, EMBER)
    g.paint((db < 2.1) & joint, 1.0, EMBER)
    g.paint((db >= 2.1) & (db < 3.1) & ~joint, 1.0, EMBER)
    line = np.minimum(np.minimum(dl, dr), db) < (1.0 if k == 1 else 0.75)
    for a, b in ((dt, dl), (dt, dr), (db, dl), (db, dr)):
        line |= (a < 2) & (b < 2) & (np.hypot(a - 2, b - 2) > 1.2)
    # the bare edge of a wall, joints included: as dark as the hall behind it, the brick needs a line to be seen
    side = np.minimum(dl, dr)
    lo, hi = (1.0, 2.0) if k == 1 else (0.75, 1.35)
    g.paint((side >= lo) & (side < hi) & (db > 2.1), np.where(joint, 5.0, 6.0), BRICK)
    if dt is Y:
        paint_slag(g, full, s, drips)
        line &= ~((s < 0) & (Y < 1.0))
    g.paint(line, 0, [OUT, OUT])
    g.a[~solid] = 0
    return g.image()


def corner(k, which):
    """The overlay of a full cell whose diagonal neighbour is empty: the slag comes in, or the red line turns."""
    g = Grid(16, 16, k)
    X = g.X if which in ("TL", "BL") else 16 - g.X
    if which in ("TL", "TR"):
        s = np.minimum(1.0, (X / 6.0) ** 2 + (g.Y / LIP) ** 2 - 1) * 3
        paint_slag(g, X < 7, s, [])
        g.paint((g.Y < 1) & (X >= 4.4) & (s < 0), 3, SLAG)
    else:
        d = np.hypot(X, 16 - g.Y)
        g.paint(d < 3.4, 1.0, EMBER)
        g.paint(d < 2.4, 2.4, EMBER)
        g.paint(d < (1.2 if k == 1 else 0.8), 0, [OUT, OUT])
    return g.image()


def variants(k):
    """The 16 full cells: soot first (0-3, most of a wall), then what the furnace left. Nothing on an edge,
    and never a crack: a cracked floor is a thing to break here, a wall must not look like one."""
    def paint(f):
        return lambda g, ident, lx, ly, joint: f(g, g.X, g.Y, ident, lx, ly, joint)

    thin = 0.5 if k == 1 else 0.28

    def hole(ident_, hot=False):                # a brick fallen out
        @paint
        def f(g, X, Y, ident, lx, ly, joint):
            m = (ident == ident_) & ~joint
            g.paint(m, 0.0, BRICK)
            g.paint(m & (ly >= (2 if ident_ < 4 else 6)), 1.0 if hot else 0.0, EMBER if hot else BRICK)
            g.paint(m & (ly < 1), 0.0, [OUT, OUT])
        return f

    @paint
    def run(g, X, Y, ident, lx, ly, joint):     # slag that seeped out of a joint
        s = smin(capsule(X, Y, (4.6, 4.2), (10.4, 4.2), 0.9), capsule(X, Y, (7.4, 4.0), (7.0, 10.6), 1.15), 1.8)
        s = np.minimum(s, capsule(X, Y, (9.8, 4.4), (9.9, 6.8), 0.7))
        g.paint(s < 0, np.where(s > -0.6, 1.2, 2.3), SLAG)
        g.paint((s < 0) & (capsule(X, Y, (6.6, 5.0), (6.5, 9.6), thin * 0.8) < 0), 3.4, SLAG)

    def brick(ident_, tone, ramp, clear):       # one brick that is not like the others: its face, its lit lower edge
        @paint
        def f(g, X, Y, ident, lx, ly, joint):
            m = (ident == ident_) & ~joint
            h = 3 if ident_ < 4 else 7
            t = tone if k == 1 else tone + 1.0 * (noise(X, Y, 2, 1, 16, 16, 23) - 0.5)
            g.paint(m, t, ramp)
            g.paint(m & (ly >= h - 1), clear, ramp)
            g.paint(m & (ly < (1 if k == 1 else 0.5)), tone - 1.0, ramp)
        return f

    @paint
    def mortar(g, X, Y, ident, lx, ly, joint):  # mortar that swelled out of a joint in the heat
        for x, y, rx, ry in ((5.6, 8.0, 1.6, 0.9), (8.4, 8.2, 1.9, 1.2), (11.0, 7.9, 1.1, 0.8)):
            d = np.hypot((X - x) / rx, (Y - y) / ry)
            g.paint(d < 1, np.where(Y > y + 0.3 * ry, 1.6, 3.0), SLAG)

    @paint
    def tie(g, X, Y, ident, lx, ly, joint):     # the end of a tie rod: a rusty washer and its nut
        d = np.hypot(X - 8, Y - 8)
        g.paint(np.hypot(X - 8, Y - 8.9) < 3.0, 0.0, BRICK)
        g.paint(d < 3.0, np.where(Y < 7 if k == 1 else d > 2.6, 2.4, 1.6), RUST)
        nut = np.maximum(np.abs(X - 8), np.abs(X - 8) * 0.5 + np.abs(Y - 8) * 0.87) < (1.1 if k == 1 else 1.35)
        g.paint(nut, np.where(Y < 8, 3.0, 0.6), RUST)

    @paint
    def soot(g, X, Y, ident, lx, ly, joint):
        d = np.hypot(X - 7.5, (Y - 8) * 0.8) + (noise(X, Y, 2, 2, 16, 16, 21) - 0.5) * 5
        d = d + 8 * np.clip(np.maximum(np.abs(X - 8), np.abs(Y - 8)) - 5.6, 0, 9)      # never as far as an edge
        g.paint((d < 5.6) & ~joint, 1.9, BRICK)
        g.paint((d < 3.6) & ~joint, 1.2, BRICK)

    @paint
    def pits(g, X, Y, ident, lx, ly, joint):
        for x, y, r in ((5.5, 5.5, 0.9), (9.5, 4.5, 0.6), (10.5, 9.5, 1.0), (4.5, 10.5, 0.6), (7.5, 12.5, 0.6)):
            g.paint(np.hypot(X - x, Y - y) < r, 0.0, BRICK)
            g.paint((np.hypot(X - x, Y - y - 0.7) < r) & (np.hypot(X - x, Y - y) >= r), 4.4, BRICK)

    @paint
    def taphole(g, X, Y, ident, lx, ly, joint):  # an old tap hole, its last drop still hanging
        d = np.hypot(X - 8, Y - 6.5)
        g.paint(d < 4.2, np.where(Y > 6.5, 3.2, 1.6), SLAG)
        g.paint(d < 2.6, 0.0, SLAG)
        g.paint((d < 2.6) & (Y > 7.6), 1.6, EMBER)
        t = capsule(X, Y, (8, 10), (8, 12.6), 1.0 if k > 1 else 0.8)
        g.paint(t < 0, 2.2, SLAG)
        g.paint((t < 0) & (np.abs(X - 7.6) < (0.5 if k == 1 else 0.2)) & (Y < 12), 3.8, SLAG)

    @paint
    def stamp(g, X, Y, ident, lx, ly, joint):   # the maker's mark: a ring and a bar, pressed in the clay
        d = np.abs(np.hypot(X - 8, Y - 8) - 2.6)
        w = 0.5 if k == 1 else 0.32
        for m in (d < w, (np.abs(X - 8) < w) & (np.abs(Y - 8) < 2.4)):
            g.paint(m, 0.6, BRICK)
        g.paint((np.abs(np.hypot(X - 8, Y - 8.9) - 2.6) < w * 0.8) & (d >= w) & (Y > 8), 4.6, BRICK)

    @paint
    def beads(g, X, Y, ident, lx, ly, joint):   # splashes of slag, set
        for x, y, r in ((4.5, 4.5, 1.2), (8.5, 6.5, 0.8), (11.0, 11.0, 1.4), (6.5, 11.5, 0.7)):
            d = np.hypot(X - x, Y - y)
            g.paint(d < r + 0.3, 2.4, SLAG)
            g.paint(np.hypot(X - x + 0.4 * r, Y - y + 0.4 * r) < 0.55 * r, 4.2, SLAG)

    def both(*fs):
        return lambda *a: [f(*a) for f in fs]

    cells = [
        None, chip(k, 6.5, 9.5), chip(k, 10.5, 5.5), chip(k, 5.5, 5.5), brick(2, 4.4, BRICK, 5.4), hole(1), run, soot,
        pits, stamp, beads, tie, taphole, hole(5, hot=True), both(soot, brick(1, 1.7, SLAG, 2.5)), mortar,
    ]
    return [tile(k, 15, d) for d in cells]


def chip(k, x, y):
    """A chipped brick: a clear scar with its shadow."""
    def f(g, ident, lx, ly, joint):
        d = np.abs(g.X - x) * 0.6 + np.abs(g.Y - y + 0.25 * (g.X - x))
        g.paint((d < 1.0) & ~joint, 1.4, BRICK)
        g.paint((d < 1.0) & (g.Y > y - 0.1) & ~joint, 3.8, BRICK)
    return f


# ------------------------------------------------------------------------------------------------ on top of the ground
def decor(k):
    """The 8 overlays of a floor (16 x 16, the ground at y = 12): what a foundry leaves behind. Dark, never a danger."""
    G = 12.0
    line = 1.0 if k == 1 else 0.7
    cells = []

    def cell(f):
        g = Grid(16, 16, k)
        f(g, g.X, g.Y)
        g.outline(line)
        g.a[g.Y > G + 1.0] = 0
        cells.append(g.image())

    def lump(g, m, tone, ramp, grain=0.8, seed=31):
        if k > 1:
            tone = tone + grain * (noise(g.X, g.Y, 1, 1, 16, 16, seed) - 0.5)
        g.paint(m, tone, ramp)

    def drop(g, x, y, rx, ry, base=2.0):        # a rounded mass of slag resting on the ground
        X, Y = g.X, g.Y
        d = np.hypot((X - x) / rx, (Y - y) / ry)
        m = (d < 1) & (Y < G + 1)
        back = y - ry * np.sqrt(np.clip(1 - ((X - x) / rx) ** 2, 0, 1))
        lump(g, m, np.where((Y - back < 1) & (np.abs(X - x) < 0.72 * rx), base + 2.0, np.where(X > x + 0.6 * rx, base - 0.9, base)), SLAG)
        if k > 1:
            g.paint(m & (np.hypot(X - x + 0.35 * rx, Y - y + 0.62 * ry) < 0.4), base + 3.2, SLAG)

    @cell
    def mound(g, X, Y):
        drop(g, 10.2, G + 1, 3.7, 5.0, 1.4)
        drop(g, 5.6, G + 1, 4.4, 3.7, 2.4)

    @cell
    def splinters(g, X, Y):                     # chips of brick, hardly over the ground
        for x, w, h, t in ((3.0, 1.6, 2.0, 3.4), (8.0, 2.1, 1.4, 2.8), (12.9, 1.6, 2.6, 3.8)):
            top = G - h + (X - x + 1.6) * 0.3
            m = (np.abs(X - x) < w) & (Y > top) & (Y < G + 1)
            lump(g, m, np.where(Y - top < 1, t + 1.6, t - 1.4), BRICK, 1.2)

    @cell
    def drops(g, X, Y):                         # two drops that built up from the ground, round heads, never a spike
        for x, r, top in ((10.0, 1.6, 8.4), (6.0, 2.1, 6.4)):
            foot = np.clip((Y - top - r) / (G - top - r + 1), 0, 1)
            m = (np.hypot(X - x, Y - top - r) < r) | ((np.abs(X - x) < r * (0.72 + 0.75 * foot ** 2)) & (Y > top + r))
            m &= Y < G + 1
            lump(g, m, np.where(Y < top + 1, 4.4, np.where(X < x - 0.35 * r, 3.4, np.where(X > x + 0.4 * r, 1.2, 2.2))), SLAG)

    @cell
    def shard(g, X, Y):                         # half a clay crucible, lying open
        out, inn = np.hypot(X - 8, (Y - 7.0) * 1.05), np.hypot(X - 8, (Y - 6.4) * 1.1)
        m = (out < 5.8) & (Y > 6.0 + np.abs((X * 0.9) % 3 - 1.5) * 0.9)
        lump(g, m, np.where(X < 5.4, 5.2, 4.0), BRICK, 1.2)
        g.paint(m & (inn < 4.1), 0.8, BRICK)
        g.paint(m & (inn < 4.1) & (Y > 9.2), 1.4, EMBER)

    @cell
    def clinker(g, X, Y):                       # three stones of the hearth, the middle one still warm inside
        for x, r in ((3.5, 2.2), (8.0, 2.8), (12.5, 2.0)):
            d = np.abs(X - x) * 0.85 + np.abs(Y - G + r * 0.55)
            crown = np.maximum(G - r * 1.05 + (X - x) * 0.12, G - r * 1.8 + np.abs(X - x) * 0.85)       # a blunt top
            m = (d < r * 1.25) & (Y > crown) & (Y < G + 1) & (np.abs(X - x) < (r - 0.4 if k == 1 else r))
            lump(g, m, np.where(Y - crown < 1, 4.2, np.where(X > x + 0.4 * r, 1.2, 2.4)), SLAG)
        g.paint(capsule(X, Y, (8.4, 10.4), (8.8, 11.6), 0.42 if k == 1 else 0.26) < 0, 2.2, EMBER)

    @cell
    def rake(g, X, Y):                          # a poker left in the slag, eaten by rust
        rust = ["#1c0f0d", "#32201b", "#4a2f27", "#6b483b"]
        drop(g, 5.0, G + 1, 3.8, 3.0)
        d = capsule(X, Y, (4.8, 11.0), (12.2, 1.8), 0.72 if k == 1 else 0.62)
        g.paint(d < 0, 2.0, rust)
        g.paint((d < 0) & (capsule(X, Y, (4.3, 10.6), (11.7, 1.4), 0.5) < 0), 3.0, rust)
        hook = np.minimum(capsule(X, Y, (12.2, 1.8), (13.8, 3.2), 0.6), capsule(X, Y, (13.8, 3.2), (13.2, 5.0), 0.55))
        g.paint(hook < 0, 2.4, rust)

    @cell
    def blister(g, X, Y):                       # a bubble that burst and set
        d = np.hypot(X - 8, (Y - 12.4) * 1.0)
        m = (d < 5.6) & (Y < G + 1)
        lump(g, m, np.where(d > 4.4, np.where(Y < 9.0, 4.8, 2.6), 2.0), SLAG)
        inn = np.hypot((X - 8.8) / 3.1, (Y - 10.0) / 2.5)
        g.paint(m & (inn < 1), 0.0, SLAG)
        g.paint(m & (inn < 1) & (Y > 11.0), 1.6, EMBER)

    @cell
    def puddle(g, X, Y):                        # the last tide, set where it lay: a flat pool, a ripple in it
        back = G - 1.5 - 0.6 * np.exp(-((X - 5.4) / 1.6) ** 2) + 1.6 * (np.abs(X - 8) / 6.6) ** 6
        m = (Y > back) & (np.abs(X - 8) < 6.6) & (Y < G + 1)
        lump(g, m, np.where(Y - back < 1, np.where(np.abs(X - 7) < 3.4, 4.4, 3.2), 1.6), SLAG)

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
RUST = ["#120b0b", "#211413", "#36211c", "#553529", "#8a6552", "#b99a82"]


def platform_rows(k=1):
    """The style « forge_grate »: its row of platforms.png, 48 x 16 (x k): left cap, middle (tiles with itself), right cap.
    The bars of a furnace grate, seen from the side: flat on top, deep in their middle, a slot in each, the fire's red
    still under them; slag ran down where two bars meet, and set."""
    g = Grid(80, 16, k)
    X, Y = g.X, g.Y
    m, e = X % 16, np.minimum(X, 80 - X)
    u = (m - 8) / 7.2
    under = 3.4 + 4.6 * np.sqrt(np.clip(1 - u * u, 0, 1))               # the belly of the bar
    body = (Y < under) & (e > 1)
    slot = np.hypot(np.maximum(np.abs(m - 8) - 2.4, 0), Y - 4.6) < 1.5
    tone = np.where(Y < 1, 4.6, np.where(Y < 2, 3.2, np.where(Y < 3, 1.4, 2.2)))
    if k > 1:
        tone = tone + 0.6 * (noise(m, Y, 1, 1, 16, 16, 41) - 0.5) + np.where(Y < 1.6, 0.5, 0.2) * (noise(m, Y, 4, 0.5, 16, 16, 42) - 0.5)
    g.paint(body, tone, RUST)
    g.paint(body & (Y > under - 1.2) & (Y > 3.2), 2.3, EMBER)
    g.paint(body & (np.hypot(np.maximum(np.abs(m - 8) - 2.4, 0), Y - 4.6) < 2.3) & (Y > 4.6), 3.1, RUST)      # the lip of the slot
    joint = (np.minimum(m, 16 - m) < (1.0 if k == 1 else 0.3)) & (Y >= 1) & (Y < 3.4) & (e > 2)
    g.paint(joint, 0.4, RUST)
    # the slag at the joints: a long drop, a short one
    dx = (X + 8) % 16 - 8
    s = np.minimum(capsule(dx, Y, (-1.0, 3.4), (-1.0, 8.6), 1.0), capsule(dx, Y, (1.1, 3.4), (1.1, 6.0), 0.8))
    run = (s < 0) & (Y >= 3) & (e > 3)
    g.paint(run, np.where(np.abs(dx + 1.4) < (0.5 if k == 1 else 0.24), 4.0, 2.4), SLAG)
    # the lugs that rest on the brick, at both ends
    lug = (e > 1) & (e < 4.6) & (Y >= 2) & (Y < 8.0 - 0.8 * np.abs(e - 2.6))
    g.paint(lug, np.where(X < 40, np.where(e < 2, 3.2, 2.0), np.where(e < 2, 1.0, 2.0)), RUST)
    g.paint(lug & (Y > 6.0), 1.6, EMBER)
    g.outline(1.0 if k == 1 else 0.7)
    g.a[slot] = 0                                                       # open: the room is seen through
    img = g.image()
    n = 16 * k
    return np.concatenate([img[:, 0:n], img[:, 2 * n:3 * n], img[:, 4 * n:5 * n]], 1)


# ------------------------------------------------------------------------------------------------- the background
W, H = 640, 360
SKY = ["#0f0909", "#170d0c", "#201110", "#2a1613", "#361a15", "#442016", "#542718", "#66301a"]
FAR = ["#100909", "#170c0c", "#1f1110", "#291512", "#371b14", "#482115", "#5c2916"]
MID = ["#0b0607", "#100909", "#170d0c", "#21120f", "#2f1811", "#431e13", "#5c2814"]
NEAR = ["#080505", "#0d0807", "#130b0a", "#1b0f0c", "#281410", "#3c1b12"]
LAVA = ["#1b0d0b", "#25100c", "#33140d", "#48190e", "#5f2110", "#7a2d12"]


def wrap(X, x):
    return (X - x + W / 2) % W - W / 2


def ogive(dx, Y, half, spring, off):
    """Inside a pointed arch: half its width, where it starts to close, how pointed."""
    return (np.abs(dx) < half) & ((Y >= spring) | (np.hypot(np.abs(dx) + off, Y - spring) < half + off))


def drips_down(X, Y, y0, seed, cell=11.0, longest=34.0, lowest=2.0):
    """Slag hanging from a line y0(X): pointed runs of every length, periodic every W."""
    n = int(round(W / cell))
    r = np.random.default_rng(seed)
    length = lowest + (longest - lowest) * r.random(n) ** 3
    centre = r.uniform(0.35, 0.65, n)
    width = r.uniform(0.18, 0.34, n)
    u = (X % W) / (W / n)
    i = np.floor(u).astype(int) % n
    d = np.abs(u - np.floor(u) - centre[i]) / width[i]
    t = (Y - y0) / length[i]
    return (t < 1) & (d < np.clip(1 - t, 0, 1) ** 0.5 * (0.55 + 0.45 * (1 - np.clip(t, 0, 1)) ** 2))


def rings(Y, levels, wobble, w=2.0):
    """The marks of the tides: rings of slag left at the levels where the lava stood."""
    m = np.zeros(Y.shape, bool)
    for y in levels:
        m |= np.abs(Y - y - wobble) < w
    return m


def sky(k):
    g = Grid(W, H, k, 1, 0.5)                                        # half tones, even at x1: a calm wall, no grain
    X, Y = g.X, g.Y
    D = np.tile(bayer(8, 8, 8), (H * k // 8, W * k // 8))
    smoke = 0.6 * noise(X, Y, 80, 30, W, H, 1) + 0.4 * noise(X, Y, 40, 15, W, H, 2)
    t = 0.9 + 2.9 * np.clip((Y - 30) / 240, 0, 1) ** 1.3 + 1.7 * (smoke - 0.5)
    for x, a in ((96, 1.0), (300, 0.7), (520, 1.2)):                # where the lava shows, far behind the arcades
        t = t + 1.7 * a * np.exp(-(wrap(X, x) / 110) ** 2 - ((Y - 285) / 80) ** 2)
    # the ribs of the great vault, barely there
    for x in (0, 320):
        for r in (0, 26):
            d = np.abs(np.hypot(wrap(X, x) * 0.92, Y - 300) - 268 + r)
            t = t + np.where(d < (5 if r == 0 else 2), 0.55 if r == 0 else 0.4, 0)
    g.paint(g.a == 0, t, SKY, D)
    return g.image()


def far(k):
    """The back wall: a tall pointed arcade, a row of blind arches over it, its feet in the lava."""
    g = Grid(W, H, k, 1, 0.5)                                        # half tones, even at x1: a calm wall, no grain
    X, Y = g.X, g.Y
    D = np.tile(bayer(4, 4, 4), (H * k // 4, W * k // 4))
    dx = (X % 128) - 64
    big = lambda grow: ogive(dx, Y, 43 + grow, 176, 30)  # noqa: E731
    small = lambda grow: ogive((X % 32) - 16, Y, 7 + grow, 66, 6) & (Y < 84 + grow)  # noqa: E731
    wall = ~big(0)
    t = 1.3 + 1.7 * np.clip((Y - 120) / 170, 0, 1)
    g.paint(wall, t, FAR, D)
    fine = 1.0 if k == 1 else 0.5
    # the courses of the wall, one line out of three seen
    course = (Y % 9 < fine) & wall & (noise(X, Y, 20, 9, W, H, 8) > 0.55)
    g.paint(course, 0.6 + t * 0.55, FAR, D)
    # the band of voussoirs round each arch, its edge lit from below
    ring = big(9) & wall
    g.paint(ring, t + 0.7, FAR, D)
    a = np.arctan2(Y - 176, np.abs(dx) + 30)
    g.paint(ring & (Y < 176) & (np.abs((a * 14) % 1 - 0.5) < 0.09 * (1 if k == 1 else 0.6)), t - 0.6, FAR, D)
    g.paint(big(1.6 if k == 1 else 1.1) & wall, t + 1.6 + np.clip((Y - 150) / 90, 0, 1), FAR, D)
    # the blind arches and the string course under them
    g.paint(small(0), 0.4, FAR)
    g.paint(small(1.2) & ~small(0) & (Y > 82), t + 1.4, FAR, D)
    for y in (94, 48):
        g.paint((np.abs(Y - y) < 2) & wall, t + 0.2, FAR, D)
        g.paint((Y >= y + 2) & (Y < y + 2 + fine) & wall, t + 1.5, FAR, D)
    # the tides on the piers
    wob = 2.2 * (noise(X, Y, 8, H, W, H, 9) - 0.5)
    g.paint(rings(Y, (206, 231, 250), wob, 1.2) & wall, t + 1.2, FAR, D)
    return g.image()


def kiln_half(Y, top, base, belly, neck):
    """Half the width of a bottle kiln at the height Y: a lip, a neck, a shoulder, a belly."""
    u = np.clip((Y - top) / (base - top), 0, 1)
    s = np.clip((u - 0.22) / 0.42, 0, 1)
    return neck + (belly - neck) * s * s * (3 - 2 * s) + np.where(u < 0.035, 3.0, 0.0) + 3 * np.clip(u - 0.6, 0, 1)


def mid(k):
    """Bottle kilns standing in the lava to their shoulders, the tides written on them, and the runner between them."""
    g = Grid(W, H, k, 1, 0.5)                                        # half tones, even at x1: a calm wall, no grain
    X, Y = g.X, g.Y
    D = np.tile(bayer(4, 4, 4), (H * k // 4, W * k // 4))
    fine = 1.0 if k == 1 else 0.5
    t0 = 0.9 + 1.7 * np.clip((Y - 170) / 130, 0, 1)
    wob = 3.0 * (noise(X, Y, 8, H, W, H, 13) - 0.5)
    # the runner: a gutter on tall narrow arches, frozen slag still pouring over its edge
    run = (Y > 216) & (Y < 224)
    legs = (Y >= 224) & ~ogive((X % 40) - 20, Y, 14, 246, 8)
    gutter = (run | legs) & (np.abs(wrap(X, 232)) < 118)
    g.paint(gutter, t0 - 0.2, MID, D)
    g.paint(gutter & run & (Y > 224 - 1.4 * fine), t0 + 1.4, MID, D)
    curtain = drips_down(X, Y, 223, 5, cell=8.0, longest=58, lowest=4) & (np.abs(wrap(X, 262)) < 52) & (Y > 216)
    g.paint(curtain, t0 + 0.7, MID, D)
    for x, top, base, belly, neck, lean in ((96, 92, 330, 58, 17, 0.0), (372, 150, 372, 50, 15, 0.07), (540, 58, 330, 66, 20, 0.0)):
        cx = wrap(X, x) - (Y - 300) * lean
        half = kiln_half(Y, top, base, belly, neck)
        m = (np.abs(cx) < half) & (Y > top)
        u = cx / half
        t = t0 + 0.25 * (np.abs(u) < 0.5)
        g.paint(m, t, MID, D)
        arc = Y - 0.16 * half * (1 - u * u) * 1.0                    # the courses turn round the belly
        g.paint(m & (arc % 8 < fine) & (noise(X, Y, 16, 8, W, H, 14) > 0.45), t - 0.9, MID, D)
        for y in (top + 0.2 * (base - top), top + 0.36 * (base - top)):       # two hoops
            g.paint(m & (np.abs(arc - y) < 1.6), t + 0.5, MID, D)
            g.paint(m & (arc - y >= 1.6) & (arc - y < 1.6 + fine), t + 1.5, MID, D)
        tide = rings(arc, (222, 243, 262), wob * 0.7, 1.7)
        g.paint(m & tide, t + 1.2, MID, D)
        g.paint(m & drips_down(X, arc, 224, 6 + x, cell=10, longest=20, lowest=1) & (arc > 222), t + 0.9, MID, D)
        edge = m & (np.abs(cx) > half - (1.3 if k == 1 else 0.8))    # the glow slides along both flanks
        g.paint(edge & (Y > top + 30), t + 1.1 + np.clip((Y - 190) / 80, 0, 1), MID, D)
        g.paint(m & (Y > top) & (Y < top + 2 * fine), t + 0.8, MID, D)
        # the fire door, still dull red
        door = lambda grow: ogive(cx, Y, 7 + grow, 252, 5) & (Y < 270 + grow)  # noqa: E731
        g.paint(m & door(2.4), t + 1.0, MID, D)
        g.paint(m & door(0), 0.4 + 2.6 * np.clip((Y - 250) / 20, 0, 1), LAVA, D)
    return g.image()


def abyss(k):
    """The swell: a crust that rides the waves, open in thin lines. Meant to drift: the layer's « scroll »."""
    g = Grid(W, H, k, 1, 0.5)                                        # half tones, even at x1: a calm wall, no grain
    X, Y = g.X, g.Y
    D = np.tile(bayer(8, 8, 8), (H * k // 8, W * k // 8))
    w = 2 * np.pi / W
    top = 300 + 4.5 * np.sin(3 * w * X) + 2.6 * np.sin(7 * w * X + 1.1) + 1.2 * np.sin(17 * w * X + 0.4)
    m = Y >= top
    depth = Y - top
    t = 1.6 - 0.8 * np.clip(depth / 40, 0, 1)
    cells = np.full(X.shape, 9.0, np.float32)                        # the open lines between the plates of the crust
    second = cells.copy()
    r = np.random.default_rng(77)
    for i in range(56):
        px, py = i * W / 56 + r.uniform(-4, 4), r.uniform(0, 70)
        d = np.hypot(wrap(X, px) / 17, (depth - py) / 7.5)
        second = np.minimum(second, np.maximum(cells, d))
        cells = np.minimum(cells, d)
    gap = second - cells
    t = t + np.where(gap < 0.16, 1.7, np.where(gap < 0.3, 0.7, 0))
    t = np.where(depth < (1.4 if k == 1 else 1.0), 4.4, np.where(depth < 3, 3.2, t))      # its crest
    g.paint(m, t, LAVA, D)
    return g.image()


def near(k):
    """Close to us, almost black: two pillars gone up in the dark, the vault that starts from them, a stair that drowns."""
    g = Grid(W, H, k, 1, 0.5)                                        # half tones, even at x1: a calm wall, no grain
    X, Y = g.X, g.Y
    fine = 1.0 if k == 1 else 0.5
    D = np.tile(bayer(4, 4, 4), (H * k // 4, W * k // 4))
    t = 0.8 + 1.5 * np.clip((Y - 200) / 120, 0, 1)
    wob = 3.0 * (noise(X, Y, 10, H, W, H, 17) - 0.5)
    # the vault between the two pillars, far wider on one side
    left, right = wrap(X, 40), wrap(X, 420)
    arch = ~(ogive(wrap(X, 230), Y, 173, 96, 24) | ogive(wrap(X, 550), Y, 113, 84, 10)) & (Y < 120)
    pillar = (np.abs(left) < 17 + 6 * np.clip((Y - 268) / 20, 0, 1)) | \
             (np.abs(right) < 17 + 6 * np.clip((Y - 268) / 20, 0, 1))
    top = Y < 24 + 4 * noise(X, Y, 16, H, W, H, 18)
    hang = drips_down(X, Y, 22, 19, cell=13, longest=46, lowest=3) & (Y > 18)
    # the stair, step by step into the lava, and the rubble
    sx = wrap(X, 150)
    stair = (np.abs(sx) < 70) & (Y > 268 + 6 * np.floor((sx + 70) / 14))
    heap = Y > 334 - 26 * noise(X, Y, 32, H, W, H, 20) - 8 * noise(X, Y, 10, H, W, H, 21)
    m = arch | pillar | top | hang | stair | heap
    g.paint(m, t, NEAR, D)
    g.paint((pillar & (Y % 11 < fine) & (Y < 292)), t - 0.6, NEAR, D)
    for d in (left, right):
        p = np.abs(d) < 25
        flank = p & pillar & ~heap & (np.abs(d) > (15.6 if k == 1 else 16.1) + 6 * np.clip((Y - 268) / 20, 0, 1)) & (Y > 60)
        g.paint(flank, t + 0.6 + 1.2 * np.clip((Y - 120) / 140, 0, 1), NEAR, D)
        g.paint(p & pillar & rings(Y, (214, 236, 256), wob, 1.8), t + 1.0, NEAR, D)
        g.paint(p & (np.abs(d) < 19) & drips_down(X, Y, 215 + wob, 23, cell=7, longest=18, lowest=2) & (Y > 214), t + 0.8, NEAR, D)
        g.paint(p & pillar & (np.abs(Y - 176) < 4), t + 0.6, NEAR, D)
        g.paint(p & pillar & (Y >= 180) & (Y < 180 + 1.5 * fine), t + 2.0, NEAR, D)
    step = stair & (Y < 268 + 6 * np.floor((sx + 70) / 14) + 1.4 * fine)
    g.paint(step, t + 0.8, NEAR, D)
    return g.image()


PLANES = [("sky", sky), ("far", far), ("mid", mid), ("abyss", abyss), ("near", near)]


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
    """The row « forge_grate » of the shared sheet (platforms.py puts it there) is the one drawn here."""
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
    elif a.scale == 1:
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
