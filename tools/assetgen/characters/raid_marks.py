#!/usr/bin/env python3
"""Textures of the marks the raids' gigaboss draw over their arena (2.129, docs/RAIDS.md « Les marques des gigaboss en
textures »): what used to be plain shapes (a tinted rectangle and its outline, a ring closing, a line, a triangle, a clock
face of lines, an arrow of a triangle and a rectangle) is drawn with these sheets. White or near white so that the game
tints them in the mark's colour (its meaning: red announced, gold to hold, green done…), unless noted « coloured ».

* animations/raid_mark_zones.json (128x64): the « nappes » of the zones, seamless along x (the game repeats them along the
  zone and fades their two ends), soft across (the zone's own edge at rows 12 and 52: a brighter rim inside it, a halo
  outside it; rows 16-47 its inside, repeated across a thick zone), 6 frames looping: wind (Dreadfang's sweeps), field
  (Graviton's gravity), cracks (Titanus's shockwave), acid and stomach (Voidworm), heat and plasma (the heart of
  Asterion: its sweeps, its tide, its comets), time (the Jardinier's mad hour).
* animations/raid_mark_motes.json (16x16, 4 frames): the particles drifting in them: ember, bubble, shard, mote, leaf,
  gear, streak.
* animations/raid_mark_seals.json (96x96): the seals of the targets: `ring` (runes, the game turns it), `fill` (its fill
  in 24 steps from the top, clockwise), a glyph in its middle for each boss (claw, heart, eye, chain, maw, spiral, seed,
  knot, star, fist, rib, gear); `carapace` (a gigaboss's shell); the Jardinier's `dial` and its hands `hand_m`, `hand_h`
  (coloured: brass and glass, the minute hand tinted); the Horloger's `portal` and `portal_shut`, its `lever_off` /
  `lever_on` (coloured); `panel` (coloured, nine-slice, border 16).
* animations/raid_mark_strips.json (64x16, as beams.json: a start cap 0-15, a body 16-47 repeated, an end cap 48-63):
  gaze and aim (the gazes), chain (coloured), edge (a platform lit), front (a zone's rising front), blade (the shears'
  steel, coloured), plate (a co-op plate), pill and pill_rim (a label's capsule: its body, its rim), bar (coloured)
  and bar_fill, socle (coloured).
* animations/raid_mark_cones.json (128x64: the apex at the left middle, its sides to the right corners, so that the game
  stretches it to any angle): cone (Skullmaw's eye-light), wedge (the shears' corner), swipe (a blade's trail).

Pixel art like the effects sheets (16 levels per channel). Deterministic (fixed seeds, no clock): `--check` renders twice
and compares with the files on disk (tests/test_raid_marks.cpp); `--review out.png` writes a labelled contact sheet.

    python3 tools/assetgen/characters/raid_marks.py [--check | --review out.png]
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (HERE, os.path.dirname(HERE)):
    if _d not in sys.path:
        sys.path.insert(0, _d)

import gigaboss_kit as kit  # noqa: E402

TAU = 2 * math.pi
FOLDER = "sprites/fx"
ZW, ZH = 128, 64          # a zone's tile
EDGE0, EDGE1 = 12.0, 52.0  # the zone's own edges in it (the game maps them on the zone)
ZFRAMES = 6
SEAL = 96
SW, SH = 64, 16          # a strip
CW, CH = 128, 64         # a cone


# ============================================================================ helpers
def grid(w, h):
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float64)
    return xs + 0.5, ys + 0.5


def sstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


class Noise:
    """Value noise on a lattice of cx x cy random values, smooth between them, wrapping on both axes."""

    def __init__(self, cx, cy, seed):
        self.cx, self.cy = cx, cy
        self.g = np.random.default_rng(seed).random((cy, cx))

    def __call__(self, u, v):
        x0, y0 = np.floor(u), np.floor(v)
        fx, fy = u - x0, v - y0
        fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        x0 = x0.astype(np.int64) % self.cx
        y0 = y0.astype(np.int64) % self.cy
        x1, y1 = (x0 + 1) % self.cx, (y0 + 1) % self.cy
        g = self.g
        a = g[y0, x0] * (1 - fx) + g[y0, x1] * fx
        b = g[y1, x0] * (1 - fx) + g[y1, x1] * fx
        return a * (1 - fy) + b * fy


def fbm(u, v, cx, cy, seed, octaves=3):
    """Octaves of Noise (each twice as fine, half as strong), 0..1; periodic over cx x cy lattice units."""
    tot, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        k = 1 << o
        tot = tot + amp * Noise(cx * k, cy * k, seed + 101 * o)(u * k, v * k)
        norm += amp
        amp *= 0.5
    return tot / norm


def quant(x, levels=16):
    return np.round(np.clip(x, 0.0, 1.0) * (levels - 1)) / (levels - 1)


def rgba(alpha, lum=None, rgb=None):
    """alpha (0..1) with a grey (lum, 0..1) or a colour (rgb: h x w x 3, 0..1): RGBA bytes, 16 levels a channel."""
    h, w = alpha.shape
    img = np.zeros((h, w, 4), np.uint8)
    if rgb is None:
        lv = np.ones((h, w)) if lum is None else np.broadcast_to(lum, (h, w))
        lv = (quant(lv) * 255 + 0.5).astype(np.uint8)
        for k in range(3):
            img[..., k] = lv
    else:
        for k in range(3):
            img[..., k] = (quant(rgb[..., k]) * 255 + 0.5).astype(np.uint8)
    img[..., 3] = (quant(alpha) * 255 + 0.5).astype(np.uint8)
    img[img[..., 3] == 0] = 0
    return img


def over(dst, src):
    """src over dst (both h x w x 4 floats 0..1, colour not premultiplied)."""
    sa, da = src[..., 3:4], dst[..., 3:4]
    oa = sa + da * (1 - sa)
    rgb = np.where(oa > 0, (src[..., :3] * sa + dst[..., :3] * da * (1 - sa)) / np.maximum(oa, 1e-6), 0)
    return np.concatenate([rgb, oa], axis=2)


def layer(alpha, col):
    """A float RGBA layer of one colour (0..255 tuple) with this alpha."""
    h, w = alpha.shape
    out = np.zeros((h, w, 4))
    out[..., 0], out[..., 1], out[..., 2] = col[0] / 255.0, col[1] / 255.0, col[2] / 255.0
    out[..., 3] = np.clip(alpha, 0, 1)
    return out


def to_bytes(f):
    return rgba(f[..., 3], rgb=f[..., :3])


def drawn(w, h, paint, ss=4, blur=0.0):
    """A mask (0..1, h x w) painted with PIL at `ss` times the size (`paint(draw, s)`, s the scale), reduced smoothly."""
    im = Image.new("L", (w * ss, h * ss), 0)
    paint(ImageDraw.Draw(im), ss)
    if blur > 0:
        from PIL import ImageFilter
        im = im.filter(ImageFilter.GaussianBlur(blur * ss))
    im = im.resize((w, h), Image.LANCZOS)
    return np.asarray(im, np.float64) / 255.0


def soft(mask, radius):
    """A soft halo of a mask (a small separable blur, pure numpy)."""
    r = max(1, int(math.ceil(radius * 2)))
    xs = np.arange(-r, r + 1)
    k = np.exp(-(xs / max(radius, 0.1)) ** 2)
    k /= k.sum()
    out = np.apply_along_axis(lambda m: np.convolve(m, k, mode="same"), 0, mask)
    out = np.apply_along_axis(lambda m: np.convolve(m, k, mode="same"), 1, out)
    return out


def glowing(mask, radius=2.5, strength=0.55):
    """A white mark with its halo (alpha), 0..1."""
    return np.clip(np.maximum(mask, soft(mask, radius) * strength * 1.6), 0, 1)


# ============================================================================ zones (128x64, seamless along x)
# Across a frame: rows 0-15 its top edge (the zone's own edge at row 12: a halo outside it, a rim inside it), rows 16-47
# its inside (repeated by the game across a thick zone: periodic over these 32 rows), rows 48-63 its bottom edge (the
# zone's edge at row 52). The patterns are periodic along x (128) and across (32 rows: v = y / 32).
PERIOD_Y = 32.0


def zone_profile(x, y):
    """(body alpha, rim) across the tile: the zone's edges at EDGE0 / EDGE1 (alpha 0.55 there), wavering a little along
    it (never a ruled line), a halo outside fading within ~10 px, a brighter rim just inside, uneven along it; whole (1)
    from row 16 to row 47 (the inside the game repeats)."""
    u = x / ZW
    wob0 = (Noise(6, 1, 7)(u * 6, 0 * u) - 0.5) * 3.0
    wob1 = (Noise(6, 1, 8)(u * 6, 0 * u) - 0.5) * 3.0
    d = np.minimum(y - (EDGE0 + wob0), (EDGE1 + wob1) - y)
    outside = 0.55 * np.exp(-(np.minimum(d, 0.0) / 5.0) ** 2)
    inside = 0.55 + 0.45 * sstep(0.0, 2.5, d)
    body = np.where(d >= 0, inside, outside)
    rim = np.exp(-((d - 0.9) / 0.9) ** 2) * (0.6 + 0.4 * Noise(8, 2, 9)(u * 8, (y < ZH / 2) * 1.0))
    return body, rim


def wrap_y(dy):
    """A distance across, the shortest over the 32-row period."""
    return (dy + PERIOD_Y / 2) % PERIOD_Y - PERIOD_Y / 2


def zone_frames(theme):
    """The frames of a nappe: its pattern boiling in place (a loop: the noise sampled along a small circle); the game
    scrolls it along the zone (the wind of a sweep, the plasma of a comet) and drifts its particles."""
    x, y = grid(ZW, ZH)
    body, rim = zone_profile(x, y)
    u, v = x / ZW, y / PERIOD_Y  # one period along; one period across every 32 rows
    frames = []
    for f in range(ZFRAMES):
        a = TAU * f / ZFRAMES
        cu, cv = math.cos(a) * 0.35, math.sin(a) * 0.35  # the loop, in lattice cells
        if theme == "wind":
            # Speed lines (the game blows them toward the sweep): four a period across, each broken in dashes of its own.
            p = 0.22 * sstep(0.5, 0.9, fbm(u * 8 + cu, v * 3 + cv, 8, 3, 12, 2))
            for k in range(4):
                yk = 16.0 + (k + 0.5) * PERIOD_Y / 4 + 1.2 * math.sin(k * 2.3)
                wob = 0.8 * np.sin(TAU * (u * 2 + k * 0.37))
                dash = sstep(0.5, 0.75, Noise(5, 1, 13 + k)(u * 5 + cu, 0 * u + k * 0.3 + cv))
                p = np.maximum(p, np.exp(-(wrap_y(y - yk - wob) / 0.9) ** 2) * dash * (0.55 + 0.45 * (k % 2)))
            base = 0.32
        elif theme == "field":
            # Ripples of a gravity field, wavering, uneven.
            wob = fbm(u * 4 + cu, v * 2 + cv, 4, 2, 21, 2)
            c = np.cos(TAU * (6 * u + 1.1 * wob))
            amp = 0.4 + 0.6 * Noise(5, 1, 23)(u * 5 + cu, v + cv)
            p = sstep(0.5, 1.0, c) * amp + 0.18 * fbm(u * 6 + cu, v * 2 + cv, 6, 2, 22, 2)
            base = 0.3
        elif theme == "cracks":
            # The ground cracking, glowing: Voronoi edges (wrapping along and across), the glow beating along them.
            rng = np.random.default_rng(31)
            pts = np.array([[(i + 0.2 + 0.6 * rng.random()) * ZW / 8, 16.0 + (0.2 + 0.6 * rng.random()) * PERIOD_Y] for i in range(8)])
            d1 = np.full(x.shape, 1e9)
            d2 = np.full(x.shape, 1e9)
            for px, py in pts:
                for dx in (-ZW, 0, ZW):
                    for dy in (-2 * PERIOD_Y, -PERIOD_Y, 0, PERIOD_Y, 2 * PERIOD_Y):
                        dd = np.hypot(x - px - dx, y - py - dy)
                        d2 = np.where(dd < d1, d1, np.minimum(d2, dd))
                        d1 = np.minimum(d1, dd)
            crack = np.exp(-((d2 - d1) / 1.3) ** 2)
            beat = 0.55 + 0.45 * np.sin(TAU * (u * 3) - a)
            p = np.clip(crack * beat + 0.12 * fbm(u * 8, v * 2, 8, 2, 32, 2), 0, 1)
            base = 0.18
        elif theme == "acid":
            # Vapour boiling.
            n = fbm(u * 6 + cu, v * 2 + cv, 6, 2, 41, 3)
            p = sstep(0.38, 0.85, n)
            base = 0.32
        elif theme == "stomach":
            # A membrane and its veins, pulsing.
            pulse = 0.8 + 0.2 * math.sin(a)
            n = Noise(7, 2, 51)(u * 7 + cu * 0.5, v * 2 + cv * 0.5)
            ridge = 1 - np.abs(2 * n - 1)
            p = (sstep(0.8, 0.97, ridge) * 0.9 + 0.25 * fbm(u * 8 + cu, v * 2 + cv, 8, 2, 52, 2)) * pulse
            base = 0.34
        elif theme == "heat":
            # Tongues of heat, flickering up.
            n = fbm(u * 9 + cu, v * 1 + cv, 9, 1, 61, 3)
            p = sstep(0.42, 0.8, n)
            base = 0.28
        elif theme == "plasma":
            # Filaments of plasma (the game streams them along the comet).
            n = Noise(6, 3, 71)(u * 6 + cu, v * 3 + cv)
            ridge = 1 - np.abs(2 * n - 1)
            p = np.clip(ridge ** 7 + 0.28 * fbm(u * 8 + cu, v * 2 + cv, 8, 2, 72, 2), 0, 1)
            base = 0.26
        elif theme == "time":
            # Golden dust swirling, twinkling.
            n = fbm(u * 4 + cu, v + cv, 4, 1, 81, 3)
            p = 0.5 * sstep(0.4, 0.9, n)
            rng = np.random.default_rng(82)
            for _ in range(14):
                sx, sy, ph = rng.random() * ZW, 16.0 + rng.random() * PERIOD_Y, rng.random()
                tw = max(0.0, math.sin(TAU * (f / ZFRAMES + ph)))
                dd = np.hypot(np.minimum(np.abs(x - sx), ZW - np.abs(x - sx)), wrap_y(y - sy))
                p = np.maximum(p, tw * np.exp(-(dd / 0.9) ** 2))
            base = 0.3
        else:
            raise ValueError(theme)
        alpha = body * (base + (1 - base) * p) + 0.6 * rim
        lum = np.clip(0.62 + 0.38 * p + 0.35 * rim, 0, 1)
        frames.append(rgba(np.clip(alpha, 0, 1), lum))
    return frames


ZONE_THEMES = ["wind", "field", "cracks", "acid", "stomach", "heat", "plasma", "time"]


# ============================================================================ motes (16x16, 4 frames)
def mote_frames(kind):
    out = []
    for f in range(4):
        t = f / 4.0
        if kind == "ember":
            s = 1.0 + 0.35 * math.sin(TAU * t)

            def paint(d, k, s=s):
                c = 8 * k
                r = 5.5 * s * k
                d.polygon([(c, c - r), (c + r * 0.35, c), (c, c + r), (c - r * 0.35, c)], fill=255)
                d.polygon([(c - r, c), (c, c - r * 0.35), (c + r, c), (c, c + r * 0.35)], fill=255)
            m = drawn(16, 16, paint)
        elif kind == "bubble":
            wob = 0.4 * math.sin(TAU * t)

            def paint(d, k, wob=wob):
                d.ellipse([(3 - wob) * k, (3 + wob) * k, (13 + wob) * k, (13 - wob) * k], outline=255, width=int(1.4 * k))
                d.ellipse([5.5 * k, 5.5 * k, 7.5 * k, 7.5 * k], fill=255)
            m = drawn(16, 16, paint)
        elif kind == "shard":
            a = TAU * t / 2

            def paint(d, k, a=a):
                pts = [(8 + math.cos(a + q) * rr, 8 + math.sin(a + q) * rr) for q, rr in ((0, 6.5), (1.8, 2.2), (math.pi, 6.5), (math.pi + 1.8, 2.2))]
                d.polygon([(px * k, py * k) for px, py in pts], fill=255)
            m = drawn(16, 16, paint)
        elif kind == "mote":
            r = 2.6 + 0.8 * math.sin(TAU * t)
            x, y = grid(16, 16)
            m = np.exp(-((np.hypot(x - 8, y - 8)) / r) ** 2)
        elif kind == "leaf":
            a = TAU * t

            def paint(d, k, a=a):
                pts = []
                for q in range(16):
                    s = q / 15.0
                    w = math.sin(math.pi * s) * 2.8
                    pts.append((-6 + 12 * s, -w))
                for q in range(15, -1, -1):
                    s = q / 15.0
                    w = math.sin(math.pi * s) * 2.8
                    pts.append((-6 + 12 * s, w))
                ca, sa = math.cos(a), math.sin(a)
                d.polygon([((8 + px * ca - py * sa) * k, (8 + px * sa + py * ca) * k) for px, py in pts], fill=255)
            m = drawn(16, 16, paint)
        elif kind == "gear":
            a = TAU * t / 6

            def paint(d, k, a=a):
                pts = []
                for q in range(24):
                    ang = a + TAU * q / 24
                    rr = 6.6 if (q // 2) % 2 == 0 else 4.8
                    pts.append(((8 + math.cos(ang) * rr) * k, (8 + math.sin(ang) * rr) * k))
                d.polygon(pts, fill=255)
                d.ellipse([6 * k, 6 * k, 10 * k, 10 * k], fill=0)
            m = drawn(16, 16, paint)
        elif kind == "streak":
            x, y = grid(16, 16)
            head = 13 - 2 * math.sin(TAU * t)
            m = np.where(x <= head, np.clip((x - 1) / (head - 1), 0, 1) ** 1.5, np.exp(-((x - head) / 1.2) ** 2)) * np.exp(-((y - 8) / 1.0) ** 2)
        else:
            raise ValueError(kind)
        out.append(rgba(glowing(m, 1.2, 0.5)))
    return out


MOTES = ["ember", "bubble", "shard", "mote", "leaf", "gear", "streak"]


# ============================================================================ seals (96x96)
C0 = SEAL / 2.0


def seal_ring():
    def paint(d, k):
        c = C0 * k
        for r, wdt in ((44.0, 2.6), (36.5, 1.3)):
            d.ellipse([c - r * k, c - r * k, c + r * k, c + r * k], outline=255, width=int(wdt * k))
        for q in range(16):
            a = TAU * q / 16 - math.pi / 2
            ca, sa = math.cos(a), math.sin(a)
            r = 40.3
            px, py = C0 + ca * r, C0 + sa * r
            kind = q % 4
            if kind == 0:  # a diamond stud
                pts = [(px + ca * 3.2, py + sa * 3.2), (px - sa * 2.2, py + ca * 2.2), (px - ca * 3.2, py - sa * 3.2), (px + sa * 2.2, py - ca * 2.2)]
                d.polygon([(qx * k, qy * k) for qx, qy in pts], fill=255)
            elif kind == 2:  # a rune: a tick and its bar
                d.line([((px - ca * 2.4) * k, (py - sa * 2.4) * k), ((px + ca * 2.4) * k, (py + sa * 2.4) * k)], fill=255, width=int(1.3 * k))
                d.line([((px - sa * 1.8) * k, (py + ca * 1.8) * k), ((px + sa * 1.8) * k, (py - ca * 1.8) * k)], fill=255, width=int(1.1 * k))
            else:  # a dot
                d.ellipse([(px - 1.1) * k, (py - 1.1) * k, (px + 1.1) * k, (py + 1.1) * k], fill=255)
    m = drawn(SEAL, SEAL, paint)
    return [rgba(glowing(m, 2.0, 0.45), 0.92 + 0.08 * m)]


def seal_fill():
    frames = []
    n = 24
    x, y = grid(SEAL, SEAL)
    ang = (np.arctan2(y - C0, x - C0) + math.pi / 2) % TAU  # 0 at the top, clockwise
    rr = np.hypot(x - C0, y - C0)
    band = np.exp(-((rr - 31.0) / 2.1) ** 2)
    track = 0.3 * np.exp(-((rr - 31.0) / 0.8) ** 2)
    for f in range(n):
        k = f / (n - 1)
        end = TAU * k
        on = np.where(ang <= end, 1.0, 0.0) if k > 0 else np.zeros_like(ang)
        # Brighter toward its head; the head a bright bead.
        lit = band * on * (0.6 + 0.4 * np.clip(ang / max(end, 1e-6), 0, 1))
        if k > 0:
            hx, hy = C0 + math.sin(end) * 31.0, C0 - math.cos(end) * 31.0
            lit = np.maximum(lit, np.exp(-(np.hypot(x - hx, y - hy) / 3.4) ** 2))
        m = np.maximum(track, lit)
        frames.append(rgba(glowing(m, 2.2, 0.5), 0.85 + 0.15 * lit))
    return frames


def glyph(kind):
    def paint(d, k):
        c = C0

        def P(pts):
            return [((c + px) * k, (c + py) * k) for px, py in pts]

        def arc(cx, cy, r, a0, a1, w):
            d.arc([(c + cx - r) * k, (c + cy - r) * k, (c + cx + r) * k, (c + cy + r) * k], a0, a1, fill=255, width=int(w * k))
        if kind == "claw":
            for off in (-8, 0, 8):
                pts = []
                for q in range(12):
                    s = q / 11.0
                    pts.append((off - 9 + 18 * s + 3 * math.sin(math.pi * s), -15 + 30 * s))
                for q in range(11, -1, -1):
                    s = q / 11.0
                    w = 2.6 * math.sin(math.pi * min(1.0, s * 1.15))
                    pts.append((off - 9 + 18 * s + 3 * math.sin(math.pi * s) + w, -15 + 30 * s - w * 0.4))
                d.polygon(P(pts), fill=255)
        elif kind == "heart":
            pts = []
            for q in range(64):
                t = TAU * q / 64
                hx = 16 * math.sin(t) ** 3
                hy = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
                pts.append((hx * 1.15, hy * 1.15 + 1))
            d.polygon(P(pts), outline=255, width=int(3 * k))
            d.polygon(P([(px * 0.45, py * 0.45 + 1) for px, py in pts]), fill=255)
        elif kind == "eye":
            up = [(-20 + 40 * q / 20, -11 * math.sin(math.pi * q / 20)) for q in range(21)]
            lo = [(20 - 40 * q / 20, 11 * math.sin(math.pi * q / 20)) for q in range(21)]
            d.polygon(P(up + lo), outline=255, width=int(2.6 * k))
            d.ellipse([(c - 7) * k, (c - 7) * k, (c + 7) * k, (c + 7) * k], fill=255)
            d.ellipse([(c - 2.5) * k, (c - 2.5) * k, (c + 2.5) * k, (c + 2.5) * k], fill=0)
        elif kind == "chain":
            d.ellipse([(c - 21) * k, (c - 8) * k, (c + 1) * k, (c + 8) * k], outline=255, width=int(3.2 * k))
            d.ellipse([(c - 1) * k, (c - 8) * k, (c + 21) * k, (c + 8) * k], outline=255, width=int(3.2 * k))
        elif kind == "maw":
            d.ellipse([(c - 21) * k, (c - 21) * k, (c + 21) * k, (c + 21) * k], outline=255, width=int(2.6 * k))
            for q in range(10):
                a = TAU * q / 10
                ca, sa = math.cos(a), math.sin(a)
                d.polygon(P([(ca * 20 - sa * 4, sa * 20 + ca * 4), (ca * 9, sa * 9), (ca * 20 + sa * 4, sa * 20 - ca * 4)]), fill=255)
        elif kind == "spiral":
            pts = []
            for q in range(120):
                t = q / 119.0
                a = t * TAU * 2.6
                r = 2 + 19 * t
                pts.append((math.cos(a) * r, math.sin(a) * r))
            d.line(P(pts), fill=255, width=int(3 * k), joint="curve")
        elif kind == "seed":
            pts = []
            for q in range(40):
                t = TAU * q / 40
                r = 9 * (1 - 0.45 * math.sin(t))
                pts.append((math.cos(t) * r * 0.85, 5 + math.sin(t) * r))
            d.polygon(P(pts), fill=255)
            d.line(P([(0, -3), (0, -14)]), fill=255, width=int(2.4 * k))
            d.polygon(P([(0, -12), (-10, -20), (-3, -11)]), fill=255)
            d.polygon(P([(0, -14), (9, -21), (3, -12)]), fill=255)
        elif kind == "knot":
            arc(-7, 0, 10, 0, 360, 3)
            arc(7, 0, 10, 0, 360, 3)
            d.line(P([(-19, 12), (-6, 0), (6, 0), (19, -12)]), fill=255, width=int(3 * k))
        elif kind == "star":
            pts = []
            for q in range(8):
                a = TAU * q / 8 - math.pi / 2
                r = 21 if q % 2 == 0 else 6
                pts.append((math.cos(a) * r, math.sin(a) * r))
            d.polygon(P(pts), fill=255)
        elif kind == "fist":
            d.ellipse([(c - 8) * k, (c - 8) * k, (c + 8) * k, (c + 8) * k], fill=255)
            for q in range(7):
                a = TAU * q / 7 + 0.3
                ca, sa = math.cos(a), math.sin(a)
                mid = (ca * 14 + sa * 3, sa * 14 - ca * 3)
                d.line(P([(ca * 9, sa * 9), mid, (ca * 21, sa * 21)]), fill=255, width=int(2.2 * k))
        elif kind == "rib":
            for q, off in enumerate((-11, 0, 11)):
                w = 19 - 3 * abs(q - 1)
                arc(0, off + 10, w, 200, 340, 3)
            d.line(P([(0, -17), (0, 16)]), fill=255, width=int(3 * k))
        elif kind == "gear":
            pts = []
            for q in range(32):
                a = TAU * q / 32
                r = 20 if (q // 2) % 2 == 0 else 15
                pts.append((math.cos(a) * r, math.sin(a) * r))
            d.polygon(P(pts), fill=255)
            d.ellipse([(c - 7) * k, (c - 7) * k, (c + 7) * k, (c + 7) * k], fill=0)
        else:
            raise ValueError(kind)
    m = drawn(SEAL, SEAL, paint)
    return [rgba(glowing(m, 2.2, 0.55), 0.9 + 0.1 * m)]


GLYPHS = ["claw", "heart", "eye", "chain", "maw", "spiral", "seed", "knot", "star", "fist", "rib", "gear"]


def carapace():
    x, y = grid(SEAL, SEAL)
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    # A hexagonal lattice (three families of lines), denser toward the rim (a dome seen from the front).
    q = rr / 45.0
    warp = 1 + 0.45 * q ** 2
    hx, hy = (x - C0) * warp, (y - C0) * warp
    lat = 0.0
    for a in (0.0, TAU / 6, TAU / 3):
        s = (hx * math.cos(a) + hy * math.sin(a)) / 9.0
        lat = np.maximum(lat, np.exp(-((s - np.round(s)) / 0.09) ** 2))
    inside = sstep(46.0, 44.0, rr)
    rim = np.exp(-((rr - 44.0) / 1.8) ** 2)
    frames = []
    for f in range(4):
        sweep = np.exp(-(((ang - TAU * f / 4 + math.pi) % TAU - math.pi) / 0.6) ** 2)
        m = np.maximum(inside * lat * (0.18 + 0.6 * q ** 3) * (0.7 + 0.6 * sweep), rim * (0.85 + 0.15 * sweep))
        m = np.maximum(m, inside * 0.08)
        frames.append(rgba(glowing(m, 2.0, 0.4), 0.82 + 0.18 * np.clip(rim + sweep * inside * 0.5, 0, 1)))
    return frames


BRASS_D, BRASS, BRASS_L = (110, 74, 34), (205, 150, 70), (255, 224, 150)
GLASS_D, GLASS = (10, 24, 28), (28, 70, 74)


def dial():
    x, y = grid(SEAL, SEAL)
    rr = np.hypot(x - C0, y - C0)
    out = np.zeros((SEAL, SEAL, 4))
    # The glass face: dark teal, lighter toward its middle.
    face = sstep(40.5, 39.5, rr)
    k = np.clip(1 - rr / 40.0, 0, 1)[..., None]
    col = np.array(GLASS_D) / 255.0 * (1 - k) + np.array(GLASS) / 255.0 * k
    out = over(out, np.concatenate([col, (face * 0.92)[..., None]], 2))
    # Its inner ring.
    out = over(out, layer(np.exp(-((rr - 24.0) / 0.7) ** 2) * 0.55, (120, 220, 210)))
    # The ticks: twelve, the four quarters long and gold.

    def ticks(d, s):
        for q in range(12):
            a = TAU * q / 12
            ca, sa = math.sin(a), -math.cos(a)
            r0 = 29.5 if q % 3 == 0 else 32.5
            d.line([((C0 + ca * r0) * s, (C0 + sa * r0) * s), ((C0 + ca * 37.5) * s, (C0 + sa * 37.5) * s)], fill=255,
                   width=int((3.2 if q % 3 == 0 else 1.6) * s))
    tk = drawn(SEAL, SEAL, ticks)
    out = over(out, layer(tk, (255, 236, 200)))
    # The brass bezel, lit from the top left, its rivets.
    bez = sstep(39.0, 40.5, rr) * sstep(47.0, 45.5, rr)
    light = np.clip(0.5 - 0.5 * ((x - C0) * 0.62 + (y - C0) * 0.78) / 46.0, 0, 1)[..., None]
    bcol = np.array(BRASS_D) / 255.0 * (1 - light) + np.array(BRASS_L) / 255.0 * light
    out = over(out, np.concatenate([bcol, bez[..., None]], 2))
    for q in range(8):
        a = TAU * q / 8 + TAU / 16
        px, py = C0 + math.cos(a) * 43.2, C0 + math.sin(a) * 43.2
        out = over(out, layer(sstep(1.6, 0.8, np.hypot(x - px, y - py)), BRASS_L))
    out = over(out, layer(np.exp(-((rr - 46.5) / 0.6) ** 2) * 0.9, (40, 22, 8)))
    # A glint on the glass (top left).
    gl = sstep(38.0, 36.0, rr) * np.exp(-((np.hypot(x - C0 + 14, y - C0 + 16) - 20) / 3.0) ** 2) * ((x + y) < C0 * 1.6)
    out = over(out, layer(gl * 0.28, (255, 255, 255)))
    return [to_bytes(out)]


def hand(minute):
    def paint(d, k):
        c = C0
        if minute:
            pts = [(0, -36), (1.6, -8), (2.2, 6), (0, 9), (-2.2, 6), (-1.6, -8)]
        else:
            pts = [(0, -23), (4.2, -14), (2.6, -6), (3.4, 5), (0, 8), (-3.4, 5), (-2.6, -6), (-4.2, -14)]
        d.polygon([((c + px) * k, (c + py) * k) for px, py in pts], fill=255)
    m = drawn(SEAL, SEAL, paint)
    x, y = grid(SEAL, SEAL)
    if minute:
        # White steel (the game tints it in the dial's colour), its edge darker.
        lum = 0.75 + 0.25 * (x < C0)
        return [rgba(np.clip(m * 1.1, 0, 1), lum)]
    out = layer(m, BRASS)
    out = over(out, layer(m * (x < C0) * 0.5, BRASS_L))
    # Its pin, in the middle of every hand.
    rr = np.hypot(x - C0, y - C0)
    out = over(out, layer(sstep(4.6, 3.6, rr), BRASS_D))
    out = over(out, layer(sstep(3.4, 2.4, rr), BRASS_L))
    out = over(out, layer(sstep(1.4, 0.6, np.hypot(x - C0 + 1, y - C0 + 1)), (255, 255, 240)))
    return [to_bytes(out)]


def portal():
    x, y = grid(SEAL, SEAL)
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    disc = sstep(45.0, 36.0, rr)
    frames = []
    for f in range(8):
        t = f / 8.0
        arms = 0.5 + 0.5 * np.cos(3 * ang + 0.22 * rr - TAU * t)
        core = np.exp(-(rr / 10.0) ** 2)
        m = np.clip(disc * (0.25 + 0.55 * arms ** 2) + core * 0.8 + np.exp(-((rr - 40.0) / 2.0) ** 2) * 0.7, 0, 1)
        frames.append(rgba(m, 0.7 + 0.3 * np.clip(arms * disc + core, 0, 1)))
    return frames


def portal_shut():
    x, y = grid(SEAL, SEAL)
    rr = np.hypot(x - C0, y - C0)
    ang = np.arctan2(y - C0, x - C0)
    ring = sstep(36.0, 37.5, rr) * sstep(46.0, 44.5, rr)
    n = fbm((ang / TAU + 0.5) * 8, rr / 46.0 * 2, 8, 2, 91, 3)
    out = layer(ring * 0.95, (70, 58, 96))
    out = over(out, layer(ring * sstep(0.5, 0.8, n) * 0.7, (120, 104, 150)))
    # Its cracks, and six runes gone dim.
    crack = ring * np.exp(-(((ang * 6 / TAU * 3) % 1 - 0.5) / 0.04) ** 2) * (n > 0.45)
    out = over(out, layer(crack, (24, 16, 40)))
    for q in range(6):
        a = TAU * q / 6 - math.pi / 2
        px, py = C0 + math.cos(a) * 41.0, C0 + math.sin(a) * 41.0
        out = over(out, layer(sstep(2.2, 1.2, np.hypot(x - px, y - py)), (190, 150, 255)))
    out = over(out, layer(np.exp(-((rr - 46.5) / 0.7) ** 2) * 0.8, (16, 10, 26)))
    return [to_bytes(out)]


def lever(on):
    x, y = grid(SEAL, SEAL)
    out = np.zeros((SEAL, SEAL, 4))

    def plinth(d, k):
        d.rounded_rectangle([22 * k, 78 * k, 74 * k, 95 * k], radius=4 * k, fill=255)
    pl = drawn(SEAL, SEAL, plinth)
    light = np.clip(1.0 - (y - 78) / 17.0, 0, 1)[..., None]
    col = np.array(BRASS_D) / 255.0 * (1 - light) + np.array(BRASS) / 255.0 * light
    out = over(out, np.concatenate([col, pl[..., None]], 2))
    out = over(out, layer(pl * np.exp(-((y - 79.5) / 0.8) ** 2), BRASS_L))
    a = math.radians(40 if on else -40)
    tip = (C0 + math.sin(a) * 40, 80 - math.cos(a) * 40)

    def arm(d, k):
        d.line([(C0 * k, 80 * k), (tip[0] * k, tip[1] * k)], fill=255, width=int(5 * k))
    am = drawn(SEAL, SEAL, arm)
    out = over(out, layer(am, (150, 150, 160)))
    out = over(out, layer(am * 0.35 * ((x + y) < (C0 + 80) * 0.98), (230, 230, 240)))  # its lit side
    knob = sstep(7.5, 6.0, np.hypot(x - tip[0], y - tip[1]))
    out = over(out, layer(knob, (60, 200, 120) if on else (230, 150, 40)))
    out = over(out, layer(sstep(3.0, 1.8, np.hypot(x - tip[0] + 2, y - tip[1] + 2)), (220, 255, 230) if on else (255, 236, 180)))
    pivot = sstep(5.5, 4.2, np.hypot(x - C0, y - 80))
    out = over(out, layer(pivot, BRASS_L))
    out = over(out, layer(sstep(2.0, 1.0, np.hypot(x - C0, y - 80)), BRASS_D))
    return [to_bytes(out)]


def panel():
    x, y = grid(SEAL, SEAL)

    def box(d, k):
        d.rounded_rectangle([1 * k, 1 * k, 95 * k, 95 * k], radius=9 * k, fill=255)
    m = drawn(SEAL, SEAL, box)

    def rim(d, k):
        d.rounded_rectangle([1.5 * k, 1.5 * k, 94.5 * k, 94.5 * k], radius=9 * k, outline=255, width=int(1.2 * k))
    rm = drawn(SEAL, SEAL, rim)
    out = layer(m * 0.86, (12, 11, 22))
    out = over(out, layer(m * np.clip(1 - y / 40.0, 0, 1) * 0.12, (120, 110, 170)))
    out = over(out, layer(rm * 0.85, (120, 96, 60)))
    for cx, cy in ((7, 7), (89, 7), (7, 89), (89, 89)):
        out = over(out, layer(sstep(2.2, 1.2, np.hypot(x - cx, y - cy)), BRASS))
    return [to_bytes(out)]


# ============================================================================ strips (64x16)
def strip_caps(w0, w1):
    """An alpha ramp in along the start cap and out along the end cap (strips that fade at their ends)."""
    x, _ = grid(SW, SH)
    return sstep(0.0, w0, x) * sstep(float(SW), float(SW) - w1, x)


def strip_frames(kind):
    x, y = grid(SW, SH)
    dy = y - SH / 2.0
    frames = []
    count = {"gaze": 4, "aim": 4, "edge": 4, "front": 4, "plate": 4, "chain": 2}.get(kind, 1)
    for f in range(count):
        t = f / float(count)
        u = (x - 16) / 32.0  # body: one period over 16..47
        if kind == "gaze":
            crack = Noise(4, 2, 101)((u - t) * 4, (dy / 8 + 1) * 1)
            core = np.exp(-(dy / 1.7) ** 2)
            halo = np.exp(-(dy / (4.2 + 1.2 * crack)) ** 2) * 0.7
            m = np.maximum(core, halo)
            # A flare at its start, frayed at its end.
            flare = np.exp(-(np.hypot(x - 7, dy) / 5.0) ** 2)
            m = np.maximum(m * sstep(0.0, 6.0, x), flare) * sstep(64.0, 52.0, x + 6 * (Noise(8, 2, 102)(x / 8, y / 8 + t * 2) - 0.5))
            frames.append(rgba(np.clip(m, 0, 1), 0.82 + 0.18 * core))
        elif kind == "aim":
            ph = ((x - 2 * f) % 8) - 4
            dia = np.clip(1.0 - (np.abs(ph) + np.abs(dy) * 1.3) / 2.6, 0, 1)
            line = np.exp(-(dy / 0.8) ** 2) * 0.45
            m = np.maximum(dia, line) * strip_caps(10, 12)
            frames.append(rgba(glowing(m, 1.2, 0.45)))
        elif kind == "edge":
            spark = Noise(8, 1, 111)((x / 8 - 2 * t * 8 / 8), 0 * x)
            m = (np.exp(-(dy / 1.4) ** 2) * (0.7 + 0.3 * spark) + np.exp(-(dy / 4.0) ** 2) * 0.35) * strip_caps(14, 14)
            frames.append(rgba(np.clip(m, 0, 1)))
        elif kind == "front":
            yc = 1.3 * np.sin(TAU * ((x - 16) / 32.0 - t))
            d2 = dy - yc
            m = np.exp(-(d2 / 1.2) ** 2) + np.exp(-(d2 / 4.0) ** 2) * 0.35
            sp = Noise(16, 4, 121)(x / 4, (y / 4 + t * 4))
            m = np.maximum(m, (d2 < 0) * (d2 > -6) * sstep(0.8, 0.95, sp))
            frames.append(rgba(np.clip(m * strip_caps(6, 6), 0, 1), 0.85 + 0.15 * np.exp(-(d2 / 1.2) ** 2)))
        elif kind == "plate":
            rail = np.exp(-((y - 13.5) / 1.4) ** 2)
            chev = ((x + np.abs(y - 7) * 0.9 - 4 * f) % 8)
            ch = (chev < 3.0) * sstep(12.0, 9.0, y) * sstep(2.0, 4.0, y) * 0.7
            up = np.clip((y - 2) / 12.0, 0, 1) ** 1.5 * 0.35
            m = np.clip(np.maximum(np.maximum(rail, ch), up), 0, 1) * strip_caps(4, 4)
            frames.append(rgba(m, 0.8 + 0.2 * rail))
        elif kind == "chain":
            out = np.zeros((SH, SW, 4))
            steel = (150, 182, 204)

            def link_flat(cx):
                return sstep(1.2, 0.4, np.abs(np.hypot((x - cx) / 7.5, dy / 4.2) - 1.0) * 6.0)

            def link_edge(cx):
                return sstep(1.0, 0.0, np.maximum(np.abs(x - cx) - 7.0, np.abs(dy) - 1.4))
            m = np.zeros((SH, SW))
            for cx in (24.0, 56.0, -8.0):
                m = np.maximum(m, link_flat(cx))
            e = np.zeros((SH, SW))
            for cx in (8.0, 40.0, 72.0):
                e = np.maximum(e, link_edge(cx))
            # Its two caps: an anchor ring (the vent's, the arm's), the links ending on it.
            ring0 = sstep(1.3, 0.5, np.abs(np.hypot(x - 7.0, dy) - 5.2))
            ring1 = sstep(1.3, 0.5, np.abs(np.hypot(x - 57.0, dy) - 5.2))
            m = np.where(x < 16, np.maximum(ring0, e * (x > 11)), np.where(x >= 48, np.maximum(ring1, m * (x < 52)), m))
            e = np.where(x < 16, 0, np.where(x >= 48, e * (x < 53), e))
            out = over(out, layer(np.maximum(m, e), (34, 42, 60)))
            light = np.clip(0.5 - dy / 6.0, 0, 1)
            inner = np.maximum(m, e) * sstep(0.2, 0.9, np.maximum(m, e))
            out = over(out, layer(inner * 0.95, steel))
            out = over(out, layer(inner * light * (0.5 + 0.5 * (((x - 16 * f) % 32) < 12)), (230, 245, 255)))
            frames.append(to_bytes(out))
        elif kind == "blade":
            out = np.zeros((SH, SW, 4))
            # The steel: spine (top) dark, flat lighter, the edge (bottom) bright; its tip at the end, its hinge at the start.
            top, edge = 3.0, 12.5
            tipk = np.clip((x - 48.0) / 15.5, 0, 1)  # its tip in the end cap only (the body repeats)
            lo = edge - tipk * 4.5
            hi = top + tipk ** 1.4 * 9.0
            m = sstep(hi - 0.6, hi + 0.6, y) * sstep(lo + 0.6, lo - 0.6, y) * sstep(63.5, 62.0, x)
            depth = np.clip((y - hi) / np.maximum(lo - hi, 0.5), 0, 1)
            col = np.zeros((SH, SW, 3))
            for k, (a, b) in enumerate(zip((70, 84, 100), (220, 232, 244))):
                col[..., k] = (a + (b - a) * depth ** 1.6) / 255.0
            out = over(out, np.concatenate([col, m[..., None]], 2))
            out = over(out, layer(m * np.exp(-((y - lo + 0.8) / 0.7) ** 2), (255, 255, 255)))
            bolt = np.hypot(x - 8.0, dy)
            out = over(out, layer(sstep(7.4, 6.4, bolt), BRASS_D))
            out = over(out, layer(sstep(6.2, 5.2, bolt), BRASS))
            out = over(out, layer(sstep(2.4, 1.4, bolt), (40, 26, 10)))
            out = over(out, layer(sstep(5.6, 4.0, np.hypot(x - 6.0, y - 6.0)) * 0.6, BRASS_L))
            frames.append(to_bytes(out))
        elif kind in ("pill", "pill_rim"):
            # A label's capsule: its body (tinted in the label's background), its rim and a sheen on its top (tinted in
            # the colour of its text).
            r = 7.5

            def shape(d, k):
                d.rounded_rectangle([0.5 * k, 0.5 * k, 63.5 * k, 15.5 * k], radius=r * k, fill=255)

            def edge(d, k):
                d.rounded_rectangle([0.8 * k, 0.8 * k, 63.2 * k, 15.2 * k], radius=r * k, outline=255, width=int(1.1 * k))
            m, e = drawn(SW, SH, shape), drawn(SW, SH, edge)
            if kind == "pill":
                frames.append(rgba(m, 0.85 + 0.15 * np.clip(1 - y / 16.0, 0, 1)))
            else:
                sheen = m * np.exp(-((y - 3.2) / 1.6) ** 2) * 0.22
                frames.append(rgba(np.clip(np.maximum(e * 0.7, sheen), 0, 1)))
        elif kind in ("bar", "bar_fill"):
            def shape(d, k):
                d.rounded_rectangle([0.5 * k, 0.5 * k, 63.5 * k, 15.5 * k], radius=7.5 * k, fill=255)
            m = drawn(SW, SH, shape)
            if kind == "bar":
                out = layer(m * 0.95, (50, 38, 64))  # its track: lighter than the panels it lies on
                out = over(out, layer(m * np.clip(1 - y / 6.0, 0, 1) * 0.35, (14, 10, 24)))  # its inner shadow on top
                out = over(out, layer(m * (y > 12) * 0.35, (110, 96, 150)))  # a light under it
                frames.append(to_bytes(out))
            else:
                lum = np.clip(0.72 + 0.28 * (1 - y / 16.0) + 0.25 * np.exp(-((y - 4.0) / 1.5) ** 2), 0, 1)
                stripes = (((x + y) % 8) < 3) * 0.08
                frames.append(rgba(m, np.clip(lum - stripes, 0, 1)))
        elif kind == "socle":
            def shape(d, k):
                d.rounded_rectangle([0.5 * k, 1.5 * k, 63.5 * k, 15.5 * k], radius=3 * k, fill=255)
            m = drawn(SW, SH, shape)
            light = np.clip(1 - (y - 2) / 13.0, 0, 1)[..., None]
            col = np.array((52, 38, 24)) / 255.0 * (1 - light) + np.array((122, 92, 56)) / 255.0 * light
            out = np.concatenate([col, (m * 0.95)[..., None]], 2)
            out = over(out, layer(m * np.exp(-((y - 2.6) / 0.8) ** 2), BRASS_L))
            for cx in (8.0, 24.0, 40.0, 56.0):
                out = over(out, layer(sstep(1.8, 0.9, np.hypot(x - cx, y - 9.0)), BRASS))
            frames.append(to_bytes(out))
        else:
            raise ValueError(kind)
    return frames


STRIPS = ["gaze", "aim", "chain", "edge", "front", "blade", "plate", "pill", "pill_rim", "bar", "bar_fill", "socle"]


# ============================================================================ cones (128x64)
def cone_frames(kind):
    x, y = grid(CW, CH)
    along = x / CW
    s = (y - CH / 2.0) / np.maximum(CH / 2.0 * along, 0.5)  # -1..1 across, at any distance
    inside = sstep(1.04, 0.96, np.abs(s))
    frames = []
    count = {"cone": 6, "wedge": 4, "swipe": 4}[kind]
    for f in range(count):
        t = f / float(count)
        if kind == "cone":
            lateral = 0.55 + 0.45 * np.cos(np.clip(s, -1, 1) * math.pi / 2) ** 2
            radial = (1.0 - 0.45 * along) * sstep(0.0, 0.05, along)
            rays = 0.72 + 0.28 * Noise(9, 2, 141)((s + 1) * 4.5 + 0.35 * math.sin(TAU * t), along * 2)
            m = inside * lateral * radial * rays
            rng = np.random.default_rng(142)
            for _ in range(26):
                a0, s0, ph = rng.random(), rng.random() * 1.6 - 0.8, rng.random()
                aa = (a0 + t / 3.0) % 1.0
                px, py = aa * CW, CH / 2.0 + s0 * CH / 2.0 * aa
                tw = 0.5 + 0.5 * math.sin(TAU * (t + ph))
                m = np.maximum(m, tw * 0.9 * np.exp(-(np.hypot(x - px, y - py) / 0.8) ** 2) * (aa > 0.06))
            frames.append(rgba(np.clip(m, 0, 1), 0.86 + 0.14 * lateral))
        elif kind == "wedge":
            # Leaf veins radiating from the pivot, faint, over a sap-light field brighter toward its two sides.
            n = Noise(10, 4, 151)((s + 1) * 5, along * 4 + 0.3 * math.sin(TAU * t))
            vein = sstep(0.9, 0.985, 1 - np.abs(2 * n - 1))
            pulse = 0.88 + 0.12 * math.sin(TAU * t)
            far = sstep(1.0, 0.86, along) * sstep(0.0, 0.04, along)
            side = 0.3 + 0.25 * np.abs(s) ** 3
            m = inside * far * (side + 0.25 * vein) * pulse
            frames.append(rgba(np.clip(m, 0, 1), 0.82 + 0.18 * vein))
        else:  # swipe: bright along its lower side (the blade), fading to nothing across
            g = np.clip((s + 1) / 2.0, 0, 1) ** 2.2
            streak = 0.75 + 0.25 * Noise(3, 12, 161)(along * 3 - t * 3, (s + 1) * 6)
            far = sstep(1.0, 0.9, along) * sstep(0.0, 0.08, along)
            m = inside * g * streak * far
            frames.append(rgba(np.clip(m, 0, 1), 0.85 + 0.15 * g))
    return frames


CONES = ["cone", "wedge", "swipe"]


# ============================================================================ the sheets
def sheets():
    """[(name, frame w, frame h, pivot, [(clip, frames, kw)])]."""
    zones = [(t, zone_frames(t), {"fps": 8}) for t in ZONE_THEMES]
    motes = [(k, mote_frames(k), {"fps": 8}) for k in MOTES]
    seals = [("ring", seal_ring(), {"fps": 1}), ("fill", seal_fill(), {"fps": 1, "loop": False})]
    seals += [(g, glyph(g), {"fps": 1}) for g in GLYPHS]
    seals += [("carapace", carapace(), {"fps": 6}), ("dial", dial(), {"fps": 1}), ("hand_m", hand(True), {"fps": 1}),
              ("hand_h", hand(False), {"fps": 1}), ("portal", portal(), {"fps": 10}), ("portal_shut", portal_shut(), {"fps": 1}),
              ("lever_off", lever(False), {"fps": 1}), ("lever_on", lever(True), {"fps": 1}), ("panel", panel(), {"fps": 1})]
    strips = [(k, strip_frames(k), {"fps": 12}) for k in STRIPS]
    cones = [(k, cone_frames(k), {"fps": 8}) for k in CONES]
    return [("raid_mark_zones", ZW, ZH, [ZW // 2, ZH // 2], zones, 12),
            ("raid_mark_motes", 16, 16, [8, 8], motes, 16),
            ("raid_mark_seals", SEAL, SEAL, [SEAL // 2, SEAL // 2], seals, 24),
            ("raid_mark_strips", SW, SH, [0, SH // 2], strips, 8),
            ("raid_mark_cones", CW, CH, [0, CH // 2], cones, 8)]


_CACHE = {}


def packed():
    if "s" not in _CACHE:
        _CACHE["s"] = [(name, fw, fh, pivot, kit.pack(clips, fw, fh, columns)) for name, fw, fh, pivot, clips, columns in sheets()]
    return _CACHE["s"]


def outputs():
    out = []
    for name, fw, fh, pivot, (img, meta) in packed():
        out += kit.sheet_entry(name, img, meta, fw, fh, pivot, folder=FOLDER)
    return out


def fresh_outputs():
    _CACHE.clear()
    return outputs()


def review(path):
    """Every sheet on a dark background, x2, labelled (French)."""
    font = ImageFont.truetype(os.path.join(kit.ASSETS, "fonts", "ChakraPetch-Regular.ttf"), 14)
    titles = {"raid_mark_zones": "Nappes des zones (128x64, 6 images, teintées en jeu)",
              "raid_mark_motes": "Particules (16x16)",
              "raid_mark_seals": "Sceaux, glyphes, carapace, cadran, portail, levier, panneau (96x96)",
              "raid_mark_strips": "Bandes : regards, chaîne, bord éclairé, front, lame, plaque, étiquette, barres, socle (64x16)",
              "raid_mark_cones": "Cône de lumière, coin des cisailles, traînée de coupe (128x64)"}
    parts = []
    for name, fw, fh, pivot, (img, meta) in packed():
        z = 2 if fw >= 64 else 4
        im = Image.fromarray(img, "RGBA").resize((img.shape[1] * z, img.shape[0] * z), Image.NEAREST)
        parts.append((titles[name], im))
    w = max(im.width for _, im in parts) + 16
    h = sum(im.height + 30 for _, im in parts) + 8
    sheet = Image.new("RGBA", (w, h), (20, 16, 30, 255))
    d = ImageDraw.Draw(sheet)
    yy = 6
    for title, im in parts:
        d.text((8, yy), title, fill=(235, 240, 220, 255), font=font)
        sheet.alpha_composite(im, (8, yy + 22))
        yy += im.height + 30
    sheet.save(path)
    return path


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        errs = kit.check(fresh_outputs, "raid_marks", "raid_marks.py")
        print("\n".join(errs) or "OK")
        sys.exit(1 if errs else 0)
    if len(sys.argv) > 2 and sys.argv[1] == "--review":
        print(review(sys.argv[2]))
    else:
        kit.build(outputs)
        for rel, data in outputs():
            print(rel, len(data))
