#!/usr/bin/env python3
"""2.128: the marks of the bosses' attacks drawn as textures (no raw rectangle, line or circle).

The campaign bosses and the guardians announced their blows with plain shapes (bars, lines,
discs); they are drawn with these sheets (game/gameplay/AttackFx.h), every one tinted by the
game with the colour of the boss's phase:

  sprites/projectiles/attack_soft.png   64x64 frames, pivot [32, 32], WHITE (tinted by the game) and
      drawn with linear filtering (soft edges, gradients):
        puff 4        billowing puffs of smoke (lit from the top left): clouds of fire, ink, ash,
                      steam, dust
        wisp 4        a wavering streak of wind, bright at its head (+x)
        halo 4        a ring of light (radius 22 of 32), thinner to thicker (frames 0-3)
        mark 4        ground marks, drawn squashed: a target circle, a soft shadow, a scorch, a
                      sigil with eight ticks
        streak 1      a soft line (bright core, glow), its ends tapered (drawn in three pieces:
                      caps of 16 px, the middle stretched)
        beam 4        a column of light tiled along y (streaks of light running down it)
        chevron 2     an arrow head pointing +x: a glowing stroke, a solid head
        dash 1        a soft pill (dotted lines are rows of them)
        spark 4       a four-pointed glint
        crack 4       a glowing crack across the frame (ends at mid-height: they chain along x)
        reticle 2     a reticle following (gaps, ticks), a reticle locked (cross, centre dot)
        swirl 1       three arms of a vortex
        glyph 4       four runes of soul fire (the Liche)
        runecircle 1  a circle of runes (drawn squashed on the ground)
        flake 4       flakes of ash
        fog 1         the veil beyond its square (even: its texture is the veil's edge)
        veil 1        a veil clear in its middle (ratio 0.29), thick at its edge
        trail 1       a wake: bright at its head (+x), fading toward its tail
        lane 1        a lane tiled along x: bright edges, a faint hatched inside
        pool 2        a pool (seen from above, drawn squashed): its rim, its glints
        shield 1      a 36 degree piece of a guard (radius 26 of 32), hexagonal shimmer
        arc 1         a 15 degree piece of a ring (radius 26 of 32): progress rings

  sprites/projectiles/attack_fx.png     16x16 pixel art, pivot [8, 8]:
        stripes 1     hazard stripes (rows 0-5), tiled along x
        digits 11     0-9 and + (3x5, white, a dark outline: rows 4-10, columns 5-9), tinted
        plate 1, chip 3, dent 2   a plate of armour, its pieces, its cracks
        bone 2, skull 1, rib 1    the bones of the Liche's walls
        tentacle 2, tentacle_tip 1  the Kraken's tentacles: a section of the tube (tiled), a sucker, its tip

  sprites/projectiles/attack_fx32.png   32x32 pixel art, pivot [16, 16]:
        rock 4, rock_rune 4   a boulder falling from the roof (four turns), its rune (white, tinted)
        missile 4             the Titan's missile falling (nose at +x), its flame flickering
        pebble 4              rune pebbles circling a dizzy golem

  sprites/projectiles/titan_press.png   16x22, pivot [8, 22]: head_l, head_m (tiled), head_r, rod (tiled)

  sprites/projectiles/quake_spike.png   32x64, pivot [16, 64]: spike 3, spike_vein 3 (white, tinted)

Deterministic (fixed seeds).  Run from the repository root:
    python3 tools/assetgen/characters/generate.py attack_fx
    python3 tools/assetgen/characters/attack_fx.py --check
`--check` renders every sheet twice (the same bytes) and compares them with the files on disk.
"""
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

from common.palette import hex_rgba  # noqa: E402
from raster import Canvas, Mat  # noqa: E402
from sheet import ASSETS, Sheet  # noqa: E402

Hx = hex_rgba
TAU = 2 * math.pi
S = 64  # soft frames


# ============================================================================ soft helpers
def grid(w=S, h=S):
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float64)
    return xs + 0.5, ys + 0.5


def gauss(d, s):
    return np.exp(-(d * d) / (2.0 * s * s))


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def soft(alpha, lum=None):
    """A white (tintable) frame: luminance in the colour, coverage in the alpha."""
    a = np.clip(alpha, 0.0, 1.0)
    l_ = np.ones_like(a) if lum is None else np.clip(lum, 0.0, 1.0)
    out = np.zeros(a.shape + (4,), np.uint8)
    v = np.round(l_ * 255.0).astype(np.uint8)
    out[..., 0] = v
    out[..., 1] = v
    out[..., 2] = v
    out[..., 3] = np.round(a * 255.0).astype(np.uint8)
    out[out[..., 3] == 0] = 0
    return out


def value_noise(w, h, cx, cy, seed, wrap=True):
    """Smooth value noise, `cx` x `cy` cells over the frame (periodic when `wrap`)."""
    rng = np.random.default_rng(seed)
    g = rng.random((cy + 1, cx + 1))
    if wrap:
        g[-1, :] = g[0, :]
        g[:, -1] = g[:, 0]
    xs = (np.arange(w) + 0.5) * cx / w
    ys = (np.arange(h) + 0.5) * cy / h
    x0 = np.floor(xs).astype(int)
    y0 = np.floor(ys).astype(int)
    fx = xs - x0
    fy = ys - y0
    sx = fx * fx * (3 - 2 * fx)
    sy = fy * fy * (3 - 2 * fy)
    a = g[np.ix_(y0, x0)]
    b = g[np.ix_(y0, x0 + 1)]
    c = g[np.ix_(y0 + 1, x0)]
    d = g[np.ix_(y0 + 1, x0 + 1)]
    top = a + (b - a) * sx[None, :]
    bot = c + (d - c) * sx[None, :]
    return top + (bot - top) * sy[:, None]


def fbm(w, h, seed, base=4, octaves=4, wrap=True, ratio=1):
    out = np.zeros((h, w))
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        c = base * (2 ** o)
        out += amp * value_noise(w, h, c * ratio, c, seed + o * 17, wrap)
        tot += amp
        amp *= 0.5
    return out / tot


def seg_dist(x, y, a, b):
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    ll = dx * dx + dy * dy
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / max(ll, 1e-9), 0.0, 1.0)
    return np.hypot(x - (ax + t * dx), y - (ay + t * dy))


def poly_dist(x, y, pts):
    d = np.full(x.shape, 1e9)
    for i in range(len(pts) - 1):
        d = np.minimum(d, seg_dist(x, y, pts[i], pts[i + 1]))
    return d


def glow_stroke(d, core=1.0, halo=4.0, k_core=1.0, k_halo=0.5):
    return np.clip(k_core * gauss(d, core) + k_halo * gauss(d, halo), 0.0, 1.0)


def edge_window(x, y, margin=3.0, w=S, h=S):
    """1 inside, 0 at the frame's border (nothing cut by the frame)."""
    m = smoothstep(0.0, margin, x) * smoothstep(0.0, margin, w - x) * smoothstep(0.0, margin, y) * smoothstep(0.0, margin, h - y)
    return m


# ============================================================================ soft frames
def puffs():
    out = []
    x, y = grid()
    for k in range(4):
        rng = np.random.default_rng(101 + k)
        dens = np.zeros_like(x)
        lit = np.zeros_like(x)
        blobs = [(32.0, 34.0, 13.0)]
        for _ in range(6):
            ang = rng.random() * TAU
            r = 6.0 + rng.random() * 9.0
            blobs.append((32.0 + math.cos(ang) * r * 1.15, 34.0 + math.sin(ang) * r * 0.85, 7.0 + rng.random() * 5.0))
        for bx, by, br in blobs:
            dens += gauss(np.hypot(x - bx, y - by), br * 0.62)
            lit += gauss(np.hypot(x - bx + 3.0, y - by + 3.5), br * 0.62)
        n = fbm(S, S, 300 + k, base=3, octaves=3)
        a = smoothstep(0.22, 0.95, dens * (0.82 + 0.36 * n)) * edge_window(x, y, 6.0)
        lum = 0.52 + 0.55 * np.clip(lit - dens * 0.7, 0.0, 1.0) + 0.12 * (n - 0.5)
        out.append(soft(a, np.clip(lum, 0.45, 1.0)))
    return out


def wisps():
    out = []
    x, y = grid()
    for k in range(4):
        ph = k * TAU / 4.0
        cy = 32.0 + 2.6 * np.sin(ph + x * 0.16)
        u = np.clip((x - 4.0) / 56.0, 0.0, 1.0)
        width = 1.1 + 1.6 * u
        along = u ** 1.4 * smoothstep(64.0, 56.0, x) * smoothstep(2.0, 8.0, x)
        a = (gauss(y - cy, width) * 0.95 + gauss(y - cy, width * 3.0) * 0.35) * along
        out.append(soft(a))
    return out


HALO_R = 22.0
HALO_SIGMA = [1.0, 2.0, 3.2, 4.8]


def halos():
    out = []
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0)
    win = smoothstep(32.0, 28.5, d)
    for s in HALO_SIGMA:
        a = (0.65 * gauss(d - HALO_R, s) + 0.55 * gauss(d - HALO_R, max(0.7, s * 0.35))) * win
        out.append(soft(a))
    return out


def marks():
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0)
    ang = np.arctan2(y - 32.0, x - 32.0)
    win = smoothstep(32.0, 29.0, d)
    # 0: a target circle: a bright rim, an inner ring, a faint fill, a dot.
    a0 = 0.95 * gauss(d - 26.0, 1.5) + 0.55 * gauss(d - 15.0, 1.0) + 0.22 * smoothstep(27.0, 20.0, d) + 0.8 * gauss(d, 2.2)
    a0 += 0.3 * gauss(d - 26.0, 4.0)
    # 1: a soft shadow (drawn dark, alpha blended).
    a1 = smoothstep(31.0, 8.0, d) ** 1.2
    # 2: a scorch: a disc of uneven glow, darker at its heart.
    n = fbm(S, S, 41, base=4, octaves=3)
    a2 = smoothstep(31.0, 12.0, d * (0.85 + 0.3 * n)) * (0.55 + 0.45 * n)
    l2 = 0.7 + 0.3 * smoothstep(6.0, 24.0, d)
    # 3: a sigil: two rings and eight ticks pointing in.
    ticks = gauss(np.sin(ang * 4.0), 0.12) * smoothstep(18.0, 20.0, d) * smoothstep(27.0, 25.0, d)
    a3 = 0.95 * gauss(d - 27.0, 1.2) + 0.6 * gauss(d - 19.0, 0.9) + 0.9 * ticks + 0.18 * smoothstep(28.0, 22.0, d) + 0.35 * gauss(d - 27.0, 3.5)
    return [soft(a0 * win), soft(a1 * win), soft(a2 * win, l2), soft(a3 * win)]


def streak():
    """Its bright core is about a sixth of the frame's height, its glow fills it."""
    x, y = grid()
    dy = y - 32.0
    a = 0.45 * gauss(dy, 9.0) + 0.85 * gauss(dy, 3.6)
    a *= smoothstep(0.0, 14.0, x) * smoothstep(64.0, 50.0, x) * smoothstep(32.0, 27.0, np.abs(dy))
    lum = 0.8 + 0.2 * gauss(dy, 3.0)
    return [soft(a, lum)]


def beams():
    out = []
    x, y = grid()
    dx = x - 32.0
    body = gauss(dx, 11.0) * smoothstep(31.5, 24.0, np.abs(dx))
    core = gauss(dx, 3.6)
    for k in range(4):
        # vertical streaks, periodic along y; the frames run them down (one quarter each)
        n = value_noise(S, S, 16, 2, 500, wrap=True)
        n = np.roll(n, k * 16, axis=0)
        n2 = np.roll(value_noise(S, S, 24, 4, 501, wrap=True), k * 8, axis=0)
        a = body * (0.42 + 0.33 * n + 0.15 * n2) + 0.75 * core
        lum = 0.78 + 0.22 * core
        out.append(soft(a, lum))
    return out


def chevrons():
    x, y = grid()
    arms = [(20.0, 12.0), (44.0, 32.0), (20.0, 52.0)]
    d = poly_dist(x, y, arms)
    a0 = glow_stroke(d, 2.0, 6.0, 1.0, 0.45) * edge_window(x, y, 3.0)
    # a solid head: the triangle filled, a brighter edge
    head = [(16.0, 10.0), (48.0, 32.0), (16.0, 54.0), (24.0, 32.0)]
    inside = np.zeros_like(x, dtype=bool)
    n = len(head)
    for i in range(n):
        x0, y0 = head[i]
        x1, y1 = head[(i + 1) % n]
        if y0 == y1:
            continue
        cond = (y0 > y) != (y1 > y)
        xint = x0 + (y - y0) * (x1 - x0) / (y1 - y0)
        inside ^= cond & (x < xint)
    de = poly_dist(x, y, head + [head[0]])
    a1 = np.where(inside, 0.75, 0.0) + glow_stroke(de, 1.2, 4.0, 0.6, 0.35)
    lum1 = np.where(inside, 0.85, 1.0)
    return [soft(a0), soft(a1 * edge_window(x, y, 3.0), lum1)]


def dash():
    x, y = grid()
    d = seg_dist(x, y, (14.0, 32.0), (50.0, 32.0))
    a = glow_stroke(d, 3.0, 7.0, 1.0, 0.4) * edge_window(x, y, 4.0)
    return [soft(a, 0.85 + 0.15 * gauss(d, 2.0))]


def sparks():
    out = []
    x, y = grid()
    for k in range(4):
        ang = k * math.pi / 8.0
        ca, sa = math.cos(ang), math.sin(ang)
        u = (x - 32.0) * ca + (y - 32.0) * sa
        v = -(x - 32.0) * sa + (y - 32.0) * ca
        r = np.hypot(u, v)
        size = [1.0, 0.85, 0.7, 0.85][k]
        rays = gauss(v, 1.2) * np.exp(-np.abs(u) / (11.0 * size)) + gauss(u, 1.2) * np.exp(-np.abs(v) / (11.0 * size))
        a = 0.9 * gauss(r, 3.0) + 0.35 * gauss(r, 9.0 * size) + 0.8 * rays
        out.append(soft(a * edge_window(x, y, 3.0)))
    return out


def cracks():
    out = []
    x, y = grid()
    for k in range(4):
        rng = np.random.default_rng(700 + k)
        pts = [(0.0, 32.0)]
        n = 6
        for i in range(1, n):
            pts.append((64.0 * i / n + (rng.random() - 0.5) * 4.0, 32.0 + (rng.random() - 0.5) * 14.0))
        pts.append((64.0, 32.0))
        d = poly_dist(x, y, pts)
        # a branch or two
        for _ in range(2):
            i = 1 + int(rng.random() * (n - 1))
            bx, by = pts[i]
            ang = (-0.5 if rng.random() < 0.5 else 0.5) * math.pi + (rng.random() - 0.5) * 0.9
            ln = 6.0 + rng.random() * 8.0
            d = np.minimum(d, seg_dist(x, y, (bx, by), (bx + math.cos(ang) * ln * 0.6, by + math.sin(ang) * ln)) + 0.6)
        a = glow_stroke(d, 1.1, 4.5, 1.0, 0.55)
        lum = 0.75 + 0.25 * gauss(d, 1.0)
        out.append(soft(a * smoothstep(0.0, 1.0, y) * smoothstep(64.0, 63.0, y), lum))
    return out


def reticles():
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0)
    ang = np.arctan2(y - 32.0, x - 32.0)
    # 0: following: a ring broken at the diagonals, four ticks pointing in.
    gaps = smoothstep(0.08, 0.2, np.abs(np.sin(2.0 * (ang - math.pi / 4.0))))
    ring = gauss(d - 22.0, 1.3) * (1.0 - smoothstep(0.85, 1.0, np.abs(np.cos(2.0 * (ang - math.pi / 4.0)))))
    ticks = np.zeros_like(x)
    for a in (0.0, math.pi / 2, math.pi, 3 * math.pi / 2):
        p0 = (32.0 + math.cos(a) * 12.0, 32.0 + math.sin(a) * 12.0)
        p1 = (32.0 + math.cos(a) * 30.0, 32.0 + math.sin(a) * 30.0)
        ticks = np.maximum(ticks, gauss(seg_dist(x, y, p0, p1), 1.2))
    a0 = 0.95 * ring + 0.9 * ticks + 0.08 * gauss(d - 22.0, 3.0) * gaps  # crisp: a salvo of them overlaps
    # 1: locked: a full ring, a second inside it, a cross through the middle, a dot.
    cross = np.maximum(gauss(np.abs(y - 32.0), 1.1) * smoothstep(5.0, 7.0, np.abs(x - 32.0)) * smoothstep(31.0, 27.0, np.abs(x - 32.0)),
                       gauss(np.abs(x - 32.0), 1.1) * smoothstep(5.0, 7.0, np.abs(y - 32.0)) * smoothstep(31.0, 27.0, np.abs(y - 32.0)))
    a1 = 0.95 * gauss(d - 22.0, 1.5) + 0.6 * gauss(d - 14.0, 1.0) + 0.9 * cross + 0.95 * gauss(d, 2.0) + 0.08 * gauss(d - 22.0, 3.0)
    win = edge_window(x, y, 2.5)
    return [soft(a0 * win), soft(a1 * win)]


def swirl():
    x, y = grid()
    dx, dy = x - 32.0, y - 32.0
    r = np.hypot(dx, dy)
    ang = np.arctan2(dy, dx)
    arms = np.cos(3.0 * (ang + 2.2 * np.log(np.maximum(r, 1.0) / 30.0)))
    a = smoothstep(0.35, 1.0, arms) * smoothstep(3.0, 9.0, r) * smoothstep(31.0, 20.0, r) * (0.4 + 0.6 * (r / 30.0))
    a += 0.25 * gauss(r, 5.0)
    return [soft(a)]


GLYPHS = [
    # strokes in a 64 frame (each: a polyline)
    [[(32, 8), (32, 56)], [(18, 20), (32, 30), (46, 20)], [(20, 46), (44, 46)]],
    [[(18, 10), (46, 10), (32, 32), (46, 54), (18, 54)], [(14, 32), (50, 32)]],
    [[(20, 54), (32, 10), (44, 54)], [(24, 40), (40, 40)], [(32, 22), (48, 14)]],
    [[(32, 8), (52, 32), (32, 56), (12, 32), (32, 8)], [(32, 22), (32, 42)], [(24, 32), (40, 32)]],
]


def runes():
    out = []
    x, y = grid()
    for strokes in GLYPHS:
        d = np.full(x.shape, 1e9)
        for s in strokes:
            d = np.minimum(d, poly_dist(x, y, [tuple(map(float, p)) for p in s]))
        a = glow_stroke(d, 1.8, 5.0, 1.0, 0.5) * edge_window(x, y, 3.0)
        out.append(soft(a, 0.85 + 0.15 * gauss(d, 1.5)))
    return out


def runecircle():
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0)
    ang = np.arctan2(y - 32.0, x - 32.0)
    a = 0.95 * gauss(d - 28.0, 1.1) + 0.7 * gauss(d - 20.0, 0.9)
    # little signs between the rings: short strokes alternating radial and slanted
    for i in range(10):
        t = i * TAU / 10.0
        c = (32.0 + math.cos(t) * 24.0, 32.0 + math.sin(t) * 24.0)
        u = (math.cos(t), math.sin(t))
        w = (-u[1], u[0])
        if i % 2 == 0:
            p0, p1 = (c[0] - u[0] * 2.5, c[1] - u[1] * 2.5), (c[0] + u[0] * 2.5, c[1] + u[1] * 2.5)
        else:
            p0, p1 = (c[0] - w[0] * 2.5 - u[0] * 1.5, c[1] - w[1] * 2.5 - u[1] * 1.5), (c[0] + w[0] * 2.5 + u[0] * 1.5, c[1] + w[1] * 2.5 + u[1] * 1.5)
        a = np.maximum(a, 0.9 * gauss(seg_dist(x, y, p0, p1), 0.9))
    a += 0.25 * gauss(d - 28.0, 3.5) + 0.12 * smoothstep(28.0, 18.0, d)
    _ = ang
    return [soft(a * edge_window(x, y, 2.0))]


def flakes():
    out = []
    x, y = grid()
    for k in range(4):
        rng = np.random.default_rng(900 + k)
        n = 5 + k % 2
        pts = []
        for i in range(n):
            t = i * TAU / n + (rng.random() - 0.5) * 0.8
            r = 12.0 + rng.random() * 14.0
            pts.append((32.0 + math.cos(t) * r, 32.0 + math.sin(t) * r * (0.55 + 0.3 * rng.random())))
        inside = np.zeros_like(x, dtype=bool)
        for i in range(n):
            x0, y0 = pts[i]
            x1, y1 = pts[(i + 1) % n]
            if y0 == y1:
                continue
            cond = (y0 > y) != (y1 > y)
            xint = x0 + (y - y0) * (x1 - x0) / (y1 - y0)
            inside ^= cond & (x < xint)
        de = poly_dist(x, y, pts + [pts[0]])
        a = np.where(inside, 1.0, gauss(de, 1.6))
        nz = fbm(S, S, 950 + k, base=4, octaves=2)
        lum = 0.62 + 0.38 * nz - 0.15 * (y - 32.0) / 32.0
        out.append(soft(a * edge_window(x, y, 3.0), lum))
    return out


def fog():
    """The veil beyond its square: even (its texture is the veil's own edge, no seam where they meet)."""
    a = np.full((S, S), 0.9)
    return [soft(a, np.ones((S, S)))]


VEIL_CLEAR = 95.0 / 330.0


def veil():
    """Clear within 0.29 of its half width, thick beyond; uneven only in between, even (as `fog`) at its edge."""
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0) / 32.0
    n = fbm(S, S, 1300, base=3, octaves=3, wrap=True)
    w = 1.0 - smoothstep(0.7, 0.95, d)  # the unevenness fades out toward the edge
    a = smoothstep(VEIL_CLEAR, 1.0, d) * (0.9 + 0.2 * (n - 0.5) * w)
    a = np.where(d >= 1.0, 0.9, a)
    lum = 1.0 - 0.2 * (1.0 - n) * w
    return [soft(a, lum)]


def trail():
    x, y = grid()
    u = np.clip(x / 58.0, 0.0, 1.0)
    w = 2.0 + 9.0 * u
    a = (0.7 * gauss(y - 32.0, w) + 0.5 * gauss(y - 32.0, w * 0.3)) * u ** 1.3 * smoothstep(64.0, 54.0, x)
    lum = 0.75 + 0.25 * u
    return [soft(a * edge_window(x, y, 2.0), lum)]


def lane():
    x, y = grid()
    edges = gauss(y - 5.0, 1.4) + gauss(y - 59.0, 1.4)
    inside = smoothstep(3.0, 8.0, y) * smoothstep(61.0, 56.0, y)
    hatch = 0.5 + 0.5 * np.sin((x + y) * TAU / 16.0)
    a = 0.95 * edges + inside * (0.16 + 0.12 * hatch) + 0.25 * (gauss(y - 5.0, 4.0) + gauss(y - 59.0, 4.0))
    return [soft(a)]


def pools():
    out = []
    x, y = grid()
    for k in range(2):
        rng = np.random.default_rng(1400 + k)
        ang = np.arctan2(y - 32.0, x - 32.0)
        wob = sum(math.sin(i * 1.7 + k) * 0.08 * np.cos(i * ang + rng.random() * TAU) for i in (2, 3, 5))
        r = np.hypot(x - 32.0, y - 32.0) / (27.0 * (1.0 + wob))
        body = smoothstep(1.0, 0.82, r)
        rim = gauss(r - 0.9, 0.07)
        glints = 0.9 * gauss(np.hypot(x - 24.0 - 3 * k, y - 25.0), 2.2) + 0.6 * gauss(np.hypot(x - 40.0, y - 37.0 + 2 * k), 1.6)
        a = 0.55 * body + 0.6 * rim + glints
        lum = 0.65 + 0.35 * np.clip(rim + glints, 0.0, 1.0)
        out.append(soft(a * edge_window(x, y, 2.0), lum))
    return out


def shield():
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0)
    ang = np.arctan2(y - 32.0, x - 32.0)
    span = math.radians(18.0)
    inside = smoothstep(span + 0.02, span - 0.08, np.abs(ang))
    band = gauss(d - 26.0, 2.2)
    hexes = 0.5 + 0.5 * np.cos(ang * 40.0) * np.cos((d - 26.0) * 1.6)
    a = (0.55 * band * (0.7 + 0.3 * hexes) + 0.75 * gauss(d - 28.0, 0.8)) * inside
    return [soft(a * edge_window(x, y, 1.5))]


def arc():
    x, y = grid()
    d = np.hypot(x - 32.0, y - 32.0)
    ang = np.arctan2(y - 32.0, x - 32.0)
    span = math.radians(7.5)
    inside = smoothstep(span + 0.03, span - 0.03, np.abs(ang))
    a = (0.95 * gauss(d - 26.0, 1.2) + 0.35 * gauss(d - 26.0, 3.0)) * inside
    return [soft(a)]


def soft_sheet():
    s = Sheet("sprites/projectiles/attack_soft.png", S, S, [32, 32])
    s.add("puff", puffs(), fps=6, loop=True)
    s.add("wisp", wisps(), fps=10, loop=True)
    s.add("halo", halos(), fps=1, loop=False)
    s.add("mark", marks(), fps=1, loop=False)
    s.add("streak", streak(), fps=1, loop=False)
    s.add("beam", beams(), fps=12, loop=True)
    s.add("chevron", chevrons(), fps=1, loop=False)
    s.add("dash", dash(), fps=1, loop=False)
    s.add("spark", sparks(), fps=12, loop=True)
    s.add("crack", cracks(), fps=1, loop=False)
    s.add("reticle", reticles(), fps=1, loop=False)
    s.add("swirl", swirl(), fps=1, loop=False)
    s.add("glyph", runes(), fps=1, loop=False)
    s.add("runecircle", runecircle(), fps=1, loop=False)
    s.add("flake", flakes(), fps=1, loop=False)
    s.add("fog", fog(), fps=1, loop=False)
    s.add("veil", veil(), fps=1, loop=False)
    s.add("trail", trail(), fps=1, loop=False)
    s.add("lane", lane(), fps=1, loop=False)
    s.add("pool", pools(), fps=1, loop=False)
    s.add("shield", shield(), fps=1, loop=False)
    s.add("arc", arc(), fps=1, loop=False)
    return s


# ============================================================================ pixel art
OUT = Hx('#0b0f1e')
STONE = Mat([Hx('#b3a691'), Hx('#8e8270'), Hx('#6c6255'), Hx('#4a433b'), Hx('#2e2a25')], outline=Hx('#1c1814'), name="afx_stone",
            thresholds=[0.82, 0.64, 0.46, 0.28])
BONE = Mat([Hx('#f4ecd6'), Hx('#e2d6b8'), Hx('#c4b490'), Hx('#8e7e62')], outline=Hx('#2a2018'), name="afx_bone", thresholds=[0.8, 0.58, 0.34])
SOCKET = Mat([Hx('#3a2e2a'), Hx('#1c1414')], outline=None, name="afx_socket", thresholds=[0.5])
SKIN = Mat([Hx('#8f8ad0'), Hx('#6a64b4'), Hx('#43407e'), Hx('#2c2858')], outline=Hx('#160e2c'), name="afx_skin", thresholds=[0.8, 0.6, 0.36])
BELLY = Mat([Hx('#e2dcff'), Hx('#b4aad8'), Hx('#8a80b4')], outline=Hx('#2c2858'), name="afx_belly", thresholds=[0.72, 0.42])
SHEEN = Mat([Hx('#a8d8ee')], outline=None, name="afx_sheen")
STEEL = Mat([Hx('#d8e0ea'), Hx('#a8b2c2'), Hx('#7a8496'), Hx('#545c6c'), Hx('#363c48')], outline=Hx('#14161c'), name="afx_steel",
            thresholds=[0.84, 0.66, 0.46, 0.26])
CHROME = Mat([Hx('#ffffff'), Hx('#c8d0dc'), Hx('#8a94a6'), Hx('#5a6274')], outline=Hx('#1a1e26'), name="afx_chrome", thresholds=[0.86, 0.62, 0.36])
HAZ_Y = Mat([Hx('#fff0a0'), Hx('#ffc828'), Hx('#d89a10')], outline=None, name="afx_hazy", thresholds=[0.75, 0.4])
HAZ_K = Mat([Hx('#3a342c'), Hx('#1e1a16')], outline=None, name="afx_hazk", thresholds=[0.5])
BOLT = Mat([Hx('#f0dc9a'), Hx('#c8aa5a'), Hx('#7a6430')], outline=None, name="afx_bolt", thresholds=[0.7, 0.4])
PLATE = Mat([Hx('#eef2f8'), Hx('#bec8d6'), Hx('#8e98aa'), Hx('#5c6476')], outline=Hx('#10121c'), name="afx_plate", thresholds=[0.82, 0.58, 0.34])
WHITE = Mat([Hx('#ffffff')], outline=None, name="afx_white")
DARK = Mat([Hx('#1e1626')], outline=None, name="afx_dark")
FLAME = Mat([Hx('#ffffff'), Hx('#fff0a8'), Hx('#ffb040'), Hx('#e05a1c')], emissive=True, outline=None, name="afx_flame",
            thresholds=[0.85, 0.6, 0.35])
MISSILE = Mat([Hx('#e6eaf0'), Hx('#b0b8c6'), Hx('#7c8596'), Hx('#4e5564')], outline=Hx('#12141a'), name="afx_missile",
              thresholds=[0.82, 0.58, 0.34])
WARHEAD = Mat([Hx('#ff9a8a'), Hx('#e0443a'), Hx('#8e1e1c')], outline=Hx('#12141a'), name="afx_warhead", thresholds=[0.7, 0.4])


def stripes_tile():
    """Hazard stripes: rows 0-5 of a 16x16 frame, diagonal (period 8: tiles every 16 px)."""
    f = np.zeros((16, 16, 4), np.uint8)
    for yy in range(6):
        for xx in range(16):
            yellow = ((xx + yy) // 4) % 2 == 0
            if yellow:
                c = Hx('#fff0a0') if yy == 0 else (Hx('#d89a10') if yy == 5 else Hx('#ffc828'))
            else:
                c = Hx('#4a4238') if yy == 0 else (Hx('#14110e') if yy == 5 else Hx('#262019'))
            f[yy, xx] = c
    return [f]


DIGITS = ["111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
          "111100111001111", "111100111101111", "111001001010010", "111101111101111", "111101111001111",
          "000010111010000"]


def digits():
    """0-9 and +: white (tinted) 3x5 glyphs at columns 6-8, rows 5-9, a dark outline around."""
    out = []
    for g in DIGITS:
        f = np.zeros((16, 16, 4), np.uint8)
        on = np.zeros((16, 16), bool)
        for i, ch in enumerate(g):
            if ch == "1":
                on[5 + i // 3, 6 + i % 3] = True
        grown = on.copy()
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                grown |= np.roll(np.roll(on, dy, 0), dx, 1)
        f[grown] = (16, 10, 22, 225)
        f[on] = (255, 255, 255, 255)
        # a soft shade on the lower half of each glyph (still tintable: grey, not colour)
        for yy in range(8, 10):
            row = on[yy]
            f[yy][row] = (226, 226, 226, 255)
        out.append(f)
    return out


def plate():
    cv = Canvas(16, 16)
    cv.part()
    cv.poly([(4.5, 5.0), (11.5, 5.0), (12.5, 8.0), (11.0, 11.0), (5.0, 11.0), (3.5, 8.0)], PLATE)
    cv.part(line=False)
    cv.px_set(6, 7, BOLT, 0.9)
    cv.px_set(9, 7, BOLT, 0.9)
    return [cv.render()]


def chips():
    out = []
    shapes = [[(5, 6), (10, 5), (9, 10), (6, 9)], [(6, 5), (11, 7), (8, 11)], [(5, 7), (9, 5), (11, 9), (7, 11)]]
    for pts in shapes:
        cv = Canvas(16, 16)
        cv.part()
        cv.poly([(float(a), float(b)) for a, b in pts], PLATE)
        out.append(cv.render())
    return out


def dents():
    out = []
    lines = [[((5, 3), (8, 8)), ((8, 8), (6, 13))], [((5, 3), (8, 8)), ((8, 8), (6, 13)), ((10, 2), (12, 10)), ((8, 8), (11, 9))]]
    for ls in lines:
        f = np.zeros((16, 16, 4), np.uint8)
        for (x0, y0), (x1, y1) in ls:
            n = max(abs(x1 - x0), abs(y1 - y0)) * 3
            for i in range(n + 1):
                t = i / max(1, n)
                xx, yy = int(round(x0 + (x1 - x0) * t)), int(round(y0 + (y1 - y0) * t))
                f[yy, xx] = (30, 26, 40, 235)
                if xx + 1 < 16 and f[yy, xx + 1, 3] == 0:
                    f[yy, xx + 1] = (150, 160, 178, 150)
        out.append(f)
    return out


def bones():
    out = []
    for k in range(2):
        cv = Canvas(16, 16)
        y = 8.0 + (0.5 if k else 0.0)
        cv.part()
        cv.capsule((3.5, y), (12.5, y), 1.4, 1.4, BONE)
        for xx in (2.6, 13.4):
            cv.part(line=False)
            cv.disc((xx, y - 1.4), 1.5, BONE)
            cv.disc((xx, y + 1.4), 1.5, BONE)
        out.append(cv.render())
    return out


def skull():
    cv = Canvas(16, 16)
    cv.part()
    cv.ellipse((8.0, 7.0), 5.2, 4.8, BONE)
    cv.part(line=False)
    cv.rect(5, 10, 11, 14, BONE)
    cv.part(line=False)
    cv.disc((6.0, 7.4), 1.4, SOCKET, flat=0.2)
    cv.disc((10.0, 7.4), 1.4, SOCKET, flat=0.2)
    cv.px_set(8, 10, SOCKET, 0.3)
    for xx in (6, 8, 10):
        cv.px_set(xx, 12, SOCKET, 0.4)
    return [cv.render()]


def rib():
    cv = Canvas(16, 16)
    pts = [(2.0, 12.0), (6.0, 10.5), (10.0, 8.0), (12.5, 4.5), (13.0, 2.0)]
    cv.part()
    cv.chain(pts, [1.6, 1.4, 1.2, 1.0, 0.8], BONE)
    return [cv.render()]


def tentacles():
    """0: a section of the tube (tiled along the tentacle: an outline on its sides only, lit from the left,
    its sheen); 1: a sucker (a pale cup, its dark middle), laid over it."""
    tube = np.zeros((16, 16, 4), np.uint8)
    ramp = [Hx('#8f8ad0'), Hx('#7a74c2'), Hx('#6a64b4'), Hx('#5a549e'), Hx('#4a4588'), Hx('#43407e'), Hx('#3a3670'),
            Hx('#332f64'), Hx('#2c2858'), Hx('#2c2858'), Hx('#241f4a'), Hx('#241f4a')]
    for yy in range(16):
        tube[yy, 1] = Hx('#160e2c')
        tube[yy, 14] = Hx('#160e2c')
        for i, c in enumerate(ramp):
            tube[yy, 2 + i] = c
        tube[yy, 4] = Hx('#a8d8ee') if yy % 8 < 5 else Hx('#8f8ad0')
    cv = Canvas(16, 16)
    cv.part()
    cv.disc((8.0, 8.0), 3.6, BELLY)
    cv.part(line=False)
    cv.disc((8.2, 8.2), 1.3, SOCKET, flat=0.3, decal=True)
    return [tube, cv.render()]


def tentacle_tip():
    cv = Canvas(16, 16)
    pts = [(8.0, 14.0), (8.5, 10.0), (10.5, 6.5), (13.0, 5.5), (13.5, 8.0), (11.5, 9.0)]
    cv.part()
    cv.chain(pts, [4.0, 3.2, 2.4, 1.8, 1.2, 0.8], SKIN)
    return [cv.render()]


def fx_sheet():
    s = Sheet("sprites/projectiles/attack_fx.png", 16, 16, [8, 8])
    s.add("stripes", stripes_tile(), fps=1, loop=False)
    s.add("digits", digits(), fps=1, loop=False)
    s.add("plate", plate(), fps=1, loop=False)
    s.add("chip", chips(), fps=1, loop=False)
    s.add("dent", dents(), fps=1, loop=False)
    s.add("bone", bones(), fps=1, loop=False)
    s.add("skull", skull(), fps=1, loop=False)
    s.add("rib", rib(), fps=1, loop=False)
    s.add("tentacle", tentacles(), fps=1, loop=False)
    s.add("tentacle_tip", tentacle_tip(), fps=1, loop=False)
    return s


def rock_outline(k):
    rng = np.random.default_rng(1600 + k)
    pts = []
    n = 9
    for i in range(n):
        t = i * TAU / n + k * 0.35
        r = 11.5 + (rng.random() - 0.5) * 3.0
        pts.append((16.0 + math.cos(t) * r, 16.0 + math.sin(t) * r))
    return pts


def rock_lines(k):
    c, s_ = math.cos(k * TAU / 4.0), math.sin(k * TAU / 4.0)

    def tr(p):
        x, y = p[0] - 16.0, p[1] - 16.0
        return (16.0 + x * c - y * s_, 16.0 + x * s_ + y * c)
    return [[tr((11.0, 20.0)), tr((17.0, 12.0)), tr((21.0, 19.0))], [tr((17.0, 12.0)), tr((16.0, 8.0))]]


def rocks():
    out = []
    for k in range(4):
        cv = Canvas(32, 32)
        cv.part()
        cv.poly(rock_outline(k), STONE, shade="bevel", bevel=2.2, base=0.55)
        cv.part(line=False)
        cv.ellipse((12.5, 11.5), 4.5, 3.2, STONE, flat=0.86, decal=True)
        rng = np.random.default_rng(1700 + k)
        for _ in range(5):
            cv.px_set(8 + int(rng.random() * 16), 8 + int(rng.random() * 16), STONE, 0.3, decal=True)
        out.append(cv.render())
    return out


def rock_runes():
    out = []
    x, y = grid(32, 32)
    for k in range(4):
        d = np.full(x.shape, 1e9)
        for ln in rock_lines(k):
            d = np.minimum(d, poly_dist(x, y, ln))
        a = np.where(d < 0.75, 1.0, np.where(d < 1.6, 0.45, 0.0))
        out.append(soft(a))
    return out


def missiles():
    out = []
    for k in range(4):
        cv = Canvas(32, 32)
        # the flame behind it (-x), flickering
        cv.part(line=False)
        ln = [10.0, 12.5, 9.0, 11.5][k]
        cv.capsule((12.0 - ln, 16.0), (12.0, 16.0), 0.8, 3.0, FLAME, flat=0.45)
        cv.capsule((12.0 - ln * 0.6, 16.0), (12.0, 16.0), 0.5, 1.8, FLAME, flat=0.95)
        cv.part()
        cv.capsule((12.0, 16.0), (26.0, 16.0), 2.8, 2.8, MISSILE)
        cv.part()
        cv.ellipse((27.0, 16.0), 3.6, 2.8, WARHEAD)
        for sgn in (-1.0, 1.0):
            cv.part()
            cv.poly([(12.0, 16.0 + 2.3 * sgn), (15.5, 16.0 + 2.3 * sgn), (12.5, 16.0 + 5.5 * sgn), (10.5, 16.0 + 5.5 * sgn)], MISSILE)
        cv.part(line=False)
        cv.rect(19, 14, 21, 18, HAZ_Y)
        out.append(cv.render())
    return out


def pebbles():
    out = []
    for k in range(4):
        cv = Canvas(32, 32)
        cv.part()
        pts = [(16.0 + math.cos(i * TAU / 6 + k * 0.5) * (5.0 + (i % 2)), 16.0 + math.sin(i * TAU / 6 + k * 0.5) * (4.5 + (i % 2) * 0.5))
               for i in range(6)]
        cv.poly(pts, STONE, bevel=1.4, base=0.6)
        out.append(cv.render())
    return out


def fx32_sheet():
    s = Sheet("sprites/projectiles/attack_fx32.png", 32, 32, [16, 16])
    s.add("rock", rocks(), fps=1, loop=False)
    s.add("rock_rune", rock_runes(), fps=1, loop=False)
    s.add("missile", missiles(), fps=16, loop=True)
    s.add("pebble", pebbles(), fps=1, loop=False)
    return s


PW, PH = 16, 22


def press_head(part):
    cv = Canvas(PW, PH)
    x0 = 1 if part == "l" else 0
    x1 = PW - 1 if part == "r" else PW
    cv.part()
    cv.rect(x0, 0, x1, PH, STEEL, shade="grad", base=0.62)
    cv.part(line=False)
    cv.rect(x0, 1, x1, 4, STEEL, flat=0.9, decal=True)
    # the band of stripes near its face
    for xx in range(x0, x1):
        for yy in range(13, 18):
            if ((xx + yy) // 3) % 2 == 0:
                cv.px_set(xx, yy, HAZ_Y, 0.7 if yy > 13 else 0.95, decal=True)
            else:
                cv.px_set(xx, yy, HAZ_K, 0.6 if yy > 13 else 0.9, decal=True)
    # its face: darker, a lip
    cv.rect(x0, 19, x1, PH, STEEL, flat=0.22, decal=True)
    if part != "m":
        bx = 4 if part == "l" else PW - 5
        cv.part(line=False)
        cv.disc((bx + 0.5, 8.0), 1.7, BOLT)
    else:
        cv.px_set(7, 8, STEEL, 0.3, decal=True)
        cv.px_set(8, 8, STEEL, 0.3, decal=True)
    img = cv.render(outline=False)
    # a crisp outline only where the head ends (left, right) and along its top and bottom
    img[0, x0:x1] = (20, 22, 28, 255)
    img[PH - 1, x0:x1] = (14, 16, 20, 255)
    if part == "l":
        img[:, 1] = (20, 22, 28, 255)
    if part == "r":
        img[:, PW - 2] = (20, 22, 28, 255)
    return img


def press_rod():
    f = np.zeros((PH, PW, 4), np.uint8)
    cols = [Hx('#1a1e26'), Hx('#5a6274'), Hx('#8a94a6'), Hx('#c8d0dc'), Hx('#ffffff'), Hx('#c8d0dc'), Hx('#8a94a6'), Hx('#8a94a6'),
            Hx('#5a6274'), Hx('#5a6274'), Hx('#3c4250'), Hx('#1a1e26')]
    for yy in range(PH):
        for i, c in enumerate(cols):
            f[yy, 2 + i] = c
    # a joint ring
    for yy in (0, 1):
        for xx in range(1, 15):
            f[yy, xx] = Hx('#2a2e38') if yy == 0 else Hx('#6a7284')
    return f


def press_sheet():
    s = Sheet("sprites/projectiles/titan_press.png", PW, PH, [8, PH])
    s.add("head_l", [press_head("l")], fps=1, loop=False)
    s.add("head_m", [press_head("m")], fps=1, loop=False)
    s.add("head_r", [press_head("r")], fps=1, loop=False)
    s.add("rod", [press_rod()], fps=1, loop=False)
    return s


def spike_shape(k):
    lean = [0.0, -2.5, 2.0][k]
    return [(3.0, 64.0), (12.0, 30.0 + 2 * k), (16.0 + lean, 2.0 + 3 * k), (21.0, 26.0 + k), (29.0, 64.0)]


def spikes():
    out = []
    for k in range(3):
        cv = Canvas(32, 64)
        cv.part()
        cv.poly(spike_shape(k), STONE, shade="bevel", bevel=2.6, base=0.5)
        cv.part(line=False)
        tip = spike_shape(k)[2]
        cv.poly([(9.0, 64.0), tip, (16.0, 64.0)], STONE, flat=0.72, decal=True)
        out.append(cv.render())
    return out


def spike_veins():
    out = []
    x, y = grid(32, 64)
    for k in range(3):
        tip = spike_shape(k)[2]
        pts = [(16.0, 63.0), (15.0, 48.0), (17.0, 36.0), (tip[0] + 0.5 * (16 - tip[0]), tip[1] + 14.0)]
        d = poly_dist(x, y, pts)
        a = np.where(d < 0.8, 1.0, np.where(d < 1.7, 0.4, 0.0))
        out.append(soft(a))
    return out


def spike_sheet():
    s = Sheet("sprites/projectiles/quake_spike.png", 32, 64, [16, 64])
    s.add("spike", spikes(), fps=1, loop=False)
    s.add("spike_vein", spike_veins(), fps=1, loop=False)
    return s


# ============================================================================ build / check
SHEETS = [
    (soft_sheet, "animations/attack_soft.json"),
    (fx_sheet, "animations/attack_fx.json"),
    (fx32_sheet, "animations/attack_fx32.json"),
    (press_sheet, "animations/titan_press.json"),
    (spike_sheet, "animations/quake_spike.json"),
]


def build():
    for make, rel in SHEETS:
        make().save(rel)


def check():
    from PIL import Image

    errs = []
    for make, rel in SHEETS:
        a, b = make(), make()
        ia, ib = a.image(), b.image()
        if not np.array_equal(ia, ib):
            errs.append("%s: two renders differ (not deterministic)" % rel)
        png = os.path.join(ASSETS, a.texture)
        js = os.path.join(ASSETS, rel)
        if not os.path.exists(png) or not os.path.exists(js):
            errs.append("%s: missing (python3 tools/assetgen/characters/generate.py attack_fx)" % rel)
            continue
        disk = np.array(Image.open(png).convert("RGBA"))
        if disk.shape != ia.shape or not np.array_equal(disk, ia):
            errs.append("%s: %s differs from what the generator draws" % (rel, a.texture))
        meta = json.load(open(js, encoding="utf-8"))
        if meta != json.loads(json.dumps(a.meta())):
            errs.append("%s: the JSON differs from what the generator writes" % rel)
    return errs


if __name__ == "__main__":
    if "--check" in sys.argv[1:]:
        e = check()
        for m in e:
            print("ERROR:", m)
        print("attack_fx: %s" % ("OK" if not e else "%d problem(s)" % len(e)))
        sys.exit(1 if e else 0)
    build()
    print("attack_fx: written")
