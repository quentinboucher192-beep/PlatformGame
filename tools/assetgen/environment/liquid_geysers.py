#!/usr/bin/env python3
"""Simulation 47: the textures of the geysers (objects « geyser ») and of the crests of the pools with waves (objects
« liquid » whose « swell » is set): game/gameplay/LiquidJets.h, drawn by game/gameplay/LiquidJetsDraw.cpp.

One sheet for the four liquids the objects know (acid, water, lava, icewater), deterministic (fixed seeds, numpy only),
frames of 64 × 64 in cells of 68 × 68 (a gutter of 2 pixels around each frame repeats it: the texture filter never
reads the next frame), four rows per liquid, 8 frames that loop:

    <kind>_column  the column (tiles in y, stretched to its width): the liquid rushing up, streaks and the liquid's own
                   features sliding a whole tile up each loop, its sides frayed and wavering
    <kind>_mouth   the mouth (not tiled, its bottom on the ground or the pool's floor): a mound of liquid heaving,
                   bubbles swelling and bursting, its glow
    <kind>_crown   the spray at the top of the jet (not tiled): a cap of liquid and drops thrown up and out, falling
    <kind>_crest   the foam of a wave's crest (tiles in x): a bright frothy line on row 32, flecks above and below

    sprites/objects/liquid_geysers.png + animations/liquid_geysers.json

    python3 tools/assetgen/environment/liquid_geysers.py              # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/liquid_geysers.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/liquid_geysers.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/...

The ×4 never enters the repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8), under DIR with the very
paths of the game's assets (DIR/sprites/objects/liquid_geysers.png). Its colours are those of the bubbles of the same
liquids (liquid_bubbles.py: LOOKS); its pictures are its own."""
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
KINDS = ["acid", "water", "lava", "icewater"]
ROWS = [("column", 12), ("mouth", 10), ("crown", 12), ("crest", 8)]
PNG = "sprites/objects/liquid_geysers.png"
JSON = "animations/liquid_geysers.json"
TAU = 2 * math.pi
SEED = 4700       # added to each liquid's seed (other pictures than its bubbles')


def grid(S):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    return xx, yy


def column(kind, k, K):
    """The jet: streaks rushing up (a whole tile per loop), the liquid's features over them, its sides frayed."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED
    step = S // N
    xx, yy = grid(S)
    # Streaks: noise stretched along y (few cells across, many along), moving up a whole tile per loop.
    streak = shifted(fbm(S, [8 * K, 4 * K], seed), 0, -step * k)
    streak = 0.6 * streak + 0.4 * shifted(fbm(S, [16 * K, 8 * K], seed + 3), 0, -2 * step * k)
    across = (xx + 0.5) / S  # 0..1 across the column
    core = np.sin(np.pi * across) ** 0.6  # thick in its middle
    wob = shifted(noise(S, 16 * K, seed + 9), 0, -step * k)
    edge = np.clip((np.minimum(across, 1 - across) * 64 - 1.0 - 4.0 * wob) / 6.0, 0.0, 1.0)
    shade = 0.25 + 0.45 * streak + 0.35 * core
    if kind == "lava":
        seam = np.clip((1.0 - np.abs(streak - 0.5) * 2.0 - 0.7) * 3.5, 0.0, 1.0)
        shade = 0.2 + 0.45 * streak * core + 0.5 * seam
    elif kind == "acid":
        shade = 0.2 + 0.4 * core + 0.35 * (0.5 + 0.5 * np.sin(TAU * (streak * 2.5 + across)))
    rgb = ramp_of(L["ramp"], shade)
    lo, hi = L["alpha"]
    alpha = (lo + (hi - lo) * core) / 255.0 * edge
    # Light froth along its sides (white water, pale fizz, bright crust), rising with it.
    froth = np.clip(1.0 - edge * 1.4, 0.0, 1.0) * (edge > 0.02) * (0.4 + 0.6 * streak)
    light = np.array(L["ramp"][3], np.float32)
    rgb = rgb * (1 - froth[..., None] * 0.7) + light * froth[..., None] * 0.7
    if kind in ("water", "icewater"):
        r = np.random.default_rng(seed + 100)
        for _ in range(6):  # beads of air racing up
            bx, by, br = (0.2 + 0.6 * r.random()) * S, r.random() * S, (1.0 + r.random() * 1.4) * K
            cy = (by - 2 * step * k) % S
            for oy in (-S, 0, S):
                d = soft_disc(S, bx, cy + oy, br)
                rgb = rgb * (1 - d[..., None] * 0.6) + light * d[..., None] * 0.6
                alpha = np.maximum(alpha, d * 0.8)
    return rgba(rgb, alpha)


def mouth(kind, k, K):
    """The mouth: a heaving mound on its floor (rows 36..64), bubbles swelling and bursting over it."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED + 20
    xx, yy = grid(S)
    x, y = (xx + 0.5) / K - 32, (yy + 0.5) / K
    heave = 3.0 * math.sin(TAU * k / N)
    top = 44 - heave - 6.0 * np.cos(np.clip(x / 30.0, -1, 1) * np.pi / 2)  # a low dome
    inside = np.clip((y - top) / 3.0, 0.0, 1.0) * np.clip((31.5 - np.abs(x)) / 4.0, 0.0, 1.0)
    n = fbm(S, [16 * K, 8 * K], seed)
    n = shifted(n, (S // N) * k, 0)
    shade = 0.3 + 0.5 * n + 0.25 * np.clip(1.0 - (y - top) / 14.0, 0.0, 1.0)
    rgb = ramp_of(L["ramp"], shade)
    alpha = inside * (L["alpha"][1] / 255.0)
    light = np.array(L["ramp"][3], np.float32)
    r = np.random.default_rng(seed + 1)
    for i in range(5):  # bubbles: each swells over the loop from its own moment, then bursts into a ring
        bx = (r.random() - 0.5) * 44
        life = ((k / N) + i / 5.0) % 1.0
        rad = (1.5 + 5.5 * life)
        cy = 44 - heave - rad * 0.6
        d = np.sqrt((x - bx) ** 2 + (y - cy) ** 2)
        if life < 0.8:
            ring = np.clip(1.0 - np.abs(d - rad) / 1.1, 0.0, 1.0)
            fill = np.clip(1.0 - d / rad, 0.0, 1.0) * 0.5
        else:  # it bursts: a thin ring, wider, fading
            ring = np.clip(1.0 - np.abs(d - rad * 1.5) / 0.8, 0.0, 1.0) * (1.0 - (life - 0.8) / 0.2)
            fill = np.zeros_like(d)
        b = np.clip(ring + fill, 0.0, 1.0)
        rgb = rgb * (1 - b[..., None] * 0.75) + light * b[..., None] * 0.75
        alpha = np.maximum(alpha, b * 0.9)
    glow = np.exp(-((x / 26.0) ** 2 + ((y - 50) / 12.0) ** 2)) * 0.35
    rgb = rgb * (1 - glow[..., None]) + np.array(L["halo"], np.float32) * glow[..., None]
    alpha = np.maximum(alpha, glow * 0.6)
    return rgba(rgb, alpha)


def crown(kind, k, K):
    """The spray at the top: a cap of liquid (rows 30..64 in its middle) and drops thrown up and out, falling back."""
    S = F * K
    L = LOOKS[kind]
    seed = L["seed"] + SEED + 40
    xx, yy = grid(S)
    x, y = (xx + 0.5) / K - 32, (yy + 0.5) / K
    puff = 2.5 * math.sin(TAU * k / N)
    capr = 20.0 + puff
    d = np.sqrt((x / 1.25) ** 2 + ((y - 50) / 1.0) ** 2)
    n = shifted(fbm(S, [16 * K, 8 * K], seed), 0, -(S // N) * k)
    cap = np.clip((capr - d + 3.0 * (n - 0.5)) / 3.0, 0.0, 1.0) * np.clip((y - 26.0) / 4.0, 0.0, 1.0)
    shade = 0.35 + 0.45 * n + 0.25 * np.clip(1.0 - d / capr, 0.0, 1.0)
    rgb = ramp_of(L["ramp"], shade)
    alpha = cap * (L["alpha"][1] / 255.0)
    light = np.array(L["ramp"][3], np.float32)
    r = np.random.default_rng(seed + 1)
    for i in range(9):  # drops: a parabola each, from the cap's top, over the loop (offset per drop)
        vx = (r.random() - 0.5) * 2.0
        ph = ((k / N) + i / 9.0) % 1.0
        dx = vx * 26.0 * ph
        dy = -28.0 * ph + 30.0 * ph * ph
        cx, cy = dx, 34.0 + dy
        rad = 1.2 + 1.4 * (1.0 - ph)
        drop = np.clip(1.0 - np.sqrt((x - cx) ** 2 + (y - cy) ** 2) / rad, 0.0, 1.0)
        rgb = rgb * (1 - drop[..., None]) + light * drop[..., None]
        alpha = np.maximum(alpha, drop * (0.95 - 0.4 * ph))
    rim = np.clip(1.0 - np.abs(d - capr) / 1.6, 0.0, 1.0) * cap
    rgb = rgb * (1 - rim[..., None] * 0.6) + np.array(L["line"], np.float32) * rim[..., None] * 0.6
    return rgba(rgb, alpha)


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
