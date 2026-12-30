#!/usr/bin/env python3
"""Simulation 52: the texture of the crystals of the Cavernes de cristal (game/gameplay/entities/CrystalEntities.h).

One sheet, deterministic (numpy only, fixed seeds): frames of 48 × 48 in cells of 52 × 52 (a gutter of 2 pixels around
each frame repeats its edge), 8 frames that loop. A frame is drawn in nine parts by the game (corners of 16, its sides
and middle tiled by 16): its middle and the middles of its sides repeat seamlessly by 16 pixels. The rows, in the order
the game reads them (cristaux::kRowBlock, kRowMelt, kRowDruse):

    quartz_0 .. quartz_3    the resistant crystal (« crystal_block »): cold pale quartz in facets, a glint running
                            over them; more and more cracked (0 whole, 3 about to burst)
    fondant_0 .. fondant_3  the melting crystal (« crystal_melt »): a milky rose crystal with a core of embers; hotter at
                            each stage (its core spreading, its facets softening, drops running down at 3)
    druse, druse_fele       a Dash gate in the caverns: a cluster of violet points; the same, cracked by a swing
    repousse, repousse_germe the regrowing crystal (« crystal_regrow »): a living green crystal, its veins pulsing; its
                            sprout growing back (sparser, paler, shards rising)
    chant, chant_allume     a chime (« crystal_chime »): a pale blue-violet crystal, still; lit, gold and white, ringing
    encoches                the notches of a chime (its order), on a clear ground: an unlit cut gem at (0, 0, 8, 8), a
                            lit one at (8, 0, 8, 8), its glint turning over the loop (read by pieces, not nine-sliced)

    sprites/objects/cristaux_cavernes.png + animations/cristaux_cavernes.json

    python3 tools/assetgen/environment/cristaux_cavernes.py              # writes the two files (×1, in the repository)
    python3 tools/assetgen/environment/cristaux_cavernes.py --check      # 0: the files are the generator's
    python3 tools/assetgen/environment/cristaux_cavernes.py --x4 DIR     # the same sheet ×4, at DIR/sprites/objects/...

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
PNG = "sprites/objects/cristaux_cavernes.png"
JSON = "animations/cristaux_cavernes.json"
TAU = 2 * math.pi

QUARTZ = {"seed": 5201, "base": (150, 214, 236), "light": (236, 252, 255), "dark": (40, 74, 104), "deep": (86, 150, 190)}
FONDANT = {"seed": 5202, "base": (226, 176, 196), "light": (255, 236, 240), "dark": (96, 48, 76), "deep": (186, 120, 156),
           "ember": (255, 132, 56), "hot": (255, 214, 120)}
REPOUSSE = {"seed": 5204, "base": (110, 224, 180), "light": (226, 255, 240), "dark": (24, 80, 64), "deep": (56, 164, 130),
            "vein": (200, 255, 120)}
CHANT = {"seed": 5205, "base": (150, 160, 236), "light": (236, 240, 255), "dark": (40, 40, 100), "deep": (100, 110, 200)}
CHANT_ON = {"seed": 5205, "base": (255, 226, 150), "light": (255, 255, 240), "dark": (120, 80, 30), "deep": (240, 180, 90)}
DRUSE = {"seed": 5203, "base": (150, 110, 220), "light": (236, 214, 255), "dark": (44, 26, 84), "deep": (104, 70, 176)}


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


def grid(K):
    S = F * K
    c = (np.arange(S, dtype=np.float32) + 0.5) / K
    return np.meshgrid(c, c)


def facets(xx, yy, seed):
    """Flat facets: a periodic Voronoi of 3 seeds per tile of 16 (its cell id, and the distance to its border)."""
    r = np.random.default_rng(seed)
    pts = r.random((3, 2)) * P
    best = np.full(xx.shape, 1e9, np.float32)
    second = np.full(xx.shape, 1e9, np.float32)
    cell = np.zeros(xx.shape, np.int32)
    for i, (px, py) in enumerate(pts):
        for ox in (-P, 0.0, P):
            for oy in (-P, 0.0, P):
                dx = np.mod(xx, P) - (px + ox)
                dy = np.mod(yy, P) - (py + oy)
                d = np.hypot(dx, dy)
                closer = d < best
                second = np.where(closer, best, np.minimum(second, d))
                cell = np.where(closer, i, cell)
                best = np.where(closer, d, best)
    return cell, (second - best) * 0.5


def frame_edge(xx, yy, rgb, L, width=3.0):
    """The bevel of a whole frame: lit from the top left, shaded at the bottom right; a dark line outside it."""
    dl, dr, dt, db = xx, F - xx, yy, F - yy
    edge = np.minimum(np.minimum(dl, dr), np.minimum(dt, db))
    bevel = np.clip(1.0 - edge / width, 0.0, 1.0)
    lit = np.minimum(dl, dt) < np.minimum(dr, db)
    light, dark = np.array(L["light"], np.float32), np.array(L["dark"], np.float32)
    rgb = np.where((bevel * lit)[..., None] > 0, rgb + (light - rgb) * (bevel * 0.7)[..., None], rgb)
    rgb = np.where((bevel * ~lit)[..., None] > 0, rgb + (dark - rgb) * (bevel * 0.75)[..., None], rgb)
    rgb = np.where((edge < 1.0)[..., None], dark, rgb)
    return rgb, edge


def faceted(xx, yy, L, k):
    """A crystal in facets, each its own shade, its borders light; a glint sweeping across them."""
    cell, border = facets(xx, yy, L["seed"])
    n = periodic_noise(xx, yy, L["seed"] + 3, terms=6, top=2)
    base, deep = np.array(L["base"], np.float32), np.array(L["deep"], np.float32)
    shade = np.choose(cell, [0.0, 0.45, 0.8]).astype(np.float32)
    rgb = base + (deep - base) * (0.35 * shade + 0.25 * n)[..., None]
    rim = np.clip(1.0 - border / 0.9, 0.0, 1.0)
    rgb = rgb + (np.array(L["light"], np.float32) - rgb) * (0.55 * rim)[..., None]
    # The glint: a band at 45° crossing a tile of 16 in the loop (period 16 in x + y: it tiles).
    band = np.mod(xx + yy - (2.0 * P) * k / N, 2.0 * P)
    glint = np.clip(1.0 - np.abs(band - P) / 2.2, 0.0, 1.0) * (0.5 + 0.5 * shade)
    rgb = rgb + (255.0 - rgb) * (0.45 * glint)[..., None]
    return rgb, cell, border


def cracks(xx, yy, seed, stage):
    """Cracks: the ridges of a periodic noise, more of them and wider at each stage (0: none)."""
    if stage <= 0:
        return np.zeros(xx.shape, np.float32)
    out = np.zeros(xx.shape, np.float32)
    for s in range(stage):
        nc = periodic_noise(xx, yy, seed + 17 * (s + 1), terms=3, top=1)
        ridge = 1.0 - np.abs(2.0 * nc - 1.0)
        thr = 0.88
        out = np.maximum(out, np.clip((ridge - thr) / (1.0 - thr) * 1.6, 0.0, 1.0))
    return out


def quartz(stage, k, K):
    xx, yy = grid(K)
    rgb, cell, border = faceted(xx, yy, QUARTZ, k)
    c = cracks(xx, yy, QUARTZ["seed"], stage)
    dark, light = np.array(QUARTZ["dark"], np.float32), np.array(QUARTZ["light"], np.float32)
    rgb = rgb + (dark - rgb) * (0.75 * c)[..., None]
    # A white seam along each crack (the light caught in it), a little off its dark line.
    c2 = cracks(xx + 0.7, yy + 0.7, QUARTZ["seed"], stage)
    rgb = rgb + (light - rgb) * (0.5 * np.clip(c2 - c, 0.0, 1.0))[..., None]
    rgb, edge = frame_edge(xx, yy, rgb, QUARTZ)
    alpha = np.full(xx.shape, 255.0)
    if stage >= 3:  # chipped: notches bitten out of its rim
        nb = periodic_noise(xx, yy, QUARTZ["seed"] + 91, terms=4, top=2)
        alpha = np.where((edge < 2.5) & (nb > 0.72), 0.0, alpha)
    return np.dstack([np.clip(rgb, 0, 255), alpha]).astype(np.uint8)


def fondant(stage, k, K):
    xx, yy = grid(K)
    L = FONDANT
    rgb, cell, border = faceted(xx, yy, L, k)
    # Its core of embers: a soft noise lit from within, spreading and breathing more at each stage.
    n = periodic_noise(xx, yy, L["seed"] + 29, terms=4, top=1)
    breath = 0.5 + 0.5 * np.sin(TAU * k / N + TAU * n)
    heat = np.clip((n - (0.8 - 0.2 * stage)) / 0.35, 0.0, 1.0) * (0.55 + 0.45 * breath)
    ember, hot = np.array(L["ember"], np.float32), np.array(L["hot"], np.float32)
    rgb = rgb + (ember - rgb) * (0.75 * heat)[..., None]
    rgb = rgb + (hot - rgb) * (0.6 * heat * heat)[..., None]
    if stage >= 2:  # softening: its facets fade into the glow
        rgb = rgb + (np.array(L["base"], np.float32) - rgb) * 0.12 * (stage - 1)
    if stage >= 3:  # drops running down: bright streaks falling over the loop (period 16 in y)
        col = periodic_noise(xx, np.zeros_like(xx), L["seed"] + 41, terms=3, top=3)
        lane = np.clip(1.0 - np.abs(np.mod(xx, 8.0) - 4.0 - 2.0 * (col - 0.5)) / 0.9, 0.0, 1.0)
        fall = np.mod(yy - P * k / N, P)
        drop = lane * np.clip(1.0 - np.abs(fall - 8.0) / 2.5, 0.0, 1.0)
        rgb = rgb + (hot - rgb) * (0.8 * drop)[..., None]
    rgb, edge = frame_edge(xx, yy, rgb, L)
    return np.dstack([np.clip(rgb, 0, 255), np.full(xx.shape, 255.0)]).astype(np.uint8)


def druse(cracked, k, K):
    xx, yy = grid(K)
    L = DRUSE
    rgb, cell, border = faceted(xx, yy, L, k)
    # Its points: a row of prisms per tile of 16, each a light flank and a dark one, their tips pulsing.
    u = np.mod(xx, 8.0)
    v = np.mod(yy, P)
    tip = 1.0 - v / P
    inside = np.abs(u - 4.0) < 4.0 * (1.0 - tip) + 0.5
    flank = u < 4.0
    light, dark = np.array(L["light"], np.float32), np.array(L["dark"], np.float32)
    rgb = np.where((inside & flank)[..., None], rgb + (light - rgb) * 0.35, rgb)
    rgb = np.where((inside & ~flank)[..., None], rgb + (dark - rgb) * 0.3, rgb)
    pulse = 0.5 + 0.5 * math.sin(TAU * k / N)
    glow = np.clip(1.0 - np.hypot(u - 4.0, v - 1.5) / 2.5, 0.0, 1.0) * (0.4 + 0.6 * pulse)
    rgb = rgb + (255.0 - rgb) * (0.6 * glow)[..., None]
    if cracked:
        c = cracks(xx, yy, L["seed"], 1)
        rgb = rgb + (dark - rgb) * (0.8 * c)[..., None]
    rgb, edge = frame_edge(xx, yy, rgb, L)
    return np.dstack([np.clip(rgb, 0, 255), np.full(xx.shape, 255.0)]).astype(np.uint8)


def repousse(sprout, k, K):
    xx, yy = grid(K)
    L = REPOUSSE
    rgb, cell, border = faceted(xx, yy, L, k)
    # Its veins: the ridges of a periodic noise, a pulse running up them (period 16 in y).
    n = periodic_noise(xx, yy, L["seed"] + 7, terms=3, top=1)
    vein = np.clip((1.0 - np.abs(2.0 * n - 1.0) - 0.86) / 0.14, 0.0, 1.0)
    pulse = 0.5 + 0.5 * np.sin(TAU * (yy / P + k / N))
    rgb = rgb + (np.array(L["vein"], np.float32) - rgb) * (vein * (0.35 + 0.5 * pulse))[..., None]
    alpha = np.full(xx.shape, 255.0)
    if sprout:  # paler, sparse: shards rising between gaps
        rgb = rgb + (np.array(L["light"], np.float32) - rgb) * 0.3
        gaps = periodic_noise(xx, yy - P * k / N, L["seed"] + 13, terms=4, top=2)
        alpha = np.where(gaps > 0.62, 0.0, 200.0)
    rgb, edge = frame_edge(xx, yy, rgb, L)
    if sprout:
        alpha = np.where(edge < 1.0, 230.0, alpha)
    return np.dstack([np.clip(rgb, 0, 255), alpha]).astype(np.uint8)


def chant(on, k, K):
    xx, yy = grid(K)
    L = CHANT_ON if on else CHANT
    rgb, cell, border = faceted(xx, yy, L, k)
    if on:  # ringing: rings of light spreading over the loop (period 16)
        r = np.hypot(np.mod(xx, P) - P / 2, np.mod(yy, P) - P / 2)
        ring = np.clip(1.0 - np.abs(r - (P / 2) * ((k / N) % 1.0) - 1.0) / 1.2, 0.0, 1.0)
        rgb = rgb + (255.0 - rgb) * (0.6 * ring)[..., None]
    rgb, edge = frame_edge(xx, yy, rgb, L)
    return np.dstack([np.clip(rgb, 0, 255), np.full(xx.shape, 255.0)]).astype(np.uint8)


def encoches(k, K):
    """Two cut gems of 8 × 8 on a clear ground: unlit (deep violet) and lit (gold, its glint turning)."""
    S = F * K
    out = np.zeros((S, S, 4), np.float32)
    g = 8 * K
    c = (np.arange(g, dtype=np.float32) + 0.5) / K - 4.0
    xx, yy = np.meshgrid(c, c)
    inside = np.abs(xx) + np.abs(yy) <= 3.6  # a diamond
    edge = (np.abs(xx) + np.abs(yy) > 2.6) & inside
    upper_left = (xx + yy) < 0
    for i, (base, light, dark) in enumerate((((70, 50, 140), (150, 130, 220), (30, 20, 70)),
                                             ((255, 214, 120), (255, 252, 230), (170, 110, 40)))):
        rgb = np.zeros((g, g, 3), np.float32) + np.array(base, np.float32)
        rgb = np.where((edge & upper_left)[..., None], np.array(light, np.float32), rgb)
        rgb = np.where((edge & ~upper_left)[..., None], np.array(dark, np.float32), rgb)
        if i == 1:  # the glint: a bright point going round the facets
            a = TAU * k / N
            gx, gy = 1.6 * math.cos(a), 1.6 * math.sin(a)
            spark = np.clip(1.0 - np.hypot(xx - gx, yy - gy) / 1.2, 0.0, 1.0)
            rgb = rgb + (255.0 - rgb) * spark[..., None]
        out[:g, i * g:(i + 1) * g, :3] = rgb
        out[:g, i * g:(i + 1) * g, 3] = np.where(inside, 255.0, 0.0)
    return np.clip(out, 0, 255).astype(np.uint8)


ROWS = ([("quartz_%d" % s, lambda k, K, s=s: quartz(s, k, K)) for s in range(4)] +
        [("fondant_%d" % s, lambda k, K, s=s: fondant(s, k, K)) for s in range(4)] +
        [("druse", lambda k, K: druse(False, k, K)), ("druse_fele", lambda k, K: druse(True, k, K)),
         ("repousse", lambda k, K: repousse(False, k, K)), ("repousse_germe", lambda k, K: repousse(True, k, K)),
         ("chant", lambda k, K: chant(False, k, K)), ("chant_allume", lambda k, K: chant(True, k, K)),
         ("encoches", encoches)])


def build(K=1):
    C = (F + 2 * GUT) * K
    g = GUT * K
    sheet = np.zeros((C * len(ROWS), C * N, 4), np.uint8)
    clips = {}
    for row, (name, draw) in enumerate(ROWS):
        for k in range(N):
            img = np.pad(draw(k, K), ((g, g), (g, g), (0, 0)), mode="edge")
            sheet[row * C:(row + 1) * C, k * C:(k + 1) * C] = img
        clips[name] = {"row": row, "count": N, "fps": 6, "loop": True}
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
        return errs + [f"{PNG} / {JSON} missing (python3 tools/assetgen/environment/cristaux_cavernes.py)"]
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
