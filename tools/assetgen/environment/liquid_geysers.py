#!/usr/bin/env python3
"""Simulation 48: the textures of the geysers (objects « geyser ») and of the crests of the pools with waves (objects
« liquid » whose « swell » is set): game/gameplay/LiquidJets.h, drawn by game/gameplay/LiquidJetsDraw.cpp.

One sheet for the four liquids the objects know (acid, water, lava, icewater) and the geysers' sand, deterministic
(fixed seeds, numpy only), frames of 64 × 64 in cells of 68 × 68 (a gutter of 2 pixels around each frame repeats it),
four rows per liquid, 8 frames that loop. The geysers are pixel art in the pools' own flat colours, drawn pixel for
pixel, never stretched: each picture is cut in three — a left end, a middle laid again and again across the column's
width, a right end.

    <kind>_column  the column (ends of 8 px; its middle tiles in x, the whole in y): streaks of the liquid sliding up
                   in the game, its sides outlined with foam and frayed; sand: grains
    <kind>_mouth   its foot on the flat surface it comes out of (row 48; ends of 16 px, 8 beyond the column): froth
                   welling, spray; sand: a mound
    <kind>_crown   its head at the summit (row 8; ends of 12 px, 4 beyond the column): froth boiling over, drops
                   thrown up; sand: the pillar's flat top
    <kind>_crest   the foam of a wave's crest (tiles in x): a bright frothy line on row 32, flecks above and below

    sprites/objects/liquid_geysers.png + animations/liquid_geysers.json

    python3 tools/assetgen/environment/liquid_geysers.py              # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/liquid_geysers.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/liquid_geysers.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/...

The ×4 is the same drawing made smooth at that resolution (pixel_art), not its pixels enlarged. It never enters the
repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8), under DIR with the very
paths of the game's assets (DIR/sprites/objects/liquid_geysers.png). Its colours are those of the pools of the same
liquids (POOL, from sprites/objects/liquid_<kind>.png); its pictures are its own."""
import argparse
import io
import json
import math
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
from png_close import same_pixels  # noqa: E402  (a check that holds on every processor)
from liquid_bubbles import LOOKS, noise, rgba, shifted  # noqa: E402

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), "assets")
F = 64            # a frame, in logical pixels (its cell: F + 2 * GUT)
GUT = 2           # the gutter around each frame (LiquidBody.h: kLiquidGutter)
N = 8             # frames of a loop
CREST = 32        # the foam's row in the crest frames (LiquidJetsDraw.cpp: kCrestRow)
KINDS = ["acid", "water", "lava", "icewater", "sand"]
ROWS = [("column", 12), ("mouth", 10), ("crown", 12), ("crest", 8)]
PNG = "sprites/objects/liquid_geysers.png"
JSON = "animations/liquid_geysers.json"
TAU = 2 * math.pi
SEED = 4700       # added to each liquid's seed (other pictures than its bubbles')
# The colours of the pools themselves (sprites/objects/liquid_<kind>.png: their darkest, middle and brightest), so
# that a jet out of a pool is of its liquid, and a wave's foam of its pool; the rest (seeds, alphas) the bubbles'.
POOL = {
    "water": {"ramp": [(14, 56, 56), (22, 98, 86), (40, 160, 140), (150, 245, 225)], "line": (205, 255, 242),
              "halo": (57, 240, 216)},
    "icewater": {"ramp": [(19, 38, 74), (30, 76, 130), (72, 140, 200), (200, 236, 255)], "line": (236, 250, 255),
                 "halo": (150, 220, 255)},
    "acid": {"ramp": [(30, 90, 20), (60, 150, 30), (104, 205, 53), (228, 255, 176)], "line": (232, 255, 180),
             "halo": (157, 255, 58)},
    "lava": {"ramp": [(150, 40, 20), (217, 68, 42), (253, 140, 60), (255, 222, 140)], "line": (255, 236, 170),
             "halo": (255, 130, 50)},
}
LOOKS = {k: dict(v, **POOL[k]) for k, v in LOOKS.items() if k in POOL}
# Sand (a geyser's pillar of sand: no pool of it): warm ochre, opaque, grainy.
LOOKS["sand"] = {"ramp": [(112, 70, 34), (176, 120, 58), (220, 170, 96), (248, 222, 160)], "alpha": (255, 255),
                 "line": (255, 238, 190), "halo": (240, 200, 120), "seed": 9501}


def grid(S):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    return xx, yy


# The geysers are pixel art, as the pools are (sprites/objects/liquid_<kind>.png): flat colours of the pool's own
# palette, whole pixels, never stretched. Each picture is cut in three (LiquidJetsDraw.cpp: the same numbers): a left
# end, a middle that tiles in x, a right end; the column's also tiles in y.
#   deep, dark, mid, light, bright, white
PAL = {
    "water": [(15, 59, 58), (19, 92, 80), (31, 138, 106), (31, 184, 176), (143, 255, 240), (228, 255, 250)],
    "icewater": [(19, 38, 74), (28, 74, 128), (47, 111, 179), (95, 176, 255), (168, 228, 255), (238, 250, 255)],
    "acid": [(30, 84, 20), (47, 122, 26), (79, 191, 38), (157, 255, 58), (228, 255, 176), (246, 255, 226)],
    "lava": [(122, 26, 18), (217, 68, 42), (255, 138, 61), (255, 179, 71), (255, 217, 138), (255, 244, 200)],
    "sand": [(104, 64, 32), (150, 98, 46), (196, 144, 74), (226, 180, 104), (246, 216, 150), (255, 240, 196)],
}
DEEP, DARK, MID, LIGHT, BRIGHT, WHITE = range(6)
COL_END = 8       # the column's ends (px), its middle between them (F - 2 * COL_END, tiles in x)
HEAD_END = 12     # the head's ends: 4 px beyond the column, 8 over it
HEAD_MID = 32     # its middle (the frame's next 8 columns: unused); it tiles by halves too, the column being whole tiles wide
HEAD_OUT = 4
HEAD_TOP = 8      # the row of the head's frames at the column's summit (where one stands)
HEAD_ROWS = 28    # the rows of a head's frame that are drawn
FOOT_END = 16     # the foot's ends: 8 px beyond the column, 8 over it
FOOT_MID = 32     # its middle, tiling by halves too
FOOT_OUT = 8
FOOT_BASE = 48    # the row of the foot's frames at the surface it comes out of
FOOT_TOP = 30     # the first row of a foot's frame that is drawn (down to FOOT_BASE + 4)


def paint(kind, idx):
    """An image of palette indices (-1: nothing) in the liquid's colours."""
    pal = np.array(PAL[kind] + [(0, 0, 0)], np.uint8)
    out = np.zeros(idx.shape + (4,), np.uint8)
    out[..., :3] = pal[np.where(idx < 0, 6, idx)]
    out[..., 3] = np.where(idx < 0, 0, 255)
    return out


def rng_of(kind, salt):
    return np.random.RandomState(LOOKS[kind]["seed"] + SEED + salt)


def column(kind, k, K):
    """The column: its left end, its middle (tiles in x), its right end; tiles in y (it slides up in the game). The
    same picture in each frame."""
    r = rng_of(kind, 1)
    sand = kind == "sand"
    idx = np.full((F, F), MID, np.int32)
    idx[:, 1:3] = LIGHT
    idx[:, F - 3:F - 1] = DARK
    if K == 1:
        idx[:, 3] = np.where(np.arange(F) % 4 < 2, LIGHT, MID)       # a dithered step into the body
        idx[:, F - 4] = np.where(np.arange(F) % 4 < 2, DARK, MID)
    if sand:
        for _ in range(150):                                            # grains
            x, y = r.randint(4, F - 4), r.randint(0, F)
            idx[y, x] = (LIGHT, LIGHT, DARK, BRIGHT)[r.randint(0, 4)]
        for _ in range(16):                                             # short slides of grains
            x, y, n = r.randint(4, F - 4), r.randint(0, F), r.randint(2, 5)
            idx[(y + np.arange(n)) % F, x] = (LIGHT, DARK)[r.randint(0, 2)]
    else:
        for x in range(COL_END + 2, F - COL_END - 1, 4):                # the liquid rushing up: streaks, wrapped in y
            for _ in range(2):
                y, n = r.randint(0, F), r.randint(6, 18)
                idx[(y + np.arange(n)) % F, x + r.randint(-1, 2)] = LIGHT
        for _ in range(7):
            x, y, n = r.randint(COL_END, F - COL_END), r.randint(0, F), r.randint(5, 12)
            idx[(y + np.arange(n)) % F, x] = DARK
        for _ in range(7):
            x, y, n = r.randint(COL_END, F - COL_END), r.randint(0, F), r.randint(3, 7)
            idx[(y + np.arange(n)) % F, x] = BRIGHT
        for _ in range(3):                                              # bright runs along the lit side
            y, n = r.randint(0, F), r.randint(5, 10)
            idx[(y + np.arange(n)) % F, 4 + r.randint(0, 2)] = BRIGHT
    # Its sides: an outline of foam (sand: lit on the left, in shadow on the right), frayed by a pixel here and there
    # (×1), or wavering smoothly (above).
    if K == 1:
        idx[:, 0] = BRIGHT
        idx[:, F - 1] = DEEP if sand else BRIGHT
        y = 0
        while y < F:
            n, m = r.randint(3, 8), r.randint(4, 11)
            for side in (0, 1):
                if r.rand() < 0.75:
                    yy = (y + r.randint(0, 4) * side + np.arange(n)) % F
                    if side == 0:
                        idx[yy, 0], idx[yy, 1] = -1, BRIGHT
                    else:
                        idx[yy, F - 1], idx[yy, F - 2] = -1, (DEEP if sand else BRIGHT)
            y += n + m
        return idx
    idx = np.kron(idx, np.ones((K, K), np.int32))
    for yt in range(F * K):
        y = (yt + 0.5) / K
        for side, ph in ((0, 0.0), (1, 2.1)):
            o = int(round((0.55 + 0.4 * math.sin(TAU * 2 * y / F + ph) + 0.25 * math.sin(TAU * 5 * y / F + 2 * ph)) * K))
            o = max(0, o)
            if side == 0:
                idx[yt, :o], idx[yt, o:o + K] = -1, BRIGHT
            else:
                idx[yt, F * K - o:], idx[yt, F * K - o - K:F * K - o] = -1, (DEEP if sand else BRIGHT)
    return idx


def lumps(circles, band, k, ys, K):
    """Froth: a band of rows and lumps (x, y, r, phase) that bob, at ×K (true circles at any resolution); its mask."""
    S = F * K
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    yy, xx = (yy + 0.5) / K - 0.5, (xx + 0.5) / K - 0.5
    inside = (yy >= band[0] - 0.5) & (yy <= band[1] + 0.5)
    for (cx, cy, rad, ph) in circles:
        bob = math.sin(TAU * (k / N + ph))
        cyk = cy + (round(bob) if K == 1 else bob)   # ×1: whole pixels
        inside |= (xx - cx) ** 2 + (yy - cyk) ** 2 <= (rad + 0.35) ** 2
    inside &= (yy >= ys[0] - 0.5) & (yy <= ys[1] + 0.5)
    return inside


def runs(inside, up=False):
    """For each pixel of a mask, how many of its pixels lie from it to the mask's edge above (or below: `up`)."""
    out = np.zeros(inside.shape, np.int32)
    run = np.zeros(inside.shape[1], np.int32)
    for y in (range(inside.shape[0] - 1, -1, -1) if up else range(inside.shape[0])):
        run = np.where(inside[y], run + 1, 0)
        out[y] = run
    return out


def froth_shade(inside, tones, K, lit=3):
    """Froth lit from above: its top pixel, then `lit` rows, then its body, its underside (its last two rows)."""
    top, hi, body, low = tones
    depth, below = runs(inside), runs(inside, up=True)
    idx = np.full(inside.shape, -1, np.int32)
    idx[inside] = body
    idx[inside & (depth <= lit * K)] = hi
    idx[inside & (depth <= K)] = top
    idx[inside & (below <= 2 * K) & (depth > 3 * K)] = low
    return idx


def block(a, K, rows, cols, value):
    """Sets the logical pixels rows × cols (pairs first, last + 1) of an array drawn at ×K."""
    a[rows[0] * K:rows[1] * K, cols[0] * K:cols[1] * K] = value


def crown(kind, k, K):
    """The jet's head: froth boiling over the column's summit, 4 px wider than it on each side (sand: the pillar's
    flat top, grains sliding off its shoulders). Its middle (HEAD_MID px, and each of its halves) tiles in x: no lump
    crosses an end or the half."""
    r = rng_of(kind, 2)
    T = HEAD_TOP
    S = F * K
    if kind == "sand":
        idx = np.full((F, F), -1, np.int32)
        lo, hi = HEAD_OUT, F - HEAD_OUT                     # the pillar's own sides: no overhang
        for row, inset in ((T, 3), (T + 1, 1), (T + 2, 0), (T + 3, 0)):
            idx[row, lo + inset:hi - inset] = (WHITE, BRIGHT, LIGHT, LIGHT)[row - T]
        idx[T + 4:T + 6, lo:hi] = MID
        idx[T + 4, lo:hi:2] = LIGHT
        idx[T + 1:T + 6, lo] = BRIGHT
        idx[T + 1:T + 6, hi - 1] = DEEP
        idx[T + 2:T + 6, hi - 3:hi - 1] = DARK
        for i in range(10):                                  # grains on its top, a few leaving it
            x = r.randint(lo + 3, hi - 3)
            idx[T + 1 + r.randint(0, 3), x] = (BRIGHT, DARK, WHITE)[i % 3]
        for i in range(4):
            side = i % 2
            step = (k + 2 * i) % N
            x = lo - 1 - step // 3 if side == 0 else hi + step // 3
            y = T + 1 + step
            if 0 <= x < F and y < T + 10:
                idx[y, x] = LIGHT if side == 0 else DARK
        return np.kron(idx, np.ones((K, K), np.int32))
    m = HEAD_END
    circles = [(6.0, T + 6, 5.0, 0.0), (F - 6.0, T + 6, 5.0, 0.5)]            # its two ends
    for (c, cy, rad, ph) in ((4.5, 6, 4.5, 0.15), (11.0, 5, 5.0, 0.6), (21.5, 4, 5.5, 0.35), (28.0, 6, 4.0, 0.8)):
        circles.append((m + c, T + cy, rad, ph))                               # its middle: two halves of 16 px
    under = [(4.5, T + 13, 3.0, 0.3), (F - 4.5, T + 13, 3.0, 0.8)]
    for (c, rad, ph) in ((4.0, 3.0, 0.5), (11.5, 3.5, 0.1), (20.0, 3.5, 0.7), (28.0, 3.0, 0.25)):
        under.append((m + c, T + 13, rad, ph))
    inside = lumps(circles + under, (T + 4, T + 13), k, (0, HEAD_ROWS - 1), K)
    block(inside, K, (0, F), (0, 1), False)
    block(inside, K, (0, F), (F - 1, F), False)
    for rows in ((T + 4, T + 6), (T + 12, T + 14)):                            # rounded ends
        block(inside, K, rows, (1, 2), False)
        block(inside, K, rows, (F - 2, F - 1), False)
    idx = froth_shade(inside, (WHITE, BRIGHT, LIGHT, MID), K, 6)
    for i in range(6):                                               # glints in the froth
        x, y = r.randint(3, F - 3), T + 3 + r.randint(0, 8)
        if inside[y * K + K // 2, x * K + K // 2] and (i + k) % 4 < 2:
            block(idx, K, (y, y + 1), (x, x + 1), WHITE)
    for i in range(5):                                               # drops thrown up, falling back
        x = r.randint(4, F - 4)
        ph = (k + r.randint(0, N)) % N
        y = T - 2 - (3, 5, 6, 6, 5, 3, 1, -1)[ph] - r.randint(0, 2)
        if 0 <= y < F and not inside[y * K + K // 2, x * K + K // 2]:
            block(idx, K, (y, y + 1), (x, x + 1), BRIGHT if i % 2 else WHITE)
    return idx


def mouth(kind, k, K):
    """The jet's foot, where it comes out of a flat surface (row FOOT_BASE: a pool at rest, the ground): froth welling
    around it, 8 px wider than the column on each side (sand: a mound). Its middle (FOOT_MID px, and each of its
    halves) tiles in x."""
    r = rng_of(kind, 3)
    B = FOOT_BASE
    S = F * K
    if kind == "sand":
        idx = np.full((S, S), -1, np.int32)
        for xt in range(S):
            x = (xt + 0.5) / K - 0.5
            d = min(x, F - 1 - x)                             # a mound: 2 px up for 3 across, flat over the column
            if K == 1:
                h = min(10, 1 + (int(d) * 2) // 3) + (1 if (int(x) * 7 + k) % 11 == 0 and d > 2 else 0)
                hh = h
            else:
                hh = int(round(min(10.0, 1.0 + d * 2.0 / 3.0) * K))
            top = B * K - hh
            idx[top:(B + 2) * K, xt] = MID
            left = x < F / 2
            idx[top:top + K, xt] = BRIGHT if left else LIGHT
            if hh > 2 * K:
                idx[top + K:top + 2 * K, xt] = LIGHT if left else MID
            if x >= F - 6:
                idx[top + K:(B + 2) * K, xt] = DARK
        for i in range(40):
            x, y = r.randint(1, F - 1), B - r.randint(0, 9)
            if idx[y * K + K // 2, x * K + K // 2] == MID:
                block(idx, K, (y, y + 1), (x, x + 1), (LIGHT, DARK, BRIGHT)[i % 3])
        for i in range(5):                                    # grains rolling down its slopes
            side, step = i % 2, (k + 3 * i) % N
            d = 2 + step
            x = FOOT_END - d if side == 0 else F - FOOT_END + d - 1
            y = B - (1 + (min(x, F - 1 - x) * 2) // 3) - 1
            if 0 <= x < F:
                block(idx, K, (y, y + 1), (x, x + 1), WHITE)
        return idx
    m = FOOT_END
    circles = [(4.5, B - 1, 2.5, 0.1), (10.5, B - 3, 4.0, 0.55), (F - 4.5, B - 1, 2.5, 0.6), (F - 10.5, B - 3, 4.0, 0.05)]
    for (c, cy, rad, ph) in ((5.0, 4, 4.5, 0.3), (12.0, 3, 3.5, 0.75), (20.0, 3, 3.5, 0.5), (26.5, 5, 5.0, 0.0)):
        circles.append((m + c, B - cy, rad, ph))                               # its middle: two halves of 16 px
    inside = lumps(circles, (B - 2, B + 1), k, (FOOT_TOP, B + 1), K)
    block(inside, K, (B - 2, B), (0, 2), False)                               # it thins out to the surface at its ends
    block(inside, K, (B - 2, B), (F - 2, F), False)
    block(inside, K, (B - 2, B - 1), (2, 4), False)
    block(inside, K, (B - 2, B - 1), (F - 4, F - 2), False)
    idx = froth_shade(inside, (WHITE, BRIGHT, LIGHT, LIGHT), K)
    last = idx[(B + 1) * K:(B + 2) * K]
    last[last >= 0] = LIGHT
    for i in range(6):                                               # spray over it
        x = r.randint(3, F - 3)
        ph = (k + r.randint(0, N)) % N
        y = B - 9 - (2, 4, 5, 5, 4, 2, 0, -2)[ph] - r.randint(0, 3)
        if FOOT_TOP <= y < F and not inside[y * K + K // 2, x * K + K // 2]:
            block(idx, K, (y, y + 1), (x, x + 1), BRIGHT if i % 2 else WHITE)
    return idx


def blurred(a, sigma, wrap_y):
    """A Gaussian blur of a 2-D array (numpy only): its edges repeated, or wrapped in y for what tiles there."""
    rad = int(math.ceil(3 * sigma))
    ker = np.exp(-0.5 * (np.arange(-rad, rad + 1) / sigma) ** 2).astype(np.float32)
    ker /= ker.sum()
    for axis in (0, 1):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (rad, rad)
        padded = np.pad(a, pad, mode="wrap" if (axis == 0 and wrap_y) else "edge")
        n = a.shape[axis]
        a = sum(ker[i] * np.take(padded, np.arange(i, i + n), axis=axis) for i in range(2 * rad + 1))
    return a


def pixel_art(fn, native=True, wrap_y=False):
    """A pixel-art picture (palette indices) in its colours at ×K. ×1: as drawn. Above: the same drawing made at that
    resolution — its froth true circles (`native`: fn draws at ×K), and every small square left (a grain, a drop, the
    end of a streak, a step) rounded: each colour's shape blurred a little, each pixel to the colour that weighs most
    there. Flat colours still, nothing blurry."""
    def at(kind, k, K):
        if K == 1:
            return paint(kind, fn(kind, k, 1))
        idx = fn(kind, k, K) if native else np.kron(fn(kind, k, 1), np.ones((K, K), np.int32))
        weights = np.stack([blurred((idx == i).astype(np.float32), 0.4 * K, wrap_y) for i in range(-1, 6)])
        return paint(kind, np.argmax(weights, axis=0) - 1)
    return at


def crest(kind, k, K):
    """The foam of a crest: a frothy bright line on row CREST, flecks scattered above and below it, drifting in x."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED + 60
    xx, yy = grid(S)
    v = (yy + 0.5) / K - CREST
    step = S // N
    a = shifted(noise(S, 8 * K, seed), step * k, 0)
    b = shifted(noise(S, 4 * K, seed + 1), -step * k, 0)
    froth = 0.5 * a + 0.5 * b
    line = np.exp(-(v / (1.4 + 1.2 * froth)) ** 2)
    flecks = np.clip((froth - 0.62) * 5.0, 0.0, 1.0) * np.exp(-(np.abs(v + 2.0) / 4.0) ** 1.5)
    a_ = np.clip(line * (0.55 + 0.45 * froth) + flecks * 0.8, 0.0, 1.0) * np.where(np.abs(v) > 12, 0.0, 1.0)
    rgb = np.broadcast_to(np.array(L["line"], np.float32), (S, S, 3)).copy()
    rgb = rgb * (1 - flecks[..., None] * 0.3) + np.array(L["halo"], np.float32) * flecks[..., None] * 0.3
    return rgba(rgb, a_)


MAKERS = {"column": pixel_art(column, wrap_y=True), "mouth": pixel_art(mouth), "crown": pixel_art(crown), "crest": crest}
WRAPS = {"column": (False, True), "mouth": (False, False), "crown": (False, False), "crest": (True, False)}


def gutter(img, name, K):
    wx, wy = WRAPS[name]
    g = GUT * K
    out = np.pad(img, ((g, g), (0, 0), (0, 0)), mode="wrap" if wy else "edge")
    return np.pad(out, ((0, 0), (g, g), (0, 0)), mode="wrap" if wx else "edge")


def build(K=1):
    C = (F + 2 * GUT) * K
    rows = [(kind, name, fps) for kind in KINDS for name, fps in ROWS]
    sheet = np.zeros((C * len(rows), C * N, 4), np.uint8)
    clips = {}
    for row, (kind, name, fps) in enumerate(rows):
        for k in range(N):
            sheet[row * C:(row + 1) * C, k * C:(k + 1) * C] = gutter(MAKERS[name](kind, k, K), name, K)
        clips[f"{kind}_{name}"] = {"row": row, "count": N, "fps": fps, "loop": True}
    C1 = F + 2 * GUT
    man = {"texture": PNG, "frameWidth": C1, "frameHeight": C1, "pivot": [0, 0], "gutter": GUT, "clips": clips}
    return sheet, man


def encode(sheet, man):
    buf = io.BytesIO()
    Image.fromarray(sheet, "RGBA").save(buf, format="PNG", optimize=True)
    js = (json.dumps(man, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    return buf.getvalue(), js


def generate(K=1, out=ASSETS):
    sheet, man = build(K)
    p, j = encode(sheet, man)
    written = []
    for rel, data in ((PNG, p),) + (((JSON, j),) if K == 1 else ()):
        path = os.path.join(out, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        written.append(path)
    return written


def check():
    errs = []
    a, b = encode(*build()), encode(*build())
    if a != b:
        errs.append(f"{PNG}: two renders differ (not deterministic)")
    jp, pp = os.path.join(ASSETS, JSON), os.path.join(ASSETS, PNG)
    if not (os.path.exists(jp) and os.path.exists(pp)):
        return errs + [f"{PNG} / {JSON} missing (python3 tools/assetgen/environment/liquid_geysers.py)"]
    with open(jp, "rb") as f:
        if f.read() != a[1]:
            errs.append(f"{JSON}: not the generator's output (regenerate)")
    if not same_pixels(pp, build()[0]):
        errs.append(f"{PNG}: not the generator's output (regenerate)")
    return errs


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--x4", metavar="DIR", default=None, help="writes the ×4 sheet under DIR (the assets' own paths)")
    args = ap.parse_args()
    if args.check:
        problems = check()
        for p in problems:
            print(p)
        sys.exit(1 if problems else 0)
    if args.x4:
        if os.path.abspath(args.x4).startswith(os.path.abspath(ASSETS)):
            sys.exit("--x4 DIR: out of the game's assets (a ×4 sheet never enters the repository)")
        targets = generate(4, args.x4)
    else:
        targets = generate(1)
    for path in targets:
        print("wrote " + path)
