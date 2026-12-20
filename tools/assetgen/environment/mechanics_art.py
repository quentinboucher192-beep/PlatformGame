#!/usr/bin/env python3
"""2.181: the textures of the mechanics (lots 2.172 to 2.180) — sprites/objects/mechanics.png + .json.

    python3 mechanics_art.py                      # the ×1 sheet, installed in assets/sprites/objects
    python3 mechanics_art.py --scale 4 --out DIR  # the same sheet 4 times finer (the ×4 version, proposed on the site)

Every frame is drawn 4 times larger than its scale and reduced (smooth edges), from explicit seeds. Nothing is uniform:
each kind has several variants (grain, wear, stains, rivets) the game picks per object, and the overlays (cracks,
rims, gate bars, glyphs) are drawn over the planet's own terrain tiles by the game (game/gameplay/entities/
MechanicArt.cpp), so that a mechanic takes the colours of the place it stands in. Frames are in logical pixels
(the ×1 size), listed in mechanics.json: {"frames": {"name": [x, y, w, h]}}.
"""
from __future__ import annotations

import argparse
import json
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
OUT = os.path.join(REPO, "assets", "sprites", "objects")
SHEET_W = 256  # logical pixels
SS = 4         # supersampling over the target scale

# (name, w, h) in logical pixels; the order is the packing order.
FRAMES = (
    [(f"crate{i}", 32, 32) for i in range(3)]
    + [(f"carry{i}", 32, 32) for i in range(3)]
    + [("bomb", 32, 32), ("bomb_lit", 32, 32)]
    + [("circuit_off", 32, 32), ("circuit_on", 32, 32)]
    + [("switch_red", 32, 32), ("switch_blue", 32, 32)]
    + [("cannon_base", 32, 32), ("cannon_barrel", 32, 16)]
    + [(f"crack{i}", 32, 32) for i in range(4)]
    + [("rim", 48, 48)]
    + [(f"panel{i}", 16, 16) for i in range(3)]
    + [("glyph_color", 16, 16), ("glyph_beat", 16, 16), ("glyph_boost", 16, 16), ("glyph_key", 16, 16)]
    + [(f"ice{i}", 16, 16) for i in range(3)]
    + [(f"vanish{i}", 16, 16) for i in range(3)]
    + [("gate_top", 16, 16)] + [(f"gate_mid{i}", 16, 16) for i in range(3)] + [("gate_bot", 16, 16)]
    + [("pulley", 16, 16)]
    + [("portal", 64, 64)]
    + [("planet", 64, 64)]
)


def pack():
    x = y = row_h = 0
    rects = {}
    for name, w, h in FRAMES:
        if x + w > SHEET_W:
            x, y, row_h = 0, y + row_h, 0
        rects[name] = [x, y, w, h]
        x += w
        row_h = max(row_h, h)
    return rects, y + row_h


# ------------------------------------------------------------------------------------------------ drawing helpers
class Canvas:
    """A frame drawn at k = scale × SS pixels per logical pixel."""

    def __init__(self, w, h, k):
        self.k = k
        self.img = Image.new("RGBA", (w * k, h * k), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.img)

    def P(self, *xy):
        return [v * self.k for v in xy]

    def rect(self, x0, y0, x1, y1, fill, r=0):
        if r:
            self.d.rounded_rectangle(self.P(x0, y0, x1, y1), radius=r * self.k, fill=fill)
        else:
            self.d.rectangle(self.P(x0, y0, x1, y1), fill=fill)

    def ellipse(self, x0, y0, x1, y1, fill, outline=None, width=0):
        self.d.ellipse(self.P(x0, y0, x1, y1), fill=fill, outline=outline, width=int(width * self.k))

    def line(self, pts, fill, width):
        self.d.line([v * self.k for p in pts for v in p], fill=fill, width=max(1, int(width * self.k)), joint="curve")

    def poly(self, pts, fill):
        self.d.polygon([v * self.k for p in pts for v in p], fill=fill)


def grain(c: Canvas, seed, amount=18, scale=1.0, streak=False):
    """Uneven value noise over what is drawn: no two areas alike (wood streaks along x when `streak`)."""
    a = np.asarray(c.img).astype(np.float32)
    h, w = a.shape[:2]
    rng = np.random.default_rng(seed)
    gx, gy = max(2, int(w / (c.k * 3 * scale))), max(2, int(h / (c.k * 3 * scale)))
    if streak:
        gx = max(2, gx // 6)
    small = rng.normal(0.0, 1.0, (gy, gx)).astype(np.float32)
    big = np.asarray(Image.fromarray(small).resize((w, h), Image.BICUBIC))
    fine = rng.normal(0.0, 0.35, (h // c.k + 1, w // c.k + 1)).astype(np.float32)
    fine = np.asarray(Image.fromarray(fine).resize((w, h), Image.NEAREST))
    n = (big + fine) * amount
    a[..., :3] = np.clip(a[..., :3] + n[..., None], 0, 255)
    c.img = Image.fromarray(a.astype(np.uint8), "RGBA")
    c.d = ImageDraw.Draw(c.img)


def shade(c: Canvas, top=0.12, bottom=-0.18):
    """Light from above: lighter at the top, darker at the bottom (only where there is paint)."""
    a = np.asarray(c.img).astype(np.float32)
    h = a.shape[0]
    g = np.linspace(1.0 + top, 1.0 + bottom, h, dtype=np.float32)[:, None, None]
    a[..., :3] = np.clip(a[..., :3] * g, 0, 255)
    c.img = Image.fromarray(a.astype(np.uint8), "RGBA")
    c.d = ImageDraw.Draw(c.img)


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(len(a)))


# ------------------------------------------------------------------------------------------------ the frames
def crate(c: Canvas, seed, light):
    """A wooden crate: frame, planks of uneven grain, stains, nails and iron corners (light: the carried one)."""
    rng = np.random.default_rng(seed)
    wood = (196, 150, 92, 255) if light else (150, 104, 62, 255)
    dark = (70, 52, 34, 255) if light else (58, 40, 28, 255)
    c.rect(0, 0, 32, 32, dark, r=2)
    y = 3.0
    while y < 29:
        h = float(rng.integers(6, 9))
        tint = 1.0 + rng.normal(0, 0.06)
        col = tuple(int(min(255, v * tint)) for v in wood[:3]) + (255,)
        c.rect(3, y, 29, min(29, y + h - 0.8), col)
        y += h
    grain(c, seed, amount=12, streak=True)
    for _ in range(int(rng.integers(1, 4))):  # stains and knots
        x, yy, r = rng.uniform(6, 26), rng.uniform(6, 26), rng.uniform(1.2, 3.2)
        c.ellipse(x - r, yy - r * 0.6, x + r, yy + r * 0.6, (*dark[:3], int(rng.integers(30, 70))))
    if light:  # the carrying strap
        sx = 16 + rng.uniform(-3, 3)
        c.rect(sx - 3, 0, sx + 3, 32, (78, 108, 160, 255))
        c.rect(sx - 3, 0, sx - 2, 32, (120, 150, 200, 255))
    else:  # the cross brace
        c.line([(4.5, 4.5), (27.5, 27.5)], (*dark[:3], 255), 3.2)
        c.line([(27.5, 4.5), (4.5, 27.5)], (*dark[:3], 255), 3.2)
    for (x, yy) in ((1, 1), (25, 1), (1, 25), (25, 25)):  # iron corners
        c.rect(x, yy, x + 6, yy + 6, (96, 98, 110, 255), r=1)
        c.ellipse(x + 2, yy + 2, x + 4, yy + 4, (190, 186, 176, 255))
    for _ in range(int(rng.integers(2, 6))):  # scratches
        x0, y0 = rng.uniform(5, 26), rng.uniform(5, 26)
        c.line([(x0, y0), (x0 + rng.uniform(-4, 4), y0 + rng.uniform(1, 4))], (*dark[:3], 120), 0.6)
    shade(c)


def bomb(c: Canvas, lit):
    c.ellipse(4, 7, 28, 31, (34, 36, 48, 255))
    c.ellipse(7, 10, 17, 18, (88, 94, 118, 200))  # the shine
    c.ellipse(4, 7, 28, 31, None, outline=(120, 126, 150, 255), width=1.2)
    c.rect(13, 4, 19, 9, (70, 74, 92, 255), r=1)  # its cap
    c.line([(17, 5), (21, 1.5), (24, 2.5)], (170, 140, 100, 255), 1.4)  # the fuse
    if lit:
        c.ellipse(21, -0.5, 27, 5.5, (255, 210, 90, 230))
        c.ellipse(22.5, 1, 25.5, 4, (255, 250, 220, 255))
        c.ellipse(6, 9, 26, 29, None, outline=(255, 90, 70, 200), width=1.5)
    grain(c, 811 + lit, amount=6)


def circuit(c: Canvas, on):
    c.rect(2, 2, 30, 30, (40, 44, 58, 255), r=3)
    c.rect(4, 4, 28, 28, (64, 70, 90, 255), r=2)
    grain(c, 901, amount=8)
    for x in (9, 23):  # two inputs, one output
        c.line([(x, 0), (x, 8)], (150, 120, 70, 255), 1.6)
    c.line([(16, 24), (16, 32)], (150, 120, 70, 255), 1.6)
    c.line([(9, 8), (16, 16), (23, 8)], (110, 116, 140, 255), 1.4)
    # its core (the game draws one lamp per input needed over the box)
    c.ellipse(12, 15, 20, 23, (120, 255, 160, 255) if on else (90, 60, 60, 255))
    for (x, y) in ((4.5, 4.5), (27.5, 4.5), (4.5, 27.5), (27.5, 27.5)):
        c.ellipse(x - 1, y - 1, x + 1, y + 1, (180, 180, 190, 255))
    shade(c)


def switch(c: Canvas, red):
    on, off = ((255, 77, 109), (60, 140, 255)) if red else ((60, 140, 255), (255, 77, 109))
    c.ellipse(1, 1, 31, 31, (30, 34, 46, 255))
    c.ellipse(4, 4, 28, 28, (*off, 90))
    c.ellipse(8, 8, 24, 24, (*on, 255))
    c.ellipse(10, 9, 17, 14, (255, 255, 255, 110))
    c.ellipse(1, 1, 31, 31, None, outline=(*on, 255), width=1.2)
    grain(c, 951 + red, amount=5)


def cannon_base(c: Canvas):
    c.ellipse(3, 3, 29, 29, (52, 58, 78, 255))
    c.ellipse(6, 6, 26, 26, (70, 78, 104, 255))
    grain(c, 1001, amount=9)
    for i in range(8):
        a = i * math.pi / 4
        x, y = 16 + math.cos(a) * 11.5, 16 + math.sin(a) * 11.5
        c.ellipse(x - 1, y - 1, x + 1, y + 1, (170, 176, 200, 255))
    c.ellipse(3, 3, 29, 29, None, outline=(150, 160, 196, 255), width=1.2)
    shade(c)


def cannon_barrel(c: Canvas):
    c.rect(0, 3, 30, 13, (60, 66, 88, 255), r=2)
    c.rect(24, 1, 32, 15, (78, 86, 112, 255), r=2)  # the muzzle ring
    c.rect(0, 4, 30, 6, (130, 140, 170, 150))
    for x in (6, 14):
        c.rect(x, 3, x + 2, 13, (44, 48, 66, 255))
    grain(c, 1011, amount=7)


def cracks(c: Canvas, seed):
    """Dark cracks with a light edge (alpha only where they are): laid over the planet's stone."""
    rng = np.random.default_rng(seed)
    for _ in range(int(rng.integers(2, 4))):
        x, y = rng.uniform(4, 28), rng.uniform(0, 8)
        pts = [(x, y)]
        while y < 32:
            x += rng.uniform(-5, 5)
            y += rng.uniform(4, 8)
            pts.append((x, y))
            if rng.random() < 0.35:  # a branch
                bx, by = x, y
                c.line([(bx, by), (bx + rng.uniform(-7, 7), by + rng.uniform(2, 6))], (24, 20, 30, 200), 0.9)
        c.line([(px + 0.6, py + 0.6) for px, py in pts], (255, 255, 255, 60), 0.9)
        c.line(pts, (20, 16, 26, 235), 1.5)
    for _ in range(int(rng.integers(3, 7))):  # chips
        x, y, r = rng.uniform(2, 30), rng.uniform(2, 30), rng.uniform(0.6, 1.6)
        c.ellipse(x - r, y - r, x + r, y + r, (20, 16, 26, 160))


def rim(c: Canvas):
    """A riveted metal frame, 9-slice (16-pixel corners and edges), grey to be tinted by the game."""
    c.rect(0, 0, 48, 48, (150, 154, 166, 255), r=3)
    c.rect(3, 3, 45, 45, (0, 0, 0, 0))
    c.d.rectangle(c.P(3, 3, 45, 45), fill=(0, 0, 0, 0))
    c.rect(0, 0, 48, 1.2, (220, 224, 236, 255))
    c.rect(0, 46.8, 48, 48, (80, 84, 96, 255))
    grain(c, 1101, amount=10)
    for x in (2, 46):
        for y in (2, 46):
            c.ellipse(x - 1.1, y - 1.1, x + 1.1, y + 1.1, (230, 232, 240, 255))
    for t in (16, 32):
        for (x, y) in ((t, 1.6), (t, 46.4), (1.6, t), (46.4, t)):
            c.ellipse(x - 0.8, y - 0.8, x + 0.8, y + 0.8, (200, 204, 214, 255))
    # punch the middle clear again (grain touched only painted pixels, the middle stays empty)
    a = np.asarray(c.img).copy()
    k = c.k
    a[3 * k:45 * k, 3 * k:45 * k] = 0
    c.img = Image.fromarray(a, "RGBA")


def panel(c: Canvas, seed):
    rng = np.random.default_rng(seed)
    c.rect(0, 0, 16, 16, (200, 202, 210, 255))
    c.rect(0, 0, 16, 0.8, (240, 242, 248, 255))
    c.rect(0, 15.2, 16, 16, (140, 142, 152, 255))
    if rng.random() < 0.7:
        x = rng.uniform(3, 13)
        c.line([(x, 1), (x + rng.uniform(-2, 2), 15)], (160, 162, 172, 160), 0.6)
    grain(c, seed, amount=14)


def glyph(c: Canvas, kind):
    w = (255, 255, 255, 255)
    if kind == "color":
        c.poly([(8, 2), (14, 8), (8, 14), (2, 8)], w)
        c.poly([(8, 5), (11, 8), (8, 11), (5, 8)], (200, 200, 200, 255))
    elif kind == "beat":
        c.ellipse(3, 9, 8, 14, w)
        c.rect(6.6, 2, 8, 12, w)
        c.poly([(8, 2), (13, 4), (13, 6), (8, 4.5)], w)
    elif kind == "boost":
        for x in (1, 7):
            c.line([(x, 2), (x + 6, 8), (x, 14)], w, 2.0)
    else:  # key: a keyhole
        c.ellipse(5, 2, 11, 8, w)
        c.poly([(6.5, 6), (9.5, 6), (10.5, 14), (5.5, 14)], w)


def ice(c: Canvas, seed):
    rng = np.random.default_rng(seed)
    c.rect(0, 0, 16, 16, (150, 215, 245, 225))
    c.rect(0, 0, 16, 2, (235, 250, 255, 235))
    for _ in range(int(rng.integers(1, 3))):
        x = rng.uniform(1, 13)
        c.line([(x, 2.5), (x + rng.uniform(1, 4), 15)], (255, 255, 255, 110), 0.8)
    for _ in range(int(rng.integers(2, 5))):  # bubbles caught in it
        x, y, r = rng.uniform(2, 14), rng.uniform(4, 14), rng.uniform(0.4, 1.0)
        c.ellipse(x - r, y - r, x + r, y + r, (255, 255, 255, 140))
    grain(c, seed, amount=9)


def vanish(c: Canvas, seed):
    rng = np.random.default_rng(seed)
    c.rect(0.5, 0, 15.5, 16, (110, 70, 170, 255), r=1)
    c.rect(0.5, 0, 15.5, 2, (220, 190, 255, 235))
    for _ in range(int(rng.integers(2, 4))):  # facets
        x = rng.uniform(2, 14)
        c.poly([(x, 2), (x + rng.uniform(2, 4), 8), (x, 15), (x - rng.uniform(2, 4), 8)], (150, 110, 220, 120))
    grain(c, seed, amount=10)


def gate(c: Canvas, part, seed):
    """Portcullis bars (light metal, the game tints them toward the planet), a crossbar here and there."""
    rng = np.random.default_rng(seed)
    bar = (176, 170, 160, 255)
    for x in (2, 7, 12):
        c.rect(x, 0, x + 2.4, 16, bar)
        c.rect(x, 0, x + 0.7, 16, (226, 222, 214, 255))
    if part == "top":
        c.rect(0, 0, 16, 5, (120, 116, 110, 255))
        c.rect(0, 0, 16, 1, (210, 206, 200, 255))
    elif part == "bot":
        for x in (2, 7, 12):
            c.poly([(x, 12), (x + 2.4, 12), (x + 1.2, 16)], bar)
            c.rect(x, 12, x + 2.4, 16, (0, 0, 0, 0))
        a = np.asarray(c.img).copy()
        k = c.k
        for x in (2, 7, 12):
            for yy in range(12 * k, 16 * k):
                t = (yy - 12 * k) / (4 * k)
                x0, x1 = int((x + 1.2 * t) * k), int((x + 2.4 - 1.2 * t) * k)
                a[yy, int(x * k):x0] = 0
                a[yy, x1:int((x + 2.4) * k)] = 0
        c.img = Image.fromarray(a, "RGBA")
        c.d = ImageDraw.Draw(c.img)
    elif rng.random() < 0.6:
        y = rng.uniform(4, 12)
        c.rect(0, y, 16, y + 2, (140, 136, 128, 255))
    for _ in range(int(rng.integers(0, 3))):  # rust
        x, y = rng.choice([3, 8, 13]), rng.uniform(1, 15)
        c.ellipse(x - 1, y - 1.4, x + 1.4, y + 1.4, (150, 90, 50, 150))
    grain(c, seed, amount=10)


def pulley(c: Canvas):
    c.ellipse(1, 1, 15, 15, (110, 90, 70, 255))
    c.ellipse(4, 4, 12, 12, (60, 50, 42, 255))
    c.ellipse(6.5, 6.5, 9.5, 9.5, (190, 190, 200, 255))
    c.ellipse(1, 1, 15, 15, None, outline=(170, 180, 210, 255), width=0.8)
    grain(c, 1301, amount=8)


def portal(c: Canvas):
    """A ring of old stone around the gate (the game draws the turning light inside, in its colour)."""
    c.ellipse(1, 1, 63, 63, (96, 92, 110, 255))
    c.ellipse(9, 9, 55, 55, (0, 0, 0, 0))
    a = np.asarray(c.img).copy()
    k = c.k
    yy, xx = np.mgrid[0:64 * k, 0:64 * k]
    r = np.hypot(xx - 32 * k, yy - 32 * k)
    a[r < 23 * k] = 0
    c.img = Image.fromarray(a, "RGBA")
    c.d = ImageDraw.Draw(c.img)
    for i in range(10):  # the stones of the ring
        t = i * 2 * math.pi / 10
        x0, y0 = 32 + math.cos(t) * 23, 32 + math.sin(t) * 23
        x1, y1 = 32 + math.cos(t) * 31, 32 + math.sin(t) * 31
        c.line([(x0, y0), (x1, y1)], (60, 56, 70, 255), 0.9)
    for i in range(5):  # runes
        t = i * 2 * math.pi / 5 + 0.3
        x, y = 32 + math.cos(t) * 27, 32 + math.sin(t) * 27
        c.ellipse(x - 1.2, y - 1.2, x + 1.2, y + 1.2, (200, 180, 255, 220))
    grain(c, 1501, amount=12)
    shade(c)


def planet(c: Canvas):
    """A small round world of grey rock (the game tints it toward the place's material): craters, dust, a rim
    darker all round (it turns, so no light from one side)."""
    k = c.k
    rng = np.random.default_rng(2181)
    c.ellipse(1, 1, 63, 63, (150, 146, 156, 255))
    disc = np.asarray(c.img)[..., 3].astype(np.float32)  # its outline (the plains must not spill past it)
    for i in range(4):  # wide darker plains, soft-edged
        t, d = i * 1.7 + rng.uniform(0, 0.8), rng.uniform(6, 18)
        x, y, r = 32 + math.cos(t) * d, 32 + math.sin(t) * d, rng.uniform(7, 12)
        blob = Image.new("L", c.img.size, 0)
        ImageDraw.Draw(blob).ellipse([(x - r) * k, (y - r * 0.8) * k, (x + r) * k, (y + r * 0.8) * k], fill=110)
        blob = blob.filter(ImageFilter.GaussianBlur(3 * k))
        c.img.paste(Image.new("RGBA", c.img.size, (118, 114, 128, 255)), (0, 0), blob)
    c.d = ImageDraw.Draw(c.img)
    for i in range(11):  # craters, spread out: a bowl, its shadowed side, a faint lip
        t, d = i * 2.4 + rng.uniform(-0.3, 0.3), 6 + (i * 7.3) % 22
        x, y, r = 32 + math.cos(t) * d, 32 + math.sin(t) * d, rng.uniform(1.6, 4.8)
        c.ellipse(x - r - 0.5, y - r - 0.5, x + r + 0.5, y + r + 0.5, (162, 158, 168, 255))
        c.ellipse(x - r, y - r, x + r, y + r, (124, 120, 132, 255))
        c.ellipse(x - r, y - r, x + r * 0.5, y + r * 0.5, (108, 104, 116, 255))
    for _ in range(40):  # dust and pebbles
        t, d = rng.uniform(0, 2 * math.pi), rng.uniform(0, 29)
        x, y, r = 32 + math.cos(t) * d, 32 + math.sin(t) * d, rng.uniform(0.4, 1.1)
        v = int(rng.integers(120, 190))
        c.ellipse(x - r, y - r, x + r, y + r, (v, v - 3, v + 6, 255))
    grain(c, 2181, amount=14)
    a = np.asarray(c.img).astype(np.float32)
    yy, xx = np.mgrid[0:64 * k, 0:64 * k]
    r = np.clip(np.hypot(xx - 32 * k, yy - 32 * k) / (31 * k), 0, 1)
    light = 0.5 + 0.5 * np.sqrt(1 - r * r)  # a sphere: darker toward its edge
    a[..., :3] *= light[..., None]
    a[..., 3] = np.minimum(a[..., 3], disc)
    c.img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")
    c.d = ImageDraw.Draw(c.img)


def draw(name, k):
    w, h = next((fw, fh) for n, fw, fh in FRAMES if n == name)
    c = Canvas(w, h, k)
    if name.startswith("crate"):
        crate(c, 11 + int(name[-1]), False)
    elif name.startswith("carry"):
        crate(c, 31 + int(name[-1]), True)
    elif name.startswith("bomb"):
        bomb(c, name == "bomb_lit")
    elif name.startswith("circuit"):
        circuit(c, name == "circuit_on")
    elif name.startswith("switch"):
        switch(c, name == "switch_red")
    elif name == "cannon_base":
        cannon_base(c)
    elif name == "cannon_barrel":
        cannon_barrel(c)
    elif name.startswith("crack"):
        cracks(c, 51 + int(name[-1]))
    elif name == "rim":
        rim(c)
    elif name.startswith("panel"):
        panel(c, 61 + int(name[-1]))
    elif name.startswith("glyph_"):
        glyph(c, name[len("glyph_"):])
    elif name.startswith("ice"):
        ice(c, 71 + int(name[-1]))
    elif name.startswith("vanish"):
        vanish(c, 81 + int(name[-1]))
    elif name.startswith("gate_"):
        part = name[len("gate_"):]
        gate(c, "mid" if part.startswith("mid") else part, 91 + (int(part[-1]) if part[-1].isdigit() else 7))
    elif name == "pulley":
        pulley(c)
    elif name == "portal":
        portal(c)
    elif name == "planet":
        planet(c)
    else:
        raise KeyError(name)
    return c.img


def build(scale):
    rects, height = pack()
    k = scale * SS
    sheet = Image.new("RGBA", (SHEET_W * scale, height * scale), (0, 0, 0, 0))
    for name, (x, y, w, h) in rects.items():
        img = draw(name, k).resize((w * scale, h * scale), Image.LANCZOS)
        sheet.alpha_composite(img, (x * scale, y * scale))
    return sheet, rects


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scale", type=int, default=1)
    ap.add_argument("--out")
    a = ap.parse_args()
    assert a.scale == 1 or a.out, "a scale other than 1 goes to --out (the ×K versions are proposed, never installed)"
    out = a.out or OUT
    os.makedirs(out, exist_ok=True)
    sheet, rects = build(a.scale)
    sheet.save(os.path.join(out, "mechanics.png"), optimize=True)
    if a.scale == 1:
        with open(os.path.join(out, "mechanics.json"), "w", encoding="utf-8") as f:
            json.dump({"texture": "sprites/objects/mechanics.png", "frames": rects}, f, indent=1)
            f.write("\n")
    print(f"mechanics.png ×{a.scale}: {sheet.size[0]}×{sheet.size[1]}, {len(rects)} images -> {out}")


if __name__ == "__main__":
    main()
