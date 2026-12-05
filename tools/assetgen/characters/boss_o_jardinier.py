"""LE JARDINIER, le gardien de la Serre d'Avant (gigaboss du raid de clan « L'Horloger », docs/HORLOGER.md « Le Jardinier »).

The shadow of the first world of the Échappement (tools/assetgen/environment/story_horloger_art.py, _guard_parts
« serre »: springs, roots, shears for a hand, branches), now whole: an old gardener-automaton, hunched in a long coat of
leaves sewn like scales (its body, one mass) under a belt of brass; its head set over its stooped shoulders: a long,
hollow mask of brass with a long nose, a brow drawn down, deep-set dial eyes glowing, a slit of a mouth, the hands of a
clock on its brow, a beard of roots and moss, a wide gardener's hat of braided brass leaves; one hand become its great
shears, the other a hand of roots that sows broadcast, legs of coiled springs under the coat, vines spilling out of
its seams, the balance wheel of its movement beating in a round window of its chest. One light (top left, in front), a
1 px outline, a few tones per material (their shadows shifting toward the green of the greenhouse), hand-picked
anti-aliasing on the outline's inner corners. Half there, as in the film: a faint double of its edge.
Side view facing right (the game flips it). Three phase sheets, its silhouette changing with them:
  * 1 « La taille »       sprites/enemies/jardinier.png     the gardener as it is: brass, leaves, green eyes;
  * 2 « Les ronces »      sprites/enemies/jardinier_p2.png  brambles have overrun its body: a hedge of thorns on its back,
    over its shoulders and arms, over its hat and through its beard — bigger, bristling (its armour while its keys turn);
  * 3 « L'heure folle »   sprites/enemies/jardinier_p3.png  its mainspring has sprung out of its back and uncoils, the dial of
    its eyes races (blurred hands, cyan glows), plates of its coat gone (its gears show), afterimages of its speed.
Frames 224x224, pivot [112, 212] = bottom-centre of the 88x176 collision box (scale 2.5: 220x440).
Clips: idle 6, move 6, telegraph 5 (it gathers, its shears wound back over its shoulder, wide open), attack 5 (a great
arc, its torso twisting, the blades closing), telegraph_special 5 (crouched on its springs, ready to leap), special 4
(released), summon 5 (it leans and flings seeds broadcast), hurt 2, roar 6, death 10.

Also its weak points (its balance wheel: jardinier_balancier 48x48, a spring of its legs: jardinier_ressort 32x48,
idle 6 / hurt 2 / death 6), the knot of a vine that seizes a player (jardinier_noeud 48x48, the same clips) and the
sheet of its rules (jardinier_fx, 48x144 like the kit's): closed 1 / open 4 / warn 4 / jet 4 = its winding keys
(« remontoirs », the rules' vents: stopped, turning, sap rising, a jet of sap), seed 4 (a seed sprouting on its mark),
vine_grow 6 and vine 4 (a vine bursting up, then standing: its top a platform), bramble 4 (the brambles' wall, tiled),
drawn by the raid's combat screen.

    python3 tools/assetgen/characters/boss_o_jardinier.py [--check | --review out.png]
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path[:0] = [HERE, os.path.dirname(HERE)]

import numpy as np  # noqa: E402

from boss_a_common import C, mat  # noqa: E402
import gigaboss_kit as kit  # noqa: E402
from boss_l_gigaboss import FX_H, FX_W, Pose, T, _blob, flash, halo, main, pack, sparks, wave  # noqa: E402
from raster import OUTLINE, TCanvas  # noqa: E402

# Its frames: bigger than the other gigaboss's (224) — its shears swing wide over its head and far in front of it.
W, H = 320, 320
GY = 308              # the ground line: its pivot [W / 2, GY], the bottom-centre of its 88x176 box
PIVOT = [W // 2, GY]
COLUMNS = 11
SEED = 72101
# Its materials: few tones each, their shadows shifting toward the greenhouse's green (one light, top left).
BRASS = mat("jd_brass", ["#fff2c0", "#e9c672", "#c29440", "#8a6230", "#54401e"])
BRASS_DK = mat("jd_brass_dk", ["#c29440", "#8a6230", "#5e4a24", "#383018"])
COAT = mat("jd_coat", ["#b6e294", "#74b25e", "#447e46", "#28542e", "#14301a"])
COAT_DK = mat("jd_coat_dk", ["#447e46", "#2e5a32", "#1c3c22", "#0e2214"])
STEEL = mat("jd_steel", ["#ffffff", "#d8e2ea", "#a0b0bc", "#64727e", "#38424c"])
GLASS = mat("jd_glass", ["#f0fff8", "#c4ecdf", "#94cdbc", "#64a092"])
DIAL = mat("jd_dial", ["#fffbe8", "#f1e3bd", "#cbb68b", "#8c7858"])
ROOT = mat("jd_root", ["#b48452", "#845c38", "#5a3c22", "#3a2414"])
BARK = mat("jd_bark", ["#9a6a3e", "#734a2a", "#52321c", "#361e10", "#22120a"])
THORN = mat("jd_thorn", ["#f6e2b8", "#d0a070", "#9a5c34", "#5e3018"])
LEAF = [mat("jd_leaf%d" % k, r) for k, r in enumerate((["#d8ffb8", "#8ad870", "#45a04c", "#226038", "#10361e"],
                                                        ["#b8e090", "#6aa85a", "#3a7440", "#1e4a28", "#0c2a14"],
                                                        ["#fff2a8", "#f0c45a", "#c88a2a", "#8a5418", "#4a2a0c"]))]
VINE = mat("jd_vine", ["#9ae890", "#4caa58", "#26703c", "#12401e"])
EYES = [mat("jd_eye%d" % k, r, emissive=True, outline=None) for k, r in enumerate((["#ffffff", "#e6ffd8", "#a8ff9a", "#58d070"],
                                                                                  ["#ffffff", "#fff0c0", "#ffc860", "#ff8a2a"],
                                                                                  ["#ffffff", "#e8ffff", "#8ffff0", "#39d8f0"]))]
WHEEL = [mat("jd_wheel%d" % k, r, emissive=True, outline=None) for k, r in enumerate((["#ffffff", "#fff2c0", "#ffd27a", "#c8963a"],
                                                                                    ["#ffffff", "#ffe0a0", "#ff9a3a", "#b0501a"],
                                                                                    ["#ffffff", "#e8ffff", "#8ffff0", "#39b8d8"]))]
TIME = mat("jd_time", ["#ffffff", "#e8ffff", "#8ffff0", "#39d8f0"], emissive=True, outline=None)
HAND = mat("jd_hand", ["#5a4630", "#3a2c1c", "#22180e"])
PHASES = ["La taille", "Les ronces", "L'heure folle"]
AURA = [C("#8fe8a0"), C("#ffd27a"), C("#8ffff0")]
GHOST = [C("#7cf0b0", 70), C("#ffc070", 70), C("#8ffff0", 90)]
LIGHT = np.array([-0.55, -0.62, 0.56], np.float32) / np.linalg.norm([-0.55, -0.62, 0.56])

# Where it is at rest (frame pixels; its feet at GY, facing right). Its balance wheel (the window of its chest) and its
# springs (its shins) are its weak points: world, scale 2.5, from its feet: the wheel [10, -235], the springs
# [-35, -48] and [32, -48] (data: tools/levelgen/raid_jardinier.py « weakSpots »).
HIP = (156.0, 248.0)
S = 1.2  # its local measures (skeleton, coat) × this in the frame


def center(p):
    return (HIP[0] + p.dx, HIP[1] + p.dy)


# ----------------------------------------------------------------------------- shapes and their volume
def smooth_closed(pts, it=2):
    """A closed outline rounded (Chaikin): no corners left."""
    for _ in range(it):
        out = []
        n = len(pts)
        for i in range(n):
            a, b = pts[i], pts[(i + 1) % n]
            out.append((a[0] * 0.75 + b[0] * 0.25, a[1] * 0.75 + b[1] * 0.25))
            out.append((a[0] * 0.25 + b[0] * 0.75, a[1] * 0.25 + b[1] * 0.75))
        pts = out
    return pts


def volume(mask, flat=0.0):
    """A pillow shading for any shape: each row's and column's extent gives the normal; one light, top left, in front."""
    h, w = mask.shape
    xs = np.arange(w, dtype=np.float32)[None, :]
    ys = np.arange(h, dtype=np.float32)[:, None]
    anyr = mask.any(1)
    x0 = np.where(anyr, mask.argmax(1), 0).astype(np.float32)[:, None]
    x1 = np.where(anyr, w - 1 - mask[:, ::-1].argmax(1), 1).astype(np.float32)[:, None]
    anyc = mask.any(0)
    y0 = np.where(anyc, mask.argmax(0), 0).astype(np.float32)[None, :]
    y1 = np.where(anyc, h - 1 - mask[::-1, :].argmax(0), 1).astype(np.float32)[None, :]
    u = np.clip((xs - x0) / np.maximum(1.0, x1 - x0) * 2.0 - 1.0, -1, 1) * 0.9
    v = np.clip((ys - y0) / np.maximum(1.0, y1 - y0) * 2.0 - 1.0, -1, 1) * 0.55
    nz = np.sqrt(np.clip(1.0 - u * u - v * v, 0.04, 1.0))
    n = np.sqrt(u * u + v * v + nz * nz)
    inten = 0.5 + 0.5 * (u * LIGHT[0] + v * LIGHT[1] + nz * LIGHT[2]) / n
    return inten * (1.0 - flat) + 0.5 * flat


def mass(cv, pts, mat_, it=2, line=True, bias=0.0, flat=0.0, decal=False):
    """A body mass: its rounded outline, shaded as a volume."""
    cv.part(line=line)
    m = cv.poly_mask(smooth_closed(pts, it))
    cv.put(m, volume(m, flat), mat_, bias, decal=decal)
    return m


def limb(cv, pts, radii, mat_, line=True, bias=0.0):
    """A limb or a stem: a tapered chain, shaded along its own axis (capsules)."""
    cv.part(line=line)
    return cv.chain(pts, radii, mat_, bias=bias)


def leaf(cv, at, ang, size, mat_, line=1):
    cv.part(line=line)
    c = (at[0] + math.cos(ang) * size * 0.6, at[1] + math.sin(ang) * size * 0.6)
    cv.ellipse(c, size, size * 0.42, mat_, ang=ang)
    cv.line(at, (c[0] + math.cos(ang) * size * 0.7, c[1] + math.sin(ang) * size * 0.7), mat_, inten=0.25, decal=True)  # its vein


def rot(p, o, a):
    c, s = math.cos(a), math.sin(a)
    dx, dy = p[0] - o[0], p[1] - o[1]
    return (o[0] + dx * c - dy * s, o[1] + dx * s + dy * c)


def at(o, ang, d):
    return (o[0] + math.cos(ang) * d, o[1] + math.sin(ang) * d)


# ----------------------------------------------------------------------------- its parts
def spring_leg(cv, top, foot, r, mat_, back=False):
    """A leg of coiled spring from under the coat to its foot: one continuous coil (its back half behind, darker),
    then a boot of brass with root toes."""
    n = 6
    dx, dy = foot[0] - top[0], foot[1] - 10 - top[1]
    for i in range(n):
        y0, y1 = i / n, (i + 0.5) / n
        a = (top[0] + dx * y0 - r, top[1] + dy * y0)
        b = (top[0] + dx * y1 + r, top[1] + dy * y1 - 2)
        cv.part(line=1)
        cv.capsule((a[0] + 1, a[1] + 2), (b[0] - 1, b[1] + 2), 1.6, 1.6, BRASS_DK)  # its back half
    for i in range(n):
        y0, y1 = (i + 0.5) / n, (i + 1) / n
        a = (top[0] + dx * y0 + r, top[1] + dy * y0 - 2)
        b = (top[0] + dx * y1 - r, top[1] + dy * y1)
        cv.part(line=1)
        cv.capsule(a, b, 2.4, 2.4, mat_)
    # The boot and its roots.
    fx, fy = foot
    mass(cv, [(fx - 9, fy - 12), (fx + 3, fy - 13), (fx + 10, fy - 6), (fx + 16, fy - 2), (fx + 14, fy + 1), (fx - 10, fy + 1)],
         BRASS_DK if back else BRASS, it=2)
    for k, (ex, ey) in enumerate(((fx + 22, fy + 1), (fx - 16, fy + 1), (fx + 6, fy + 2))):
        limb(cv, [(fx + (8 if k == 0 else -6 if k == 1 else 2), fy - 2), ((fx + ex) / 2, fy), (ex, ey)], [2.2, 1.6, 0.8], ROOT, line=1)


def shears(cv, pivot, aim, opening, length, glow=0.0):
    """Its great shears, the hand become a pivot: two long curved blades `opening` radians apart around `aim`."""
    for side in (-1, 1):
        a = aim + side * opening * 0.5
        bend = -side * 0.08
        tip = at(pivot, a + bend, length)
        mid = at(pivot, a, length * 0.45)
        nx, ny = math.cos(a + math.pi / 2) * side, math.sin(a + math.pi / 2) * side
        back_ = 5.5
        pts = [(pivot[0] + nx * 2.5, pivot[1] + ny * 2.5), (mid[0] + nx * back_, mid[1] + ny * back_), (tip[0], tip[1]),
               (mid[0] - nx * 1.2, mid[1] - ny * 1.2), (pivot[0] - nx * 1.0, pivot[1] - ny * 1.0)]
        cv.part()
        m = cv.poly_mask(pts)
        cv.put(m, volume(m, 0.3), STEEL)
        cv.line((pivot[0] - nx * 0.5, pivot[1] - ny * 0.5), (tip[0] - math.cos(a) * 2, tip[1] - math.sin(a) * 2), STEEL, inten=1.0, decal=True)
        if glow > 0:
            cv.line((mid[0] + nx * 1.0, mid[1] + ny * 1.0), (tip[0], tip[1]), TIME, inten=0.6 + 0.4 * glow, decal=True)
    cv.part()
    cv.disc(pivot, 4.2, BRASS, bias=0.1)
    cv.part(line=False)
    cv.disc(pivot, 1.6, BRASS_DK, flat=0.2)


def head(cv, c, tilt, phase, p, rng, leafm):
    """Its head: a long, hollow mask of brass (a long nose, deep-set dial eyes glowing, a brow drawn down, a slit of a
    mouth), the hands of a clock on its brow, a beard of roots and moss, and a wide gardener's hat of braided brass
    leaves over it all. Facing right, three quarters."""
    R = lambda x, y: rot((c[0] + x, c[1] + y), c, tilt)  # noqa: E731
    em = EYES[phase]
    spin = p.get("spin", 0.0)
    # --- its beard (behind its jaw, hanging over its chest): roots and moss.
    for k, (bx, by, ln, cu) in enumerate(((-7, 14, 34, -0.10), (-2, 19, 40, 0.06), (3, 22, 44, 0.12), (8, 22, 38, 0.18), (12, 18, 30, 0.26),
                                         (-10, 8, 26, -0.18))):
        root = R(bx, by)
        a = math.pi / 2 + cu + tilt * 0.4
        sway = wave(p.seed / 6.0 + 0.2 * k, 1.5)
        pts = [root, at(root, a - 0.15, ln * 0.35), at(root, a + 0.1, ln * 0.7), at(root, a + 0.25 + sway * 0.04, ln)]
        limb(cv, pts, [2.6, 2.2, 1.6, 0.8], ROOT, line=1)
    for k, (mx, my, rr) in enumerate(((-4, 18, 5.5), (5, 21, 6.0), (11, 17, 4.5), (-9, 10, 4.5), (1, 30, 4.0), (8, 34, 3.5))):
        cv.part(line=1)
        cv.ellipse(R(mx, my), rr, rr * 0.75, leafm if phase != 1 else LEAF[1], ang=0.3 * k)
    # --- the mask: long, its cheeks hollow, its long nose forward and down, its jaw.
    mask_pts = [R(x, y) for x, y in ((-12, -12), (2, -15), (11, -12), (14, -5), (15, -1), (27, 10), (25, 12), (15, 10), (14, 14), (12, 20),
                                      (4, 25), (-6, 20), (-11, 10), (-13, -2))]
    m = mass(cv, mask_pts, BRASS, it=1)
    # Its hollow cheek and the shadow under its brow (one light, top left: shade below and behind).
    cv.part(line=False)
    cv.ellipse(R(1, 9), 4.0, 6.0, BRASS, ang=tilt + 0.3, flat=0.42, decal=True)  # a hollow under its cheekbone, in shade
    for x in range(-12, 15):
        q = R(x, -9 + abs(x - 6) * 0.08)
        cv.px_set(q[0], q[1], BRASS_DK, inten=0.25, decal=True)
    # Its sockets, sunk deep; its eyes: dials glowing (the near one bigger, its hands turning; three quarters).
    for ex, ey, er, near in ((7, -4, 4.6, True), (-3, -4, 3.4, False)):
        ec = R(ex, ey)
        cv.part(line=False)
        cv.ellipse(ec, er + 1.6, er + 1.0, HAND, ang=tilt, flat=0.2, decal=True)
        cv.disc(ec, er, em, bias=0.12 + 0.2 * p.glow + (0.15 if phase == 2 else 0.0))
        if near:
            for t in range(8):  # its ticks
                a = t * math.pi / 4
                cv.px_set(ec[0] + math.cos(a) * (er - 0.6), ec[1] + math.sin(a) * (er - 0.6), HAND, inten=0.4)
            hands = [(spin * 1.4 - 0.6, er - 0.8), (spin * 0.25 + 1.9, er - 1.8)]
            if phase == 2:  # racing: its hands a blur
                hands = [(spin * 1.4 - 0.6 + 0.5 * k, er - 0.8) for k in range(4)] + [(spin * 0.25 + 1.9 + 0.6 * k, er - 1.8) for k in range(2)]
            for a, ln in hands:
                cv.line(ec, (ec[0] + math.cos(a) * ln, ec[1] + math.sin(a) * ln), HAND if phase < 2 else TIME, inten=0.05 if phase < 2 else 0.9, decal=True)
            cv.px_set(ec[0], ec[1], HAND, inten=0.05)
    # Its brow, drawn down over its eyes toward its nose (a frown of brass): its eyes lidded, menacing.
    cv.part(line=1)
    cv.capsule(R(-7, -10), R(13, -3), 1.8, 2.8, BRASS_DK)
    # Its mouth: a slit with a grille.
    cv.line(R(8, 15), R(14, 13), HAND, inten=0.05, decal=True)
    for x in (9, 11, 13):
        cv.px_set(*R(x, 14), HAND, inten=0.3, decal=True)
    # The hands of a clock on its brow, under the brim.
    hb = R(1, -11)
    for a, ln in ((spin * 0.3 - 2.2, 7.0), (spin * 0.08 - 0.9, 5.0)):
        cv.line(hb, (hb[0] + math.cos(a + tilt) * ln, hb[1] + math.sin(a + tilt) * ln * 0.5), BRASS_DK if phase < 2 else TIME,
                inten=0.15 if phase < 2 else 0.9, decal=True)
    cv.px_set(hb[0], hb[1], BRASS, inten=1.0, decal=True)
    # --- its hat: a wide brim of braided brass leaves, a rounded crown, a band; leaves along the brim's edge.
    brim_c = R(2, -15)
    crown = [R(x, y) for x, y in ((-15, -16), (-14, -26), (-8, -34), (2, -37), (12, -33), (16, -24), (16, -16))]
    cm = mass(cv, crown, BRASS_DK, it=2, bias=0.1)
    for k in range(-4, 6):  # its braid: diagonal strands
        a0, b0 = R(-14 + 4 * k, -17), R(-8 + 4 * k, -35)
        cv.line(a0, b0, BRASS, inten=0.9, decal=True)
        cv.line((a0[0] + 1, a0[1]), (b0[0] + 1, b0[1]), BRASS_DK, inten=0.2, decal=True)
    cv.part(line=1)
    band = [R(x, y) for x, y in ((-15, -18), (16, -18), (16, -15), (-15, -15))]
    mb = cv.poly_mask(band)
    cv.put(mb, volume(mb, 0.4), COAT_DK)
    brim = [R(x, y) for x, y in ((-34, -13), (-20, -19), (0, -21), (22, -19), (38, -14), (36, -10), (18, -12), (0, -13), (-18, -11), (-32, -9))]
    mass(cv, brim, BRASS, it=2)
    for k in range(9):  # brass leaves at its edge
        x = -32 + 9 * k
        q = R(x, -10 - (2 if k % 2 else 0))
        leaf(cv, q, tilt + (math.pi / 2 + 0.7 if x < 0 else math.pi / 2 - 0.7) + 0.1 * (k % 3 - 1), 5.0, BRASS)
    # The shadow of its brim on its face.
    for x in range(-11, 15):
        q = R(x, -11)
        cv.px_set(q[0], q[1], BRASS_DK, inten=0.1, decal=True)
    if phase == 0:  # a sprig in its band
        leaf(cv, R(-10, -18), tilt - math.pi / 2 - 0.7, 6.0, leafm)
        leaf(cv, R(-8, -18), tilt - math.pi / 2 - 0.2, 5.0, leafm)
    if phase == 1:  # brambles over its hat and through its beard
        brambles(cv, [R(-34, -11), R(-20, -24), R(-4, -38), R(12, -34), R(20, -22), R(36, -12)], rng, r0=2.6)
        brambles(cv, [R(-10, 10), R(-4, 26), R(4, 36), R(12, 30)], rng, r0=2.2)
    if phase == 2:  # sparks of time leaking from its eyes
        for k in range(6):
            a = k * 1.05 + spin
            q = R(7 + math.cos(a) * 8, -4 + math.sin(a) * 7)
            cv.px_set(q[0], q[1], TIME, inten=0.9)
    return cm


def brambles(cv, pts, rng, thorns=True, r0=3.4):
    """A bramble: a twisting stem of bark along `pts`, thorns along it."""
    radii = [r0 * (1.0 - 0.6 * k / max(1, len(pts) - 1)) + 0.8 for k in range(len(pts))]
    limb(cv, pts, radii, BARK, line=1)
    if not thorns:
        return
    for k in range(1, len(pts)):
        a, b = pts[k - 1], pts[k]
        t = rng.uniform(0.3, 0.7)
        q = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
        d = math.atan2(b[1] - a[1], b[0] - a[0]) + (math.pi / 2 if k % 2 else -math.pi / 2) + rng.uniform(-0.4, 0.4)
        ln = 4.0 + 3.0 * rng.uniform()
        cv.part(line=1)
        cv.poly([(q[0] - math.sin(d) * 1.4, q[1] + math.cos(d) * 1.4), (q[0] + math.sin(d) * 1.4, q[1] - math.cos(d) * 1.4),
                 (q[0] + math.cos(d) * ln, q[1] + math.sin(d) * ln)], THORN, bevel=0.8, base=0.7)


# ----------------------------------------------------------------------------- the figure
def skeleton(p):
    """Its joints for pose `p` (k: crouch 0..1, lift: px off the ground, lean: radians forward, stride -1..1, arm: the
    angle of its shears' arm, fore: its forearm's, aim: its blades', open 0..1, sow 0..1 of its root hand)."""
    hx, hy = center(p)
    crouch = max(0.0, min(1.0, p.get("crouch", 0.0)))
    lift = p.get("lift", 0.0)
    lean = p.get("lean", 0.0) + p.tilt
    hip = (hx, hy + 18 * crouch - lift)
    j = {"hip": hip, "lean": lean, "crouch": crouch, "lift": lift}

    def L(x, y):  # local (its stoop built in) -> frame
        return rot((hip[0] + x * S, hip[1] + y * S), hip, lean)

    j["L"] = L
    stride = p.get("stride", 0.0)
    j["foot_b"] = (hx - 16 - 12 * stride, GY - 2 - max(0.0, -stride) * 6 - lift * 0.7)
    j["foot_f"] = (hx + 18 + 12 * stride, GY - 2 - max(0.0, stride) * 6 - lift * 0.7)
    j["knee_b"] = L(-8, 14)
    j["knee_f"] = L(12, 12)
    j["chest"] = L(14, -50)       # its window (its balance wheel)
    j["sh_f"] = L(10, -72)        # its shears' shoulder (the front of its hump)
    j["sh_b"] = L(-14, -76)       # its root hand's shoulder
    j["neck"] = L(16, -82)
    j["head"] = L(22, -100)       # its head over its stooped shoulders, a little forward
    arm = p.get("arm", 1.15)
    fore = p.get("fore", 0.95)
    j["el_f"] = at(j["sh_f"], arm + lean, 30)
    j["wr_f"] = at(j["el_f"], fore + lean, 28)
    j["aim"] = p.get("aim", 1.05) + lean
    sow = p.get("sow", 0.0)
    ba = 1.85 - 0.75 * sow
    j["el_b"] = at(j["sh_b"], ba + lean, 28)
    j["wr_b"] = at(j["el_b"], ba - 0.3 - 0.5 * sow + lean, 26)
    return j


# Its coat (local, its hip at 0, 0): a high collar, a stooped back (its hump the highest point), a sunken chest, a belt,
# its skirt to the knees, two tails flaring behind cut like leaves.
COAT_UPPER = [(22, -80), (30, -66), (29, -50), (26, -36), (24, -22), (-26, -20), (-32, -38), (-38, -58), (-34, -76), (-22, -90), (-6, -94), (10, -88)]
COAT_SKIRT = [(24, -24), (27, -8), (31, 8), (34, 18), (22, 22), (10, 18), (-2, 22), (-14, 18), (-26, 24), (-40, 28), (-46, 20), (-38, 6),
              (-32, -10), (-28, -24)]


def draw(p, phase):
    """One frame of the gardener in `phase` (0..2) for pose `p` (see skeleton)."""
    cv = TCanvas(W, H)
    j = skeleton(p)
    L = j["L"]
    rng = np.random.RandomState(SEED + 17 * phase)
    leafm = LEAF[phase]
    spin = p.get("spin", 0.0) + p.seed * (0.9 if phase == 2 else 0.3)
    p.k["spin"] = spin
    sow = p.get("sow", 0.0)
    lean = j["lean"]
    # --- its mainspring (phase 3), sprung out of its back and uncoiling behind it.
    if phase == 2:
        o = L(-22, -62)
        turn = spin * 0.6
        pts = []
        for k in range(56):
            t = k / 55.0
            r = 5 + 40 * t
            a = turn + t * 2.7 * math.pi
            pts.append((o[0] - 18 * t + math.cos(a) * r, o[1] - 12 * t + math.sin(a) * r * 0.8))
        cv.part(line=1)
        cv.chain(pts, [2.8] * len(pts), BRASS)
        for q in pts[36::3]:
            cv.px_set(q[0], q[1], TIME, inten=0.9, decal=True)

    def root_arm():
        limb(cv, [j["sh_b"], j["el_b"]], [6.0, 5.0], COAT_DK)
        limb(cv, [j["el_b"], j["wr_b"]], [4.2, 3.4], BRASS_DK)
        d = math.atan2(j["wr_b"][1] - j["el_b"][1], j["wr_b"][0] - j["el_b"][0])
        for f in range(4):
            a = d + (-0.7 + 0.45 * f) * (1.0 + 0.7 * sow)
            limb(cv, [j["wr_b"], at(j["wr_b"], a + 0.2, 6), at(j["wr_b"], a - 0.1, 12 + 2 * (f % 2))], [2.0, 1.5, 0.7], ROOT, line=1)

    # --- its root hand (behind it unless it flings its seeds), its legs of springs (the far one darker).
    root_arm()  # always behind it: its seeds fly out in front of its coat
    spring_leg(cv, j["knee_b"], j["foot_b"], 6.5, BRASS_DK, back=True)
    spring_leg(cv, j["knee_f"], j["foot_f"], 7.0, BRASS)
    # --- phase 2: a hedge of brambles grown over its back and its shoulders (bigger, bristling).
    if phase == 1:
        hedge = [L(x, y) for x, y in ((-18, -98), (-2, -108), (16, -104), (24, -94), (6, -86), (-22, -80), (-40, -62), (-46, -36), (-44, -10),
                                      (-52, 12), (-54, 30), (-42, 26), (-36, 0), (-36, -40), (-30, -70))]
        mass(cv, hedge, BARK, it=2)
        for k in range(20):
            y = -100 + k * 6.6
            x = -40 - 0.08 * abs(y + 40) + rng.uniform(-4, 3)
            a0 = L(x, y)
            d = math.pi + rng.uniform(-1.4, 0.9) + lean
            ln = 7 + 7 * rng.uniform()
            cv.part(line=1)
            cv.poly([(a0[0] - 2.0 * math.sin(d), a0[1] + 2.0 * math.cos(d)), (a0[0] + 2.0 * math.sin(d), a0[1] - 2.0 * math.cos(d)), at(a0, d, ln)],
                    THORN, bevel=0.8, base=0.7)
        for k in range(6):
            leaf(cv, L(-40 + 2 * k, -84 + 18 * k), math.pi + 0.5 - 0.25 * k + lean, 6.0, leafm)
    # --- its coat: the skirt and its tails, then the upper coat over it, a belt between them.
    tails = COAT_SKIRT if phase != 2 else COAT_SKIRT[:9] + [(-24, 18), (-34, 22), (-36, 8), (-30, -4), (-32, -10), (-28, -24)]
    mass(cv, [L(x, y) for x, y in tails], COAT, it=2, bias=-0.06)
    for x0 in (-30, -14, 4, 20):  # the folds of its skirt
        a, b = L(x0 + 2, -16), L(x0 - (4 if x0 < 0 else -2), 18)
        cv.line(a, b, COAT_DK, inten=0.35, decal=True)
        cv.line((a[0] + 1, a[1]), (b[0] + 1, b[1]), COAT, inten=0.9, decal=True)
    upper = COAT_UPPER if phase != 2 else COAT_UPPER[:6] + [(-32, -38), (-30, -50), (-38, -58), (-30, -66), (-34, -76), (-22, -90), (-6, -94), (10, -88)]
    up_mask = mass(cv, [L(x, y) for x, y in upper], COAT, it=2, flat=0.12)
    # Its front: the opening of the coat (a darker edge), brass buttons along it.
    front = [L(23, -82), L(29, -66), L(27, -48), L(24, -30)]
    for a, b in zip(front, front[1:]):
        cv.line(a, b, COAT_DK, inten=0.2, decal=True)
    for k in range(4):
        q = L(25 - 0.5 * k, -76 + 13 * k)
        cv.part(line=False)
        cv.disc(q, 1.6, BRASS, bias=0.15, decal=True)
    # Leaves sewn on it like scales, row under row (its hump and its back): a lit upper edge, a shadow under each.
    for row in range(5):
        for col in range(4):
            x, y = -30 + col * 13 + (6 if row % 2 else 0), -84 + row * 13
            q = L(x, y)
            if not up_mask[int(min(H - 1, max(0, q[1]))), int(min(W - 1, max(0, q[0])))]:
                continue
            for s_ in range(-6, 7):
                dy = (s_ * s_) * 0.12
                cv.px_set(q[0] + s_, q[1] + 4 - dy, COAT_DK, inten=0.3, decal=True)
                cv.px_set(q[0] + s_, q[1] + 3 - dy, COAT, inten=1.0 if s_ < 1 else 0.75, decal=True)
            cv.px_set(q[0], q[1] - 2, COAT_DK, inten=0.5, decal=True)  # the leaf's vein
            cv.px_set(q[0], q[1], COAT_DK, inten=0.5, decal=True)
    # The shadow of its hump over its belt (ambient).
    for k in range(-26, 26, 1):
        q = L(k, -24)
        cv.px_set(q[0], q[1], COAT_DK, inten=0.45, decal=True)
    if phase == 2:
        # Leaves of its coat gone: its gears show.
        for gx, gy in ((-14, -56), (-28, 6), (6, 4)):
            q = L(gx, gy)
            cv.part(line=False)
            cv.disc(q, 6.0, BRASS_DK, flat=0.2, decal=True)
            for t in range(8):
                a = t * math.pi / 4 + spin * 0.5
                cv.px_set(q[0] + math.cos(a) * 5.0, q[1] + math.sin(a) * 5.0, BRASS, inten=0.9, decal=True)
                cv.px_set(q[0] + math.cos(a) * 6.3, q[1] + math.sin(a) * 6.3, BRASS, inten=0.6, decal=True)
            cv.disc(q, 2.0, BRASS, decal=True)
    # Its belt of brass and its buckle.
    cv.part()
    belt = [L(-28, -26), L(26, -27), L(26, -20), L(-28, -18)]
    m = cv.poly_mask(belt)
    cv.put(m, volume(m, 0.3), BRASS)
    bk = L(22, -23)
    cv.part(line=1)
    cv.ellipse(bk, 4.0, 5.0, BRASS, ang=lean)
    cv.part(line=False)
    cv.ellipse(bk, 1.8, 2.8, BRASS_DK, ang=lean, flat=0.2)
    # Leaves at the hem of its skirt and its tails, the vines spilling out of its seams.
    for k, (hx, hy) in enumerate(((-40, 26), (-28, 24), (-16, 20), (-4, 22), (8, 20), (20, 22), (30, 18))):
        leaf(cv, L(hx, hy), math.pi / 2 + 0.25 * (k % 3 - 1) + lean, 6.0, leafm)
    vines = [[L(28, -62), L(38, -56), L(37, -44), L(42, -36)], [L(32, 10), L(39, 20), L(36, 32)], [L(-34, -8), L(-44, -2), L(-42, 10)]]
    for k, v in enumerate(vines):
        limb(cv, v, [2.2, 1.8, 1.4, 1.0][:len(v)], VINE, line=1)
        leaf(cv, v[-1], 1.2 + 0.6 * k + lean, 5.0, leafm)
        leaf(cv, v[1], -0.4 + 1.2 * (k % 2) + lean, 4.4, leafm)
    # Its collar: a ring of brass where its neck comes out of its hump.
    cv.part()
    cv.ellipse(L(18, -80), 5.0 * S, 8.0 * S, BRASS, ang=lean + 0.5)
    # --- sowing: its root hand swung round in front of its belly, its fingers flung open (the seeds fly from it).
    if sow >= 0.6:
        hp = L(30 + 10 * sow, -16 - 6 * sow)
        j["sow_hand"] = hp
        limb(cv, [L(18, -30), hp], [4.2, 3.6], BRASS_DK)
        for f in range(4):
            a = -0.9 + 0.38 * f + lean
            limb(cv, [hp, at(hp, a + 0.2, 6), at(hp, a - 0.15, 12 + 2 * (f % 2))], [2.0, 1.5, 0.7], ROOT, line=1)
    # --- the window of its chest: a bezel of brass, its balance wheel beating behind the glass.
    wc = j["chest"]
    wheel = WHEEL[phase]
    cv.part()
    cv.disc(wc, 9.5, BRASS)
    cv.part(line=False)
    cv.disc(wc, 7.4, BRASS_DK, flat=0.3)
    cv.disc(wc, 6.4, wheel, bias=0.1 + 0.15 * p.glow)
    cv.disc(wc, 4.2, BRASS_DK, flat=0.25)
    for s in range(3):
        a = spin * 1.3 + s * 2.094
        cv.line(wc, at(wc, a, 5.6), wheel, inten=0.95, decal=True)
    cv.part(line=1)
    cv.disc(wc, 1.6, BRASS)
    # --- phase 2: brambles climbing it: up its back, around its belt, over its shoulder.
    if phase == 1:
        brambles(cv, [L(-46, 26), L(-36, 4), L(-40, -18), L(-32, -42), L(-24, -66), L(-8, -92), L(10, -98)], rng)
        brambles(cv, [L(-34, -16), L(-18, -24), L(-2, -18), L(14, -26), L(28, -20)], rng, r0=2.8)
        brambles(cv, [L(-8, -96), L(8, -98), L(20, -88), L(28, -74)], rng, r0=2.6)
    # --- its neck (brass rings out of its collar) and its head: its mask, its beard, its hat.
    hd = j["head"]
    nk = [j["neck"], (hd[0] - 4, hd[1] + 12)]
    limb(cv, nk, [6.0, 5.0], BRASS_DK)
    for k in range(1, 3):
        q = (nk[0][0] + (nk[1][0] - nk[0][0]) * k / 3, nk[0][1] + (nk[1][1] - nk[0][1]) * k / 3)
        cv.part(line=1)
        cv.ellipse(q, 5.8, 2.0, BRASS, ang=lean)
    head(cv, hd, lean * 0.5 + p.get("nod", 0.0), phase, p, rng, leafm)
    # --- its shears' arm (in front): a sleeve of its coat under a shoulder plate of brass, a forearm of brass, the hand
    # become the pivot of its shears.
    limb(cv, [j["sh_f"], j["el_f"]], [7.5, 6.4], COAT)
    fa = math.atan2(j["wr_f"][1] - j["el_f"][1], j["wr_f"][0] - j["el_f"][0])
    ua = math.atan2(j["el_f"][1] - j["sh_f"][1], j["el_f"][0] - j["sh_f"][0])
    sh = j["sh_f"]
    plate = [at(sh, ua + 1.9, 10), at(sh, ua + 0.9, 11), at(sh, ua, 9), at(sh, ua - 1.0, 10), at(sh, ua - 2.2, 8), at(sh, ua + 3.0, 7)]
    mass(cv, plate, BRASS, it=2)
    limb(cv, [j["el_f"], j["wr_f"]], [5.4, 4.6], BRASS)
    for k in range(3):  # the cuff of its sleeve: leaves
        leaf(cv, j["el_f"], fa + 2.5 + 0.5 * k, 5.0, leafm)
    if phase == 1:
        brambles(cv, [j["sh_f"], ((j["sh_f"][0] + j["el_f"][0]) / 2 + 3, (j["sh_f"][1] + j["el_f"][1]) / 2), j["el_f"], j["wr_f"]], rng, r0=2.6)
    pivot = at(j["wr_f"], fa, 5)
    opening = 0.1 + 1.0 * max(0.0, min(1.0, p.get("open", 0.15)))
    shears(cv, pivot, j["aim"], opening, 76.0, glow=1.0 if phase == 2 else 0.0)
    img = cv.render(outline=True)
    img = antialias(img)
    return post(img, p, phase, j)


def trim(img):
    """Nothing under its ground line nor on the frame's border."""
    img[GY + 3:, :, :] = 0
    img[:2, :, :] = 0
    img[:, :2, :] = 0
    img[:, -2:, :] = 0
    return img


def antialias(img):
    """Hand-picked anti-aliasing: an outline pixel in an inner corner of the drawing (two of its neighbours drawn, not
    outline) takes the middle of the outline and their colour."""
    out = img.copy()
    a = img[:, :, 3] > 0
    ol = a & (np.abs(img[:, :, :3].astype(np.int32) - np.array(OUTLINE[:3])).sum(2) < 12)
    body = a & ~ol
    cnt = np.zeros(a.shape, np.int32)
    acc = np.zeros(img.shape[:2] + (3,), np.float32)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        nb = np.roll(np.roll(body, dy, 0), dx, 1)
        col = np.roll(np.roll(img[:, :, :3].astype(np.float32), dy, 0), dx, 1)
        cnt += nb
        acc += col * nb[:, :, None]
    sel = ol & (cnt >= 2)
    mix = (acc[sel] / cnt[sel][:, None]) * 0.45 + np.array(OUTLINE[:3], np.float32) * 0.55
    out[sel, :3] = mix.astype(np.uint8)
    return out


def post(img, p, phase, j):
    hip = j["hip"]
    out = img
    rng = np.random.RandomState(SEED + p.seed * 7 + phase * 131)
    a = out[:, :, 3] > 0
    if phase == 2 and p.fade < 0.5:
        # Afterimages of its speed: two faint copies behind it, cyan.
        trail = np.zeros_like(out)
        for k, (dx, al) in enumerate(((-6, 44), (-12, 20))):
            g = np.roll(a, dx, axis=1)
            g[:, dx:] = False
            trail[g & ~a & (trail[:, :, 3] == 0)] = (143, 255, 240, al)
        out = np.where(trail[:, :, 3:4] > 0, trail, out).astype(np.uint8)
        for _ in range(5):  # streaks
            y = int(rng.uniform(hip[1] - 110, hip[1] + 40))
            x0 = int(rng.uniform(hip[0] - 70, hip[0] - 30))
            for x in range(x0, x0 + int(rng.uniform(10, 26))):
                if 0 <= x < W and 0 <= y < H and out[y, x, 3] == 0:
                    out[y, x] = (143, 255, 240, 120)
    elif p.fade < 0.9:
        # Half there: a faint double of its edge, a pixel off.
        ghost = np.zeros_like(out)
        g = np.roll(a, 2 if p.seed % 2 == 0 else -2, axis=1)
        g[:, :3] = False
        g[:, -3:] = False
        ghost[g & ~a] = GHOST[phase]
        out = np.where(ghost[:, :, 3:4] > 0, ghost, out).astype(np.uint8)
    if p.fade < 0.6:
        out = halo(out, AURA[phase], 0.05 + 0.04 * phase + 0.08 * p.glow, SEED + p.seed + 37 * phase, rings=1, floor=GY)
    if p.fade < 0.5:
        for _ in range(4 + 4 * phase):  # pollen (its last phase: motes of time)
            col = (C("#c8ffb0") if rng.uniform() < 0.5 else C("#fff0b8")) if phase < 2 else (C("#8ffff0") if rng.uniform() < 0.6 else C("#ffffff"))
            _blob(out, int(rng.uniform(hip[0] - 60, hip[0] + 70)), int(rng.uniform(hip[1] - 130, GY - 10)), 1, col)
    if p.get("seeds", 0.0) > 0:
        # Seeds flung broadcast, in an arc in front of it.
        s = p.get("seeds", 0.0)
        o = j.get("sow_hand", (j["chest"][0] + 18, j["chest"][1] + 14))
        for k in range(14):
            t = (k + 1) / 14.0
            x = o[0] + 10 + 90 * t * s
            y = o[1] - 26 * math.sin(t * math.pi) * s + 30 * t * t * s + rng.uniform(-3, 3)
            _blob(out, int(x), int(y), 1, C("#ffe9a0") if k % 3 else C("#8ad870"))
    if p.get("smear", 0.0) > 0:
        # The arc of its blow: a pale smear along the path of its blades' tips.
        s = p.get("smear", 0.0)
        c = j["wr_f"]
        for k in range(40):
            ang = -2.0 + 3.2 * k / 39.0
            for rr in (58, 62, 66):
                x, y = int(c[0] + math.cos(ang) * rr), int(c[1] + math.sin(ang) * rr)
                if 0 <= x < W and 0 <= y < H and out[y, x, 3] == 0:
                    out[y, x] = (235, 245, 255, int(150 * s * (0.4 + 0.6 * k / 39.0)))
    if p.burst > 0:
        sparks(out, (hip[0] + 50, hip[1] - 50), 40 + 40 * p.burst, int(10 + 14 * p.burst), [C("#ffffff"), C("#8fe8a0"), C("#ffd27a")] if phase < 2 else
               [C("#ffffff"), C("#8ffff0"), C("#39d8f0")], SEED + p.seed, squash=0.6)
    if p.dust > 0:
        for _ in range(int(18 * p.dust)):
            _blob(out, int(rng.uniform(hip[0] - 50, hip[0] + 60)), int(GY - rng.uniform(0, 10)), 1 + int(rng.uniform(0, 2)), C("#b89a6a"))
    if p.fade > 0:
        al = out[:, :, 3].astype(np.float32) * max(0.0, 1.0 - p.fade)
        out[:, :, 3] = al.astype(np.uint8)
    out = flash(out, p.flash)
    return trim(out)


# ----------------------------------------------------------------------------- clips
def idle():
    return [Pose(dy=wave(i / 6, 1.5), lean=wave(i / 6, 0.02), open=0.12 + 0.05 * abs(wave(i / 6)), aim=1.05 + wave(i / 6, 0.03),
                 spin=i * 0.5, glow=0.3 * abs(wave(i / 6)), seed=i) for i in range(6)]


def move():
    return [Pose(dy=-abs(wave(i / 6, 3.0)), stride=wave(i / 6, 1.0), lean=0.08 + wave(i / 6, 0.03), arm=1.15 + wave(i / 6, 0.12),
                 fore=0.95 + wave(i / 6, 0.1), aim=1.0 + wave(i / 6, 0.1), open=0.15, spin=i * 0.6, sow=0.15 + 0.1 * wave(i / 6, 1.0),
                 seed=10 + i) for i in range(6)]


def telegraph():
    # It gathers: crouched, its torso turned back, its shears wound back over its shoulder, wide open.
    out = []
    for i, k in enumerate((0.0, 0.3, 0.6, 0.85, 1.0)):
        out.append(Pose(crouch=0.35 * k, lean=-0.22 * k, arm=1.15 - 3.45 * k, fore=0.95 - 3.7 * k, aim=1.05 - 3.45 * k, open=0.15 + 0.85 * k,
                        glow=k, seed=20 + i))
    return out


def attack():
    # The blow: a great arc over and down in front of it, its torso twisting forward, the blades closing.
    seq = [(-2.3, -2.75, -2.4, 0.9, -0.15, 0.3, 0.0), (-1.0, -1.1, -0.9, 0.6, 0.15, 0.2, 0.6), (0.35, 0.2, 0.25, 0.05, 0.32, 0.1, 1.0),
           (0.55, 0.45, 0.5, 0.05, 0.25, 0.05, 0.4), (0.9, 0.75, 0.85, 0.12, 0.1, 0.0, 0.0)]
    return [Pose(arm=a, fore=f, aim=m, open=o, lean=l, crouch=c, smear=s, burst=s * 0.8 if i == 2 else 0.0, seed=30 + i)
            for i, (a, f, m, o, l, c, s) in enumerate(seq)]


def telegraph_special():
    # Crouched on its springs, ready to leap.
    return [Pose(crouch=k, lean=0.25 * k, arm=1.15 - 0.6 * k, fore=0.95 - 0.5 * k, aim=0.6 - 0.4 * k, open=0.15, glow=0.5 * k, sow=0.3 * k,
                 seed=40 + i) for i, k in enumerate((0.0, 0.3, 0.6, 0.85, 1.0))]


def special():
    # Released: off the ground, its springs stretched, its coat flaring.
    return [Pose(lift=26 - 6 * (i % 2), crouch=0.0, lean=-0.1, arm=-0.6, fore=-0.9, aim=-0.5, open=0.4, sow=0.6, burst=0.3 + 0.2 * (i % 2),
                 dust=0.5 if i == 0 else 0.0, seed=50 + i) for i in range(4)]


def summon():
    # Sowing: it leans and flings its seeds broadcast with its root hand.
    return [Pose(lean=0.3 * k, crouch=0.2 * k, sow=k, seeds=max(0.0, k - 0.3) / 0.7 if i >= 2 else 0.0, arm=1.15 + 0.3 * k, aim=1.2, open=0.15,
                 glow=0.4 * k, seed=60 + i) for i, k in enumerate((0.0, 0.35, 0.7, 1.0, 0.75))]


def hurt():
    return [Pose(dx=-6, lean=-0.18, open=0.4, arm=1.5, flash=0.55, squint=1.0, seed=70), Pose(dx=-3, lean=-0.08, open=0.25, arm=1.3, flash=0.2, seed=71)]


def roar():
    seq = [0.2, 0.6, 1.0, 1.0, 0.7, 0.3]
    return [Pose(lean=-0.3 * k, arm=1.15 - 2.0 * k, fore=0.95 - 2.2 * k, aim=1.05 - 2.4 * k, open=0.3 + 0.7 * k, sow=0.7 * k, glow=k,
                 burst=k if i in (2, 3) else 0.2 * k, flash=0.3 if i == 2 else 0.0, squint=1.0 if i in (2, 3) else 0.0, seed=80 + i)
            for i, k in enumerate(seq)]


def death():
    out = []
    for i in range(10):
        t = i / 9
        out.append(Pose(dy=min(20.0, 26 * t), dx=-6 * t, lean=0.5 * t, crouch=min(1.0, t * 1.4), arm=1.15 + 0.5 * t, aim=1.4 + 0.3 * t, open=0.8 * t,
                        fade=min(1.0, t * 1.15), flash=0.4 if i == 1 else 0.0, burst=0.6 if i == 2 else 0.0, dust=0.8 if i >= 6 else 0.0, seed=90 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("move", move, dict(fps=8, loop=True)),
    ("telegraph", telegraph, dict(durations=T(0.1, 0.1, 0.12, 0.14, 0.2), loop=False)),
    ("attack", attack, dict(durations=T(0.06, 0.08, 0.16, 0.14, 0.16), loop=False, events=[(2, "impact")])),
    ("telegraph_special", telegraph_special, dict(durations=T(0.1, 0.1, 0.12, 0.14, 0.2), loop=False)),
    ("special", special, dict(fps=10, loop=True)),
    ("summon", summon, dict(durations=T(0.12, 0.12, 0.14, 0.16, 0.16), loop=False)),
    ("hurt", hurt, dict(durations=T(0.08, 0.14), loop=False)),
    ("roar", roar, dict(durations=T(0.12, 0.12, 0.12, 0.14, 0.16, 0.2), loop=False)),
    ("death", death, dict(durations=T(0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.4), loop=False)),
]


# ----------------------------------------------------------------------------- weak points, the knot
def weak_frames(kind):
    """Its balance wheel (a ring of brass, its spokes and hairspring glowing), a spring of its legs (a coil of
    brass, its light running along it), or the knot of a vine that seizes a player (twisted stems and thorns):
    idle, hurt, breaking."""
    fw, fh = {"balancier": (48, 48), "ressort": (32, 48), "noeud": (48, 48)}[kind]
    ramp = [C(h) for h in ("#ffffff", "#fff2c0", "#ffd27a", "#8fe8a0")]

    def one(t, crack=0.0, scale=1.0, fl=0.0):
        cv = TCanvas(fw, fh)
        cx, cy = fw / 2, fh / 2
        if kind == "balancier":
            cv.part()
            cv.tdisc((cx, cy), 19.0 * scale, BRASS_DK)
            cv.part(line=False)
            cv.tdisc((cx, cy), 16.5 * scale, WHEEL[0], bias=0.05 + 0.15 * abs(math.sin(t * math.pi)))
            cv.tdisc((cx, cy), 12.0 * scale, BRASS_DK, flat=0.25)
            for s in range(4):
                a = t * 2 * math.pi / 4 + s * math.pi / 2
                cv.tline((cx, cy), (cx + math.cos(a) * 13 * scale, cy + math.sin(a) * 13 * scale), WHEEL[0], inten=0.95, decal=True)
            for s in range(18):
                a = t * 3.0 + s * 0.55
                r = (2 + s * 0.55) * scale
                cv.tpx((cx + math.cos(a) * r, cy + math.sin(a) * r), WHEEL[0], inten=0.8, decal=True)
            cv.part(line=1)
            cv.tdisc((cx, cy), 3.0 * scale, BRASS)
        elif kind == "ressort":
            for i in range(8):
                y = 6 + i * 5.0 + 1.5 * math.sin(t * 2 * math.pi) * (i / 7)
                cv.part(line=1)
                cv.tellipse((cx, y), 11.0 * scale, 2.8, BRASS if i % 2 == 0 else BRASS_DK)
            cv.part(line=False)
            k = int(t * 8) % 8
            cv.tellipse((cx, 6 + k * 5.0), 7.0 * scale, 1.4, WHEEL[0], bias=0.2)
        else:
            for j in range(3):
                a0 = j * 2.1 + t * 0.8
                pts = [(cx + math.cos(a0 + s * 0.9) * (14 - 2 * s) * scale, cy + 4 + math.sin(a0 + s * 0.9) * (10 - s) * scale) for s in range(5)]
                cv.part(line=1)
                cv.tchain(pts, [4.0, 3.6, 3.0, 2.4, 1.6], VINE if j != 1 else ROOT)
            for j in range(6):
                a = j * 1.05 + 0.3
                bx, by = cx + math.cos(a) * 13 * scale, cy + 4 + math.sin(a) * 9 * scale
                cv.part(line=1)
                cv.tpoly([(bx - 2, by), (bx + 2, by), (bx + math.cos(a) * 6, by + math.sin(a) * 6)], THORN, bevel=0.8)
            leaf(cv, (cx + 6, cy - 6), -0.9, 6.0, LEAF[0])
        if crack:
            cv.tline((fw // 2 - 7, fh // 2 - 6), (fw // 2 + 6, fh // 2 + 7), TIME if kind != "noeud" else THORN, inten=0.9, decal=True)
        return flash(cv.render(outline=True), fl)

    idle_f = [one(i / 6) for i in range(6)]
    hurt_f = [one(0.1, 1.0, 1.0, 0.6), one(0.2, 1.0)]
    death_f = []
    for i in range(6):
        img = one(0.3, 1.0, 1.0 - 0.15 * i, 0.4) if i < 2 else np.zeros((fh, fw, 4), np.uint8)
        t = (i + 1) / 6
        for k in range(8):
            ang = k / 8 * 2 * math.pi + 0.3
            d = 4 + (min(fw, fh) // 2 - 5) * t
            col = ramp[(k + i) % 4] if kind != "noeud" else (C("#8fe8a0") if k % 2 else C("#c08050"))
            _blob(img, int(fw / 2 + math.cos(ang) * d), int(fh / 2 + math.sin(ang) * d), 1 if i > 3 else 2, col if i < 5 else C("#5e3c1c"))
        death_f.append(img)
    return pack([("idle", idle_f, dict(fps=8, loop=True)), ("hurt", hurt_f, dict(durations=T(0.06, 0.1), loop=False)),
                 ("death", death_f, dict(durations=T(0.06, 0.06, 0.08, 0.08, 0.1, 0.12), loop=False))], fw, fh, columns=6)


# ----------------------------------------------------------------------------- its rules
FW, FH = FX_W, FX_H  # the kit's effects frames (48x144, bottom-centre pivot)


def fx_frames():
    """Its winding keys (the rules' vents: a key of brass on a planter, stopped (closed), turning and glowing to be
    held (open), sap rising (warn), a jet of sap (jet)); a seed sprouting on its mark (seed); a vine bursting up
    (vine_grow) and standing, its top a platform of leaves (vine); the brambles' wall (bramble, tiled along it)."""
    cx = FW // 2
    sap = mat("jd_sap", ["#ffffff", "#e6ffd8", "#8fe8a0", "#3fa85a"], emissive=True, outline=None)

    def key(turn, glow, seed=0):
        cv = TCanvas(FW, FH)
        cv.part()  # the planter
        cv.tpoly([(cx - 20, FH - 1), (cx - 16, FH - 14), (cx + 16, FH - 14), (cx + 20, FH - 1)], BRASS_DK, bevel=1.5, base=0.6)
        cv.part(line=1)
        cv.tellipse((cx, FH - 14), 17.0, 3.0, ROOT)
        cv.part()  # the stem of the key
        cv.tcapsule((cx, FH - 14), (cx, FH - 40), 3.0, 3.0, BRASS)
        # The bow of the key, seen turning (its width follows the angle).
        wdt = 4.0 + 10.0 * abs(math.cos(turn))
        cv.part()
        cv.tellipse((cx - wdt * 0.55, FH - 46), wdt * 0.5, 7.0, BRASS)
        cv.tellipse((cx + wdt * 0.55, FH - 46), wdt * 0.5, 7.0, BRASS)
        cv.part(line=False)
        cv.tellipse((cx - wdt * 0.55, FH - 46), max(1.0, wdt * 0.25), 3.5, BRASS_DK, flat=0.2)
        cv.tellipse((cx + wdt * 0.55, FH - 46), max(1.0, wdt * 0.25), 3.5, BRASS_DK, flat=0.2)
        cv.part(line=1)
        cv.tdisc((cx, FH - 46), 3.5, BRASS)
        leaf(cv, (cx - 12, FH - 15), -2.6, 5.0, LEAF[0])
        leaf(cv, (cx + 12, FH - 15), -0.5, 5.0, LEAF[0])
        if glow > 0:
            cv.part(line=False)
            cv.tdisc((cx, FH - 46), 2.0, sap, bias=0.2 * glow)
        img = cv.render(outline=True)
        if glow > 0:
            img = halo(img, C("#ffd27a"), 0.25 * glow, SEED + 800 + seed)
        return img

    def rising(k, seed):
        img = key(0.3 * seed, 0.4, seed)
        rng = np.random.RandomState(SEED + 810 + seed)
        top = int(FH - 52 - 60 * k)
        for _ in range(int(8 + 26 * k)):
            _blob(img, int(rng.uniform(cx - 8, cx + 8)), int(rng.uniform(top, FH - 48)), 1, C("#8fe8a0") if rng.uniform() < 0.6 else C("#e6ffd8"))
        return img

    def jet(i):
        img = key(0.9 * i, 0.8, 30 + i)
        rng = np.random.RandomState(SEED + 830 + i)
        for _ in range(110):
            y = int(rng.uniform(4, FH - 50))
            spread = 3 + (FH - 50 - y) * 0.06
            _blob(img, int(cx + rng.uniform(-spread, spread)), y, 1 + int(rng.uniform(0, 2)), C("#e6ffd8") if rng.uniform() < 0.4 else C("#8fe8a0"))
        return img

    def seed_frame(k, i):
        cv = TCanvas(FW, FH)
        cv.part()
        cv.tellipse((cx, FH - 4), 5.0, 3.5, ROOT)
        cv.part(line=False)
        cv.tellipse((cx, FH - 5), 2.0, 1.4, sap, bias=0.1 + 0.2 * k)
        if k > 0.2:
            h = 4 + 20 * k
            cv.part(line=1)
            cv.tchain([(cx, FH - 6), (cx + 2 * math.sin(i), FH - 6 - h * 0.6), (cx - 1, FH - 6 - h)], [1.6, 1.3, 1.0], VINE)
            leaf(cv, (cx - 1, FH - 6 - h), -2.2, 3 + 3 * k, LEAF[0])
            leaf(cv, (cx - 1, FH - 6 - h), -0.9, 3 + 3 * k, LEAF[0])
        img = cv.render(outline=True)
        sparks(img, (cx, FH - 8), 6 + 10 * k, 6, [C("#c8ffb0"), C("#ffffff")], SEED + 850 + i, squash=0.4)
        return img

    def vine(h, i, thorny=True):
        """A vine `h` pixels high: a twisted stalk, its top a pad of leaves (a platform)."""
        cv = TCanvas(FW, FH)
        if h > 2:
            sway = 2.0 * math.sin(i * 1.3)
            pts = [(cx + 4 * math.sin(s * 1.7 + i * 0.4) * (s / 5), FH - 2 - h * s / 5) for s in range(6)]
            pts[-1] = (pts[-1][0] + sway, pts[-1][1])
            cv.part()
            cv.tchain(pts, [7.0, 6.0, 5.0, 4.5, 4.0, 3.5], VINE)
            cv.part(line=1)
            cv.tchain([(p[0] + 3, p[1] - 2) for p in pts], [2.5, 2.2, 2.0, 1.8, 1.6, 1.4], ROOT)
            if thorny:
                for s in range(1, 5):
                    x, y = pts[s]
                    for side in (-1, 1):
                        cv.part(line=1)
                        cv.tpoly([(x, y - 2), (x, y + 2), (x + side * 8, y - 2)], THORN, bevel=0.6)
            if h >= 40:
                top = pts[-1]
                for k in range(-2, 3):
                    leaf(cv, (top[0] + 4 * k, top[1] + 1), -math.pi / 2 + 0.55 * k, 8.0, LEAF[0])
                cv.part()
                cv.tellipse((top[0], top[1] + 2), 20.0, 3.5, LEAF[0])
        img = cv.render(outline=True)
        if h < 60 and h > 0:
            sparks(img, (cx, FH - 6), 10 + h * 0.3, 8, [C("#c08050"), C("#8fe8a0")], SEED + 860 + i, squash=0.4)
        return img

    def bramble(i):
        cv = TCanvas(FW, FH)
        rng = np.random.RandomState(SEED + 870)
        for s in range(9):
            x0 = rng.uniform(-6, FW + 6)
            pts = [(x0 + 10 * math.sin(j * 1.1 + s + i * 0.35), FH - 2 - j * 18) for j in range(9)]
            cv.part(line=1)
            cv.tchain(pts, [3.4, 3.2, 3.0, 2.8, 2.6, 2.4, 2.0, 1.6, 1.2], BARK if s % 2 else ROOT)
            for j in range(1, 8, 2):
                x, y = pts[j]
                side = 1 if (j + s) % 2 else -1
                cv.part(line=1)
                cv.tpoly([(x, y - 2), (x, y + 2), (x + side * 7, y - 3)], THORN, bevel=0.6)
            leaf(cv, pts[4 + s % 3], -1.0 - 0.8 * (s % 2), 4.5, LEAF[1])
        return cv.render(outline=True)

    clips = [("closed", [key(0.0, 0.0)], dict(fps=1, loop=True)),
             ("open", [key(i * math.pi / 4, 0.5 + 0.5 * abs(wave(i / 4)), i) for i in range(4)], dict(fps=8, loop=True)),
             ("warn", [rising(0.3 + 0.2 * i, 10 + i) for i in range(4)], dict(fps=10, loop=True)),
             ("jet", [jet(i) for i in range(4)], dict(fps=12, loop=True)),
             ("seed", [seed_frame(k, i) for i, k in enumerate((0.0, 0.35, 0.7, 1.0))], dict(fps=4, loop=False)),
             ("vine_grow", [vine(h, i) for i, h in enumerate((8, 28, 56, 84, 102, 96))], dict(fps=14, loop=False)),
             ("vine", [vine(96, i) for i in range(4)], dict(fps=6, loop=True)),
             ("bramble", [bramble(i) for i in range(4)], dict(fps=6, loop=True))]
    return pack(clips, FW, FH, columns=16)


# ----------------------------------------------------------------------------- output
def outputs():
    """Its three phase sheets (W x H frames), then its weak points, its knot and the sheet of its rules."""
    out = []
    for phase in range(3):
        img, meta = pack([(clip, [draw(p, phase) for p in fn()], kw) for clip, fn, kw in CLIPS], W, H, COLUMNS)
        out += kit.sheet_entry("jardinier" if phase == 0 else "jardinier_p%d" % (phase + 1), img, meta, W, H, PIVOT)
    for stem, (img, meta), fw, fh, pivot in (("jardinier_balancier", weak_frames("balancier"), 48, 48, [24, 44]),
                                             ("jardinier_ressort", weak_frames("ressort"), 32, 48, [16, 46]),
                                             ("jardinier_noeud", weak_frames("noeud"), 48, 48, [24, 46]),
                                             ("jardinier_fx", fx_frames(), FW, FH, [FW // 2, FH])):
        out += kit.sheet_entry(stem, img, meta, fw, fh, pivot)
    return out


def do_review(path):
    """A contact sheet (French captions): each phase in its main poses, x2, then its weak points, its knot, its effects."""
    from PIL import Image, ImageDraw, ImageFont
    from sheet import ASSETS
    z = 2
    font = ImageFont.truetype(os.path.join(ASSETS, "fonts", "ChakraPetch-Regular.ttf"), 22)
    picks = [("Repos", idle()[0]), ("Marche", move()[2]), ("Cisailles levées", telegraph()[4]), ("Coup de cisailles", attack()[2]),
             ("Ressorts comprimés", telegraph_special()[4]), ("Détente", special()[0]), ("Semis", summon()[3]), ("Cri de phase", roar()[2])]
    cw, ch, lab = W * z, H * z, 34
    sheet = Image.new("RGB", (cw * 4, 40 + 3 * 2 * (ch + lab) + 300), (22, 26, 34))
    d = ImageDraw.Draw(sheet)
    d.text((10, 8), "LE JARDINIER — phases : la taille, les ronces, l'heure folle", fill=(255, 236, 200), font=font)
    y = 40
    for phase in range(3):
        for i, (cap, pose) in enumerate(picks):
            x, yy = (i % 4) * cw, y + (i // 4) * (ch + lab)
            pic = Image.fromarray(draw(pose, phase), "RGBA").resize((cw, ch), Image.NEAREST)
            sheet.paste(pic, (x, yy + lab), pic)
            d.text((x + 8, yy + 4), "%d · %s" % (phase + 1, cap), fill=(143, 232, 160), font=font)
        y += 2 * (ch + lab)
    x = 10
    for img in (weak_frames("balancier")[0], weak_frames("ressort")[0], weak_frames("noeud")[0], fx_frames()[0]):
        pic = Image.fromarray(img, "RGBA")
        pic = pic.crop((0, 0, min(pic.width, cw * 4 - x - 10), min(pic.height, 290)))
        sheet.paste(pic, (x, y), pic)
        x += pic.width + 12
        if x > cw * 4 - 100:
            break
    sheet.save(path)
    return path


if __name__ == "__main__":
    main("jardinier", outputs, do_review)
