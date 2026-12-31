#!/usr/bin/env python3
"""The pieces of the in-game bar (game/gameplay/HudArt.h): what game/gameplay/Hud.cpp and its neighbours drew with plain
shapes (rounded plates, their rims, the gauges, dots, rings, arcs, lines, fades, the skull of an ambush, the check of a
cleared one, the diamond of a checkpoint) is drawn with these frames. Display only: nothing here reaches the simulation.

* animations/hud_parts.json (ui/hud_parts.png, 64x64 frames, 8 a row). Every frame is WHITE (tinted by the game: its
  luminance in the colour, its coverage in the alpha), drawn with linear filtering. The nine-slice frames (border 16:
  their corners are rounded with a radius of 16 px of the frame, the game scales the border to the radius it wants):
    plaque      a plate of dark glass: faint grain, lit from above (luminance 0.72 to 1)
    reflet      the sheen of its glass: a soft light on its upper half (drawn over the plate, faint)
    bord_1..4   its rim, 1.5 / 2.5 / 4 / 6 px of the frame thick: bevelled (bright above, darker below), a fine
                light line along its middle
    jauge       a gauge's fill: a highlight band near its top, shaded down, fine slanted grooves
    jauge_haut  the same shape, its alpha fading from its top to its bottom (the second colour of a gradient)
    plein       a flat plate (corner radius 16) with a soft edge: the bands of the cinema, a tick, a cover
  The other frames:
    rampe_plein the profile of a gauge across y (no rounded ends), uniform along x: a horizontal gradient's first colour
    rampe       the same, its alpha rising from 0 (left) to 1 (right): its second colour
    pastille    a dot: a shaded sphere with a highlight (radius 30)
    disque      a flat disc with a soft edge (radius 30)
    anneau_1..3 rings at radius 28, 2.5 / 4.5 / 7 px thick, bevelled
    anneau_0    the same, 1.2 px thick
    trait       a line: uniform along x, rows 24-40 (its thickness 16 px), soft across
    degrade     a fade: alpha 1 at its left to 0 at its right, full height
    rayon       a streak of light: alpha rising from 0 (left) to 1 (right), a gaussian across y
    crane       the skull of an ambush: its cranium and jaw shaded, dark rim (luminance 0.55), dark sockets and teeth
    crane_yeux  its two eyes, soft dots in its sockets (drawn over it, in another colour)
    coche       the badge of a cleared ambush: a shaded disc and a dark check mark
    croix       the plus of an empty slot (two bars, round ends)
    losange     the diamond of a checkpoint (shaded, its edge a little darker)
    etincelle   a four-pointed glint
  The badge of a boss (game/gameplay/BossBadge.cpp), every frame drawn at the same size and centre: its unit U (the
  badge's radius) is 25.86 px of the frame, its outer hexagon 1.16 U (30 px):
    badge_hex   the hexagon's rim (tinted with the boss's colour), bevelled, its tips up and down
    badge_fond  its dark heart (radius U)
    sym_crown, sym_skull, sym_flame (and sym_flame_coeur, its lighter heart), sym_snowflake, sym_eye, sym_star:
                the symbols a boss shows on it (their dark holes in the luminance), shaded
  The avatar frames (ui/screens/CosmeticFx.cpp):
    gemme       a cut gem pointing up (its tip at y 4, its back at y 60, 26 px wide at y 36): its upper facets bright,
                its lower ones dark (luminance 0.45), a fine glint
    pointe      a spike pointing up (its tip at y 4, its base from x 20 to 44 at y 60), shaded across
  The arcs, last (21 frames): arcT_S, an arc at radius 26 from angle 0 (+x) clockwise (y down) over S degrees (10, 20,
  30, 45, 60, 75, 90), T its thickness (1: 1.5 px, 2: 3 px, 3: 6 px), its ends round, brighter toward its head.
  The plates of the main menu (ui/widgets/CosmicStyle.cpp), after the arcs, 9-slices of border 16:
    chanfrein        the plate, its top-left and bottom-right corners cut along their 16 px cells' diagonal, lit above
    chanfrein_rampe  the same shape, opaque in its left cells, clear in its right ones, linear between (its gradient)
    chanfrein_bord   its 2 px rim
    losange_plat     a diamond filling the frame (tips at its edges' middles), and losange_bord its 2.3 px rim
    bande            a vertical band, bright in its middle, clear at its sides (the light sweeping a plate)
    etoile           a five-pointed star (tips at radius 30, its hollows at 0.45 of it), shaded, and etoile_bord its
                     2.4 px rim (the rating stars)
  The frame of the extreme difficulty (ui/widgets/ExtremeFrame.cpp):
    flamme           a tongue of fire pointing up (its tip at y 4, its base 40 px wide at y 60), brighter on its axis
  halo               a glow around a box (9-slice of border 16): clear in its middle, fading from the box's edge out
  rai                a ray of light, a wedge from its source (y 60) to the frame's top (64 px wide), fading out
  blason_shield, blason_diamond, blason_hexagon: a clan's emblem shapes (Clans.cpp shapeOutline at radius 30), shaded
  etoile4            a four-pointed star (tips at radius 30 on the axes, hollows at 0.38), shaded (the gifts)
  atmosphere         the rim of light of the online globe (radius 28): clear at 0.94 R, brightest at 1.005 R, clear at 1.075 R

Deterministic (fixed seeds, no clock). Run from the repository root:
    python3 tools/assetgen/hud_parts.py                    # writes assets/ui/hud_parts.png and its animation set
    python3 tools/assetgen/hud_parts.py --check            # the files on disk are this output
    python3 tools/assetgen/hud_parts.py --scale 4 --out D  # the x4 sheet (256x256 frames) into D, for the site
"""
import argparse
import io
import json
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
PNG_REL = "ui/hud_parts.png"
JSON_REL = "animations/hud_parts.json"
F = 64        # a frame, in frame px
COLS = 8
SS = 4        # supersampling (each output pixel averages SS x SS samples)

ORDER = [
    "plaque", "reflet", "bord_1", "bord_2", "bord_3", "bord_4", "jauge", "jauge_haut",
    "plein", "rampe_plein", "rampe", "pastille", "disque", "anneau_1", "anneau_2", "anneau_3",
    "anneau_0", "trait", "degrade", "rayon", "crane", "crane_yeux", "coche",
    "croix", "losange", "etincelle", "badge_hex", "badge_fond", "sym_crown", "sym_skull", "sym_flame",
    "sym_flame_coeur", "sym_snowflake", "sym_eye", "sym_star", "gemme", "pointe",
] + ["arc%d_%d" % (t, span) for t in (1, 2, 3) for span in (10, 20, 30, 45, 60, 75, 90)] + [
    "chanfrein", "chanfrein_rampe", "chanfrein_bord", "losange_plat", "losange_bord", "bande", "etoile", "etoile_bord", "flamme", "halo", "rai", "blason_shield", "blason_diamond", "blason_hexagon", "atmosphere", "etoile4",
]


class Frame:
    """The sample grid of one frame at scale K: x, y in frame px (0..64), pixel centres of the supersampled grid."""

    def __init__(self, k):
        n = F * k * SS
        self.k = k
        self.n = n
        c = (np.arange(n) + 0.5) / (k * SS)
        self.y, self.x = np.meshgrid(c, c, indexing="ij")
        self.px = 1.0 / k  # one output pixel, in frame px

    def down(self, a):
        """Averages SS x SS samples into one output pixel."""
        m = self.n // SS
        return a.reshape(m, SS, m, SS).mean(axis=(1, 3))


def sstep(e0, e1, v):
    t = np.clip((v - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def rrect(fr, x0, y0, x1, y1, r):
    """Signed distance to a rounded rectangle (negative inside)."""
    cx, cy = (x0 + x1) / 2.0, (y0 + y1) / 2.0
    hx, hy = (x1 - x0) / 2.0 - r, (y1 - y0) / 2.0 - r
    qx = np.abs(fr.x - cx) - hx
    qy = np.abs(fr.y - cy) - hy
    out = np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0))
    return out + np.minimum(np.maximum(qx, qy), 0.0) - r


def circle(fr, cx, cy, r):
    return np.hypot(fr.x - cx, fr.y - cy) - r


def segment(fr, ax, ay, bx, by, r):
    """Distance to a segment with round ends of radius r."""
    px, py = fr.x - ax, fr.y - ay
    dx, dy = bx - ax, by - ay
    h = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0.0, 1.0)
    return np.hypot(px - dx * h, py - dy * h) - r


def noise(fr, seed, cell):
    """Smooth value noise (bilinear between random values on a grid of `cell` frame px), deterministic."""
    rng = np.random.default_rng(seed)
    g = int(math.ceil(F / cell)) + 2
    v = rng.random((g, g))
    gx, gy = fr.x / cell, fr.y / cell
    i, j = np.floor(gx).astype(int), np.floor(gy).astype(int)
    fx, fy = gx - i, gy - j
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a, b = v[j % g, i % g], v[j % g, (i + 1) % g]
    c, d = v[(j + 1) % g, i % g], v[(j + 1) % g, (i + 1) % g]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def inside(d):
    """Coverage of a shape from its distance (hard at the supersampled grid: the averaging smooths its edge)."""
    return (d < 0.0).astype(np.float64)


# ============================================================================ the frames: each returns (lum, alpha)
def plaque(fr):
    d = rrect(fr, 0, 0, F, F, 16)
    a = inside(d)
    lit = 1.0 - 0.22 * sstep(0, F, fr.y)            # lit from above
    grain = (noise(fr, 11, 3.0) - 0.5) * 0.08 + (noise(fr, 12, 9.0) - 0.5) * 0.06
    edge = 0.06 * sstep(-6, 0, d)                   # its edge a little lighter (the glass's thickness)
    return np.clip(lit + grain + edge, 0.72, 1.0), a


def reflet(fr):
    d = rrect(fr, 0, 0, F, F, 16)
    a = inside(d) * (1.0 - sstep(4, 34, fr.y)) * sstep(-16, -2, d) * 0.9
    return np.ones_like(a), a


def bord(t):
    def make(fr):
        d = rrect(fr, 0, 0, F, F, 16)
        a = inside(d) * inside(-d - t)              # the band between the edge and t px inside
        mid = np.abs(-d - t * 0.5) / max(t * 0.5, 1e-3)
        bevel = 1.0 - 0.35 * sstep(8, 56, fr.y)     # bright above, darker below
        line = 0.18 * (1.0 - np.clip(mid, 0, 1)) ** 2
        return np.clip(bevel * 0.85 + line, 0, 1), a
    return make


def gauge_profile(y0, y1, v):
    """A gauge's shading across y (v in frame px), from its top y0 to its bottom y1."""
    u = np.clip((v - y0) / (y1 - y0), 0, 1)
    band = np.exp(-((u - 0.24) ** 2) / (2 * 0.09 ** 2))  # the highlight near its top
    return np.clip(0.95 - 0.15 * u + 0.12 * band, 0, 1)


def grooves(fr):
    return 0.025 * np.sin((fr.x + fr.y * 0.8) * 2 * math.pi / 7.0)


def jauge(fr):
    a = inside(rrect(fr, 0, 0, F, F, 16))
    return np.clip(gauge_profile(0, F, fr.y) + grooves(fr), 0, 1), a


def jauge_haut(fr):
    a = inside(rrect(fr, 0, 0, F, F, 16)) * (1.0 - sstep(0, F, fr.y)) ** 1.2
    return np.ones_like(a), a


def plein(fr):
    d = rrect(fr, 0, 0, F, F, 16)
    return np.ones_like(d), inside(d)


def rampe_plein(fr):
    return np.clip(gauge_profile(0, F, fr.y) + grooves(fr), 0, 1), np.ones_like(fr.x)


def rampe(fr):
    lum, _ = rampe_plein(fr)
    return lum, np.clip(fr.x / F, 0, 1)  # linear: the two layers blend as the gradient they replace


def pastille(fr):
    d = circle(fr, 32, 32, 30)
    a = inside(d)
    nx, ny = (fr.x - 32) / 30, (fr.y - 32) / 30
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
    shade = 0.55 + 0.45 * np.clip(-0.35 * nx - 0.55 * ny + 0.75 * nz, 0, 1)
    spec = np.exp(-((fr.x - 23) ** 2 + (fr.y - 20) ** 2) / (2 * 6.0 ** 2)) * 0.45
    return np.clip(shade + spec, 0, 1), a


def disque(fr):
    d = circle(fr, 32, 32, 30)
    return np.ones_like(d), inside(d)


def anneau(t):
    def make(fr):
        d = np.abs(circle(fr, 32, 32, 28)) - t * 0.5
        a = inside(d)
        bevel = 1.0 - 0.30 * sstep(10, 54, fr.y)
        return bevel, a
    return make


def arc(deg, th=6.0):
    def make(fr):
        ang = np.mod(np.arctan2(fr.y - 32, fr.x - 32), 2 * math.pi)
        end = math.radians(deg)
        ring = np.abs(circle(fr, 32, 32, 26)) - th * 0.5
        a = inside(ring) * (ang <= end)
        # its two ends round: discs at both ends
        for e in (0.0, end):
            ex, ey = 32 + 26 * math.cos(e), 32 + 26 * math.sin(e)
            a = np.maximum(a, inside(circle(fr, ex, ey, th * 0.5)))
        lum = 0.88 + 0.12 * np.clip(ang / max(end, 1e-3), 0, 1)  # brighter toward its head
        return lum, a
    return make


def trait(fr):
    a = 1.0 - sstep(6.5, 8.0, np.abs(fr.y - 32))
    return np.ones_like(a), a


def degrade(fr):
    a = 1.0 - sstep(0, F, fr.x)
    return np.ones_like(a), a


def rayon(fr):
    a = sstep(0, F, fr.x) * np.exp(-((fr.y - 32) ** 2) / (2 * 7.0 ** 2))
    return np.ones_like(a), a


def skull_shapes(fr):
    head = circle(fr, 32, 27, 21)
    jaw = rrect(fr, 19, 33, 45, 51, 5)
    body = np.minimum(head, jaw)
    eyes = np.minimum(circle(fr, 24.5, 28, 5.4), circle(fr, 39.5, 28, 5.4))
    nose = np.maximum(np.maximum(np.abs(fr.x - 32) - (fr.y - 34.5) * 0.45, fr.y - 41.0), 34.5 - fr.y)  # a small triangle
    teeth = np.full_like(fr.x, 1e9)
    for tx in (26.0, 32.0, 38.0):
        teeth = np.minimum(teeth, rrect(fr, tx - 1.1, 44.5, tx + 1.1, 52, 1.0))
    return body, eyes, nose, teeth


def crane(fr):
    body, eyes, nose, teeth = skull_shapes(fr)
    a = inside(body)
    rim = sstep(-3.2, -2.2, body)                   # its rim dark (the colour of the ambush when tinted)
    lit = 1.0 - 0.18 * sstep(8, 52, fr.y) + 0.06 * np.exp(-((fr.x - 26) ** 2 + (fr.y - 16) ** 2) / 60.0)
    lum = lit * (1.0 - 0.45 * rim)
    holes = np.maximum(np.maximum(inside(eyes), inside(nose)), inside(teeth))
    lum = lum * (1.0 - 0.94 * holes)
    return np.clip(lum, 0, 1), a


def crane_yeux(fr):
    d = np.minimum(circle(fr, 24.5, 28, 2.6), circle(fr, 39.5, 28, 2.6))
    glow = np.exp(-np.clip(d, 0, None) ** 2 / 4.0)
    return np.ones_like(d), np.clip(np.maximum(inside(d), glow * 0.6), 0, 1)


def coche(fr):
    lum, a = pastille(fr)
    mark = np.minimum(segment(fr, 18, 33, 28, 43, 4.2), segment(fr, 28, 43, 46, 21, 4.2))
    lum = lum * (1.0 - 0.9 * inside(mark))
    return lum, a


def croix(fr):
    d = np.minimum(segment(fr, 32, 10, 32, 54, 5), segment(fr, 10, 32, 54, 32, 5))
    return np.ones_like(d), inside(d)


def losange(fr):
    d = (np.abs(fr.x - 32) + np.abs(fr.y - 32)) / math.sqrt(2) - 29 / math.sqrt(2) * 1.0
    a = inside(d)
    lit = 1.0 - 0.25 * sstep(6, 58, fr.y)
    edge = sstep(-3.0, -1.2, d)
    return np.clip(lit * (1 - 0.25 * edge), 0, 1), a


def etincelle(fr):
    dx, dy = np.abs(fr.x - 32), np.abs(fr.y - 32)
    star = np.exp(-(dx * dy) / 10.0) * np.exp(-np.hypot(dx, dy) / 14.0)
    core = np.exp(-(dx * dx + dy * dy) / 30.0)
    return np.ones_like(dx), np.clip(star + core, 0, 1)


U = 30.0 / 1.16  # the badge's unit (its radius)


def hexagon(fr, rad):
    """Distance (about) to a hexagon of circumradius rad centred in the frame, its tips up and down."""
    x, y = np.abs(fr.x - 32), np.abs(fr.y - 32)
    apothem = rad * math.sqrt(3) / 2
    return np.maximum(x - apothem, x * 0.5 + y * math.sqrt(3) / 2 - apothem)


def badge_hex(fr):
    d = hexagon(fr, 30)
    a = inside(d)
    lit = 1.0 - 0.32 * sstep(4, 60, fr.y)
    edge = 0.12 * (1.0 - sstep(-2.5, -0.5, d))  # a fine dark line at its very edge
    return np.clip(lit - 0.12 + edge, 0, 1), a


def badge_fond(fr):
    d = hexagon(fr, U)
    lum = 1.0 - 0.10 * sstep(10, 56, fr.y) + (noise(fr, 21, 4.0) - 0.5) * 0.06
    return np.clip(lum, 0, 1), inside(d)


def symbol_shade(fr):
    return np.clip(1.0 - 0.22 * sstep(10, 54, fr.y), 0, 1)


def triangle(fr, p0, p1, p2):
    """Distance (signed, about) to a triangle: the largest of its three half-planes."""
    pts = [p0, p1, p2]
    cx = sum(p[0] for p in pts) / 3
    cy = sum(p[1] for p in pts) / 3
    d = np.full_like(fr.x, -1e9)
    for i in range(3):
        ax, ay = pts[i]
        bx, by = pts[(i + 1) % 3]
        nx, ny = by - ay, -(bx - ax)
        ln = math.hypot(nx, ny)
        nx, ny = nx / ln, ny / ln
        if (cx - ax) * nx + (cy - ay) * ny > 0:
            nx, ny = -nx, -ny
        d = np.maximum(d, (fr.x - ax) * nx + (fr.y - ay) * ny)
    return d


def sym_crown(fr):
    s, c = U, 32.0
    cw, ch, bh = 1.2 * s, 0.62 * s, 0.24 * s
    bx, by = c - cw * 0.5, c + ch * 0.55
    d = rrect(fr, bx, by - bh, bx + cw, by, 1.0)
    for x0, xt, x1, top in ((0.0, 0.17, 0.36, ch), (0.32, 0.5, 0.68, ch + 0.2 * s), (0.64, 0.83, 1.0, ch)):
        d = np.minimum(d, triangle(fr, (bx + cw * x0, by - bh + 0.5), (bx + cw * xt, by - top), (bx + cw * x1, by - bh + 0.5)))
    lum = symbol_shade(fr)
    gems = np.minimum(np.minimum(circle(fr, bx + cw * 0.2, by - bh * 0.5, 1.6), circle(fr, c, by - bh * 0.5, 1.9)),
                      circle(fr, bx + cw * 0.8, by - bh * 0.5, 1.6))
    lum = lum * (1.0 - 0.55 * inside(gems))
    return lum, inside(d)


def sym_skull(fr):
    s, c = U, 32.0
    hcy = c - 0.18 * s
    d = np.minimum(circle(fr, c, hcy, 0.62 * s), rrect(fr, c - 0.4 * s, c + 0.18 * s, c + 0.4 * s, c + 0.6 * s, 2.0))
    holes = np.minimum(circle(fr, c - 0.24 * s, hcy + 0.06 * s, 0.19 * s), circle(fr, c + 0.24 * s, hcy + 0.06 * s, 0.19 * s))
    holes = np.minimum(holes, triangle(fr, (c, c + 0.02 * s), (c - 0.09 * s, c + 0.2 * s), (c + 0.09 * s, c + 0.2 * s)))
    for t in (-1, 0, 1):
        holes = np.minimum(holes, rrect(fr, c + t * 0.18 * s - 0.03 * s, c + 0.34 * s, c + t * 0.18 * s + 0.03 * s, c + 0.6 * s + 1, 0.4))
    lum = symbol_shade(fr) * (1.0 - 0.92 * inside(holes))
    return lum, inside(d)


def flame_shape(fr, c, s, w, top):
    body = circle(fr, c, c + 0.2 * s, w * s)
    tip = triangle(fr, (c - (w + 0.02) * s, c + 0.2 * s), (c + (w + 0.02) * s, c + 0.2 * s), (c + 0.05 * s, c - top * s))
    return np.minimum(body, tip)


def sym_flame(fr):
    s, c = U, 32.0
    d = flame_shape(fr, c, s, 0.48, 0.75)
    for sg in (-1, 1):  # two tongues licking up its sides
        d = np.minimum(d, triangle(fr, (c + sg * 0.18 * s, c + 0.1 * s), (c + sg * 0.5 * s, c + 0.25 * s), (c + sg * 0.42 * s, c - 0.38 * s)))
    lick = 0.06 * np.sin(fr.y * 0.6 + fr.x * 0.2)
    return np.clip(symbol_shade(fr) + lick, 0, 1), inside(d)


def sym_flame_coeur(fr):
    s, c = U, 32.0
    d = np.minimum(circle(fr, c, c + 0.28 * s, 0.2 * s), triangle(fr, (c - 0.22 * s, c + 0.45 * s), (c + 0.22 * s, c + 0.45 * s), (c - 0.02 * s, c - 0.25 * s)))
    return np.ones_like(d), inside(d)


def sym_snowflake(fr):
    s, c = U, 32.0
    d = circle(fr, c, c, 0.14 * s)
    for k in range(3):
        a = math.pi / 3 * k + math.pi / 2
        dx, dy = math.cos(a), math.sin(a)
        d = np.minimum(d, segment(fr, c - dx * 0.7 * s, c - dy * 0.7 * s, c + dx * 0.7 * s, c + dy * 0.7 * s, 0.065 * s))
        for sg in (-1, 1):
            bx, by = c + dx * 0.42 * s * sg, c + dy * 0.42 * s * sg
            nx, ny = -dy, dx
            for side in (1, -1):
                ex = bx + (dx * sg + nx * side) * 0.2 * s
                ey = by + (dy * sg + ny * side) * 0.2 * s
                d = np.minimum(d, segment(fr, bx, by, ex, ey, 0.045 * s))
    return symbol_shade(fr), inside(d)


def sym_eye(fr):
    s, c = U, 32.0
    # the lens: between two arcs, 0.72 s wide, 0.36 s high (an ellipse is near enough at this size)
    d = np.hypot((fr.x - c) / (0.72 * s), (fr.y - c) / (0.36 * s)) - 1.0
    d = d * 0.36 * s
    iris = circle(fr, c, c, 0.3 * s)
    pupil = circle(fr, c, c, 0.14 * s)
    lum = symbol_shade(fr) * (1.0 - 0.92 * inside(iris) * (1.0 - inside(pupil)))
    return lum, inside(d)


def sym_star(fr):
    s, c = U, 32.0
    pts = []
    for k in range(10):
        a = -math.pi / 2 + math.pi / 5 * k
        rr = (0.78 if k % 2 == 0 else 0.34) * s
        pts.append((c + math.cos(a) * rr, c + math.sin(a) * rr))
    d = np.full_like(fr.x, 1e9)
    for k in range(0, 10, 2):
        d = np.minimum(d, triangle(fr, (c, c), pts[k], pts[(k + 1) % 10]))
        d = np.minimum(d, triangle(fr, (c, c), pts[k], pts[(k + 9) % 10]))
    return symbol_shade(fr), inside(d)


def gemme(fr):
    d = np.maximum(triangle(fr, (32, 4), (19, 36), (45, 36)), -1e9)
    d = np.minimum(d, triangle(fr, (19, 36), (45, 36), (32, 60)))
    lower = fr.y > 36
    lum = np.where(lower, 0.45 + 0.1 * (fr.x > 32), 0.88 + 0.12 * (fr.x < 32))
    glint = np.exp(-((fr.x - 27) ** 2 + (fr.y - 22) ** 2) / 6.0) * 0.5
    return np.clip(lum + glint, 0, 1), inside(d)


def pointe(fr):
    d = triangle(fr, (32, 4), (20, 60), (44, 60))
    lum = 0.7 + 0.3 * np.clip((40 - fr.x) / 16, 0, 1)
    return np.clip(lum, 0, 1), inside(d)


def chamfer(fr):
    """Signed distance (about) to the menu plate: the frame with its top-left and bottom-right corners cut along the
    diagonal of the 16 px corner cells (a 9-slice of border 16 keeps the cut at 45 degrees at any size)."""
    box = np.maximum(np.maximum(-fr.x, fr.x - F), np.maximum(-fr.y, fr.y - F))
    tl = (16.0 - (fr.x + fr.y)) / math.sqrt(2)
    br = (16.0 - ((F - fr.x) + (F - fr.y))) / math.sqrt(2)
    return np.maximum(box, np.maximum(tl, br))


def chanfrein(fr):
    lum = 1.0 - 0.12 * sstep(0, F, fr.y) + (noise(fr, 21, 5.0) - 0.5) * 0.03
    return np.clip(lum, 0, 1), inside(chamfer(fr))


def chanfrein_rampe(fr):
    # Opaque in the left cells, clear in the right ones, linear across the middle column (which the 9-slice stretches):
    # over a plate tinted with the right colour, the left colour fades into it from left to right.
    ramp = np.clip((48.0 - fr.x) / 32.0, 0.0, 1.0)
    return np.ones_like(ramp), inside(chamfer(fr)) * ramp


def chanfrein_bord(fr):
    d = chamfer(fr)
    lum = 1.0 - 0.25 * sstep(8, 56, fr.y)
    return lum, inside(d) * inside(-d - 2.0)


def diamond(fr):
    return (np.abs(fr.x - 32) + np.abs(fr.y - 32) - 32.0) / math.sqrt(2)


def losange_plat(fr):
    return 1.0 - 0.1 * sstep(0, F, fr.y), inside(diamond(fr))


def losange_bord(fr):
    d = diamond(fr)
    return 1.0 - 0.25 * sstep(8, 56, fr.y), inside(d) * inside(-d - 2.3)


def bande(fr):
    a = np.clip(1.0 - np.abs(fr.x - 32) / 32.0, 0, 1)
    return np.ones_like(a), a


def polygon(fr, pts):
    """Exact signed distance to a simple polygon (concave allowed): the nearest edge, negative inside (even-odd)."""
    d = np.full_like(fr.x, 1e9)
    sign = np.ones_like(fr.x)
    n = len(pts)
    for i in range(n):
        ax, ay = pts[i]
        bx, by = pts[(i + 1) % n]
        ex, ey = bx - ax, by - ay
        wx, wy = fr.x - ax, fr.y - ay
        h = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0.0, 1.0)
        d = np.minimum(d, np.hypot(wx - ex * h, wy - ey * h))
        c1 = fr.y >= ay
        c2 = fr.y < by
        c3 = ex * wy > ey * wx
        flip = (c1 & c2 & c3) | (~c1 & ~c2 & ~c3)
        sign = np.where(flip, -sign, sign)
    return sign * d


def star_points(r):
    return [(32 + math.cos(-math.pi / 2 + i * math.pi / 5) * (r if i % 2 == 0 else r * 0.45),
             32 + math.sin(-math.pi / 2 + i * math.pi / 5) * (r if i % 2 == 0 else r * 0.45)) for i in range(10)]


def etoile(fr):
    lum = 1.0 - 0.2 * sstep(6, 58, fr.y)
    return lum, inside(polygon(fr, star_points(30)))


def etoile_bord(fr):
    d = polygon(fr, star_points(30))
    return 1.0 - 0.2 * sstep(6, 58, fr.y), inside(d) * inside(-d - 2.4)


def flamme(fr):
    """A tongue of fire pointing up: its tip at y 4, its base 40 px wide at y 60 (rounded), its sides swelling then
    narrowing, brighter along its axis and toward its base, a soft edge."""
    s = np.clip((fr.y - 4.0) / 56.0, 0.0, 1.0)                  # 0 at the tip, 1 at the base
    hw = 20.0 * np.sin(np.clip(s, 0, 1) * math.pi * 0.5) ** 0.8  # half width
    hw = hw * (1.0 + 0.08 * np.sin(s * math.pi * 3.0 + 0.6))     # a ripple along its sides
    dx = np.abs(fr.x - 32.0)
    d = np.where(fr.y < 60, dx - hw, np.hypot(dx * 1.0, (fr.y - 60.0) * 2.5) - 20.0)
    d = np.maximum(d, 4.0 - fr.y)
    a = (1.0 - sstep(-1.5, 0.5, d)) * (1.0 - 0.7 * sstep(52.0, 64.0, fr.y)) * (0.55 + 0.45 * sstep(4.0, 26.0, fr.y))
    axis = np.exp(-(dx / np.maximum(hw, 1.0)) ** 2 * 2.2)
    lum = 0.55 + 0.45 * axis * (0.35 + 0.65 * s) + (noise(fr, 31, 4.0) - 0.5) * 0.08
    return np.clip(lum, 0, 1), a


def halo(fr):
    """A glow around a box: a 9-slice of border 16 whose middle is clear; from the box's edge (the middle cell's
    border) it fades out to the frame's edge."""
    qx = np.maximum(np.abs(fr.x - 32.0) - 16.0, 0.0)
    qy = np.maximum(np.abs(fr.y - 32.0) - 16.0, 0.0)
    d = np.hypot(qx, qy)
    inside_box = (np.abs(fr.x - 32.0) < 16.0) & (np.abs(fr.y - 32.0) < 16.0)
    a = np.where(inside_box, 0.0, np.clip(1.0 - d / 16.0, 0.0, 1.0) ** 1.6)
    return np.ones_like(a), a


def rai(fr):
    """A ray of light: a wedge from its source (y 60, narrow) widening to the frame's top (64 px wide), opaque at its
    source and fading out to its end, its sides soft."""
    s = np.clip((60.0 - fr.y) / 56.0, 0.0, 1.0)          # 0 at the source, 1 at the end
    hw = 1.0 + 31.0 * s
    side = 1.0 - sstep(0.55, 1.0, np.abs(fr.x - 32.0) / hw)
    a = side * (1.0 - s) ** 1.3 * (fr.y <= 61.0)
    return np.ones_like(a), a


def blason(points):
    """A clan's emblem shape (game/online/Clans.cpp shapeOutline at radius 30 about the frame's centre), shaded."""
    pts = [(32 + x * 30, 32 + y * 30) for x, y in points]

    def make(fr):
        d = polygon(fr, pts)
        lum = 1.0 - 0.22 * sstep(4, 60, fr.y) - 0.1 * sstep(-3.0, 0.0, d)
        return np.clip(lum, 0, 1), inside(d)
    return make


BLASON_SHIELD = [(-0.8, -0.85), (0.8, -0.85), (0.8, 0.1), (0.0, 0.95), (-0.8, 0.1)]
BLASON_DIAMOND = [(0.0, -1.0), (0.72, 0.0), (0.0, 1.0), (-0.72, 0.0)]
BLASON_HEXAGON = [(math.cos(-math.pi / 2 + i * math.pi / 3), math.sin(-math.pi / 2 + i * math.pi / 3)) for i in range(6)]


def atmosphere(fr):
    """The rim of light of a globe of radius 28 (the frame's 64 px for 2.29 radii): clear at 0.94 of its radius,
    brightest at 1.005, clear again at 1.075."""
    rr = np.hypot(fr.x - 32.0, fr.y - 32.0) / 28.0
    up = np.clip((rr - 0.94) / (1.005 - 0.94), 0.0, 1.0)
    down = np.clip((1.075 - rr) / (1.075 - 1.005), 0.0, 1.0)
    a = np.where(rr < 1.005, up, down)
    return np.ones_like(a), a


def etoile4(fr):
    """A four-pointed star (tips at radius 30 on the axes, its hollows at 0.38 of it), shaded."""
    pts = [(32 + math.cos(i * math.pi / 4) * (30 if i % 2 == 0 else 30 * 0.38),
            32 + math.sin(i * math.pi / 4) * (30 if i % 2 == 0 else 30 * 0.38)) for i in range(8)]
    lum = 1.0 - 0.2 * sstep(6, 58, fr.y)
    return lum, inside(polygon(fr, pts))


MAKERS = {
    "plaque": plaque, "reflet": reflet, "bord_1": bord(1.5), "bord_2": bord(2.5), "bord_3": bord(4.0), "bord_4": bord(6.0),
    "jauge": jauge, "jauge_haut": jauge_haut, "plein": plein, "rampe_plein": rampe_plein, "rampe": rampe,
    "pastille": pastille, "disque": disque, "anneau_1": anneau(2.5), "anneau_2": anneau(4.5), "anneau_3": anneau(7.0),
    "anneau_0": anneau(1.2), "trait": trait, "degrade": degrade, "rayon": rayon, "crane": crane,
    "crane_yeux": crane_yeux, "coche": coche, "croix": croix, "losange": losange, "etincelle": etincelle,
    "badge_hex": badge_hex, "badge_fond": badge_fond, "sym_crown": sym_crown, "sym_skull": sym_skull, "sym_flame": sym_flame,
    "sym_flame_coeur": sym_flame_coeur, "sym_snowflake": sym_snowflake, "sym_eye": sym_eye, "sym_star": sym_star,
    "gemme": gemme, "pointe": pointe,
}
for _t, _th in ((1, 1.5), (2, 3.0), (3, 6.0)):
    for _span in (10, 20, 30, 45, 60, 75, 90):
        MAKERS["arc%d_%d" % (_t, _span)] = arc(_span, _th)
MAKERS.update({"chanfrein": chanfrein, "chanfrein_rampe": chanfrein_rampe, "chanfrein_bord": chanfrein_bord,
               "losange_plat": losange_plat, "losange_bord": losange_bord, "bande": bande, "etoile": etoile,
               "etoile_bord": etoile_bord, "flamme": flamme, "halo": halo, "rai": rai, "blason_shield": blason(BLASON_SHIELD),
               "blason_diamond": blason(BLASON_DIAMOND), "blason_hexagon": blason(BLASON_HEXAGON),
               "atmosphere": atmosphere, "etoile4": etoile4})
assert list(MAKERS) == ORDER


def render(k):
    rows = (len(ORDER) + COLS - 1) // COLS
    out = np.zeros((rows * F * k, COLS * F * k, 4), dtype=np.uint8)
    fr = Frame(k)
    for i, name in enumerate(ORDER):
        lum, a = MAKERS[name](fr)
        lum = np.broadcast_to(lum, a.shape)
        # premultiplied average, then back: the colour of an edge pixel stays its shape's colour
        al = fr.down(a)
        lm = fr.down(lum * a) / np.maximum(al, 1e-6)
        lm = np.where(al > 1e-6, lm, 1.0)
        c, r = i % COLS, i // COLS
        y0, x0 = r * F * k, c * F * k
        v = np.clip(np.round(lm * 255), 0, 255).astype(np.uint8)
        out[y0:y0 + F * k, x0:x0 + F * k, 0] = v
        out[y0:y0 + F * k, x0:x0 + F * k, 1] = v
        out[y0:y0 + F * k, x0:x0 + F * k, 2] = v
        out[y0:y0 + F * k, x0:x0 + F * k, 3] = np.clip(np.round(al * 255), 0, 255).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def animation_json():
    clips = {}
    for i, name in enumerate(ORDER):
        clip = {"row": i // COLS, "count": 1, "fps": 1, "loop": True}
        if i % COLS:
            clip = {"row": i // COLS, "count": 1, "start": i % COLS, "fps": 1, "loop": True}
        clips[name] = clip
    body = ",\n".join('    "%s": %s' % (n, json.dumps(c, separators=(", ", ": "))) for n, c in clips.items())
    return ('{\n  "texture": "%s",\n  "frameWidth": %d,\n  "frameHeight": %d,\n  "pivot": [%d, %d],\n  "clips": {\n%s\n  }\n}\n'
            % (PNG_REL, F, F, F // 2, F // 2, body))


def png_bytes(img):
    b = io.BytesIO()
    img.save(b, "PNG", optimize=True)
    return b.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1)
    ap.add_argument("--out")
    a = ap.parse_args()
    png_path = os.path.join(ROOT, "assets", PNG_REL)
    json_path = os.path.join(ROOT, "assets", JSON_REL)
    if a.scale != 1 or a.out:
        if not a.out:
            ap.error("--scale needs --out")
        os.makedirs(a.out, exist_ok=True)
        render(a.scale).save(os.path.join(a.out, "hud_parts.png"))
        return 0
    img = render(1)
    if a.check:
        ok = os.path.exists(png_path) and os.path.exists(json_path)
        if ok:
            disk = np.asarray(Image.open(png_path).convert("RGBA"))
            ok = disk.shape == np.asarray(img).shape and np.array_equal(disk, np.asarray(img))
            ok = ok and open(json_path, encoding="utf-8").read() == animation_json()
        print("hud_parts: à jour" if ok else "hud_parts: PAS à jour (relancer tools/assetgen/hud_parts.py)")
        return 0 if ok else 1
    os.makedirs(os.path.dirname(png_path), exist_ok=True)
    with open(png_path, "wb") as f:
        f.write(png_bytes(img))
    with open(json_path, "w", encoding="utf-8") as f:
        f.write(animation_json())
    print("écrit", PNG_REL, JSON_REL)
    return 0


if __name__ == "__main__":
    sys.exit(main())
