#!/usr/bin/env python3
"""L'Outremonde, « Les Conduits »: the scenery of the region (its creatures: ../characters/outremonde_*.py).

* textures/tiles/conduit_iron.png/.json: the walls, big dead pipes laid on night-blue riveted sheet; every wall is
  framed by a pipe of its own that turns its corners, a hair of copper under the walkable one;
* platform_rows(): the one-way style « conduit_pipe », in the layout of textures/tiles/platforms.png (three cells: left
  cap, middle, right cap), added there by platforms.py;
* backgrounds/outremonde_conduits/{sky,far,mid,abyss,near,fg_vapeur}.png, 640 x 360: a huge underground gallery. The two
  planes of steam (abyss, fg_vapeur) are made to drift: « scroll » of the level's background, which moves once
  GameRenderer gives the backdrop the time shown (docs/OUTREMONDE.md; before, its clock stays at 0 and they are still).

    python3 tools/assetgen/environment/outremonde_conduits.py            the x1 files, into assets/
        --scale 4 --out DIR   the same drawing 4 (or 2) times finer, under DIR (same tree as assets/)
        --check               the files of the repository are those drawn here, and hold the format's rules

One drawing, in x1 pixels (floats): at x1 a pixel takes the colour of its centre (hard pixel art); finer, the shapes are
drawn again on 2 samples a pixel each way then averaged, with half tones between the tones and thinner lines.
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

ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets")
TS = 16
W, H = 640, 360
LIGHT = np.array([-0.45, -0.62, 0.80]) / np.linalg.norm([-0.45, -0.62, 0.80])  # high and left, cold

# The iron of the walls, from the line to the edge of the light: all of it darker than the creatures' copper.
IRON = ["#0d0f22", "#151a34", "#1e2543", "#283156", "#344069", "#465282", "#5f6da3", "#8490c8"]
COPPER = ["#4a271f", "#7d4029", "#a9603a"]
LICHEN = ["#1d4240", "#33695a", "#569173"]
GLASS = ["#101a30", "#1d2f52", "#3d5c8c"]
MAP_COLOR = "#5b74d8"


def rgb(c):
    return np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)], np.float32) if isinstance(c, str) else np.asarray(c, np.float32)


def trame(X, Y):
    """The 2 x 2 dither of the pixel (X, Y), 0 to 1 around 1/2: x1 only, finer images have true half tones."""
    x, y = np.floor(X).astype(int) & 1, np.floor(Y).astype(int) & 1
    return (np.array([[0, 2], [3, 1]])[y, x] + 0.5) / 4


def mix(a, b, t):
    return rgb(a) + (rgb(b) - rgb(a)) * t


class Toile:
    """A canvas of w x h pixels, k times finer. `wrap`: what leaves on one side comes back on the other.
    `grain`: how wide the tones of a round are dithered into one another at x1."""

    def __init__(self, w, h, k, wrap=False, grain=0.0):
        self.w, self.h, self.k, self.wrap, self.grain = w, h, k, wrap, grain if k == 1 else 0.0
        self.n = 1 if k == 1 else 2 * k       # samples a pixel
        self.step = 1.0 if k == 1 else 0.5    # the tones' step
        self.line = 1.0 if k == 1 else 0.6    # the width of a line
        self.a = np.zeros((h * self.n, w * self.n, 4), np.float32)  # colour x alpha, alpha

    # -- painting: every shape is a function of (X, Y) giving a mask, and maybe the tones, on the samples of a box
    def paint(self, box, shape, ramp, tone=None, alpha=1.0):
        """`shape(X, Y)` -> mask, or (mask, tones). `ramp`: a colour, or the colours the tones index."""
        x0, y0, x1, y1 = box
        for dx in ((-self.w, 0, self.w) if self.wrap else (0,)):
            i0, i1 = max(0, math.floor((x0 + dx) * self.n)), min(self.w * self.n, math.ceil((x1 + dx) * self.n))
            j0, j1 = max(0, math.floor(y0 * self.n)), min(self.h * self.n, math.ceil(y1 * self.n))
            if i1 <= i0 or j1 <= j0:
                continue
            X, Y = np.meshgrid((np.arange(i0, i1) + 0.5) / self.n - dx, (np.arange(j0, j1) + 0.5) / self.n)
            r = shape(X, Y)
            m, t = r if isinstance(r, tuple) else (r, tone)
            if isinstance(ramp, list):
                if self.grain and np.ndim(t):
                    t = t + (trame(X, Y) - 0.5) * self.grain
                c = self.colours(ramp, np.broadcast_to(np.asarray(t, np.float32), X.shape))
            else:
                c = rgb(ramp)
            al = (np.broadcast_to(np.asarray(m, np.float32), X.shape) * alpha)[..., None]
            part = self.a[j0:j1, i0:i1]
            part[..., :3] = part[..., :3] * (1 - al) + c * al
            part[..., 3:] = part[..., 3:] * (1 - al) + al

    def colours(self, ramp, t):
        """The colours of the tones `t`, rounded to a whole tone (x1) or a half (finer)."""
        t = np.clip(np.floor(t / self.step + 0.5) * self.step, 0, len(ramp) - 1)
        pal = np.stack([rgb(c) for c in ramp])
        i = np.minimum(t.astype(int), len(ramp) - 2)
        return pal[i] + (pal[i + 1] - pal[i]) * (t - i)[..., None]

    def rect(self, x0, y0, x1, y1, ramp, tone=None, alpha=1.0):
        self.paint((x0, y0, x1, y1), lambda X, Y: (X >= x0) & (X < x1) & (Y >= y0) & (Y < y1), ramp, tone, alpha)

    def disc(self, x, y, r, ramp, tone=None, alpha=1.0, inner=0.0):
        self.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1),
                   lambda X, Y: ((X - x) ** 2 + (Y - y) ** 2 <= r * r) & ((X - x) ** 2 + (Y - y) ** 2 >= inner * inner), ramp, tone, alpha)

    def trait(self, x0, y0, x1, y1, w, ramp, tone=None, alpha=1.0):
        """A segment with round ends."""
        L2 = max(1e-6, (x1 - x0) ** 2 + (y1 - y0) ** 2)

        def f(X, Y):
            t = np.clip(((X - x0) * (x1 - x0) + (Y - y0) * (y1 - y0)) / L2, 0, 1)
            return (X - x0 - t * (x1 - x0)) ** 2 + (Y - y0 - t * (y1 - y0)) ** 2 <= (w / 2) ** 2
        p = w / 2 + 1
        self.paint((min(x0, x1) - p, min(y0, y1) - p, max(x0, x1) + p, max(y0, y1) + p), f, ramp, tone, alpha)

    def fondu(self, X, Y, d, w):
        """The mask of what is `d` pixels inside an edge that melts over `w`: dithered at x1, smooth when finer."""
        return d / w > trame(X, Y) if self.k == 1 else np.clip(d / w, 0, 1)

    def dome(self, x, y, r, ramp, lo, hi):
        """A rivet's head, a ball: lit from the high left."""
        def f(X, Y):
            nx, ny = (X - x) / r, (Y - y) / r
            return nx * nx + ny * ny <= 1, tones(nx, ny, lo, hi)
        self.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), f, ramp)

    def tube(self, pts, r, ramp, lo, hi, bend=None, edge=0.0, flat=None):
        """A pipe along right-angled `pts`, its corners bent on a radius `bend`; tones lo..hi around its round;
        `edge`: a line of the first tone around it."""
        for kind, a in troncons(pts, bend or r * 1.6):
            for grow in ((edge, 0.0) if edge else (0.0,)):
                R = r + grow

                def f(X, Y):
                    if kind == "h":
                        ox, oy, m = 0.0, Y - a[2], (X >= a[0]) & (X < a[1])
                    elif kind == "v":
                        ox, oy, m = X - a[2], 0.0, (Y >= a[0]) & (Y < a[1])
                    else:
                        cx, cy, b, sx, sy = a
                        dx, dy = X - cx, Y - cy
                        rho = np.maximum(np.hypot(dx, dy), 1e-6)
                        ox, oy = dx / rho * (rho - b), dy / rho * (rho - b)
                        m = (dx * sx >= 0) & (dy * sy >= 0)
                    m = m & (ox * ox + oy * oy <= R * R)
                    if grow or flat is not None:
                        return m, np.full(X.shape, 0.0 if grow else flat)
                    return m, tones(ox / r, oy / r, lo, hi)
                if kind == "h":
                    box = (a[0], a[2] - R, a[1], a[2] + R)
                elif kind == "v":
                    box = (a[2] - R, a[0], a[2] + R, a[1])
                else:
                    e = a[2] + R + 1
                    box = (a[0] - e, a[1] - e, a[0] + e, a[1] + e)
                self.paint(box, f, ramp)

    def collar(self, x, y, r, t, ramp, lo, hi, vertical=False, bolts=0, edge=0):
        """A flange across a pipe of radius `r` going through (x, y), `t` thick: its edges (tone `edge`), its bolts."""
        l = self.line
        seg = (lambda u0, u1: [(x, y + u0), (x, y + u1)]) if vertical else (lambda u0, u1: [(x + u0, y), (x + u1, y)])
        self.tube(seg(-t / 2 - l, t / 2 + l), r + l, ramp, 0, 0, flat=edge)
        self.tube(seg(-t / 2, t / 2), r, ramp, lo, hi)
        for i in range(bolts):
            u = (i + 0.5) / bolts * 2 * r - r
            bx, by = (x + u, y) if vertical else (x, y + u)
            self.disc(bx, by, min(1.2, t * 0.3), ramp, lo)

    def steam(self, puffs, colour, alpha, floor=None, melt=6.0):
        """A bank of steam: discs melted together in one flat veil that hides the bank behind it (no circle shows through
        another), its edge melting over `melt` pixels; `floor`: solid below that line."""
        n = self.n
        X, Y = np.meshgrid((np.arange(self.w * n) + 0.5) / n, (np.arange(self.h * n) + 0.5) / n)
        d = np.full(X.shape, -1.0, np.float32)
        for x, y, r in puffs:
            for dx in (-self.w, 0, self.w):
                i0, i1 = max(0, int((x + dx - r) * n)), min(self.w * n, int((x + dx + r) * n) + 1)
                j0, j1 = max(0, int((y - r) * n)), min(self.h * n, int((y + r) * n) + 1)
                if i1 > i0 and j1 > j0:
                    b = np.s_[j0:j1, i0:i1]
                    d[b] = np.maximum(d[b], r - np.hypot(X[b] - dx - x, Y[b] - y))
        if floor is not None:
            d = np.maximum(d, Y - floor)
        m = np.asarray(self.fondu(X, Y, d, melt), np.float32)[..., None]
        self.a = self.a * (1 - m) + np.append(rgb(colour), 1.0).astype(np.float32) * alpha * m

    def image(self):
        n = self.n // self.k
        a = self.a
        if n > 1:
            a = a.reshape(self.h * self.k, n, self.w * self.k, n, 4).mean((1, 3))
        al = a[..., 3:]
        out = np.concatenate([a[..., :3] / np.maximum(al, 1e-6), al * 255], -1)
        out[al[..., 0] < 1 / 512] = 0
        return np.clip(out + 0.5, 0, 255).astype(np.uint8)


def tones(nx, ny, lo, hi):
    """The tone of a round of iron facing (nx, ny): a short bright band, a long shade, a little light back at the rim."""
    nx, ny = np.asarray(nx, np.float32), np.asarray(ny, np.float32)
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
    lum = nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2]
    back = np.clip(-lum - 0.45, 0, 1) * 0.8
    return lo + (hi - lo) * np.clip(np.clip(lum, 0, 1) ** 1.5 + back, 0, 1)


def troncons(pts, bend):
    """The straight pieces and the elbows of a right-angled path."""
    out, cur = [], pts[0]
    for i in range(1, len(pts)):
        end = pts[i]
        if i + 1 < len(pts):
            q = pts[i + 1]
            d0 = (np.sign(end[0] - cur[0]), np.sign(end[1] - cur[1]))
            d1 = (np.sign(q[0] - end[0]), np.sign(q[1] - end[1]))
            a = (end[0] - d0[0] * bend, end[1] - d0[1] * bend)
            b = (end[0] + d1[0] * bend, end[1] + d1[1] * bend)
            c = (a[0] + d1[0] * bend, a[1] + d1[1] * bend)
            out.append(("c", (c[0], c[1], bend, d0[0] - d1[0], d0[1] - d1[1])))
        else:
            a = b = end
        if cur[1] == a[1]:
            out.append(("h", (min(cur[0], a[0]), max(cur[0], a[0]), a[1])))
        else:
            out.append(("v", (min(cur[1], a[1]), max(cur[1], a[1]), a[0])))
        cur = b
    return out


# ------------------------------------------------------------------------------------------------------ the walls
AXE, RAYON = 9.0, 5.0      # the big pipe of a tile: rows 4 to 13 and a line on each side; the riveted sheet: rows 15 to 2
CADRE = 5.0                # the pipe that frames a wall
# The tones across the frame, every pixel from the air: the walkable top has no dark line before its light.
DESSUS = [7, 6, 5, 4, 2, 0]
COTE_G = [0, 6, 5, 3, 2, 1]
COTE_D = [0, 4, 5, 3, 2, 1]
DESSOUS = [0, 4, 5, 3, 1, 1]


def mur(c, pipe=True, rivets=(4, 12)):
    """The inside of a wall, periodic both ways."""
    l = c.line
    c.rect(0, 0, TS, TS, IRON, 2)
    c.rect(0, TS - 1, TS, TS, IRON, 1)         # the pipe's shadow on the sheet
    for x in rivets:
        c.disc(x + 0.5 * l, 2 + 0.5 * l, 1.0, IRON, 1)
        c.dome(x, 2, 1.0, IRON, 2.6, 4)
    if pipe:
        c.rect(0, AXE - RAYON - l, TS, AXE + RAYON + l, IRON, 0.6)
        c.tube([(0, AXE), (TS, AXE)], RAYON, IRON, 1.4, 4)


def cadre(c, haut, droite, bas, gauche):
    """The pipe around a wall, on its sides facing the air (True)."""
    x0, x1 = (0 if gauche else -99), (TS if droite else TS + 99)
    y0, y1 = (0 if haut else -99), (TS if bas else TS + 99)
    R = 4.0

    def bord(X, Y):
        cx, cy, hx, hy = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2
        qx, qy = np.abs(X - cx) - hx + R, np.abs(Y - cy) - hy + R
        d = R - np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) - np.minimum(np.maximum(qx, qy), 0)
        side = qx > qy
        return d, side, X < cx, Y < cy

    def f(X, Y):
        d, side, left, top = bord(X, Y)
        at = np.arange(len(DESSUS)) + 0.5
        t = np.where(side, np.where(left, np.interp(d, at, COTE_G), np.interp(d, at, COTE_D)),
                     np.where(top, np.interp(d, at, DESSUS), np.interp(d, at, DESSOUS)))
        if c.k > 1:  # the dark line, thin and clean
            t = np.where((d < 0.6) & (side | ~top), 0.0, t)
        return (d >= 0) & (d < CADRE + 1), t

    def cuivre(X, Y):
        d, side, left, top = bord(X, Y)
        return (d >= CADRE) & (d < CADRE + c.line) & ~side & top, np.where((X % TS >= 5) & (X % TS < 8), 2.0, 1.0)

    c.paint((0, 0, TS, TS), f, IRON)
    if haut:
        c.rect(1 + CADRE if gauche else 0, CADRE + 1, TS - 1 - CADRE if droite else TS, CADRE + 2, IRON, 1)
        c.paint((0, 0, TS, TS), cuivre, COPPER)
    d = bord(*np.meshgrid((np.arange(TS * c.n) + 0.5) / c.n, (np.arange(TS * c.n) + 0.5) / c.n))[0]
    c.a[d < 0] = 0


def coin(c, which):
    """An inner corner: the walkable pipe of one wall meets the upright of the other in a small elbow."""
    x, y = (0 if "L" in which else TS), (0 if "T" in which else TS)
    top, left = y == 0, x == 0
    a = DESSUS if top else DESSOUS
    b = COTE_D if left else COTE_G    # the upright beside this corner shows its other side

    def f(X, Y):
        dx, dy = np.abs(X - x), np.abs(Y - y)
        d = np.hypot(dx, dy)
        at = np.arange(len(a)) + 0.5
        w = np.clip((np.arctan2(dy, dx) / (math.pi / 2) - 0.2) / 0.6, 0, 1)
        t = np.interp(d, at, a) * w + np.interp(d, at, b) * (1 - w)
        return d < CADRE + (1 if c.k == 1 else 0.7), t
    c.paint((0, 0, TS, TS), f, IRON)


# -- the sixteen insides: the first four are most of a wall (TerrainRenderer: 70 %), the others its accidents
def v_nu(c):
    mur(c, rivets=())


def v_collier(c):
    """A thin quiet collar: one wall tile in six has it (the marked one is v_patine's)."""
    mur(c)
    c.collar(8, AXE, RAYON, 2, IRON, 1.6, 4.4, edge=1)


def v_tole(c):
    """A sheet laid over the pipe, its four rivets: the pipe goes on at both ends."""
    mur(c, rivets=())
    c.rect(1, 1, 15, 15, IRON, 1)
    c.rect(1 + c.line, 2, 15 - c.line, 14, IRON, 2)
    c.rect(1 + c.line, 2, 15 - c.line, 2 + c.line, IRON, 3)
    for x, y in ((4, 5), (12, 5), (4, 11.5), (12, 11.5)):
        c.disc(x + 0.5 * c.line, y + 0.5 * c.line, 1.0, IRON, 1)
        c.dome(x, y, 1.0, IRON, 2.6, 4)


def v_cerclage(c):
    mur(c)
    for x in (4, 12):
        c.rect(x, AXE - RAYON - c.line, x + 1, AXE + RAYON + c.line, IRON, 1)
        c.tube([(x + 1, AXE), (x + 2, AXE)], RAYON, IRON, 1.6, 4.4)


def v_rustine(c):
    """A patch riveted on the pipe."""
    mur(c)
    c.rect(3, 5, 13, 13, IRON, 1)
    c.tube([(4, AXE), (12, AXE)], RAYON - 1, IRON, 2, 4.4)
    for x, y in ((5, 6.5), (11, 6.5), (5, 11.5), (11, 11.5), (8, 6.5)):
        c.disc(x, y, 0.75, IRON, 5 if y < AXE else 3.5)


def v_manometre(c):
    """A dead gauge."""
    mur(c, rivets=())
    c.disc(8, 8, 5, IRON, 0.6)
    c.dome(8, 8, 4.3, IRON, 1.8, 5)
    c.disc(8, 8, 3.0, GLASS, 0)
    c.disc(7.4, 7.3, 1.5, GLASS, 1)
    c.trait(8, 8.3, 9.6, 9.8, c.line, COPPER, 1)


def v_volant(c):
    """A valve's wheel on the pipe."""
    mur(c, rivets=())
    c.rect(7, 2, 9, 8, IRON, 1)
    c.disc(8.5, 8, 5.4, IRON, 0.6, inner=3.4 - c.line)
    c.disc(8, 7.5, 5, IRON, 4, inner=3.6)
    for k in range(3):
        a = math.pi * (k / 3 + 0.1)
        c.trait(8 - 4 * math.cos(a), 7.5 - 4 * math.sin(a), 8 + 4 * math.cos(a), 7.5 + 4 * math.sin(a), 1.0, IRON, 3)
    c.dome(8, 7.5, 1.6, IRON, 2, 5)


def v_grille(c):
    """The slots of an air duct."""
    mur(c, pipe=False, rivets=())
    c.rect(2, 1, 14, 15, IRON, 1)
    c.rect(3, 2, 13, 14, IRON, 3)
    for y in (4, 7, 10):
        c.rect(4, y, 12, y + 2, IRON, 0)
        c.rect(4, y + 2 - c.line, 12, y + 2, IRON, 4)
    # its frame is laid over the pipe, which goes on at both ends
    for x0, x1 in ((0, 2), (14, 16)):
        c.rect(x0, AXE - RAYON - c.line, x1, AXE + RAYON + c.line, IRON, 0.6)
        c.tube([(x0, AXE), (x1, AXE)], RAYON, IRON, 1.4, 4)


def v_perce(c):
    """Eaten through: a black hole, its lip turned out."""
    mur(c)
    for x, y, r in ((7.4, 8.6, 2.6), (9.4, 9.6, 2.2)):
        c.disc(x + 0.4, y + 0.6, r + 0.7, IRON, 4)
    for x, y, r in ((7.4, 8.6, 2.6), (9.4, 9.6, 2.2)):
        c.disc(x, y, r, IRON, 0)


def v_lichen(c):
    mur(c)
    for x, y, r, t in ((5, 4, 2.0, 0), (8, 4.4, 1.6, 0), (4.4, 3.6, 1.1, 1), (7.8, 4, 0.8, 1), (11, 5, 1.0, 0)):
        c.disc(x, y, r, LICHEN, t)


def v_hublot(c):
    """A bolted hatch, five bolts."""
    mur(c, rivets=())
    c.disc(8, 8.5, 6.6, IRON, 0.6)
    c.dome(8, 8.5, 6, IRON, 1.4, 4.4)
    c.disc(8, 8.5, 3.9, IRON, 0.4)
    c.dome(8, 8.5, 3.4, IRON, 2, 4)
    for k in range(5):
        a = 2 * math.pi * k / 5 - math.pi / 2
        c.disc(8 + 4.9 * math.cos(a), 8.5 + 4.9 * math.sin(a), 0.75, IRON, 4.8)


def v_patine(c):
    """A flange that has wept green."""
    mur(c)
    c.collar(7, AXE, RAYON, 3, IRON, 1.6, 4.6)
    for x, y in ((6.5, 14), (8.5, 12)):
        c.trait(x, 8, x, y - 1, 1, LICHEN, 0)
    c.disc(6.5, 7.5, 0.8, LICHEN, 1)


def v_filet(c):
    """A hair of dull copper: out of the sheet, one elbow, into the big pipe."""
    mur(c, rivets=())
    p = [(3, 2.5), (11.5, 2.5), (11.5, 9)]
    c.tube(p, 0.6 + c.line, IRON, 0, 0, bend=2.5, flat=0.6)
    c.tube(p, 0.6, COPPER, 0.8, 0.8, bend=2.5)
    c.rect(2, 1, 4, 4, IRON, 4)
    c.rect(2, 4 - c.line, 4, 4, IRON, 1)
    c.rect(10, 8, 13, 9, IRON, 4)
    c.rect(10, 9, 13, 10, IRON, 1)


def v_bouchon(c):
    """A stub going up, closed by a cap."""
    mur(c, rivets=(3, 13))
    c.tube([(8, 3), (8, 9)], 2, IRON, 1.6, 4.4, edge=c.line)
    c.collar(8, 3, 3, 2, IRON, 2, 5.4, vertical=True)


def v_soudure(c):
    """An old weld across the pipe."""
    mur(c)
    for i in range(5):
        c.disc(8 + (0.8 if i % 2 else -0.4), 5.2 + 1.8 * i, 0.9, IRON, 4.6 - 0.55 * i)
        c.disc(9.2 + (0.8 if i % 2 else -0.4), 5.6 + 1.8 * i, 0.6, IRON, 1.4)


VARIANTES = [mur, v_nu, v_tole, v_collier, v_cerclage, v_rustine, v_manometre, v_volant, v_grille, v_perce, v_lichen,
             v_hublot, v_patine, v_filet, v_bouchon, v_soudure]


# -- what stands on the walls: row 12 is the top of the ground, rows 12 to 15 lie over the walkable pipe
def bride(c, x):
    """A flange of the walkable pipe itself."""
    c.rect(x - 2 - c.line, 11, x + 2 + c.line, 16, IRON, 0)
    c.rect(x - 2, 11, x + 2, 16, IRON, 3)
    c.rect(x - 2, 11, x + 2, 12, IRON, 6)
    c.rect(x - 2, 12, x + 2, 14, IRON, 4)
    c.rect(x - c.line / 2, 11, x + c.line / 2, 16, IRON, 1)


def d_event(c):
    """The low hood of an air duct, its slots."""
    def capot(g):
        return lambda X, Y: (Y >= 7 - g) & (Y < 12.5) & (np.abs(X - 8) < 3.5 + g + (Y - 7) * 0.45)
    c.paint((1, 5, 15, 13), capot(c.line), IRON, 0)
    c.paint((1, 6, 15, 13), lambda X, Y: (capot(0)(X, Y), np.where(Y < 8, 5.0, np.where(X < 6, 4.0, 3.0))), IRON)
    for y in (9, 11):
        c.rect(5, y, 11, y + 1, IRON, 0)


def d_lichen(c):
    for x, r, t in ((3, 1.5, 0), (5.5, 2.0, 0), (8.5, 1.6, 0), (11.5, 1.2, 0), (5, 1.2, 1), (8.2, 0.9, 1), (5.4, 0.7, 2)):
        c.paint((x - 3, 9, x + 3, 13), lambda X, Y: ((X - x) ** 2 + (Y - 12.6) ** 2 * 1.2 <= (r + 0.6) ** 2) & (Y < 13), LICHEN, t)


def d_vanne(c):
    """A small valve, its wheel: low (9 pixels), it also stands in the passages one cell high."""
    x, y, r = 8.5, 7.5, 3.5                    # on a pixel's centre: the spokes are one pixel wide
    bride(c, 8)
    c.rect(x - 0.5 - c.line, y + r, x + 0.5 + c.line, 11, IRON, 0)
    c.rect(x - 0.5, y + r, x + 0.5, 11, IRON, 3)
    c.disc(x, y, r + c.line, IRON, 0)
    c.paint((3, 2, 14, 12), lambda X, Y: ((np.hypot(X - x, Y - y) <= r) & (np.hypot(X - x, Y - y) >= r - 1.05), tones((X - x) / 4.2, (Y - y) / 4.2, 2, 5.4)), IRON)
    c.rect(x - 2.6, y - 0.5, x + 2.6, y + 0.5, IRON, 3)
    c.rect(x - 0.5, y - 2.6, x + 0.5, y + 2.6, IRON, 3)
    c.dome(x, y, 1, IRON, 3, 5)


def d_flexible(c):
    """A length of hose, coiled."""
    c.paint((1, 6, 15, 13), lambda X, Y: ((X - 8) / 6.2) ** 2 + ((Y - 10.4) / 2.9) ** 2 <= 1, IRON, 0)
    for y, rx, t in ((11.2, 5.4, 3), (9.6, 4.8, 4)):
        c.paint((1, 6, 15, 13), lambda X, Y: ((X - 8) / rx) ** 2 + ((Y - y) / 1.5) ** 2 <= 1, IRON, t)
        c.paint((1, 6, 15, 13), lambda X, Y: ((X - 8) / rx) ** 2 + ((Y - y) / 1.5) ** 2 <= 1 - 0.55 * (Y > y - 0.6), IRON, t - 1)
    c.paint((1, 6, 15, 13), lambda X, Y: ((X - 8) / 2.6) ** 2 + ((Y - 9.4) / 0.7) ** 2 <= 1, IRON, 0)
    c.trait(11, 10, 14, 11.6, 1.4, COPPER, 1)


def d_bouche(c):
    """An open pipe end, a hair of copper around it."""
    bride(c, 9)
    c.tube([(9, 7), (9, 11)], 2.5, IRON, 2, 5, edge=c.line)
    c.paint((4, 4, 14, 9), lambda X, Y: ((X - 9) / 4.4) ** 2 + ((Y - 6.4) / 2.0) ** 2 <= 1, IRON, 0)
    c.paint((4, 4, 14, 9), lambda X, Y: ((X - 9) / 3.6) ** 2 + ((Y - 6.4) / 1.4) ** 2 <= 1, COPPER, 1)
    c.paint((4, 4, 14, 9), lambda X, Y: ((X - 9) / 2.7) ** 2 + ((Y - 6.5) / (0.9 if c.k > 1 else 0.6)) ** 2 <= 1, IRON, 0)


def d_bride(c):
    bride(c, 8)


def d_barbe(c):
    """Threads of the pipes' lichen."""
    for x, h, b in ((3.5, 4, -0.8), (6, 7, 0.6), (8.5, 5, 0.2), (11, 6, -0.6), (13, 3, 0.6)):
        c.trait(x, 12.5, x + b, 12.5 - h, 1, LICHEN, 0)
        c.trait(x + b * 0.6, 12.5 - 0.6 * h, x + b, 12.5 - h, 1, LICHEN, 1)
    for x, y in ((6.6, 5.4), (10.4, 6.4)):
        c.disc(x, y, 0.8, LICHEN, 2)


def d_boulons(c):
    """Three bolts that stand out."""
    for x, h in ((4, 1.5), (8, 2.5), (12, 1.5)):
        c.rect(x - 1.5 - c.line, 11 - h - c.line, x + 1.5 + c.line, 13, IRON, 0)
        c.rect(x - 1.5, 11 - h, x + 1.5, 12, IRON, 4)
        c.rect(x - 1.5, 11 - h, x + 1.5, 12 - h, IRON, 5)


DECORS = [d_event, d_lichen, d_vanne, d_flexible, d_bouche, d_bride, d_barbe, d_boulons]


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


META = {"texture": "textures/tiles/conduit_iron.png", "tileSize": 16, "maskRow": 0, "variantRow": 1, "variantCount": 16,
        "innerCornerRow": 2, "topDecorRow": 3, "topDecorCount": 8, "topDecorOffsetY": -12, "mapColor": MAP_COLOR}


# --------------------------------------------------------------------------------------------- the one-way platform
def platform_rows(k=1):
    """« conduit_pipe »: its row of the common sheet, (16 k) x (48 k): left cap, middle, right cap. A pipe one walks on,
    a flange at each end, a copper strap every 16 pixels."""
    c = Toile(5 * TS, TS, k)
    l, end = c.line, 5 * TS
    c.tube([(2, 4), (end - 2, 4)], 4, IRON, 2, 5.6, edge=0)
    c.rect(2, 0, end - 2, 1, IRON, 7)                      # where one walks: as bright as the walls' top
    c.rect(2, 1, end - 2, 2, IRON, 6)
    c.rect(2, 8 - l, end - 2, 8, IRON, 0)
    for i in range(5):                                      # the strap and what holds it
        x = i * TS + 8
        c.rect(x - 1 - l, 0, x + 1 + l, 9 + l, IRON, 0)
        c.rect(x - 1, 0, x + 1, 9, COPPER, 1)
        c.rect(x - 1, 0, x + 1, 1, COPPER, 2)
        c.rect(x - 1, 6, x + 1, 9, COPPER, 0)
        c.dome(x, 10, 1.0 + l, IRON, 0, 0)
        c.dome(x, 10, 1.0, IRON, 3, 5)
    for x in (2.5, end - 2.5):                              # the flanges, and the bolts that stand out of them
        c.rect(x - 1.5 - l, 0, x + 1.5 + l, 10, IRON, 0)
        c.rect(x - 1.5, 0, x + 1.5, 10 - l, IRON, 3)
        c.rect(x - 1.5, 0, x + 1.5, 1, IRON, 7)
        c.rect(x - 1.5, 1, x + 1.5, 4, IRON, 5)
        c.rect(x - 1.5, 7, x + 1.5, 10 - l, IRON, 2)
    s = c.image()
    t = TS * k
    return np.concatenate([s[:, 0:t], s[:, 2 * t:3 * t], s[:, 4 * t:5 * t]], 1)


# ------------------------------------------------------------------------------------------------------- the gallery
# Each plane has its own iron, hazier far away, darker near: none as light as a creature's middle tones.
LOIN = ["#17183a", "#1b1d43", "#20234e", "#262a5a", "#2d3266"]
MOYEN = ["#101029", "#141533", "#191b40", "#20234e", "#292e60"]
VERT = ["#14262f", "#18303b"]   # the verdigris that weeps from the flanges of the middle plane, hardly there
GRAIN = 0.5
PRES = ["#080818", "#0c0c20", "#10112a", "#161735", "#1d1f46"]


def ciel(k):
    """The end of the gallery: a wall of huge plates and the mouth of a colossal pipe, pale at its far end."""
    c = Toile(W, H, k, wrap=True)
    stops = [(0, "#0f0f27"), (0.35, "#17183a"), (0.62, "#1d1f47"), (1, "#131430")]
    X, Y = np.meshgrid((np.arange(W * c.n) + 0.5) / c.n, (np.arange(H * c.n) + 0.5) / c.n)
    t = np.interp(Y / H, [y for y, _ in stops], range(len(stops)))
    if k == 1:                                   # five steps between two colours, dithered into one another
        t = np.floor(t * 5 + 0.5 + (trame(X, Y) - 0.5) * 0.5) / 5
    pal = np.stack([rgb(col) for _, col in stops])
    c.a[..., :3] = np.stack([np.interp(t, range(len(stops)), pal[:, i]) for i in range(3)], -1)
    c.a[..., 3] = 1
    for x, y0, y1 in [(92 + 160 * i, 90 * j, 90 * j + 90) for j in range(4) for i in range(4)]:
        x -= 80 * ((y0 // 90) % 2)
        c.rect(x, y0, x + c.line, y1, "#0d0f22", alpha=0.7)
    for y in (90, 180, 270):
        c.rect(0, y, W, y + c.line, "#0d0f22", alpha=0.7)
        c.rect(0, y + c.line, W, y + 2 * c.line, "#20264c", alpha=0.5)
        for x in range(10, W, 20):
            c.disc(x, y + 6, 1.0, "#20264c", alpha=0.7)
    for X0, Y0, R in ((396, 168, 124), (96, 214, 52)):
        c.disc(X0 + 3, Y0 + 4, R * 1.17, "#0b0d1d", alpha=0.8)
        c.dome(X0, Y0, R * 1.15, ["#1b1d45", "#23265a", "#2c306b"], 0, 2)
        c.disc(X0, Y0, R * 1.02, "#0d0f22")
        for i in range(17):
            a = 2 * math.pi * (i + 0.5) / 17
            c.dome(X0 + R * 1.085 * math.cos(a), Y0 + R * 1.085 * math.sin(a), R * 0.022, ["#1b1d45", "#353a7a"], 0, 1)
        rings = 9
        for i in range(rings):               # the inside, ring after ring, each a little lower and to the left
            f = (1 - i / rings) ** 1.25
            t = (i / (rings - 1)) ** 1.5
            x, y, r = X0 - (1 - f) * R * 0.16, Y0 + (1 - f) * R * 0.10, R * f
            c.disc(x, y, r, mix("#0c0c22", "#444c94", t))
            c.disc(x, y, r - max(c.line, r * 0.03), mix("#12122e", "#363c7c", t))
            q, qx, qy = r * 0.93, x - r * 0.03, y - r * 0.05
            c.paint((qx - q, qy - q, qx + q, qy + q), lambda X, Y: c.fondu(X, Y, q - np.hypot(X - qx, Y - qy), 5.0),
                    mix("#0f0f28", "#3d4489", t))
    return c.image()


def conduite(c, pts, r, ramp, bend=None, every=None, lo=1, hi=4, coule=False):
    """A pipe of the gallery and its flanges, one every `every` pixels of each straight piece; `coule`: they weep."""
    c.tube(pts, r, ramp, lo, hi, bend=bend, edge=c.line)
    for kind, a in troncons(pts, bend or r * 1.6):
        if kind == "c" or not every or a[1] - a[0] < r * 2:
            continue
        n = max(1, int((a[1] - a[0]) / every))
        for i in range(n):
            u = a[0] + (a[1] - a[0]) * (i + 0.5) / n
            u = round(u)
            if kind == "h":
                c.collar(u, a[2], r + max(2, r * 0.18), max(3, round(r * 0.35)), ramp, lo, hi, bolts=5 if r > 9 else 0)
            else:
                c.collar(a[2], u, r + max(2, r * 0.18), max(3, round(r * 0.35)), ramp, lo, hi, vertical=True, bolts=5 if r > 9 else 0)
            if coule:                            # thin threads down the pipe, under the flange or from its foot
                x, y, w = (u, a[2] + r * 0.25, 3) if kind == "h" else (a[2], u + max(3, round(r * 0.35)) / 2 + 1, r * 0.7)
                for j, (q, long) in enumerate(((-0.8, 0.7), (-0.35, 1.5), (0.1, 0.9), (0.6, 1.2))):
                    c.trait(x + q * w, y, x + q * w, y + r * long, 1.0 + 0.6 * (j == 1), VERT, j % 2)


def volant(c, x, y, r, ramp, lo=1, hi=4):
    """A big wheel, five spokes."""
    c.disc(x + r * 0.06, y + r * 0.08, r + c.line, ramp, 0, inner=r * 0.74)
    for i in range(5):
        a = 2 * math.pi * i / 5 - 0.35
        c.trait(x, y, x + r * 0.85 * math.cos(a), y + r * 0.85 * math.sin(a), r * 0.14, ramp, lo + 0.6)
    c.paint((x - r - 1, y - r - 1, x + r + 1, y + r + 1), lambda X, Y: (
        (np.hypot(X - x, Y - y) <= r) & (np.hypot(X - x, Y - y) >= r * 0.8),
        tones((X - x) / r * 0.8, (Y - y) / r * 0.8, lo, hi)), ramp)
    c.dome(x, y, r * 0.2, ramp, lo, hi)


def loin(k):
    """Far: thin bundles in the haze, over and under the mouth."""
    c = Toile(W, H, k, wrap=True, grain=GRAIN)
    conduite(c, [(232, 66), (590, 66)], 6, LOIN, every=90)
    conduite(c, [(0, 40), (110, 40), (110, 120), (232, 120)], 5, LOIN, bend=14, every=70)
    conduite(c, [(590, 40), (W, 40)], 5, LOIN)
    for x, r in ((22, 9), (44, 5), (232, 7), (590, 12), (560, 5)):   # after those that end in them
        conduite(c, [(x, 0), (x, H)], r, LOIN, every=120)
    conduite(c, [(320, 0), (320, 34), (470, 34), (470, -10)], 5, LOIN, bend=14)
    for y, r in ((290, 9), (314, 11), (342, 14)):
        conduite(c, [(0, y), (W, y)], r, LOIN, every=107)
    volant(c, 150, 262, 15, LOIN)
    c.tube([(150, 262), (150, 282)], 2, LOIN, 1, 3)
    return c.image()


def moyen(k):
    """Middle: the mains, a great bend that comes down and leaves, a wheel."""
    c = Toile(W, H, k, wrap=True, grain=GRAIN)
    conduite(c, [(170, 0), (170, 226), (310, 226), (310, H)], 17, MOYEN, bend=36, every=100, coule=True)
    conduite(c, [(207, 0), (207, 168), (345, 168), (345, H)], 6, MOYEN, bend=22, every=100)
    conduite(c, [(505, 0), (505, 96), (W, 96)], 13, MOYEN, bend=28, every=80, coule=True)
    conduite(c, [(0, 96), (60, 96), (60, H)], 13, MOYEN, bend=28, every=80, coule=True)
    conduite(c, [(540, H), (540, 250), (640, 250), (640, H)], 9, MOYEN, bend=20, every=60, coule=True)
    conduite(c, [(0, 338), (W, 338)], 12, MOYEN, every=128)
    volant(c, 440, 300, 24, MOYEN)
    c.tube([(440, 304), (440, 330)], 4, MOYEN, 1, 4)
    return c.image()


VOUTE = PRES[1]     # the mass of the near plane, above and below: also the level's fillAbove and fillBelow


def pres(k):
    """Near: the gallery's own vault and floor, dark, and two pipes that cross it; its middle stays empty."""
    c = Toile(W, H, k, wrap=True, grain=GRAIN)

    def voute(X, Y):
        u = np.abs((X % 160) - 80)                  # a rib every 160 pixels, 20 wide at its foot
        return Y < 20 + 30 * np.clip((u - 34) / 36, 0, 1) ** 2
    c.paint((0, 0, W, 64), lambda X, Y: voute(X, Y - 1.5), PRES[3])
    c.paint((0, 0, W, 64), voute, VOUTE)
    conduite(c, [(86, 0), (86, H)], 21, PRES, every=130)
    conduite(c, [(122, 0), (122, 58), (400, 58), (400, 0)], 7, PRES, bend=20, every=90)
    conduite(c, [(596, 0), (596, 150), (W, 150)], 15, PRES, bend=30, every=70)
    conduite(c, [(0, 150), (40, 150), (40, H)], 15, PRES, bend=30, every=90)
    for x in (240, 480):                            # chains, and the hook of one
        for i in range(12 if x == 480 else 7):
            c.disc(x, 28 + 6 * i, 2.4, PRES, 3 - (i % 2), inner=1.3)
    # the floor: a bank of pipes laid side by side, then its mass
    c.paint((0, 316, W, H), lambda X, Y: Y >= 326, VOUTE)
    conduite(c, [(0, 322), (W, 322)], 11, PRES, every=128)
    volant(c, 520, 296, 17, PRES)
    c.tube([(520, 300), (520, 314)], 3, PRES, 1, 4)
    c.rect(0, 340, W, H, VOUTE)                     # the edges of the plane: one colour, that of the fills
    c.rect(0, 0, W, 10, VOUTE)
    return c.image()


def bancs(seed, n, y, dy, r0, r1):
    rng = np.random.default_rng(seed)
    return [(W * (i + 0.3 + 0.5 * rng.random()) / n, y + dy * (rng.random() - 0.5) * 2, r0 + (r1 - r0) * rng.random()) for i in range(n)]


def vapeur(k):
    """The steam lying at the bottom of the gallery: three flat banks, one before the other (it drifts)."""
    c = Toile(W, H, k, wrap=True)
    c.steam(bancs(11, 13, 122, 14, 20, 40), "#2c2f66", 0.26, floor=128)
    c.steam(bancs(12, 11, 158, 12, 22, 44), "#30346d", 0.44, floor=166)
    c.steam(bancs(13, 9, 200, 12, 26, 50), "#363b78", 0.60, floor=210)
    return c.image()


def voile(k):
    """The light veil in front of everything, along the ceilings: a few wisps, hardly there (it drifts too)."""
    c = Toile(W, H, k, wrap=True)
    for seed, y, a in ((21, 236, 0.07), (22, 262, 0.07)):
        rng = np.random.default_rng(seed)
        puffs = []
        for x in (90, 300, 520):
            x += 60 * rng.random()
            for i in range(7):
                u = i / 6 * 2 - 1
                puffs.append((x + 56 * u, y + 10 * rng.random(), 6 + 13 * (1 - u * u) + 4 * rng.random()))
        c.steam(puffs, "#8f9be0", a)
    return c.image()


PLANS = {"sky": ciel, "far": loin, "mid": moyen, "abyss": vapeur, "near": pres, "fg_vapeur": voile}

# The level's background, ready to copy (the camera shows 480 x 270 of the world; a room is 1152 x 640).
AMBIANCE = {
    "backgroundColor": VOUTE,
    "ambientLight": "#c0c6e8",
    "background": [
        {"texture": "backgrounds/outremonde_conduits/sky.png", "factor": [0.0, 0.0], "fill": True},
        {"texture": "backgrounds/outremonde_conduits/far.png", "factor": [0.1, 0.05], "offset": [0, 0]},
        {"texture": "backgrounds/outremonde_conduits/mid.png", "factor": [0.25, 0.12], "offset": [0, 0]},
        {"texture": "backgrounds/outremonde_conduits/abyss.png", "factor": [0.4, 0.2], "offset": [0, 120], "scroll": [5, 0]},
        {"texture": "backgrounds/outremonde_conduits/near.png", "factor": [0.5, 0.2], "offset": [0, 0],
         "fillAbove": VOUTE, "fillBelow": VOUTE},
        {"texture": "backgrounds/outremonde_conduits/fg_vapeur.png", "factor": [1.15, 1.0], "offset": [0, -330],
         "scroll": [-8, 0], "foreground": True, "tint": "#ffffffc0"},
    ],
}


# ------------------------------------------------------------------------------------------------------------ files
def files(k):
    """Every file and its bytes."""
    def png(a):
        b = io.BytesIO()
        Image.fromarray(a, "RGBA").save(b, "PNG", optimize=True)
        return b.getvalue()

    out = {"textures/tiles/conduit_iron.png": png(tuiles(k))}
    for name, f in PLANS.items():
        out[f"backgrounds/outremonde_conduits/{name}.png"] = png(f(k))
    if k == 1:
        out["textures/tiles/conduit_iron.json"] = (json.dumps(META, indent=2) + "\n").encode()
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
    """The repository's files are those drawn here (their pixels: a PNG's bytes follow the library), and their rules."""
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
        row = json.load(f)["styles"].get("conduit_pipe")
    if row is not None:                        # once platforms.py has it: the row of the common sheet
        sheet = np.array(Image.open(os.path.join(ASSETS, "textures/tiles/platforms.png")).convert("RGBA"))
        if not np.array_equal(sheet[row * TS:(row + 1) * TS], platform_rows(1)):
            errs.append("platforms.png: its conduit_pipe is not the one drawn here (generate.py platforms)")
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
            errs.append(f"x{k}: conduit_pipe: its top is not whole")
        if not np.array_equal(p[:, s - 1], p[:, 2 * s - 1]) or not np.array_equal(p[:, 2 * s], p[:, s]):
            errs.append(f"x{k}: conduit_pipe: its caps do not meet its middle")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4))
    ap.add_argument("--out", help="the folder written instead of assets/ (needed above x1)")
    ap.add_argument("--check", action="store_true")
    o = ap.parse_args()
    if o.check:
        errs = check()
        print("\n".join(errs) or "outremonde_conduits: OK")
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
