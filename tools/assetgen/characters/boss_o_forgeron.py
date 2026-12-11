"""LE FORGERON-FOURNEAU, le gardien de la Forge en Boucle (gigaboss du raid de clan « L'Horloger », docs/HORLOGER.md
« Les gigaboss de l'Horloger »), drawn before its fight is coded (no data/enemies yet: nothing of it shows in the game).

A smith that is its own furnace: a barrel of riveted cast iron for a body, bronze hoops round it, the furnace's door in
its belly (its fire glowing through the grate), a chimney rising from its back, a stove's dome for a head with a slit of
fire for its eyes, heavy iron shoulders, arms wrapped in leather under bronze bracers, stout legs on feet like anvils,
and in its fists its great forging hammer.  On its back a bronze arm holds out its balance: a pendulum swinging behind
it (the weak point of its loop: break it and the hour stops rewinding).  Three-quarter view facing right (the game flips
it).  The light of the game: top left.

Three phase sheets, its silhouette changing with its health:
  * 1 « La première heure »  sprites/enemies/forgeron_fourneau.png     its door shut, smoke from its chimney;
  * 2 « La surchauffe »      sprites/enemies/forgeron_fourneau_p2.png  its door blown open on one hinge (the fire
    roars), flames from its chimney, its hammer red-hot, seams of fire between its plates;
  * 3 « La boucle folle »    sprites/enemies/forgeron_fourneau_p3.png  its head's dome blown off (its head a blaze), its
    barrel split open on a white-hot core, its hammer's head molten and doubled into a spiked mass, rings of time
    (cyan) round its pendulum; it hunches, heavier.
Clips: idle 6, walk 8 (= move), frappe_tele 4 / frappe 5 (the hammer overhead, then down: the shock waves; = telegraph /
attack), balayage_tele 4 / balayage 5 (a sweep from behind it to the front), rembobine_tele 4 / rembobine 6 (it opens
its door, its pendulum swings backward: its health rewound; = telegraph_special / special), hurt 2, roar 6, death 10.

Also the sheet of its attacks (forgeron_fourneau_fx, 96x64 frames, pivot at the bottom centre): the shock wave along
the ground, the echo of a blow of the last loop (a ghost hammer, cyan), its pendulum on its own (swinging, hit, broken:
drawn by the combat screen where it is struck) and the rewind (a spiral of cyan hands).  And its starting hit parts
(assets/hitparts/forgeron_fourneau*.json: tête, fourneau, cheminée, balancier, bras, marteau, jambes).

    python3 tools/assetgen/characters/boss_o_forgeron.py [--check | --review out.png]
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path[:0] = [HERE, os.path.dirname(HERE)]

import numpy as np  # noqa: E402

from boss_a_common import C  # noqa: E402
import boss_o_kit as K  # noqa: E402
from boss_o_kit import (DESIGN_GY, TAU, ghost, Pose, Rig, bayer, boss_outputs, dot, dust, ease, fade, flash, frames_of, gear, glow, ik, label_frame,  # noqa: E402
                        lp, mat, pack, polar, review, sparks, strip, trim, wave)

NAME = "forgeron_fourneau"
GY = DESIGN_GY  # its drawing's ground (the design space: boss_o_kit.Rig.design)
SEED = 83101
SCALE = 1.0
PARTS = ["fourneau", "tête", "cheminée", "balancier", "bras", "marteau", "jambes"]
PHASES = ["La première heure", "La surchauffe", "La boucle folle"]

IRON = mat("ff_iron", ["#b4a6a0", "#84747a", "#5c4e58", "#40343e", "#2a2028", "#1a1218"])
IRON_FAR = mat("ff_iron_far", ["#8c7e80", "#665860", "#483c46", "#322832", "#201820", "#140e14"])
BRONZE = mat("ff_bronze", ["#ffe6a0", "#e8a84e", "#b46c2c", "#7a421c", "#48240e"])
LEATHER = mat("ff_leather", ["#c8925e", "#96643c", "#683f24", "#422616", "#28160c"])
STEEL = mat("ff_steel", ["#e4e8f0", "#a8aebc", "#767c8c", "#4e5262", "#30323e", "#1e1e28"])
WOOD = mat("ff_wood", ["#c88a52", "#9a6034", "#6c3e20", "#462612"])
SOOT = mat("ff_soot", ["#5a4a4a", "#3e3236", "#2a2026", "#1a1218"], outline=None)
FIRE = [mat("ff_fire%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#fff6d0", "#ffd070", "#ff9a2e", "#e0501a", "#a82a10"],
    ["#ffffff", "#ffe6a0", "#ffb040", "#ff6a1a", "#c83a10"],
    ["#ffffff", "#fff6dc", "#ffe6a0", "#ffb050", "#ff7a2e"]))]
HOT = mat("ff_hot", ["#fff2c0", "#ffb050", "#e0601e", "#a83214", "#6a1e10"], emissive=True, outline=None)
TIME = mat("ff_time", ["#ffffff", "#e8ffff", "#9ff6ff", "#39d8f0", "#1fa8a8"], emissive=True, outline=None)
GHOST = [C("#ffb040", 70), C("#ffd070", 70), C("#9ff6ff", 90)]
GLOW = [C("#ffb040"), C("#ffd070"), C("#fff2c0")]


# ============================================================================ the skeleton
class Body:
    """Its joints for a pose, three-quarter front view facing right: the hips, the barrel of its body (moved by `lean`
    and `crouch`), the shoulders, the head, the chimney and the pendulum's arm on its back, the hands (targets) and the
    hammer (from its grip, an angle), the feet."""

    def __init__(self, p, phase):
        hunch = 1.0 if phase == 2 else 0.0
        cr = p.get("crouch", 0.0)
        lean = p.get("lean", 0.0)
        bx, by = 100.0 + p.dx, p.dy
        ox, oy = 26.0 * lean, 10.0 * lean + 6.0 * hunch + 14.0 * cr
        self.lean = lean
        self.hip = (bx + 2, 164.0 + 12.0 * cr + by)
        self.barrel = (bx + 4 + ox * 0.6, 124.0 + oy * 0.7 + by)
        self.sh_l = (bx - 42 + ox, 96.0 + oy + by)
        self.sh_r = (bx + 46 + ox, 94.0 + oy + by)
        self.head = (bx + 12 + ox * 1.1 + p.get("hx", 0.0), 72.0 + oy * 1.1 + by + p.get("hy", 0.0))
        self.chim = (bx - 16 + ox * 0.8, 82.0 + oy + by)
        self.crane = (bx - 26 + ox * 0.8, 86.0 + oy + by)
        self.swing = p.get("swing", 0.0)
        self.hand_l = p.get("hl", (bx - 50 + ox * 0.4, 150.0 + oy * 0.5 + by))
        self.hand_r = p.get("hr", (bx + 58 + ox * 0.5, 150.0 + oy * 0.5 + by))
        self.elbow_l = ik(self.sh_l, self.hand_l, 34, 38, bend=p.get("bl", -1.0))
        self.elbow_r = ik(self.sh_r, self.hand_r, 34, 38, bend=p.get("br", 1.0))
        hy = self.hip[1]
        self.hip_l, self.hip_r = (bx - 18, hy), (bx + 22, hy)
        self.foot_l = (bx - 26 + p.get("fl", 0.0), GY - 8 - p.get("ll", 0.0))
        self.foot_r = (bx + 32 + p.get("fr", 0.0), GY - 8 - p.get("lr", 0.0))
        self.knee_l = ik(self.hip_l, self.foot_l, 22, 22, bend=-1.0)
        self.knee_r = ik(self.hip_r, self.foot_r, 22, 22, bend=1.0)
        # The hammer: its grip in the front hand, its angle (0: pointing right, the head at the end).
        self.ham_a = p.get("ha", 0.78)
        self.ham_grip = p.get("hg", self.hand_r)


# ============================================================================ its parts
def rivets(cv, pts, mat_, bias=0.12):
    for q in pts:
        cv.vol(cv.m_ell(q, 1.6, 1.6), mat_, depth=1, bias=bias, line=1)


def leg(cv, b, side, phase):
    """A stout leg of iron (a leather greave over the knee), a foot like an anvil."""
    hip, knee, foot = (b.hip_l, b.knee_l, b.foot_l) if side < 0 else (b.hip_r, b.knee_r, b.foot_r)
    iron = IRON if side < 0 else IRON_FAR
    bias = 0.0 if side < 0 else -0.04
    cv.tag = "jambes"
    cv.vol(cv.m_cap(hip, knee, 15, 13) | cv.m_cap(knee, foot, 13, 12), iron, depth=6, tag="jambes", bias=bias)
    cv.vol(cv.m_ell(knee, 11, 9), LEATHER, depth=3, tag="jambes", line=1, bias=bias)
    cv.vol(cv.m_ell(knee, 5, 4), BRONZE, depth=2, tag="jambes", line=1, bias=bias)
    fx, fy = foot
    anvil = cv.m_poly([(fx - 18, GY), (fx - 14, GY - 6), (fx - 10, fy - 6), (fx + 12, fy - 6), (fx + 16, GY - 6), (fx + 24, GY - 4), (fx + 22, GY)])
    cv.vol(anvil, iron, depth=4, tag="jambes", bias=bias)
    cv.vol(cv.m_poly([(fx - 12, fy - 6), (fx + 12, fy - 6), (fx + 10, fy - 3), (fx - 10, fy - 3)]), BRONZE, depth=1, tag="jambes", line=1, bias=bias)


def fist(cv, c, ang, size, iron, bias):
    m = cv.m_ell(c, size, size * 0.9, ang)
    cv.vol(m, iron, depth=4, bias=bias, tag="bras")
    for k in range(3):
        q = polar(c, ang + (k - 1) * 0.6, size * 0.7)
        cv.vol(cv.m_ell(q, size * 0.34, size * 0.3, ang), iron, depth=2, bias=bias + 0.06, line=1, tag="bras")


def arm(cv, b, side, p, phase):
    """An arm: an iron shoulder like a cauldron's lid, an upper arm of iron, a forearm wrapped in leather under a bronze
    bracer, a gauntlet of iron."""
    sh, el, ha = (b.sh_l, b.elbow_l, b.hand_l) if side < 0 else (b.sh_r, b.elbow_r, b.hand_r)
    near = side < 0
    iron = IRON if near else IRON_FAR
    bias = 0.0 if near else -0.05
    cv.tag = "bras"
    cv.vol(cv.m_cap(sh, el, 14, 12), iron, depth=5, tag="bras", bias=bias)
    ang = math.atan2(ha[1] - el[1], ha[0] - el[0])
    wrist = polar(ha, ang, -10)
    cv.vol(cv.m_cap(el, wrist, 12, 11), LEATHER, depth=5, tag="bras", bias=bias)
    for t in (0.3, 0.55, 0.8):  # the wraps
        q = lp(el, wrist, t)
        n = ang + math.pi / 2
        cv.tlines([polar(polar(q, n, 11), ang, -2), polar(polar(q, n, -11), ang, 2)], LEATHER, 0.15)
    br = cv.m_cap(lp(el, wrist, 0.62), polar(wrist, ang, -2), 12.5)
    cv.vol(br, BRONZE, depth=3, tag="bras", bias=bias - 0.12, line=1)
    rivets(cv, [polar(lp(el, wrist, 0.7), ang + math.pi / 2 * side * -1, 9)], BRONZE)
    fist(cv, ha, ang, 13, iron, bias)


def shoulder(cv, b, side, phase):
    sh = b.sh_l if side < 0 else b.sh_r
    iron = IRON if side < 0 else IRON_FAR
    x, y = sh[0] + 2 * side, sh[1] - 4
    dome = cv.m_ell((x, y), 21, 16, 0.15 * side) & ~cv.m_ell((x - 4 * side, y + 18), 26, 8)
    cv.vol(dome, iron, depth=6, tag="bras", form=0.4)
    rim = cv.m_ell((x, y + 7), 21, 5, 0.15 * side) & ~cv.m_ell((x, y + 5), 19, 4, 0.15 * side)
    cv.vol(rim & dome, BRONZE, depth=1, tag="bras", line=1)
    rivets(cv, [(x - 12, y + 4), (x, y + 6), (x + 12, y + 4)], BRONZE)
    if phase >= 1:  # seams of fire between its plates
        cv.tlines([(x - 10, y - 8), (x - 4, y - 2), (x + 2, y - 6)], FIRE[phase], 0.9)


def barrel(cv, b, p, phase):
    """Its body: a barrel of riveted cast iron, bronze hoops, the furnace's door in its belly."""
    cx, cy = b.barrel
    cv.tag = "fourneau"
    body = cv.m_ell((cx, cy), 46, 44) | cv.m_ell((cx, cy + 22), 42, 26)
    body |= cv.m_poly([(cx - 30, cy + 40), (cx + 34, cy + 40), (cx + 30, cy + 50), (cx - 26, cy + 50)])
    cv.vol(body, IRON, depth=12, tag="fourneau", form=0.45)
    for k, (dy, rx) in enumerate(((-30, 34), (2, 46), (30, 42))):  # its hoops
        hoop = cv.m_ell((cx + 2, cy + dy), rx, 6) & ~cv.m_ell((cx + 2, cy + dy - 3), rx - 1, 5)
        cv.vol(hoop & body, BRONZE, depth=1, tag="fourneau", line=1)
    rivets(cv, [(cx - 34, cy + 6), (cx - 18, cy + 9), (cx + 26, cy + 9), (cx + 40, cy + 6), (cx - 28, cy - 24), (cx + 32, cy - 24)], BRONZE)
    # The door: an arch of iron with a grate (or, from its second phase, blown open on one hinge).
    dx, dy = cx + 12, cy + 12
    arch = cv.m_poly([(dx - 17, dy + 22), (dx - 17, dy - 6), (dx - 12, dy - 16), (dx, dy - 20), (dx + 12, dy - 16), (dx + 17, dy - 6), (dx + 17, dy + 22)])
    fire = FIRE[phase]
    if p.get("rewind", 0.0) > 0 or p.get("door", 0.0) > 0:  # its door flung open on its heart: an escape wheel turning backward
        cv.vol(arch, SOOT, depth=2, tag="fourneau", line=True)
        inner = cv.m_poly([(dx - 14, dy + 20), (dx - 14, dy - 4), (dx - 9, dy - 13), (dx, dy - 17), (dx + 9, dy - 13), (dx + 14, dy - 4), (dx + 14, dy + 20)])
        cv.vol(inner, SOOT, depth=3, tag="fourneau", line=False, bias=-0.1)
        gear(cv, (dx, dy + 2), 11.0, 12, -p.seed * 0.5, TIME, tag="fourneau")
        cv.vol(cv.m_ell((dx, dy + 2), 3, 3), BRONZE, depth=1, tag="fourneau", line=1)
        hx, hy = dx + 17, dy + 2
        door = cv.m_poly([(hx, hy - 18), (hx + 12, hy - 15), (hx + 15, hy + 2), (hx + 14, hy + 22), (hx + 1, hy + 20)])
        cv.vol(door, IRON_FAR, depth=2, tag="fourneau", line=1)
    elif phase == 0:
        cv.vol(arch, IRON, depth=3, tag="fourneau", line=True, bias=-0.06)
        for k in range(5):
            x = dx - 10 + k * 5
            cv.vol(cv.m_cap((x, dy - 10 + abs(k - 2) * 2), (x, dy + 16), 1.4), fire, depth=1, tag="fourneau", line=False,
                   flat=0.55 + 0.25 * abs(math.sin(p.seed * 1.3 + k)))
        rivets(cv, [(dx - 14, dy + 19), (dx + 14, dy + 19), (dx - 14, dy - 4), (dx + 14, dy - 4)], BRONZE)
    else:
        cv.vol(arch, SOOT, depth=2, tag="fourneau", line=True)
        inner = cv.m_poly([(dx - 14, dy + 20), (dx - 14, dy - 4), (dx - 9, dy - 13), (dx, dy - 17), (dx + 9, dy - 13), (dx + 14, dy - 4), (dx + 14, dy + 20)])
        cv.vol(inner, fire, depth=5, tag="fourneau", line=False, form=0.0, bias=0.08 + 0.06 * math.sin(p.seed * 1.7))
        for k in range(4):  # tongues of flame inside
            x = dx - 9 + k * 6
            h = 8 + 5 * abs(math.sin(p.seed * 0.9 + k * 1.7))
            cv.vol(cv.m_poly([(x - 3, dy + 18), (x + 1, dy + 18 - h * 2), (x + 3, dy + 18)]), fire, depth=1, line=False, tag="fourneau", bias=0.25)
        if phase == 1:  # the door hanging open on its hinge (to its right)
            hx, hy = dx + 17, dy + 2
            door = cv.m_poly([(hx, hy - 18), (hx + 10, hy - 14), (hx + 13, hy + 2), (hx + 12, hy + 22), (hx + 1, hy + 20)])
            cv.vol(door, IRON_FAR, depth=2, tag="fourneau", line=1)
            for k in range(3):
                cv.tlines([(hx + 3 + k * 3, hy - 12), (hx + 3 + k * 3, hy + 16)], HOT, 0.6)
    if phase >= 1:  # seams of fire between its plates
        cv.tlines([(cx - 30, cy - 12), (cx - 22, cy - 6), (cx - 26, cy + 2), (cx - 18, cy + 10)], fire, 0.85)
    if phase == 2:  # split open on a white-hot core
        crack = cv.m_poly([(cx - 8, cy - 40), (cx + 2, cy - 30), (cx - 4, cy - 18), (cx + 6, cy - 6), (cx - 2, cy - 4), (cx - 10, cy - 18), (cx - 4, cy - 28)])
        cv.vol(crack & body, FIRE[2], depth=2, tag="fourneau", line=False, bias=0.2)
        cv.tlines([(cx + 24, cy - 30), (cx + 30, cy - 18), (cx + 26, cy - 8)], FIRE[2], 0.9)


def head(cv, b, p, phase):
    """Its head: a stove's dome riveted on its shoulders, a visor-slit of fire for its eyes (its brow a ridge of iron);
    at its last phase the dome blown off: its head a blaze."""
    h = b.head
    cv.tag = "tête"
    neck = cv.m_ell((h[0] - 2, h[1] + 15), 22, 9)
    cv.vol(neck, IRON_FAR, depth=3, tag="tête")
    if phase == 2:
        bowl = cv.m_ell((h[0], h[1] + 2), 19, 13) & ~cv.m_ell((h[0], h[1] - 10), 22, 10)
        cv.vol(bowl, IRON, depth=4, tag="tête")
        blaze = np.zeros((cv.h, cv.w), bool)
        for k in range(5):  # the blaze: tongues of flame curling back
            x = h[0] - 14 + k * 7
            hh = 18 + 10 * abs(math.sin(p.seed * 1.1 + k * 2.1)) + (12 if k in (1, 2) else 0)
            sw = -4 - 3 * math.sin(p.seed * 0.8 + k)
            blaze |= cv.m_chain([(x, h[1] - 2), (x + sw * 0.4, h[1] - 2 - hh * 0.5), (x + sw, h[1] - 2 - hh)], [6.0, 4.0, 0.8])
        cv.vol(blaze, FIRE[0], depth=4, line=False, tag="tête", bias=0.08, form=0.0)
        cv.vol(cv.m_ell((h[0], h[1] - 3), 15, 4), FIRE[2], depth=1, line=False, tag="tête", bias=0.3)
    else:
        dome = cv.m_ell(h, 22, 19) & ~cv.m_ell((h[0], h[1] + 26), 32, 10)
        cv.vol(dome, IRON, depth=6, tag="tête", form=0.4)
        cv.vol(cv.m_ell((h[0], h[1] - 16), 5, 3), BRONZE, depth=2, tag="tête", line=1)  # its knob
        cv.vol(cv.m_cap((h[0], h[1] - 18), (h[0], h[1] - 22), 2), BRONZE, depth=1, tag="tête", line=1)
        rivets(cv, [(h[0] - 14, h[1] + 4), (h[0] - 6, h[1] + 7), (h[0] + 8, h[1] + 7), (h[0] + 15, h[1] + 4)], BRONZE)
    # Its brow, a V of iron frowning over the slit of fire.
    brow = cv.m_poly([(h[0] - 19, h[1] - 6), (h[0] + 2, h[1] + 1), (h[0] + 22, h[1] - 8), (h[0] + 22, h[1] - 2), (h[0] + 2, h[1] + 6),
                      (h[0] - 19, h[1])])
    cv.vol(brow, IRON, depth=2, tag="tête", line=1, bias=0.1)
    slit = cv.m_poly([(h[0] - 14, h[1] + 2), (h[0] + 2, h[1] + 7), (h[0] + 19, h[1] + 1), (h[0] + 17, h[1] + 6), (h[0] + 2, h[1] + 11),
                      (h[0] - 12, h[1] + 6)])
    cv.vol(slit, FIRE[phase], depth=1, tag="tête", line=False, flat=0.62 + 0.25 * p.get("look", 0.0))
    for ex, ey in ((h[0] - 6, h[1] + 5), (h[0] + 11, h[1] + 5)):
        cv.vol(cv.m_ell((ex, ey), 2.8, 1.5), FIRE[2], depth=1, tag="tête", line=False, flat=1.0)


def chimney(cv, b, p, phase):
    """The chimney rising from its back (leaning back), its flared cap."""
    c = b.chim
    top = (c[0] - 12, c[1] - 62)
    cv.tag = "cheminée"
    cv.vol(cv.m_cap(c, top, 8.5, 7.5), IRON_FAR, depth=4, tag="cheminée", form=0.4)
    for t in (0.3, 0.65):
        q = lp(c, top, t)
        cv.vol(cv.m_ell(q, 10, 3.5, -0.2), BRONZE, depth=1, tag="cheminée", line=1, bias=-0.05)
    cap = cv.m_poly([(top[0] - 13, top[1] + 4), (top[0] - 9, top[1] - 4), (top[0] + 9, top[1] - 4), (top[0] + 13, top[1] + 4)])
    cv.vol(cap, IRON_FAR, depth=2, tag="cheminée", line=1)
    if phase >= 1:
        cv.vol(cv.m_ell((top[0], top[1] - 3), 8, 2.4), FIRE[phase], depth=1, line=False, tag="cheminée", bias=0.2)


def crane(cv, b, p, phase):
    """The bronze arm on its back holding out its pendulum, and the pendulum swinging (`swing`, radians)."""
    c = b.crane
    tip = (c[0] - 54, c[1] - 66)
    cv.tag = "balancier"
    cv.vol(cv.m_chain([c, (c[0] - 26, c[1] - 20), (c[0] - 44, c[1] - 48), tip], [5, 4.5, 4, 3.5]), BRONZE, depth=3, tag="balancier", bias=-0.08)
    gear(cv, tip, 6.0, 10, b.swing * 2.0, BRONZE, bias=0.0, tag="balancier")
    L = 50
    a = math.pi / 2 + b.swing
    bob = polar(tip, a, L)
    cv.vol(cv.m_cap(tip, bob, 2.0), BRONZE, depth=1, tag="balancier", line=1)
    cv.vol(cv.m_ell(bob, 13, 13), BRONZE, depth=4, tag="balancier", form=0.4)
    cv.vol(cv.m_ell(bob, 9.5, 9.5), STEEL, depth=3, tag="balancier", line=1, bias=0.05)
    for k in range(12):  # the marks of a dial on its bob
        q = polar(bob, k * TAU / 12, 7.5)
        cv.tlines([q, q], BRONZE, 0.3)
    cv.tlines([bob, polar(bob, -1.2 - b.swing * 3, 6)], BRONZE, 0.2)
    cv.vol(cv.m_ell(bob, 2, 2), BRONZE, depth=1, tag="balancier", line=1)
    if phase == 2:  # rings of time round it
        cv.tag = "balancier"
        for k in range(16):
            if k % 4 == 3:
                continue
            q0 = polar(bob, k * TAU / 16 + p.seed * 0.2, 18)
            q1 = polar(bob, (k + 0.6) * TAU / 16 + p.seed * 0.2, 18)
            cv.tlines([q0, q1], TIME, 0.8)


def hammer(cv, b, p, phase):
    """Its great forging hammer: a long haft, a block of steel bound in bronze (red-hot from its second phase; at its
    last, molten and doubled into a spiked mass)."""
    g = b.ham_grip
    a = b.ham_a
    end = polar(g, a, 72)
    butt = polar(g, a, -14)
    cv.tag = "marteau"
    cv.vol(cv.m_cap(butt, end, 3.2), WOOD, depth=2, tag="marteau", form=0.5)
    for t in (0.18, 0.62):
        q = lp(butt, end, t)
        cv.vol(cv.m_cap(polar(q, a, -2), polar(q, a, 2), 4.4), BRONZE, depth=1, tag="marteau", line=1)
    n = a + math.pi / 2
    hc = polar(g, a, 70)
    hw, hl = 15, 22  # half its width across the haft, half its length along it
    pts = [polar(polar(hc, a, -hw), n, -hl), polar(polar(hc, a, hw), n, -hl), polar(polar(hc, a, hw), n, hl), polar(polar(hc, a, -hw), n, hl)]
    if phase == 2:
        m = cv.m_poly(pts) | cv.m_ell(hc, hw + 6, hl + 4, a)
        cv.vol(m, STEEL, depth=5, tag="marteau", form=0.4)
        for k in range(7):
            q = polar(hc, n + (k - 3) * 0.45, hl + 2)
            sp = polar(hc, n + (k - 3) * 0.45, hl + 14)
            w = 4
            cv.facet([polar(q, n + (k - 3) * 0.45 + math.pi / 2, w), sp, polar(q, n + (k - 3) * 0.45 - math.pi / 2, w)], STEEL, tag="marteau")
        cv.vol(cv.m_ell(polar(hc, n, -2), hw - 2, hl - 4, a), HOT, depth=3, tag="marteau", line=False, bias=0.1)
    else:
        cv.vol(cv.m_poly(pts), STEEL, depth=4, tag="marteau", form=0.45)
        for s in (-1, 1):  # its faces, bound in bronze
            face = cv.m_poly([polar(polar(hc, a, -hw), n, s * hl), polar(polar(hc, a, hw), n, s * hl),
                              polar(polar(hc, a, hw), n, s * (hl - 5)), polar(polar(hc, a, -hw), n, s * (hl - 5))])
            cv.vol(face, BRONZE if phase == 0 else HOT, depth=2, tag="marteau", line=1)
        rivets(cv, [polar(hc, a, -8), polar(hc, a, 8)], BRONZE)
        if phase == 1:
            cv.vol(cv.m_poly([polar(polar(hc, a, -hw + 3), n, hl - 6), polar(polar(hc, a, hw - 3), n, hl - 6), polar(polar(hc, a, hw - 3), n, 4),
                              polar(polar(hc, a, -hw + 3), n, 4)]), HOT, depth=2, tag="marteau", line=False)


# ============================================================================ a frame
def draw(p, phase):
    b = Body(p, phase)
    cv = Rig.design(PARTS, SCALE)
    front_hammer = p.get("front", True)
    crane(cv, b, p, phase)
    chimney(cv, b, p, phase)
    if not front_hammer:
        hammer(cv, b, p, phase)
    leg(cv, b, 1, phase)
    leg(cv, b, -1, phase)
    arm(cv, b, 1, p, phase)
    barrel(cv, b, p, phase)
    shoulder(cv, b, 1, phase)
    head(cv, b, p, phase)
    shoulder(cv, b, -1, phase)
    arm(cv, b, -1, p, phase)
    if front_hammer:
        hammer(cv, b, p, phase)
    img = cv.render(outline=True)
    drawn = img[:, :, 3] > 0
    img = post(img, cv, b, p, phase)
    return img, label_frame(img, cv.lab, drawn)


def post(img, cv, b, p, phase):
    emis = np.zeros(img.shape[:2], bool)
    for i, m in enumerate(cv.mats):
        if m.emissive:
            emis |= cv.mat == i
    rng = np.random.RandomState(SEED + p.seed * 13 + phase)
    if p.fade < 0.5:
        img = glow(img, emis, GLOW[phase], radius=2, alpha=150)
        # Smoke (or flame) from its chimney.
        top = cv.T((b.chim[0] - 12, b.chim[1] - 66))
        for i in range(7 + 4 * phase):
            t = (i + 0.3 * p.seed) / (7 + 4 * phase)
            x = top[0] - 6 * t + 3 * math.sin(p.seed * 0.7 + i)
            y = top[1] - 26 * t * (1.4 if phase else 1.0)
            if y < 3:
                continue
            col = [C("#6a5a5a", 200), C("#8a7a76", 170)] if phase == 0 else [C("#ffd070"), C("#ff9a2e"), C("#6a5a5a", 200)]
            dot(img, x, y, int(1 + 2.5 * t) if phase == 0 else int(2 - t * 2), col[i % len(col)])
    if p.burst > 0:
        sparks(img, cv.T(p.get("bc", (160, GY - 8))), 30 + 50 * p.burst, int(10 + 16 * p.burst), [C("#ffe6a0"), C("#ffb040"), C("#ff6a1a")],
               SEED + p.seed, squash=0.45)
    if p.dust > 0:
        dust(img, cv.T((20, GY))[0], cv.T((222, GY))[0], p.dust, C("#a89a8c"), SEED + 7 * p.seed)
    if p.get("rewind", 0.0) > 0:
        rewind_spiral(img, cv.T(b.barrel), p.get("rewind"), p.seed)
    if p.fade < 0.9:
        img = ghost(img, GHOST[phase], p.seed)
    img = flash(img, p.flash)
    img = fade(img, p.fade, SEED + p.seed)
    return trim(img)


def rewind_spiral(img, c, k, seed):
    """Time turning back round it: two spirals of cyan ticks winding inward (backward), clock hands among them."""
    for arm_ in range(2):
        for i in range(int(46 * k)):
            t = i / 46
            a = -t * TAU * 1.3 - seed * 0.6 + arm_ * math.pi
            r = 24 + 74 * t
            col = C("#e8ffff") if i % 3 == 0 else C("#9ff6ff", 230) if i % 3 == 1 else C("#39d8f0", 200)
            dot(img, c[0] + math.cos(a) * r, c[1] + math.sin(a) * r * 0.72, 1 if i % 5 == 0 else 0, col)
    for j in range(3):  # three clock hands, pointing back
        a = -seed * 0.6 - j * 2.1
        q = (c[0] + math.cos(a) * (40 + 14 * j), c[1] + math.sin(a) * (40 + 14 * j) * 0.72)
        for d in range(0, 12):
            dot(img, q[0] + math.cos(a + 2.4) * d, q[1] + math.sin(a + 2.4) * d, 0, C("#ffffff"))


# ============================================================================ poses
def P(**k):
    return Pose(**k)


def swing(t):
    return 0.42 * math.sin(t * TAU)


def idle():
    return [P(dy=wave(i / 6, 1.2), crouch=0.03 * wave(i / 6), swing=swing(i / 6), seed=i) for i in range(6)]


def move():
    out = []
    for i in range(8):
        t = i / 8
        s = math.sin(t * TAU)
        out.append(P(dx=wave(t, 2), dy=-abs(s) * 3, lean=0.04 * s, fl=8 * s, fr=-8 * s, ll=max(0.0, s) * 8, lr=max(0.0, -s) * 8,
                     hl=(52 - 6 * s, 152), hr=(160 + 4 * s, 150), swing=swing(t), seed=10 + i))
    return out


def two_hands(grip, a, **k):
    """Both hands on its haft: the front one at `grip`, the other 18 px down the haft."""
    other = polar(grip, a, -18)
    return P(hr=grip, hl=other, hg=grip, ha=a, bl=1.0, br=1.0, **k)


def frappe_tele():
    out = []
    for i, k in enumerate((0.0, 0.4, 0.8, 1.0)):
        a = 1.25 - (1.25 + 2.0) * ease(k)  # from resting to raised over its head, behind it
        grip = lp((158, 150), (132, 40), ease(k))
        out.append(two_hands(grip, a, lean=-0.18 * k, crouch=-0.05 * k, swing=swing(i / 8), front=k < 0.6, look=k, seed=20 + i))
    return out


def frappe():
    out = []
    for i, (k, d) in enumerate(((0.4, 0.0), (1.0, 1.0), (1.0, 0.6), (0.85, 0.2), (0.5, 0.0))):
        a = lerp(-0.75, 0.55, min(1.0, k * 1.2))
        grip = lp((132, 40), (166, 128), k)
        out.append(two_hands(grip, a, lean=0.35 * k, crouch=0.35 * k, swing=swing(0.5 + i / 10), dust=d, burst=d,
                             bc=polar(polar(grip, a, 70), a + math.pi / 2, 20), look=1.0, seed=30 + i))
    return out


def lerp(a, b, t):
    return a + (b - a) * t


def balayage_tele():
    out = []
    for i, k in enumerate((0.0, 0.4, 0.8, 1.0)):
        a = lerp(1.25, math.pi - 0.2, ease(k))  # the hammer swung round behind it (to the left), low
        grip = lp((158, 150), (64, 132), ease(k))
        out.append(two_hands(grip, a, lean=-0.1 * k, crouch=0.15 * k, swing=swing(i / 8), front=k < 0.4, look=k, seed=40 + i))
    return out


def balayage():
    out = []
    for i, k in enumerate((0.3, 0.65, 1.0, 1.0, 0.6)):
        a = lerp(math.pi - 0.2, 0.05, ease(min(1.0, k)))
        grip = lp((64, 132), (176, 126), ease(min(1.0, k)))
        out.append(two_hands(grip, a, lean=0.25 * k, crouch=0.2, swing=swing(0.4 + i / 10), burst=0.5 if i == 2 else 0.0,
                             bc=polar(grip, a, 72), dust=0.3 if i in (2, 3) else 0.0, look=1.0, seed=50 + i))
    return out


def rembobine_tele():
    return [P(lean=-0.25 * k, hl=lp((52, 152), (18, 58), k), hr=lp((160, 150), (194, 60), k), bl=-1.0, br=1.0, ha=lerp(0.78, -1.2, k), hy=-5 * k,
              look=k, door=1.0 if k > 0.5 else 0.0, swing=swing(i / 8) * (1 - k) + 0.42 * k, seed=60 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def rembobine():
    out = []
    for i in range(6):
        t = i / 6
        out.append(P(lean=-0.25, hl=(18, 58), hr=(194, 60), bl=-1.0, br=1.0, ha=-1.2, hy=-6, look=1.0, swing=0.42 * math.cos(t * TAU),
                     rewind=0.4 + 0.6 * abs(math.sin(t * math.pi)), seed=70 + i))
    return out


def hurt():
    return [P(dx=-5, lean=-0.14, hy=-3, flash=0.6, swing=0.3, seed=80), P(dx=-2, lean=-0.05, flash=0.2, swing=0.2, seed=81)]


def roar():
    out = []
    for i, k in enumerate((0.2, 0.6, 1.0, 1.0, 0.7, 0.3)):
        out.append(P(lean=-0.3 * k, crouch=-0.1 * k, hl=lp((52, 152), (16, 44), k), hr=lp((160, 150), (196, 40), k), bl=-1.0, br=1.0,
                     ha=lerp(0.78, -1.0, k), hy=-6 * k,
                     look=k, swing=swing(i / 6), burst=k if i in (2, 3) else 0.0, bc=(104, 70), flash=0.25 if i == 2 else 0.0, seed=90 + i))
    return out


def death():
    out = []
    for i in range(10):
        t = i / 9
        out.append(P(lean=0.3 * ease(t * 1.5), crouch=0.9 * ease(t * 1.3), dy=6 * t, hl=(60, 170 + 20 * t), hr=(170, 170 + 20 * t), hy=8 * t,
                     ha=1.25 + 0.3 * t, swing=0.4 * (1 - t), fade=max(0.0, (t - 0.35) / 0.65), flash=0.4 if i == 1 else 0.0,
                     dust=0.8 if i >= 3 else 0.0, seed=100 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("walk", move, dict(fps=8, loop=True, events=[(0, "step"), (4, "step")])),
    ("frappe_tele", frappe_tele, dict(durations=[0.14, 0.14, 0.18, 0.28], loop=False)),
    ("frappe", frappe, dict(durations=[0.06, 0.1, 0.16, 0.18, 0.2], loop=False, events=[(1, "impact")])),
    ("balayage_tele", balayage_tele, dict(durations=[0.12, 0.14, 0.18, 0.26], loop=False)),
    ("balayage", balayage, dict(durations=[0.06, 0.06, 0.08, 0.16, 0.2], loop=False, events=[(2, "impact")])),
    ("rembobine_tele", rembobine_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("rembobine", rembobine, dict(fps=8, loop=True)),
    ("hurt", hurt, dict(durations=[0.08, 0.14], loop=False)),
    ("roar", roar, dict(durations=[0.12, 0.12, 0.14, 0.2, 0.16, 0.2], loop=False)),
    ("death", death, dict(durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.4], loop=False)),
]
ALIASES = {"move": "walk", "telegraph": "frappe_tele", "attack": "frappe", "telegraph_special": "rembobine_tele", "special": "rembobine"}


# ============================================================================ its attacks
FW, FH = 96, 64


def shock(k, seed=0):
    """The shock wave of a blow running along the ground (bottom centre; it travels right: the game moves and turns
    it): a crest of rock and fire, dust behind it."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH))
    x = FW / 2 + 10 * k
    h = 26 * (1.0 - 0.5 * k) * min(1.0, k * 3 + 0.3)
    pts = [(x - 30, FH - 1), (x - 14, FH - h * 0.4), (x - 2, FH - h), (x + 6, FH - h * 0.7), (x + 12, FH - 1)]
    cv.vol(cv.m_poly(pts), IRON_FAR, depth=4, form=0.5)
    cv.vol(cv.m_poly([(x - 20, FH - 1), (x - 6, FH - h * 0.5), (x + 4, FH - 1)]), FIRE[0], depth=2, line=False, bias=0.1)
    img = cv.render(outline=True)
    rng = np.random.RandomState(SEED + 300 + seed)
    for i in range(int(18 * (1 - k * 0.5))):
        dot(img, x - 30 - rng.uniform(0, 30), FH - rng.uniform(2, 20), int(rng.randint(0, 3)), [C("#a89a8c"), C("#857a6e"), C("#ffb040")][i % 3])
    for i in range(8):
        dot(img, x + rng.uniform(-6, 10), FH - h - rng.uniform(0, 14), 0, C("#ffe6a0"))
    img[FH - 1:] = 0
    return img


def echo(k, seed=0):
    """The echo of a blow of the last loop: a ghost of its hammer coming down where it struck before (cyan, half
    there), then its mark on the ground."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH))
    hc = (FW / 2 + 8, FH - 14 - 34 * (1.0 - min(1.0, k * 1.6)))
    a = -0.2 + 0.9 * min(1.0, k * 1.6)
    if k < 0.85:
        n = a + math.pi / 2
        cv.vol(cv.m_cap(hc, polar(hc, a + math.pi, 46), 2.6), TIME, depth=1, line=False)
        pts = [polar(polar(hc, a, -12), n, -16), polar(polar(hc, a, 12), n, -16), polar(polar(hc, a, 12), n, 16), polar(polar(hc, a, -12), n, 16)]
        cv.vol(cv.m_poly(pts), TIME, depth=3, line=False, form=0.5, bias=-0.1)
    img = cv.render(outline=False)
    a_ = img[:, :, 3] > 0
    th = bayer(FH, FW)
    img[a_ & (th < 0.3)] = 0
    img[a_ & (img[:, :, 3] > 0), 3] = 170
    if k >= 0.6:
        t = (k - 0.6) / 0.4
        for i in range(24):
            x = FW / 2 + (i - 12) * 3.2 * (0.5 + t)
            dot(img, x, FH - 3 - abs(i - 12) * 0.2, 0, C("#9ff6ff", int(230 * (1 - t * 0.6))))
    return img


def pendulum(state, k=0.0, seed=0):
    """Its pendulum on its own (where the players strike it): swinging (k: its angle), hit (a flash), broken (the bob
    falls off its snapped rod). Pivot at the top centre of the frame (drawn here at the frame's top)."""
    cv = Rig(size=(FW, FH), center=(FW / 2, 0))
    tip = (FW / 2, 3)
    a = math.pi / 2 + k
    L = 40
    bob = polar(tip, a, L)
    if state == "broken":
        bob = (bob[0] + 10 * seed, bob[1] + 8 * seed)
        cv.vol(cv.m_cap(tip, polar(tip, a, 16), 2.0), BRONZE, depth=1, line=1)
    else:
        cv.vol(cv.m_cap(tip, bob, 2.0), BRONZE, depth=1, line=1)
    if not (state == "broken" and seed >= 3):
        cv.vol(cv.m_ell(bob, 13, 13), BRONZE, depth=4, form=0.4)
        cv.vol(cv.m_ell(bob, 9.5, 9.5), STEEL, depth=3, line=1, bias=0.05)
        if state == "broken":
            cv.tlines([polar(bob, -2.0, 12), bob, polar(bob, 0.9, 12)], SOOT, 0.2)
    img = cv.render(outline=True)
    if state == "hit":
        img = flash(img, 0.6)
    if state == "broken":
        rng = np.random.RandomState(SEED + 400 + seed)
        for i in range(10 + 4 * seed):
            ang = rng.uniform(0, TAU)
            d = 8 + 5 * seed * rng.uniform(0.5, 1.0)
            dot(img, bob[0] + math.cos(ang) * d, bob[1] + math.sin(ang) * d, 0, [C("#ffe6a0"), C("#b46c2c"), C("#9ff6ff")][i % 3])
    return img


def rewind_fx(k, seed=0):
    """The rewind over it: a dial of cyan whose hand runs backward (k: its turn)."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH / 2)
    for i in range(60):
        t = i / 60 * TAU
        dot(img, c[0] + math.cos(t) * 26, c[1] + math.sin(t) * 26, 0, C("#9ff6ff", 200))
    for i in range(12):
        t = i / 12 * TAU
        for d in (22, 23):
            dot(img, c[0] + math.cos(t) * d, c[1] + math.sin(t) * d, 0, C("#e8ffff"))
    a = -math.pi / 2 - k * TAU
    for d in range(2, 21):
        dot(img, c[0] + math.cos(a) * d, c[1] + math.sin(a) * d, 0 if d > 4 else 1, C("#ffffff"))
    for j in range(1, 4):  # its trail (where the hand was)
        aa = a + j * 0.25
        for d in range(6, 20, 2):
            dot(img, c[0] + math.cos(aa) * d, c[1] + math.sin(aa) * d, 0, C("#39d8f0", 220 - 50 * j))
    return img


def fx_frames():
    clips = [("onde", [shock(k, seed=i) for i, k in enumerate((0.0, 0.25, 0.5, 0.75, 1.0))], dict(fps=12, loop=False)),
             ("echo", [echo(k, seed=i) for i, k in enumerate((0.0, 0.3, 0.55, 0.75, 0.9, 1.0))], dict(fps=12, loop=False)),
             ("balancier", [pendulum("swing", swing(i / 8)) for i in range(8)], dict(fps=8, loop=True)),
             ("balancier_touche", [pendulum("hit", 0.2), pendulum("swing", 0.25)], dict(durations=[0.06, 0.1], loop=False)),
             ("balancier_brise", [pendulum("broken", 0.3, seed=s) for s in range(4)], dict(fps=10, loop=False)),
             ("rembobinage", [rewind_fx(i / 8, seed=i) for i in range(8)], dict(fps=12, loop=True))]
    return pack(clips, FW, FH, columns=10)


def fx_strips():
    img, meta = fx_frames()
    names = [("Onde de choc d'un coup de marteau", ["onde"]), ("Écho d'un coup de la boucle d'avant", ["echo"]),
             ("Son balancier : il bat, touché, brisé", ["balancier", "balancier_touche", "balancier_brise"]),
             ("Le temps rembobiné", ["rembobinage"])]
    return [(lab, strip([f for c in clips for f in frames_of(img, meta, FW, FH, c)])) for lab, clips in names]


def balancier_frames():
    """Its balance wheel as an enemy of its fight (forgeron_fourneau_balancier, data/enemies: it comes out on its back before a
    rewind; broken, the hour stops rewinding): idle (it swings), hurt, death (broken) — the same drawings as its effects."""
    clips = [("idle", [pendulum("swing", swing(i / 8)) for i in range(8)], dict(fps=8, loop=True)),
             ("hurt", [pendulum("hit", 0.2), pendulum("swing", 0.25)], dict(durations=[0.06, 0.1], loop=False)),
             ("death", [pendulum("broken", 0.3, seed=s) for s in range(4)], dict(fps=10, loop=False))]
    return pack(clips, FW, FH, columns=8)


def heat_mark(k, tint, seed=0, embers=10, rise=1.0):
    """A mark on the ground made of heat (no flat shape): a soft glow spread along the floor (an ellipse whose light falls off
    smoothly to nothing at its edge, its heat rippling: rows shifted by a sine), dithered at its rim, embers rising from it.
    `k` (0..1): how strong (an alert filling up), `tint`: its colour ramp from the core to the edge."""
    img = np.zeros((FH, FW, 4), np.uint8)
    yy, xx = np.mgrid[0:FH, 0:FW].astype(np.float32)
    ripple = 2.0 * np.sin(yy * 0.55 + seed * 0.9 + k * 6.0)
    dx = (xx + ripple - FW / 2) / (FW * 0.46)
    dy = (yy - (FH - 4)) / (10.0 + 10.0 * k)
    r = np.sqrt(dx * dx + dy * dy)
    light = np.clip(1.0 - r, 0.0, 1.0) ** 1.6 * (0.35 + 0.65 * k)
    light *= (yy <= FH - 2)
    th = bayer(FH, FW)
    on = light > th * 0.35 + 0.04
    ramp = [np.array(C(h)[:3], np.float32) for h in tint]
    idx = np.clip((1.0 - light) * (len(ramp) - 1), 0, len(ramp) - 1)
    lo = np.floor(idx).astype(int)
    hi = np.minimum(lo + 1, len(ramp) - 1)
    f = (idx - lo)[..., None]
    rgb = np.stack(ramp)[lo] * (1 - f) + np.stack(ramp)[hi] * f
    img[on, :3] = rgb[on].astype(np.uint8)
    img[on, 3] = np.clip(60 + 190 * light[on], 0, 255).astype(np.uint8)
    rng = np.random.RandomState(SEED + 700 + seed)
    for i in range(int(embers * (0.4 + 0.6 * k))):
        x = FW / 2 + rng.uniform(-0.42, 0.42) * FW
        y = FH - 4 - rng.uniform(0, 1) * (8 + 34 * k * rise)
        dot(img, x, y, int(rng.randint(0, 2)), C(tint[i % 2], 230))
    return img


def combat_frames():
    """The sheet of its fight (its rules' « fx », drawn by the combat screen with textures only): the shock wave of a blow, the echo of a blow (its
    ghost hammer) and the heat that marks its spot as it comes, the rewind (its dial of cyan hands running backward), and
    the two sides of the pinch around it (bronze heat while a side waits for its players, cyan once held)."""
    clips = [("onde", [shock(k, seed=i) for i, k in enumerate((0.0, 0.25, 0.5, 0.75, 1.0))], dict(fps=12, loop=False)),
             ("echo", [echo(k, seed=i) for i, k in enumerate((0.0, 0.3, 0.55, 0.75, 0.9, 1.0))], dict(fps=12, loop=False)),
             ("marque", [heat_mark(i / 7, ["#ffffff", "#9ff6ff", "#39d8f0", "#1fa8a8"], seed=i) for i in range(8)], dict(fps=10, loop=False)),
             ("rembobinage", [rewind_fx(i / 8, seed=i) for i in range(8)], dict(fps=12, loop=True)),
             ("tenaille", [heat_mark(0.55 + 0.2 * swing(i / 6), ["#fff2c0", "#ffd070", "#e8a84e", "#b46c2c"], seed=10 + i, embers=8, rise=0.6)
                           for i in range(6)], dict(fps=8, loop=True)),
             ("tenaille_tenue", [heat_mark(0.8 + 0.2 * swing(i / 6), ["#ffffff", "#e8ffff", "#9ff6ff", "#39d8f0"], seed=20 + i, embers=12, rise=0.8)
                                 for i in range(6)], dict(fps=8, loop=True))]
    return pack(clips, FW, FH, columns=8)


def outputs():
    return boss_outputs(NAME, draw, CLIPS, PARTS, ALIASES, [("%s_fx" % NAME, fx_frames(), FW, FH, [FW // 2, FH]),
                                                          ("%s_balancier" % NAME, balancier_frames(), FW, FH, [FW // 2, FH]),
                                                          ("%s_combat" % NAME, combat_frames(), FW, FH, [FW // 2, FH])])


PICKS = [("Repos", idle()[0]), ("Marche", move()[2]), ("Marteau levé", frappe_tele()[3]), ("Coup de marteau : l'onde", frappe()[1]),
         ("Balayage : il arme", balayage_tele()[3]), ("Balayage", balayage()[2]), ("Rembobine : il s'ouvre", rembobine_tele()[3]),
         ("Ses PV reviennent en arrière", rembobine()[2]), ("Touché", hurt()[0]), ("Rugissement de phase", roar()[3]), ("Mort", death()[5])]


def do_review(path):
    return review(path, "LE FORGERON-FOURNEAU — gardien de la Forge en Boucle (raid « L'Horloger »), aperçu ×3",
                  "Un forgeron qui est son propre fourneau : un tonneau de fonte rivetée, la porte du foyer dans le ventre, une cheminée "
                  "dans le dos, un dôme de poêle pour tête et une fente de feu pour regard ; son grand marteau de forge ; un bras de "
                  "bronze lui tend dans le dos son balancier (le briser arrête la boucle). Phase 1 : porte fermée, fumée. Phase 2 : la "
                  "porte arrachée sur un gond, la cheminée crache des flammes, le marteau rougi. Phase 3 : le dôme arraché (la tête "
                  "en brasier), le tonneau fendu sur un cœur blanc, le marteau fondu en masse hérissée, des anneaux de temps autour "
                  "du balancier ; il se voûte.", PHASES, PICKS, draw, fx_strips())


if __name__ == "__main__":
    from boss_o_kit import main
    main(sys.argv, outputs, do_review, NAME, "boss_o_forgeron.py")
