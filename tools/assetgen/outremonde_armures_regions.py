#!/usr/bin/env python3
"""L'Outremonde, 2.244 « Les armures des régions » : the plates of the eleven armours that follow the Ramure and the
Rancune, all drawn here, animated, with no randomness — sprites/objects/outremonde_armure_<id>.png + .json, the same
frames as the first two (tools/assetgen/outremonde_armures.py, whose manner, reduction and command line are used):

* flotte_g0..7 (16 x 16), brise_g0..5 (24 x 24), flotte_p0..7 (8 x 8), brise_p0..5 (12 x 12): the plate floating
  around Nova, and shattering (read backwards when it comes back): Nova wearing the armour, in every form;
* effet0..7: what the armour leaves in the world when a plate breaks (game/outremonde/VifDessin.cpp), its own size:

  eclaircie  32 x 96, once   the bolt that strikes the creature that hit her
  veilleuse  96 x 96, once   a white light of rays, the room dazzled
  croute     32 x 32, loop   the sand that holds a creature, at its feet
  tison      48 x 16, loop   the pool of burning metal at Nova's feet
  chaudronne 64 x 64, loop   the steam that hides her
  conque    160 x 160, once  the ring of the water's song (its reach: 5 tiles)
  ressort    48 x 48, once   the spring let go, its sparks
  corolle    12 x 12, loop   a petal flying to a creature
  halo       24 x 24, loop   the glow of the shards turning around her
  proue      48 x 48, once   the splinters where her reflection stays
  facette    48 x 48, loop   the facets turning around her while the shots go back
  unisson    48 x 48, once   two rings braided

Each is told apart by outline and emblem: a cloud with its bolt, a crust in strata, an ingot cracked with embers, a
riveted kettle lid, a scallop shell, a gear and its spring, a flower, a crescent, a carved prow, a cut crystal, a heart
of two halves, a lantern. The icons of the pause's panel are their plates in large (tools/assetgen/outremonde_vif.py, rows 5..15).

    python3 tools/assetgen/outremonde_armures_regions.py                      the sheets of the game
        --check               compare pixels and frames with the files, write nothing, exit 1 on a difference
        --scale 4 --out DIR   ONLY the images, 4 times finer (or 2), under DIR (same tree as assets/)
"""
import math
import sys

from PIL import Image

import outremonde_armures as A
from outremonde_armures import TAU, WHITE, Art, curve, deliver, options, reduced, tone, turned

# The ramps of each armour: its body, its emblem (dark to light).
CLOUD = ((70, 84, 120), (122, 140, 182), (180, 196, 230), (226, 236, 252), (250, 252, 255))
BOLT = ((150, 102, 20), (222, 168, 40), (255, 214, 84), (255, 240, 160), (255, 252, 226))
SAND = ((104, 66, 38), (160, 112, 64), (206, 160, 98), (236, 204, 146), (252, 236, 200))
GLASS = ((24, 86, 92), (40, 140, 146), (90, 200, 196), (170, 238, 226), (230, 255, 248))
IRON = ((30, 24, 30), (62, 50, 56), (102, 86, 86), (150, 132, 124), (206, 192, 178))
EMBER = ((120, 24, 10), (208, 64, 18), (255, 128, 48), (255, 196, 96), (255, 244, 196))
COPPER = ((70, 36, 26), (128, 70, 44), (184, 112, 70), (222, 166, 112), (246, 214, 172))
STEAM = ((96, 110, 122), (140, 156, 168), (186, 200, 208), (222, 232, 236), (248, 252, 252))
SHELL = ((112, 64, 76), (182, 114, 120), (230, 170, 162), (248, 214, 196), (255, 242, 230))
SEA = ((12, 60, 86), (24, 108, 140), (60, 168, 196), (130, 216, 232), (210, 248, 252))
BRASS = ((86, 58, 18), (150, 108, 34), (206, 160, 62), (240, 206, 110), (255, 240, 190))
STEEL = ((40, 46, 62), (76, 84, 104), (126, 136, 160), (186, 196, 216), (236, 242, 252))
PETAL = ((122, 30, 80), (196, 66, 130), (246, 120, 176), (255, 182, 214), (255, 232, 244))
STEM = ((22, 70, 40), (40, 118, 60), (82, 176, 86), (150, 222, 128), (220, 252, 196))
MOON = ((92, 88, 76), (148, 142, 122), (198, 194, 172), (232, 228, 208), (252, 250, 238))
NIGHT = ((18, 22, 58), (36, 44, 100), (68, 82, 156), (120, 142, 210), (190, 208, 250))
OAK = ((60, 36, 22), (106, 66, 38), (156, 102, 60), (204, 152, 100), (240, 206, 160))
SAIL = ((90, 84, 70), (150, 142, 118), (206, 198, 170), (236, 230, 206), (252, 250, 238))
GEM = ((40, 22, 92), (82, 48, 168), (140, 104, 236), (196, 170, 255), (240, 230, 255))
WARM = ((150, 90, 20), (230, 150, 40), (255, 204, 90), (255, 236, 160), (255, 252, 230))
FLESH = ((110, 20, 46), (186, 46, 76), (240, 98, 120), (255, 160, 172), (255, 226, 228))
GOLD = ((112, 74, 14), (184, 132, 30), (236, 190, 64), (255, 226, 128), (255, 248, 210))


def circle(n=32, rx=0.86, ry=None, bumps=None):
    ry = rx if ry is None else ry
    out = []
    for i in range(n):
        a = TAU * i / n
        k = 1.0 + (bumps(a) if bumps else 0.0)
        out.append((math.cos(a) * rx * k, math.sin(a) * ry * k))
    return out


# The outlines, in a frame of +-1 (y down).
OUTLINES = {
    "eclaircie": circle(36, 0.9, 0.7, lambda a: 0.16 * max(0.0, -math.sin(a)) * abs(math.cos(3 * a))),
    "croute": [(0.0, -0.96), (0.78, -0.58), (0.86, 0.3), (0.4, 0.9), (-0.4, 0.9), (-0.86, 0.3), (-0.78, -0.58)],
    "tison": [(-0.62, -0.62), (0.62, -0.62), (0.92, 0.62), (-0.92, 0.62)],
    "chaudronne": circle(36, 0.9),
    "conque": [(0.0, 0.92)] + [(math.cos(math.pi + math.pi * i / 12) * 0.95, math.sin(math.pi + math.pi * i / 12) * 0.92 + 0.12) for i in range(13)],
    "ressort": circle(48, 0.8, bumps=lambda a: 0.16 if math.cos(8 * a) > 0.25 else 0.0),
    "corolle": circle(40, 0.66, bumps=lambda a: 0.42 * max(0.0, math.cos(5 * (a + math.pi / 2))) ** 0.6),
    "halo": circle(36, 0.9),
    "proue": [(0.0, -1.0), (0.74, -0.6), (0.7, 0.16), (0.0, 1.0), (-0.7, 0.16), (-0.74, -0.6)],
    "facette": [(0.0, -1.04), (0.52, -0.5), (0.62, 0.22), (0.0, 1.04), (-0.62, 0.22), (-0.52, -0.5)],
    "unisson": [(0.0, -0.44), (0.3, -0.86), (0.78, -0.76), (0.94, -0.26), (0.62, 0.34), (0.0, 0.94), (-0.62, 0.34), (-0.94, -0.26),
                (-0.78, -0.76), (-0.3, -0.86)],
    "veilleuse": [(-0.34, -0.9), (0.34, -0.9), (0.62, -0.6), (0.62, 0.6), (0.36, 0.92), (-0.36, 0.92), (-0.62, 0.6), (-0.62, -0.6)],
}
RAMPS = {"eclaircie": (CLOUD, BOLT), "croute": (SAND, GLASS), "tison": (IRON, EMBER), "chaudronne": (COPPER, STEAM),
         "conque": (SHELL, SEA), "ressort": (BRASS, STEEL), "corolle": (PETAL, STEM), "halo": (NIGHT, MOON),
         "proue": (OAK, SAIL), "facette": (GEM, GEM), "unisson": (FLESH, GOLD), "veilleuse": (STEEL, WARM)}
KINDS = tuple(OUTLINES)


def body(art, r, yaw, ramp, outline, fine):
    """The plate's body: a facet an edge, each with its light (from the upper left), its rim of light where caught."""
    turn = turned(yaw, r)
    at = lambda pts, back=0.0: [turn((x * r, y * r), back) for x, y in pts]
    art.poly(at(outline, r * 0.22), ramp[0])
    n, mid = len(outline), (0.0, -0.04)
    for i in range(n):
        a, b = outline[i], outline[(i + 1) % n]
        nx, ny = b[1] - a[1], a[0] - b[0]
        ln = math.hypot(nx, ny) or 1.0
        light = (-0.55 * nx - 0.8 * ny) / ln
        v = 0.5 + 0.26 * light + 0.16 * math.sin(yaw) * nx / ln
        art.poly(at([a, b, mid]), tone(ramp, v))
        if light > 0.2 or fine:
            k = 0.86 if not fine else 0.92
            art.poly(at([a, b, (b[0] * k, b[1] * k), (a[0] * k, a[1] * k)]), tone(ramp, v + 0.26))
    return at


def emblem(kind, art, at, r, beat, small, fine):
    """What tells the armour apart, over its body (`beat` 0..1: what pulses)."""
    b, e = RAMPS[kind]
    w = (0.12 if small else 0.08) * r
    if kind == "eclaircie":
        bolt = [(0.12, -0.62), (-0.22, 0.04), (0.04, 0.04), (-0.12, 0.64), (0.3, -0.12), (0.04, -0.12), (0.22, -0.62)]
        art.poly(at([(x * 1.1, y * 1.1) for x, y in bolt]), e[0])
        art.poly(at(bolt), e[2 + (beat > 0.6)])
        if fine:
            art.poly(at([(x * 0.6, y * 0.6 - 0.04) for x, y in bolt]), e[4])
    elif kind == "croute":
        for k, y in enumerate((-0.42, -0.06, 0.32) if not small else (-0.3, 0.2)):
            art.limb(at([(-0.66, y), (-0.3, y - 0.08), (0.1, y + 0.04), (0.66, y - 0.06)]), w * 1.4, w, b[1 + k % 2])
        art.disc(*at([(0.0, 0.08)])[0], (0.2 if small else 0.16) * r, e[2])
        art.disc(*at([(-0.05, 0.03)])[0], (0.09 if small else 0.07) * r, e[4])
    elif kind == "tison":
        for pts in ([(0.0, 0.0), (-0.36, -0.4), (-0.5, -0.56)], [(0.0, 0.0), (0.42, 0.18), (0.66, 0.5)], [(0.0, 0.0), (-0.2, 0.44)]):
            art.limb(at(pts), w * (2.2 if small else 1.6), w * 0.6, e[1 + (beat > 0.5)])
        art.disc(*at([(0.0, 0.0)])[0], (0.22 + 0.08 * beat) * r, e[2])
        art.disc(*at([(-0.04, -0.04)])[0], (0.1 + 0.05 * beat) * r, e[4 if beat > 0.5 else 3])
    elif kind == "chaudronne":
        if not small:
            for i in range(8):
                a = TAU * i / 8 + 0.2
                art.disc(*at([(math.cos(a) * 0.66, math.sin(a) * 0.66)])[0], 0.07 * r, b[3])
        art.disc(*at([(0.0, 0.0)])[0], 0.34 * r, b[1])
        art.disc(*at([(0.0, 0.0)])[0], 0.24 * r, e[1 + (beat > 0.5)])
        art.limb(at([(-0.12, -0.1), (0.0, -0.32), (0.16, -0.18), (0.08, -0.52)]), w * 1.2, w * 0.5, e[4])
    elif kind == "conque":
        for i in range(-3, 4) if not small else (-2, 0, 2):
            a = math.pi / 2 + i * 0.32
            art.limb(at([(0.0, 0.78), (math.cos(a) * -0.8, 0.78 - math.sin(a) * 1.25)]), w * 0.9, w * 0.5, b[1])
        sp = [(0.0 + 0.36 * (1 - t) * math.cos(t * 9.0), 0.2 + 0.36 * (1 - t) * math.sin(t * 9.0)) for t in [k / 14 for k in range(15)]]
        art.limb(at(sp), w * 1.6, w * 0.6, e[2 + (beat > 0.6)])
    elif kind == "ressort":
        art.disc(*at([(0.0, 0.0)])[0], 0.5 * r, b[1])
        zig = [(-0.26 if k % 2 else 0.26, -0.46 + 0.92 * k / 6) for k in range(7)]
        art.limb(at(zig), w * 1.8, w * 1.8, e[1])
        art.limb(at([(x, y - 0.03) for x, y in zig]), w, w, e[3 + (beat > 0.6)])
    elif kind == "corolle":
        art.disc(*at([(0.0, 0.0)])[0], 0.3 * r, STEM[1])
        art.disc(*at([(0.0, 0.0)])[0], 0.2 * r, BOLT[2 + (beat > 0.5)])
        if not small:
            for i in range(5):
                a = TAU * i / 5 - math.pi / 2
                art.limb(at([(math.cos(a) * 0.3, math.sin(a) * 0.3), (math.cos(a) * 0.74, math.sin(a) * 0.74)]), w, w * 0.4, b[3])
    elif kind == "halo":
        art.disc(*at([(0.0, 0.0)])[0], 0.62 * r, e[2])
        art.disc(*at([(-0.06, -0.06)])[0], 0.5 * r, e[3 + (beat > 0.6)])
        art.disc(*at([(0.26, -0.14)])[0], 0.5 * r, b[1])  # the dark that makes the crescent
        if not small:
            for x, y in ((0.36, 0.26), (0.5, -0.36), (0.14, 0.5)):
                art.poly(at([(x - 0.08, y), (x, y - 0.08), (x + 0.08, y), (x, y + 0.08)]), e[4])
    elif kind == "proue":
        art.poly(at([(0.0, -0.7), (0.34, -0.2), (0.0, 0.64), (-0.34, -0.2)]), b[1])
        art.poly(at([(0.0, -0.6), (0.24, -0.18), (0.0, 0.5)]), b[3])
        art.limb(at([(-0.6, 0.02), (0.0, 0.14), (0.6, 0.02)]), w * 2.0, w * 2.0, e[1 + (beat > 0.6)])
        art.limb(at([(-0.6, -0.01), (0.0, 0.11), (0.6, -0.01)]), w, w, e[3])
    elif kind == "facette":
        n = len(OUTLINES["facette"])
        for i in range(n):
            x, y = OUTLINES["facette"][i]
            art.limb(at([(0.0, -0.04), (x * 0.86, y * 0.86)]), w * 0.8, w * 0.4, e[4] if i % 2 else e[1])
        art.poly(at([(0.0, -0.36), (0.18, -0.04), (0.0, 0.3), (-0.18, -0.04)]), e[3 + (beat > 0.6)])
    elif kind == "veilleuse":
        art.poly(at([(-0.4, -0.56), (0.4, -0.56), (0.4, 0.6), (-0.4, 0.6)]), e[1])
        flame = [(0.0, -0.46), (0.22, 0.0), (0.16, 0.36), (0.0, 0.46), (-0.16, 0.36), (-0.22, 0.0)]
        art.poly(at([(x * (0.9 + 0.2 * beat), y * (0.9 + 0.2 * beat) + 0.06) for x, y in flame]), e[3])
        art.poly(at([(x * 0.5, y * 0.5 + 0.16) for x, y in flame]), e[4])
        art.limb(at([(-0.3, -0.92), (0.0, -1.14), (0.3, -0.92)]), w, w, b[3])
    elif kind == "unisson":
        art.poly(at([(0.0, -0.44), (-0.3, -0.86), (-0.78, -0.76), (-0.94, -0.26), (-0.62, 0.34), (0.0, 0.94)]), b[2], art.mask())
        art.limb(at([(0.0, -0.44), (0.08, -0.1), (-0.06, 0.3), (0.0, 0.9)]), w * 1.6, w, e[2 + (beat > 0.5)])
        art.disc(*at([(0.0, 0.0)])[0], 0.12 * r * (0.9 + 0.3 * beat), e[4])


def draw_region(kind, art, r, yaw=0.0, beat=0.5, small=False, fine=False):
    at = body(art, r, yaw, RAMPS[kind][0], OUTLINES[kind], fine)
    emblem(kind, art, at, r, beat, small, fine)


# The first two keep their own drawing; these come through the same plate() and shattered() of outremonde_armures.
_draw = A.draw


def draw(kind, art, r, yaw=0.0, beat=0.5, small=False, fine=False):
    return draw_region(kind, art, r, yaw, beat, small, fine) if kind in OUTLINES else _draw(kind, art, r, yaw, beat, small, fine)


A.draw = draw
for k in KINDS:
    A.RAMPS[k] = RAMPS[k]
    A.CUTS[k] = [((0.0, -0.6), (0.2, -1.0), 0.6), ((0.6, -0.3), (1.0, -0.45), 0.9), ((0.55, 0.35), (0.95, 0.45), -0.8),
                 ((0.0, 0.7), (0.1, 0.85), 0.7), ((-0.55, 0.35), (-0.95, 0.5), 0.9), ((-0.6, -0.3), (-1.0, -0.4), -0.7),
                 ((0.0, 0.0), (-0.12, -0.1), 0.4)]
    A.SMALL_CUTS[k] = [((0.3, -0.5), (0.55, -0.9), 0.4), ((-0.6, -0.1), (-1.0, -0.1), -0.5), ((0.4, 0.5), (0.7, 0.8), 0.5)]


# ------------------------------------------------------------------------------------------------------- the effects
EFFETS = {"eclaircie": (32, 96), "veilleuse": (96, 96), "croute": (32, 32), "tison": (48, 16), "chaudronne": (64, 64), "conque": (160, 160),
          "ressort": (48, 48), "corolle": (12, 12), "halo": (24, 24), "proue": (48, 48), "facette": (48, 48), "unisson": (48, 48)}
LOOP = ("croute", "tison", "chaudronne", "corolle", "halo", "facette")  # the others are played once


def ray(art, a, r0, r1, w, col):
    art.limb([(math.cos(a) * r0, math.sin(a) * r0), (math.cos(a) * r1, math.sin(a) * r1)], w, w * 0.25, col)


def soft(art, ramps, scale, fade=1.0, levels=4):
    img = reduced(art, ramps, scale, rim=None, levels=levels)
    if fade < 1.0:
        img.putalpha(img.getchannel("A").point(lambda v: int(v * fade)))
    return img


def effet(kind, i, scale):
    w, h = EFFETS[kind]
    t = i / 8
    once = (i + 0.6) / 7.6  # 0..1 for the effects played once
    fade = 1.0 if i < 4 else (1.0, 0.75, 0.5, 0.25)[i - 4]
    art = Art(w, h)
    b, e = RAMPS[kind]
    if kind == "eclaircie":  # a bolt from above to the creature (at the bottom), then its glow fading
        pts = [(0, -46), (5, -30), (-4, -18), (6, -4), (-3, 10), (4, 24), (0, 40)]
        if i < 5:
            reach = min(len(pts), 2 + i * 2)
            art.limb(pts[:reach], 6.0, 3.0, CLOUD[2] + (int(230 * fade),))
            art.limb(pts[:reach], 2.6, 1.4, WHITE + (int(250 * fade),))
        art.disc(0, 40, 4 + 6 * once, BOLT[3] + (int(220 * (1 - once) + 30),), 2 + 2 * once)
        return soft(art, (CLOUD, BOLT), scale)
    if kind == "veilleuse":
        grow = 1 - (1 - once) ** 2
        for k in range(12):
            ray(art, TAU * k / 12 + 0.1, 4 + 10 * grow, 10 + 36 * grow * (1.0 if k % 2 else 0.7), 3.6 - 1.6 * grow, (WHITE if k % 2 else WARM[3]) + (int(240 * fade),))
        art.disc(0, 0, 12 * (1 - grow) + 3, WHITE + (int(250 * fade),))
        art.disc(0, 0, 8 * (1 - grow) + 2, WARM[3] + (int(250 * fade),))
        return soft(art, (WARM,), scale)
    if kind == "croute":
        art.disc(0, 9, 13, SAND[1] + (220,), 4)
        art.disc(0, 8, 11, SAND[2] + (230,), 3)
        for k in range(7):
            a = TAU * (k / 7 + t)
            x, y = math.cos(a) * 11, 6 + math.sin(a) * 3
            art.disc(x, y - 2 * math.sin(TAU * (t + k / 7)) - 2, 1.4, SAND[3 + (k % 2)])
        return soft(art, (SAND,), scale)
    if kind == "tison":
        wob = lambda x: 1.2 * math.sin(TAU * (t + x / 18))
        top = [(x, -2 + wob(x)) for x in range(-22, 23, 2)]
        art.poly(top + [(22, 6), (-22, 6)], EMBER[1])
        art.poly([(x, y + 1.6) for x, y in top[2:-2]] + [(18, 5), (-18, 5)], EMBER[2])
        for k in range(3):
            u = (t + k / 3) % 1
            x = -14 + 14 * k
            art.disc(x, -2 - 6 * u, 2.2 * (1 - u) + 0.6, EMBER[3 + (u < 0.5)])
        return soft(art, (EMBER, IRON), scale, levels=1)
    if kind == "chaudronne":
        for k in range(9):
            a = TAU * (k / 9 + t / 3)
            d = 14 + 6 * math.sin(TAU * (t + k / 9))
            art.disc(math.cos(a) * d, math.sin(a) * d * 0.8, 10 + 2 * (k % 3), STEAM[1 + k % 3] + (150,))
        art.disc(0, 0, 14, STEAM[3] + (110,))
        return soft(art, (STEAM,), scale)
    if kind == "conque":
        R = 8 + 72 * (1 - (1 - once) ** 2)
        for k in range(3):
            rr = R - k * 7
            if rr > 2:
                pts = [(math.cos(TAU * j / 60) * rr, math.sin(TAU * j / 60) * rr) for j in range(61)]
                art.limb(pts, 3.2 - k, 3.2 - k, SEA[3 - k] + (int(230 * fade),))
        for k in range(10):
            a = TAU * k / 10 + 0.3
            art.disc(math.cos(a) * (R + 4), math.sin(a) * (R + 4), 1.8, SEA[4] + (int(230 * fade),))
        return soft(art, (SEA,), scale)
    if kind == "ressort":
        g = 1 - (1 - once) ** 2
        coil = [(math.sin(j * 1.4) * 6, 8 - j * (1.6 + 2.4 * g)) for j in range(11)]
        art.limb(curve(coil, 6), 2.4, 2.4, BRASS[3] + (int(255 * fade),))
        for k in range(8):
            ray(art, TAU * k / 8, 6 + 10 * g, 10 + 12 * g, 2.0, (STEEL[4] if k % 2 else BRASS[4]) + (int(240 * fade),))
        return soft(art, (BRASS, STEEL), scale)
    if kind == "corolle":
        a = TAU * t
        c, s = math.cos(a), math.sin(a)
        pts = [(c * x - s * y, s * x + c * y) for x, y in ((-4.6, 0), (-1.5, -2.4), (2.5, -1.8), (4.6, 0), (2.5, 1.8), (-1.5, 2.4))]
        art.poly(pts, PETAL[2])
        art.poly(pts[:4], PETAL[3])
        return reduced(art, (PETAL,), scale)
    if kind == "halo":
        for k in range(6):
            a = -TAU * (k / 6) * 0.5 + TAU * t
            art.disc(math.cos(a) * 3, math.sin(a) * 3, 7 - k, MOON[4 - k % 3] + (int(150 - 20 * k),))
        return soft(art, (MOON,), scale)
    if kind == "proue":
        g = 1 - (1 - once) ** 2
        for k in range(9):
            a = TAU * k / 9 + 0.4
            d = 4 + 16 * g
            x, y = math.cos(a) * d, math.sin(a) * d + 6 * g * g
            art.limb([(x - math.cos(a + 1) * 2.4, y - math.sin(a + 1) * 2.4), (x + math.cos(a + 1) * 2.4, y + math.sin(a + 1) * 2.4)], 2.0, 1.0,
                     OAK[2 + k % 3] + (int(255 * fade),))
        ring = [(math.cos(TAU * j / 40) * (8 + 12 * g), math.sin(TAU * j / 40) * (10 + 12 * g)) for j in range(41)]
        art.limb(ring, 1.6, 1.6, SAIL[3] + (int(200 * fade),))
        return soft(art, (OAK, SAIL), scale)
    if kind == "facette":
        for k in range(5):
            a = TAU * (k / 5 + t / 2)
            x, y = math.cos(a) * 18, math.sin(a) * 12
            q = 3.4 if k % 2 else 2.6
            art.poly([(x, y - q * 1.5), (x + q, y), (x, y + q * 1.5), (x - q, y)], GEM[2] + (220,))
            art.poly([(x, y - q * 1.5), (x + q, y), (x, y)], GEM[4] + (230,))
        return soft(art, (GEM,), scale)
    # unisson: two rings braided, opening
    g = 1 - (1 - once) ** 2
    for k, ramp in ((0, FLESH), (1, GOLD)):
        rr = 6 + 14 * g
        pts = [(math.cos(TAU * j / 48) * rr + (2.5 if k else -2.5) * math.cos(TAU * j / 12), math.sin(TAU * j / 48) * rr) for j in range(49)]
        art.limb(pts, 2.6, 2.6, ramp[3] + (int(240 * fade),))
    return soft(art, (FLESH, GOLD), scale)


# --------------------------------------------------------------------------------------------------------- the sheets
def frames(kind):
    return ([("flotte_g%d" % i, (16, 16)) for i in range(A.FLOTTE)] + [("brise_g%d" % i, (24, 24)) for i in range(A.BRISE)]
            + [("flotte_p%d" % i, (8, 8)) for i in range(A.FLOTTE)] + [("brise_p%d" % i, (12, 12)) for i in range(A.BRISE)]
            + [("effet%d" % i, EFFETS[kind]) for i in range(A.EFFET)])


def image(kind, name, scale):
    if name.startswith("effet"):
        return effet(kind, int(name[-1]), scale)
    return A.image(kind, name, scale)


def build(kind, scale=1):
    wide = max(256, EFFETS[kind][0] * 4)
    x = y = high = 0
    rects = {}
    for name, (fw, fh) in frames(kind):
        if x + fw > wide or name == "effet0":
            x, y, high = 0, y + high, 0
        rects[name] = [x, y, fw, fh]
        x, high = x + fw, max(high, fh)
    out = Image.new("RGBA", (wide * scale, (y + high) * scale), (0, 0, 0, 0))
    for name, (fx, fy, _, _) in rects.items():
        out.paste(image(kind, name, scale), (fx * scale, fy * scale))
    return out, {"texture": "sprites/objects/outremonde_armure_%s.png" % kind, "frames": rects}


def main():
    a = options("Outremonde: the plates of the armours of the regions.")
    same = True
    for kind in KINDS:
        img, data = build(kind, a.scale)
        same = deliver(img, data["texture"], a, data) and same
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
