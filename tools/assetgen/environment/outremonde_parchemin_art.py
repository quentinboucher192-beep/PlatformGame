#!/usr/bin/env python3
"""L'Outremonde, étape 3 : the scroll of Nova's forms — sprites/objects/outremonde_parchemin.png + .json.

    python3 tools/assetgen/environment/outremonde_parchemin_art.py
    python3 tools/assetgen/environment/outremonde_parchemin_art.py --scale 4 --out DIR   # the same sheet 4 times finer

The wheel of the forms is drawn on a papyrus of the Outremonde: woven strips (the papyrus's cross of fibres) under the
violet light of the caves, burnt and torn edges where glowing spores have settled, two rollers of dark root wood with
a crystal at each end, and the forms inked in indigo. Pixel art, drawn at its own size (no reduction), every piece
made to be repeated: {"frames": {"name": [x, y, w, h]}}. At --scale K (docs/ASSET_OVERRIDES.md § 8) the same pieces are
drawn K times finer — round shapes and lines computed at that size, finer fibres on the sheet — on the same frames.

* fibre (64 × 64): the sheet, repeats both ways;
* bord_g, bord_d (10 × 64): its torn edges, repeat downwards;
* rouleau_g, rouleau_m, rouleau_d (18, 32, 18 × 16): a roller (the middle repeats sideways), top and bottom;
* sceau, sceau_lit, sceau_clos (32 × 32): the medallion of a form owned, of the one pointed, the wax seal of a form
  still to win; sceau_ici (40 × 40): the gold mark of the form she is in;
* rose (112 × 112): the inked rose under the medallions (they sit 40 px from its centre);
* etiq_g, etiq_m, etiq_d (4, 16, 4 × 28): the small label of the form in the corner of the screen (its two burnt
  ends, the strip between them repeats sideways).
"""
from __future__ import annotations

import argparse
import json
import math
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
NAME = "outremonde_parchemin"
SHEET_W = 192

FRAMES = [
    ("fibre", 64, 64), ("bord_g", 10, 64), ("bord_d", 10, 64),
    ("rouleau_g", 18, 16), ("rouleau_m", 32, 16), ("rouleau_d", 18, 16),
    ("sceau", 32, 32), ("sceau_lit", 32, 32), ("sceau_clos", 32, 32), ("sceau_ici", 40, 40),
    ("rose", 112, 112),
    ("etiq_g", 4, 28), ("etiq_m", 16, 28), ("etiq_d", 4, 28),
]

# The papyrus under the caves' light, dark to light; its ink; the spores; the wood; the gold.
PAPER = [(112, 94, 104), (132, 113, 116), (150, 131, 128), (166, 148, 139), (180, 163, 150), (194, 178, 162)]
BURNT = [(46, 32, 58), (70, 50, 74), (94, 72, 88)]
INK = (38, 28, 70)
TEAL = (57, 240, 216)
WOOD = [(30, 22, 42), (52, 38, 62), (78, 58, 84), (110, 86, 112), (146, 120, 146)]
GOLD = [(150, 104, 44), (214, 160, 72), (250, 214, 130)]
WAX = [(58, 30, 70), (84, 46, 98), (116, 68, 130), (156, 104, 168)]


def periodic(rng, n, smooth):
    """n values that wrap, smoothed over `smooth` neighbours, in -1..1."""
    v = rng.standard_normal(n)
    for _ in range(smooth):
        v = (np.roll(v, 1) + v * 2 + np.roll(v, -1)) / 4
    return v / (np.abs(v).max() + 1e-9)


def paper_tile(size=64):
    """The sheet's tone (0..1) on a tile that repeats: two layers of strips crossed, their fibres, a few stains."""
    rng = np.random.default_rng(1203)
    t = np.zeros((size, size))
    # Strips lying across (8 px wide), each with its own tone and a slow change along it.
    for y0 in range(0, size, 8):
        tone = rng.uniform(-0.10, 0.10)
        along = periodic(rng, size, 6) * 0.05
        t[y0:y0 + 8, :] += tone + along[None, :]
        t[y0, :] -= 0.07  # the joint between two strips
    # Strips standing (under the first layer: fainter).
    for x0 in range(0, size, 8):
        tone = rng.uniform(-0.06, 0.06)
        t[:, x0:x0 + 8] += tone
        t[:, x0] -= 0.035
    # Fibres: short darker and lighter dashes along the strips.
    for _ in range(150):
        y, x, n = rng.integers(0, size), rng.integers(0, size), rng.integers(3, 12)
        d = rng.choice([-0.06, 0.05])
        for i in range(n):
            t[y, (x + i) % size] += d
    for _ in range(50):
        y, x, n = rng.integers(0, size), rng.integers(0, size), rng.integers(2, 7)
        for i in range(n):
            t[(y + i) % size, x] -= 0.04
    # Stains, soft and wrapping.
    yy, xx = np.mgrid[0:size, 0:size]
    for _ in range(5):
        cy, cx, r = rng.uniform(0, size), rng.uniform(0, size), rng.uniform(5, 11)
        dy = np.minimum(np.abs(yy - cy), size - np.abs(yy - cy))
        dx = np.minimum(np.abs(xx - cx), size - np.abs(xx - cx))
        t -= 0.09 * np.clip(1 - np.hypot(dx, dy) / r, 0, 1)
    return np.clip(0.62 + t, 0, 1)


TONE = paper_tile()


def paper_rgb(tone):
    i = int(np.clip(round(tone * (len(PAPER) - 1)), 0, len(PAPER) - 1))
    return PAPER[i]


K = 1  # texels drawn for one logical pixel (--scale)


def blank(w, h):
    return np.zeros((h * K, w * K, 4), dtype=np.uint8)


def fput(a, x, y, rgb, alpha=255):
    """One texel of the image."""
    h, w = a.shape[:2]
    if 0 <= x < w and 0 <= y < h:
        if alpha >= 255 or a[y, x, 3] == 0:
            a[y, x] = (*rgb, alpha if alpha < 255 else 255)
        else:  # over what is there
            k = alpha / 255.0
            a[y, x, :3] = (np.array(rgb) * k + a[y, x, :3] * (1 - k)).astype(np.uint8)
            a[y, x, 3] = max(a[y, x, 3], alpha)


def put(a, x, y, rgb, alpha=255):
    """One logical pixel (K × K texels)."""
    for dy in range(K):
        for dx in range(K):
            fput(a, x * K + dx, y * K + dy, rgb, alpha)


def fine(a):
    """Every texel of the image with its place in logical pixels: (fx, fy, x, y)."""
    h, w = a.shape[:2]
    for fy in range(h):
        for fx in range(w):
            yield fx, fy, (fx + 0.5) / K - 0.5, (fy + 0.5) / K - 0.5


def fibre():
    a = blank(64, 64)
    rng = np.random.default_rng(2406)
    extra = np.zeros((64 * K, 64 * K))
    if K > 1:  # finer fibres along the strips, that only this size shows
        for _ in range(260 * K):
            y, x, n = rng.integers(0, 64 * K), rng.integers(0, 64 * K), rng.integers(3 * K, 14 * K)
            d = rng.choice([-0.07, 0.06])
            for i in range(n):
                extra[y, (x + i) % (64 * K)] += d
    for fx, fy, x, y in fine(a):
        a[fy, fx] = (*paper_rgb(TONE[fy // K, fx // K] + extra[fy, fx]), 255)
    return a


def bord(left):
    """A torn edge: the sheet ends raggedly, burnt, a spore here and there. 10 px wide, repeats downwards."""
    rng = np.random.default_rng(77 if left else 78)
    a = blank(10, 64)
    cut = np.clip(np.round(2.5 + periodic(rng, 64, 2) * 2.5), 0, 5).astype(int)  # px missing on the outer side
    for y in range(64):
        for i in range(10):  # i: from the outer side inwards
            x = i if left else 9 - i
            if i < cut[y]:
                continue
            d = i - cut[y]
            if d == 0:
                rgb = BURNT[0]
            elif d == 1:
                rgb = BURNT[1]
            elif d == 2:
                rgb = BURNT[2]
            else:
                rgb = paper_rgb(TONE[y, x if left else 54 + x] - (0.12 if d == 3 else 0.0))
            put(a, x, y, rgb)
    for _ in range(4):  # spores glowing on the burnt edge
        y = int(rng.integers(0, 64))
        i = cut[y] + int(rng.integers(0, 2))
        put(a, i if left else 9 - i, y, TEAL)
        put(a, (i + 1) if left else 8 - i, y, (30, 150, 140), 150)
    return a


def rod_shade(y):
    """A roller seen from the side, 16 px: the index of its tone (0..4) on row y."""
    return [0, 1, 2, 3, 4, 4, 3, 3, 2, 2, 2, 1, 1, 1, 0, 0][y]


def rouleau(part):
    w = {"g": 18, "m": 32, "d": 18}[part]
    a = blank(w, 16)
    rng = np.random.default_rng({"g": 5, "m": 6, "d": 7}[part])
    for y in range(16):
        s = rod_shade(y)
        for x in range(w):
            i = x if part != "d" else w - 1 - x  # from the outer end inwards
            if part == "m" or i >= 10:
                # The sheet wound on the rod: paper, shaded as a cylinder, a dark line where it leaves the roll.
                if y in (0, 15):
                    rgb = BURNT[0]
                else:
                    tone = TONE[(y * 3) % 64, (x * 2 + (0 if part == "m" else 20)) % 64] + (s - 2.4) * 0.11
                    rgb = paper_rgb(tone)
                put(a, x, y, rgb)
            elif i >= 4:
                # The bare wood between the sheet and the knob (a little thinner).
                if 2 <= y <= 13:
                    put(a, x, y, WOOD[max(0, rod_shade(y) - (1 if i == 9 else 0))])
            else:
                # The knob: a crystal of the caves set in a ring of wood.
                cy, cx = 7.5, 2.5
                d = math.hypot((y - cy) / 6.5, (i - cx) / 3.4)
                if d <= 1.0:
                    if d > 0.72:
                        rgb = WOOD[1 if y > 8 else 2]
                    else:
                        rgb = (150, 255, 240) if (y < 6 and i < 3) else TEAL if y < 10 else (24, 150, 150)
                    put(a, x, y, rgb)
    if part == "m":  # the grain of the wound sheet
        for _ in range(10):
            y, x = int(rng.integers(2, 14)), int(rng.integers(0, 32))
            for k in range(int(rng.integers(2, 6))):
                put(a, (x + k) % 32, y, BURNT[2], 90)
    return a


def ring(a, cx, cy, r, rgb, width=1.5, alpha=255, wobble=0.0, seed=0):
    rng = np.random.default_rng(seed)
    wob = periodic(rng, 64, 4) * wobble
    for fx, fy, x, y in fine(a):
        ang = math.atan2(y - cy, x - cx)
        rr = r + wob[int((ang + math.pi) / (2 * math.pi) * 63.999)]
        d = abs(math.hypot(x - cx, y - cy) - rr)
        if d <= width / 2:
            fput(a, fx, fy, rgb, alpha)


def disc(a, cx, cy, r, rgb, alpha=255):
    for fx, fy, x, y in fine(a):
        if math.hypot(x - cx, y - cy) <= r:
            fput(a, fx, fy, rgb, alpha)


def sceau(kind):
    a = blank(32, 32)
    c = 15.5
    if kind == "clos":
        # A seal of violet wax pressed on the sheet: a thick uneven edge, a light on its upper left, the sign of the
        # guardians (an eye closed over a drop) stamped in it.
        rng = np.random.default_rng(31)
        wob = periodic(rng, 64, 3) * 1.1
        for fx, fy, x, y in fine(a):
            ang = math.atan2(y - c, x - c)
            r = 12.6 + wob[int((ang + math.pi) / (2 * math.pi) * 63.999)]
            d = math.hypot(x - c, y - c)
            if d <= r:
                lit = (c - x) + (c - y)
                if d > r - 2.2:
                    rgb = WAX[3] if lit > 6 else WAX[0] if lit < -6 else WAX[1]
                elif d > r - 3.4:
                    rgb = WAX[1]
                else:
                    rgb = WAX[2]
                a[fy, fx] = (*rgb, 255)
        for x in range(10, 22):  # the closed eye: an arc, three lashes, a drop
            y = int(round(14 + 2.4 * math.sin((x - 10) / 11 * math.pi)))
            put(a, x, y, WAX[0])
            put(a, x, y + 1, WAX[3], 120)
        for x in (12, 16, 19):
            put(a, x, 18 if x != 16 else 19, WAX[0])
        put(a, 16, 21, WAX[0]), put(a, 15, 22, WAX[0]), put(a, 16, 22, WAX[3]), put(a, 16, 23, WAX[0])
        return a
    lit = kind == "lit"
    if lit:  # the spores' light around the medallion pointed
        for fx, fy, x, y in fine(a):
            d = math.hypot(x - c, y - c)
            if 12.5 < d <= 16:
                fput(a, fx, fy, TEAL, int(150 * (1 - (d - 12.5) / 3.5)))
    disc(a, c, c, 12.6, (18, 14, 44))  # painted in night ink: her figure shows on it
    disc(a, c, c - 1.5, 9.0, (26, 21, 58))
    ring(a, c, c, 12.4, TEAL if lit else INK, 2.2 if lit else 1.8, wobble=0.0 if lit else 0.5, seed=3)
    ring(a, c, c, 10.4, (150, 255, 240) if lit else (72, 60, 110), 0.9, alpha=220 if lit else 200, wobble=0.3, seed=4)
    return a


def sceau_ici():
    """The form she is in: a ring of gold leaf around its medallion, four small points."""
    a = blank(40, 40)
    c = 19.5
    ring(a, c, c, 17.2, GOLD[1], 1.6)
    ring(a, c, c, 18.2, GOLD[0], 0.9, alpha=200)
    for ang in (45, 135, 225, 315):
        x, y = c + 17.2 * math.cos(math.radians(ang)), c + 17.2 * math.sin(math.radians(ang))
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if abs(dx) + abs(dy) <= 1:
                    put(a, int(round(x)) + dx, int(round(y)) + dy, GOLD[2] if dx == 0 and dy == 0 else GOLD[1])
    for ang in range(0, 360, 12):  # the leaf catches the light on its upper left
        if 190 <= ang <= 260:
            x, y = c + 17.2 * math.cos(math.radians(ang)), c + 17.2 * math.sin(math.radians(ang))
            put(a, int(round(x)), int(round(y)), GOLD[2])
    return a


def line(a, x0, y0, x1, y1, rgb, alpha=255, dash=0):
    n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
    if K == 1:
        for i in range(n + 1):
            if dash and (i // dash) % 2:
                continue
            t = i / max(1, n)
            put(a, int(round(x0 + (x1 - x0) * t)), int(round(y0 + (y1 - y0) * t)), rgb, alpha)
        return
    # Finer: a stroke one logical pixel wide, its texels at their own places (no stair of K × K blocks).
    for fx, fy, x, y in fine(a):
        dx, dy = x1 - x0, y1 - y0
        t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / max(1e-9, dx * dx + dy * dy)))
        if math.hypot(x - (x0 + dx * t), y - (y0 + dy * t)) <= 0.5 and not (dash and (int(t * n) // dash) % 2):
            fput(a, fx, fy, rgb, alpha)


def rose():
    """Inked under the medallions: eight rays from Nova's to each form's, the circle they sit on, a few stars."""
    a = blank(112, 112)
    c = 55.5
    rng = np.random.default_rng(404)
    ring(a, c, c, 40.0, INK, 1.0, alpha=120, wobble=0.4, seed=9)
    for k in range(64):  # a dotted circle outside, as on a chart of the sky
        ang = k / 64 * 2 * math.pi
        put(a, int(round(c + 52 * math.cos(ang))), int(round(c + 52 * math.sin(ang))), INK, 150)
    for k in range(8):
        ang = k / 8 * 2 * math.pi - math.pi / 2
        ca, sa = math.cos(ang), math.sin(ang)
        line(a, c + 15 * ca, c + 15 * sa, c + 26 * ca, c + 26 * sa, INK, 200)
        # An arrow head towards the form.
        for side in (-1, 1):
            bx, by = c + 23 * ca + side * 2.2 * -sa, c + 23 * sa + side * 2.2 * ca
            line(a, c + 26 * ca, c + 26 * sa, bx, by, INK, 200)
        # Between two forms: a small star of the caves.
        mid = ang + math.pi / 8
        sx, sy = int(round(c + 47 * math.cos(mid))), int(round(c + 47 * math.sin(mid)))
        put(a, sx, sy, TEAL, 230)
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            put(a, sx + dx, sy + dy, (30, 130, 130), 150)
    for _ in range(14):  # ink specks
        ang, r = rng.uniform(0, 2 * math.pi), rng.uniform(30, 54)
        put(a, int(round(c + r * math.cos(ang))), int(round(c + r * math.sin(ang))), INK, 110)
    return a


def etiq(part):
    """The label in the corner: a strip of the same papyrus, burnt all round, a spore at each end."""
    w = {"g": 4, "m": 16, "d": 4}[part]
    a = blank(w, 28)
    rng = np.random.default_rng({"g": 51, "m": 52, "d": 53}[part])
    top = np.clip(np.round(0.6 + periodic(rng, w, 1) * 0.8), 0, 1).astype(int) if part != "m" else np.zeros(w, dtype=int)
    for x in range(w):
        i = x if part == "g" else (w - 1 - x if part == "d" else 99)  # from the outer end inwards
        for y in range(28):
            edge = min(y - top[x], 27 - top[x] - y)
            if part != "m":
                corner = 2 - i if i < 2 else 0
                if y < corner + top[x] or y > 27 - corner - top[x]:
                    continue
                edge = min(edge, i)
            if edge < 0:
                continue
            rgb = BURNT[0] if edge == 0 else BURNT[2] if edge == 1 else paper_rgb(TONE[(y + 9) % 64, (x * 4) % 64] - (0.1 if edge == 2 else 0))
            put(a, x, y, rgb)
    if part != "m":
        put(a, 1 if part == "g" else w - 2, 14, TEAL)
    return a


def draw(name):
    if name == "fibre":
        return fibre()
    if name.startswith("bord_"):
        return bord(name.endswith("g"))
    if name.startswith("rouleau_"):
        return rouleau(name[-1])
    if name == "sceau_ici":
        return sceau_ici()
    if name.startswith("sceau"):
        return sceau(name[6:] or "plain")
    if name == "rose":
        return rose()
    return etiq(name[-1])


def pack():
    rects, x, y, row = {}, 0, 0, 0
    for name, w, h in FRAMES:
        if x + w > SHEET_W:
            x, y, row = 0, y + row + 1, 0
        rects[name] = [x, y, w, h]
        x += w + 1
        row = max(row, h)
    return rects, y + row


def main():
    global K
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, choices=(1, 2, 4), default=1)
    ap.add_argument("--out", help="with --scale 2 or 4: the folder that receives sprites/objects/" + NAME + ".png")
    args = ap.parse_args()
    assert args.scale == 1 or args.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    K = args.scale
    rects, height = pack()
    sheet = Image.new("RGBA", (SHEET_W * K, height * K), (0, 0, 0, 0))
    for name, (x, y, w, h) in rects.items():
        sheet.alpha_composite(Image.fromarray(draw(name), "RGBA"), (x * K, y * K))
    if K > 1:  # the image alone: the frames are the ×1's
        out = os.path.join(args.out, "sprites", "objects")
        os.makedirs(out, exist_ok=True)
        sheet.save(os.path.join(out, NAME + ".png"), optimize=True)
        print(f"{NAME}.png ×{K}: {sheet.size[0]}×{sheet.size[1]} -> {out}")
        return
    os.makedirs(OUT, exist_ok=True)
    sheet.save(os.path.join(OUT, NAME + ".png"), optimize=True)
    with open(os.path.join(OUT, NAME + ".json"), "w", encoding="utf-8") as f:
        json.dump({"texture": f"sprites/objects/{NAME}.png", "frames": rects}, f, indent=1)
        f.write("\n")
    print(f"{NAME}.png: {sheet.size[0]}×{sheet.size[1]}, {len(rects)} images -> {OUT}")


if __name__ == "__main__":
    main()
