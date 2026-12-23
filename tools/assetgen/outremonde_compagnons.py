"""L'Outremonde, étape 5 (docs/OUTREMONDE.md, « Compagnons ») : what the companions' roles show in the hidden world — one
sheet of 64-px frames, a row per effect, painted from distance fields at four times its size then reduced.

    assets/sprites/companions/outremonde_roles.png
    assets/animations/outremonde_compagnons.json

    ember     the ember Braise spits (pointing right: the game turns it along its flight)
    ember_burst  where it bursts
    heal           Mousse gives a heart back: leaves rising around a heart
    parry         Frimas parries: a shield of ice that flashes and shatters
    guard          Frimas is ready: a ring of frost around Nova
    rush         Drakko charges (pointing right)
    hit              where its charge lands
    decoy         Ombre's lure: a swirl of shadow, two eyes in it
    signal         Lumi senses something: rings of light where it is
    arrow         ... and the arrow that points to it (pointing right)
    magnet         Pépite draws the shards: sparks spiralling in
    role_<id>      the nine roles' icons (scout, healer, striker, guardian, carrier, seeker, heavy, lure, mimic), a row each:
                   a glint crosses the badge, its rim breathes (the HUD's badge)

    python3 tools/assetgen/outremonde_compagnons.py [--check | --scale 4 --out DIR]

--scale 2 or 4 writes a finer sheet (frames of 128 or 256 px) under DIR, never under assets/: the game reads the x1 sheet.
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
F = 64   # frame, pixels
S = 4    # supersampling
N = F * S
COLS = 10
SCALE = 1  # the sheet's scale (--scale): frames of F * SCALE pixels

Y, X = np.mgrid[0:N, 0:N].astype(np.float32)
X = (X + 0.5) / S - F / 2   # frame pixels from its centre
Y = (Y + 0.5) / S - F / 2


def setup(scale):
    """The grid the shapes are painted on, for a sheet `scale` times finer (twice supersampled at least)."""
    global S, N, X, Y, SCALE
    SCALE = scale
    S = max(4, 2 * scale)
    N = F * S
    Y, X = np.mgrid[0:N, 0:N].astype(np.float32)
    X = (X + 0.5) / S - F / 2
    Y = (Y + 0.5) / S - F / 2


def blank():
    return np.zeros((N, N, 4), np.float32)


def over(dst, colour, alpha):
    """Straight-alpha « over » of a flat colour through the mask `alpha` (0..1)."""
    a = np.clip(alpha, 0, 1)
    out_a = a + dst[..., 3] * (1 - a)
    for i in range(3):
        dst[..., i] = np.where(out_a > 1e-6, (colour[i] * a + dst[..., i] * dst[..., 3] * (1 - a)) / np.maximum(out_a, 1e-6), dst[..., i])
    dst[..., 3] = out_a
    return dst


def add(dst, colour, alpha):
    """A glow: lightens what is under it."""
    a = np.clip(alpha, 0, 1)
    for i in range(3):
        dst[..., i] = np.where(dst[..., 3] + a > 1e-6, np.minimum(255, (dst[..., i] * dst[..., 3] + colour[i] * a) / np.maximum(dst[..., 3] + a - dst[..., 3] * a, 1e-6)), dst[..., i])
    dst[..., 3] = dst[..., 3] + a - dst[..., 3] * a
    return dst


def edge(d, soft=0.6):
    """1 inside a distance field (d < 0), 0 outside, `soft` pixels of slope."""
    return np.clip(0.5 - d / soft, 0, 1)


def rot(x, y, a):
    c, s = math.cos(a), math.sin(a)
    return x * c + y * s, -x * s + y * c


def disc(cx, cy, r):
    return np.hypot(X - cx, Y - cy) - r


def ring(cx, cy, r, w):
    return np.abs(np.hypot(X - cx, Y - cy) - r) - w / 2


def glow(cx, cy, r):
    return np.clip(1 - np.hypot(X - cx, Y - cy) / r, 0, 1) ** 2


def box(cx, cy, hw, hh, a=0.0, r=0.0):
    x, y = rot(X - cx, Y - cy, a)
    dx, dy = np.abs(x) - hw + r, np.abs(y) - hh + r
    return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - r


def star(cx, cy, r, points=4, sharp=0.38, a=0.0):
    """A pointed spark: `points` tips of length r."""
    x, y = X - cx, Y - cy
    ang = np.arctan2(y, x) - a
    d = np.hypot(x, y)
    k = np.abs(((ang * points / (2 * math.pi)) % 1.0) - 0.5) * 2  # 1 at a tip, 0 between two
    return d - r * (sharp + (1 - sharp) * k ** 3)


def leaf(cx, cy, length, width, a):
    x, y = rot(X - cx, Y - cy, a)
    t = np.clip(x / length + 0.5, 0, 1)
    half = width * np.clip(np.sin(t * math.pi), 0, 1) ** 0.8
    return np.maximum(np.abs(y) - half, np.abs(x) - length / 2)


def drop(cx, cy, r, tail, a=0.0):
    """A ball with a tail behind it (towards -x before the turn)."""
    x, y = rot(X - cx, Y - cy, a)
    return np.where(x >= 0, np.hypot(x, y) - r, np.abs(y) - r * np.clip(1 + x / tail, 0, 1) ** 0.8)


def heart(cx, cy, r):
    """Two lobes and a point, about `r` pixels of half width (a distance in pixels, near its edge)."""
    x, y = np.abs(X - cx), Y - cy
    lobes = np.hypot(x - r * 0.5, y + r * 0.3) - r * 0.56
    a = math.radians(40)
    point = np.maximum(x * math.cos(a) + (y - r * 1.02) * math.sin(a), -(y + r * 0.3))
    return np.minimum(lobes, point)


def poly(cx, cy, r, n, a=0.0):
    x, y = X - cx, Y - cy
    ang = np.arctan2(y, x) - a
    seg = 2 * math.pi / n
    return np.hypot(x, y) * np.cos(((ang + seg / 2) % seg) - seg / 2) - r


def finish(img):
    out = np.dstack([np.clip(img[..., 0], 0, 255), np.clip(img[..., 1], 0, 255), np.clip(img[..., 2], 0, 255), np.clip(img[..., 3], 0, 1) * 255]).astype(np.uint8)
    return Image.fromarray(out, "RGBA").resize((F * SCALE, F * SCALE), Image.LANCZOS)


rng = np.random.default_rng(0x0C05)


# ---------------------------------------------------------------------------------------------------- the effects
def braise_tir(i, n):
    img = blank()
    t = i / n
    flick = 1 + 0.12 * math.sin(t * 2 * math.pi)
    add(img, (255, 120, 30), glow(2, 0, 22) * 0.55)
    over(img, (255, 96, 24), edge(drop(6, 0, 8.5 * flick, 26)))
    over(img, (255, 176, 60), edge(drop(7, 0, 6.2 * flick, 17)))
    over(img, (255, 244, 190), edge(drop(8, 0, 3.6, 9)))
    for j in range(4):  # sparks left behind
        u = (t + j / 4) % 1.0
        over(img, (255, 200, 90), edge(star(-6 - 20 * u, (j - 1.5) * 4.5 * math.sin(u * 3 + j), 3.2 * (1 - u), 4)) * (1 - u))
    return img


def braise_impact(i, n):
    img = blank()
    t = (i + 0.5) / n
    add(img, (255, 130, 40), glow(0, 0, 14 + 16 * t) * (1 - t) * 0.9)
    over(img, (255, 150, 50), edge(ring(0, 0, 4 + 20 * t, 5 * (1 - t) + 0.5)) * (1 - t) ** 0.6)
    over(img, (255, 240, 180), edge(star(0, 0, 13 * (1 - t) + 2, 6, 0.3, t)) * (1 - t))
    for j in range(7):
        a = j * 2 * math.pi / 7 + 0.4
        d = 6 + 22 * t
        over(img, (255, 190, 80), edge(disc(math.cos(a) * d, math.sin(a) * d + 8 * t * t, 2.4 * (1 - t) + 0.4)) * (1 - t * 0.6))
    return img


def soin(i, n):
    img = blank()
    t = (i + 0.5) / n
    fade = min(1.0, 3 * (1 - t)) * min(1.0, 5 * t)
    add(img, (120, 255, 150), glow(0, 2, 28) * 0.45 * fade)
    for j in range(6):  # leaves spiralling up
        a = j * math.pi / 3 + t * 3.0
        r = 20 - 6 * t
        y = 18 - 34 * ((t + j * 0.09) % 1.0)
        x = math.cos(a) * r
        over(img, (46, 150, 78), edge(leaf(x, y, 12, 4.4, a + 0.6)) * fade)
        over(img, (150, 240, 150), edge(leaf(x, y - 0.6, 8, 2.2, a + 0.6)) * fade)
    s = 9.5 * (0.6 + 0.4 * min(1.0, 2.5 * t))
    cy = 2 - 8 * t
    over(img, (190, 30, 70), edge(heart(0, cy, s + 1.6), 0.5) * fade)
    over(img, (255, 92, 122), edge(heart(0, cy, s), 0.5) * fade)
    over(img, (255, 210, 220), edge(disc(-s * 0.42, cy - s * 0.38, s * 0.2)) * fade)
    return img


def shield_shape(scale=1.0, cy=0.0):
    """A heater shield: a rounded top, a point below."""
    top = box(0, cy - 5 * scale, 15 * scale, 12 * scale, 0, 5 * scale)
    x, y = X, Y - cy
    point = np.maximum(np.abs(x) * 1.15 + (y - 4 * scale) * 0.86 - 17 * scale, -(y - 2 * scale))
    return np.minimum(top, point)


def parade(i, n):
    img = blank()
    t = (i + 0.5) / n
    if i < 3:
        k = 0.9 * (1.0 + 0.08 * i)  # the whole of it inside its cell, its last frame too
        a = 1.0 - 0.1 * i
        add(img, (150, 215, 255), glow(0, 0, 27) * 0.8 * a)
        d = shield_shape(1.25 * k)
        over(img, (70, 130, 220), edge(d) * a)
        over(img, (170, 225, 255), edge(d + 3.2) * a)
        over(img, (238, 250, 255), edge(np.maximum(d + 6.5, -(X * 0.6 + Y + 4))) * 0.9 * a)
        over(img, (70, 130, 220), edge(np.abs(X) - 0.9) * edge(d + 3.2) * 0.6 * a)
        if i == 0:
            add(img, (255, 255, 255), edge(star(0, 0, 27, 4, 0.16, math.pi / 4)) * 0.9)
    else:
        u = (i - 3 + 0.5) / (n - 3)  # the shards fly off
        add(img, (150, 215, 255), glow(0, 0, 24) * 0.5 * (1 - u))
        for j in range(9):
            a = j * 2 * math.pi / 9 + 0.3
            d = 8 + 16 * u  # the shards stop short of the cell's edge
            x, y = math.cos(a) * d, math.sin(a) * d + 5 * u * u
            over(img, (90, 150, 230), edge(poly(x, y, 5.2 * (1 - u * 0.7), 3, a + u * 4)) * (1 - u) ** 0.5)
            over(img, (225, 245, 255), edge(poly(x, y, 3.0 * (1 - u * 0.7), 3, a + u * 4)) * (1 - u) ** 0.5)
    return img


def garde(i, n):
    img = blank()
    t = i / n
    a0 = t * 2 * math.pi
    ang = np.arctan2(Y, X)
    for j in range(3):  # three arcs of frost turning
        mid = a0 + j * 2 * math.pi / 3
        da = np.abs((ang - mid + math.pi) % (2 * math.pi) - math.pi)
        arc = np.clip(1 - da / 0.75, 0, 1)
        add(img, (150, 215, 255), edge(ring(0, 0, 25, 5.5), 2.5) * arc * 0.5)
        over(img, (215, 242, 255), edge(ring(0, 0, 25, 2.2)) * arc ** 0.6)
        over(img, (255, 255, 255), edge(star(math.cos(mid) * 25, math.sin(mid) * 25, 5.5, 4, 0.2, mid)))
    return img


def charge(i, n):
    img = blank()
    t = i / n
    add(img, (255, 110, 60), glow(4, 0, 24) * 0.5)  # (inside the cell: 4 + 24 < 32)
    x, y = X, Y
    head = np.where(x > 8, np.hypot((x - 8) * 0.8, y) - 11, np.abs(y) - 11 * np.clip((x + 27) / 35, 0, 1) ** 0.7)
    body = np.maximum(head, -x - 27)
    over(img, (200, 50, 40), edge(body))
    over(img, (255, 130, 60), edge(body + 3))
    over(img, (255, 226, 160), edge(body + 6.5))
    for j in range(5):  # speed lines
        yy = (j - 2) * 6.5
        x0 = -22 + ((t * 40 + j * 13) % 22)  # with its half length of 6: never past -28
        over(img, (255, 236, 200), edge(box(x0, yy, 6, 0.8, 0, 0.8)) * 0.85)
    return img


def choc(i, n):
    img = blank()
    t = (i + 0.5) / n
    add(img, (255, 170, 90), glow(0, 0, 16 + 14 * t) * (1 - t))
    over(img, (255, 236, 200), edge(star(0, 0, 10 + 20 * t, 8, 0.24, 0.2)) * (1 - t) ** 0.7)
    over(img, (255, 140, 70), edge(ring(0, 0, 6 + 22 * t, 4.5 * (1 - t) + 0.6)) * (1 - t) ** 0.5)
    for j in range(6):  # chips of rock
        a = j * math.pi / 3 + 0.5
        d = 8 + 20 * t
        x, yy = math.cos(a) * d, math.sin(a) * d + 10 * t * t
        over(img, (92, 78, 96), edge(poly(x, yy, 3.6 * (1 - t * 0.5), 4, a + t * 5)) * (1 - t * 0.7))
        over(img, (160, 142, 160), edge(poly(x - 0.6, yy - 0.6, 1.9 * (1 - t * 0.5), 4, a + t * 5)) * (1 - t * 0.7))
    return img


def leurre(i, n):
    img = blank()
    t = i / n
    a0 = t * 2 * math.pi
    over(img, (26, 14, 52), edge(disc(0, 0, 15), 5.0) * 0.85)
    r = np.hypot(X, Y)
    ang = np.arctan2(Y, X)
    for j in range(3):  # arms of shadow winding in
        spiral = np.abs(((ang - a0 - j * 2 * math.pi / 3 - r * 0.11 + math.pi) % (2 * math.pi)) - math.pi)
        arm = np.clip(1 - spiral / 0.55, 0, 1) * np.clip(1 - r / 29, 0, 1) ** 0.7 * np.clip(r / 7, 0, 1)
        over(img, (70, 36, 130), arm * 0.9)
        over(img, (170, 120, 255), np.clip(1 - spiral / 0.16, 0, 1) * np.clip(1 - r / 27, 0, 1) * np.clip(r / 9, 0, 1) * 0.8)
    blink = 0.25 if i == n - 1 else 1.0
    for sx in (-5.2, 5.2):  # its eyes
        add(img, (190, 150, 255), glow(sx, -1, 7) * 0.8)
        over(img, (236, 224, 255), edge(box(sx, -1, 2.3, 3.2 * blink, 0, 1.6)))
    return img


def signal(i, n):
    img = blank()
    t = i / n
    add(img, (90, 240, 255), glow(0, 0, 12) * 0.7)
    over(img, (235, 255, 255), edge(star(0, 0, 9 + 1.5 * math.sin(t * 2 * math.pi), 4, 0.22)))
    for j in range(2):  # two rings going out
        u = (t + j * 0.5) % 1.0
        over(img, (120, 240, 255), edge(ring(0, 0, 7 + 23 * u, 2.6 * (1 - u) + 0.5)) * (1 - u) ** 0.8)
    return img


def fleche(i, n):
    img = blank()
    t = i / n
    for j in range(3):  # three chevrons running forward
        u = (t + j / 3) % 1.0
        x0 = -20 + 36 * u
        a = math.sin(u * math.pi) ** 0.6
        up = box(x0, -5.5, 8.5, 2.4, math.pi / 4.4, 1.6)
        dn = box(x0, 5.5, 8.5, 2.4, -math.pi / 4.4, 1.6)
        d = np.minimum(up, dn)
        add(img, (90, 240, 255), edge(d - 2.5, 3.0) * 0.4 * a)
        over(img, (16, 70, 100), edge(d - 1.3) * a)
        over(img, (150, 248, 255), edge(d) * a)
    return img


def aimant(i, n):
    img = blank()
    t = i / n
    add(img, (255, 214, 90), glow(0, 0, 24) * 0.25)
    for j in range(7):
        u = (t + j / 7) % 1.0
        a = j * 2.4 + u * 3.2
        r = 27 * (1 - u)
        x, y = math.cos(a) * r, math.sin(a) * r
        s = 5.2 * math.sin(u * math.pi) ** 0.5 + 0.6
        over(img, (255, 170, 40), edge(star(x, y, s + 1.4, 4, 0.2, a)) * 0.9)
        over(img, (255, 248, 200), edge(star(x, y, s, 4, 0.2, a)))
    return img


# ---------------------------------------------------------------------------------------------------- the roles' icons
def badge(rim, face):
    img = blank()
    over(img, (10, 8, 26), edge(disc(0, 0, 30)))
    over(img, rim, edge(disc(0, 0, 28.5)))
    over(img, face, edge(disc(0, 0, 25.5)))
    add(img, (255, 255, 255), np.clip(1 - np.hypot(X + 8, Y + 12) / 26, 0, 1) ** 2 * edge(disc(0, 0, 25.5)) * 0.22)
    return img


def icon_eclaireur():
    img = badge((57, 240, 216), (18, 52, 74))
    eye = np.maximum(np.hypot(X, Y - 13) - 22, np.hypot(X, Y + 13) - 22)
    over(img, (235, 255, 255), edge(eye))
    over(img, (40, 170, 210), edge(disc(0, 0, 7.5)))
    over(img, (8, 30, 50), edge(disc(0, 0, 3.6)))
    over(img, (255, 255, 255), edge(disc(-2.4, -2.4, 1.6)))
    for a in (-0.9, -math.pi / 2, -math.pi + 0.9):
        over(img, (150, 248, 255), edge(box(math.cos(a) * 19, math.sin(a) * 19 + 1, 3.4, 1.1, -a, 1.0)))
    return img


def icon_soigneur():
    img = badge((111, 213, 138), (20, 60, 40))
    over(img, (255, 255, 255), edge(heart(0, 0, 13.5), 0.5))
    over(img, (255, 92, 122), edge(heart(0, 0, 11.5), 0.5))
    over(img, (255, 255, 255), edge(np.minimum(box(0, -1, 5.5, 1.7), box(0, -1, 1.7, 5.5))))
    return img


def icon_attaquant():
    img = badge((255, 140, 60), (74, 28, 18))
    x, y = X, Y

    def flame(s, cy):
        yy = (y - cy) / s
        xx = x / s
        return np.maximum(np.abs(xx) - (9 * np.clip((yy + 17) / 17, 0, 1) ** 0.6 * np.clip(1 - (yy - 0) / 11, 0, 1) ** 0.5), np.maximum(yy - 11, -yy - 17)) * s

    over(img, (255, 96, 24), edge(flame(1.0, 2)))
    over(img, (255, 190, 60), edge(flame(0.66, 5)))
    over(img, (255, 248, 200), edge(flame(0.34, 7.5)))
    return img


def icon_gardien():
    img = badge((140, 200, 255), (22, 40, 80))
    d = shield_shape(0.95, -1)
    over(img, (238, 250, 255), edge(d))
    over(img, (90, 150, 230), edge(d + 2.6))
    over(img, (190, 232, 255), edge(np.maximum(d + 2.6, X)))
    over(img, (238, 250, 255), edge(star(0, -3, 8, 4, 0.22)))
    return img


def icon_porteuse():
    img = badge((200, 110, 255), (52, 26, 80))
    over(img, (238, 224, 255), edge(np.maximum(ring(0, -9, 7, 2.6), Y + 8)))
    over(img, (238, 224, 255), edge(box(0, 4, 14, 12, 0, 5)))
    over(img, (150, 90, 220), edge(box(0, 4, 11.4, 9.4, 0, 3.5)))
    over(img, (238, 224, 255), edge(box(0, 0.5, 11.4, 1.3)))
    over(img, (255, 214, 90), edge(box(0, 2, 2.6, 3.2, 0, 1.2)))
    return img


def icon_chercheuse():
    img = badge((255, 205, 60), (70, 50, 14))
    over(img, (255, 255, 255), edge(star(0, 0, 21, 5, 0.42, -math.pi / 2)))
    over(img, (255, 214, 90), edge(star(0, 0, 18, 5, 0.42, -math.pi / 2)))
    over(img, (255, 250, 220), edge(star(-1.5, -1.5, 8, 5, 0.42, -math.pi / 2)))
    for a, r in ((0.5, 21), (2.5, 22), (4.4, 21)):
        over(img, (57, 240, 216), edge(poly(math.cos(a) * r, math.sin(a) * r, 2.6, 4, a)))
    return img


def icon_lourd():
    img = badge((235, 80, 70), (70, 20, 24))
    d = drop(1, 3, 9.5, 24, math.pi / 5)  # the charge, coming down on its target
    m = edge(disc(0, 0, 25.5))  # inside its badge
    over(img, (255, 240, 220), edge(d - 2.2) * m)
    over(img, (235, 80, 70), edge(d) * m)
    over(img, (255, 190, 120), edge(d + 3.5) * m)
    over(img, (255, 255, 255), edge(star(11, 10, 11, 6, 0.22, 0.3)))
    return img


def icon_leurre():
    img = badge((167, 139, 250), (30, 20, 62))
    body = np.minimum(np.hypot(X, Y + 3) - 13.5, box(0, 5, 13.5, 8))
    wave = Y - (13 + 3.2 * np.cos(X * 0.72))
    over(img, (226, 214, 255), edge(np.maximum(body, wave)))
    for sx in (-5, 5):
        over(img, (30, 20, 62), edge(box(sx, -2.5, 2.3, 3.6, 0, 2.0)))
    return img


def icon_copieur():
    img = badge((255, 170, 230), (60, 28, 70))
    over(img, (120, 240, 255), edge(poly(-6, 2, 9.5, 3, -math.pi / 2)) * 0.9)
    over(img, (255, 214, 90), edge(poly(6, 2, 9.5, 3, -math.pi / 2)) * 0.9)
    over(img, (255, 255, 255), edge(poly(0, -4, 9.5, 3, -math.pi / 2)))
    over(img, (255, 150, 220), edge(poly(0, -4, 6.3, 3, -math.pi / 2)))
    return img


ROWS = [
    ("ember", braise_tir, 6, 14.0, True),
    ("ember_burst", braise_impact, 6, 16.0, False),
    ("heal", soin, 10, 10.0, False),
    ("parry", parade, 8, 14.0, False),
    ("guard", garde, 8, 8.0, True),
    ("rush", charge, 6, 16.0, True),
    ("hit", choc, 6, 16.0, False),
    ("decoy", leurre, 8, 10.0, True),
    ("signal", signal, 8, 10.0, True),
    ("arrow", fleche, 6, 9.0, True),
    ("magnet", aimant, 8, 10.0, True),
]
ICONS = [("scout", icon_eclaireur), ("healer", icon_soigneur), ("striker", icon_attaquant), ("guardian", icon_gardien),
         ("carrier", icon_porteuse), ("seeker", icon_chercheuse), ("heavy", icon_lourd), ("lure", icon_leurre),
         ("mimic", icon_copieur)]


ICON_FRAMES = 10  # two seconds at 5 images a second: a glint in the first ones, the rim breathing all along
ICON_FPS = 5.0


def icon_frame(paint, i, n):
    """An icon alive: a glint crossing its face in the first frames, its rim lighter then darker over the loop."""
    img = paint()
    face = edge(disc(0, 0, 25.5))
    breath = 0.5 - 0.5 * math.cos(2 * math.pi * i / n)
    add(img, (255, 255, 255), edge(ring(0, 0, 27, 1.6)) * 0.16 * breath)
    sweep = 4
    if i < sweep:
        at = -34 + 68 * (i + 0.5) / sweep
        band = np.clip(1 - np.abs((X + Y) * 0.7071 - at) / 5.0, 0, 1)
        add(img, (255, 255, 255), band * face * 0.38)
    return img


def options():
    ap = argparse.ArgumentParser(description="The sheet of the companions' roles (L'Outremonde, étape 5).")
    ap.add_argument("--scale", type=int, default=1, choices=(1, 2, 4), help="2 or 4: the finer version, with --out")
    ap.add_argument("--out", help="where an xK version goes (same tree as assets/)")
    ap.add_argument("--check", action="store_true", help="compare with the files, write nothing")
    a = ap.parse_args()
    assets = os.path.join(ROOT, "assets")
    if a.check and a.out:
        sys.exit("--check reads assets/: no --out, no --scale with it")
    if (a.scale != 1) != bool(a.out):
        sys.exit("--out DIR goes with --scale 2 or 4, and they with it")
    if a.out and (os.path.realpath(a.out) + os.sep).startswith(os.path.realpath(assets) + os.sep):
        sys.exit("--out must not be under assets/: no xK image in the repository")
    return a


def main():
    a = options()
    setup(a.scale)
    side = F * a.scale
    sheet = Image.new("RGBA", (COLS * side, (len(ROWS) + len(ICONS)) * side), (0, 0, 0, 0))
    clips = {}
    for row, (name, paint, count, fps, loop) in enumerate(ROWS):
        for i in range(count):
            sheet.paste(finish(paint(i, count)), (i * side, row * side))
        clips[name] = {"row": row, "count": count, "fps": fps, "loop": loop}
    for j, (name, paint) in enumerate(ICONS):
        row = len(ROWS) + j
        for i in range(ICON_FRAMES):
            sheet.paste(finish(icon_frame(paint, i, ICON_FRAMES)), (i * side, row * side))
        clips["role_" + name] = {"row": row, "count": ICON_FRAMES, "fps": ICON_FPS, "loop": True}
    anim = {"texture": "sprites/companions/outremonde_roles.png", "frameWidth": F, "frameHeight": F, "pivot": [F // 2, F // 2]}
    text = "{\n" + "".join('  "%s": %s,\n' % (k, json.dumps(v)) for k, v in anim.items()) + '  "clips": {\n'
    text += ",\n".join('    "%s": %s' % (k, json.dumps(v)) for k, v in clips.items()) + "\n  }\n}\n"
    base = a.out or os.path.join(ROOT, "assets")
    png = os.path.join(base, "sprites", "companions", "outremonde_roles.png")
    path = os.path.join(ROOT, "assets", "animations", "outremonde_compagnons.json")
    if a.check:
        try:
            with Image.open(png) as was:
                same = was.size == sheet.size and was.convert("RGBA").tobytes() == sheet.tobytes()
            with open(path, encoding="utf-8") as f:
                same = same and f.read() == text
        except OSError:
            same = False
        print("  sprites/companions/outremonde_roles.png: %s" % ("up to date" if same else "DIFFERS from its generator"))
        sys.exit(0 if same else 1)
    os.makedirs(os.path.dirname(png), exist_ok=True)
    sheet.save(png, optimize=True)
    if a.scale == 1:  # the xK sheets are read with the x1 frames
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print(png, sheet.size, "-", len(clips), "clips")


if __name__ == "__main__":
    main()
