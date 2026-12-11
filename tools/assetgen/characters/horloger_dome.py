#!/usr/bin/env python3
"""Le Dôme de L'Horloger (raid 2, docs/HORLOGER.md §23 « Le Dôme, un mécanisme vivant »): the pictures of the hub of the
raid, drawn by ui/screens/DomeArt.cpp. What the maquette drew with plain shapes (a brass dial, its ticks and numerals, its
hands, the pendulum's rod and bob, the portals' bezels and rings, the gauges, the steps of la Montée, the seal of the six
guardians, the rift of l'Innommé, the labels' plates) is drawn here once; the game only places, turns, tints and animates
these textures (the gears, the escapement, the crown, the stars, the snowflake and the page come from the films:
assets/stories/horloger/, tools/assetgen/environment/story_horloger_art.py; the guardians from their own sheets).

Geometry in « units » of the maquette: its Dôme is 888 x 740, the dial's centre at (410, 370), its radius 300, the portals
at 215 from it, each of radius 52 (the game scales a unit to its screen).

* ui/raids/dome/cadran.png (1024 x 1024, 624 units: the dial and its bezel, radius 310): the brass bezel, the face (a
  night-blue gradient and its guilloché), 60 ticks, the numerals of the odd hours (the even ones hold the portals), the
  inner ring. Static: drawn once a frame as one texture.
* ui/raids/dome/rayons.png (640 x 640, 560 units): the 48 rays of the face (white, the game tints them gold, faint, and
  turns them slowly).
* ui/raids/dome/vignette.png (256 x 256, 1050 units): the shadow around the dial (black, from 270 to 525 units).
* ui/raids/dome/ciel.png (8 x 256): the Dôme's night, top to bottom (stretched over its window).
* animations/horloger_dome_pieces.json (64 x 64, smoothed): `moyeu` (the hands' hub, 32 units), `boule` (the pendulum's
  bob, 48 units), `pastille` (a disc, white), `point` (a soft light, white), `feuille`, `braise`, `pierre` (the particles of
  the Serre, the Forge, the Ruines: white, tinted), `marche_on` / `marche_off` (a step of la Montée lit or not, 32 units),
  `sceau_seg` (one sixth of the seal of the guardians, white, 48 units: the game turns it), `sceau_coeur` (its middle),
  `colonne` (a light across, white: stretched along), `tige` (the pendulum's rod across, 8 units: stretched along),
  `fond`, `bord`, `bord_fort` (a label's plate: nine-slice, border 16), `cadre` (the window of the Dôme: its rim and its
  corners in the colour of the screen, nine-slice, border 16).
* animations/horloger_dome_anneaux.json (192 x 192, 160 units around a portal): `lunette` (its brass bezel and bolts),
  `ombre` (its inner shadow), `remous` (three arcs, one a frame: white, the game turns them), `piste` (the track of its
  gauge), `halo` (repaired: a thin ring), `alerte` (its guardian awake), `selection` (dashed: the game turns it), `volet`
  (a closed world: a shut iris).
* animations/horloger_dome_jauge.json (160 x 160, 133 units): `jauge`, the gauge of a world's repair around its portal,
  from the top clockwise, in 40 steps (white, tinted in its colour).
* animations/horloger_dome_jante.json (252 x 32, the pivot at the dial's centre): `piste` and `jauge` (24 steps), the arc
  of a world's repair on the rim of the dial, drawn at noon (the game turns it to the world's hour).
* animations/horloger_dome_aiguilles.json (400 x 48, the pivot on the axis): `heures` (brass: it follows the repair of the
  six worlds) and `minutes` (it ticks the seconds).
* animations/horloger_dome_faille.json (96 x 64, 48 frames): the rift over la Montée where l'Innommé waits, its arcs
  turning.

Deterministic (no randomness, no clock): `--check` renders twice and compares with the files on disk
(tests/test_horloger_dome.cpp); `--review out.png` writes a labelled contact sheet (French).

    python3 tools/assetgen/characters/horloger_dome.py [--check | --review out.png]
"""
import io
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
FOLDER = "ui/raids/dome"
R = 300.0   # the dial's radius
PR = 52.0   # a portal's radius
GOLD = "#ffd27a"
INK = "#3a2a10"
TEAL = "#5fd3c6"
BRASS_STOPS = [(0.0, "#f6dc94"), (0.45, "#a87a2c"), (0.7, "#e9c46a"), (1.0, "#6b4a1e")]
SCREEN = (8, 10, 22)  # the game's background (engine/core/Application.cpp: beginFrame)

RING_S = 1.2   # px a unit of the rings around a portal
JAUGE_STEPS = 40
JANTE_STEPS = 24
FAILLE_FRAMES = 48


# ============================================================================ helpers
def hexc(h):
    h = h.lstrip("#")
    return (int(h[0:2], 16) / 255.0, int(h[2:4], 16) / 255.0, int(h[4:6], 16) / 255.0)


WHITE = (1.0, 1.0, 1.0)
BLACK = (0.0, 0.0, 0.0)


def frame(w, h, s, ox, oy):
    """The units of the pixels' centres of a w x h frame, its origin at pixel (ox, oy), `s` pixels a unit."""
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float64)
    return (xs + 0.5 - ox) / s, (ys + 0.5 - oy) / s


def cov(sd, s):
    """The coverage of a signed distance (units, < 0 inside) at `s` pixels a unit: one pixel of soft edge."""
    return np.clip(0.5 - sd * s, 0.0, 1.0)


def blank(w, h):
    return np.zeros((h, w, 4), np.float64)


def paint(img, alpha, rgb):
    """`rgb` (a colour, or h x w x 3) with `alpha` over the picture (straight alpha)."""
    a = np.clip(np.broadcast_to(alpha, img.shape[:2]), 0.0, 1.0)[..., None]
    src = np.broadcast_to(np.asarray(rgb, np.float64), img.shape[:2] + (3,))
    da = img[..., 3:4]
    oa = a + da * (1.0 - a)
    rgb_out = np.where(oa > 1e-9, (src * a + img[..., :3] * da * (1.0 - a)) / np.maximum(oa, 1e-9), 0.0)
    img[..., :3] = rgb_out
    img[..., 3:4] = oa


def ramp(t, stops):
    """The colour of a gradient (stops: [(position, "#rrggbb")]) at t (array): h x w x 3."""
    t = np.clip(t, 0.0, 1.0)
    pos = [p for p, _ in stops]
    cols = [hexc(c) for _, c in stops]
    return np.stack([np.interp(t, pos, [c[k] for c in cols]) for k in range(3)], axis=-1)


def to_u8(img):
    out = np.clip(np.round(img * 255.0), 0, 255).astype(np.uint8)
    out[out[..., 3] == 0] = 0
    return out


def ring_sd(r, mid, width):
    return np.abs(r - mid) - width * 0.5


def wedge_sd(x, y, a0, span):
    """Signed distance (units) to the wedge of angles [a0, a0 + span] (clockwise on the screen), < 0 inside."""
    if span >= TAU - 1e-9:
        return np.full(x.shape, -1e9)
    a1 = a0 + span
    d0 = -(math.cos(a0) * y - math.sin(a0) * x)  # < 0: clockwise of the start ray
    d1 = -(x * math.sin(a1) - y * math.cos(a1))  # < 0: counter-clockwise of the end ray
    return np.maximum(d0, d1) if span <= math.pi else np.minimum(d0, d1)


def convex_sd(x, y, pts):
    """Signed distance to a convex polygon (its points clockwise on the screen), exact inside, close outside."""
    sd = np.full(x.shape, -1e9)
    n = len(pts)
    for i in range(n):
        (ax, ay), (bx, by) = pts[i], pts[(i + 1) % n]
        ex, ey = bx - ax, by - ay
        ln = math.hypot(ex, ey)
        nx, ny = ey / ln, -ex / ln  # outward for clockwise points (y down)
        sd = np.maximum(sd, (x - ax) * nx + (y - ay) * ny)
    return sd


def rrect_sd(x, y, hw, hh, rad):
    qx, qy = np.abs(x) - (hw - rad), np.abs(y) - (hh - rad)
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rad


def brass_diag(x, y, half):
    """The maquette's brass across a box of half-size `half` (top left light, bottom right dark)."""
    return ramp((x + y + 2 * half) / (4 * half), BRASS_STOPS)


# ============================================================================ the dial (static)
NUMERALS = {1: "I", 3: "III", 5: "V", 7: "VII", 9: "IX", 11: "XI"}
CAP, STROKE, WIDE, GAP = 13.6, 2.5, 11.0, 1.5


def glyph_strokes(ch, x0):
    """The strokes (x0, y0, x1, y1) of a roman numeral starting at x0 (its band: |y| <= CAP / 2), and its width."""
    h = CAP / 2
    if ch == "I":
        return [(x0 + STROKE / 2, -h - 1, x0 + STROKE / 2, h + 1)], STROKE
    m = STROKE * 0.55
    if ch == "V":
        return [(x0 + m, -h, x0 + WIDE / 2, h), (x0 + WIDE - m, -h, x0 + WIDE / 2, h)], WIDE
    return [(x0 + m, -h, x0 + WIDE - m, h), (x0 + WIDE - m, -h, x0 + m, h)], WIDE  # X


def numeral_sd(x, y, text, cx, cy):
    strokes, w = [], 0.0
    for i, ch in enumerate(text):
        s, gw = glyph_strokes(ch, w)
        strokes += s
        w += gw + (GAP if i < len(text) - 1 else 0.0)
    lx, ly = x - (cx - w / 2), y - cy
    sd = np.full(x.shape, 1e9)
    for (ax, ay, bx, by) in strokes:
        ex, ey = bx - ax, by - ay
        ln = math.hypot(ex, ey)
        line = np.abs((lx - ax) * ey / ln - (ly - ay) * ex / ln) - STROKE / 2
        sd = np.minimum(sd, line)
    return np.maximum(sd, np.abs(ly) - CAP / 2)


def cadran():
    n = 1024
    s = n / 624.0
    x, y = frame(n, n, s, n / 2, n / 2)
    r = np.hypot(x, y)
    img = blank(n, n)
    # The bezel (310) and its lips: a light along its outer edge, a dark line along the face.
    paint(img, cov(r - 310.0, s), brass_diag(x, y, R))
    paint(img, cov(ring_sd(r, 308.8, 1.0), s) * 0.45, hexc("#fff6cc"))
    paint(img, cov(ring_sd(r, 301.2, 1.6), s) * 0.7, hexc("#3e240e"))
    # The face (300): night blue, lighter above its centre.
    paint(img, cov(r - R, s), ramp((np.hypot(x, y + 40.0) - 20.0) / 280.0, [(0.0, "#1c2850"), (1.0, "#0a1026")]))
    face = cov(r - R, s)
    # Its guilloché: a ring every 16 units from 40 (faint gold).
    m = np.mod(r - 40.0, 16.0)
    d = np.minimum(m, 16.0 - m)
    paint(img, cov(d - 0.5, s) * (r > 39.4) * 0.07 * face, hexc(GOLD))
    # 60 ticks (a long one each five), from R - 6 inward.
    th = np.arctan2(y, x)
    idx = np.round(th / (TAU / 60.0)).astype(np.int64)
    a = idx * (TAU / 60.0)
    u = x * np.cos(a) + y * np.sin(a)
    v = -x * np.sin(a) + y * np.cos(a)
    big = (np.mod(idx, 5) == 0)
    r2 = np.where(big, R - 22.0, R - 14.0)
    hw = np.where(big, 1.5, 0.75)
    tick = np.maximum(np.abs(v) - hw, np.maximum(r2 - u, u - (R - 6.0)))
    paint(img, cov(tick, s) * np.where(big, 1.0, 0.45), hexc(GOLD))
    # The numerals of the odd hours (the portals stand at the even ones).
    num = np.full(x.shape, 1e9)
    for hour, text in NUMERALS.items():
        ah = hour / 12.0 * TAU - math.pi / 2
        num = np.minimum(num, numeral_sd(x, y, text, math.cos(ah) * (R - 42.0), math.sin(ah) * (R - 42.0)))
    paint(img, cov(num, s), hexc("#e9c46a"))
    # The inner ring.
    paint(img, cov(ring_sd(r, R - 56.0, 2.0), s) * 0.3, hexc(GOLD))
    return to_u8(img)


def rayons():
    n = 640
    s = n / 560.0
    x, y = frame(n, n, s, n / 2, n / 2)
    th = np.arctan2(y, x)
    a = np.round(th / (TAU / 48.0)) * (TAU / 48.0)
    u = x * np.cos(a) + y * np.sin(a)
    v = -x * np.sin(a) + y * np.cos(a)
    sd = np.maximum(np.abs(v) - 0.5, np.maximum(40.0 - u, u - (R - 24.0)))
    img = blank(n, n)
    paint(img, cov(sd, s), WHITE)
    return to_u8(img)


def vignette():
    n = 256
    s = n / 1050.0
    x, y = frame(n, n, s, n / 2, n / 2)
    r = np.hypot(x, y)
    img = blank(n, n)
    paint(img, 0.55 * np.clip((r - 0.9 * R) / (1.75 * R - 0.9 * R), 0.0, 1.0), BLACK)
    return to_u8(img)


def ciel():
    w, h = 8, 256
    t = (np.arange(h, dtype=np.float64) + 0.5) / h
    col = ramp(np.repeat(t[:, None], w, axis=1), [(0.0, "#0b1124"), (1.0, "#04060d")])
    img = blank(w, h)
    paint(img, 1.0, col)
    return to_u8(img)


# ============================================================================ the small pieces (64 x 64)
P = 64


def piece(s):
    return frame(P, P, s, P / 2, P / 2)


def moyeu():
    s = 2.0
    x, y = piece(s)
    r = np.hypot(x, y)
    img = blank(P, P)
    paint(img, cov(r - 14.0, s), brass_diag(x, y, 14.0))
    paint(img, cov(ring_sd(r, 13.4, 1.0), s) * 0.6, hexc("#6b4a1e"))
    paint(img, cov(r - 5.0, s), hexc(TEAL))
    paint(img, cov(np.hypot(x + 1.6, y + 1.6) - 1.3, s) * 0.7, WHITE)
    return to_u8(img)


def boule():
    s = 4.0 / 3.0
    x, y = piece(s)
    r = np.hypot(x, y)
    img = blank(P, P)
    t = (np.hypot(x + 7.0, y + 7.0) - 2.0) / 20.0
    paint(img, cov(r - 22.0, s), ramp(t, [(0.0, "#fff3c8"), (0.45, "#d9a441"), (1.0, "#5e3f14")]))
    paint(img, cov(ring_sd(r, 22.0, 1.5), s), hexc(INK))
    paint(img, cov(r - 5.0, s), hexc(TEAL))
    paint(img, cov(np.hypot(x + 1.5, y + 1.5) - 1.2, s) * 0.7, WHITE)
    return to_u8(img)


def pastille():
    x, y = piece(1.0)
    img = blank(P, P)
    paint(img, cov(np.hypot(x, y) - 30.0, 1.0), WHITE)
    return to_u8(img)


def point():
    x, y = piece(1.0)
    img = blank(P, P)
    paint(img, np.exp(-(np.hypot(x, y) / 11.0) ** 2) * (np.hypot(x, y) < 31.5), WHITE)
    return to_u8(img)


def feuille():
    s = 5.0
    x, y = piece(s)
    q = np.hypot(x / 4.5, y / 2.0)
    sd = (q - 1.0) / np.maximum(np.hypot(x / 20.25, y / 4.0) / np.maximum(q, 1e-6), 1e-6)
    img = blank(P, P)
    paint(img, cov(sd, s), ramp((y + 2.0) / 4.0, [(0.0, "#ffffff"), (1.0, "#b8c8b8")]))
    paint(img, cov(np.maximum(np.abs(y) - 0.25, np.abs(x) - 3.6), s) * 0.55, hexc("#6a8a6a"))
    return to_u8(img)


def braise():
    s = 6.0
    x, y = piece(s)
    r = np.hypot(x, y)
    img = blank(P, P)
    paint(img, np.exp(-(r / 2.6) ** 2) * 0.55 * (r < 5.2), WHITE)
    paint(img, cov(r - 1.6, s), WHITE)
    return to_u8(img)


def pierre():
    s = 6.0
    x, y = piece(s)
    sd = convex_sd(x, y, [(-2.6, -1.6), (1.4, -2.2), (2.7, 0.4), (1.6, 2.0), (-2.2, 1.9)])
    img = blank(P, P)
    paint(img, cov(sd, s), ramp((x + y + 4.0) / 8.0, [(0.0, "#ffffff"), (1.0, "#8c8c9c")]))
    return to_u8(img)


STEP = [(-13.0, -3.0), (13.0, -3.0), (9.0, 3.0), (-17.0, 3.0)]


def marche(lit):
    s = 2.0
    x, y = piece(s)
    x = x - 2.0  # the step leans: its box centred (its point at the step's left top is at (-11, -3))
    sd = convex_sd(x, y, STEP)
    img = blank(P, P)
    if lit:
        paint(img, cov(sd, s), ramp((x + 13.0) / 26.0, [(0.0, "#ffe3a1"), (1.0, "#b48cff")]))
        paint(img, cov(np.maximum(sd, np.abs(y + 2.4) - 0.5), s) * 0.6, WHITE)  # its lit top edge
    else:
        paint(img, cov(sd, s) * 0.3, hexc("#96a0d2"))
        paint(img, cov(np.abs(sd) - 0.5, s) * 0.5, hexc("#d2dcff"))
    return to_u8(img)


def sceau_seg():
    s = 4.0 / 3.0
    x, y = piece(s)
    r = np.hypot(x, y)
    sd = np.maximum(ring_sd(r, 18.0, 6.0), wedge_sd(x, y, 0.08, TAU / 6 - 0.16))
    img = blank(P, P)
    paint(img, cov(sd, s), WHITE)
    return to_u8(img)


def sceau_coeur():
    s = 4.0 / 3.0
    x, y = piece(s)
    r = np.hypot(x, y)
    img = blank(P, P)
    paint(img, cov(r - 11.0, s), hexc("#120a22"))
    paint(img, cov(ring_sd(r, 11.0, 1.5), s), hexc("#b48cff"))
    return to_u8(img)


def colonne():
    x, _ = piece(1.0)
    u = np.abs(x) / 32.0
    img = blank(P, P)
    paint(img, np.clip(1.0 - u, 0.0, 1.0) ** 1.2, WHITE)
    return to_u8(img)


def tige():
    s = 8.0
    x, _ = piece(s)
    img = blank(P, P)
    paint(img, cov(np.abs(x) - 3.0, s), hexc("#6b4a1e"))
    paint(img, cov(np.abs(x + 1.0) - 1.0, s), hexc("#e9c46a"))
    return to_u8(img)


def plaque(kind):
    """Nine-slice frames (border 16): `fond` (the label's navy), `bord` / `bord_fort` (its rim, white), `cadre` (the
    window of the Dôme: a thin rim and, outside its rounded corners, the colour of the screen)."""
    x, y = piece(1.0)
    img = blank(P, P)
    sd = rrect_sd(x, y, 31.5, 31.5, 16.0)
    if kind == "fond":
        paint(img, cov(sd, 1.0) * 0.93, hexc("#080c1a"))
    elif kind == "bord":
        paint(img, cov(np.abs(sd + 1.4) - 1.2, 1.0), WHITE)
    elif kind == "bord_fort":
        paint(img, cov(np.abs(sd + 2.6) - 2.5, 1.0), WHITE)
    else:
        sd = rrect_sd(x, y, 32.0, 32.0, 16.0)
        paint(img, np.clip(0.5 + sd, 0.0, 1.0), tuple(c / 255.0 for c in SCREEN))
        paint(img, cov(np.abs(sd + 1.0) - 0.9, 1.0), hexc("#24304d"))
    return to_u8(img)


# ============================================================================ the rings of a portal (192 x 192)
A = 192


def ring_frame():
    return frame(A, A, RING_S, A / 2, A / 2)


def lunette():
    s = RING_S
    x, y = ring_frame()
    r = np.hypot(x, y)
    img = blank(A, A)
    paint(img, cov(ring_sd(r, PR + 2.0, 6.0), s), brass_diag(x, y, PR))
    paint(img, cov(ring_sd(r, PR + 4.6, 0.8), s) * 0.35, hexc("#fff6cc"))
    paint(img, cov(ring_sd(r, PR - 0.8, 0.8), s) * 0.8, hexc(INK))
    paint(img, cov(ring_sd(r, PR + 4.9, 0.6), s) * 0.6, hexc(INK))
    for i in range(12):
        a = i / 12.0 * TAU
        bx, by = math.cos(a) * (PR + 2.0), math.sin(a) * (PR + 2.0)
        paint(img, cov(np.hypot(x - bx, y - by) - 1.5, s), hexc(INK))
        paint(img, cov(np.hypot(x - bx + 0.5, y - by + 0.5) - 0.6, s) * 0.8, hexc("#fbe08a"))
    return to_u8(img)


def ombre():
    s = RING_S
    x, y = ring_frame()
    r = np.hypot(x, y)
    img = blank(A, A)
    paint(img, 0.65 * np.clip((r - 0.55 * PR) / (0.45 * PR), 0.0, 1.0) * cov(r - PR, s), BLACK)
    return to_u8(img)


def remous(i):
    s = RING_S
    x, y = ring_frame()
    r = np.hypot(x, y)
    sd = np.maximum(ring_sd(r, PR * (0.55 + i * 0.15), 3.0), wedge_sd(x, y, 0.0, 1.6))
    img = blank(A, A)
    paint(img, cov(sd, s), WHITE)
    return to_u8(img)


def plain_ring(mid, width, col=WHITE, alpha=1.0):
    s = RING_S
    x, y = ring_frame()
    img = blank(A, A)
    paint(img, cov(ring_sd(np.hypot(x, y), mid, width), s) * alpha, col)
    return to_u8(img)


def selection():
    s = RING_S
    x, y = ring_frame()
    r = np.hypot(x, y)
    mid = PR + 26.0
    period = TAU * mid / 32.0
    dash = period * 8.0 / 15.0
    u = np.mod(np.arctan2(y, x) * mid, period)
    c = np.mod(u - dash / 2 + period / 2, period) - period / 2
    sd = np.maximum(ring_sd(r, mid, 2.0), np.abs(c) - dash / 2)
    img = blank(A, A)
    paint(img, cov(sd, s), WHITE)
    return to_u8(img)


def volet():
    """A closed world: an iris of eight brass blades, shut."""
    s = RING_S
    x, y = ring_frame()
    r = np.hypot(x, y)
    th = np.mod(np.arctan2(y, x) + 1.25 * r / PR, TAU)
    f = np.mod(th / (TAU / 8.0), 1.0)
    body = ramp(f * 1.1, [(0.0, "#3e240e"), (0.35, "#966424"), (0.8, "#e2b24a"), (1.0, "#fbe08a")])
    shade = 0.55 + 0.45 * np.clip(r / PR, 0.0, 1.0)
    img = blank(A, A)
    paint(img, cov(r - (PR + 0.5), s), body * shade[..., None])
    seam = np.minimum(f, 1.0 - f) * (TAU / 8.0) * np.maximum(r, 1.0)
    paint(img, cov(seam - 0.6, s) * cov(r - PR, s) * 0.85, hexc("#1e1008"))
    paint(img, cov(r - 4.0, s), hexc("#0c0604"))
    return to_u8(img)


def jauge(k):
    s = RING_S
    n = 160
    x, y = frame(n, n, s, n / 2, n / 2)
    r = np.hypot(x, y)
    sd = np.maximum(ring_sd(r, PR + 11.0, 6.0), wedge_sd(x, y, -math.pi / 2, TAU * (k + 1) / JAUGE_STEPS))
    img = blank(n, n)
    paint(img, cov(sd, s), WHITE)
    return to_u8(img)


# ============================================================================ the arc of a world on the rim (252 x 32)
JW, JH, JS = 252, 32, 1.9
JOX, JOY = 126, 586  # the dial's centre, from the frame's top left (pixels)


def jante(k):
    """k < 0: its track; else its fill in k + 1 steps of JANTE_STEPS, from its left end (clockwise)."""
    x, y = frame(JW, JH, JS, JOX, JOY)
    r = np.hypot(x, y)
    a0 = -math.pi / 2 - 0.2
    span = 0.4 if k < 0 else 0.4 * (k + 1) / JANTE_STEPS
    sd = np.maximum(ring_sd(r, R + 4.0, 5.0), wedge_sd(x, y, a0, span))
    img = blank(JW, JH)
    if k < 0:
        paint(img, cov(sd, JS) * 0.55, BLACK)
    else:
        paint(img, cov(sd, JS), WHITE)
    return to_u8(img)


# ============================================================================ the hands (400 x 48, pivot on the axis)
HW, HH, HS = 400, 48, 1.5
HOX, HOY = 72, 24
HOUR = [(-34.0, 0.0), (-20.0, -7.0), (112.0, -5.0), (152.0, 0.0), (112.0, 5.0), (-20.0, 7.0)]
MINUTE = [(-40.0, -3.0), (196.0, -2.0), (212.0, 0.0), (196.0, 2.0), (-40.0, 3.0)]


def aiguille(hour):
    x, y = frame(HW, HH, HS, HOX, HOY)
    img = blank(HW, HH)
    if hour:
        brass = ramp(((x + 30.0) * 180.0 + (y + 8.0) * 16.0) / (180.0 ** 2 + 16.0 ** 2), BRASS_STOPS)
        sd = convex_sd(x, y, HOUR)
        paint(img, cov(sd, HS), brass)
        paint(img, cov(np.abs(sd) - 0.75, HS), hexc(INK))
        c = np.hypot(x + 34.0, y) - 10.0
        paint(img, cov(c, HS), brass)
        paint(img, cov(np.abs(c) - 0.75, HS), hexc(INK))
        paint(img, cov(ring_sd(np.hypot(x - 98.0, y), 13.0, 4.0), HS), hexc("#e9c46a"))
    else:
        sd = convex_sd(x, y, MINUTE)
        paint(img, cov(sd, HS), hexc("#f3e3b5"))
        paint(img, cov(np.abs(sd) - 0.6, HS), hexc(INK))
    return to_u8(img)


# ============================================================================ the rift of l'Innommé (96 x 64)
FW, FH = 96, 64
TURNS = (1, 1, 2)
PHASES = (0.0, 2.1, 4.2)


def faille(f):
    s = RING_S
    x, y = frame(FW, FH, s, FW / 2, FH / 2)
    r = np.hypot(x, y)
    img = blank(FW, FH)
    q = np.hypot(x / 40.0, y / 26.0)
    grad = np.hypot(x / 1600.0, y / 676.0) / np.maximum(q, 1e-6)
    body = cov((q - 1.0) / np.maximum(grad, 1e-6), s)
    t = np.clip((r - 4.0) / 36.0, 0.0, 1.0)
    col = ramp(t, [(0.0, "#05010c"), (0.7, "#1d0b3a"), (1.0, "#7846dc")])
    alpha = np.where(t < 0.7, 1.0, 1.0 - (t - 0.7) / 0.3)
    paint(img, body * alpha, col)
    for i in range(3):
        a, b = 36.0 - 7.0 * i, 23.0 - 4.0 * i
        q = np.hypot(x / a, y / b)
        g = np.hypot(x / (a * a), y / (b * b)) / np.maximum(q, 1e-6)
        line = np.abs((q - 1.0) / np.maximum(g, 1e-6)) - 1.0
        psi = np.arctan2(y / b, x / a)
        phi = TAU * TURNS[i] * f / FAILLE_FRAMES + PHASES[i]
        dl = np.mod(psi - phi, TAU)
        speed = np.hypot(a * np.sin(psi), b * np.cos(psi))
        along = np.minimum(dl, 2.4 - dl) * speed  # > 0 inside the arc
        arc = np.where(dl <= 2.4, along, -np.minimum(dl - 2.4, TAU - dl) * speed)
        paint(img, cov(line, s) * np.clip(0.5 + arc * s, 0.0, 1.0) * 0.6, hexc("#c8a8ff"))
    return to_u8(img)


# ============================================================================ the sheets
def sheets():
    """[(name, frame w, frame h, pivot, [(clip, frames, kw)], columns)]."""
    one = {"fps": 1}
    pieces = [("moyeu", [moyeu()], one), ("boule", [boule()], one), ("pastille", [pastille()], one), ("point", [point()], one),
              ("feuille", [feuille()], one), ("braise", [braise()], one), ("pierre", [pierre()], one),
              ("marche_on", [marche(True)], one), ("marche_off", [marche(False)], one), ("sceau_seg", [sceau_seg()], one),
              ("sceau_coeur", [sceau_coeur()], one), ("colonne", [colonne()], one), ("tige", [tige()], one),
              ("fond", [plaque("fond")], one), ("bord", [plaque("bord")], one), ("bord_fort", [plaque("bord_fort")], one),
              ("cadre", [plaque("cadre")], one)]
    anneaux = [("lunette", [lunette()], one), ("ombre", [ombre()], one), ("remous", [remous(i) for i in range(3)], one),
               ("piste", [plain_ring(PR + 11.0, 6.0, hexc("#050812"), 0.85)], one), ("halo", [plain_ring(PR + 17.0, 2.0)], one),
               ("alerte", [plain_ring(PR + 20.0, 3.0)], one), ("selection", [selection()], one), ("volet", [volet()], one)]
    gauge = [("jauge", [jauge(k) for k in range(JAUGE_STEPS)], {"fps": 1, "loop": False})]
    rim = [("piste", [jante(-1)], one), ("jauge", [jante(k) for k in range(JANTE_STEPS)], {"fps": 1, "loop": False})]
    hands = [("heures", [aiguille(True)], one), ("minutes", [aiguille(False)], one)]
    rift = [("faille", [faille(f) for f in range(FAILLE_FRAMES)], {"fps": 8})]
    return [("horloger_dome_pieces", P, P, [P // 2, P // 2], pieces, len(pieces)),
            ("horloger_dome_anneaux", A, A, [A // 2, A // 2], anneaux, 10),
            ("horloger_dome_jauge", 160, 160, [80, 80], gauge, JAUGE_STEPS),
            ("horloger_dome_jante", JW, JH, [JOX, JOY], rim, JANTE_STEPS + 1),
            ("horloger_dome_aiguilles", HW, HH, [HOX, HOY], hands, 2),
            ("horloger_dome_faille", FW, FH, [FW // 2, FH // 2], rift, FAILLE_FRAMES)]


TEXTURES = [("cadran", cadran), ("rayons", rayons), ("vignette", vignette), ("ciel", ciel)]

_CACHE = {}


def packed():
    if "s" not in _CACHE:
        _CACHE["s"] = [(name, fw, fh, pivot, kit.pack(clips, fw, fh, columns)) for name, fw, fh, pivot, clips, columns in sheets()]
        _CACHE["t"] = [(name, fn()) for name, fn in TEXTURES]
    return _CACHE["s"], _CACHE["t"]


def outputs():
    out = []
    sheets_, textures = packed()
    for name, fw, fh, pivot, (img, meta) in sheets_:
        out += kit.sheet_entry(name, img, meta, fw, fh, pivot, folder=FOLDER)
    for name, img in textures:
        out.append(("%s/%s.png" % (FOLDER, name), kit.png(img)))
    return out


def fresh_outputs():
    _CACHE.clear()
    return outputs()


def review(path):
    """Every sheet and texture on a dark background, labelled (French)."""
    font = ImageFont.truetype(os.path.join(kit.ASSETS, "fonts", "ChakraPetch-Regular.ttf"), 14)
    titles = {"horloger_dome_pieces": "Pièces (64x64) : moyeu, boule, pastille, lueur, feuille, braise, pierre, marches, sceau, colonne, tige, plaques, cadre",
              "horloger_dome_anneaux": "Anneaux d'un portail (192x192) : lunette, ombre, remous, piste, halo, alerte, sélection, volet",
              "horloger_dome_jauge": "Jauge de réparation (160x160, 40 pas)",
              "horloger_dome_jante": "Arc de la jante (252x32, 24 pas)",
              "horloger_dome_aiguilles": "Aiguilles (400x48)",
              "horloger_dome_faille": "Faille de l'Innommé (96x64, 48 images)"}
    sheets_, textures = packed()
    parts = []
    for name, fw, fh, pivot, (img, meta) in sheets_:
        im = Image.fromarray(img, "RGBA")
        if im.width > 1600:
            k = 1600 / im.width
            im = im.resize((1600, max(1, int(im.height * k))), Image.LANCZOS)
        parts.append((titles[name], im))
    for name, img in textures:
        im = Image.fromarray(img, "RGBA")
        if im.width < 64:
            im = im.resize((64, im.height), Image.NEAREST)
        if im.width > 512:
            im = im.resize((512, 512), Image.LANCZOS)
        parts.append(("Texture : %s" % name, im))
    w = max(im.width for _, im in parts) + 16
    h = sum(im.height + 30 for _, im in parts) + 8
    sheet = Image.new("RGBA", (w, h), (30, 34, 52, 255))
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
        errs = kit.check(fresh_outputs, "horloger_dome", "horloger_dome.py")
        print("\n".join(errs) or "OK")
        sys.exit(1 if errs else 0)
    if len(sys.argv) > 2 and sys.argv[1] == "--review":
        print(review(sys.argv[2]))
    else:
        kit.build(outputs)
        for rel, data in outputs():
            print(rel, len(data))
