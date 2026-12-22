#!/usr/bin/env python3
"""L'Outremonde, « Le vif et deux armures » : the plates of the two first armours, all drawn here, animated, with no
randomness: sprites/objects/outremonde_armure_ramure.png + .json and outremonde_armure_rancune.png + .json.

Frames in logical pixels, {"frames": {"name": [x, y, w, h]}} (read by game/outremonde/VifDessin), the same names twice:

* flotte_g0..7 (16 x 16): a plate floating around Nova: it sways on itself, a glint crosses it (a loop);
* brise_g0..5 (24 x 24): the same plate shattering (read backwards when a plate comes back);
* flotte_p0..7 (8 x 8), brise_p0..5 (12 x 12): the small one, for the Mini and the bar (the bar rests on brise_p2:
  a plate in pieces that still reads as the plate);
* effet0..7: La Ramure, the gust (96 x 96, once: 48 px of radius is the reach of the push); La Rancune, the mark over
  the creature (32 x 32, a loop: it swells and ebbs, never quite gone).

La Ramure is a leaf held between two antlers, La Rancune a jagged shard around a red heart: told apart by outline.

Drawn 16 times larger than the logical pixel, then reduced to flat tones: every pixel takes the nearest colour of the
drawing's ramps, and a dark rim, as the creatures' sheets. A finer version (--scale) keeps more tones and details.

    python3 tools/assetgen/outremonde_armures.py                       the sheets of the game
        --check               compare pixels and frames with the files, write nothing, exit 1 on a difference
        --scale 4 --out DIR   ONLY the images, 4 times finer (or 2), under DIR (same tree as assets/)
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ASSETS = os.path.join(ROOT, "assets")
U = 16  # drawing pixels per logical pixel, whatever the scale
TAU = 2 * math.pi

RIM = (8, 10, 24)
LEAF = ((14, 62, 50), (30, 112, 72), (62, 172, 98), (126, 222, 126), (214, 255, 190))
WOOD = ((84, 52, 40), (142, 98, 64), (200, 154, 104), (244, 220, 172), (255, 246, 222))
METAL = ((34, 30, 50), (62, 58, 84), (102, 98, 130), (160, 160, 192), (226, 230, 248))
HEART = ((112, 12, 34), (200, 26, 48), (255, 78, 72), (255, 170, 130), (255, 240, 214))
WHITE = (255, 255, 255)

FLOTTE, BRISE, EFFET = 8, 6, 8


# ------------------------------------------------------------------------------------------------------- the drawing
class Art:
    """A drawing of w x h logical pixels, its origin at the centre."""

    def __init__(self, w, h=None):
        self.w, self.h = w, h or w
        self.img = Image.new("RGBA", (self.w * U, self.h * U), (0, 0, 0, 0))

    def _p(self, pts):
        # Rounded: the last bits of a sine must not move a corner from one machine to the next.
        return [(round((x + self.w / 2) * U, 2), round((y + self.h / 2) * U, 2)) for x, y in pts]

    def poly(self, pts, col, inside=None):
        """A flat polygon; `inside`: only over this mask."""
        if inside is None and len(col) == 3:
            ImageDraw.Draw(self.img).polygon(self._p(pts), fill=col + (255,))
            return
        m = Image.new("L", self.img.size, 0)
        ImageDraw.Draw(m).polygon(self._p(pts), fill=col[3] if len(col) > 3 else 255)
        if inside is not None:
            m = Image.composite(m, Image.new("L", m.size, 0), inside)
        layer = Image.new("RGBA", self.img.size, col[:3] + (0,))
        layer.putalpha(m)
        self.img.alpha_composite(layer)

    def disc(self, x, y, rx, col, ry=None, inside=None):
        ry = rx if ry is None else ry
        self.poly([(x + rx * math.cos(TAU * i / 40), y + ry * math.sin(TAU * i / 40)) for i in range(40)], col, inside)

    def limb(self, pts, w0, w1, col, inside=None):
        """A branch along `pts`, `w0` thick at its foot and `w1` at its tip."""
        pts = curve(pts)
        left, right = [], []
        for i, (x, y) in enumerate(pts):
            a, b = pts[max(0, i - 1)], pts[min(len(pts) - 1, i + 1)]
            dx, dy = b[0] - a[0], b[1] - a[1]
            n = math.hypot(dx, dy) or 1.0
            half = (w0 + (w1 - w0) * i / (len(pts) - 1)) / 2
            left.append((x - dy / n * half, y + dx / n * half))
            right.append((x + dy / n * half, y - dx / n * half))
        self.poly(left + right[::-1], col, inside)

    def mask(self):
        return self.img.getchannel("A")


def curve(pts, n=10):
    """A smooth line through the points (Catmull-Rom)."""
    if len(pts) < 3:
        return list(pts)
    p = [pts[0]] + list(pts) + [pts[-1]]
    out = []
    for i in range(1, len(p) - 2):
        a, b, c, d = p[i - 1], p[i], p[i + 1], p[i + 2]
        for s in range(n):
            t = s / n
            out.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t
                                    + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    return out + [p[-2]]


def tones(ramps, scale):
    """The colours a pixel may take: the ramps, and what lies between their tones when the sheet is finer."""
    out = [WHITE]
    for r in ramps:
        out += r
        for a, b in zip(r, r[1:]):
            out += [tuple((a[k] * (scale - s) + b[k] * s) // scale for k in range(3)) for s in range(1, scale)]
    return np.array(out, dtype=np.int32)


def reduced(art, ramps, scale, rim=RIM, levels=1):
    """The drawing in its true pixels: flat tones, `levels` steps of opacity, and the dark rim (None: without)."""
    s = U // scale
    a = np.asarray(art.img).astype(np.int64)
    h, w = a.shape[0] // s, a.shape[1] // s
    alpha = a[..., 3:4]
    cut = lambda v: v.reshape(h, s, w, s, -1).sum(axis=(1, 3))
    weight = cut(alpha)
    rgb = cut(a[..., :3] * alpha) // np.maximum(weight, 1)
    pal = tones(ramps, scale)
    flat = pal[((rgb[:, :, None, :] - pal[None, None]) ** 2).sum(axis=3).argmin(axis=2)]
    # Rounded to the closest step, a little in favour of the paint at x1: a thorn's tip is thinner than a pixel.
    step = (weight[..., 0] * levels * 10 + (6 if scale == 1 else 5) * 255 * s * s) // (10 * 255 * s * s)
    out = np.zeros((h, w, 4), dtype=np.uint8)
    out[..., :3] = flat
    out[..., 3] = step * 255 // levels
    out[step == 0] = 0
    if rim is not None:
        solid = out[..., 3] >= 128
        r = {1: 1, 2: 2, 4: 3}[scale]
        big = np.pad(solid, r)
        edge = np.zeros_like(solid)
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + (scale > 1):
                    edge |= big[r + dy:r + dy + h, r + dx:r + dx + w]
        edge &= ~solid
        out[edge] = rim + (255,)
    return Image.fromarray(out, "RGBA")


def glint(art, at, reach, tilt=0.55, wide=1.6, col=WHITE + (170,)):
    """A light crossing the drawing, `at` from -1 (before it) to 1 (past it)."""
    x = at * (reach + wide + reach * tilt)
    art.poly([(x + reach * tilt, -reach), (x + reach * tilt + wide, -reach), (x - reach * tilt + wide, reach),
              (x - reach * tilt, reach)], col, art.mask())


# ------------------------------------------------------------------------------------------------------- the plates
def turned(yaw, r):
    """A plate is a curved sheet: its middle comes forward, so it slides when the plate turns on itself."""
    c, s = math.cos(yaw), math.sin(yaw)
    return lambda p, back=0.0: (p[0] * c + (r * 0.2 - 0.35 * p[0] * p[0] / r - back) * s, p[1])


def tone(ramp, v):
    return ramp[max(0, min(len(ramp) - 1, int(math.floor(v * len(ramp)))))]


# In a frame of +-1: the leaf's right edge, then an antler (its beam, its points).
LEAF_EDGE = [(0.0, -1.0), (0.2, -0.68), (0.43, -0.26), (0.46, 0.12), (0.3, 0.5), (0.0, 0.84)]
SMALL_LEAF = [(0.0, -1.14), (0.26, -0.92), (0.36, -0.4), (0.36, 0.2), (0.24, 0.6), (0.0, 0.84)]
BEAM = [(0.06, 0.9), (0.48, 0.78), (0.8, 0.36), (0.82, -0.2), (0.62, -0.8)]
FEW_TINES = [[(0.78, 0.16), (1.02, -0.06), (1.1, -0.52)]]  # x1: one long point reads, two short ones do not
SMALL_BEAM = [(0.06, 0.86), (0.5, 0.8), (0.82, 0.4), (0.86, 0.0), (0.84, -0.62)]
TINES = [[(0.66, 0.6), (0.88, 0.5), (1.0, 0.22)], [(0.82, -0.08), (0.96, -0.24), (1.0, -0.56)]]


def ramure(art, r, yaw=0.0, small=False, fine=False):
    """A leaf held between two antlers."""
    turn = turned(yaw, r)
    at = lambda pts, side=1, back=0.0: [turn((x * r * side, y * r), back) for x, y in pts]
    thick = 0.3 if small else 0.2
    for side in (-1, 1):  # the antlers, lit from the upper left
        lit = 0.66 - 0.2 * side + 0.16 * math.sin(yaw) * side
        beam = SMALL_BEAM if small else BEAM
        art.limb(at(beam, side, r * 0.12), thick * r * 1.2, thick * r * 0.7, WOOD[0])
        parts = [beam] + ((TINES if fine else FEW_TINES) if not small else [[(0.84, 0.2), (1.0, 0.0), (1.08, -0.3)]] if fine else [])
        for i, pts in enumerate(parts):
            w = thick * r * (1.0 if i == 0 else 0.8)
            art.limb(at(pts, side), w, w * 0.55, tone(WOOD, lit - 0.12))
            art.limb([(x - 0.03 * r, y - 0.03 * r) for x, y in at(pts, side)], w * 0.5, w * 0.3, tone(WOOD, lit + 0.12))
        if fine:  # the grain of the wood
            for k in (0.3, 0.42, 0.56, 0.7):
                x, y = curve(at(beam, side))[int(k * 40)]
                art.limb([(x - 0.05 * r, y + 0.03 * r), (x + 0.05 * r, y - 0.02 * r)], 0.025 * r, 0.02 * r, WOOD[1])
    edge = curve(SMALL_LEAF if small else LEAF_EDGE)
    whole = edge + [(-x, y) for x, y in edge[::-1]]
    art.poly(at(whole, back=r * 0.16), LEAF[0])
    art.poly(at(whole), LEAF[1])
    body = Image.new("L", art.img.size, 0)
    ImageDraw.Draw(body).polygon(art._p(at(whole)), fill=255)
    for side in (-1, 1):  # each half has its own light: the leaf is folded along its rib
        half = [(x * side, y) for x, y in edge]
        v = 0.56 - 0.14 * side - 0.24 * math.sin(yaw) * -side
        art.poly(at(half), tone(LEAF, v))
        inner = [(x * 0.62 * side, y * 0.8 - 0.06) for x, y in edge]
        art.poly(at(inner), tone(LEAF, v + 0.2))
        if not small:
            for y in (-0.42, -0.1, 0.22) if not fine else (-0.58, -0.38, -0.18, 0.02, 0.22, 0.42):
                art.limb(at([(0, y + 0.16), (0.42 * side, y - 0.1)]), (0.07 if not fine else 0.045) * r, 0.02 * r,
                         tone(LEAF, v - 0.2), body)
    art.limb(at([(0, -0.8), (0, 0.0), (0, 0.9)]), 0.07 * r, (0.22 if small else 0.15) * r, WOOD[3] if small else LEAF[4])
    art.disc(*at([(0, 0.86)])[0], 0.13 * r, WOOD[2])


SHARD = [(0.3, -1.06), (0.42, -0.54), (0.8, -0.64), (0.54, -0.14), (0.74, 0.2), (0.4, 0.34), (0.38, 0.68), (-0.16, 1.06),
         (-0.3, 0.52), (-0.7, 0.62), (-0.48, 0.12), (-0.8, -0.3), (-0.36, -0.4), (-0.24, -0.78)]
SMALL_SHARD = [(0.3, -1.12), (0.42, -0.42), (1.08, -0.5), (0.58, 0.2), (0.62, 0.6), (0.06, 0.52), (-0.26, 1.12), (-0.42, 0.4),
               (-1.08, 0.5), (-0.58, -0.12), (-0.7, -0.62), (-0.12, -0.42)]


def rancune(art, r, yaw=0.0, beat=0.5, small=False, fine=False):
    """A jagged shard of dark metal, a red heart beating in it (`beat` 0..1)."""
    turn = turned(yaw, r)
    at = lambda pts, back=0.0: [turn((x * r, y * r), back) for x, y in pts]
    shape = SMALL_SHARD if small else SHARD
    art.poly(at(shape, r * 0.24), METAL[0])
    heart = (0.0, -0.02)
    n = len(shape)
    for i in range(n):  # one facet an edge, each with its light
        a, b = shape[i], shape[(i + 1) % n]
        nx, ny = b[1] - a[1], a[0] - b[0]
        ln = math.hypot(nx, ny)
        light = (-0.55 * nx - 0.8 * ny) / ln
        v = 0.48 + 0.28 * light + 0.18 * math.sin(yaw) * nx / ln
        art.poly(at([a, b, heart]), tone(METAL, v))
        if light > 0.1 or fine:  # the edge the light catches
            inset = 0.86 if not fine else 0.92
            art.poly(at([a, b, (b[0] * inset, b[1] * inset), (a[0] * inset, a[1] * inset)]), tone(METAL, v + 0.28))
        if fine:  # scratches along the facet
            for k in (0.55, 0.7):
                art.limb(at([(a[0] * k, a[1] * k), ((a[0] * 0.6 + b[0] * 0.4) * k, (a[1] * 0.6 + b[1] * 0.4) * k)]),
                         0.02 * r, 0.02 * r, tone(METAL, v - 0.2))
    hr = (0.36 if small or not fine else 0.27) * (0.92 + 0.22 * beat) * r
    hx, hy = at([heart])[0]
    if fine:  # the cracks it glows through (at x1 they would drown the heart)
        for x, y, x2, y2 in ((0.2, -0.3, 0.12, -0.7), (0.34, 0.1, 0.62, 0.22), (-0.14, 0.34, 0.02, 0.72), (-0.34, -0.06, -0.62, -0.2)):
            art.limb(at([heart, (x, y), (x2, y2)]), 0.13 * r, 0.05 * r, HEART[1] if beat < 0.6 else HEART[2])
    dia = lambda q, dx=0.0, dy=0.0: [(hx + dx, hy - q * 1.2 + dy), (hx + q + dx, hy + dy), (hx + dx, hy + q * 1.2 + dy), (hx - q + dx, hy + dy)]
    art.poly(dia(hr * 1.25), HEART[0])
    art.poly(dia(hr), HEART[1])
    art.poly(dia(hr * 0.72, -hr * 0.1, -hr * 0.12), HEART[2])
    art.poly(dia(hr * (0.25 + 0.3 * beat), -hr * 0.14, -hr * 0.18), HEART[3 if beat < 0.6 else 4])


PLATES = {"ramure": ramure, "rancune": rancune}
RAMPS = {"ramure": (LEAF, WOOD), "rancune": (METAL, HEART)}


def plate(kind, size, r, t, scale, small=False, fine=False, yaw_max=0.62, bob=0.7):
    """The image `t` (0..1 of the loop) of a plate: it sways on itself, rises and falls, a glint crosses it."""
    art = Art(size)
    yaw = yaw_max * math.sin(TAU * t)
    beat = (1 - math.cos(2 * TAU * t)) / 2 * (1.0 if t < 0.5 else 0.6)  # a strong beat, a weak one
    draw(kind, art, r, yaw, beat, small, fine or scale > 1)
    if small:
        glint(art, -1.1 + 2.2 * t, r, wide=0.8, col=WHITE + (150,))
    else:
        glint(art, -1.6 + 3.2 * t, r, wide=r * 0.22, col=WHITE + (130,))
    dy = -bob * math.cos(TAU * t)
    moved = Art(size)
    # A whole number of pixels: a flat drawing shimmers when it slides by a fraction.
    moved.img.paste(art.img, (0, int(round(dy * scale)) * (U // scale)))
    return reduced(moved, RAMPS[kind], scale)


def draw(kind, art, r, yaw=0.0, beat=0.5, small=False, fine=False):
    if kind == "ramure":
        ramure(art, r, yaw, small, fine)
    else:
        rancune(art, r, yaw, beat, small, fine)


# Where a plate splits: each piece is what lies closest to its point; then the way it flies (x, y) and its spin.
CUTS = {
    "ramure": [((0.0, -0.66), (0.35, -1.0), 0.7), ((-0.2, 0.1), (-0.5, -0.3), -0.45), ((0.24, 0.24), (0.35, 0.6), 0.5),
               ((-0.78, -0.3), (-1.0, -0.6), -0.9), ((0.8, -0.35), (1.05, -0.35), 1.1), ((-0.55, 0.62), (-0.55, 0.95), 0.25),
               ((0.55, 0.66), (0.95, 0.85), -0.5)],
    "rancune": [((0.1, -0.7), (0.2, -1.0), 0.6), ((0.66, -0.36), (1.0, -0.5), 0.9), ((0.6, 0.3), (0.95, 0.4), -0.8),
                ((0.04, 0.68), (0.1, 0.8), 0.7), ((-0.55, 0.36), (-0.95, 0.5), 0.9), ((-0.55, -0.25), (-1.0, -0.35), -0.7),
                ((0.0, 0.0), (-0.15, -0.1), 0.4)],
}
SMALL_CUTS = {
    "ramure": [((0.0, -0.4), (0.0, -1.0), 0.4), ((-0.8, 0.0), (-1.0, 0.1), -0.5), ((0.8, 0.0), (1.0, 0.3), 0.5), ((0.0, 0.7), (0.0, 0.9), 0.4)],
    "rancune": [((0.3, -0.55), (0.55, -0.9), 0.4), ((-0.6, -0.1), (-1.0, -0.1), -0.5), ((0.4, 0.5), (0.7, 0.8), 0.5)],
}
# Image after image: how far the pieces are (in plates), how much is left of them, how opaque they are.
FLY = [(0.0, 1.0, 1.0), (0.24, 1.0, 1.0), (0.5, 0.94, 1.0), (0.74, 0.76, 1.0), (0.9, 0.56, 1.0), (1.0, 0.36, 0.6)]


def shattered(kind, size, r, i, scale, small=False):
    """A plate breaking, image `i` of 6: struck white and cracked, then really in pieces, thrown, spinning, dwindling."""
    whole = Art(size)
    draw(kind, whole, r, 0.0, 1.0 if i == 0 else 0.0, small, scale > 1)
    cuts = (SMALL_CUTS if small else CUTS)[kind]
    n = size * U
    yy, xx = np.mgrid[0:n, 0:n]
    fx, fy = (xx / U - size / 2) / r, (yy / U - size / 2) / r
    # The cuts are not straight: a small saw along them.
    fx, fy = fx + 0.05 * np.sign(np.sin(fy * 17.0)), fy + 0.05 * np.sign(np.sin(fx * 13.0))
    dist = np.stack([(fx - c[0][0]) ** 2 + (fy - c[0][1]) ** 2 for c in cuts])
    if kind == "ramure":  # the leaf tears apart from the wood: its pieces are the first ones
        blade = (np.abs(xx / U - size / 2) < 0.53 * r) & (yy / U - size / 2 < 0.64 * r)
        torn = 1 if small else 3
        dist[torn:, blade] += 9.0
        dist[:torn, ~blade] += 9.0
    own = dist.argmin(axis=0)
    out = Art(size)
    fly, left, solid = FLY[i]
    if i == 0:  # not in pieces yet: the blow's light, and the cracks
        px = np.array(whole.img)
        two = np.sort(dist, axis=0)
        px[..., :3] = np.where(px[..., 3:4] > 0, px[..., :3] // 2 + 127, 0)
        px[((two[1] - two[0]) < (0.16 if small else 0.1)) & (px[..., 3] > 0), :3] = RAMPS[kind][0][0]
        out.img = Image.fromarray(px, "RGBA")
        if not small:
            burst(out, r, kind)
        return reduced(out, RAMPS[kind], scale)
    img = np.array(whole.img)
    for k, (seed, way, spin) in enumerate(cuts):
        px = img.copy()
        px[own != k] = 0
        piece = Image.fromarray(px, "RGBA")
        cx, cy = (seed[0] * r + size / 2) * U, (seed[1] * r + size / 2) * U
        a, z = spin * fly * 2.2, max(left, 0.5 if small else 0) * (0.85 + 0.3 * ((k * 5) % 3) / 2)
        tx, ty = cx + way[0] * fly * r * U * 0.72, cy + (way[1] * fly + 0.35 * fly * fly) * r * U * 0.72
        c, s = math.cos(a) / z, math.sin(a) / z
        coef = tuple(round(v, 6) for v in (c, s, cx - c * tx - s * ty, -s, c, cy + s * tx - c * ty))
        out.img.alpha_composite(piece.transform(piece.size, Image.AFFINE, coef, Image.NEAREST))
    res = reduced(out, RAMPS[kind], scale)
    if solid < 1:
        res.putalpha(res.getchannel("A").point(lambda v: int(v * solid)))
    if i >= (3 if small else 2):  # what glitters between the pieces
        dots = Art(size)
        for k in range(4 if small else 7):
            ang = TAU * (k * 0.382 + 0.05)
            out_ = (0.5 + 0.5 * ((k * 3) % 5) / 4) * (0.45 + (0.16 if small else 0.2) * i) * r
            q = (0.55 if k % 2 else 0.75) * (1.0 if i < 5 else 0.75)
            x, y = math.cos(ang) * out_, math.sin(ang) * out_ + 0.02 * r * i * i
            x, y = (math.floor(x * scale) + 0.5) / scale, (math.floor(y * scale) + 0.5) / scale
            dots.poly([(x - q, y), (x, y - q), (x + q, y), (x, y + q)], RAMPS[kind][k % 2][4 if i < 4 else 3])
        base = reduced(dots, RAMPS[kind], scale, rim=None)
        base.alpha_composite(res)
        res = base
    return res


def burst(art, r, kind):
    """The short rays of the blow, around the plate."""
    for k in range(8):
        a = TAU * (k + 0.5) / 8
        r0, r1 = r * 1.3, r * (1.74 if k % 2 else 1.54)
        art.limb([(math.cos(a) * r0, math.sin(a) * r0), (math.cos(a) * r1, math.sin(a) * r1)], 1.1, 0.5, RAMPS[kind][1][4])


# ------------------------------------------------------------------------------------------------------- the effects
def crescent(art, r, a0, span, wide, drift, col):
    """A stroke of wind: an arc thin at both ends, moving away along its length."""
    out, inn = [], []
    for i in range(25):
        u = i / 24
        a = a0 + span * u
        w = wide * math.sin(math.pi * u ** 1.5) / 2
        m = r + drift * u
        out.append((math.cos(a) * (m + w), math.sin(a) * (m + w)))
        inn.append((math.cos(a) * (m - w), math.sin(a) * (m - w)))
    art.poly(out + inn[::-1], col)


def leaf(art, x, y, q, a, flip):
    """A leaf carried by the gust: `flip` -1..1 is the side it shows."""
    c, s = math.cos(a), math.sin(a)
    at = lambda px, py: (x + (px * c - py * flip * s) * q, y + (px * s + py * flip * c) * q)
    up = [(-1.0, 0.0), (-0.4, -0.42), (0.3, -0.42), (1.0, 0.0)]
    top, low = curve([at(*p) for p in up]), curve([at(px, -py) for px, py in up])
    art.poly(top + low[::-1], LEAF[1])
    art.poly(top, LEAF[3 if flip > 0 else 2])
    art.limb([at(-1.25, 0), at(0.8, 0)], 0.14 * q, 0.06 * q, LEAF[4])


def gust(i, scale):
    """La Ramure's breath, image `i` of 8: born at the plate, it opens to the edge of the push and thins out."""
    t = (i + 0.6) / 7.6
    grow = 1 - (1 - t) ** 2.2
    fade = 1.0 if i < 4 else (1.0, 0.8, 0.55, 0.3)[i - 4]
    r = 6 + 40 * grow
    art = Art(96)
    spin = 0.9 * grow
    if i == 0:  # the burst at the centre
        for k in range(10):
            a = TAU * k / 10 + 0.13
            d = r * (1.5 if k % 2 else 1.15)
            art.limb([(0, 0), (math.cos(a) * d, math.sin(a) * d)], 3.4, 0.6, LEAF[4 if k % 2 else 3])
        art.disc(0, 0, 5.4, LEAF[3])
        art.disc(0, 0, 3.8, WHITE)
    body = 9.5 * (1 - 0.66 * t)
    for k in range(5):  # rounds of strokes: the front in three tones, what follows it, what trails behind
        a = TAU * k / 5 + spin
        back = r - 5.5 * grow - body * 0.5
        crescent(art, back, a, 1.12, body, 5.5 * grow, LEAF[1])
        crescent(art, back + body * 0.12, a + 0.08, 1.02, body * 0.66, 5.5 * grow, LEAF[3])
        crescent(art, back + body * 0.24, a + 0.2, 0.86, body * 0.3, 5.5 * grow, WHITE if i < 5 else LEAF[4])
        if i > 0:
            crescent(art, r * 0.66, a - 0.5, 0.8, body * 0.6, 4.0, LEAF[2])
            crescent(art, r * 0.66 + body * 0.1, a - 0.4, 0.66, body * 0.26, 4.0, LEAF[4])
        if i > 1:
            crescent(art, r * 0.42, a + 0.1, 0.6, body * 0.42, 3.0, LEAF[1 if i > 4 else 2])
        if scale > 1:  # hair-thin draughts
            crescent(art, r * 0.84, a + 0.6, 0.5, 0.6, 2.0, LEAF[4])
            crescent(art, r * 0.55, a + 0.05, 0.42, 0.5, 2.0, LEAF[3])
    wind = reduced(art, (LEAF,), scale, rim=None)
    wind.putalpha(wind.getchannel("A").point(lambda v: int(v * fade * 0.92)))
    if i == 0:
        return wind
    carried = Art(96)
    for k in range(7):
        a = TAU * (k * 0.382) + spin * 1.25
        d = r * (0.5 + 0.34 * ((k * 4) % 7) / 6)
        size = (5.0 + 1.6 * (k % 3) / 2) * (0.7 if i == 1 else 1.0) * (1 - 0.45 * max(0, t - 0.55) / 0.45)
        # It tumbles, but never shows its bare edge: a line would read as a scratch.
        side = math.cos(i * 0.8 + k * 1.3)
        leaf(carried, math.cos(a) * d, math.sin(a) * d, size, a + 1.9 + i * (0.5 if k % 2 else -0.45), math.copysign(0.55 + 0.45 * abs(side), side))
    leaves = reduced(carried, (LEAF,), scale, rim=LEAF[0])
    leaves.putalpha(leaves.getchannel("A").point(lambda v: int(v * min(1.0, fade * 1.25))))
    wind.alpha_composite(leaves)
    return wind


def mark(i, scale):
    """La Rancune's mark, image `i` of 8: a shard pointing at the creature swells with its heart, its thorns spread, a
    broken circle leaves it and fades."""
    t = i / EFFET
    swell = (1 - math.cos(TAU * t)) / 2
    back = Art(32)
    ring = 8.0 + 6.6 * t
    light = math.sin(math.pi * (i + 0.6) / 8.2)  # born and gone faint: no jump when the loop closes
    for k in range(4):
        crescent(back, ring, TAU * k / 4 + 0.35 + 0.8 * t, 1.05, 2.4 - 1.0 * t, 0.4, HEART[2 if t < 0.6 else 1] + (int(235 * light),))
    out = reduced(back, (HEART,), scale, rim=None, levels=4)
    art = Art(32)
    d = 6.8 + 2.4 * swell
    for k in range(4):  # the four thorns
        a = TAU * (k + 0.5) / 4
        c, s = math.cos(a), math.sin(a)
        at = lambda u, v: (c * u - s * v, s * u + c * v)
        lng = 4.0 + 1.6 * swell
        art.poly([at(d, -2.3), at(d + lng, 0), at(d, 2.3), at(d + 1.2, 0)], HEART[1])
        art.poly([at(d, -2.3), at(d + lng, 0), at(d + 1.2, 0)], HEART[2 if swell < 0.6 else 3])
    q = 0.8 + 0.2 * swell
    body = [(0, -7.2), (1.8, -4.2), (4.8, -5.0), (3.9, -1.2), (5.2, 1.0), (2.6, 2.8), (0, 9.4), (-2.6, 2.8), (-5.2, 1.0), (-3.9, -1.2), (-4.8, -5.0), (-1.8, -4.2)]
    body = [(x * q, y * q) for x, y in body]
    for j in range(len(body)):
        a, b = body[j], body[(j + 1) % len(body)]
        nx, ny = b[1] - a[1], a[0] - b[0]
        v = 0.4 + 0.34 * (-0.6 * nx - 0.8 * ny) / math.hypot(nx, ny)
        art.poly([a, b, (0, -0.8)], tone(METAL, v))
        art.poly([a, b, (b[0] * 0.84, b[1] * 0.84), (a[0] * 0.84, a[1] * 0.84)], tone(METAL, v + 0.3))
    hr = (2.3 + 0.9 * swell) * q
    for ramp_, z in ((0, 1.3), (1, 1.0), (2, 0.72), (4 if swell > 0.5 else 3, 0.3 + 0.12 * swell)):
        art.poly([(0, -0.8 - 1.35 * hr * z), (hr * z, -0.8), (0, -0.8 + 1.7 * hr * z), (-hr * z, -0.8)], HEART[ramp_])
    out.alpha_composite(reduced(art, (METAL, HEART), scale))
    return out


# --------------------------------------------------------------------------------------------------------- the sheets
def frames(kind):
    side = 96 if kind == "ramure" else 32
    return ([("flotte_g%d" % i, 16) for i in range(FLOTTE)] + [("brise_g%d" % i, 24) for i in range(BRISE)]
            + [("flotte_p%d" % i, 8) for i in range(FLOTTE)] + [("brise_p%d" % i, 12) for i in range(BRISE)]
            + [("effet%d" % i, side) for i in range(EFFET)])


def image(kind, name, scale):
    i = int(name[-1])
    if name.startswith("flotte_g"):
        return plate(kind, 16, 6.0, i / FLOTTE, scale)
    if name.startswith("flotte_p"):
        return plate(kind, 8, 3.0, i / FLOTTE, scale, small=True, yaw_max=0.5, bob=0.3)
    if name.startswith("brise_g"):
        return shattered(kind, 24, 6.0, i, scale)
    if name.startswith("brise_p"):
        return shattered(kind, 12, 3.0, i, scale, small=True)
    return gust(i, scale) if kind == "ramure" else mark(i, scale)


def build(kind, scale=1):
    wide = 768 if kind == "ramure" else 256
    x = y = high = 0
    rects = {}
    for name, side in frames(kind):
        if x + side > wide or name == "effet0":
            x, y, high = 0, y + high, 0
        rects[name] = [x, y, side, side]
        x, high = x + side, max(high, side)
    out = Image.new("RGBA", (wide * scale, (y + high) * scale), (0, 0, 0, 0))
    for name, (fx, fy, _, _) in rects.items():
        out.paste(image(kind, name, scale), (fx * scale, fy * scale))
    return out, {"texture": "sprites/objects/outremonde_armure_%s.png" % kind, "frames": rects}


def options(what):
    """The command line of the two generators of the vif: the scale, the folder (None: assets/) and --check."""
    ap = argparse.ArgumentParser(description=what)
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes (same tree as assets/)")
    ap.add_argument("--check", action="store_true", help="compare with the files, write nothing")
    a = ap.parse_args()
    if a.check and a.out:
        sys.exit("--check reads assets/: no --out, no --scale with it")
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out and (os.path.realpath(a.out) + os.sep).startswith(os.path.realpath(ASSETS) + os.sep):
        sys.exit("--out must not be under assets/: no xK image in the repository")
    return a


def deliver(img, rel, a, data=None):
    """Writes the sheet (and its frames), or with --check says whether the files are these ones."""
    path = os.path.join(a.out or ASSETS, *rel.split("/"))
    side = os.path.splitext(path)[0] + ".json"
    if a.check:
        try:
            with Image.open(path) as was:
                same = was.size == img.size and was.convert("RGBA").tobytes() == img.tobytes()
            if data is not None:
                with open(side, encoding="utf-8") as f:
                    same = same and json.load(f) == data
        except (OSError, ValueError):
            same = False
        print("  %s: %s" % (rel, "up to date" if same else "DIFFERS from its generator"))
        return same
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path, optimize=True)
    if data is not None and a.scale == 1:  # the xK sheets are read with the x1 frames
        with open(side, "w", encoding="utf-8", newline="\n") as f:
            json.dump(data, f, indent=1)
            f.write("\n")
    print("  %s (%d x %d)" % (path, img.width, img.height))
    return True


def main():
    a = options("Outremonde: the plates of the armours.")
    same = True
    for kind in PLATES:
        img, data = build(kind, a.scale)
        same = deliver(img, data["texture"], a, data) and same
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
