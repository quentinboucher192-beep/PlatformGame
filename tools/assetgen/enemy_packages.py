#!/usr/bin/env python3
"""2.107: two entities of Pyralis made to be imported (docs/ENEMY_FORMAT.md: the `.cenemy` package, « L'œuf »).

* « mini_rapace » (Mini-rapace): a small fire raptor, a fast diver (32 x 32, pivot [16, 26]): idle, move,
  telegraph (it rears up, wings raised, its eye lit), attack (wings tucked, a dive with a streak of fire), hurt
  (a white flash), death (it breaks into embers, its last frame empty).
* « mini_phenix » (Mini Phénix): the design an administrator brought (a small orange fire bird of Pyralis facing
  right, its two flame wings, its yellow beak, the cream egg with its orange zigzag), drawn again properly
  (40 x 40, pivot [20, 34]): idle and move flap their wings (up, middle, down), telegraph glows and raises them,
  attack throws a burst of fire at its beak, hurt is a white flash, death breaks it into embers down to an empty
  frame; egg (its cracks, from whole to bursting: the game picks the frame by the time left) and rage (its form
  hatched from the egg: brighter, bigger flames, white-gold).

Each package holds exactly enemy.json, animation.json and sprite.png (RGBA 8 bits, exactly frameWidth x the
largest count wide and frameHeight x the rows high). Deterministic: no clock, seeded noise only.

    python3 tools/assetgen/enemy_packages.py                  # writes tests/data/enemies/<id>.cenemy
    python3 tools/assetgen/enemy_packages.py --out DIR        # the same two packages into DIR
    python3 tools/assetgen/enemy_packages.py --check          # 0: the fixtures are this generator's
    python3 tools/assetgen/enemy_packages.py --review x.png   # both sheets enlarged, to look at them

`--check` renders everything twice (the same pixels) and compares the two JSON files byte for byte and the
sheet pixel for pixel with the packages in tests/data/enemies (tests/test_enemy_egg.cpp runs it)."""
import io
import json
import math
import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path[:0] = [os.path.join(HERE, "characters"), HERE]

import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402

import effects as FX  # noqa: E402
import pkg_demo  # noqa: E402
from raster import Mat, TCanvas, put  # noqa: E402
from sheet import Sheet, dumps  # noqa: E402

FIXTURES = os.path.join(REPO, "tests", "data", "enemies")


def C(h, a=255):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)


# The palette of the design (its own outline, a dark plum, not the game's navy).
INK = C("#1c1223")
PLUM = C("#5c1d2c")
RED = C("#be2d26")
EMBER = C("#ff4e14")
ORANGE = C("#ff701c")
GOLD = C("#ffc437")
PALE = C("#ffeb96")
CREAM = C("#fff5e6")
WHITE = C("#ffffff")
FIRE = [CREAM, PALE, GOLD, ORANGE, EMBER]  # embers: hot -> cooling


def mat(name, ramp, th=None, emissive=False, outline=INK):
    return Mat([C(c) for c in ramp], outline=outline, emissive=emissive, thresholds=th, name=name)


def flash(img, amount, keep=(INK, PLUM)):
    """A white flash over the drawing (its outline kept): hurt, the first frame of a death."""
    out = img.copy()
    sel = img[:, :, 3] > 0
    for k in keep:
        sel &= ~np.all(img[:, :, :3] == np.array(k[:3], np.uint8), axis=2)
    out[sel, :3] = np.clip(img[sel, :3].astype(np.float32) * (1 - amount) + 255.0 * amount + 0.5, 0, 255).astype(np.uint8)
    return out


# The ramp of fire, from ash to white heat: heating a pixel moves it up this ramp.
HEAT = [INK, PLUM, RED, EMBER, ORANGE, GOLD, PALE, CREAM, WHITE]


def glow(img, t, keep=(INK, PLUM)):
    """Heats the drawing (its outline kept): every colour climbs the ramp of fire by 1 or 2 steps with `t`
    (0..1), its hues kept fiery, never washed toward pink."""
    out = img.copy()
    steps = 0 if t < 0.15 else 1 if t < 0.7 else 2
    if steps == 0:
        return out
    sel = img[:, :, 3] > 0
    for k in keep:
        sel &= ~np.all(img[:, :, :3] == np.array(k[:3], np.uint8), axis=2)
    ramp = np.array([c[:3] for c in HEAT], np.int32)
    ys, xs = np.nonzero(sel)
    for y, x in zip(ys, xs):
        d = ((ramp - img[y, x, :3].astype(np.int32)) ** 2).sum(axis=1)
        i = min(len(HEAT) - 1, int(np.argmin(d)) + steps)
        out[y, x, :3] = ramp[max(2, i)]
    return out


def embers(img, cx, cy, spread, n, seed, cols=(PALE, GOLD, ORANGE)):
    """A few loose embers around a point (hard pixels, never over the drawing)."""
    rng = np.random.default_rng(seed)
    h, w = img.shape[:2]
    for _ in range(n):
        x = int(round(cx + (rng.random() - 0.5) * 2 * spread))
        y = int(round(cy + (rng.random() - 0.5) * 2 * spread * 0.8))
        if 0 <= x < w and 0 <= y < h and img[y, x, 3] == 0:
            img[y, x] = cols[int(rng.random() * len(cols)) % len(cols)]
    return img


def lick(cv, base, tip, width, m, bend=0.0, inten=None):
    """A flame lick (a feather of fire): a tapered blade from `base` to `tip`, bowed by `bend`."""
    dx, dy = tip[0] - base[0], tip[1] - base[1]
    ln = max(1e-3, math.hypot(dx, dy))
    nx, ny = -dy / ln, dx / ln
    mid = (base[0] + dx * 0.5 + nx * bend, base[1] + dy * 0.5 + ny * bend)
    pts = [(base[0] + nx * width, base[1] + ny * width),
           (mid[0] + nx * width * 0.55, mid[1] + ny * width * 0.55),
           tip,
           (mid[0] - nx * width * 0.55, mid[1] - ny * width * 0.55),
           (base[0] - nx * width, base[1] - ny * width)]
    if inten is None:
        return cv.tpoly(pts, m, shade="grad", base=0.55)
    return cv.tpoly(pts, m, flat=inten)


def dissolve_to_embers(img, t, seed):
    """Death: the drawing breaks into embers that rise (FX.dissolve with the colours of fire)."""
    return FX.dissolve(img, t, seed=seed, colors=FIRE, rise=12, drift=4, top_first=False, edge=0.14, particle_rate=0.5, life=0.6)


def sheet_png(sheet):
    img = Image.fromarray(sheet.image(), "RGBA")
    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=False)
    return buf.getvalue(), img


# =============================================================================================== the Mini Phénix
PW, PH = 40, 40
P_PIVOT = [20, 34]


def phenix_mats(rage):
    if not rage:
        return dict(
            body=mat("mp_body", ["#ffc437", "#ff701c", "#ff4e14", "#be2d26", "#5c1d2c"], th=[0.84, 0.64, 0.42, 0.22]),
            belly=mat("mp_belly", ["#ffeb96", "#ffc437", "#ff701c"], th=[0.66, 0.4]),
            near=mat("mp_near", ["#fff5e6", "#ffeb96", "#ffc437", "#ff701c"], th=[0.8, 0.56, 0.3]),
            far=mat("mp_far", ["#ff701c", "#ff4e14", "#be2d26", "#5c1d2c"], th=[0.78, 0.55, 0.32]),
            flame=mat("mp_flame", ["#fff5e6", "#ffeb96", "#ffc437", "#ff701c"], th=[0.86, 0.64, 0.4], emissive=True),
            beak=mat("mp_beak", ["#ffeb96", "#ffc437", "#be2d26"], th=[0.7, 0.4]),
            talon=mat("mp_talon", ["#be2d26", "#5c1d2c"], th=[0.5]),
            eye=mat("mp_eye", ["#1c1223"], outline=None),
            glint=mat("mp_glint", ["#fff5e6"], emissive=True, outline=None),
        )
    # Its rage: white-gold, its outline a glowing plum, its flames hotter.
    o = PLUM
    return dict(
        body=mat("mr_body", ["#fff5e6", "#ffeb96", "#ffc437", "#ff701c", "#be2d26"], th=[0.84, 0.64, 0.42, 0.22], outline=o),
        belly=mat("mr_belly", ["#ffffff", "#fff5e6", "#ffeb96"], th=[0.66, 0.4], outline=o),
        near=mat("mr_near", ["#ffffff", "#fff5e6", "#ffeb96", "#ffc437"], th=[0.8, 0.58, 0.36], outline=o),
        far=mat("mr_far", ["#ffc437", "#ff701c", "#ff4e14", "#be2d26"], th=[0.78, 0.55, 0.32], outline=o),
        flame=mat("mr_flame", ["#ffffff", "#fff5e6", "#ffeb96", "#ffc437"], th=[0.86, 0.64, 0.4], emissive=True, outline=o),
        beak=mat("mr_beak", ["#ffffff", "#ffeb96", "#ff701c"], th=[0.7, 0.4], outline=o),
        talon=mat("mr_talon", ["#be2d26", "#5c1d2c"], th=[0.5], outline=o),
        eye=mat("mr_eye", ["#be2d26"], outline=None),
        glint=mat("mr_glint", ["#ffffff"], emissive=True, outline=None),
    )


def wing_dir(t):
    """The direction of a wing at `t` (radians from straight up, toward its back: 0 up, pi/2 back, pi down)."""
    return (-math.sin(t), -math.cos(t))


def wing_reach(t):
    """Seen from the side a wing is longest raised or lowered, foreshortened at the middle of its stroke."""
    return 0.55 + 0.45 * abs(math.cos(t))


def phenix_wing(cv, M, S, t, far, flick, rage, spread=1.0):
    """One flame wing from shoulder S at stroke angle `t` (wing_dir): an arm, then five feathers fanned from its
    leading edge toward its back (the trailing edge), their tips burning."""
    m = M["far"] if far else M["near"]
    sc = (0.86 if far else 1.0) * (1.14 if rage else 1.0) * wing_reach(t)
    d = wing_dir(t)
    wr = (S[0] + d[0] * 5.5 * sc, S[1] + d[1] * 5.5 * sc)
    lens = [11.6, 12.0, 11.0, 9.6, 8.0]
    feathers = []
    for i in range(5):
        a = t + (math.pi / 2 - t) * 0.3 * i * spread
        base = (wr[0] + (S[0] - wr[0]) * (i / 5.0), wr[1] + (S[1] - wr[1]) * (i / 5.0))
        ln = (lens[i] + (2.2 if rage else 0.0)) * sc + 0.6 * math.sin(flick + i * 1.9)
        dd = wing_dir(a)
        feathers.append((base, (base[0] + dd[0] * ln, base[1] + dd[1] * ln)))
    # One solid shape: the leading edge, then each feather's tip with a notch between two (a scalloped edge).
    root = (S[0] + 1.2, S[1] + 1.4)
    pts = [S, wr]
    for i, (base, tip) in enumerate(feathers):
        pts.append(tip)
        if i + 1 < len(feathers):
            nxt = feathers[i + 1][1]
            mid = ((tip[0] + nxt[0]) * 0.5, (tip[1] + nxt[1]) * 0.5)
            pts.append((mid[0] + (base[0] - mid[0]) * 0.32, mid[1] + (base[1] - mid[1]) * 0.32))
    pts.append(root)
    cv.part()
    cv.tpoly(pts, m, shade="bevel", base=0.58, bevel=1.4)
    # the feathers' parting lines, and their burning tips
    cv.part(line=False)
    for i in range(1, len(feathers)):
        tip, base = feathers[i][1], feathers[i][0]
        cv.tline((base[0] + (tip[0] - base[0]) * 0.35, base[1] + (tip[1] - base[1]) * 0.35),
                 (base[0] + (tip[0] - base[0]) * 0.8, base[1] + (tip[1] - base[1]) * 0.8), m, inten=0.25, decal=True)
    for i, (base, tip) in enumerate(feathers):
        b2 = (base[0] + (tip[0] - base[0]) * 0.66, base[1] + (tip[1] - base[1]) * 0.66)
        lick(cv, b2, tip, 0.9 * sc, M["flame"], inten=0.42 + 0.12 * (i % 3))
    # the arm (its leading edge), rounded at the shoulder
    cv.part()
    cv.tcapsule(S, wr, 1.8 * sc, 1.2 * sc, m, bias=0.14)


def phenix(t=0.4, t_far=None, bob=0.0, rot=0.0, off=(0.0, 0.0), flick=0.0, beak=0.0, eye=0.0, crest=1.0,
           tail=1.0, rage=False, scale=1.0, talons=0.0, spread=1.0):
    """One frame of the Mini Phénix (or of its rage form): its wings at stroke angle `t` (the far one at `t_far`)."""
    M = phenix_mats(rage)
    def layer():
        return TCanvas(PW, PH, rot=rot, center=(20.0, 25.0), offset=(off[0], off[1] + bob), scale=(scale, scale))

    tf = t + 0.18 if t_far is None else t_far
    # far wing, behind everything (orange-red, as the design's back wing): its own layer, outlined
    back = layer()
    phenix_wing(back, M, (18.0, 21.4), tf, True, flick + 0.9, rage, spread)
    cv = layer()
    # tail: three plumes of fire to the left, their tips burning
    cv.part()
    tl = (1.12 if rage else 1.0) * tail
    tails = [((13.2, 24.4), (6.0, 20.2)), ((12.8, 26.2), (4.0, 26.0)), ((13.4, 27.8), (6.2, 31.0))]
    tips = []
    for i, (b, e) in enumerate(tails):
        e = (b[0] + (e[0] - b[0]) * tl + 0.6 * math.sin(flick + 2.1 * i), b[1] + (e[1] - b[1]) * tl + 0.4 * math.sin(flick * 1.3 + i))
        tips.append((b, e))
        lick(cv, b, e, 2.0, M["far"], bend=0.5 * (-1 if i == 0 else 1))
    cv.part(line=False)
    for b, e in tips:
        lick(cv, (b[0] + (e[0] - b[0]) * 0.45, b[1] + (e[1] - b[1]) * 0.45), e, 1.2, M["flame"], inten=0.5)
    # talons, tucked under it
    cv.part()
    for x0 in (18.2, 21.0):
        cv.tcapsule((x0, 29.0), (x0 + 0.5 + talons, 31.6), 0.85, 0.65, M["talon"])
    # body, its pale belly
    cv.part()
    cv.tellipse((19.4, 25.2), 7.0, 5.4, M["body"], ang=-0.2)
    cv.tellipse((22.0, 26.8), 4.0, 2.6, M["belly"], ang=-0.35, decal=True, flat=0.8)
    # head (a big round head: a young bird)
    cv.part()
    cv.tdisc((26.2, 19.4), 4.3, M["body"], bias=0.1)
    # crest: two licks of fire swept back off its head
    cv.part()
    cl = crest * (1.35 if rage else 1.0)
    crests = []
    for i, (bx, by, tx, ty) in enumerate([(24.2, 16.2, 19.8, 11.2), (26.4, 15.4, 24.6, 9.6)]):
        e = (bx + (tx - bx) * cl + 0.5 * math.sin(flick * 1.3 + i * 2.2), by + (ty - by) * cl)
        crests.append(((bx, by), e))
        lick(cv, (bx, by), e, 1.5, M["body"], bend=-0.7)
    cv.part(line=False)
    for b, e in crests:
        lick(cv, (b[0] + (e[0] - b[0]) * 0.4, b[1] + (e[1] - b[1]) * 0.4), e, 0.9, M["flame"], inten=0.6)
    # beak (open by `beak`), toward +x
    cv.part()
    o = 1.4 * beak
    cv.tpoly([(29.6, 17.8 - o * 0.3), (33.8, 19.6 - o * 0.5), (29.8, 20.6)], M["beak"], shade="grad", base=0.62)
    cv.tpoly([(29.6, 20.6), (32.8, 21.0 + o), (29.4, 22.0 + o * 0.4)], M["beak"], shade="grad", base=0.42)
    # eye: dark with a glint, or lit (telegraph, rage)
    cv.part(line=False)
    if rage:  # a fierce red eye with a white-hot core, on its pale head
        for p in ((26.0, 17.0), (27.0, 17.0), (28.0, 17.0), (28.0, 18.0)):
            cv.tpx(p, M["eye"], inten=0.5)
        cv.tpx((27.0, 18.0), M["glint"], inten=1.0)
    elif eye > 0.5:
        for p in ((27.0, 17.0), (28.0, 17.0), (27.0, 18.0), (28.0, 18.0)):
            cv.tpx(p, M["glint"], inten=1.0)
    else:
        for p in ((28.0, 17.0), (27.0, 18.0), (28.0, 18.0)):
            cv.tpx(p, M["eye"], inten=0.5)
        cv.tpx((27.0, 17.0), M["glint"], inten=1.0)
    # near wing, in front of the body (yellow, as the design's front wing): its own layer, outlined over the body
    front = layer()
    phenix_wing(front, M, (20.6, 22.2), t, False, flick, rage, spread)
    img = back.render()
    FX.overlay(img, cv.render())
    FX.overlay(img, front.render())
    return img


# its flap: raised, lowering, middle (foreshortened), lowered, rising (folded), raised again: (t, bob)
FLAP6 = [(0.30, 1.0), (0.95, 0.5), (1.55, 0.0), (2.45, -1.0), (1.95, -0.5), (1.05, 0.5)]


def phenix_clips():
    idle = [phenix(t=t, bob=b, flick=i * 1.05) for i, (t, b) in enumerate(FLAP6)]
    move = [phenix(t=t, bob=b, rot=0.14, off=(1, 0), flick=i * 1.3 + 0.4, tail=1.12) for i, (t, b) in enumerate(FLAP6)]
    # telegraph: the wings rise high and spread, the body heats up, the eye lights, sparks gather at the beak
    tele = []
    for i, (t, g) in enumerate([(0.55, 0.2), (0.25, 0.42), (0.05, 0.66), (-0.05, 0.9)]):
        f = phenix(t=t, t_far=t + 0.32, rot=-0.08 - 0.03 * i, bob=0.5, flick=i * 1.7, eye=1.0 if i else 0.0,
                   crest=1.0 + 0.15 * i, beak=0.25 * i, spread=1.3)
        f = glow(f, g)
        if i >= 2:
            FX.sparkle(f, 35, 19, 1 + (i - 2), CREAM, GOLD)
            embers(f, 18, 14, 12, 4 + 3 * (i - 2), seed=20 + i, cols=(CREAM, PALE, GOLD))
        tele.append(f)
    # attack: it rears back, thrusts, a burst of fire leaves its beak (the ember it shoots), it recovers
    a0 = glow(phenix(t=0.1, t_far=0.4, rot=-0.16, off=(-1, 0), beak=0.4, eye=1.0, crest=1.3, flick=0.3, spread=1.3), 0.5)
    a1 = phenix(t=2.2, rot=0.1, off=(1, 0), beak=1.0, eye=1.0, crest=1.2, flick=1.6)
    FX.burst(a1, 34.6, 20.5, 3.2, [CREAM, PALE, GOLD, ORANGE], seed=11)
    a2 = phenix(t=2.6, rot=0.08, off=(1, 0), beak=1.0, eye=1.0, crest=1.1, flick=2.9)
    FX.burst(a2, 34.8, 20.5, 3.3, [WHITE, PALE, GOLD, ORANGE, EMBER], seed=12)
    embers(a2, 34, 20, 4, 6, seed=13)
    a3 = phenix(t=1.6, rot=0.03, beak=0.5, flick=4.1)
    embers(a3, 35, 19, 4, 7, seed=14, cols=(GOLD, ORANGE, EMBER))
    a4 = phenix(t=0.8, beak=0.1, flick=5.3)
    attack = [a0, a1, a2, a3, a4]
    # hurt: a white flash over it, nothing else
    hurt = [flash(phenix(t=0.4, t_far=0.6, rot=-0.24, off=(-1, 0), beak=0.6, flick=0.8), 0.85),
            glow(phenix(t=0.9, rot=-0.14, off=(-1, 0), beak=0.4, flick=1.4), 0.4)]
    # death: a last flash, it sags, then breaks into embers that rise, down to an empty frame
    d0 = flash(phenix(t=0.3, rot=-0.2, beak=0.8, flick=0.5), 0.9)
    d1 = glow(phenix(t=2.2, t_far=2.0, rot=0.3, off=(0, 1), beak=0.5, crest=0.8, tail=0.85, flick=1.9), 0.4)
    death = [d0, d1] + [dissolve_to_embers(d1, t, seed=31) for t in (0.2, 0.38, 0.56, 0.74, 0.9)]
    death.append(np.zeros_like(d1))
    # rage: its form hatched from the egg, white-gold, bigger flames, embers around it
    rage = []
    for i in range(8):
        t = [0.25, 0.7, 1.2, 1.75, 2.5, 2.15, 1.5, 0.85][i]
        b = [1.0, 0.6, 0.2, -0.4, -1.0, -0.5, 0.2, 0.7][i]
        f = phenix(t=t, bob=b, flick=i * 0.9, rage=True, scale=1.06, off=(1, 0), eye=1.0, crest=1.1)
        embers(f, 20, 20, 15, 5, seed=40 + i, cols=(PALE, GOLD, ORANGE))
        rage.append(f)
    return dict(idle=idle, move=move, telegraph=tele, attack=attack, hurt=hurt, death=death, rage=rage, egg=egg_frames())


# ---------------------------------------------------------------- its egg
SHELL = mat("egg_shell", ["#fff5e6", "#ffeb96", "#ffc437", "#ff701c"], th=[0.78, 0.5, 0.26])
BAND = mat("egg_band", ["#ff701c", "#ff4e14"], th=[0.5], outline=None)
CRACK = mat("egg_crack", ["#5c1d2c"], outline=None)
FLAME_IN = mat("egg_flame", ["#fff5e6", "#ffeb96", "#ffc437", "#ff701c"], th=[0.86, 0.62, 0.38], emissive=True)
EGG_C, EGG_RX, EGG_RY = (20.0, 25.6), 5.6, 7.0  # its middle and radii: its outline ends right above the pivot

# its cracks, in the order they open (each stage opens more of them)
CRACKS = [
    [(22.8, 20.4), (21.6, 22.2), (23.0, 23.6)],
    [(23.0, 23.6), (21.4, 25.2), (22.8, 26.6)],
    [(17.0, 21.2), (18.6, 22.8), (17.2, 24.6)],
    [(17.2, 24.6), (19.0, 26.2), (17.8, 28.6)],
    [(20.2, 19.8), (19.2, 21.8), (20.6, 23.2)],
]
OPEN = [0, 1, 2, 4, 5]          # cracks open at each stage
HOTNESS = [None, None, GOLD, PALE, CREAM]  # the light inside, seen along them


def egg_outline():
    """An egg's curve: wider at the bottom, narrower at the top."""
    pts = []
    for k in range(36):
        a = 2 * math.pi * k / 36
        s = math.sin(a)  # + at the bottom (y down)
        pts.append((EGG_C[0] + EGG_RX * math.cos(a) * (1 + 0.13 * s), EGG_C[1] + EGG_RY * s))
    return pts


def egg(stage):
    """The egg (stage 0 whole .. 4 bursting), its feet at the pivot, 12 x 15 pixels with its outline."""
    cv = TCanvas(PW, PH)
    cv.part()
    cv.tpoly(egg_outline(), SHELL, shade="bevel", base=0.6, bevel=1.6)
    # the zigzag band of the design
    cv.part(line=False)
    for a, b in [((15.0, 26.6), (17.2, 24.8)), ((17.2, 24.8), (19.6, 27.2)), ((19.6, 27.2), (22.0, 24.8)),
                 ((22.0, 24.8), (24.2, 27.2)), ((24.2, 27.2), (25.2, 26.0))]:
        cv.tline(a, b, BAND, inten=0.7, decal=True)
    for k in range(OPEN[stage]):
        for a, b in zip(CRACKS[k], CRACKS[k][1:]):
            cv.tline(a, b, CRACK, inten=0.5, decal=True)
    img = cv.render()
    hot = HOTNESS[stage]
    if hot is not None:
        # the fire inside shows along its cracks: the shell beside each crack pixel lit
        crack = np.all(img[:, :, :3] == np.array(PLUM[:3], np.uint8), axis=2) & (img[:, :, 3] > 0)
        shell = (img[:, :, 3] > 0) & ~crack & ~np.all(img[:, :, :3] == np.array(INK[:3], np.uint8), axis=2)
        lit = np.roll(crack, 1, axis=1) & shell
        img[lit] = hot
    if stage == 4:
        # its top gives way: the cap lifted and tilted, fire rising through the gap
        cap = img[17:22, 13:28].copy()
        img[17:22, 13:28] = 0
        sel = cap[:, :, 3] > 0
        region = img[14:19, 14:29]
        region[sel] = cap[sel]
        fl = TCanvas(PW, PH)
        fl.part()
        for i, (bx, tx, ty) in enumerate([(17.4, 15.6, 14.2), (20.0, 20.6, 12.6), (22.6, 24.4, 14.4)]):
            lick(fl, (bx, 22.4), (tx, ty), 1.5, FLAME_IN, bend=0.5 * (1 if i % 2 else -1))
        fi = fl.render(outline=False)
        sel = (fi[:, :, 3] > 0) & (img[:, :, 3] == 0)
        img[sel] = fi[sel]
        FX.sparkle(img, 28, 17, 1, CREAM, GOLD)
        FX.sparkle(img, 12, 19, 1, PALE, ORANGE)
    elif stage == 3:
        FX.sparkle(img, 27, 19, 1, CREAM, GOLD)
    return img


def egg_frames():
    return [egg(s) for s in range(5)]




def phenix_sheet():
    c = phenix_clips()
    s = Sheet("sprite.png", PW, PH, P_PIVOT)
    s.add("idle", c["idle"], fps=10, loop=True)
    s.add("move", c["move"], fps=12, loop=True)
    s.add("telegraph", c["telegraph"], durations=[0.12, 0.12, 0.12, 0.18], loop=False)
    s.add("attack", c["attack"], durations=[0.06, 0.07, 0.09, 0.1, 0.12], loop=False)
    s.add("hurt", c["hurt"], durations=[0.08, 0.12], loop=False)
    s.add("death", c["death"], durations=[0.07, 0.09, 0.09, 0.1, 0.1, 0.11, 0.12, 0.2], loop=False)
    s.add("rage", c["rage"], fps=14, loop=True)
    s.add("egg", c["egg"], fps=1, loop=False)
    return s


# ============================================================================================== the Mini-rapace
RW, RH = 32, 32
R_PIVOT = [16, 24]
R_BODY = mat("rp_body", ["#c8401e", "#8c2420", "#5c1d2c", "#3a1420"], th=[0.82, 0.56, 0.3])
R_WING = mat("rp_wing", ["#ff8a3c", "#ff4e14", "#be2d26", "#7a1e22"], th=[0.8, 0.54, 0.3])
R_WING_FAR = mat("rp_wing_far", ["#be2d26", "#7a1e22", "#3a1420"], th=[0.62, 0.34])
R_EDGE = mat("rp_edge", ["#fff5e6", "#ffc437", "#ff701c"], th=[0.72, 0.42], emissive=True)
R_BEAK = mat("rp_beak", ["#ffeb96", "#d9a441", "#7a4a1e"], th=[0.7, 0.4])
R_TALON = mat("rp_talon", ["#ffc437", "#7a4a1e"], th=[0.5])
R_EYE = mat("rp_eye", ["#fff5e6", "#ffc437"], th=[0.6], emissive=True, outline=None)
R_TAIL = mat("rp_tail", ["#ffeb96", "#ffc437", "#ff701c", "#ff4e14"], th=[0.85, 0.6, 0.35], emissive=True)


def raptor_wing(cv, S, t, far, flick, tuck=0.0):
    """A long pointed wing (a falcon's) from shoulder S at stroke angle `t` (wing_dir), its leading edge glowing
    like an ember; `tuck` folds it back along the body (the dive)."""
    m = R_WING_FAR if far else R_WING
    sc = (0.84 if far else 1.0) * wing_reach(t) * (1.0 - 0.3 * tuck)
    d = wing_dir(t)
    wr = (S[0] + d[0] * 4.4 * sc, S[1] + d[1] * 4.4 * sc)
    lens = [11.0, 10.0, 8.4, 6.6]
    feathers = []
    for i in range(4):
        a = t + (math.pi / 2 - t) * (0.2 - 0.1 * tuck) * i
        base = (wr[0] + (S[0] - wr[0]) * (i / 4.0), wr[1] + (S[1] - wr[1]) * (i / 4.0))
        ln = lens[i] * sc + 0.5 * math.sin(flick + 1.3 * i)
        dd = wing_dir(a)
        feathers.append((base, (base[0] + dd[0] * ln, base[1] + dd[1] * ln)))
    root = (S[0] + 1.0, S[1] + 1.2)
    pts = [S, wr]
    for i, (base, tip) in enumerate(feathers):
        pts.append(tip)
        if i + 1 < len(feathers):
            nxt = feathers[i + 1][1]
            mid = ((tip[0] + nxt[0]) * 0.5, (tip[1] + nxt[1]) * 0.5)
            pts.append((mid[0] + (base[0] - mid[0]) * 0.25, mid[1] + (base[1] - mid[1]) * 0.25))
    pts.append(root)
    cv.part()
    cv.tpoly(pts, m, shade="bevel", base=0.56, bevel=1.3)
    cv.part()
    cv.tcapsule(S, wr, 1.4 * sc, 1.0 * sc, m, bias=0.12)
    if not far:
        # its leading edge burns, along its first feather too
        cv.part(line=False)
        cv.tline(S, wr, R_EDGE, inten=0.7, decal=True)
        b, tip = feathers[0]
        cv.tline(b, (b[0] + (tip[0] - b[0]) * 0.85, b[1] + (tip[1] - b[1]) * 0.85), R_EDGE, inten=0.55, decal=True)


def raptor(t=0.4, t_far=None, bob=0.0, rot=0.0, off=(0.0, 0.0), flick=0.0, eye=0.0, tuck=0.0, beak=0.0, talons=0.0, tail=1.0):
    """One frame of the Mini-rapace: its wings at stroke angle `t` (each wing its own outlined layer)."""
    def layer():
        return TCanvas(RW, RH, rot=rot, center=(16.0, 17.0), offset=(off[0], off[1] + bob))

    back = layer()
    raptor_wing(back, (14.4, 14.4), t + 0.2 if t_far is None else t_far, True, flick + 1.0, tuck)
    cv = layer()
    # forked tail of fire
    cv.part()
    for b, e in [((10.2, 16.4), (3.6 + 0.5 * math.sin(flick), 13.4)), ((10.4, 17.8), (4.0 + 0.5 * math.sin(flick + 2.0), 20.8))]:
        e = (b[0] + (e[0] - b[0]) * tail, b[1] + (e[1] - b[1]) * tail)
        lick(cv, b, e, 1.5, R_TAIL, bend=0.3)
    # talons
    cv.part()
    for x0 in (14.8, 17.0):
        cv.tcapsule((x0, 18.6), (x0 + 0.8 + 1.6 * talons, 21.4 - 0.6 * talons), 0.7, 0.55, R_TALON)
    # body: a sleek spindle, its breast lighter
    cv.part()
    cv.tcapsule((10.6, 17.0), (19.2, 15.6), 2.9, 3.4, R_BODY)
    cv.tellipse((18.0, 17.4), 2.6, 1.5, R_BODY, decal=True, flat=0.9)
    # head
    cv.part()
    cv.tdisc((21.4, 13.6), 2.9, R_BODY, bias=0.06)
    # hooked beak
    cv.part()
    o = beak
    cv.tpoly([(23.4, 12.4), (26.4, 13.4), (26.2, 15.0 + 0.4 * o), (25.0, 14.4 + 0.6 * o), (23.6, 15.0)], R_BEAK, shade="grad", base=0.6)
    if o > 0.3:
        cv.tpoly([(23.6, 15.2), (25.4, 15.6 + o), (23.4, 16.4)], R_BEAK, shade="grad", base=0.4)
    # its eye, an ember under a dark brow (white-hot when it is about to dive)
    cv.part(line=False)
    cv.tline((20.4, 11.0), (23.8, 11.6), mat("rp_brow", ["#1c1223"], outline=None), inten=0.5, decal=True)
    cv.tpx((22.0, 12.0), R_EYE, inten=0.9 if eye > 0.5 else 0.3)
    cv.tpx((23.0, 12.0), R_EYE, inten=0.9 if eye > 0.5 else 0.3)
    front = layer()
    raptor_wing(front, (15.8, 15.0), t, False, flick, tuck)
    img = back.render()
    FX.overlay(img, cv.render())
    FX.overlay(img, front.render())
    return img


# its flap: raised, middle, lowered, rising (t, bob)
FLAP4 = [(0.35, 0.8), (1.3, 0.0), (2.45, -0.8), (1.75, 0.0)]


def raptor_clips():
    idle = [raptor(t=t, bob=b * 0.7, flick=i * 1.4) for i, (t, b) in enumerate(FLAP4)]
    move = [raptor(t=t, bob=b, rot=0.18, off=(1, 0), flick=i * 1.6 + 0.5, tail=1.12) for i, (t, b) in enumerate(FLAP4)]
    # telegraph: it rears up, wings raised high, its eye white-hot, the heat rising in it
    tele = []
    for i, (t, g) in enumerate([(0.45, 0.25), (0.15, 0.5), (0.0, 0.75)]):
        f = raptor(t=t, t_far=t + 0.35, rot=-0.22 - 0.08 * i, off=(-1, 1), flick=i * 1.9, eye=1.0, beak=0.4 * i, talons=0.4 * i)
        f = glow(f, g)
        if i == 2:
            FX.sparkle(f, 24, 7, 2, CREAM, GOLD)
        tele.append(f)
    # attack: wings tucked back, a dive at its prey with a streak of fire behind, then it pulls up
    attack = []
    for i, (t, r, tk, streak) in enumerate([(1.8, 0.45, 0.6, 0), (1.75, 0.62, 1.0, 1), (1.75, 0.62, 1.0, 2), (0.9, 0.1, 0.2, 0)]):
        f = raptor(t=t, t_far=t + 0.1, rot=r, off=(1, 1) if i < 3 else (0, 0), flick=i * 2.1, eye=1.0, tuck=tk,
                   beak=0.8 if i in (1, 2) else 0.2, talons=1.0 if i in (1, 2) else 0.3, tail=0.8)
        if streak:
            for k in range(3 + 2 * streak):
                x, y = 7 - k, 9 - k
                for dx in range(-1, 2):
                    if 1 <= x + dx < RW and 0 <= y < RH and f[y, x + dx, 3] == 0:
                        f[y, x + dx] = [PALE, GOLD, ORANGE, EMBER][min(3, (k + abs(dx)) // 2)]
            embers(f, 5, 7, 4, 4 + 2 * streak, seed=60 + i, cols=(GOLD, ORANGE, EMBER))
        attack.append(f)
    # hurt: a white flash, then still hot
    hurt = [flash(raptor(t=0.5, rot=-0.3, off=(-1, 0), beak=0.6, flick=0.7), 0.85),
            glow(raptor(t=0.9, rot=-0.18, off=(-1, 0), beak=0.3, flick=1.5), 0.4)]
    d0 = flash(raptor(t=0.4, rot=-0.25, beak=0.8, flick=0.4), 0.9)
    d1 = glow(raptor(t=2.2, rot=0.5, off=(0, 1), beak=0.5, tail=0.8, flick=2.2), 0.4)
    death = [d0, d1] + [dissolve_to_embers(d1, t, seed=71) for t in (0.3, 0.6, 0.88)] + [np.zeros_like(d1)]
    return dict(idle=idle, move=move, telegraph=tele, attack=attack, hurt=hurt, death=death)


def raptor_sheet():
    c = raptor_clips()
    s = Sheet("sprite.png", RW, RH, R_PIVOT)
    s.add("idle", c["idle"], fps=9, loop=True)
    s.add("move", c["move"], fps=14, loop=True)
    s.add("telegraph", c["telegraph"], durations=[0.12, 0.14, 0.2], loop=False)
    s.add("attack", c["attack"], durations=[0.08, 0.14, 0.14, 0.12], loop=False)
    s.add("hurt", c["hurt"], durations=[0.08, 0.12], loop=False)
    s.add("death", c["death"], durations=[0.07, 0.1, 0.1, 0.11, 0.12, 0.2], loop=False)
    return s


# ================================================================================================ the definitions
def rapace_definition():
    return {
        "format": "cosmic.enemy",
        "id": "mini_rapace",
        "name": "Mini-rapace",
        "description": "Petit rapace de feu de Pyralis. Il tournoie au-dessus de sa proie, se cabre, puis fond sur elle "
                       "en piqué dans une traînée de braises. Les mini-phénix l'appellent en renfort.",
        "family": "flying",
        "animation": "animation.json",
        "size": [12, 10],
        "scale": 1,
        "hp": 1,
        "contactDamage": 1,
        "speed": 70,
        "chaseSpeedMultiplier": 1.8,
        "flying": True,
        "knockbackResist": 0,
        "detectionRange": 200,
        "attackRange": 130,
        "loseRange": 340,
        "needsLineOfSight": False,
        "movement": "fly",
        "reaction": "chase",
        "preferredDistance": 90,
        "attacks": [
            {
                "id": "pique_ardent",
                "name": "Piqué ardent",
                "type": "lunge",
                "damage": 1,
                "range": 130,
                "minRange": 24,
                "telegraph": 0.5,
                "active": 0.5,
                "recover": 0.6,
                "cooldown": 2.0,
                "telegraphAnim": "telegraph",
                "attackAnim": "attack",
                "lungeSpeed": 250,
                "knockback": 150,
                "sound": "sounds/dash.wav",
                "telegraphSound": "sounds/enemy_telegraph.wav",
            }
        ],
        "rewards": {"score": 60, "drops": [{"type": "energy_orb", "chance": 0.2}]},
        "light": {"color": "#ff8b32", "radius": 18},
        "sounds": {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/enemy_death.wav", "alert": "sounds/bat_screech.wav"},
    }


def phenix_definition():
    return {
        "format": "cosmic.enemy",
        "id": "mini_phenix",
        "name": "Mini Phénix",
        "description": "Petit phénix de Pyralis. Il garde ses distances, crache des boules de braise et appelle deux "
                       "mini-rapaces en renfort. À sa première mort, il laisse un œuf ardent : brisez-le avant qu'il "
                       "n'éclose (6 secondes, un anneau le montre), sinon il en renaît une fois, en rage : plus "
                       "rapide, il tire et appelle ses rapaces plus souvent.",
        "family": "flying",
        "animation": "animation.json",
        "size": [18, 20],
        "scale": 1,
        "hp": 4,
        "contactDamage": 1,
        "speed": 48,
        "chaseSpeedMultiplier": 1.4,
        "flying": True,
        "knockbackResist": 0.2,
        "detectionRange": 220,
        "attackRange": 180,
        "loseRange": 340,
        "needsLineOfSight": True,
        "movement": "fly",
        "reaction": "keepDistance",
        "preferredDistance": 110,
        "attacks": [
            {
                "id": "ember_shot",
                "name": "Boule de braise",
                "type": "projectile",
                "damage": 1,
                "range": 220,
                "telegraph": 0.45,
                "active": 0.18,
                "recover": 0.55,
                "cooldown": 2.0,
                "telegraphAnim": "telegraph",
                "attackAnim": "attack",
                "projectile": "ember",
                "projectileSpeed": 150,
                "count": 1,
                "origin": [14, -13],
                "hitEffect": "fire_burst",
                "sound": "sounds/enemy_shoot.wav",
            },
            {
                "id": "raptor_hatch",
                "name": "Appel des mini-rapaces",
                "type": "summon",
                "damage": 0,
                "range": 260,
                "telegraph": 0.7,
                "active": 0.2,
                "recover": 0.7,
                "cooldown": 8.0,
                "weight": 0.6,
                "telegraphAnim": "telegraph",
                "attackAnim": "attack",
                "summonId": "mini_rapace",
                "summonCount": 2,
                "maxSummoned": 2,
                "sound": "sounds/summon.wav",
            },
        ],
        "egg": {
            "hatchSeconds": 6,
            "hp": 3,
            "anim": "egg",
            "size": [12, 14],
            "rage": {
                "hp": 5,
                "speedMultiplier": 1.35,
                "damageMultiplier": 1,
                "cooldownMultiplier": 0.6,
                "scaleMultiplier": 1.15,
                "light": {"color": "#ffd23c", "radius": 40},
                "score": 300,
                "anim": "rage",
            },
        },
        "rewards": {"score": 250, "drops": [{"type": "energy_orb", "chance": 0.4}]},
        "light": {"color": "#ff8b32", "radius": 28},
        "sounds": {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/enemy_death.wav", "alert": "sounds/enemy_alert.wav"},
    }


# =========================================================================================== the Lance-fusées
LW, LH = 36, 30
L_PIVOT = [18, 28]
L_HULL = mat("lf_hull", ["#8a93a8", "#5c6680", "#3c4560", "#262c40"], th=[0.78, 0.52, 0.28])
L_PLATE = mat("lf_plate", ["#c4503a", "#8c2f2a", "#5c1d2c"], th=[0.7, 0.4])
L_TUBE = mat("lf_tube", ["#aab2c4", "#6b7490", "#3a4260", "#232838"], th=[0.8, 0.5, 0.26])
HEAT_RIM = [C("#ff4e14"), C("#ff701c"), C("#ffc437"), C("#ffeb96")]
LAMP_ON = [C("#ff9a8a"), C("#ff4e14")]
LAMP_OFF = C("#7a3a3a")
LGREEN = [C("#b6ff7a"), C("#3ec85a")]
TUBE_C = (16.0, 16.0)  # the turn of the tube


def launcher(tilt=0.0, recoil=0.0, glow_t=0.0, lamps=(1, 0), warn=0, flash_t=0):
    """Squat armoured block on a base; a launch tube turning on its mount (`tilt` radians, muzzle to the right),
    `recoil` pixels back, `glow_t` 0..1 the muzzle glowing, `lamps` its two lights, `warn` the top light."""
    cv = TCanvas(LW, LH)
    cv.part()
    cv.tpoly([(5, 27.5), (31, 27.5), (29, 22.5), (7, 22.5)], L_HULL, shade="bevel", base=0.5)  # base
    cv.part()
    cv.tpoly([(8, 23), (28, 23), (27, 12.5), (22, 10.5), (13, 10.5), (9, 12.5)], L_HULL, shade="bevel", base=0.6)  # block
    cv.part(line=False)
    cv.tpoly([(10, 22), (18, 22), (18, 17), (10.5, 17)], L_PLATE, shade="bevel", base=0.55, decal=True)
    cv.tpoly([(20, 22), (26.5, 22), (26.5, 17), (20, 17)], L_PLATE, shade="bevel", base=0.45, decal=True)
    ca, sa = math.cos(tilt), math.sin(tilt)
    cx, cy = TUBE_C

    def at(d, o=0.0):
        d -= recoil
        return (cx + d * ca - o * sa, cy + d * sa + o * ca)

    cv.part()
    cv.tcapsule(at(-3), at(14), 3.4, 3.4, L_TUBE)
    cv.part(line=False)
    for d in (2.0, 9.0):
        cv.tcapsule(at(d, -3.4), at(d, 3.4), 0.8, 0.8, L_HULL, decal=True)
    img = cv.render()
    for i, on in enumerate(lamps):
        x, y = (11 + 2 * i, 20) if i == 0 else (24, 20)
        img[y, x] = LAMP_ON[0] if on else LAMP_OFF
        img[y, x + 1] = LAMP_ON[1] if on else LAMP_OFF
    img[12, 21:23] = LGREEN[0 if lamps[0] else 1]
    if warn:
        for x in (11, 12, 13):
            img[9, x] = WHITE if warn == 2 else GOLD
        img[8, 12] = EMBER
    if glow_t > 0:
        for k in range(3):
            px, py = (int(round(v)) for v in at(13.0 - k * 1.6))
            for dy in (-3, -2, -1, 0, 1, 2, 3):
                y2 = py + dy
                if 0 <= y2 < LH and 0 <= px < LW and img[y2, px, 3] > 0 and tuple(img[y2, px, :3]) != tuple(INK[:3]):
                    img[y2, px] = HEAT_RIM[min(3, int(glow_t * 3 + 0.5) + (1 if k == 0 else 0))]
    if flash_t:
        mx, my = at(15.0)
        fl = TCanvas(LW, LH)
        fl.part()
        for a, ln, w in [(0.0, 8.0, 2.0), (0.6, 5.0, 1.4), (-0.6, 5.0, 1.4)]:
            ln += 2 * flash_t
            tip = (mx + ln * math.cos(tilt + a), my + ln * math.sin(tilt + a))
            lick(fl, (mx - 1, my), tip, w, L_HOT, bend=0.4 * a)
        fi = fl.render(outline=False)
        sel = (fi[:, :, 3] > 0) & (img[:, :, 3] == 0)
        img[sel] = fi[sel]
    return np.ascontiguousarray(img)


L_HOT = mat("lf_hot", ["#fff5e6", "#ffeb96", "#ffc437", "#ff701c"], th=[0.84, 0.6, 0.36], emissive=True, outline=None)


def debris(img, t, seed):
    """Death: the block breaks into 3 x 3 chunks that fly apart and fall; they burn out at the end."""
    rng = np.random.default_rng(seed)
    h, w = img.shape[:2]
    out = np.zeros_like(img)
    cell = 3
    for cy in range(0, h, cell):
        for cx in range(0, w, cell):
            blk = img[cy:cy + cell, cx:cx + cell]
            if blk[:, :, 3].sum() == 0:
                continue
            vx = (cx + 1.5 - TUBE_C[0]) * 0.9 + (rng.random() - 0.5) * 6
            vy = -(rng.random() * 9 + 2)
            gone = rng.random() < 0.5
            if t > 0.7 and gone:
                continue
            ty, tx = cy + int(round(vy * t + 26 * t * t)), cx + int(round(vx * t))
            for yy in range(blk.shape[0]):
                for xx in range(blk.shape[1]):
                    y2, x2 = ty + yy, tx + xx
                    if blk[yy, xx, 3] and 0 <= y2 < h and 0 <= x2 < w:
                        out[y2, x2] = blk[yy, xx]
    embers(out, TUBE_C[0], 14, 10, int(8 * t) + 2, seed=seed + int(t * 10))
    return out


def launcher_clips():
    idle = [launcher(tilt=t, lamps=l) for t, l in [(-0.10, (1, 0)), (-0.04, (1, 0)), (0.02, (0, 1)), (0.08, (0, 1)),
                                                 (0.02, (1, 1)), (-0.06, (0, 0))]]
    tele = [launcher(tilt=-0.05, recoil=0.6 * i, glow_t=0.3 + 0.2 * i, warn=1 + (i % 2), lamps=(i % 2, 1)) for i in range(4)]
    tele[3] = launcher(tilt=-0.05, recoil=2.5, glow_t=1.0, warn=2, lamps=(1, 1))
    attack = [launcher(tilt=-0.05, recoil=-1.0, glow_t=1.0, flash_t=1, lamps=(1, 1)),
              launcher(tilt=-0.05, recoil=3.0, glow_t=0.9, flash_t=2, lamps=(1, 1)),
              launcher(tilt=-0.03, recoil=2.0, glow_t=0.6, lamps=(0, 1)),
              launcher(tilt=0.0, recoil=0.8, glow_t=0.3, lamps=(1, 0))]
    hurt = [flash(launcher(tilt=0.05, recoil=1.5, lamps=(1, 1)), 0.85), launcher(tilt=0.03, recoil=0.7, glow_t=0.3, lamps=(0, 1))]
    d0 = flash(launcher(tilt=0.1, recoil=2.0, lamps=(1, 1)), 0.9)
    d1 = glow(launcher(tilt=0.22, recoil=1.0, lamps=(0, 0)), 0.4)
    death = [d0, d1] + [debris(d1, t, seed=91) for t in (0.25, 0.5, 0.8)] + [np.zeros_like(d1)]
    return dict(idle=idle, telegraph=tele, attack=attack, hurt=hurt, death=death)


def launcher_sheet():
    c = launcher_clips()
    s = Sheet("sprite.png", LW, LH, L_PIVOT)
    s.add("idle", c["idle"], fps=6, loop=True)
    s.add("telegraph", c["telegraph"], durations=[0.16, 0.16, 0.16, 0.16], loop=False)
    s.add("attack", c["attack"], durations=[0.06, 0.08, 0.12, 0.14], loop=False)
    s.add("hurt", c["hurt"], durations=[0.08, 0.12], loop=False)
    s.add("death", c["death"], durations=[0.07, 0.1, 0.1, 0.11, 0.12, 0.2], loop=False)
    return s


def lanceur_definition():
    def rocket(ident, name, cooldown, telegraph, speed, **extra):
        a = {"id": ident, "name": name, "type": "projectile", "damage": 1, "range": 320, "telegraph": telegraph,
             "active": 0.2, "recover": 0.5, "cooldown": cooldown, "telegraphAnim": "telegraph", "attackAnim": "attack",
             "projectile": "comet", "projectileSpeed": speed, "count": 1, "origin": [14, -12]}
        a.update(extra)
        a.update({"trail": "fire", "hitEffect": "explosion", "knockback": 120, "sound": "sounds/fireball.wav",
                  "telegraphSound": "sounds/enemy_telegraph.wav"})
        return a

    return {
        "format": "cosmic.enemy",
        "id": "lance_fusees",
        "name": "Lance-fusées",
        "description": "Une tourelle blindée posée au sol, à l'affût de Nova. Elle tire deux sortes de fusées : une "
                       "fusée chercheuse, qui se détourne lentement pour la suivre, et une fusée droite, plus rapide, "
                       "visée au départ. Chaque tir est annoncé par une lueur au bout du tube : c'est le moment de bouger.",
        "family": "turret",
        "animation": "animation.json",
        "size": [26, 22],
        "scale": 1,
        "hp": 6,
        "contactDamage": 1,
        "speed": 0,
        "knockbackResist": 1,
        "detectionRange": 320,
        "attackRange": 320,
        "loseRange": 420,
        "needsLineOfSight": True,
        "movement": "stationary",
        "reaction": "guardZone",
        "attacks": [
            rocket("fusee_chercheuse", "Fusée chercheuse", 3.0, 0.7, 120, homing=3, homingTime=2.5, trailDuration=0.8),
            rocket("fusee_droite", "Fusée droite", 2.2, 0.6, 170, accel=60, maxSpeed=260, lead=0.5, trailDuration=0.6),
        ],
        "rewards": {"score": 90, "drops": [{"type": "energy_orb", "chance": 0.3}]},
        "light": {"color": "#ff8b32", "radius": 20},
        "sounds": {"hurt": "sounds/enemy_hurt.wav", "death": "sounds/explosion.wav", "alert": "sounds/enemy_alert.wav"},
    }


def build():
    """id -> (enemy.json text, animation.json text, PNG bytes, PIL image)."""
    out = {}
    items = [("mini_rapace", rapace_definition(), raptor_sheet()), ("mini_phenix", phenix_definition(), phenix_sheet()),
             ("lance_fusees", lanceur_definition(), launcher_sheet())]
    items += [(ident, d, s) for ident, (d, s) in pkg_demo.demo_packages().items()]  # 2.109: the mechanics' demos
    for ident, definition, sheet in items:
        enemy = json.dumps(definition, ensure_ascii=False, indent=2) + "\n"
        animation = dumps(sheet.meta()) + "\n"
        png, img = sheet_png(sheet)
        out[ident] = (enemy, animation, png, img)
    return out


def package(enemy, animation, png):
    """The .cenemy: a ZIP (deflate) of exactly the three files at its root, dated 1980 (reproducible)."""
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in (("enemy.json", enemy.encode("utf-8")), ("animation.json", animation.encode("utf-8")), ("sprite.png", png)):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            info.create_system = 3
            z.writestr(info, data)
    return buf.getvalue()


def review(built, path):
    """Both sheets on a dark ground, enlarged x4 (for the eyes only, never shipped)."""
    imgs = [built[k][3] for k in built]
    z = 4
    w = max(i.width for i in imgs) * z + 16
    h = sum(i.height for i in imgs) * z + 16 * (len(imgs) + 1)
    out = Image.new("RGBA", (w, h), (34, 28, 44, 255))
    y = 16
    for im in imgs:
        big = im.resize((im.width * z, im.height * z), Image.NEAREST)
        out.alpha_composite(big, (8, y))
        y += big.height + 16
    out.save(path)


def check(built):
    again = build()
    for ident in built:
        a, b = built[ident], again[ident]
        if a[0] != b[0] or a[1] != b[1] or a[3].tobytes() != b[3].tobytes():
            print("enemy_packages: %s is not deterministic" % ident)
            return 1
        path = os.path.join(FIXTURES, ident + ".cenemy")
        try:
            with zipfile.ZipFile(path) as z:
                names = sorted(z.namelist())
                enemy = z.read("enemy.json").decode("utf-8")
                animation = z.read("animation.json").decode("utf-8")
                disk = Image.open(io.BytesIO(z.read("sprite.png")))
                disk.load()
        except (OSError, KeyError, zipfile.BadZipFile) as e:
            print("enemy_packages: %s: %s" % (path, e))
            return 1
        if names != ["animation.json", "enemy.json", "sprite.png"]:
            print("enemy_packages: %s holds %s" % (path, names))
            return 1
        if disk.mode != "RGBA" or enemy != a[0] or animation != a[1] or disk.size != a[3].size or disk.tobytes() != a[3].tobytes():
            print("enemy_packages: %s is not the generator's (run it)" % path)
            return 1
    print("enemy_packages: ok")
    return 0


def main(argv):
    built = build()
    if "--check" in argv:
        return check(built)
    if "--review" in argv:
        review(built, argv[argv.index("--review") + 1])
        return 0
    out = argv[argv.index("--out") + 1] if "--out" in argv else FIXTURES
    os.makedirs(out, exist_ok=True)
    for ident, (enemy, animation, png, _img) in built.items():
        path = os.path.join(out, ident + ".cenemy")
        with open(path, "wb") as f:
            f.write(package(enemy, animation, png))
        print("wrote %s" % os.path.relpath(path, REPO) if path.startswith(REPO) else "wrote %s" % path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
