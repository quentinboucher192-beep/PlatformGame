#!/usr/bin/env python3
"""Effects of ice and slowed time for the Glacier de Demain and its guardian, le Colosse de givre (raid 2 « L'Horloger »,
docs/HORLOGER.md): every effect of the world and of the fight is a texture (soft edges, gradients, frost), never a raw shape
drawn by the game (the owner's rule).

* assets/sprites/enemies/colosse_givre_marques.png + assets/animations/colosse_givre_marques.json (64 × 64 frames, read by the
  routine's marks with BossMark::sheet):
  - « marque_sol »  a mark of frost on the ground filling as its blow comes (8 frames: the giant snowflake's landing);
  - « cible »       a round ring of frost crystals filling (8 frames: the end of its breath, a frozen ally to free, its hourglass);
  - « trace »       a mote of frost twinkling (4 frames: the dotted line of a hanging shard, of its breath);
  - « balancier »   a brass pendulum swinging (8 frames: a pendulum started, the time running there);
  - « balancier_gele » the pendulum caught in a block of ice (2 frames: its glint);
  - « bise »        a column of frosty gust (4 frames: a frozen pendulum's gust);
  - « jauge »       a ring of frost filling (8 frames: a pendulum being started, its progress).
* assets/sprites/objects/clockwork/temps_fx.png (128 × 128 frames, one row, white: tinted by the world's colours by the
  clockwork objects): « bulle » (a bubble of slowed time, its rings drifting in, 6 frames: the time field H5) then « gel »
  (the bubble of a struck frozen hourglass H10, its rim of frost closing as the time comes back, 6 frames).
* assets/sprites/effects/avalanche_lente.png + assets/animations/avalanche_lente.json (64 × 64 frames, tiling along x): the
  Glacier's law of time, « l'avalanche au ralenti » (a damage zone of style « snow »): « surface » (its crest of powder rolling
  slowly, 4 frames) and « body » (its mass of snow, 4 frames).

    python3 tools/assetgen/environment/horloger_glace_fx.py [--check]
Deterministic: the same pixels at each run (--check compares them with the files).
"""
import io
import json
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ASSETS = os.path.join(ROOT, "assets")
F = 64      # the marks' frames
B = 128     # the bubbles' frames
SEED = 40417

ICE = np.array([214, 246, 255], np.float32)
DEEP = np.array([92, 176, 236], np.float32)
WHITE = np.array([255, 255, 255], np.float32)
BRASS = np.array([232, 184, 96], np.float32)
BRASS_DARK = np.array([132, 84, 38], np.float32)


def grid(size):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32)
    return x + 0.5, y + 0.5


def rgba(colour, alpha):
    """An image from a colour field (h, w, 3) or a colour, and an alpha field 0..1."""
    h, w = alpha.shape
    c = np.broadcast_to(colour, (h, w, 3)) if np.ndim(colour) == 1 else colour
    out = np.zeros((h, w, 4), np.float32)
    out[..., :3] = c
    out[..., 3] = np.clip(alpha, 0.0, 1.0) * 255.0
    return out


def over(dst, src):
    """src over dst (straight alpha, float 0..255)."""
    sa = src[..., 3:4] / 255.0
    da = dst[..., 3:4] / 255.0
    oa = sa + da * (1.0 - sa)
    rgb = np.where(oa > 1e-4, (src[..., :3] * sa + dst[..., :3] * da * (1.0 - sa)) / np.maximum(oa, 1e-4), 0.0)
    out = np.empty_like(dst)
    out[..., :3] = rgb
    out[..., 3:4] = oa * 255.0
    return out


def mix(a, b, t):
    t = np.clip(t, 0.0, 1.0)[..., None]
    return a * (1.0 - t) + b * t


def soft(d, width):
    """1 inside, 0 outside a signed distance `d` (negative inside), with a soft edge of `width` px."""
    return np.clip(0.5 - d / max(1e-3, width), 0.0, 1.0)


def crystal(x, y, cx, cy, size, angle):
    """A small six-branched crystal of frost (its alpha), soft."""
    dx, dy = x - cx, y - cy
    r = np.hypot(dx, dy)
    a = np.arctan2(dy, dx) - angle
    arms = np.abs(np.cos(3.0 * a)) ** 18  # six thin arms
    body = np.exp(-(r / (size * 0.32)) ** 2)
    return np.clip(np.maximum(body, arms * np.exp(-(r / size) ** 2) * (r < size * 1.2)), 0.0, 1.0)


def to_u8(img):
    return np.clip(np.round(img), 0, 255).astype(np.uint8)


# ------------------------------------------------------------------ the marks (64 × 64)
def ground_mark(p, k):
    """A flat ellipse of frost on the ground (its bottom half of the frame), filled to `p` (0..1) round its rim."""
    x, y = grid(F)
    cx, cy, rx, ry = F / 2, F * 0.62, F * 0.46, F * 0.2
    e = np.hypot((x - cx) / rx, (y - cy) / ry)
    rim = np.exp(-((e - 0.86) / 0.12) ** 2)
    ang = (np.arctan2(y - cy, x - cx) + math.pi / 2) % (2 * math.pi) / (2 * math.pi)
    filled = (ang <= p + 1e-3).astype(np.float32)
    inner = soft(e - 1.0, 0.08) * (0.16 + 0.34 * p) * (1.0 - 0.5 * e)
    alpha = rim * (0.35 + 0.65 * filled) + inner
    col = mix(rgba(ICE, alpha)[..., :3], WHITE, rim * filled * 0.7)
    img = rgba(col, alpha)
    rng = np.random.RandomState(SEED + k)
    for i in range(int(4 + 10 * p)):
        t = rng.uniform(0, p * 2 * math.pi + 0.3)
        cxp = cx + math.sin(t) * rx * 0.86
        cyp = cy - math.cos(t) * ry * 0.86
        c = crystal(x, y, cxp, cyp, rng.uniform(3.0, 5.0), rng.uniform(0, math.pi))
        img = over(img, rgba(WHITE, c * 0.95))
    return img


def round_target(p, k):
    """A round ring of frost crystals, filled to `p` round it, a soft frost inside."""
    x, y = grid(F)
    cx = cy = F / 2
    r = np.hypot(x - cx, y - cy) / (F * 0.44)
    rim = np.exp(-((r - 0.88) / 0.09) ** 2)
    ang = (np.arctan2(y - cy, x - cx) + math.pi / 2) % (2 * math.pi) / (2 * math.pi)
    filled = (ang <= p + 1e-3).astype(np.float32)
    inner = soft(r - 0.95, 0.06) * (0.08 + 0.26 * p) * (0.4 + 0.6 * r)
    alpha = rim * (0.3 + 0.7 * filled) + inner
    img = rgba(mix(rgba(DEEP, alpha)[..., :3], WHITE, 0.3 + 0.6 * rim * filled), alpha)
    for i in range(12):
        t = i / 12.0
        if t > p + 1e-3:
            continue
        a = t * 2 * math.pi - math.pi / 2
        c = crystal(x, y, cx + math.cos(a) * F * 0.39, cy + math.sin(a) * F * 0.39, 4.2, a + k * 0.1)
        img = over(img, rgba(WHITE, c))
    return img


def mote(k):
    """A mote of frost: a soft dot and a twinkling four-pointed glint."""
    x, y = grid(F)
    cx = cy = F / 2
    r = np.hypot(x - cx, y - cy)
    tw = 0.55 + 0.45 * math.cos(k * math.pi / 2)
    dot = np.exp(-(r / 6.0) ** 2)
    glint = (np.exp(-((x - cx) / 1.4) ** 2) * np.exp(-((y - cy) / (10.0 * tw)) ** 2) +
             np.exp(-((y - cy) / 1.4) ** 2) * np.exp(-((x - cx) / (10.0 * tw)) ** 2))
    halo = np.exp(-(r / 14.0) ** 2) * 0.35
    alpha = np.clip(dot + glint * 0.8 + halo, 0.0, 1.0)
    return rgba(mix(rgba(ICE, alpha)[..., :3], WHITE, dot), alpha)


def segment_dist(x, y, ax, ay, bx, by):
    abx, aby = bx - ax, by - ay
    t = np.clip(((x - ax) * abx + (y - ay) * aby) / max(1e-6, abx * abx + aby * aby), 0.0, 1.0)
    return np.hypot(x - (ax + abx * t), y - (ay + aby * t))


def pendulum(angle, frost=0.0):
    """A brass pendulum from the top of the frame: its rod, its bob (shaded from the top left), a touch of frost."""
    x, y = grid(F)
    px, py = F / 2, 6.0
    L = 40.0
    bx, by = px + math.sin(angle) * L, py + math.cos(angle) * L
    rod = soft(segment_dist(x, y, px, py, bx, by) - 1.6, 1.0)
    bob_d = np.hypot(x - bx, y - by)
    bob = soft(bob_d - 9.0, 1.0)
    shade = np.clip(0.5 + ((bx - 3 - x) + (by - 3 - y)) / 18.0, 0.0, 1.0)
    rod_col = mix(rgba(BRASS_DARK, rod)[..., :3], BRASS, 0.6)
    img = rgba(rod_col, rod)
    bob_col = mix(rgba(BRASS_DARK, bob)[..., :3], BRASS, shade)
    bob_col = mix(bob_col, WHITE, np.exp(-((x - bx + 3) ** 2 + (y - by + 3) ** 2) / 6.0) * 0.8)
    img = over(img, rgba(bob_col, bob))
    pivot = soft(np.hypot(x - px, y - py) - 3.0, 1.0)
    img = over(img, rgba(BRASS, pivot))
    if frost > 0:
        img = over(img, rgba(WHITE, np.exp(-((x - bx) ** 2 + (y - by + 7) ** 2) / 10.0) * frost))
    return img


def pendulum_frozen(k):
    """The pendulum at rest in a block of ice: a translucent rounded block, its gradient, its highlights, a glint."""
    x, y = grid(F)
    img = pendulum(0.0, frost=0.6)
    bx0, by0, bx1, by1 = 12.0, 10.0, 52.0, 60.0
    qx = np.maximum(np.maximum(bx0 - x, x - bx1), 0.0)
    qy = np.maximum(np.maximum(by0 - y, y - by1), 0.0)
    inside = np.minimum(np.maximum(bx0 - x, np.maximum(x - bx1, np.maximum(by0 - y, y - by1))), 0.0)
    d = np.hypot(qx, qy) + inside - 4.0
    block = soft(d + 4.0, 1.5)
    rim = np.exp(-((d + 4.0) / 2.0) ** 2)
    grad = np.clip((y - by0) / (by1 - by0), 0.0, 1.0)
    col = mix(rgba(ICE, block)[..., :3], DEEP, grad * 0.6)
    img = over(img, rgba(col, block * 0.55 + rim * 0.4))
    hl = np.exp(-((x - y * 0.4 - 12.0 - 10.0 * k) / 2.0) ** 2) * (block > 0.5) * 0.6
    img = over(img, rgba(WHITE, hl))
    return img


def gust(k):
    """A column of frosty gust: soft vertical wisps rising (scrolling with k), fading at its edges and top."""
    x, y = grid(F)
    cx = F / 2
    rng = np.random.RandomState(SEED + 77)
    alpha = np.zeros((F, F), np.float32)
    for i in range(7):
        ph = rng.uniform(0, 2 * math.pi)
        w = rng.uniform(3.0, 6.0)
        off = rng.uniform(-14, 14)
        wav = off + 6.0 * np.sin((y + k * F / 4.0) / 9.0 + ph)
        alpha += np.exp(-((x - cx - wav) / w) ** 2) * (0.35 + 0.25 * np.sin((y + k * 16.0) / 7.0 + ph * 2) ** 2)
    alpha *= np.clip(y / (F * 0.4), 0.0, 1.0) * np.clip((F - y) / 6.0, 0.0, 1.0)
    alpha *= np.exp(-((x - cx) / 22.0) ** 2)
    col = mix(rgba(ICE, alpha)[..., :3], WHITE, np.clip(alpha, 0, 1) * 0.6)
    return rgba(col, np.clip(alpha, 0.0, 0.9))


def gauge(p):
    """A ring of frost filling clockwise to `p` (a pendulum being started)."""
    x, y = grid(F)
    cx = cy = F / 2
    r = np.hypot(x - cx, y - cy) / (F * 0.4)
    band = np.exp(-((r - 0.85) / 0.11) ** 2)
    ang = (np.arctan2(y - cy, x - cx) + math.pi / 2) % (2 * math.pi) / (2 * math.pi)
    filled = soft((ang - p) * 60.0, 1.0)
    alpha = band * (0.25 + 0.75 * filled)
    col = mix(rgba(DEEP, alpha)[..., :3], WHITE, filled * 0.8)
    return rgba(col, alpha)


def marks_sheet():
    clips = [("marque_sol", [ground_mark(i / 7.0, i) for i in range(8)], {"fps": 8, "loop": False}),
             ("cible", [round_target(i / 7.0, i) for i in range(8)], {"fps": 8, "loop": False}),
             ("trace", [mote(i) for i in range(4)], {"fps": 8, "loop": True}),
             ("balancier", [pendulum(0.55 * math.sin(i / 8.0 * 2 * math.pi)) for i in range(8)], {"fps": 8, "loop": True}),
             ("balancier_gele", [pendulum_frozen(i) for i in range(2)], {"durations": [0.9, 0.2], "loop": True}),
             ("bise", [gust(i) for i in range(4)], {"fps": 10, "loop": True}),
             ("jauge", [gauge(i / 7.0) for i in range(8)], {"fps": 8, "loop": False})]
    cols = 8
    rows = len(clips)
    img = np.zeros((rows * F, cols * F, 4), np.float32)
    meta = {}
    for r, (name, frames, kw) in enumerate(clips):
        for c, f in enumerate(frames):
            img[r * F:(r + 1) * F, c * F:(c + 1) * F] = f
        meta[name] = dict({"row": r, "count": len(frames)}, **kw)
    anim = {"texture": "sprites/enemies/colosse_givre_marques.png", "frameWidth": F, "frameHeight": F, "pivot": [F // 2, F // 2], "clips": meta}
    return to_u8(img), anim


# ------------------------------------------------------------------ the bubbles of time (128 × 128, white)
def slow_bubble(k):
    """A bubble of slowed time: its soft skin, a faint inside, three rings drifting in (k of 6)."""
    x, y = grid(B)
    cx = cy = B / 2
    r = np.hypot(x - cx, y - cy) / (B * 0.48)
    skin = np.exp(-((r - 0.94) / 0.05) ** 2) * 0.75
    inside = soft(r - 1.0, 0.03) * (0.10 + 0.06 * (1.0 - r))
    rings = np.zeros_like(r)
    for i in range(3):
        f = 1.0 - ((k / 6.0 + i / 3.0) % 1.0)
        rings += np.exp(-((r - f) / 0.025) ** 2) * 0.35 * (1.0 - f) * (r < 1.0)
    return rgba(WHITE, skin + inside + rings)


def frozen_bubble(k):
    """The bubble of a struck frozen hourglass: its rim of frost, a faint ice inside, its inner rim closing (k of 6)."""
    x, y = grid(B)
    cx = cy = B / 2
    r = np.hypot(x - cx, y - cy) / (B * 0.48)
    rim = np.exp(-((r - 0.95) / 0.04) ** 2) * 0.85
    inside = soft(r - 1.0, 0.03) * 0.14
    inner_r = 1.0 - k / 6.0
    inner = np.exp(-((r - inner_r) / 0.03) ** 2) * 0.5 * (inner_r > 0.05)
    img = rgba(WHITE, rim + inside + inner)
    for i in range(10):
        a = i / 10.0 * 2 * math.pi
        img = over(img, rgba(WHITE, crystal(x, y, cx + math.cos(a) * B * 0.456, cy + math.sin(a) * B * 0.456, 6.0, a) * 0.9))
    return img


def time_sheet():
    frames = [slow_bubble(k) for k in range(6)] + [frozen_bubble(k) for k in range(6)]
    img = np.zeros((B, B * len(frames), 4), np.float32)
    for i, f in enumerate(frames):
        img[:, i * B:(i + 1) * B] = f
    return to_u8(img)


# ------------------------------------------------------------------ the slow avalanche (64 × 64, tiling along x)
def periodic_noise(x, y, seed, terms=6):
    """A smooth noise that tiles every F px along x (sums of waves whose periods divide F)."""
    rng = np.random.RandomState(seed)
    out = np.zeros_like(x)
    for i in range(terms):
        kx = rng.randint(1, 4) * 2 * math.pi / F
        ky = rng.uniform(0.05, 0.25)
        out += np.sin(x * kx + y * ky + rng.uniform(0, 2 * math.pi)) / (1.0 + i * 0.5)
    return out / 2.5


def snow_surface(k):
    """Its crest: puffs of powder over a soft edge (the top half of the frame transparent), rolling with k."""
    x, y = grid(F)
    shift = k * F / 4.0
    crest = F * 0.5 + 6.0 * periodic_noise(x + shift, 0.0 * y, SEED + 5)
    body = soft(crest - y, 3.0)
    puff = np.exp(-((y - crest + 4.0) / 5.0) ** 2) * (0.5 + 0.5 * periodic_noise(x - shift * 2, y, SEED + 6))
    alpha = np.clip(body * 0.95 + np.clip(puff, 0, 1) * 0.6, 0.0, 1.0)
    col = mix(rgba(ICE, alpha)[..., :3], WHITE, np.clip(1.0 - (y - crest) / 20.0, 0.0, 1.0))
    return rgba(col, alpha)


def snow_body(k):
    """Its mass: packed snow, bluer deeper down, its grains drifting with k."""
    x, y = grid(F)
    n = periodic_noise(x + k * F / 4.0, y, SEED + 9)
    col = mix(rgba(WHITE, np.ones((F, F)))[..., :3], DEEP, np.clip(y / F * 0.5 + 0.15 * n + 0.15, 0.0, 1.0))
    return rgba(col, np.full((F, F), 0.93, np.float32))


def avalanche_sheet():
    clips = [("surface", [snow_surface(k) for k in range(4)]), ("body", [snow_body(k) for k in range(4)])]
    img = np.zeros((2 * F, 4 * F, 4), np.float32)
    meta = {}
    for r, (name, frames) in enumerate(clips):
        for c, f in enumerate(frames):
            img[r * F:(r + 1) * F, c * F:(c + 1) * F] = f
        meta[name] = {"row": r, "count": 4, "fps": 4, "loop": True}
    anim = {"texture": "sprites/effects/avalanche_lente.png", "frameWidth": F, "frameHeight": F, "pivot": [F // 2, F // 2], "clips": meta}
    return to_u8(img), anim


# ------------------------------------------------------------------ files
def outputs():
    marks, anim = marks_sheet()
    return [("sprites/enemies/colosse_givre_marques.png", marks),
            ("animations/colosse_givre_marques.json", (json.dumps(anim, ensure_ascii=False, indent=1) + "\n").encode("utf-8")),
            ("sprites/objects/clockwork/temps_fx.png", time_sheet())] + avalanche_outputs()


def avalanche_outputs():
    img, anim = avalanche_sheet()
    return [("sprites/effects/avalanche_lente.png", img),
            ("animations/avalanche_lente.json", (json.dumps(anim, ensure_ascii=False, indent=1) + "\n").encode("utf-8"))]



def main():
    check = "--check" in sys.argv
    bad = []
    for rel, data in outputs():
        path = os.path.join(ASSETS, rel)
        if isinstance(data, np.ndarray):
            if check:
                if not os.path.exists(path) or not np.array_equal(np.array(Image.open(path).convert("RGBA")), data):
                    bad.append(rel)
                continue
            buf = io.BytesIO()
            Image.fromarray(data, "RGBA").save(buf, format="PNG", optimize=True)
            data = buf.getvalue()
        elif check:
            if not os.path.exists(path) or open(path, "rb").read().replace(b"\r", b"") != data:
                bad.append(rel)
            continue
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        print("wrote assets/%s" % rel)
    if check:
        print("\n".join("%s : pas la sortie du générateur (python3 tools/assetgen/environment/horloger_glace_fx.py)" % b for b in bad) or "OK")
        sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
