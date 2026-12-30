#!/usr/bin/env python3
"""2.241 (simulation 54, Les Lacs du dessous): the texture of the whirlpools (an object « current » whose « dir » is
« cw » or « ccw »: game/gameplay/entities/Mechanics3.cpp, CurrentEntity::render).

One sheet, deterministic (numpy only, no randomness but a fixed hash), frames of 160 × 160 in cells of 164 × 164 (a
gutter of 2 pixels around each frame repeats its edge), two rows of 12 frames that loop. A whirlpool seen from above
and a little aslant, in the colours of the game's water (game/gameplay/LiquidBody.cpp: liquidPoolLook, « water »):
a dark funnel at its middle, arms of lit water and of foam winding into it, flecks of foam carried round, a broken
lip of foam where the water tips over, its edge fraying into nothing (dithered) so that it lies on the water of the
pool. Drawn turning clockwise (the game mirrors it for « ccw »); its arms turn by a whole arm over the 12 frames, the
water near the eye twice as fast (two layers of arms).

    whirl_loose   a wide whirlpool that turns more than it draws in (« pull » under 0.5): 3 long arms, a small eye
    whirl_tight   a sucking whirlpool (« pull » 0.5 and more): 4 arms wound tight, a wide dark eye

    sprites/objects/whirlpool.png + animations/whirlpool.json      (the game)
    server/site/whirlpool-art.js                                    (the site's level editor: the first frame of each)

    python3 tools/assetgen/environment/whirlpools.py              # writes the three files (×1, in the repository)
    python3 tools/assetgen/environment/whirlpools.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/whirlpools.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/...

The ×4 is the same drawing made at that resolution (every shape computed there), not its pixels enlarged. It never
enters the repository: it is proposed on the site (docs/ASSET_OVERRIDES.md § 8), under DIR with the very paths of the
game's assets (DIR/sprites/objects/whirlpool.png)."""
import argparse
import base64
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

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ASSETS = os.path.join(ROOT, "assets")
SITE_JS = os.path.join(ROOT, "server", "site", "whirlpool-art.js")
F = 160           # a frame, in logical pixels (its cell: F + 2 * GUT)
GUT = 2
N = 12            # frames of a loop (CurrentEntity::render: kWhirlFrames)
PNG = "sprites/objects/whirlpool.png"
JSON = "animations/whirlpool.json"
TAU = 2 * math.pi

# The game's water (liquidPoolLook « water »: deep 6,38,44 · shallow 26,128,122 · its accent 57,240,216 · foam).
PALETTE = np.array([
    (3, 18, 24, 250),      # 0 the eye: the bottom of the funnel
    (6, 38, 44, 244),      # 1 deep water
    (13, 72, 76, 232),     # 2 the funnel's walls
    (26, 128, 122, 220),   # 3 the pool's water
    (44, 186, 172, 228),   # 4 lit water
    (57, 240, 216, 236),   # 5 the light on the arms
    (214, 246, 240, 240),  # 6 foam
    (250, 255, 255, 250),  # 7 the brightest foam
], np.uint8)

# The two whirlpools: arms, how tight they wind (per unit of ln r), the eye's radius, the rim's light.
KINDS = [
    ("whirl_loose", {"arms": 3, "twist": 1.25, "eye": 0.10, "inner_arms": 5, "fps": 12}),
    ("whirl_tight", {"arms": 4, "twist": 2.6, "eye": 0.17, "inner_arms": 6, "fps": 12}),
]

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16.0 + 1.0 / 32.0


def hash2(a, b):
    """A value in [0, 1) for each pair of integer cells: the same on every machine (integer arithmetic)."""
    a = a.astype(np.int64) & 0xFFFFFFFF
    b = b.astype(np.int64) & 0xFFFFFFFF
    h = (a * 374761393 + b * 668265263) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF).astype(np.float32) / 65536.0


def vnoise(s, w, period):
    """Smooth value noise over (s, w), periodic in s by `period` cells."""
    s0, w0 = np.floor(s), np.floor(w)
    fs, fw = s - s0, w - w0
    fs, fw = fs * fs * (3 - 2 * fs), fw * fw * (3 - 2 * fw)
    a, b = np.mod(s0, period), np.mod(s0 + 1, period)
    c00, c10 = hash2(a, w0), hash2(b, w0)
    c01, c11 = hash2(a, w0 + 1), hash2(b, w0 + 1)
    return (c00 * (1 - fs) + c10 * fs) * (1 - fw) + (c01 * (1 - fs) + c11 * fs) * fw


def frame(spec, k, K):
    """Frame k of a whirlpool at ×K: its palette indices (-1: nothing) — clockwise on screen (y down)."""
    S = F * K
    c = (np.arange(S, dtype=np.float32) + 0.5) / S * 2.0 - 1.0
    u, v = np.meshgrid(c, c)
    r = np.sqrt(u * u + v * v)
    th = np.arctan2(v, u)                       # grows clockwise on screen
    lr = np.log(np.maximum(r, 1e-3))
    A, tw, eye, A2 = spec["arms"], spec["twist"], spec["eye"], spec["inner_arms"]
    t = k / N
    # The arms: a phase that winds inward (θ against ln r) and turns by a whole arm over the loop; the water near the
    # eye turns twice as fast (its own arms, faded in towards the middle).
    s1 = (th - TAU / A * t + tw * lr) * (A / TAU)            # in arms: one turn of the pool = A
    s2 = (th - 2 * TAU / A2 * t + 1.6 * tw * lr) * (A2 / TAU)
    band1 = 0.5 + 0.5 * np.cos(TAU * s1)
    band2 = 0.5 + 0.5 * np.cos(TAU * s2)
    inner = np.clip((0.55 - r) / 0.3, 0.0, 1.0)
    band = band1 * (1 - inner) + band2 * inner
    # Flecks of foam carried round with the arms: noise in the arms' own coordinates.
    n1 = vnoise(s1 * 4.0, lr * 7.0, 4 * A)
    n2 = vnoise(s1 * 9.0 + 0.37, lr * 15.0 + 11.0, 9 * A)
    n3 = vnoise(s2 * 3.0 + 0.71, lr * 9.0 + 5.0, 3 * A2)
    fleck = (n1 * 0.55 + n2 * 0.45) * (1 - inner) + n3 * inner
    # The funnel: dark at its middle, the pool's water at its rim, lit on the far (upper) wall where the light falls.
    depth = np.clip((0.82 - r) / (0.82 - eye), 0.0, 1.0) ** 1.4
    light = 0.12 * np.clip(-v / np.maximum(r, 1e-3), -1, 1) * np.clip(1.4 - r * 1.4, 0, 1)
    L = 0.62 - 0.55 * depth + 0.30 * (band - 0.5) * (0.35 + 0.65 * np.clip(r * 1.6, 0, 1)) + 0.18 * (fleck - 0.5) + light
    idx = np.full((S, S), 3, np.int32)
    for i, lo in ((0, -9.0), (1, 0.16), (2, 0.30), (3, 0.47), (4, 0.66), (5, 0.80)):
        idx[L >= lo] = i
    # Foam: on the arms' crests and their flecks, between the eye and the rim; the brightest where both meet.
    mid = np.clip((r - eye - 0.06) / 0.2, 0, 1) * np.clip((0.9 - r) / 0.15, 0, 1)
    foam = band * 0.55 + fleck * 0.6 + 0.08 * np.clip(r * 1.5, 0, 1)
    idx[(foam > 0.86) & (mid > 0.3)] = 6
    idx[(foam > 0.97) & (mid > 0.5)] = 7
    # The lip: a broken ring of foam where the pool tips into the funnel.
    lip = np.abs(r - 0.8) < 0.028 + 0.02 * fleck
    idx[lip & (n2 > 0.48)] = 6
    idx[lip & (n2 > 0.72)] = 7
    # The eye.
    idx[r < eye] = 0
    idx[(r < eye * 1.45) & (r >= eye) & (band2 < 0.55)] = 0
    # Its edge frays into the pool: dithered towards nothing past the lip (a Bayer matrix of whole logical pixels).
    by = (np.arange(S) // K) % 4
    bayer = BAYER[by][:, (np.arange(S) // K) % 4]
    fade = np.clip((r - 0.84) / 0.13, 0, 1) + 0.25 * (fleck - 0.5) * (r > 0.86)
    idx[(fade > bayer) & (r > 0.84)] = -1
    idx[r >= 0.97] = -1  # its frame's border stays empty (the gutter repeats it)
    return idx


def paint(idx):
    out = np.zeros(idx.shape + (4,), np.uint8)
    m = idx >= 0
    out[m] = PALETTE[idx[m]]
    return out


def build(K=1):
    C = (F + 2 * GUT) * K
    g = GUT * K
    sheet = np.zeros((C * len(KINDS), C * N, 4), np.uint8)
    clips = {}
    for row, (name, spec) in enumerate(KINDS):
        for k in range(N):
            img = np.pad(paint(frame(spec, k, K)), ((g, g), (g, g), (0, 0)), mode="edge")
            sheet[row * C:(row + 1) * C, k * C:(k + 1) * C] = img
        clips[name] = {"row": row, "count": N, "fps": spec["fps"], "loop": True}
    C1 = F + 2 * GUT
    man = {"texture": PNG, "frameWidth": C1, "frameHeight": C1, "pivot": [0, 0], "gutter": GUT, "clips": clips}
    return sheet, man


def png_bytes(arr):
    buf = io.BytesIO()
    Image.fromarray(arr, "RGBA").save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def site_js(sheet):
    """The site's editor: the first frame of each whirlpool, as data URLs (server/site/editor.js draws them)."""
    C = F + 2 * GUT
    lines = ["// Generated by tools/assetgen/environment/whirlpools.py (the game's sprites/objects/whirlpool.png): do not edit.",
             "// The first frame of each whirlpool, drawn turning clockwise (the editor mirrors it for « ccw »)."]
    for row, (name, _) in enumerate(KINDS):
        fr = sheet[row * C + GUT:row * C + GUT + F, GUT:GUT + F]
        lines.append(f'export const {name.upper()} = "data:image/png;base64,{base64.b64encode(png_bytes(fr)).decode()}";')
    return ("\n".join(lines) + "\n").encode("utf-8")


def encode(sheet, man):
    return png_bytes(sheet), (json.dumps(man, indent=2, ensure_ascii=False) + "\n").encode("utf-8")


def generate(K=1, out=ASSETS):
    sheet, man = build(K)
    p, j = encode(sheet, man)
    files = [(os.path.join(out, PNG), p)]
    if K == 1:
        files += [(os.path.join(out, JSON), j), (SITE_JS, site_js(sheet))]
    for path, data in files:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
    return [path for path, _ in files]


def check():
    errs = []
    sheet, man = build()
    a, b = encode(sheet, man), encode(*build())
    if a != b:
        errs.append(f"{PNG}: two renders differ (not deterministic)")
    jp, pp = os.path.join(ASSETS, JSON), os.path.join(ASSETS, PNG)
    if not (os.path.exists(jp) and os.path.exists(pp) and os.path.exists(SITE_JS)):
        return errs + [f"{PNG} / {JSON} / server/site/whirlpool-art.js missing (python3 tools/assetgen/environment/whirlpools.py)"]
    with open(jp, "rb") as f:
        if f.read() != a[1]:
            errs.append(f"{JSON}: not the generator's output (regenerate)")
    if not same_pixels(pp, sheet):
        errs.append(f"{PNG}: not the generator's output (regenerate)")
    with open(SITE_JS, encoding="utf-8") as f:
        have = f.read().splitlines()
    want = site_js(sheet).decode("utf-8").splitlines()
    C = F + 2 * GUT
    if len(have) != len(want) or have[:2] != want[:2]:
        errs.append("server/site/whirlpool-art.js: not the generator's output (regenerate)")
    else:
        for row, (name, _) in enumerate(KINDS):
            line = have[2 + row]
            head = f'export const {name.upper()} = "data:image/png;base64,'
            fr = sheet[row * C + GUT:row * C + GUT + F, GUT:GUT + F]
            if not line.startswith(head) or not same_pixels(base64.b64decode(line[len(head):-2]), fr):
                errs.append(f"server/site/whirlpool-art.js: {name} is not the generator's (regenerate)")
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
