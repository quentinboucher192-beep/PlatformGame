"""Planet-map art of Drakonys (2.155), the world of the dragons, drawn like the other planets
(planets.py, banners.py, planet_confins.py):

  ui/planets/drakonys.png         256x256, transparent: its five lands share the sphere, each a
                                  region with its own surface: the fire land (black basalt split by
                                  rivers of lava), the ice land (glaciers and blue crevasses), the
                                  storm peaks (slate ridges under dark clouds veined with lightning),
                                  the bramble canopy (a green roof of thorny crowns strewn with pink
                                  flowers) and the dark-water abyss (a deep sea glittering with cyan
                                  lights); a warm amber halo, a tilted ring of golden dragon scales
                                  and a small dragon flying around it
  ui/planets/drakonys_banner.png  480x270 vista for the planet panel: a dusk sky with a low sun,
                                  storm clouds and lightning on the right, dragons gliding in the
                                  sky (one near, the others far), existing parallax layers
                                  recoloured as icy storm peaks, volcanoes, a canopy
                                  and a dark lake, a foreground ledge of the basalt tileset
                                  (autotiled like the engine) with props and drifting embers

Everything is deterministic (fixed seeds); only these two files are written.
`--scale K --out DIR` redraws the planet K times larger into DIR (its art computed on K x 2
samples per pixel, then averaged: smooth shading and anti-aliased edges, no dithering).
"""
import argparse
import json
import math
import os
import sys

import numpy as np

from helpers import (ASSETS, Noise3, add_glow, bayer, hex_arr, load_png, new, paste, poly_mask, put,
                     quantize_dither, rng, save_png, smoothstep)
from planet_confins import _layer, _no_towers, remap
from planets import C, R, S, finish, halo, lit_dir, rotate, sphere

PR = R * 0.8                  # planet radius (room for the ring of scales and the dragon)
RING_TILT = -0.28             # the ring leans up to the right

# the five lands, as directions on the visible hemisphere (screen space: x right, y down, z out)
LANDS = {
    "fire": (-0.6, -0.3, 0.74),
    "ice": (0.2, -0.78, 0.6),
    "storm": (0.78, 0.0, 0.62),
    "bramble": (-0.5, 0.55, 0.67),
    "abyss": (0.3, 0.62, 0.72),
}


# ---------------------------------------------------------------------------
# the planet
# ---------------------------------------------------------------------------
def _regions(dx, dy, nz, x, y, z):
    """Weights of the five lands (warped nearest-seed regions with a narrow blend at the borders)."""
    w1 = Noise3(5501).fbm(x * 2.4, y * 2.4, z * 2.4, 4) - 0.5
    w2 = Noise3(5502).fbm(x * 2.4 + 9, y * 2.4, z * 2.4, 4) - 0.5
    px, py, pz = dx + w1 * 0.55, dy + w2 * 0.55, nz
    d = []
    for sx, sy, sz in LANDS.values():
        v = np.array([sx, sy, sz]) / np.linalg.norm([sx, sy, sz])
        d.append(np.sqrt((px - v[0]) ** 2 + (py - v[1]) ** 2 + (pz - v[2]) ** 2))
    d = np.stack(d, -1)
    w = np.exp(-(d - d.min(-1, keepdims=True)) / 0.035)      # soft-min: a thin seam between lands
    return {k: w[..., i] / w.sum(-1) for i, k in enumerate(LANDS)}


def _ramp(t, stops):
    """A colour ramp (dark -> light) sampled at t in [0, 1]."""
    cols = hex_arr(stops)
    xs = np.linspace(0, 1, len(stops))
    return np.stack([np.interp(np.clip(t, 0, 1), xs, cols[:, i]) for i in range(3)], -1)


def _raster():
    """characters/raster.py (its disc dilation and its downsampling), for the redraw at ×K."""
    chars = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "characters")
    if chars not in sys.path:
        sys.path.insert(0, chars)
    import raster
    return raster


def planet(k=1, ss=1):
    """The planet; at k > 1, drawn k times larger on k * ss samples per pixel."""
    F = k * ss
    dx, dy, nz, d2, inside, lam = sphere(S * F, C * F, C * F, PR * F)
    x, y, z = rotate(dx, dy, nz, 0.25, 1.4)
    land = _regions(dx, dy, nz, x, y, z)
    shade = (0.24 + 0.76 * lam ** 0.75)[..., None]   # a bright night side: the dark lands must read
    night = 1 - smoothstep(0.0, 0.45, lam)
    glow = np.zeros(dx.shape + (3,), np.float32)          # emissive light, added after the shading
    glow_a = np.zeros(dx.shape, np.float32)

    def emit(mask, colour):
        nonlocal glow, glow_a
        c = hex_arr([colour])[0]
        glow = glow * (1 - mask[..., None]) + c * mask[..., None]
        glow_a = np.maximum(glow_a, mask)

    # fire: black basalt, rivers of lava (ridged noise), brighter on the night side
    rock = Noise3(5511).fbm(x * 3.2, y * 3.2, z * 3.2, 5)
    fire_c = _ramp(rock, ["#1a0806", "#3a120c", "#5e1c10", "#8a2c14"])
    lava_n = 1 - np.abs(Noise3(5512).fbm(x * 3.6 + 2, y * 3.6, z * 3.6, 4) - 0.5) * 2
    emit(smoothstep(0.74, 0.88, lava_n) * land["fire"] * 0.45, "#c8402a")     # the rock glows around the lava
    lava = smoothstep(0.87, 0.94, lava_n) * land["fire"]
    emit(lava * (0.75 + 0.25 * night), "#ff7a2a")
    emit(smoothstep(0.955, 0.985, lava_n) * land["fire"], "#ffd98a")
    # ice: glaciers in long bands, blue crevasses
    ice_n = Noise3(5521).fbm(x * 2.0, y * 5.0, z * 2.0, 4)
    ice_c = _ramp(ice_n, ["#5a8cd8", "#9ccaf4", "#dff4ff", "#ffffff"])
    crev = 1 - np.abs(Noise3(5522).fbm(x * 4.5, y * 4.5, z * 4.5 + 3, 3) - 0.5) * 2
    ice_c = ice_c * (1 - smoothstep(0.9, 0.97, crev)[..., None] * 0.55) + \
        hex_arr(["#2a5aa8"])[0] * smoothstep(0.9, 0.97, crev)[..., None] * 0.55
    # storm peaks: slate ridges, dark swirling clouds, veins of lightning
    peak = 1 - np.abs(Noise3(5531).fbm(x * 4.0, y * 4.0, z * 4.0, 5) - 0.5) * 2
    storm_c = _ramp(peak ** 1.4, ["#24243e", "#3a3a5e", "#5e5e86", "#a4a4cc"])
    swirl = Noise3(5532).fbm(x * 2.2 + np.sin(y * 6.0) * 0.4, y * 2.2, z * 2.2, 4)
    cloud = smoothstep(0.5, 0.68, swirl)
    storm_c = storm_c * (1 - cloud[..., None] * 0.7) + hex_arr(["#4a4468"])[0] * cloud[..., None] * 0.7
    bolt_n = 1 - np.abs(Noise3(5533).fbm(x * 5.0, y * 5.0, z * 5.0 + 6, 3) - 0.5) * 2
    emit(smoothstep(0.94, 0.975, bolt_n) * cloud * land["storm"], "#ffe27c")
    # bramble canopy: rounded crowns (cellular look from two noises), pink flowers
    crown = Noise3(5541).fbm(x * 7.0, y * 7.0, z * 7.0, 3)
    leaf = Noise3(5542).fbm(x * 14.0, y * 14.0, z * 14.0, 2)
    bramble_c = _ramp(0.55 * crown + 0.45 * leaf, ["#0c2414", "#16401e", "#2e6a2c", "#5aa83a", "#9adc5a"])
    flowers = smoothstep(0.74, 0.8, Noise3(5543).fbm(x * 16.0, y * 16.0, z * 16.0, 2)) * land["bramble"]
    # abyss: deep water in slow waves, a few cyan lights (stronger by night)
    wave = 0.5 + 0.5 * np.sin(x * 9.0 + Noise3(5551).fbm(x * 2, y * 2, z * 2, 3) * 6.0)
    deep = Noise3(5552).fbm(x * 2.5, y * 2.5, z * 2.5, 4)
    abyss_c = _ramp(0.6 * deep + 0.25 * wave, ["#04102a", "#082450", "#0e3a74", "#18589c"])
    sparks = smoothstep(0.78, 0.84, Noise3(5553).fbm(x * 18.0, y * 18.0, z * 18.0, 2)) * land["abyss"]
    emit(sparks * (0.4 + 0.6 * night), "#7ff6ff")

    base = (fire_c * land["fire"][..., None] + ice_c * land["ice"][..., None] + storm_c * land["storm"][..., None] +
            bramble_c * land["bramble"][..., None] + abyss_c * land["abyss"][..., None])
    rgb = base * shade
    # the flowers and the ice catch the light (matte elsewhere)
    fl = flowers * smoothstep(0.1, 0.5, lam)
    rgb = rgb * (1 - fl[..., None]) + hex_arr(["#ff8ac8"])[0] * fl[..., None]
    sheen = smoothstep(0.7, 1.0, lam) * land["ice"] * 0.35
    rgb = rgb * (1 - sheen[..., None]) + hex_arr(["#ffffff"])[0] * sheen[..., None]
    rgb = rgb * (1 - glow_a[..., None]) + glow * glow_a[..., None]
    # limb: warm amber scattering on the lit side
    edge = smoothstep(0.8, 1.0, d2) * inside
    ld = lit_dir(dx, dy)
    k = edge * 0.4 * (0.3 + 0.7 * ld)
    rgb = rgb * (1 - k[..., None]) + hex_arr(["#ffb46a"])[0] * k[..., None]
    pal = ["#04102a", "#082450", "#0e3a74", "#18589c", "#2a5aa8", "#5a8cd8", "#9ccaf4", "#dff4ff", "#ffffff",
           "#1a0806", "#3a120c", "#5e1c10", "#8a2c14", "#c8402a", "#ff7a2a", "#ffb347", "#ffd98a",
           "#24243e", "#3a3a5e", "#4a4468", "#5e5e86", "#a4a4cc", "#ffe27c",
           "#0c2414", "#16401e", "#2e6a2c", "#5aa83a", "#9adc5a", "#ff8ac8", "#c85a9a",
           "#7ff6ff", "#34c6e0", "#ffb46a", "#a8743a", "#05050a"]
    if F == 1:
        img = finish(rgb, inside, pal)
        img = halo(img, d2, ld, "#ffb46a", width=7, strength=0.8, r=PR)
    else:     # the same halo, its dithered alpha levels (up to 220) replaced by their mean
        d = np.sqrt(d2) * PR
        t = (np.clip(1 - (d - PR) / 7, 0, 1) * (d > PR)) ** 1.6 * (0.35 + 0.65 * ld) * 0.8
        img = np.zeros(d2.shape + (4,), np.uint8)
        img[..., :3] = np.where(inside[..., None], np.clip(rgb + 0.5, 0, 255), hex_arr(["#ffb46a"])[0])
        img[..., 3] = np.where(inside, 255, np.clip(t, 0, 220 / 255) * 255 + 0.5)
    _scale_ring(img, F)
    _dragon_small(img, F)
    return _raster().downsample(img, ss) if F > 1 else img


def _ring_xy(a, rx, ry):
    c, s = math.cos(RING_TILT), math.sin(RING_TILT)
    px, py = math.cos(a) * rx, math.sin(a) * ry
    return C + px * c - py * s, C + px * s + py * c


def _scale_ring(img, F=1):
    """A ring of golden dragon scales, overlapping like a dragon's hide: each a rounded shield
    pointing along the ring, lit on its upper edge, darker on the side away from the light; the
    back half passes behind the planet, the front half in front of it."""
    rx, ry = R * 1.2, R * 0.3
    n = 64
    front, back = new(S * F, S * F), new(S * F, S * F)
    yy, xx = np.mgrid[0:S * F, 0:S * F]
    gx, gy = (xx + 0.5) / F, (yy + 0.5) / F         # sample centres, in pixels
    order = sorted(range(n), key=lambda k: math.sin(2 * math.pi * k / n))   # far scales first
    for k in order:
        a = 2 * math.pi * k / n
        px, py = _ring_xy(a, rx, ry)
        qx, qy = _ring_xy(a + 0.02, rx, ry)
        tx, ty = qx - px, qy - py
        tl = math.hypot(tx, ty) or 1.0
        tx, ty = tx / tl, ty / tl
        nx, ny = -ty, tx
        if ny > 0:
            nx, ny = -nx, -ny                       # the normal that points up
        near = 0.5 + 0.5 * math.sin(a)              # 1 at the front, 0 at the back
        L = 5.5 + 2.0 * near
        W = 2.8 + 1.0 * near
        pts = [(px - tx * L * 0.6 + nx * W * 0.6, py - ty * L * 0.6 + ny * W * 0.6),
               (px + nx * W, py + ny * W),
               (px + tx * L * 0.7 + nx * W * 0.3, py + ty * L * 0.7 + ny * W * 0.3),
               (px + tx * L, py + ty * L),
               (px + tx * L * 0.7 - nx * W * 0.5, py + ty * L * 0.7 - ny * W * 0.5),
               (px - nx * W * 0.8, py - ny * W * 0.8),
               (px - tx * L * 0.6 - nx * W * 0.5, py - ty * L * 0.6 - ny * W * 0.5)]
        m = poly_mask(S * F, S * F, [(x * F, y * F) for x, y in pts])
        lit = -math.cos(a) * 0.5 + 0.5                # the left of the ring faces the light
        top = ((gx - px) * nx + (gy - py) * ny) > W * 0.35
        tip = ((gx - px) * tx + (gy - py) * ty) > L * 0.55
        body = "#c8902e" if lit > 0.6 else "#a8743a" if lit > 0.3 else "#6e4a26"
        hi = "#ffe08a" if lit > 0.5 else "#e0b050"
        dark = "#4a2e18"
        layer = front if math.sin(a) > 0 else back
        layer[m] = hex_rgba(body)
        layer[m & top] = hex_rgba(hi)
        layer[m & tip & ~top] = hex_rgba(dark)
        _outline(layer, m, "#2a1a10", F)              # over the scale before it: they overlap like a hide
    keep = (back[..., 3] > 0) & (img[..., 3] == 0)    # behind the planet: only where it does not cover
    img[keep] = back[keep]
    paste(img, front, 0, 0)


def hex_rgba(h):
    c = hex_arr([h])[0]
    return np.array([c[0], c[1], c[2], 255], np.uint8)


def _outline(layer, m, colour, F=1):
    """A one-pixel dark rim around the shape `m` (over what the layer already holds); F samples
    per pixel: a rim F samples wide."""
    if F > 1:
        layer[_raster()._disc_max(m, F) & ~m] = hex_rgba(colour)
        return
    o = np.zeros_like(m)
    o[1:, :] |= m[:-1, :]
    o[:-1, :] |= m[1:, :]
    o[:, 1:] |= m[:, :-1]
    o[:, :-1] |= m[:, 1:]
    o &= ~m
    layer[o] = hex_rgba(colour)


def _dragon_mask(w, h, cx, cy, s, flip=False, wing=1.0):
    """A flying dragon's silhouette (head to the right unless `flip`), wingspan about 60 * s px:
    horned head, long neck, body, two wings (raised by `wing` in [-1, 1]), a tail with a spade."""
    f = -1.0 if flip else 1.0

    def P(pts):
        return [(cx + f * px * s, cy + py * s) for px, py in pts]
    up = wing
    body = P([(-14, 0), (-6, -3), (6, -3), (12, -6), (18, -10), (22, -12), (26, -12), (30, -10), (33, -9),
              (29, -7), (24, -7), (19, -4), (12, 1), (2, 4), (-8, 4), (-14, 3)])
    horns = P([(23, -12), (17, -17), (21, -12)]), P([(25, -12), (22, -18), (26, -12)])
    tail = P([(-13, 0), (-24, 2), (-34, 6), (-42, 6), (-38, 8), (-30, 9), (-22, 6), (-13, 3)])
    spade = P([(-41, 6), (-47, 2), (-45, 7), (-50, 10), (-40, 9)])
    far_wing = P([(-2, -2), (-6, -6 - 8 * up), (-12, -10 - 16 * up), (-20, -12 - 20 * up), (-18, -8 - 14 * up),
                   (-26, -8 - 14 * up), (-20, -4 - 8 * up), (-26, -2 - 4 * up), (-8, 0)])
    near_wing = P([(2, -3), (4, -10 - 10 * up), (2, -18 - 18 * up), (0, -24 - 24 * up), (8, -18 - 17 * up),
                   (12, -20 - 18 * up), (13, -12 - 11 * up), (19, -13 - 10 * up), (14, -6 - 4 * up), (8, -1)])
    m = np.zeros((h, w), bool)
    for part in (body, *horns, tail, spade, far_wing, near_wing):
        m |= poly_mask(w, h, part)
    eye = (int(cx + f * 27 * s), int(cy - 10 * s))
    return m, eye


def _dragon_small(img, F=1):
    """A small dragon flying around the planet (top right), dark violet rimmed with amber (it
    must read on the dark map), an ember for an eye."""
    m, eye = _dragon_mask(S, S, 206, 46, 0.42, flip=True, wing=0.6)
    lay = new(S * F, S * F)
    if F > 1:
        m = _dragon_mask(S * F, S * F, 206 * F, 46 * F, 0.42 * F, flip=True, wing=0.6)[0]
    lay[m] = hex_rgba("#2a1a40")
    _outline(lay, m, "#e08a3a", F)
    if F == 1:
        put(lay, eye[0], eye[1], "#ffb347")
    else:      # the eye: a round ember where the pixel was
        yy, xx = np.mgrid[0:S * F, 0:S * F]
        lay[np.hypot(xx + 0.5 - (eye[0] + 0.5) * F, yy + 0.5 - (eye[1] + 0.5) * F) < 0.56 * F] = hex_rgba("#ffb347")
    paste(img, lay, 0, 0)


# ---------------------------------------------------------------------------
# the banner
# ---------------------------------------------------------------------------
BW, BH = 480, 270
SUN = (118.0, 150.0, 34.0)          # the low sun of the banner sky: centre x, y, radius


def _soft(img, a, colour):
    """`colour` laid over the RGB(A) window `img` with the coverage `a` (alpha raised to it)."""
    c = np.array(colour[:3], np.float32) if not isinstance(colour, str) else hex_arr([colour])[0]
    f = img[..., :3].astype(np.float32) * (1 - a[..., None]) + c * a[..., None]
    img[..., :3] = f if img.dtype != np.uint8 else np.clip(f + 0.5, 0, 255)
    if img.shape[-1] == 4:
        img[..., 3] = np.maximum(img[..., 3], np.clip(a * 255 + 0.5, 0, 255).astype(np.uint8))


def _dot(img, x, y, colour, K, r=0.56, alpha=1.0):
    """The redraw of the pixel (x, y) on an image K times finer: a round dot, its edge anti-aliased."""
    cx, cy, rr = (x + 0.5) * K, (y + 0.5) * K, r * K
    x0, y0 = max(0, int(cx - rr - 1)), max(0, int(cy - rr - 1))
    x1, y1 = min(img.shape[1], int(cx + rr + 2)), min(img.shape[0], int(cy + rr + 2))
    if x0 < x1 and y0 < y1:
        yy, xx = np.mgrid[y0:y1, x0:x1]
        _soft(img[y0:y1, x0:x1], np.clip(rr - np.hypot(xx + 0.5 - cx, yy + 0.5 - cy) + 0.5, 0, 1) * alpha, colour)


def _stroke(img, p0, p1, colour, K, r=0.5):
    """The redraw of a one-pixel line between the pixels p0 and p1 on an image K times finer."""
    (ax, ay), (bx, by) = [((x + 0.5) * K, (y + 0.5) * K) for x, y in (p0, p1)]
    rr = r * K
    x0, y0 = max(0, int(min(ax, bx) - rr - 1)), max(0, int(min(ay, by) - rr - 1))
    x1, y1 = min(img.shape[1], int(max(ax, bx) + rr + 2)), min(img.shape[0], int(max(ay, by) + rr + 2))
    if x0 < x1 and y0 < y1:
        yy, xx = np.mgrid[y0:y1, x0:x1] + 0.5
        dx, dy = bx - ax, by - ay
        u = np.clip(((xx - ax) * dx + (yy - ay) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
        d = np.hypot(xx - ax - u * dx, yy - ay - u * dy)
        _soft(img[y0:y1, x0:x1], np.clip(rr - d + 0.5, 0, 1), colour)


def _sky(F=1):
    """The banner's sky (with its lightning); F > 1: drawn on F samples per pixel, not dithered."""
    yy, xx = np.mgrid[0:BH, 0:BW].astype(np.float32)
    if F > 1:      # the stars are placed by the pixel-sized fields; the sky is drawn on the samples
        x1 = _sky_fields(xx, yy)
        yy, xx = ((np.mgrid[0:BH * F, 0:BW * F].astype(np.float32) + 0.5) / F - 0.5)
    rgb, mass, d, t = _sky_fields(xx, yy)
    if F > 1:
        _, mass, d, t = x1
    sr = SUN[2]
    # stars in the top of the sky, outside the clouds
    r = rng(5561)
    for _ in range(260):
        x, y = int(r.integers(0, BW)), int(r.integers(0, int(BH * 0.42)))
        if mass[y, x] > 0.2 or d[y, x] < sr + 40:
            continue
        b = r.uniform(0.3, 1.0) * (1 - t[y, x] * 1.6)
        if b > 0:
            if F > 1:
                _dot(rgb, x, y, (240, 230, 255), F, alpha=b)
            else:
                rgb[y, x] = rgb[y, x] * (1 - b) + np.array([240, 230, 255]) * b
    pal = ["#0e1030", "#161638", "#1e1840", "#2a1e4a", "#3a2450", "#4e2852", "#6a2e52", "#8a3a52", "#a84a4e",
           "#c8604a", "#e07a5a", "#f0a060", "#ffb46a", "#ffd08a", "#ffe6b0",
           "#1a1630", "#2a2444", "#4a3a66", "#6a4c8c", "#d8ccf0"]
    if F > 1:
        img = new(BW * F, BH * F)
        img[..., :3] = np.clip(rgb + 0.5, 0, 255)
        img[..., 3] = 255
    else:
        img = quantize_dither(rgb, pal, bayer(BH, BW, 4), 1.0)
    _lightning(img, F)
    return img


def _sky_fields(xx, yy):
    """The sky's colours at the points (xx, yy) (pixel indices, maybe fractional), with its
    storm mass, the distance to the sun and the height t."""
    t = yy / (BH - 1)
    stops = hex_arr(["#0e1030", "#2a1e4a", "#6a2e52", "#c8604a", "#f0a060"])
    rgb = np.zeros(yy.shape + (3,), np.float32)
    for i in range(3):
        rgb[..., i] = np.interp(t, [0.0, 0.25, 0.5, 0.68, 0.8], stops[:, i])
    n = Noise3(5560)
    # the low sun and its glow
    sx, sy, sr = SUN
    d = np.hypot(xx + 0.5 - sx, yy + 0.5 - sy)
    g = np.clip(1 - (d - sr) / 120.0, 0, 1) ** 2.2 * (d > sr)
    rgb = rgb * (1 - g[..., None] * 0.5) + hex_arr(["#ffb46a"])[0] * g[..., None] * 0.5
    disc = d <= sr
    rgb[disc] = rgb[disc] * 0.1 + hex_arr(["#ffe6b0"])[0] * 0.9
    # long thin clouds lit from below near the horizon
    streak = n.fbm(xx / 80.0, yy / 7.0, np.full_like(xx, 0.5), 4)
    st = smoothstep(0.55, 0.75, streak) * smoothstep(0.35, 0.6, t) * (1 - smoothstep(0.7, 0.8, t)) * 0.55
    rgb = rgb * (1 - st[..., None]) + hex_arr(["#e07a5a"])[0] * st[..., None]
    # storm clouds on the right, heavy and dark, lit violet at their edges
    sto = n.fbm(xx / 46.0 + 7, yy / 26.0, np.full_like(xx, 2.5), 5)
    mass = smoothstep(0.42, 0.6, sto + (xx / BW - 0.62) * 0.9 - (t - 0.15) * 0.6) * (1 - smoothstep(0.42, 0.62, t))
    rgb = rgb * (1 - mass[..., None] * 0.85) + hex_arr(["#1a1630"])[0] * mass[..., None] * 0.85
    rim = mass * (1 - smoothstep(0.6, 0.9, sto + (xx / BW - 0.62) * 0.9 - (t - 0.15) * 0.6)) * 0.5
    rgb = rgb * (1 - rim[..., None]) + hex_arr(["#6a4c8c"])[0] * rim[..., None]
    return rgb, mass, d, t


def _lightning(img, F=1):
    """A fork of lightning from the storm clouds down to the far peaks (right)."""
    r = rng(5562)
    x, y = 404.0, 46.0
    pts = [(x, y)]
    while y < 120:
        x += r.uniform(-7, 5)
        y += r.uniform(6, 11)
        pts.append((x, y))
    branch = [pts[3]]
    bx, by = pts[3]
    for _ in range(4):
        bx += r.uniform(3, 9)
        by += r.uniform(5, 9)
        branch.append((bx, by))
    for line, c in ((pts, "#ffe27c"), (branch, "#fff4c0")):
        for (x0, y0), (x1, y1) in zip(line[:-1], line[1:]):
            if F > 1:
                _stroke(img, (x0, y0), (x1, y1), c, F)
                continue
            n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
            for i in range(n):
                tt = i / max(n - 1, 1)
                put(img, int(round(x0 + (x1 - x0) * tt)), int(round(y0 + (y1 - y0) * tt)), c)
    glow = new(BW * F, BH * F)
    add_glow(glow, 404 * F + (F - 1) / 2, 70 * F + (F - 1) / 2, 40 * F, "#ffe27c", strength=0.35)
    g = glow[..., :3].astype(np.int32)
    img[..., :3] = np.clip(img[..., :3].astype(np.int32) + g // 2, 0, 255).astype(np.uint8)


def _sky_dragons(img, F=1):
    """Dragons gliding in the sky: one near, the others far and smaller (one crossing the sun),
    their undersides lit by the sunset."""
    for cx, cy, s, flip, wing, colour in [(304, 70, 1.25, False, 0.8, "#160e22"),
                                          (150, 132, 0.5, True, 0.3, "#2a1430"),
                                          (196, 46, 0.48, True, -0.4, "#120c24"),
                                          (60, 56, 0.44, False, 0.6, "#120c24"),
                                          (420, 24, 0.34, False, 0.1, "#0c0a1c")]:
        m, eye = _dragon_mask(BW, BH, cx, cy, s, flip=flip, wing=wing)
        if F > 1:
            m = _dragon_mask(BW * F, BH * F, cx * F, cy * F, s * F, flip=flip, wing=wing)[0]
        img[m] = hex_rgba(colour)
        below = np.zeros_like(m)
        below[:-F] = m[F:]
        img[m & ~below] = hex_rgba("#c8604a" if s > 1 else "#8a3a52")   # undersides lit by the sunset
        if s > 1 and F > 1:
            _dot(img, eye[0], eye[1], "#ffb347", F)
            _dot(img, eye[0] + 1, eye[1], "#ff7a2a", F)
        elif s > 1:
            put(img, eye[0], eye[1], "#ffb347")      # the ember of the near one's eye
            put(img, eye[0] + 1, eye[1], "#ff7a2a")


BANNER = {
    "material": "basalt",
    "grid": ["########......",
             "##########....",
             "###########...",
             "#############."],
    "top_decor": [(1, 0, 6), (3, 0, 1), (6, 0, 2), (8, 1, 0), (9, 1, 4), (11, 2, 6), (12, 3, 1)],
    "decor": [("pyralis", "skull_rock", 34, 0), ("pyralis", "ember_crystal", 98, 16),
              ("sylvanox", "glow_fern", 74, 0), ("glacior", "ice_crystal", 140, 32),
              ("sylvanox", "glow_flowers", 12, 0)],
}


def banner(k=1, ss=2, sources=None):
    """The banner; k > 1: k times larger, its sky and dragons drawn on k * ss samples per pixel,
    its layers, tiles and props taken from their ×k versions under `sources` (at their asset paths)."""
    def load(rel):
        if k == 1:
            return load_png(rel)
        from PIL import Image
        a = np.array(Image.open(os.path.join(sources, rel)).convert("RGBA"))
        b = load_png(rel)
        assert a.shape[:2] == (b.shape[0] * k, b.shape[1] * k), (rel, a.shape)
        return a
    img = _sky(k * ss if k > 1 else 1)
    _sky_dragons(img, k * ss if k > 1 else 1)
    if k > 1:
        img = _raster().downsample(img, ss)
    # (_layer's oy: a source row shown at the top of the banner; below 90 the layer sinks)
    # icy storm peaks on the horizon (Glacior's far layer, cold slate, its tower left out of the crop)
    peaks = remap(load("backgrounds/glacior/far.png"), ["#1e1a36", "#2e2a4c", "#4a4a6e", "#9a9ac0", "#dfe8ff"],
                  1.15)
    paste(img, _layer(peaks, 370, 20, k), 0, 0)
    # volcanoes on the left (Pyralis' far layer without its chimneys and its plume), lava at their craters
    src = load("backgrounds/pyralis/far.png")
    src[:148 * k] = 0                               # the plume: its thin foot would go with the chimneys
    cones = remap(_no_towers(src, k=k), ["#120a12", "#2a1418", "#4a2020", "#7a3424", "#ff7a2a", "#ffd98a"], 1.15)
    paste(img, _layer(cones, 60, 52, k), 0, 0)
    # the bramble canopy (Sylvanox' mid layer, deep green), sunk so the sky stays open for the dragons
    canopy = remap(load("backgrounds/sylvanox/mid.png"), ["#06140c", "#0c2414", "#16401e", "#2e6a2c", "#5aa83a"],
                   1.3)
    paste(img, _layer(canopy, 0, -30, k), 0, 0)
    # the dark lake of the abyss below (Glacior's abyss mist, deep blue and cyan)
    lake = remap(load("backgrounds/glacior/abyss.png"), ["#030812", "#061228", "#0c2244", "#16386a", "#7ff6ff"],
                 1.0)
    paste(img, _layer(lake, 0, 0, k), 0, 0)
    # foreground ledge (bottom-left) from the basalt tileset, autotiled like the engine
    cfg = BANNER
    meta = json.load(open(os.path.join(ASSETS, f"textures/tiles/{cfg['material']}.json")))
    atlas = load(meta["texture"])
    T = 16 * k                                      # a tile of the atlas
    grid = cfg["grid"]
    gy0 = BH - 16 * len(grid) + 6
    rows, cols = len(grid), len(grid[0])

    def solid(i, j):
        if j >= rows:
            return 0 <= i < cols and grid[rows - 1][i] == "#"
        return 0 <= j < rows and 0 <= i < cols and grid[j][i] == "#"

    for j in range(rows):
        for i in range(cols):
            if not solid(i, j):
                continue
            m = solid(i, j - 1) | (solid(i + 1, j) << 1) | (solid(i, j + 1) << 2) | (
                (solid(i - 1, j) or i == 0) << 3)
            if m == 15:
                v = (i * 7 + j * 3) % 16
                cell = atlas[T:2 * T, v * T:(v + 1) * T]
            else:
                cell = atlas[0:T, m * T:(m + 1) * T]
            paste(img, cell, i * T, (gy0 + j * 16) * k)
            if m == 15:
                for c, (di, dj) in enumerate([(-1, -1), (1, -1), (-1, 1), (1, 1)]):
                    if not solid(i + di, j + dj) and not (i + di < 0):
                        paste(img, atlas[2 * T:3 * T, c * T:(c + 1) * T], i * T, (gy0 + j * 16) * k)
    for (i, j, d) in cfg["top_decor"]:
        if solid(i, j) and not solid(i, j - 1):
            paste(img, atlas[3 * T:4 * T, d * T:(d + 1) * T], i * T, (gy0 + j * 16 - 12) * k)
    # props from the planets' decor sheets (+ their glow, baked softly like the engine's lights)
    glow = new(BW * k, BH * k)
    sheets = {}
    for planet, name, px, dy in cfg["decor"]:
        if planet not in sheets:
            dmeta = json.load(open(os.path.join(ASSETS, f"sprites/decor/{planet}_decor.json")))
            sheets[planet] = (dmeta, load(dmeta["texture"]))
        dmeta, datlas = sheets[planet]
        e = dmeta["sprites"][name]
        x, y, w, h = [v * k for v in e["rect"]]
        py = gy0 + dy
        paste(img, datlas[y:y + h, x:x + w], (px - e["pivot"][0]) * k, (py - e["pivot"][1]) * k)
        if "glow" in e:
            add_glow(glow, (px + e["glowOffset"][0]) * k + (k - 1) / 2, (py + e["glowOffset"][1]) * k + (k - 1) / 2,
                     e["glowRadius"] * k, e["glow"], strength=0.3)
    g = glow[..., :3].astype(np.int32)
    img[..., :3] = np.clip(img[..., :3].astype(np.int32) + g, 0, 255).astype(np.uint8)
    _embers(img, k)
    img[..., 3] = 255
    return img


def _embers(img, k=1):
    """Embers drifting up from the volcanoes (left half, denser low in the frame)."""
    r = rng(5563)
    for _ in range(70):
        x = int(r.integers(0, BW * 0.6))
        y = int(BH - 1 - (r.random() ** 1.6) * BH * 0.8)
        c = ["#ffd98a", "#ffb347", "#ff7a2a", "#c8402a"][int(r.integers(0, 4))]
        if k > 1:
            _dot(img, x, y, c, k)
        else:
            put(img, x, y, c)


def generate():
    return [save_png(planet(), "ui/planets/drakonys.png"), save_png(banner(), "ui/planets/drakonys_banner.png")]


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1)
    ap.add_argument("--out", help="with --scale: the folder that receives ui/planets/drakonys.png")
    ap.add_argument("--sources", help="with --scale: a folder holding the ×K versions of the banner's layers, tiles "
                                      "and decor sheets at their asset paths (then the banner is redrawn too)")
    a = ap.parse_args()
    if a.scale == 1:
        for p in generate():
            print(p)
    else:
        path = os.path.join(a.out, "ui/planets/drakonys.png")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        from helpers import to_pil
        to_pil(planet(a.scale, 2)).save(path, optimize=True)
        print(path)
        if a.sources:
            path = os.path.join(a.out, "ui/planets/drakonys_banner.png")
            to_pil(banner(a.scale, 2, a.sources)).save(path, optimize=True)
            print(path)
