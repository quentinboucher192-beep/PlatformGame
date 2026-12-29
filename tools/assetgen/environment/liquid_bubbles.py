#!/usr/bin/env python3
"""Lot E (2.236): the textures of the bubbles of liquid (objects « liquid » whose « forme » is not « bassin »:
game/gameplay/LiquidShape.h, drawn by drawLiquidBubble in game/gameplay/LiquidBubble.cpp).

One sheet for the four liquids of the objects « liquid » (acid, water, lava, icewater), deterministic (fixed seeds,
numpy only), frames of 64 × 64 in cells of 68 × 68 (a gutter of 2 pixels around each frame repeats it: the texture
filter never reads the next frame), three rows per liquid, 8 frames that loop:

    <kind>_body    its inside (tiles in x and y), a pattern that moves in place: the water's caustics and its air
                   beads, the frost of the icy water and its glints, the acid's volutes, the lava's convection cells
    <kind>_rim     its membrane (tiles in x): a bright line on row 32 (the outline of the shape), its glow fading
                   out above (outside, rows 20..32) and its skin fading in below (inside, rows 32..46), shimmering
    <kind>_glint   the light it catches (not tiled, centred): a crescent of reflection and a spark, twinkling

    sprites/objects/liquid_bubbles.png + animations/liquid_bubbles.json

    python3 tools/assetgen/environment/liquid_bubbles.py                       # writes the two files (×1)
    python3 tools/assetgen/environment/liquid_bubbles.py --check               # 0: the files are the generator's
    python3 tools/assetgen/environment/liquid_bubbles.py --scale 4 --out DIR   # the same sheet ×4, out of the repository

`--check` renders the sheet twice (the same bytes) and compares the JSON bytes and the PNG pixels with the files on
disk (tests/test_liquid_bubbles.cpp runs it). The ×4 never enters the repository: it is proposed on the site
(docs/ASSET_OVERRIDES.md § 8), at DIR/sprites/objects/liquid_bubbles.png."""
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

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), "assets")
F = 64            # a frame, in logical pixels (its cell: F + 2 * GUT)
GUT = 2           # the gutter around each frame (LiquidBubble.cpp: kGutter)
N = 8             # frames of a loop
RIM = 32          # the membrane's row in the rim frames (LiquidBubble.cpp: kRimRow)
KINDS = ["acid", "water", "lava", "icewater"]
ROWS = [("body", 8), ("rim", 10), ("glint", 6)]
PNG = "sprites/objects/liquid_bubbles.png"
JSON = "animations/liquid_bubbles.json"
TAU = 2 * math.pi

# Each liquid: its colours from the deepest to the lightest, its alpha inside, its membrane's line and glow.
LOOKS = {
    "water": {"ramp": [(14, 52, 120), (28, 104, 188), (70, 170, 236), (176, 236, 255)], "alpha": (150, 205),
              "line": (210, 248, 255), "halo": (90, 200, 255), "seed": 9101},
    "icewater": {"ramp": [(40, 86, 150), (86, 150, 214), (160, 214, 248), (236, 252, 255)], "alpha": (150, 200),
                 "line": (240, 252, 255), "halo": (150, 220, 255), "seed": 9201},
    "acid": {"ramp": [(16, 58, 20), (52, 140, 34), (128, 220, 60), (226, 255, 170)], "alpha": (185, 230),
             "line": (226, 255, 160), "halo": (157, 255, 58), "seed": 9301},
    "lava": {"ramp": [(84, 10, 4), (196, 52, 10), (255, 140, 36), (255, 236, 150)], "alpha": (236, 252),
             "line": (255, 236, 170), "halo": (255, 120, 40), "seed": 9401},
}


# ------------------------------------------------------------------------------------- tools
def noise(size, cell, seed):
    """Smooth value noise in [0, 1] that tiles on a `size` square (cell divides size)."""
    r = np.random.default_rng(seed)
    g = max(1, size // cell)
    grid = r.random((g, g)).astype(np.float32)
    xs = np.arange(size, dtype=np.float32) / (size / g)
    x0 = np.floor(xs).astype(int)
    fx = xs - x0
    fx = fx * fx * (3 - 2 * fx)
    x0 %= g
    x1 = (x0 + 1) % g
    a = grid[x0][:, x0] * (1 - fx[None, :]) + grid[x0][:, x1] * fx[None, :]
    b = grid[x1][:, x0] * (1 - fx[None, :]) + grid[x1][:, x1] * fx[None, :]
    return a * (1 - fx[:, None]) + b * fx[:, None]


def fbm(size, cells, seed):
    out, amp, norm = np.zeros((size, size), np.float32), 1.0, 0.0
    for k, c in enumerate(cells):
        out += amp * noise(size, c, seed + 31 * k)
        norm += amp
        amp *= 0.55
    return out / norm


def ramp_of(stops, t):
    s = np.array(stops, np.float32)
    t = np.clip(t, 0.0, 1.0) * (len(s) - 1)
    i = np.clip(np.floor(t).astype(int), 0, len(s) - 2)
    f = (t - i)[..., None]
    return s[i] * (1 - f) + s[i + 1] * f


def rgba(rgb, alpha):
    out = np.zeros(rgb.shape[:2] + (4,), np.uint8)
    out[..., :3] = np.clip(np.round(rgb), 0, 255).astype(np.uint8)
    out[..., 3] = np.clip(np.round(alpha * 255.0), 0, 255).astype(np.uint8)
    return out


def shifted(a, dx, dy):
    """`a` moved by (dx, dy) pixels, wrapping (a whole loop moves it by a whole tile: it loops)."""
    return np.roll(np.roll(a, int(round(dy)), axis=0), int(round(dx)), axis=1)


def soft_disc(S, cx, cy, r):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    d = np.sqrt((xx + 0.5 - cx) ** 2 + (yy + 0.5 - cy) ** 2)
    return np.clip(1.0 - d / max(r, 1e-3), 0.0, 1.0)


# ------------------------------------------------------------------------------------- the rows
def body(kind, k, K):
    """Its inside: two layers of tiled noise sliding against each other (a whole tile per loop), the liquid's
    features over them."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"]
    step = S // N
    a = shifted(fbm(S, [16 * K, 8 * K, 4 * K], seed), step * k, 0)
    b = shifted(fbm(S, [32 * K, 16 * K, 8 * K], seed + 7), 0, -step * k)
    t = 0.55 * a + 0.45 * b
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    if kind in ("water", "icewater"):
        # Caustics: the bright lines where two waves cross.
        c = 1.0 - np.abs(a - b) * 6.0
        caust = np.clip(c, 0.0, 1.0) ** 3
        shade = 0.25 + 0.55 * t + 0.45 * caust
        alpha = (L["alpha"][0] + (L["alpha"][1] - L["alpha"][0]) * t) / 255.0
        rgb = ramp_of(L["ramp"], shade)
        r = np.random.default_rng(seed + 100)
        if kind == "water":
            # Beads of air rising (a whole tile per loop): small rings, lighter inside.
            for _ in range(5):
                bx, by, br = r.random() * S, r.random() * S, (1.2 + r.random() * 1.6) * K
                cy = (by - step * k * 1.0) % S
                for ox in (-S, 0, S):
                    for oy in (-S, 0, S):
                        d = soft_disc(S, bx + ox, cy + oy, br)
                        rgb = rgb * (1 - d[..., None] * 0.6) + np.array(L["ramp"][3], np.float32) * d[..., None] * 0.6
                        alpha = np.maximum(alpha, d * 0.9)
        else:
            # Frost: needles of ice drifting, and glints that come and go.
            for i in range(6):
                bx, by = r.random() * S, r.random() * S
                tw = 0.5 + 0.5 * math.sin(TAU * (k / N + i / 6.0))
                for ox in (-S, 0, S):
                    for oy in (-S, 0, S):
                        dx, dy = np.abs(xx + 0.5 - bx - ox), np.abs(yy + 0.5 - by - oy)
                        star = np.clip(1.0 - (np.minimum(dx, dy) * 2.0 + np.maximum(dx, dy) * 0.35) / K, 0.0, 1.0) * tw
                        rgb = rgb * (1 - star[..., None]) + np.array(L["line"], np.float32) * star[..., None]
                        alpha = np.maximum(alpha, star)
        return rgba(rgb, alpha)
    if kind == "acid":
        # Volutes: the noise folded into soft bands, a few bubbles.
        v = 0.5 + 0.5 * np.sin(TAU * (t * 3.0 + a))
        shade = 0.2 + 0.55 * v * t + 0.3 * t
        rgb = ramp_of(L["ramp"], shade)
        alpha = (L["alpha"][0] + (L["alpha"][1] - L["alpha"][0]) * v) / 255.0
        r = np.random.default_rng(seed + 100)
        for _ in range(4):
            bx, by, br = r.random() * S, r.random() * S, (1.5 + r.random() * 2.0) * K
            cy = (by - step * k) % S
            for ox in (-S, 0, S):
                for oy in (-S, 0, S):
                    d = soft_disc(S, bx + ox, cy + oy, br)
                    ring = np.clip(1.0 - np.abs(d - 0.35) * 4.0, 0.0, 1.0)
                    rgb = rgb * (1 - ring[..., None] * 0.8) + np.array(L["ramp"][3], np.float32) * ring[..., None] * 0.8
        return rgba(rgb, alpha)
    # Lava: convection cells, dark where it cools, bright seams between them.
    cells = 1.0 - np.abs(a - 0.5) * 2.0
    seam = np.clip((cells - 0.75) * 4.0, 0.0, 1.0)
    shade = 0.15 + 0.6 * b + 0.45 * seam
    rgb = ramp_of(L["ramp"], shade)
    alpha = (L["alpha"][0] + (L["alpha"][1] - L["alpha"][0]) * b) / 255.0
    return rgba(rgb, alpha)


def rim(kind, k, K):
    """Its membrane: a bright line on row RIM, a glow outside (above), its skin inside (below), shimmering along it."""
    S = F * K
    L = LOOKS[kind]
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    v = (yy + 0.5) / K - RIM  # logical rows from the line: < 0 outside, > 0 inside
    step = S // N
    shim = shifted(noise(S, 16 * K, L["seed"] + 50), step * k, 0)
    shim2 = shifted(noise(S, 8 * K, L["seed"] + 51), -step * k, 0)
    s = 0.55 + 0.45 * (0.6 * shim + 0.4 * shim2)
    line = np.exp(-(v / 1.3) ** 2)
    halo = np.where(v < 0, np.exp(-((-v) / 4.5) ** 2), 0.0) * 0.55
    skin = np.where(v >= 0, np.exp(-(np.maximum(v, 0.0) / 6.0) ** 1.5), 0.0) * 0.6
    lc, hc = np.array(L["line"], np.float32), np.array(L["halo"], np.float32)
    if kind == "water":
        # A soap-film shimmer along it: a hue drifting from cyan to violet to gold.
        ph = TAU * ((xx + 0.5) / S + k / N)
        tint = np.stack([0.65 + 0.35 * np.sin(ph), 0.8 + 0.2 * np.sin(ph + 2.1), 0.9 + 0.1 * np.sin(ph + 4.2)], -1)
        hc = hc * tint
    w = line[..., None] * lc + (halo[..., None] + skin[..., None]) * hc * (1.0 - line[..., None])
    total = np.clip(line + halo + skin, 0.0, 1.0) * s
    rgb = w / np.maximum(1e-3, (line + halo + skin))[..., None]
    rgb = np.where(np.isfinite(rgb), rgb, 0.0)
    return rgba(rgb, total * np.where(np.abs(v) > 15, 0.0, 1.0))


def glint(kind, k, K):
    """The light it catches: a crescent of reflection (its upper left) and a spark, twinkling."""
    S = F * K
    L = LOOKS[kind]
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    x, y = (xx + 0.5) / K - 32, (yy + 0.5) / K - 32
    d = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    arc = np.exp(-((d - 22.0) / 2.6) ** 2) * np.clip(np.cos(ang + 2.36) * 1.6 - 0.6, 0.0, 1.0)
    tw = 0.6 + 0.4 * math.sin(TAU * k / N)
    sx, sy = -9.0, -13.0
    sd = np.sqrt((x - sx) ** 2 + (y - sy) ** 2)
    spark = np.exp(-(sd / 2.2) ** 2) + np.exp(-(np.abs(x - sx) * 3.0 + np.abs(y - sy) * 0.4) / 1.6) * 0.5 * tw \
        + np.exp(-(np.abs(y - sy) * 3.0 + np.abs(x - sx) * 0.4) / 1.6) * 0.5 * tw
    a = np.clip(arc * (0.75 + 0.25 * tw) + spark * tw, 0.0, 1.0)
    rgb = np.broadcast_to(np.array(L["line"], np.float32), (S, S, 3)).copy()
    return rgba(rgb, a)


MAKERS = {"body": body, "rim": rim, "glint": glint}
WRAPS = {"body": (True, True), "rim": (True, False), "glint": (False, False)}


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
        return errs + [f"{PNG} / {JSON} missing (python3 tools/assetgen/environment/liquid_bubbles.py)"]
    with open(jp, "rb") as f:
        if f.read() != a[1]:
            errs.append(f"{JSON}: not the generator's output (regenerate)")
    if not same_pixels(pp, build()[0]):
        errs.append(f"{PNG}: not the generator's output (regenerate)")
    return errs


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--out", default=None)
    args = ap.parse_args()
    if args.check:
        problems = check()
        for p in problems:
            print(p)
        sys.exit(1 if problems else 0)
    if args.scale != 1 and not args.out:
        sys.exit("--scale K needs --out DIR (a ×K sheet never enters the repository)")
    for path in generate(args.scale, args.out or ASSETS):
        print("wrote " + path)
