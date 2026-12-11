"""LE PÈLERIN, le gardien des Ruines d'Aethra (gigaboss du raid de clan « L'Horloger », docs/HORLOGER.md « Les gigaboss
de l'Horloger »), drawn before its fight is coded (no data/enemies yet: nothing of it shows in the game).

A tall pilgrim walking time backward: a long hooded robe of violet cloth, its hem floating above the ground (stones fall
UP from under it, back to the ruins they came from), a mask of pale stone in the shadow of its hood (two slits of violet
light, the serene face of a statue), wide sleeves, thin hands of stone, and behind its head its halo of clock hands: a
ring of brass bristling with hour and minute hands.  Its staff of brass ends in a hairspring curled like a crook, a
little pendulum swinging from it.  Three-quarter view facing right (the game flips it).  The light of the game: top
left.

Three phase sheets, its silhouette changing with its health:
  * 1 « Le retour »        sprites/enemies/pelerin.png     whole: hood up, its halo of twelve hands;
  * 2 « L'usure »          sprites/enemies/pelerin_p2.png  its robe torn to strips (the brass of its frame shows), a
    second ring of hands turning the other way, stones of the ruins circling it;
  * 3 « Le commencement »  sprites/enemies/pelerin_p3.png  its hood thrown back (its head of cracked stone, violet light in
    the cracks), its halo a great wheel of hands, its robe come apart in floating shards.
Clips: idle 6, walk 6 (= move: it glides), frappe_tele 4 / frappe 5 (the staff raised, then down: its blows are played
backward in the fight, `frappe_envers` the same frames in reverse; = telegraph / attack), aiguilles_tele 4 / aiguilles 4
(its arms flung open: the hands of its halo fly out — its halo empty — then `retour` 4: they come back to it; =
telegraph_special / special), colonnes_tele 4 / colonnes 4 (its staff planted, its head bowed: the columns rise; =
summon), hurt 2, roar 6, death 10.

Also the sheet of its attacks (pelerin_fx, 64x96 frames, pivot at the bottom centre): a hand of its halo flying (and
coming back), the mark of a blow that comes before the blow (an impact drawn backward: it shrinks to a point), a column
of the ruins rising from the ground (its drums assembling), and the stones that fall up.  And its starting hit parts
(assets/hitparts/pelerin*.json: tête, auréole, robe, bras, bâton, pierres).

    python3 tools/assetgen/characters/boss_o_pelerin.py [--check | --review out.png]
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
from boss_o_kit import (DESIGN_GY, TAU, Pose, Rig, bayer, boss_outputs, dot, ease, fade, flash, folds, frames_of, ghost, glow, ik, label_frame,  # noqa: E402
                        lp, mat, pack, polar, review, smooth, sparks, strip, trim, wave)

NAME = "pelerin"
GY = DESIGN_GY
SEED = 84101
SCALE = 1.0
PARTS = ["robe", "tête", "auréole", "bras", "bâton", "pierres"]
PHASES = ["Le retour", "L'usure", "Le commencement"]

ROBE = mat("pl_robe", ["#dcb4ff", "#ae80e6", "#8256bc", "#5c3890", "#3e2266", "#26123e"])
ROBE_IN = mat("pl_robe_in", ["#7a50b0", "#5a3890", "#3e2468", "#281446", "#180a2c"])
STONE = mat("pl_stone", ["#f6eeff", "#d0c2e6", "#a494c0", "#786894", "#52446c", "#32284a"])
BRASS = mat("pl_brass", ["#fff2c0", "#e9c672", "#c29440", "#8a6230", "#54401e"])
BRASS_DK = mat("pl_brass_dk", ["#c29440", "#8a6230", "#5e4a24", "#383018"])
SHADOW = mat("pl_shadow", ["#2a1c44", "#1c1030", "#120a20", "#0a0614"], outline=None)
DISC = mat("pl_disc", ["#5a3890", "#3e2266", "#26123e", "#160a26"], outline=None)
LIGHT = [mat("pl_light%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#ffffff", "#f0c8ff", "#d6a8ff", "#a678e0"],
    ["#ffffff", "#fbe4ff", "#e8beff", "#c08af0"],
    ["#ffffff", "#ffffff", "#f6deff", "#d6a8ff"]))]
GHOST = [C("#d6a8ff", 70), C("#f0c8ff", 70), C("#ffffff", 90)]
GLOW = [C("#d6a8ff"), C("#f0c8ff"), C("#ffffff")]


# ============================================================================ the skeleton
class Body:
    """Its joints for a pose: it floats (`lift`), leans forward (`lean`) and bows (`bow`); its narrow shoulders, its head
    (forward: it stoops), the centre of its halo, its hands (targets: both on its staff at rest) and its staff (a grip
    and an angle), the wind of time in its pèlerine (`wind`)."""

    def __init__(self, p, phase):
        lean = p.get("lean", 0.0)
        bow = p.get("bow", 0.0)
        bx, by = 100.0 + p.dx, p.dy - p.get("lift", 0.0)
        self.lean, self.bow = lean, bow
        self.hem = (bx - 4 - 8 * lean, 190.0 + by)
        self.waist = (bx + 2 + 14 * lean, 126.0 + by + 6 * bow)
        self.sh_l = (bx - 8 + 26 * lean + 8 * bow, 74.0 + by + 10 * bow)
        self.sh_r = (bx + 16 + 26 * lean + 8 * bow, 72.0 + by + 10 * bow)
        self.head = (bx + 16 + 32 * lean + 16 * bow + p.get("hx", 0.0), 50.0 + by + 20 * bow + p.get("hy", 0.0))
        self.halo = (self.head[0] - 8, self.head[1] - 4)
        self.hand_r = p.get("hr", (bx + 38 + 20 * lean, 98.0 + by))
        self.hand_l = p.get("hl", (bx + 37 + 20 * lean, 114.0 + by))
        self.elbow_l = ik(self.sh_l, self.hand_l, 30, 32, bend=p.get("bl", -1.0))
        self.elbow_r = ik(self.sh_r, self.hand_r, 28, 30, bend=p.get("br", -1.0))
        self.staff_a = p.get("sa", -math.pi / 2 - 0.04)  # from its grip toward its crook
        self.grip = p.get("sg", self.hand_r)
        self.halo_on = p.get("halo", 1.0)
        self.turn = p.get("turn", 0.0)
        self.wind = p.get("wind", 0.0)


# ============================================================================ its parts
def halo(cv, b, p, phase):
    """Its halo: a ring of brass behind its head bristling with clock hands (12; from its second phase a second ring
    turning the other way; at its last a great wheel of 24, a disc of dark glass inside it so its head stands out).
    Only `halo_on` of them are there (the others fly)."""
    c = b.halo
    cv.tag = "auréole"
    rings = [(24.0, 12, 1.0, b.turn)]
    if phase == 1:
        rings.append((34.0, 12, 0.8, -b.turn * 1.3 + 0.13))
    if phase == 2:
        rings = [(28.0, 24, 1.3, b.turn)]
        cv.vol(cv.m_ell(c, 27, 27), DISC, depth=3, tag="auréole", line=False, form=0.3)
    for r, n, scale_, turn in rings:
        cv.vol(cv.m_ring(c, r - 2.2, r), BRASS, depth=2, tag="auréole", line=1, form=0.6)
        keep = int(round(n * b.halo_on))
        for k in range(n):
            if k >= keep:
                continue
            a = turn + k * TAU / n - math.pi / 2
            long_ = k % 2 == 0
            L = (30 if long_ else 20) * scale_
            base = polar(c, a, r + 1)
            tip = polar(c, a, r + L)
            w = 1.6 if long_ else 2.4
            nrm = a + math.pi / 2
            if long_:
                pts = [polar(base, nrm, w), polar(tip, a, -6), polar(polar(tip, a, -7), nrm, 3.2), tip, polar(polar(tip, a, -7), nrm, -3.2),
                       polar(tip, a, -6), polar(base, nrm, -w)]
            else:
                mid = polar(c, a, r + L * 0.6)
                pts = [polar(base, nrm, w * 0.7), polar(mid, nrm, w * 1.8), tip, polar(mid, nrm, -w * 1.8), polar(base, nrm, -w * 0.7)]
            cv.vol(cv.m_poly(pts), BRASS if phase < 2 else LIGHT[2], depth=1, tag="auréole", line=1, form=0.5, bias=0.05 if long_ else -0.05)


def staff(cv, b, p, phase):
    """Its staff of brass, its crook a hairspring, a little pendulum swinging from it."""
    g = b.grip
    a = b.staff_a
    top = polar(g, a, 96)
    butt = polar(g, a, -108)
    cv.tag = "bâton"
    cv.vol(cv.m_cap(butt, top, 2.6, 2.2), BRASS, depth=2, tag="bâton", form=0.6)
    for t in (0.1, 0.86):
        q = lp(butt, top, t)
        cv.vol(cv.m_cap(polar(q, a, -2), polar(q, a, 2), 3.8), BRASS_DK, depth=1, tag="bâton", line=1)
    pts = []
    for i in range(26):
        t = i / 25
        ang = a + math.pi / 2 + t * TAU * 1.25
        r = 13 * (1 - t * 0.85)
        pts.append(polar(polar(top, a, 12), ang, r))
    cv.vol(cv.m_chain(pts, [2.6 - 1.4 * i / 25 for i in range(26)]), BRASS, depth=1, tag="bâton", line=1, form=0.5)
    hook = polar(polar(top, a, 12), a + math.pi / 2, 13)
    sw = p.get("swing", 0.0)
    bob = polar(hook, math.pi / 2 + sw, 18)
    cv.vol(cv.m_cap(hook, bob, 0.8), BRASS, depth=1, tag="bâton", line=1)
    cv.vol(cv.m_ell(bob, 4.2, 4.2), BRASS, depth=2, tag="bâton", line=1)
    cv.vol(cv.m_ell(bob, 2.0, 2.0), LIGHT[phase], depth=1, tag="bâton", line=False, flat=0.8)


def robe(cv, b, p, phase):
    """Its robe: tall and narrow, falling from its shoulders in deep vertical folds, its hem fraying into strands that
    trail behind it as it glides (more torn at its second phase, come apart in shards at its last)."""
    sl, sr, w, hm = b.sh_l, b.sh_r, b.waist, b.hem
    trail = p.get("trail", 0.0)
    cv.tag = "robe"
    pts = [(sl[0] - 2, sl[1] - 4), (sr[0] + 2, sr[1] - 6), (sr[0] + 8, sr[1] + 16), (w[0] + 14, w[1]), (hm[0] + 34, hm[1] - 14),
           (hm[0] + 36, hm[1] + 8), (hm[0] - 30 - 16 * trail, hm[1] + 8), (hm[0] - 30 - 16 * trail, hm[1] - 14 - 6 * trail), (w[0] - 22 - 8 * trail, w[1] + 6),
           (sl[0] - 10, sl[1] + 18)]
    m = cv.m_poly(smooth(pts, 2))
    nb = 7 if phase == 0 else 6
    # The strands of its hem: the ridges of its folds hang lowest (cut on the fold phase), longer at the back.
    q0 = cv.T((0, hm[1] - 16))[1]
    probe = np.zeros_like(m)
    probe |= m
    theta = folds(cv, m, ROBE, 2.5, nb, sway=p.get("sway", 0.0) + trail * 0.6, tag="robe", depth_=0.9)
    under = cv.py > q0
    strand = 0.5 + 0.5 * np.cos(theta)
    L = (14 if phase == 0 else 22 if phase == 1 else 18) + 10 * trail
    cut = m & under & ((cv.py - q0) > 4 + strand ** 2 * L)
    if phase == 2:  # its lower robe in shards: rows of pieces gone
        cut |= m & under & ((((np.floor(cv.px / 4) * 7 + np.floor(cv.py / 5) * 3) % 5) == 0))
    cv.erase(cut)
    if phase >= 1:  # its frame of brass where the robe is torn: a spine
        spine = cv.m_cap((w[0] - 2, w[1] + 10), (hm[0] + 2, hm[1] + 6), 2.2)
        cv.vol(spine & ~(cv.mat >= 0), BRASS_DK, depth=1, tag="robe", line=1)
    # The rope at its waist, a little dial hanging from it.
    cv.vol(cv.m_cap((w[0] - 22, w[1] + 3), (w[0] + 14, w[1] - 1), 2.0) & m, BRASS_DK, depth=1, tag="robe", line=1)
    d = (w[0] + 6, w[1] + 14)
    cv.vol(cv.m_cap((w[0] + 4, w[1]), d, 0.8), BRASS_DK, depth=1, tag="robe", line=1)
    cv.vol(cv.m_ell(d, 4.5, 4.5), BRASS, depth=2, tag="robe", line=1)
    cv.vol(cv.m_ell(d, 2.8, 2.8), STONE, depth=1, tag="robe", line=1, bias=0.1)


def pelerine(cv, b, p, phase, front):
    """Its pèlerine (a short cape) cut in panels, floating back in the wind of time (`wind`: it flaps). The back panels
    first (`front` False), the front ones over its robe after."""
    sl, sr = b.sh_l, b.sh_r
    wind = b.wind
    cv.tag = "robe"
    panels = [(0.0, 1.0), (0.3, 1.15), (0.62, 1.05), (0.95, 0.9)]
    for k, (t, ln) in enumerate(panels):
        if front != (k >= 2):
            continue
        root = lp((sl[0] - 6, sl[1] - 2), (sr[0] + 6, sr[1] - 4), t)
        flap = math.sin(wind + k * 1.3)
        tip = (root[0] - (30 + 10 * k) * ln - 6 * flap, root[1] + (22 + 6 * k) * ln - 4 * flap)
        mid = lp(root, tip, 0.5)
        nrm = math.atan2(tip[1] - root[1], tip[0] - root[0]) + math.pi / 2
        pts = [polar(root, nrm, 9), polar(polar(mid, nrm, 9), 0, 0), polar(tip, nrm, 2), tip, polar(polar(mid, nrm, -6), 0, 0), polar(root, nrm, -7)]
        cv.vol(cv.m_poly(smooth(pts, 2)), ROBE if k >= 2 else ROBE_IN, depth=4, tag="robe", form=0.5, bias=0.06 if k >= 2 else 0.0)
    if front:  # its collar
        cv.vol(cv.m_ell(lp(sl, sr, 0.55), 15, 5, -0.1), ROBE, depth=3, tag="robe", line=1, bias=0.08)


def hood(cv, b, p, phase):
    """Its hood, deep, framing a big mask of pale stone (two slits of violet light, a clock hand engraved on its brow);
    at its last phase the hood fallen on its shoulders, its head of cracked stone shining in the middle of its wheel."""
    h = b.head
    cv.tag = "tête"
    light = LIGHT[phase]
    if phase < 2:
        hood_pts = [(h[0] - 18, h[1] + 24), (h[0] - 24, h[1] + 6), (h[0] - 30, h[1] - 8), (h[0] - 40, h[1] - 14), (h[0] - 22, h[1] - 22),
                    (h[0] - 4, h[1] - 26), (h[0] + 14, h[1] - 21), (h[0] + 24, h[1] - 6), (h[0] + 23, h[1] + 14), (h[0] + 12, h[1] + 26)]
        cv.vol(cv.m_poly(smooth(hood_pts, 2)), ROBE, depth=6, tag="tête", form=0.45)
        opening = [(h[0] - 6, h[1] + 22), (h[0] - 9, h[1] - 2), (h[0] + 1, h[1] - 18), (h[0] + 17, h[1] - 13), (h[0] + 22, h[1] + 8),
                   (h[0] + 14, h[1] + 24)]
        cv.vol(cv.m_poly(smooth(opening, 2)), SHADOW, depth=2, tag="tête", line=1)
        face = (h[0] + 6, h[1] + 3)
    else:
        cv.vol(cv.m_poly(smooth([(h[0] - 26, h[1] + 26), (h[0] - 16, h[1] + 14), (h[0] + 8, h[1] + 18), (h[0] + 20, h[1] + 28), (h[0] - 4, h[1] + 34)],
                                1)), ROBE, depth=3, tag="tête", line=1)  # the hood fallen on its shoulders
        face = (h[0] + 2, h[1] + 1)
    # The mask: big, pale, lit; its brow, its cheeks, its chin.
    fx, fy = face
    sz = 1.0 if phase < 2 else 1.18
    mask = [(fx - 9 * sz, fy + 15 * sz), (fx - 11 * sz, fy - 2 * sz), (fx - 6 * sz, fy - 14 * sz), (fx + 4 * sz, fy - 16 * sz), (fx + 11 * sz, fy - 8 * sz),
            (fx + 12 * sz, fy + 6 * sz), (fx + 6 * sz, fy + 17 * sz), (fx - 2 * sz, fy + 19 * sz)]
    cv.vol(cv.m_poly(smooth(mask, 2)), STONE, depth=4, tag="tête", line=1, bias=0.1, form=0.5)
    if phase == 2:
        for line in ([(fx - 2, fy - 16), (fx, fy - 9), (fx - 4, fy - 4), (fx - 1, fy + 3)], [(fx + 6, fy - 14), (fx + 9, fy - 8), (fx + 7, fy - 3)],
                     [(fx - 8, fy + 6), (fx - 4, fy + 12)]):
            cv.tlines(line, light, 0.95)
    # A clock hand engraved on its brow (glowing), the ridge of its nose, its mouth (a thin line).
    cv.tlines([(fx + 1, fy - 6), (fx + 1, fy - 14)], light, 0.85)
    cv.tlines([(fx - 1, fy - 12), (fx + 1, fy - 15), (fx + 3, fy - 12)], light, 0.85)
    cv.tlines([(fx + 5, fy + 2), (fx + 7, fy + 8)], STONE, 0.25)
    cv.tlines([(fx - 1, fy + 13), (fx + 6, fy + 12)], STONE, 0.2)
    # Its eyes: two deep sockets in the stone, a slit of violet light in each, seen from afar.
    for ex, ey, wd in ((fx - 3, fy, 4.4), (fx + 8, fy - 0.5, 3.4)):
        cv.vol(cv.m_ell((ex, ey), wd + 1.2, 3.0, 0.12), SHADOW, depth=1, tag="tête", line=False)
        cv.vol(cv.m_ell((ex, ey), wd, 1.4, 0.12), light, depth=1, tag="tête", line=False, flat=0.7 + 0.3 * p.get("look", 0.0))


def hand(cv, ha, a2, bias, grip=None):
    """A long thin hand of stone: a palm, four long fingers (curled round its staff when it holds it, `grip`)."""
    palm = cv.m_ell(polar(ha, a2, -1), 4.5, 3.4, a2)
    cv.vol(palm, STONE, depth=2, tag="bras", line=1, bias=bias)
    for f in range(4):
        if grip is not None:  # curled round the staff (its angle `grip`): across it, toward the viewer
            c = polar(ha, grip, (f - 1.5) * 2.6)
            m = cv.m_cap(polar(c, grip + math.pi / 2, 3), polar(c, grip + math.pi / 2, -6), 1.3, 1.0)
        else:
            base = polar(polar(ha, a2, 2), a2 + math.pi / 2, (f - 1.5) * 2.2)
            m = cv.m_cap(base, polar(base, a2 + (f - 1.5) * 0.12, 9 - abs(f - 1.5) * 1.5), 1.3, 0.8)
        cv.vol(m, STONE, depth=1, tag="bras", line=1, bias=bias + 0.06)


def arm(cv, b, side, p, phase):
    """An arm in a wide soft sleeve: the sleeve bends at the elbow, flares toward the wrist and its opening hangs
    (gravity); a long thin hand of stone."""
    sh, el, ha = (b.sh_l, b.elbow_l, b.hand_l) if side < 0 else (b.sh_r, b.elbow_r, b.hand_r)
    near = side > 0
    cv.tag = "bras"
    a1 = math.atan2(el[1] - sh[1], el[0] - sh[0])
    a2 = math.atan2(ha[1] - el[1], ha[0] - el[0])
    wrist = polar(ha, a2, -6)
    up = cv.m_cap(sh, el, 7, 8)
    n2 = a2 + math.pi / 2
    o1, o2 = polar(wrist, n2, 10), polar(wrist, n2, -10)
    low = o1 if o1[1] > o2[1] else o2
    high = o2 if low is o1 else o1
    drape = (low[0] - math.cos(a2) * 4, low[1] + 14)
    sleeve = [polar(el, n2, 8), high, polar(wrist, a2, 2), low, drape, lp(drape, polar(el, n2, -8), 0.5), polar(el, n2, -8)]
    mt = ROBE if near else ROBE_IN
    cv.vol(up, mt, depth=4, tag="bras", form=0.4)
    cv.vol(cv.m_poly(smooth(sleeve, 2)), mt, depth=4, tag="bras", form=0.5, bias=0.04)
    cv.tlines([lp(el, wrist, 0.2), lp(polar(el, n2, -3), drape, 0.6)], mt, 0.15)  # a fold down the sleeve
    cv.vol(cv.m_ell(polar(wrist, a2, 1), 4, 8, a2) & cv.m_poly(smooth(sleeve, 2)), SHADOW, depth=1, tag="bras", line=False)
    holds = p.get("holds", 2.0)
    grips = (side > 0 and holds >= 1) or (side < 0 and holds >= 2)
    hand(cv, ha, a2, 0.0 if near else -0.1, grip=b.staff_a if grips else None)


def stones(cv, b, p, phase):
    """Stones of the ruins falling up from under its hem (back to where they came from); at its second phase more of
    them circle it."""
    cv.tag = "pierres"
    rng = np.random.RandomState(SEED + 11)
    n = 5 if phase == 0 else 8
    t0 = p.get("rise", 0.0)
    for k in range(n):
        x = b.hem[0] - 40 + rng.uniform(0, 90)
        y0 = GY - 2
        y = y0 - ((t0 * 18 + k * 7.0) % 26)
        s = rng.uniform(2.5, 5.0) * (1.0 - ((t0 * 18 + k * 7.0) % 26) / 40)
        a = rng.uniform(0, TAU) + t0
        pts = [polar((x, y), a + j * TAU / 5 + rng.uniform(-0.3, 0.3), s * rng.uniform(0.7, 1.2)) for j in range(5)]
        cv.vol(cv.m_poly(pts), STONE, depth=2, tag="pierres", line=1, bias=-0.08)
    if phase >= 1:
        for k in range(6):
            a = b.turn * 1.5 + k * TAU / 6
            q = (b.waist[0] + math.cos(a) * 62, b.waist[1] - 10 + math.sin(a) * 22)
            if math.sin(a) < -0.2:
                continue  # behind it
            s = 5 + (k % 3)
            pts = [polar(q, a + j * TAU / 5, s * (0.8 + 0.3 * ((j + k) % 2))) for j in range(5)]
            cv.vol(cv.m_poly(pts), STONE, depth=2, tag="pierres", line=1)


# ============================================================================ a frame
def draw(p, phase):
    b = Body(p, phase)
    cv = Rig.design(PARTS, SCALE)
    halo(cv, b, p, phase)
    pelerine(cv, b, p, phase, front=False)
    robe(cv, b, p, phase)
    stones(cv, b, p, phase)
    hood(cv, b, p, phase)
    pelerine(cv, b, p, phase, front=True)
    staff(cv, b, p, phase)
    arm(cv, b, -1, p, phase)
    arm(cv, b, 1, p, phase)
    img = cv.render(outline=True)
    drawn = img[:, :, 3] > 0
    img = post(img, cv, b, p, phase)
    return img, label_frame(img, cv.lab, drawn)


def post(img, cv, b, p, phase):
    emis = np.zeros(img.shape[:2], bool)
    for i, m in enumerate(cv.mats):
        if m.emissive:
            emis |= cv.mat == i
    if p.fade < 0.5:
        img = glow(img, emis, GLOW[phase], radius=2, alpha=150)
    rng = np.random.RandomState(SEED + p.seed * 7 + phase)
    if p.fade < 0.5:  # motes of violet light rising
        for _ in range(4 + 3 * phase):
            q = cv.T((b.hem[0] + rng.uniform(-60, 60), rng.uniform(b.head[1], GY)))
            dot(img, q[0], q[1], 0, GLOW[phase])
    if p.burst > 0:
        sparks(img, cv.T(p.get("bc", b.halo)), 30 + 40 * p.burst, int(12 + 14 * p.burst), [C("#ffffff"), C("#f0c8ff"), C("#d6a8ff")], SEED + p.seed)
    if p.fade < 0.9:
        img = ghost(img, GHOST[phase], p.seed)
    img = flash(img, p.flash)
    img = fade(img, p.fade, SEED + p.seed)
    return trim(img)


# ============================================================================ poses
def P(**k):
    return Pose(**k)


def lerp(a, b, t):
    return a + (b - a) * t


GRIP = (138.0, 98.0)  # its staff hand at rest (the other one just under it)


def idle():
    return [P(lift=2 + wave(i / 6, 2.0), turn=-i * TAU / 72, swing=0.35 * math.sin(i / 6 * TAU), rise=i / 6, wind=i / 6 * TAU, sway=0.15 * wave(i / 6),
              seed=i) for i in range(6)]


def move():
    """It glides, leaning into the wind of time: its pèlerine and the strands of its hem stream back."""
    return [P(lift=4 + wave(i / 6, 1.5), lean=0.16, trail=1.0, turn=-i * TAU / 72, swing=0.55 + 0.2 * math.sin(i / 6 * TAU), rise=i / 6,
              wind=i / 6 * TAU * 2, sway=-0.6 + 0.25 * wave(i / 6), hr=(146, 96), hl=(145, 112), sg=(146, 96), sa=-math.pi / 2 + 0.18, seed=10 + i)
            for i in range(6)]


def two(g, a, **k):
    """Both hands on its staff (grip `g`, the other hand 16 px down its haft)."""
    return P(hr=g, hl=polar(g, a, -16), sg=g, sa=a, **k)


def frappe_tele():
    """The staff raised in both hands over its head."""
    out = []
    for i, k in enumerate((0.0, 0.4, 0.8, 1.0)):
        g = lp(GRIP, (118, 26), ease(k))
        a = -math.pi / 2 - 0.04 + (-1.3) * ease(k)
        out.append(two(g, a, lean=-0.1 * k, bl=1.0, look=k, swing=0.3, turn=-0.1 * k, wind=k * 2, sway=0.3 * k, seed=20 + i))
    return out


def frappe():
    out = []
    for i, k in enumerate((0.35, 1.0, 1.0, 0.8, 0.5)):
        g = lp((118, 26), (170, 104), k)
        a = lerp(-math.pi / 2 - 1.35, 0.35, k)
        out.append(two(g, a, lean=0.35 * k, bow=0.3 * k, bl=1.0, look=1.0, swing=-0.6 * k, burst=0.8 if i == 1 else 0.0, bc=polar(g, a, 96),
                       turn=-0.2, wind=2 + k, sway=-0.4 * k, seed=30 + i))
    return out


def aiguilles_tele():
    """It draws in, its staff raised, its halo blazing."""
    return [P(lift=4 * k, lean=-0.1 * k, holds=1, hr=lp(GRIP, (146, 84), k), sg=lp(GRIP, (146, 84), k), hl=lp((137, 114), (110, 104), k), look=k,
              turn=-0.6 * k, swing=0.2, burst=0.3 * k, wind=k * 3, seed=40 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def aiguilles():
    """Its free arm flung open, its staff held high: the hands of its halo fly out (it is left bare)."""
    return [P(lift=6, lean=-0.18, holds=1, hr=(156, 54), sg=(156, 54), hl=(42, 72), bl=1.0, look=1.0, halo=h, turn=-0.6, swing=0.4,
              burst=0.6 if i == 0 else 0.0, wind=3 + i, sway=0.5, seed=50 + i) for i, h in enumerate((0.5, 0.0, 0.0, 0.0))]


def retour():
    """Its hands come back to its halo, one after another."""
    return [P(lift=4, lean=-0.1, holds=1, hr=lp((156, 54), GRIP, t), sg=lp((156, 54), GRIP, t), hl=lp((42, 72), (110, 104), t), bl=1.0,
              look=1.0 - t * 0.5, halo=h, turn=-0.6, swing=0.2, wind=5 + i, seed=55 + i) for i, (h, t) in enumerate(((0.25, 0.2), (0.5, 0.45), (0.75, 0.7),
                                                                                                                (1.0, 1.0)))]


def colonnes_tele():
    """It bows deep over its staff, planting it before it with both hands."""
    out = []
    for i, k in enumerate((0.0, 0.4, 0.8, 1.0)):
        g = lp(GRIP, (150, 104), k)
        out.append(two(g, -math.pi / 2 + 0.06 * k, lean=0.15 * k, bow=1.3 * k, lift=-6 * k, hy=6 * k, look=k, swing=0.1, turn=-0.4 * k, wind=k * 2,
                       seed=60 + i))
    return out


def colonnes():
    return [two((150, 104), -math.pi / 2 + 0.06, lean=0.15, bow=1.3, lift=-6 - 3 * (i == 0), hy=6, look=1.0, swing=0.0, turn=-0.4 - 0.1 * i,
                burst=0.9 if i == 0 else 0.3, bc=(150, GY - 4), rise=i / 4, wind=2 + i, seed=70 + i) for i in range(4)]


def hurt():
    return [P(dx=-6, lean=-0.2, lift=6, flash=0.6, turn=0.2, wind=1.0, sway=0.6, seed=80), P(dx=-3, lean=-0.1, lift=3, flash=0.2, wind=1.5, seed=81)]


def roar():
    out = []
    for i, k in enumerate((0.2, 0.6, 1.0, 1.0, 0.7, 0.3)):
        out.append(P(lift=10 * k, lean=-0.2 * k, holds=1, hr=lp(GRIP, (164, 50), k), sg=lp(GRIP, (164, 50), k), hl=lp((137, 114), (36, 62), k), bl=1.0,
                     hy=-4 * k, look=k, turn=-k * 0.8, wind=i, sway=0.6 * k, burst=k if i in (2, 3) else 0.0, flash=0.25 if i == 2 else 0.0,
                     seed=90 + i))
    return out


def death():
    out = []
    for i in range(10):
        t = i / 9
        out.append(P(lift=-4 * t, bow=1.2 * ease(t * 1.5), lean=0.2 * t, holds=0 if t > 0.3 else 2, hl=(118, 150 + 20 * t), hr=(140, 120 + 30 * t),
                     sg=(150, 110 + 40 * t), sa=-math.pi / 2 + 0.9 * t, look=1 - t, halo=1.0 - 0.6 * t, turn=-t, wind=i * 0.5,
                     fade=max(0.0, (t - 0.3) / 0.7), flash=0.4 if i == 1 else 0.0, rise=t * 2, seed=100 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("walk", move, dict(fps=6, loop=True)),
    ("frappe_tele", frappe_tele, dict(durations=[0.12, 0.14, 0.18, 0.26], loop=False)),
    ("frappe", frappe, dict(durations=[0.06, 0.1, 0.16, 0.16, 0.2], loop=False, events=[(1, "impact")])),
    ("frappe_envers", lambda: list(reversed(frappe())), dict(durations=[0.2, 0.16, 0.16, 0.1, 0.06], loop=False, events=[(3, "impact")])),
    ("aiguilles_tele", aiguilles_tele, dict(durations=[0.12, 0.14, 0.18, 0.26], loop=False)),
    ("aiguilles", aiguilles, dict(durations=[0.08, 0.12, 0.2, 0.3], loop=False, events=[(0, "needles")])),
    ("retour", retour, dict(durations=[0.12, 0.12, 0.12, 0.2], loop=False)),
    ("colonnes_tele", colonnes_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("colonnes", colonnes, dict(fps=8, loop=False, events=[(0, "columns")])),
    ("hurt", hurt, dict(durations=[0.08, 0.14], loop=False)),
    ("roar", roar, dict(durations=[0.12, 0.12, 0.14, 0.2, 0.16, 0.2], loop=False)),
    ("death", death, dict(durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.4], loop=False)),
]
ALIASES = {"move": "walk", "telegraph": "frappe_tele", "attack": "frappe", "telegraph_special": "aiguilles_tele", "special": "aiguilles",
           "summon": "colonnes"}


# ============================================================================ its attacks
FW, FH = 64, 96


def needle(k=0.0, back=False, seed=0):
    """A hand of its halo flying (pointing right: the game turns it), a trail of violet behind it (in front of it when
    it comes back: it flies tail first)."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    c = (FW / 2, FH / 2)
    a = 0.0
    long_ = seed % 2 == 0
    L = 30 if long_ else 22
    base, tip = polar(c, a, -L / 2), polar(c, a, L / 2)
    nrm = math.pi / 2
    if long_:
        pts = [polar(base, nrm, 1.8), polar(tip, a, -6), polar(polar(tip, a, -7), nrm, 3.4), tip, polar(polar(tip, a, -7), nrm, -3.4), polar(tip, a, -6),
               polar(base, nrm, -1.8)]
    else:
        mid = lp(base, tip, 0.6)
        pts = [polar(base, nrm, 1.6), polar(mid, nrm, 4.4), tip, polar(mid, nrm, -4.4), polar(base, nrm, -1.6)]
    cv.vol(cv.m_poly(pts), BRASS, depth=1, form=0.5)
    img = cv.render(outline=True)
    sgn = 1 if back else -1
    for i in range(12):
        x = c[0] + sgn * (L / 2 + 2 + i * 2.0)
        dot(img, x, c[1] + math.sin(i * 0.9 + k * 6) * 1.2, 0, C("#d6a8ff", 230 - i * 16))
    return glow(img, img[:, :, 3] > 0, C("#f0c8ff"), radius=1, alpha=110)


def reverse_mark(k):
    """The mark of a blow that comes before the blow: a burst drawn backward (`k` 0..1: wide and faint, closing to a
    bright point where the staff will land). At the bottom of its frame."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH - 6)
    r = 28 * (1.0 - k) + 2
    for i in range(36):
        t = i / 36 * TAU
        dot(img, c[0] + math.cos(t) * r, c[1] + math.sin(t) * r * 0.3, 0, C("#f0c8ff", int(120 + 130 * k)))
    for i in range(10):
        t = i / 10 * TAU + 0.3
        q0 = (c[0] + math.cos(t) * r * 1.3, c[1] + math.sin(t) * r * 0.4 - 6 * (1 - k))
        q1 = (c[0] + math.cos(t) * r * 0.7, c[1] + math.sin(t) * r * 0.2)
        for j in range(5):
            dot(img, q0[0] + (q1[0] - q0[0]) * j / 4, q0[1] + (q1[1] - q0[1]) * j / 4, 0, C("#d6a8ff", 200))
    if k > 0.6:
        dot(img, c[0], c[1], int(1 + 2 * (k - 0.6) / 0.4), C("#ffffff"))
    return img


def column(k, seed=0):
    """A column of the ruins rising under a player: its drums fly up from the ground and stack (`k` 0..1), its capital
    last. Bottom centre."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH))
    drums = 5
    shown = k * (drums + 1)
    for d in range(drums):
        t = min(1.0, max(0.0, shown - d))
        if t <= 0:
            continue
        y = FH - 2 - d * 15 - 15
        y_from = FH + 10
        yy = lerp(y_from, y, ease(t))
        cv.vol(cv.m_poly([(FW / 2 - 13, yy + 15), (FW / 2 - 12, yy), (FW / 2 + 12, yy), (FW / 2 + 13, yy + 15)]), STONE, depth=4, form=0.5)
        for f in (-6, 0, 6):
            cv.tlines([(FW / 2 + f, yy + 2), (FW / 2 + f, yy + 13)], STONE, 0.25)
    if shown > drums:
        t = min(1.0, shown - drums)
        yy = lerp(-10, FH - 2 - drums * 15 - 10, ease(t))
        cv.vol(cv.m_poly([(FW / 2 - 17, yy + 10), (FW / 2 - 15, yy), (FW / 2 + 15, yy), (FW / 2 + 17, yy + 10)]), STONE, depth=3, form=0.5)
        cv.vol(cv.m_ell((FW / 2, yy + 5), 3, 3), LIGHT[0], depth=1, line=False)
    img = cv.render(outline=True)
    rng = np.random.RandomState(SEED + 300 + seed)
    for i in range(int(10 * (1 - k)) + 2):
        dot(img, FW / 2 + rng.uniform(-24, 24), FH - 2 - rng.uniform(0, 10), 0, C("#a494c0"))
    img[FH - 1:] = 0
    return img


def rising_stone(k, seed=0):
    """A stone falling up (back into its ruins), turning, a violet trail under it."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    rng = np.random.RandomState(SEED + 400 + seed)
    c = (FW / 2, FH - 14 - k * (FH - 30))
    s = 7
    pts = [polar(c, k * 2 + j * TAU / 6 + rng.uniform(-0.2, 0.2), s * rng.uniform(0.75, 1.15)) for j in range(6)]
    cv.vol(cv.m_poly(pts), STONE, depth=3, form=0.5)
    img = cv.render(outline=True)
    for i in range(8):
        dot(img, c[0] + rng.uniform(-3, 3), c[1] + 9 + i * 3, 0, C("#d6a8ff", 200 - i * 22))
    return img


def fx_frames():
    clips = [("aiguille", [needle(k=i / 4, seed=i) for i in range(4)], dict(fps=12, loop=True)),
             ("aiguille_retour", [needle(k=i / 4, back=True, seed=i) for i in range(4)], dict(fps=12, loop=True)),
             ("marque_envers", [reverse_mark(k) for k in (0.0, 0.25, 0.5, 0.75, 0.9, 1.0)], dict(fps=10, loop=False)),
             ("colonne", [column(k, seed=i) for i, k in enumerate((0.15, 0.3, 0.45, 0.6, 0.75, 0.9, 1.0))], dict(fps=12, loop=False)),
             ("pierre", [rising_stone(i / 6, seed=i) for i in range(6)], dict(fps=10, loop=True))]
    return pack(clips, FW, FH, columns=12)


def fx_strips():
    img, meta = fx_frames()
    names = [("Aiguilles de son auréole : lancées, puis qui reviennent", ["aiguille", "aiguille_retour"]),
             ("La marque du coup, avant le coup (à rebours)", ["marque_envers"]),
             ("Une colonne qui se relève sous un joueur", ["colonne"]), ("Une pierre qui tombe vers le haut", ["pierre"])]
    return [(lab, strip([f for c in clips for f in frames_of(img, meta, FW, FH, c)])) for lab, clips in names]


def fight_animations(meta):
    """Its fight's small enemy, drawn with its effects sheet (no frame of its own): a hand of its halo hanging at the end of
    its flight (data/enemies/pelerin_aiguille.json: struck, it is sent back to him). Its pivot in its middle."""
    def clip(name, **over):
        c = {k: v for k, v in meta[name].items() if k != "next"}
        c.update(over)
        return c
    needle_ = {"texture": "sprites/enemies/%s_fx.png" % NAME, "frameWidth": FW, "frameHeight": FH, "pivot": [FW // 2, FH // 2 + 20],
               "clips": {"idle": clip("aiguille", fps=8, loop=True), "hurt": clip("aiguille_retour", fps=16, loop=False),
                         "death": clip("marque_envers", fps=14, loop=False)}}
    return [("animations/%s_aiguille.json" % NAME, (K.dumps(needle_) + "\n").encode())]


def outputs():
    fx = fx_frames()
    return boss_outputs(NAME, draw, CLIPS, PARTS, ALIASES, [("%s_fx" % NAME, fx, FW, FH, [FW // 2, FH])]) + fight_animations(fx[1])


PICKS = [("Repos", idle()[0]), ("Il glisse", move()[2]), ("Bâton levé", frappe_tele()[3]), ("Coup de bâton", frappe()[1]),
         ("Aiguilles : il se recueille", aiguilles_tele()[3]), ("Aiguilles lancées (auréole vide)", aiguilles()[1]),
         ("Elles reviennent", retour()[1]), ("Colonnes : bâton planté", colonnes()[0]), ("Touché", hurt()[0]),
         ("Rugissement de phase", roar()[3]), ("Mort", death()[5])]


def do_review(path):
    return review(path, "LE PÈLERIN — gardien des Ruines d'Aethra (raid « L'Horloger »), aperçu ×3",
                  "Un grand pèlerin qui remonte le temps : une longue robe violette à capuche dont l'ourlet flotte au-dessus du sol "
                  "(des pierres y tombent vers le haut), un masque de pierre pâle aux fentes de lumière, et derrière sa tête son auréole "
                  "d'aiguilles d'horloge ; son bâton de laiton finit en spiral, un petit balancier y pend. Ses coups se jouent à l'envers "
                  "(la marque d'abord), ses aiguilles reviennent vers lui (son auréole se vide puis se remplit), des colonnes se relèvent. "
                  "Phase 1 : entier, douze aiguilles. Phase 2 : la robe en lambeaux (son armature de laiton paraît), un second anneau "
                  "d'aiguilles qui tourne à l'envers, des pierres en orbite. Phase 3 : la capuche tombée (tête de pierre fêlée de lumière), "
                  "une grande roue de 24 aiguilles, la robe en éclats.", PHASES, PICKS, draw, fx_strips())


if __name__ == "__main__":
    from boss_o_kit import main
    main(sys.argv, outputs, do_review, NAME, "boss_o_pelerin.py")
