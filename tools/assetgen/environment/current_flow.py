#!/usr/bin/env python3
"""2.241 (Les Lacs du dessous): the textures of the straight currents and of the jets (an object « current » whose
« dir » is right, left, up or down: game/gameplay/entities/Mechanics3.cpp, CurrentEntity::render). The whirlpools have
their own (whirlpools.py).

One sheet, deterministic (numpy only, a fixed integer hash), tiles of 64 × 64 in cells of 68 × 68 (a gutter of
2 pixels around each tile repeats it, wrapped: they are laid side by side over the current's frame), three rows of
8 frames that loop. Pixel art in flat colours, those of the game's water (game/gameplay/LiquidBody.cpp:
liquidPoolLook, « water »), half seen through — it lies over the water, or the air of a wind:

    flow_h    streaks of light and foam carried to the right, with fine bubbles (the game mirrors it for « left »);
              each frame moves them 8 pixels: the 8 frames are one tile
    flow_v    the same carried up (mirrored upside down for « down »)
    bubbles   a jet between two beats: bubbles welling up and wobbling, more as it comes (the game fades them in)

    sprites/objects/current_flow.png + animations/current_flow.json
    server/site/current-flow-art.js      (the site's level editor: the first frame of each row, as tiles)

    python3 tools/assetgen/environment/current_flow.py              # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/current_flow.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/current_flow.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/...

The ×4 is the same drawing made at that resolution (every streak and bubble drawn there), not its pixels enlarged. It
never enters the repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8)."""
import argparse
import base64
import io
import json
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
from png_close import same_pixels  # noqa: E402

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), "assets")
T = 64            # a tile (CurrentEntity::render: kFlowTile)
GUT = 2
N = 8             # frames of a loop: a streak moves T / N pixels a frame
SITE_JS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), "server", "site", "current-flow-art.js")
PNG = "sprites/objects/current_flow.png"
JSON = "animations/current_flow.json"

PALETTE = np.array([
    (57, 240, 216, 92),    # 0 the light carried
    (150, 236, 226, 128),  # 1 lit water
    (214, 246, 240, 168),  # 2 foam
    (250, 255, 255, 200),  # 3 the brightest foam, a bubble's glint
    (26, 128, 122, 110),   # 4 a bubble's rim in shadow
], np.uint8)


def hashes(n, salt):
    """n values in [0, 1), the same on every machine (integer arithmetic)."""
    i = np.arange(n, dtype=np.int64) + salt * 7919
    h = (i * 374761393 + 668265263) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF).astype(np.float64) / 65536.0


def put(img, x, y, K, c):
    """A logical pixel (x, y) of the tile, wrapped, at ×K."""
    S = T * K
    x0, y0 = int(round(x * K)) % S, int(round(y * K)) % S
    img[y0:y0 + K, x0:x0 + K] = c
    if y0 + K > S:
        img[0:y0 + K - S, x0:x0 + K] = c


def flow(k, K):
    """Streaks moving to the right (frame k), palette indices (-1: nothing)."""
    S = T * K
    img = np.full((S, S), -1, np.int32)
    n = 22
    hx, hy, hl, hc = hashes(n, 1), hashes(n, 2), hashes(n, 3), hashes(n, 4)
    for i in range(n):
        y = int(hy[i] * T)
        length = 6 + int(hl[i] * 14)
        x0 = hx[i] * T + k * T / N
        col = 0 if hc[i] < 0.45 else 1 if hc[i] < 0.8 else 2
        for d in range(length):
            # The head of a streak is the brightest, its tail thins into the light.
            c = col if d < length * 0.6 else min(col + 1, 3)
            for sub in range(K):  # drawn at ×K: whole thin lines, not enlarged dashes
                xs = (x0 + d + sub / K) * K
                img[(y * K):(y * K) + max(1, K // 2 + (1 if c >= 2 else 0)), int(xs) % S] = c
    # Fine bubbles carried along.
    m = 7
    bx, by, bs = hashes(m, 5), hashes(m, 6), hashes(m, 7)
    for i in range(m):
        x = bx[i] * T + k * T / N * 1.25
        y = by[i] * T + 1.5 * np.sin((k / N + bs[i]) * 2 * np.pi)
        put(img, x, y, K, 3)
        put(img, x + 1, y, K, 4)
        put(img, x, y + 1, K, 4)
    return img


def bubbles(k, K):
    """Bubbles welling up (frame k)."""
    S = T * K
    img = np.full((S, S), -1, np.int32)
    n = 14
    bx, by, br, bw = hashes(n, 11), hashes(n, 12), hashes(n, 13), hashes(n, 14)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float64)
    for i in range(n):
        r = 1.0 + br[i] * 2.2
        cx = bx[i] * T + 1.2 * np.sin((k / N + bw[i]) * 2 * np.pi)
        cy = (by[i] * T - k * T / N) % T
        for ox in (-T, 0, T):
            for oy in (-T, 0, T):
                d = np.hypot((xx + 0.5) / K - (cx + ox), (yy + 0.5) / K - (cy + oy))
                rim = (d <= r) & (d > r - max(0.8, 1.0 / K))
                img[rim] = 4 if r > 1.6 else 2
                glint = np.hypot((xx + 0.5) / K - (cx + ox - r * 0.35), (yy + 0.5) / K - (cy + oy - r * 0.35)) < max(0.5, r * 0.3)
                img[glint & (d < r)] = 3
    return img


ROWS = [("flow_h", lambda k, K: flow(k, K)), ("flow_v", lambda k, K: np.rot90(flow(k, K))), ("bubbles", bubbles)]


def paint(idx):
    out = np.zeros(idx.shape + (4,), np.uint8)
    m = idx >= 0
    out[m] = PALETTE[idx[m]]
    return out


def build(K=1):
    C = (T + 2 * GUT) * K
    g = GUT * K
    sheet = np.zeros((C * len(ROWS), C * N, 4), np.uint8)
    clips = {}
    for row, (name, fn) in enumerate(ROWS):
        for k in range(N):
            sheet[row * C:(row + 1) * C, k * C:(k + 1) * C] = np.pad(paint(fn(k, K)), ((g, g), (g, g), (0, 0)), mode="wrap")
        clips[name] = {"row": row, "count": N, "fps": 12, "loop": True}
    C1 = T + 2 * GUT
    return sheet, {"texture": PNG, "frameWidth": C1, "frameHeight": C1, "pivot": [0, 0], "gutter": GUT, "clips": clips}


def png_bytes(a):
    buf = io.BytesIO()
    Image.fromarray(a, "RGBA").save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def encode(sheet, man):
    return png_bytes(sheet), (json.dumps(man, indent=2, ensure_ascii=False) + "\n").encode("utf-8")


def tile(sheet, row):
    C = T + 2 * GUT
    return sheet[row * C + GUT:row * C + GUT + T, GUT:GUT + T]


def site_js(sheet):
    """The site's editor: the first frame of each row, a tile it repeats over the current (server/site/editor.js)."""
    lines = ["// Generated by tools/assetgen/environment/current_flow.py (the game's sprites/objects/current_flow.png): do not edit.",
             "// The first frame of each row: a tile carried to the right (FLOW_H), up (FLOW_V), a jet's bubbles (BUBBLES)."]
    for row, (name, _) in enumerate(ROWS):
        lines.append(f'export const {name.upper()} = "data:image/png;base64,{base64.b64encode(png_bytes(tile(sheet, row))).decode()}";')
    return ("\n".join(lines) + "\n").encode("utf-8")


def generate(K=1, out=ASSETS):
    sheet, man = build(K)
    p, j = encode(sheet, man)
    written = []
    files = [(os.path.join(out, PNG), p)]
    if K == 1:
        files += [(os.path.join(out, JSON), j), (SITE_JS, site_js(sheet))]
    for path, data in files:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        written.append(path)
    return written


def check():
    errs = []
    sheet, man = build()
    a, b = encode(sheet, man), encode(*build())
    if a != b:
        errs.append(f"{PNG}: two renders differ (not deterministic)")
    jp, pp = os.path.join(ASSETS, JSON), os.path.join(ASSETS, PNG)
    if not (os.path.exists(jp) and os.path.exists(pp)):
        return errs + [f"{PNG} / {JSON} missing (python3 tools/assetgen/environment/current_flow.py)"]
    with open(jp, "rb") as f:
        if f.read() != a[1]:
            errs.append(f"{JSON}: not the generator's output (regenerate)")
    if not same_pixels(pp, sheet):
        errs.append(f"{PNG}: not the generator's output (regenerate)")
    if not os.path.exists(SITE_JS):
        return errs + ["server/site/current-flow-art.js missing (python3 tools/assetgen/environment/current_flow.py)"]
    with open(SITE_JS, encoding="utf-8") as f:
        have = f.read().splitlines()
    want = site_js(sheet).decode("utf-8").splitlines()
    if len(have) != len(want) or have[:2] != want[:2]:
        errs.append("server/site/current-flow-art.js: not the generator's output (regenerate)")
    else:
        for row, (name, _) in enumerate(ROWS):
            head = f'export const {name.upper()} = "data:image/png;base64,'
            line = have[2 + row]
            if not line.startswith(head) or not same_pixels(base64.b64decode(line[len(head):-2]), tile(sheet, row)):
                errs.append(f"server/site/current-flow-art.js: {name} is not the generator's (regenerate)")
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
