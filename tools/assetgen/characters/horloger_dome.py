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

The raid's rewards (docs/HORLOGER.md « Les récompenses de l'Horloger »), in the same brass:
* animations/horloger_badges.json (ui/raids/dome/horloger_badges.png, 96 x 96): the medals of its seven badges, one frame
  each, drawn by the profile's badges (ui/screens/ProfileBadgesUi.cpp): `jardinier` (the shears), `colosse` (the
  hourglass), `forgeron` (the hammer), `pelerin` (the halo), `bibliothecaire` (the lantern), `sentinelle` (the hands), in
  their world's colour, and `innomme` (« La Septième Aiguille »: a night face, the six worlds' lights, one long hand).
* animations/horloger_carillon.json (sprites/fx/horloger_carillon.png, 96 x 96, 12 frames): the « Carillon des six
  mondes » (a victory effect, ui/screens/CosmeticFx.cpp): a brass bell swinging and ringing (6 frames), then the dial
  opening in a sheaf of golden hands (6 frames). Its first frame also crowns the frame « Cadran des six mondes ».

Deterministic (no randomness, no clock): `--check` renders twice and compares with the files on disk
(tests/test_horloger_dome.cpp); `--review out.png` writes a labelled contact sheet (French). `--faille K DIR` writes the
rift's sheet K times finer under DIR (its ×K version, docs/ASSET_SPEC.md § 22: ×2, as ×4 would pass 16,384 pixels).

    python3 tools/assetgen/characters/horloger_dome.py [--check | --review out.png | --faille 2 DIR]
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


def faille(f, k=1):
    """Frame f of the rift, `k` times finer (the ×K version)."""
    s = RING_S * k
    x, y = frame(FW * k, FH * k, s, FW * k / 2, FH * k / 2)
    r = np.hypot(x, y)
    img = blank(FW * k, FH * k)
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


# ============================================================================ the raid's rewards (96 x 96)
M = 96
WORLD_COLOURS = {"jardinier": "#3fa85a", "colosse": "#80c8f2", "forgeron": "#e0701e", "pelerin": "#8a52c8",
                 "bibliothecaire": "#9aa0ae", "sentinelle": "#e8d49a"}
BADGES = ["jardinier", "colosse", "forgeron", "pelerin", "bibliothecaire", "sentinelle", "innomme"]
CREAM = "#fff3d6"
NIGHT = "#1a1b3a"
VIOLET = "#b48cff"


def medal_frame():
    return frame(M, M, 1.0, M / 2, M / 2)


def rot(x, y, a):
    """The coordinates turned by -a (a shape drawn upright then turned clockwise by a on the screen)."""
    c, s_ = math.cos(a), math.sin(a)
    return x * c + y * s_, -x * s_ + y * c


def seg_sd(x, y, ax, ay, bx, by, w):
    """Signed distance to a segment `w` units wide (round ends)."""
    ex, ey = bx - ax, by - ay
    t = np.clip(((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey), 0.0, 1.0)
    return np.hypot(x - ax - t * ex, y - ay - t * ey) - w * 0.5


def mix_hex(a, b, t):
    ca, cb = hexc(a), hexc(b)
    return tuple(ca[k] + (cb[k] - ca[k]) * t for k in range(3))


def inked(img, sd, fill, s=1.0, ink=1.4):
    """A shape with its dark outline (the medals' ink), then its fill (a colour or h x w x 3)."""
    paint(img, cov(sd - ink, s), hexc(INK))
    paint(img, cov(sd, s), fill)


def medal(face_top, face_bottom, night=False):
    """The brass bezel (radius 46), the face in two colours (top left light), its ticks and inner ring."""
    x, y = medal_frame()
    r = np.hypot(x, y)
    img = blank(M, M)
    paint(img, cov(r - 47.0, 1.0), hexc(INK))
    paint(img, cov(r - 45.5, 1.0), brass_diag(x, y, 46.0) if not night else ramp((x + y + 92.0) / 184.0, [(0.0, "#c9b27a"), (1.0, "#4a3a22")]))
    paint(img, cov(ring_sd(r, 44.0, 1.0), 1.0) * np.clip(-(x + y) / 60.0, 0.0, 1.0) * 0.7, WHITE)  # the light on its rim
    paint(img, cov(r - 39.0, 1.0), hexc(INK))
    t = np.clip((x + y + 76.0) / 152.0, 0.0, 1.0)[..., None]
    top, bottom = np.asarray(hexc(face_top)), np.asarray(hexc(face_bottom))
    paint(img, cov(r - 38.0, 1.0), top * (1.0 - t) + bottom * t)
    for k in range(12):  # the hours on the bezel
        a = k / 12.0 * TAU
        paint(img, cov(np.hypot(x - math.sin(a) * 42.2, y + math.cos(a) * 42.2) - (1.5 if k % 3 == 0 else 0.9), 1.0), hexc(INK))
    paint(img, cov(ring_sd(r, 34.5, 0.9), 1.0) * 0.45, hexc(CREAM) if not night else hexc(VIOLET))
    return img, x, y, r


def badge_face(name):
    col = WORLD_COLOURS[name]
    return mix_hex(col, "#ffffff", 0.25), mix_hex(col, "#000000", 0.55)


def to_hex(c):
    return "#%02x%02x%02x" % tuple(int(round(v * 255)) for v in c)


def emblem_jardinier(img, x, y):
    """Le Jardinier: his shears, open, their rings below."""
    steel = ramp((x + y + 30.0) / 60.0, [(0.0, "#ffffff"), (1.0, "#b8c2c8")])
    for side in (-1, 1):
        a = 0.42 * side
        bx, by = rot(x, y - 2.0, a)
        blade = convex_sd(bx, by, [(-4.0, 3.0), (0.0, -31.0), (4.0, 3.0)])
        inked(img, blade, steel)
        hx, hy = math.sin(-a) * 16.0, 2.0 + math.cos(a) * 16.0
        inked(img, seg_sd(x, y, 0.0, 2.0, -hx * 0.75, hy - 3.0, 3.4), hexc("#c9a24a"))
        inked(img, ring_sd(np.hypot(x + hx, y - hy), 6.0, 3.2), hexc("#e9c46a"))
    inked(img, np.hypot(x, y - 2.0) - 3.0, hexc("#e9c46a"))
    paint(img, cov(np.hypot(x + 0.8, y - 1.2) - 1.0, 1.0) * 0.8, WHITE)
    paint(img, cov(np.hypot(x - 14.0, y + 16.0) - 3.0, 1.0), hexc("#8fe39b"))  # a leaf cut
    paint(img, cov(np.hypot(x - 14.0, y + 16.0) - 3.0, 1.0) * cov(np.abs(x - y - 30.0) - 0.4, 1.0), hexc("#2c6a3a"))


def emblem_colosse(img, x, y):
    """Le Colosse de givre: an hourglass of ice, its sand falling."""
    glass = np.minimum(convex_sd(x, y, [(-15.0, -19.0), (15.0, -19.0), (0.0, 0.0)]), convex_sd(x, y, [(0.0, 0.0), (15.0, 19.0), (-15.0, 19.0)]))
    glass = np.minimum(glass, np.hypot(x, y) - 2.2)
    inked(img, glass, ramp((x + y + 30.0) / 60.0, [(0.0, "#f2fbff"), (1.0, "#8ccfee")]))
    paint(img, cov(np.maximum(glass + 1.8, 9.0 - y), 1.0), hexc("#e9c46a"))
    paint(img, cov(np.maximum(glass + 1.8, np.maximum(y + 9.0, -14.0 - y)), 1.0), hexc("#e9c46a"))
    paint(img, cov(np.maximum(np.abs(x) - 0.7, np.abs(y - 4.0) - 5.0), 1.0), hexc("#e9c46a"))
    for yy in (-22.0, 22.0):
        inked(img, rrect_sd(x, y - yy, 19.0, 2.8, 1.2), brass_diag(x, y - yy, 19.0))
    for xx in (-18.0, 18.0):
        inked(img, seg_sd(x, y, xx, -20.0, xx, 20.0, 2.4), hexc("#c9a24a"), ink=1.0)
    paint(img, cov(seg_sd(x, y, -9.0, -14.0, -4.0, -6.0, 1.4), 1.0) * 0.8, WHITE)


def emblem_forgeron(img, x, y):
    """Le Forgeron-fourneau: his hammer, its head hot."""
    a = -0.55
    hx, hy = rot(x - 2.0, y - 2.0, a)
    inked(img, rrect_sd(hx, hy - 8.0, 3.4, 21.0, 1.6), ramp((hy + 20.0) / 40.0, [(0.0, "#e8cfa0"), (1.0, "#7a4a22")]))
    head = rrect_sd(hx, hy + 16.0, 16.0, 7.5, 2.0)
    inked(img, head, ramp((hx + 16.0) / 32.0, [(0.0, "#cfd6de"), (0.55, "#7c8794"), (1.0, "#ff8a3d")]))
    paint(img, cov(np.maximum(head + 1.5, -(hx - 9.0)), 1.0) * 0.85, hexc("#ffb36a"))
    paint(img, cov(np.maximum(np.abs(hy + 19.5) - 0.8, np.abs(hx + 2.0) - 11.0), 1.0) * 0.7, WHITE)
    for k, (ex, ey, er) in enumerate(((19.0, -20.0, 2.0), (24.0, -12.0, 1.4), (14.0, -27.0, 1.2))):
        paint(img, np.exp(-(np.hypot(x - ex, y - ey) / (er * 2.2)) ** 2) * 0.7, hexc("#ffb36a"))
        paint(img, cov(np.hypot(x - ex, y - ey) - er, 1.0), hexc("#fff0c0"))


def emblem_pelerin(img, x, y):
    """Le Pèlerin: his halo over a hooded head."""
    q = np.hypot(x / 20.0, (y + 13.0) / 7.0)
    halo = np.abs(q - 1.0) * 7.0 - 1.8
    hood = (np.hypot(x / 12.0, (y - 9.0) / 16.0) - 1.0) * 12.0
    hood = np.maximum(hood, y - 22.0)
    inked(img, hood, ramp((x + y + 20.0) / 50.0, [(0.0, "#e8dcff"), (1.0, "#6a3ea0")]))
    paint(img, cov((np.hypot(x / 7.0, (y - 9.0) / 9.0) - 1.0) * 7.0, 1.0), hexc("#2a1640"))  # the hood's dark
    paint(img, cov(np.hypot(x - 2.5, y - 8.0) - 1.4, 1.0), hexc("#ffe6a0"))
    paint(img, cov(np.hypot(x + 2.5, y - 8.0) - 1.4, 1.0), hexc("#ffe6a0"))
    paint(img, np.exp(-((q - 1.0) * 3.0) ** 2) * 0.5, hexc("#fff2c0"))
    inked(img, halo, ramp((x + 20.0) / 40.0, [(0.0, "#fffbe8"), (1.0, "#e9c46a")]), ink=1.1)
    for k in range(5):
        a = math.pi * (1.15 + 0.175 * k)
        ox, oy = math.cos(a), math.sin(a)
        paint(img, cov(seg_sd(x, y, ox * 23.0, oy * 9.0 - 13.0, ox * 30.0, oy * 13.0 - 13.0, 1.6), 1.0) * 0.85, hexc("#fff2c0"))


def emblem_bibliothecaire(img, x, y):
    """Le Bibliothécaire: his lantern, lit."""
    paint(img, np.exp(-(np.hypot(x, y - 2.0) / 16.0) ** 2) * 0.55, hexc("#ffe6a0"))
    inked(img, ring_sd(np.hypot(x, y + 22.0), 4.2, 2.0), hexc("#c9a24a"), ink=1.0)
    inked(img, convex_sd(x, y, [(-8.0, -17.0), (8.0, -17.0), (12.0, -11.0), (-12.0, -11.0)]), brass_diag(x, y + 14.0, 12.0))
    body = rrect_sd(x, y - 2.0, 10.0, 12.5, 2.5)
    inked(img, body, ramp((y + 10.0) / 24.0, [(0.0, "#fff8e0"), (1.0, "#ffcf70")]))
    flame = (np.hypot(x / 3.6, (y - 3.0) / 6.5) - 1.0) * 3.6
    paint(img, cov(flame, 1.0), hexc("#ff9a3d"))
    paint(img, cov((np.hypot(x / 1.8, (y - 4.5) / 3.5) - 1.0) * 1.8, 1.0), hexc("#ffffff"))
    for xx in (-10.0, 0.0, 10.0):
        paint(img, cov(np.maximum(np.abs(x - xx) - (1.2 if xx else 0.6), np.abs(y - 2.0) - 12.5), 1.0), hexc("#8a6a2a"))
    inked(img, rrect_sd(x, y - 14.0, 12.5, 2.6, 1.0), brass_diag(x, y - 14.0, 12.5))


def emblem_sentinelle(img, x, y):
    """La Sentinelle: the hands of the central dial."""
    r = np.hypot(x, y)
    inked(img, ring_sd(r, 25.0, 2.6), hexc(CREAM), ink=1.0)
    for k in range(12):
        a = k / 12.0 * TAU
        l0 = 19.5 if k % 3 == 0 else 21.5
        paint(img, cov(seg_sd(x, y, math.sin(a) * l0, -math.cos(a) * l0, math.sin(a) * 23.0, -math.cos(a) * 23.0, 1.6 if k % 3 == 0 else 1.0), 1.0),
              hexc(CREAM))
    gold = ramp((x + y + 30.0) / 60.0, [(0.0, "#fff3c8"), (1.0, "#c9a24a")])
    inked(img, np.minimum(seg_sd(x, y, 0.0, 3.0, 0.0, -15.0, 4.6), convex_sd(x, y, [(-3.6, -14.0), (0.0, -20.0), (3.6, -14.0)])), gold, ink=1.2)
    inked(img, seg_sd(x, y, -2.0, 0.9, 19.0, 8.5, 3.0), gold, ink=1.2)
    inked(img, r - 3.4, hexc("#e9c46a"), ink=1.0)
    paint(img, cov(np.hypot(x + 0.8, y + 0.8) - 1.0, 1.0) * 0.8, WHITE)


def emblem_innomme(img, x, y):
    """L'Innommé pushed back, « La Septième Aiguille »: the lights of the six worlds at their hours, one long hand of light
    over a broken halo, the night of the dark behind the worlds."""
    r = np.hypot(x, y)
    paint(img, np.exp(-(r / 20.0) ** 2) * 0.35, hexc(VIOLET))
    halo = np.maximum(ring_sd(r, 13.0, 2.2), np.maximum(-wedge_sd(x, y, 0.5, 0.5), -wedge_sd(x, y, 3.6, 0.4)))  # broken twice
    paint(img, cov(halo, 1.0) * 0.9, hexc("#e6dcff"))
    for k, name in enumerate(["sentinelle", "jardinier", "colosse", "forgeron", "pelerin", "bibliothecaire"]):
        a = (k * 2) / 12.0 * TAU  # 12, 2, 4, 6, 8, 10 o'clock
        px, py = math.sin(a) * 28.0, -math.cos(a) * 28.0
        paint(img, np.exp(-(np.hypot(x - px, y - py) / 6.0) ** 2) * 0.6, hexc(WORLD_COLOURS[name]))
        inked(img, np.hypot(x - px, y - py) - 3.4, hexc(WORLD_COLOURS[name]), ink=1.0)
    hx, hy = rot(x, y, TAU / 12.0)  # the seventh hand, at one o'clock: between the Cadran's hour and the Serre's
    hand = np.minimum(seg_sd(hx, hy, 0.0, 8.0, 0.0, -24.0, 3.2), convex_sd(hx, hy, [(-3.4, -23.0), (0.0, -33.0), (3.4, -23.0)]))
    inked(img, hand, ramp((-hy + 8.0) / 42.0, [(0.0, "#e6dcff"), (1.0, "#ffffff")]), ink=1.2)
    inked(img, r - 3.6, hexc(VIOLET), ink=1.0)
    paint(img, cov(r - 1.4, 1.0), WHITE)


EMBLEMS = {"jardinier": emblem_jardinier, "colosse": emblem_colosse, "forgeron": emblem_forgeron, "pelerin": emblem_pelerin,
           "bibliothecaire": emblem_bibliothecaire, "sentinelle": emblem_sentinelle, "innomme": emblem_innomme}


def badge(name):
    if name == "innomme":
        img, x, y, _ = medal("#2c2e5a", NIGHT, night=True)
    else:
        top, bottom = badge_face(name)
        img, x, y, _ = medal(to_hex(top), to_hex(bottom))
    EMBLEMS[name](img, x, y)
    return to_u8(img)


def bell(img, x, y, swing, glow=0.0):
    """The carillon's brass bell hung at (0, -26), turned by `swing` (radians), its mouth lit by `glow`."""
    bx, by = rot(x, y + 26.0, swing)
    by = by - 26.0
    inked(img, ring_sd(np.hypot(bx, by + 27.0), 3.6, 1.8), hexc("#c9a24a"), ink=1.0)
    body = np.minimum((np.hypot(bx, by + 10.0) - 11.0), convex_sd(bx, by, [(-11.0, -10.0), (11.0, -10.0), (16.0, 8.0), (-16.0, 8.0)]))
    inked(img, body, ramp((bx + by + 30.0) / 50.0, BRASS_STOPS))
    inked(img, rrect_sd(bx, by - 9.5, 17.5, 2.6, 1.2), brass_diag(bx, by - 9.5, 17.5))
    paint(img, cov(seg_sd(bx, by, -6.0, -17.0, -10.0, 4.0, 1.6), 1.0) * 0.6, WHITE)
    inked(img, np.hypot(bx, by - 14.0) - 3.0, hexc("#6b4a1e"), ink=1.0)
    if glow > 0.0:
        paint(img, np.exp(-(np.hypot(bx, by - 12.0) / 10.0) ** 2) * glow, hexc("#fff2c0"))


def carillon(k):
    """Frame k of the « Carillon des six mondes »: 0-5 the bell swinging and ringing, 6-11 the dial opening."""
    x, y = medal_frame()
    r = np.hypot(x, y)
    img = blank(M, M)
    if k < 6:
        swing = [0.0, 0.32, 0.18, -0.3, -0.12, 0.22][k]
        if k > 0:  # the sound: rings out of its mouth
            for j, rr in enumerate((12.0 + 3.5 * k, 20.0 + 3.5 * k)):  # within the frame (the farthest 39.5 px from its centre)
                paint(img, cov(ring_sd(np.hypot(x, y - 2.0), rr, 1.8), 1.0) * (0.75 - 0.25 * j) * np.clip((y + 4.0) / 20.0, 0.0, 1.0), hexc("#fff2c0"))
        bell(img, x, y, swing, 0.0 if k == 0 else 0.5)
        return to_u8(img)
    t = (k - 6) / 6.0
    a_all = (1.0 - t) ** 0.6
    paint(img, cov(ring_sd(r, 8.0 + 34.0 * t, 3.0 * (1.0 - t) + 1.0), 1.0) * a_all, hexc("#ffd27a"))
    paint(img, cov(ring_sd(r, 4.0 + 22.0 * t, 1.6), 1.0) * a_all, hexc(VIOLET))
    if k < 8:
        paint(img, cov(r - (12.0 - 4.0 * (k - 6)), 1.0), hexc("#fff8e0"))
    for j in range(12):  # the sheaf of golden hands
        a = j / 12.0 * TAU + 0.13
        d0, d1 = 6.0 + 26.0 * t, 16.0 + 30.0 * t
        ax, ay = math.sin(a), -math.cos(a)
        hand = np.minimum(seg_sd(x, y, ax * d0, ay * d0, ax * d1, ay * d1, 2.4),
                          convex_sd(*rot(x - ax * d1, y - ay * d1, a), [(-2.6, 1.0), (0.0, -5.0), (2.6, 1.0)]))
        paint(img, cov(hand, 1.0) * a_all, hexc("#ffe08a"))
    return to_u8(img)


def reward_sheets():
    """[(name, folder, frame w, frame h, pivot, [(clip, frames, kw)], columns)]: the rewards' medals and effect."""
    medals = [(n, [badge(n)], {"fps": 1}) for n in BADGES]
    bells = [("burst", [carillon(k) for k in range(12)],
              {"durations": [0.14, 0.14, 0.14, 0.14, 0.14, 0.14, 0.1, 0.12, 0.14, 0.16, 0.2, 0.3], "loop": False})]
    return [("horloger_badges", "ui/raids/dome", M, M, [M // 2, M // 2], medals, len(BADGES)),
            ("horloger_carillon", "sprites/fx", M, M, [M // 2, M // 2], bells, 12)]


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
        _CACHE["r"] = [(name, folder, fw, fh, pivot, kit.pack(clips, fw, fh, columns)) for name, folder, fw, fh, pivot, clips, columns in reward_sheets()]
    return _CACHE["s"], _CACHE["t"]


def outputs():
    out = []
    sheets_, textures = packed()
    for name, fw, fh, pivot, (img, meta) in sheets_:
        out += kit.sheet_entry(name, img, meta, fw, fh, pivot, folder=FOLDER)
    for name, img in textures:
        out.append(("%s/%s.png" % (FOLDER, name), kit.png(img)))
    for name, folder, fw, fh, pivot, (img, meta) in _CACHE["r"]:  # the raid's rewards
        out += kit.sheet_entry(name, img, meta, fw, fh, pivot, folder=folder)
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
    rtitles = {"horloger_badges": "Badges (96x96) : Jardinier, Colosse, Forgeron, Pèlerin, Bibliothécaire, Sentinelle, Innommé",
               "horloger_carillon": "Carillon des six mondes (96x96, 12 images) : la cloche, puis le cadran qui s'ouvre"}
    for name, folder, fw, fh, pivot, (img, meta) in _CACHE["r"]:
        im = Image.fromarray(img, "RGBA")
        parts.append((rtitles[name], im.resize((im.width * 2, im.height * 2), Image.NEAREST) if im.width <= 800 else im))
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
    elif len(sys.argv) > 3 and sys.argv[1] == "--faille":
        k = int(sys.argv[2])
        img, _ = kit.pack([("faille", [faille(f, k) for f in range(FAILLE_FRAMES)], {"fps": 8})], FW * k, FH * k, FAILLE_FRAMES)
        out = os.path.join(sys.argv[3], FOLDER, "horloger_dome_faille.png")
        os.makedirs(os.path.dirname(out), exist_ok=True)
        with open(out, "wb") as fh:
            fh.write(kit.png(img))
        print(out)
    else:
        kit.build(outputs)
        for rel, data in outputs():
            print(rel, len(data))
