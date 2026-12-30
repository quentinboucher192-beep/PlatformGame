#!/usr/bin/env python3
"""Simulation 50: the texture of the crusher blocks (objects « crusher », game/gameplay/entities/CrusherEntity.h).

One sheet, deterministic (numpy only, fixed seeds): frames of 48 × 48 in cells of 52 × 52 (a gutter of 2 pixels around
each frame repeats its edge), 8 frames that loop, two rows per look:

    <look>      the block at rest: its plates, its rivets or cracks, a faint glow breathing in its seams
    <look>_hot  the same block blazing (drawn over the first while it shakes and slams, fading as it holds)

The looks, in this order (the rows the entity reads): forge (cast iron of the Forge noyée, ember seams), basalt (dark
stone, veins of lava), steel (plates of steel, cold lights). A frame is drawn in nine parts (corners of 16, its sides and
middle tiled by 16): its middle and the middles of its sides repeat seamlessly by 16 pixels.

    sprites/objects/crusher.png + animations/crusher.json

    python3 tools/assetgen/environment/crusher.py              # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/crusher.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/crusher.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/crusher.png

The ×4 never enters the repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8)."""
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
from png_close import same_pixels  # noqa: E402

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), "assets")
F = 48
GUT = 2
N = 8
P = 16.0  # the period of everything tiled
PNG = "sprites/objects/crusher.png"
JSON = "animations/crusher.json"
TAU = 2 * math.pi

LOOKS = {
    "forge": {"seed": 4901, "base": (62, 54, 58), "light": (128, 112, 110), "dark": (24, 20, 24),
              "glow": (255, 128, 42), "hot": (255, 196, 96), "kind": "plates"},
    "basalt": {"seed": 4902, "base": (48, 44, 50), "light": (96, 90, 96), "dark": (16, 14, 18),
               "glow": (255, 92, 30), "hot": (255, 170, 70), "kind": "cracks"},
    "steel": {"seed": 4903, "base": (78, 88, 102), "light": (170, 186, 204), "dark": (30, 36, 46),
              "glow": (90, 200, 255), "hot": (200, 240, 255), "kind": "plates"},
}
ORDER = ["forge", "basalt", "steel"]


def periodic_noise(xx, yy, seed, terms=7, top=3):
    """A smooth noise of period P in x and y (integer frequencies): its tiles of 16 repeat exactly."""
    r = np.random.default_rng(seed)
    out = np.zeros_like(xx)
    for _ in range(terms):
        fx, fy = int(r.integers(-top, top + 1)), int(r.integers(1, top + 1))
        ph = r.random() * TAU
        amp = 1.0 / math.hypot(fx, fy)
        out += amp * np.sin(TAU * (fx * xx + fy * yy) / P + ph)
    out -= out.min()
    return out / max(out.max(), 1e-6)


def frame(look, k, hot, K):
    L = LOOKS[look]
    S = F * K
    c = (np.arange(S, dtype=np.float32) + 0.5) / K
    xx, yy = np.meshgrid(c, c)
    n = periodic_noise(xx, yy, L["seed"])
    n2 = periodic_noise(xx, yy, L["seed"] + 7, terms=9, top=4)
    base = np.array(L["base"], np.float32)
    rgb = np.broadcast_to(base, (S, S, 3)).copy()
    rgb *= (0.85 + 0.3 * n2)[..., None]
    # Distance to the frame's edge (its border lives in the 16 of the corners and sides only).
    dl, dr, dt, db = xx, F - xx, yy, F - yy
    edge = np.minimum(np.minimum(dl, dr), np.minimum(dt, db))
    # A bevel: lit from the top left, shaded at the bottom right, 3 px wide; a dark line outside it.
    bevel = np.clip(1.0 - edge / 3.0, 0.0, 1.0)
    lit = np.where(np.minimum(dl, dt) < np.minimum(dr, db), 1.0, -1.0)
    light = np.array(L["light"], np.float32)
    dark = np.array(L["dark"], np.float32)
    rgb = np.where((bevel * (lit > 0))[..., None] > 0, rgb + (light - rgb) * (bevel * 0.8)[..., None], rgb)
    rgb = np.where((bevel * (lit < 0))[..., None] > 0, rgb + (dark - rgb) * (bevel * 0.8)[..., None], rgb)
    rgb = np.where((edge < 1.0)[..., None], dark, rgb)
    seam = np.zeros((S, S), np.float32)
    if L["kind"] == "plates":
        # Plates of 16: their joints (a groove on the tile's borders), rivets at each plate's corners.
        gx = np.minimum(np.mod(xx, P), P - np.mod(xx, P))
        gy = np.minimum(np.mod(yy, P), P - np.mod(yy, P))
        groove = np.clip(1.0 - np.minimum(gx, gy) / 1.2, 0.0, 1.0) * (edge > 3.0)
        rgb = rgb * (1.0 - 0.45 * groove)[..., None]
        seam = np.maximum(seam, groove)
        rx = np.mod(xx - 4.0, P) - 0.0
        ry = np.mod(yy - 4.0, P) - 0.0
        for cx, cy in ((0.0, 0.0), (8.0, 8.0)):
            d = np.hypot(np.minimum(np.abs(rx - cx), P - np.abs(rx - cx)), np.minimum(np.abs(ry - cy), P - np.abs(ry - cy)))
            rivet = np.clip(1.6 - d, 0.0, 1.0) * (edge > 4.0)
            shade = np.clip(0.5 + 0.5 * ((rx - cx) * -0.5 + (ry - cy) * -0.5), 0.0, 1.0)
            rgb = rgb + (light - rgb) * (rivet * shade * 0.9)[..., None]
            rgb = rgb * (1.0 - 0.3 * rivet * (1 - shade))[..., None]
    else:
        # Cracks: the ridges of a noise of period 16 (thin, wandering), veins of lava in them.
        nc = periodic_noise(xx, yy, L["seed"] + 13, terms=5, top=2)
        ridge = 1.0 - np.abs(2.0 * nc - 1.0)
        crack = np.clip((ridge - 0.9) / 0.1, 0.0, 1.0) * (edge > 2.5)
        rgb = rgb * (1.0 - 0.6 * crack)[..., None]
        seam = np.maximum(seam, crack)
    # Its glow: breathing in the seams (a phase of its own along them), all of it blazing when hot.
    phase = TAU * k / N + TAU * n2
    breath = 0.5 + 0.5 * np.sin(phase)
    g = np.array(L["glow"], np.float32)
    h = np.array(L["hot"], np.float32)
    if hot:
        heat = 0.55 + 0.45 * breath
        rgb = rgb + (g - rgb) * (0.35 * heat)[..., None]  # the whole face reddening
        w = np.clip(seam * (0.8 + 0.4 * breath), 0.0, 1.0)
        rgb = rgb + (h - rgb) * w[..., None]
        alpha = np.clip(0.55 + 0.45 * seam, 0.0, 1.0) * (edge >= 0.0)
        rgb = np.clip(rgb, 0, 255)
        return np.dstack([rgb, alpha * 255.0]).astype(np.uint8)
    w = seam * (0.25 + 0.35 * breath)
    rgb = rgb + (g - rgb) * w[..., None]
    rgb = np.clip(rgb, 0, 255)
    return np.dstack([rgb, np.full((S, S), 255.0)]).astype(np.uint8)


def build(K=1):
    C = (F + 2 * GUT) * K
    g = GUT * K
    rows = [(look, hot) for look in ORDER for hot in (False, True)]
    sheet = np.zeros((C * len(rows), C * N, 4), np.uint8)
    clips = {}
    for row, (look, hot) in enumerate(rows):
        for k in range(N):
            img = np.pad(frame(look, k, hot, K), ((g, g), (g, g), (0, 0)), mode="edge")
            sheet[row * C:(row + 1) * C, k * C:(k + 1) * C] = img
        clips[look + ("_hot" if hot else "")] = {"row": row, "count": N, "fps": 8, "loop": True}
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
        return errs + [f"{PNG} / {JSON} missing (python3 tools/assetgen/environment/crusher.py)"]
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
