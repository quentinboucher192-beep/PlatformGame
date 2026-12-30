#!/usr/bin/env python3
"""Simulation 48: the textures of the geysers (objects « geyser ») and of the crests of the pools with waves (objects
« liquid » whose « swell » is set): game/gameplay/LiquidJets.h, drawn by game/gameplay/LiquidJetsDraw.cpp.

One sheet for the four liquids the objects know (acid, water, lava, icewater) and the geysers' sand, deterministic (fixed seeds, numpy only),
frames of 64 × 64 in cells of 68 × 68 (a gutter of 2 pixels around each frame repeats it: the texture filter never
reads the next frame), four rows per liquid, 8 frames that loop:

    <kind>_column  the column (tiles in y, stretched to its width): the liquid rushing up, streaks and the liquid's own
                   features sliding a whole tile up each loop, its sides frayed and wavering
    <kind>_mouth   the mouth (not tiled, its bottom on the ground or the pool's floor): a mound of liquid heaving,
                   bubbles swelling and bursting, its glow
    <kind>_crown   the jet's head (not tiled): a liquid's froth boiling over and its drops, sand's rounded crest and its grains
    <kind>_crest   the foam of a wave's crest (tiles in x): a bright frothy line on row 32, flecks above and below

    sprites/objects/liquid_geysers.png + animations/liquid_geysers.json

    python3 tools/assetgen/environment/liquid_geysers.py              # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/liquid_geysers.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/liquid_geysers.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/...

The ×4 never enters the repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8), under DIR with the very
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
from liquid_bubbles import LOOKS, fbm, noise, ramp_of, rgba, shifted, soft_disc  # noqa: E402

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


def anoise(S, cx, cy, seed):
    """Smooth value noise in [0, 1] tiling on S × S, its cells cx wide and cy tall (streaks: cy much bigger than cx)."""
    r = np.random.default_rng(seed)
    gx, gy = max(1, S // cx), max(1, S // cy)
    g = r.random((gy, gx)).astype(np.float32)

    def axis(n, cells):
        u = np.arange(n, dtype=np.float32) / (n / cells)
        i0 = np.floor(u).astype(int)
        f = u - i0
        return i0 % cells, (i0 + 1) % cells, f * f * (3 - 2 * f)

    y0, y1, fy = axis(S, gy)
    x0, x1, fx = axis(S, gx)
    top = g[y0][:, x0] * (1 - fx[None, :]) + g[y0][:, x1] * fx[None, :]
    bot = g[y1][:, x0] * (1 - fx[None, :]) + g[y1][:, x1] * fx[None, :]
    return top * (1 - fy[:, None]) + bot * fy[:, None]


def mix(rgb, colour, w):
    return rgb * (1 - w[..., None]) + np.array(colour, np.float32) * w[..., None]


def column(kind, k, K):
    """The jet: a rounded rope of liquid rushing up (a whole tile per loop): long streaks, a bright sheen down one side,
    a darker rim, its sides frayed into foam; lava a glowing core under drifting crust, acid fizzing, water beaded."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED
    step = S // N
    xx, yy = grid(S)
    a = (xx + 0.5) / S  # 0..1 across the column
    up = lambda arr, n=1: shifted(arr, 0, -step * k * n)  # noqa: E731  (moves up n tiles per loop)
    streak = 0.55 * up(anoise(S, 3 * K, 32 * K, seed)) + 0.45 * up(anoise(S, 6 * K, 16 * K, seed + 1), 2)
    blot = up(anoise(S, 12 * K, 24 * K, seed + 2))
    cyl = np.sin(np.pi * a)  # how much of the rope faces us
    fray = up(anoise(S, 64 * K, 8 * K, seed + 3), 2)  # its sides waver (a line of noise along y)
    side = np.minimum(a, 1 - a) * F
    edge = np.clip((side - 1.0 - 5.0 * fray) / 3.0, 0.0, 1.0)
    shade = 0.22 + 0.42 * cyl ** 0.7 + 0.32 * (streak - 0.5) + 0.12 * (blot - 0.5)
    sheen = np.exp(-((a - 0.33) / 0.07) ** 2) * np.clip(0.35 + 1.1 * (streak - 0.35), 0.0, 1.0)
    if kind == "sand":
        grains = up(noise(S, max(1, K), seed + 7))  # a grain per pixel, rising with it
        shade = 0.3 + 0.45 * cyl ** 0.8 + 0.22 * (streak - 0.5) + 0.18 * (grains - 0.5)
        rgb = ramp_of(L["ramp"], np.clip(shade, 0, 1))
        rgb = mix(rgb, L["line"], sheen * 0.35)
    elif kind == "lava":
        crust = np.clip((blot - 0.5) * 5.0, 0.0, 1.0) * np.clip(1.5 - cyl, 0.0, 1.0)
        shade = 0.22 + 0.4 * cyl ** 2 + 0.3 * (streak - 0.5)
        rgb = ramp_of(L["ramp"], np.clip(shade, 0, 1))
        rgb = mix(rgb, (46, 12, 8), crust * 0.9)
        hot = np.clip((streak - 0.62) * 4.0, 0.0, 1.0) * (1 - crust) * cyl
        rgb = mix(rgb, L["line"], hot * 0.45 + sheen * 0.15)
    else:
        rgb = ramp_of(L["ramp"], np.clip(shade, 0, 1))
        rgb = mix(rgb, L["line"], sheen * 0.75)
    rim = np.clip(1.0 - side / 6.0, 0.0, 1.0) * edge
    rgb = mix(rgb, L["ramp"][0], rim * 0.45)
    lo, hi = L["alpha"]
    alpha = (lo + (hi - lo) * cyl ** 0.5) / 255.0 * edge
    # Foam along its sides: where it tears, white (water), pale fizz (acid), a glowing fringe (lava).
    foam = np.clip((side - 1.0 - 5.0 * fray) / 3.0 + 1.0, 0.0, 1.0) * np.clip(1.0 - (side - 2.0) / 5.0, 0.0, 1.0)
    foam *= np.clip((streak - 0.3) * 2.5, 0.0, 1.0)
    fc = L["halo"] if kind in ("lava", "sand") else L["line"]
    rgb = mix(rgb, fc, foam * 0.8)
    alpha = np.maximum(alpha, foam * 0.85)
    r = np.random.default_rng(seed + 100)
    beads = {"water": 7, "icewater": 7, "acid": 10, "lava": 0, "sand": 0}[kind]
    light = np.array(L["ramp"][3], np.float32)
    for _ in range(beads):  # bubbles of air (or fizz) racing up inside it, a ring and a bright dot
        bx, by, br = (0.25 + 0.5 * r.random()) * S, r.random() * S, (1.0 + r.random() * 1.6) * K
        cy = (by - 2 * step * k) % S
        for oy in (-S, 0, S):
            d = np.sqrt((xx + 0.5 - bx) ** 2 + (yy + 0.5 - cy - oy) ** 2)
            ring = np.clip(1.0 - np.abs(d - br) / (0.8 * K), 0.0, 1.0) * edge
            dot = np.clip(1.0 - np.hypot(xx + 0.5 - bx + 0.4 * br, yy + 0.5 - cy - oy + 0.4 * br) / (0.7 * K), 0.0, 1.0)
            rgb = rgb * (1 - ring[..., None] * 0.6) + light * ring[..., None] * 0.6
            rgb = mix(rgb, L["line"], dot * edge)
    return rgba(np.clip(rgb, 0, 255), np.clip(alpha, 0, 1))


def mouth(kind, k, K):
    """The mouth: a heaving mound on its floor (rows 34..64), a frothy rim on it, bubbles swelling and bursting, its
    glow, and splashes thrown out to its sides."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED + 20
    xx, yy = grid(S)
    x, y = (xx + 0.5) / K - 32, (yy + 0.5) / K
    heave = 2.5 * math.sin(TAU * k / N)
    nrim = shifted(anoise(S, 6 * K, 64 * K, seed + 5), (S // N) * k, 0)
    top = (52 if kind == "sand" else 46) - heave - (4.0 if kind == "sand" else 8.0) * np.maximum(np.cos(np.clip(x / 31.0, -1, 1) * np.pi / 2), 0.0) ** 1.5 + 2.0 * (nrim - 0.5)
    inside = np.clip((y - top) / 1.5, 0.0, 1.0) * np.clip((31.5 - np.abs(x)) / 9.0, 0.0, 1.0)
    n = shifted(fbm(S, [16 * K, 8 * K], seed), (S // N) * k, 0)
    depth = np.clip((y - top) / 16.0, 0.0, 1.0)
    shade = 0.62 - 0.38 * depth + 0.3 * (n - 0.5)
    rgb = ramp_of(L["ramp"], np.clip(shade, 0, 1))
    if kind == "lava":
        crust = np.clip((n - 0.55) * 5.0, 0.0, 1.0) * depth
        rgb = mix(rgb, (52, 14, 10), crust * 0.7)
    alpha = inside * (L["alpha"][1] / 255.0)
    lip = np.clip(1.0 - np.abs(y - top - 1.2) / 1.6, 0.0, 1.0) * np.clip((31.5 - np.abs(x)) / 9.0, 0.0, 1.0)
    lip *= 0.55 + 0.45 * nrim
    rgb = mix(rgb, L["line"], lip * 0.85)
    alpha = np.maximum(alpha, lip * 0.95)
    light = np.array(L["ramp"][3], np.float32)
    r = np.random.default_rng(seed + 1)
    for i in range(0 if kind == "sand" else 5):  # bubbles: each swells from its own moment, then bursts into a ring
        bx = (r.random() - 0.5) * 40
        life = ((k / N) + i / 5.0) % 1.0
        rad = 1.5 + 4.5 * life
        ty = 46 - heave - 8.0 * math.cos(min(1.0, abs(bx) / 31.0) * math.pi / 2) ** 1.5
        cy = ty - rad * 0.5
        d = np.sqrt((x - bx) ** 2 + (y - cy) ** 2)
        if life < 0.8:
            ring = np.clip(1.0 - np.abs(d - rad) / 0.9, 0.0, 1.0)
            fill = np.clip(1.0 - d / rad, 0.0, 1.0) * 0.35
            spec = np.clip(1.0 - np.hypot(x - bx + rad * 0.35, y - cy + rad * 0.35) / 0.9, 0.0, 1.0)
        else:  # it bursts: a thin ring, wider, fading
            ring = np.clip(1.0 - np.abs(d - rad * 1.5) / 0.7, 0.0, 1.0) * (1.0 - (life - 0.8) / 0.2)
            fill = spec = np.zeros_like(d)
        b = np.clip(ring + fill, 0.0, 1.0)
        rgb = rgb * (1 - b[..., None] * 0.7) + light * b[..., None] * 0.7
        rgb = mix(rgb, L["line"], spec)
        alpha = np.maximum(alpha, np.maximum(b, spec) * 0.9)
    for i in range(6):  # splashes: drops thrown out to the sides and falling back
        side = -1 if i % 2 else 1
        ph = ((k / N) + i / 6.0) % 1.0
        vx = side * (8 + 10 * r.random())
        cx, cy = side * 6 + vx * ph, 36 - 22 * ph + 26 * ph * ph
        rad = 1.0 + 1.3 * (1.0 - ph)
        drop = np.clip(1.0 - np.hypot(x - cx, (y - cy) * 0.8) / rad, 0.0, 1.0)
        rgb = mix(rgb, L["ramp"][3], drop)
        alpha = np.maximum(alpha, drop * (0.95 - 0.5 * ph))
    glow = np.exp(-((x / 24.0) ** 2 + ((y - 50) / 10.0) ** 2)) * (0.45 if kind in ("lava", "acid") else 0.0 if kind == "sand" else 0.2)
    rgb = mix(rgb, L["halo"], glow)
    alpha = np.maximum(alpha, glow * 0.5)
    return rgba(np.clip(rgb, 0, 255), np.clip(alpha, 0, 1))


def over(rgb, alpha, colour, w):
    """`colour` laid at opacity `w` over a picture (straight colours, its alpha): the picture and its alpha after."""
    out = w + alpha * (1 - w)
    keep = np.where(out > 1e-6, alpha * (1 - w) / np.maximum(out, 1e-6), 0.0)
    return rgb * keep[..., None] + colour * (1 - keep)[..., None] * (out > 1e-6)[..., None], out


def crown(kind, k, K):
    """The head of the jet (its summit on row 18, its body 48 px wide in the middle: as wide as the column's top there):
    a liquid's froth boiling over (round lobes swelling and bursting in turn, brightest on top, its lower rows melting
    into the column) and drops thrown up and out, falling back; sand's rounded crest, grains sliding down its sides."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED + 40
    xx, yy = grid(S)
    x, y = (xx + 0.5) / K - 32, (yy + 0.5) / K
    n = shifted(fbm(S, [8 * K, 4 * K], seed), 0, -(S // N) * k)
    r = np.random.default_rng(seed + 1)
    rgb = np.zeros((S, S, 3), np.float32)
    alpha = np.zeros((S, S), np.float32)
    lo, hi = L["alpha"]
    if kind == "sand":
        # a dome: its top on row 18, as wide as the column (±24) at row 30, its lower part the column itself (fading)
        top = 18.0 + 12.0 * (np.abs(x) / 24.0) ** 2
        body = np.clip((y - top) / 1.2, 0.0, 1.0) * np.clip((24.5 - np.abs(x)) / 1.5, 0.0, 1.0)
        body *= np.clip((58.0 - y) / 14.0, 0.0, 1.0)
        grains = noise(S, max(1, K), seed + 7)
        lit = np.clip(1.0 - (y - top) / 10.0, 0.0, 1.0) * np.clip(1.0 - (x + 6.0) ** 2 / 500.0, 0.0, 1.0)
        tone = 0.42 + 0.4 * lit + 0.15 * (grains - 0.5) + 0.1 * (n - 0.5)
        rgb = ramp_of(L["ramp"], np.clip(tone, 0, 1))
        alpha = body
        for i in range(14):  # grains sliding off its shoulders and falling
            side = -1 if i % 2 else 1
            ph = ((k / N) + i / 14.0) % 1.0
            cx = side * (18.0 + 10.0 * ph + 2.0 * r.random())
            cy = 26.0 + 34.0 * ph * ph + 4.0 * r.random()
            g = np.clip(1.0 - np.hypot(x - cx, y - cy) / (0.9 + 0.5 * r.random()), 0.0, 1.0)
            rgb, alpha = over(rgb, alpha, np.broadcast_to(np.array(L["ramp"][2], np.float32), (S, S, 3)),
                              np.clip(g * 2.0, 0, 1) * (1.0 - ph))
        return rgba(np.clip(rgb, 0, 255), np.clip(alpha, 0, 1))
    # froth: metaballs over the column's end
    field = np.zeros((S, S), np.float32)
    lobes = [(0, 26, 8.0), (-11, 30, 7.0), (11, 30, 7.0), (-18, 38, 6.0), (18, 38, 6.0), (-6, 36, 8.0), (6, 36, 8.0),
             (0, 44, 9.0), (-14, 46, 6.5), (14, 46, 6.5), (-5, 22, 5.0), (6, 21, 4.5)]
    for i, (lx, ly, lr) in enumerate(lobes):
        ph = TAU * (k / N + i * 0.37)
        rad = lr * (1.0 + 0.2 * math.sin(ph))
        cy = ly - 2.0 * math.sin(ph + 1.0)
        field += np.exp(-((x - lx) ** 2 + (y - cy) ** 2) / (rad * rad))
    field += 0.9 * np.exp(-((x / 19.0) ** 2 + ((y - 38.0) / 13.0) ** 2))  # its full middle: no gap between lobes
    smooth = field.copy()  # its light from the lobes alone (no holes where the noise dips)
    field += 0.2 * (n - 0.5)
    froth = np.clip((field - 0.45) * 6.0, 0.0, 1.0)
    above = shifted(smooth, 0, 2 * K)
    field_l = smooth
    # lit from above as one mass (brightest on its top), each lobe's top a little brighter still (never a dark hole)
    lit = np.clip(1.0 - (y - 16.0) / 38.0, 0.0, 1.0) * 0.75 + np.clip((field_l - above) * 4.0, 0.0, 0.25)
    fade = np.clip((58.0 - y) / 12.0, 0.0, 1.0)  # melting into the column below
    tone = 0.5 + 0.5 * lit + 0.08 * (n - 0.5)
    rgb = ramp_of(L["ramp"], np.clip(tone, 0, 1))
    rgb = mix(rgb, L["line"], np.clip((lit - 0.6) * 2.0, 0, 1) * 0.9)
    alpha = froth * fade  # opaque: what is behind it never shows through as dark spots
    for i in range(12):  # drops: thrown up and out from the froth, falling back
        vx = (0.3 + 0.7 * r.random()) * (1 if i % 2 else -1)
        ph = ((k / N) + i / 12.0) % 1.0
        cx, cy = vx * 26.0 * ph, 22.0 - 16.0 * ph + 40.0 * ph * ph
        rad = 1.0 + 1.6 * (1.0 - ph) * (0.6 + 0.4 * r.random())
        d = np.hypot(x - cx, (y - cy) * 0.85) / rad
        drop = np.clip(1.0 - d, 0.0, 1.0)
        c = mix(np.broadcast_to(np.array(L["ramp"][3], np.float32), (S, S, 3)).copy(), L["line"], drop)
        rgb, alpha = over(rgb, alpha, c, np.clip(drop * 2.5, 0, 1) * (0.95 - 0.5 * ph))
    return rgba(np.clip(rgb, 0, 255), np.clip(alpha, 0, 1))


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


MAKERS = {"column": column, "mouth": mouth, "crown": crown, "crest": crest}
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
