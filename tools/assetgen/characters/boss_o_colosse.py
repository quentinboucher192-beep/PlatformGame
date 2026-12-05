"""LE COLOSSE DE GIVRE, le gardien du Glacier de Demain (gigaboss du raid de clan « L'Horloger », docs/HORLOGER.md
« Les gigaboss de l'Horloger »), drawn before its fight was coded (its fight since: data/enemies/colosse_givre.json, docs/HORLOGER.md §13).

A hunched giant of packed snow and glacier ice that walks on its knuckles: a mane of snow fur, shoulders armoured with
clusters of ice crystals, a small head sunk between them (a brow of ice, two eyes like cold stars, two icicle tusks),
fists like boulders braced with frosted brass, and on its back, strapped with brass bands, its frozen hourglass: a
brass frame, two glass bulbs, its sand frozen in mid-fall.  Side view facing right (the game flips it).  The light of
the game: top left.

Three phase sheets, its silhouette changing with its health:
  * 1 « Le temps suspendu »  sprites/enemies/colosse_givre.png     whole; the sand frozen in the upper bulb;
  * 2 « Le givre gagne »     sprites/enemies/colosse_givre_p2.png  spears of ice burst from its back and shoulders, a
    tusk broken, the glass of its hourglass cracked, its eyes white;
  * 3 « Le sablier brisé »   sprites/enemies/colosse_givre_p3.png  the hourglass shattered: its spilt sand grown into a
    crown of crystals on its back; its near forearm locked in a club of glacier ice; cracks of light in its body;
    it stands more upright.
Clips: idle 6, move 8 (= walk), poing_tele 4 / poing 5 (a hammer-fist; = telegraph / attack), sablier_tele 5 /
sablier 6 (it lifts its hourglass over its head and turns it: everything slows; = telegraph_special / special),
suspension_tele 4 / suspension 4 (its arms thrown forward: its shards hang in the air, then fly all together),
flocons_tele 4 / flocons 5 (both fists raised, then slammed: giant snowflakes fall; = summon), gel_tele 4 / gel 4 (its
head thrust forward, its breath freezes a player), hurt 2, roar 6, death 10.

Also the sheet of its attacks (colosse_givre_fx, 64x64 frames, pivot at the centre): the shard (forming, hanging, its
flight), the giant snowflake (falling, crushing the ground), the ice that holds a frozen player (forming, holding,
cracked by the blows of the allies, bursting) and the ring of slowed time.  And its starting hit parts
(assets/hitparts/colosse_givre*.json: tête, sablier, torse, bras, poings, jambes, glace).

    python3 tools/assetgen/characters/boss_o_colosse.py [--check | --review out.png]
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path[:0] = [HERE, os.path.dirname(HERE)]

import numpy as np  # noqa: E402

from boss_o_kit import (DESIGN_GY, TAU, ghost, Pose, Rig, bayer, boss_outputs, cluster, crystal, dilate, fringe, gear, lp, dot, dust, ease, fade, flash, glow, ik, label_frame, mat, pack,  # noqa: E402
                        polar, review, sparks, strip, trim, wave)
from boss_a_common import C  # noqa: E402
from sheet import dumps  # noqa: E402

import boss_o_kit as K  # noqa: E402

NAME = "colosse_givre"
SCALE = 1.0  # its drawing about its feet: room in the frame for its blows
GY = DESIGN_GY  # its drawing's ground (the design space: boss_o_kit.Rig.design)
SEED = 82101
PARTS = ["torse", "tête", "sablier", "bras", "poings", "jambes", "glace"]
PHASES = ["Le temps suspendu", "Le givre gagne", "Le sablier brisé"]

FUR = mat("cg_fur", ["#ffffff", "#e2f0fa", "#b8d4ec", "#8aaad4", "#6480b4", "#465a8e"])
FUR_FAR = mat("cg_fur_far", ["#c8dcf0", "#9cb8dc", "#7894c4", "#5a70a4", "#42507e", "#30385e"])
HIDE = mat("cg_hide", ["#a6b8d8", "#7a8cb4", "#56648e", "#3a4268", "#262a48"])
ICE = mat("cg_ice", ["#f6ffff", "#c4f2fc", "#84d8f2", "#46a2dc", "#2a6cb0", "#1c427c"])
ICE_FAR = mat("cg_ice_far", ["#a8e4f6", "#6cbce6", "#3e8ccc", "#2a62a4", "#1c4078"])
BRASS = mat("cg_brass", ["#fff4cc", "#f2c862", "#c8923c", "#8e5c26", "#583418"])
GLASS = mat("cg_glass", ["#ffffff", "#e4faff", "#b4e8f8", "#7cc4e4", "#4e94c0"])
SAND = [mat("cg_sand%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#ffffff", "#e8fcff", "#b4eefc", "#6cd2f4"],
    ["#ffffff", "#f0fdff", "#c8f6ff", "#8ae6fa"],
    ["#ffffff", "#f4ffff", "#d6fbff", "#9ff6ff"]))]
EYE = [mat("cg_eye%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#ffffff", "#e6fffb", "#9ff6ff", "#39d8f0"],
    ["#ffffff", "#ffffff", "#e6fffb", "#9ff6ff"],
    ["#ffffff", "#ffffff", "#f0ffff", "#bff6ff"]))]
CRACK = mat("cg_crack", ["#ffffff", "#e6fffb", "#9ff6ff", "#39d8f0"], emissive=True, outline=None)
GHOST = [C("#7cd4f0", 70), C("#bff6ff", 70), C("#e6fffb", 90)]
GLOW = [C("#9ff6ff"), C("#e6fffb"), C("#ffffff")]
MOUTH = mat("cg_mouth", ["#3a4a7a", "#28305a", "#1a1c3a", "#100f24"], outline=None)




# ============================================================================ the skeleton
class Body:
    """Its joints for a pose, three-quarter front view facing right: the hips, the chest and shoulders (moved by `lean`
    toward the front and by `crouch`), the head sunk between the shoulders, the hourglass on its back, the hands
    (targets, else on the ground beside it) and the feet."""

    def __init__(self, p, phase):
        up = 1.0 if phase == 2 else 0.0  # it stands more upright at its last phase
        cr = p.get("crouch", 0.0)
        lean = p.get("lean", 0.0)
        bx, by = 108.0 + p.dx, p.dy
        ox, oy = 30.0 * lean, 12.0 * lean - 9.0 * up + 14.0 * cr
        self.lean, self.up = lean, up
        self.hip = (bx, 160.0 + 12.0 * cr + by)
        self.chest = (bx + 4 + ox * 0.6, 124.0 + oy * 0.7 + by)
        self.sh_l = (bx - 44 + ox, 98.0 + oy + by)
        self.sh_r = (bx + 44 + ox, 96.0 + oy + by)
        self.head = (bx + 12 + ox * 1.2 + p.get("hx", 0.0), 88.0 + oy + by + p.get("hy", 0.0))
        self.back = (bx - 10 + ox * 0.5, 50.0 + oy + by)
        self.hand_l = p.get("hl", (bx - 54 + ox * 0.4, GY - 12))
        self.hand_r = p.get("hr", (bx + 58 + ox * 0.6, GY - 12))
        self.elbow_l = ik(self.sh_l, self.hand_l, ARM[0], ARM[1], bend=p.get("bl", -1.0))
        self.elbow_r = ik(self.sh_r, self.hand_r, ARM[0], ARM[1], bend=p.get("br", 1.0))
        hy = self.hip[1]
        self.hip_l, self.hip_r = (bx - 18, hy), (bx + 20, hy)
        self.foot_l = (bx - 26 + p.get("fl", 0.0), GY - 7 - p.get("ll", 0.0))
        self.foot_r = (bx + 30 + p.get("fr", 0.0), GY - 7 - p.get("lr", 0.0))
        self.knee_l = ik(self.hip_l, self.foot_l, 26, 26, bend=-1.0)
        self.knee_r = ik(self.hip_r, self.foot_r, 26, 26, bend=1.0)


ARM = (52.0, 56.0)


# ============================================================================ its parts
def fist(cv, c, ang, size, bias, phase, club=False):
    """A fist like a boulder of dark hide centred on `c`, knuckles toward `ang`; at the last phase the front one is
    locked in a club of glacier ice."""
    if club:
        tip = polar(c, ang, size * 2.1)
        m = cv.m_cap(polar(c, ang, -size * 0.9), tip, size * 0.95, size * 1.4) | cv.m_ell(polar(c, ang, size * 1.4), size * 1.55, size * 1.3, ang)
        cv.vol(m, ICE, depth=6, tag="poings", bias=bias)
        for k, (d, a, L) in enumerate(((0.3, -1.6, 1.0), (1.1, -1.3, 1.4), (2.0, -0.8, 1.2), (2.4, 0.05, 1.0), (1.6, 1.35, 0.9), (0.5, 1.6, 0.8))):
            crystal(cv, polar(c, ang, size * d), ang + a, size * L, size * 0.36, ICE, tag="poings")
        cv.tag = "poings"
        cv.tlines([polar(c, ang, size * 0.1), polar(polar(c, ang, size * 0.9), ang - math.pi / 2, 3), polar(c, ang, size * 1.7)], CRACK, 0.8)
        return
    m = cv.m_ell(c, size * 1.05, size * 0.9, ang) | cv.m_cap(polar(c, ang, -size * 0.8), c, size * 0.62, size * 0.86)
    cv.vol(m, HIDE, depth=5, bias=bias, tag="poings")
    for k in range(3):  # its knuckles
        q = polar(c, ang + (k - 1) * 0.6, size * 0.72)
        cv.vol(cv.m_ell(q, size * 0.36, size * 0.3, ang), HIDE, depth=3, bias=0.06 + bias, line=1, tag="poings")


def arm(cv, b, side, p, phase):
    """An arm (`side` -1: the near one, image left; +1: the front one): a shaggy upper arm of snow fur, a forearm
    armoured in glacier ice (a gauntlet wider at the wrist, held by a brass ring), a gear at the elbow, a fist of hide."""
    sh, el, ha = (b.sh_l, b.elbow_l, b.hand_l) if side < 0 else (b.sh_r, b.elbow_r, b.hand_r)
    near = side < 0
    fur, ice = (FUR, ICE) if near else (FUR_FAR, ICE_FAR)
    bias = 0.0 if near else -0.08
    size = 15.0 if near else 14.0
    ang = math.atan2(ha[1] - el[1], ha[0] - el[0])
    wrist = polar(ha, ang, -size * 0.85)
    a_up = math.atan2(el[1] - sh[1], el[0] - sh[0])
    cv.tag = "bras"
    m = cv.m_cap(sh, el, 15, 11) | cv.m_ell(polar(sh, a_up, 10), 17, 14, a_up)
    m |= fringe(cv, polar(sh, a_up, 2), polar(el, a_up, 4), side, 5, 12, seed=1 + side)
    m |= fringe(cv, polar(sh, a_up, 14), polar(el, a_up, 6), -side, 3, 7, seed=4)
    cv.vol(m, fur, depth=6, tag="bras", bias=bias)
    nrm = ang + math.pi / 2
    out = nrm if (math.cos(nrm) * side) > 0 else nrm + math.pi  # the outer side of the forearm
    e0 = polar(el, ang, -4)
    pts = [polar(e0, out, 7), polar(polar(wrist, ang, -6), out, 13), polar(polar(wrist, ang, 3), out, 15), polar(polar(wrist, ang, 5), out, 2),
           polar(polar(wrist, ang, 3), out, -13), polar(polar(wrist, ang, -6), out, -11), polar(e0, out, -7)]
    cv.vol(cv.m_poly(pts), ice, depth=5, tag="bras", form=0.5)
    back = ang + math.pi
    for k, (t, L) in enumerate(((0.45, 13), (0.8, 10))):  # two fins of ice on its outer edge, swept back
        q = polar((e0[0] + (wrist[0] - e0[0]) * t, e0[1] + (wrist[1] - e0[1]) * t), out, 8 + 5 * t)
        fa = math.atan2(math.sin(out) + math.sin(back) * 0.9, math.cos(out) + math.cos(back) * 0.9)
        crystal(cv, q, fa, L, 4.0, ice, tag="bras")
    cv.tlines([polar(e0, out, 7), polar(polar(wrist, ang, -6), out, 11)], ice, 1.0)
    gear(cv, el, 6.5, 9, p.seed * 0.35 + side * 0.6, BRASS, bias=bias, tag="bras")
    fist(cv, ha, ang, size, bias, phase, club=(not near and phase == 2))


def leg(cv, b, side):
    """A short bowed leg: a thigh of fur, a greave of ice, a wide foot of hide with claws of ice."""
    hip, knee, foot = (b.hip_l, b.knee_l, b.foot_l) if side < 0 else (b.hip_r, b.knee_r, b.foot_r)
    near = side < 0
    fur, ice = (FUR, ICE) if near else (FUR_FAR, ICE_FAR)
    bias = 0.0 if near else -0.06
    m = cv.m_cap(hip, knee, 17, 13) | fringe(cv, (hip[0] - 14 * side, hip[1] + 4), (knee[0] - 6 * side, knee[1] - 2), side, 3, 7, seed=5)
    cv.vol(m, fur, depth=6, tag="jambes", bias=bias)
    fm = cv.m_poly([(foot[0] - 16, GY), (foot[0] - 12, foot[1] - 6), (foot[0] + 12, foot[1] - 6), (foot[0] + 17, GY - 2), (foot[0] + 16, GY)])
    cv.vol(fm, HIDE, depth=4, bias=bias, tag="jambes")
    a = math.atan2(foot[1] - knee[1], foot[0] - knee[0])
    nrm = a + math.pi / 2
    k0, f0 = polar(knee, a, -5), polar(foot, a, -5)
    cv.vol(cv.m_poly([polar(k0, nrm, -12), polar(k0, nrm, 12), polar(f0, nrm, 11), polar(f0, nrm, -13)]), ice, depth=5, tag="jambes", form=0.5)
    cv.vol(cv.m_ell(polar(knee, a, -2), 9, 7), ice, depth=3, tag="jambes", line=1, bias=0.06)
    cv.tlines([polar(k0, nrm, 11), polar(f0, nrm, 10)], ice, 1.0)
    for k in range(3):
        crystal(cv, (foot[0] + 6 + k * 4, GY - 2), 0.35, 5, 1.5, ice, tag="jambes")


def hourglass(cv, c, ang, phase, p, scale=0.9):
    """Its frozen hourglass at `c`, turned by `ang` (0 upright): a brass frame, two bulbs of glass, sand frozen in the
    upper bulb (at its last phase: the upper bulb shattered, its sand grown into crystals)."""
    s = scale
    ca, sa = math.cos(ang), math.sin(ang)
    Pt = lambda x, y: (c[0] + (x * ca - y * sa) * s, c[1] + (x * sa + y * ca) * s)  # noqa: E731
    cv.tag = "sablier"
    broken = phase == 2
    cv.vol(cv.m_cap(Pt(-15, -33), Pt(-15, 33), 2.4 * s), BRASS, depth=2, bias=-0.22, tag="sablier")  # the far post
    prof = []
    for i in range(17):
        t = i / 16
        prof.append((3.0 + 14.0 * math.sin(t * math.pi * 0.9) ** 0.75, -31 + 31 * t))
    right = prof + [(x, -y) for x, y in reversed(prof[:-1])]
    if broken:  # the upper bulb gone: jagged shards above the neck
        lower = [(x, y) for x, y in right if y >= 0]
        jag = [(4, -1), (9, -7), (7, -12), (12, -17), (5, -9), (1, -15), (-3, -8), (-9, -18), (-11, -9), (-4, -1)]
        pts = lower + [(-x, y) for x, y in reversed(lower)] + jag[::-1]
    else:
        pts = right + [(-x, y) for x, y in reversed(right)]
    cv.vol(cv.m_poly([Pt(x, y) for x, y in pts]), GLASS, depth=4, tag="sablier", form=0.4)
    sand = SAND[phase]
    if not broken:
        top = [(x * 0.8, y) for x, y in prof if -23 <= y <= -3]
        top = top + [(-x, y) for x, y in reversed(top)]
        cv.vol(cv.m_poly([Pt(x, y) for x, y in top]), sand, depth=3, line=False, tag="sablier")
        cv.vol(cv.m_cap(Pt(0, -4), Pt(0, 21), 0.9 * s), sand, depth=1, line=False, tag="sablier")
    cv.vol(cv.m_poly([Pt(x, y) for x, y in ((-12, 30), (-6, 24), (0, 22), (6, 24), (12, 30))]), sand, depth=2, line=False, tag="sablier")
    if not broken:
        cv.tlines([Pt(-10, -23), Pt(-13, -16), Pt(-11, -8)], GLASS, 1.0)
    cv.tlines([Pt(-10, 23), Pt(-13, 16), Pt(-11, 9)], GLASS, 1.0)
    if phase >= 1:
        cv.tlines([Pt(3, 7), Pt(8, 13), Pt(6, 19), Pt(11, 25)], CRACK, 0.9)
        if not broken:
            cv.tlines([Pt(-2, -10), Pt(-7, -16), Pt(-5, -22)], CRACK, 0.9)
    for y in (-33, 33):
        if broken and y < 0:
            continue
        cv.vol(cv.m_ell(Pt(0, y), 20 * s, 5.5 * s, ang), BRASS, depth=3, tag="sablier", form=0.4)
        cv.vol(cv.m_ell(Pt(0, y + (-2.5 if y < 0 else 2.5)), 15 * s, 2.6 * s, ang), BRASS, depth=1, bias=-0.18, line=1, tag="sablier")
    if broken:  # the twisted near post, and its sand grown into a crown of crystals
        cv.vol(cv.m_cap(Pt(15, 33), Pt(16, -10), 2.6 * s) | cv.m_cap(Pt(16, -10), Pt(9, -22), 2.2 * s), BRASS, depth=2, tag="sablier")
        for k, (a, L, w) in enumerate(((-2.35, 30, 6), (-1.95, 44, 8), (-1.57, 56, 9), (-1.2, 40, 7), (-0.8, 26, 5))):
            crystal(cv, Pt(0, -3), a + ang, L * s, w * s, ICE if k % 2 == 0 else ICE_FAR, tag="sablier")
            base = Pt(0, -3)
            cv.tlines([polar(base, a + ang, 6 * s), polar(base, a + ang, L * s * 0.7)], SAND[2], 0.9)
    else:
        cv.vol(cv.m_cap(Pt(15, -33), Pt(15, 33), 2.6 * s), BRASS, depth=2, tag="sablier", line=1)
    for x in (-14, -5, 5, 13):  # frost on its lower plate
        cv.vol(cv.m_ell(Pt(x, 29), 3, 2.0, ang), ICE, depth=1, line=False, tag="sablier")


def head(cv, b, p, phase):
    """Its head, sunk low between its shoulders and turned toward the front: a face of dark hide under a hood of snow
    fur, a brow of ice over two cold eyes, a muzzle, a jaw that opens, two great tusks of ice curving up from its jaw
    (one broken from its second phase), a crest of ice."""
    h = b.head
    jaw = p.get("jaw", 0.0)
    cv.tag = "tête"
    for k, (dx, a, L) in enumerate(((-12, -2.25, 16), (-3, -1.85, 24), (6, -1.45, 16))):  # its crest
        crystal(cv, (h[0] + dx, h[1] - 12), a, L, 4.5, ICE_FAR if k != 1 else ICE, tag="tête")
    jc = (h[0] + 6, h[1] + 11 + 8 * jaw)
    cv.vol(cv.m_ell(jc, 16, 8, 0.1 * jaw), HIDE, depth=3, tag="tête", bias=-0.1)
    if jaw > 0.15:
        cv.vol(cv.m_poly([(h[0] - 8, h[1] + 7), (h[0] + 19, h[1] + 6), (h[0] + 18, h[1] + 5 + 10 * jaw), (h[0] - 6, h[1] + 8 + 9 * jaw)]), MOUTH,
               depth=2, tag="tête", line=False)
    sk = cv.m_ell(h, 21, 17) | cv.m_ell((h[0] + 8, h[1] + 6), 13, 10)
    cv.vol(sk, HIDE, depth=6, tag="tête")
    hood = cv.m_ell((h[0] - 4, h[1] - 8), 23, 13, -0.15) & ~cv.m_ell((h[0] + 7, h[1] + 5), 17, 13)
    hood |= fringe(cv, (h[0] - 22, h[1] - 4), (h[0] + 14, h[1] - 9), -1, 5, 6, seed=2, slant=-0.3) & ~cv.m_ell((h[0] + 7, h[1] + 6), 16, 12)
    cv.vol(hood, FUR, depth=5, tag="tête", line=1)
    cv.vol(cv.m_ell((h[0] + 9, h[1] + 6), 10, 7), HIDE, depth=3, tag="tête", line=1, bias=0.06)  # its muzzle
    cv.facet([(h[0] - 17, h[1] - 3), (h[0] + 2, h[1] - 9), (h[0] + 21, h[1] - 3), (h[0] + 4, h[1] + 1)], ICE, tag="tête",
             split=((h[0] + 2, h[1] - 9), (h[0] + 4, h[1] + 1)))
    eye = EYE[phase]
    for ex, ey, r in ((h[0] - 6, h[1] + 1.5, 2.8), (h[0] + 11, h[1] + 1.5, 2.3)):
        cv.vol(cv.m_ell((ex, ey), r + 0.9, r * 0.62), eye, depth=1, line=False, tag="tête", flat=0.9)
    # Its tusks: icicles hanging from its upper jaw, curving out (the far one broken from phase 2).
    for k, (x0, d, L) in enumerate(((h[0] - 2, -1, 26), (h[0] + 17, 1, 21))):
        if phase >= 1 and k == 1:
            L = 8
        base = (x0, h[1] + 10)
        pts = [base, (base[0] + d * 3, base[1] + L * 0.45), (base[0] + d * 7, base[1] + L * 0.8), (base[0] + d * 6, base[1] + L)]
        n = 4 if L > 12 else 2
        cv.vol(cv.m_chain(pts[:n], [3.6, 3.0, 2.0, 0.6][:n]), ICE if k == 0 else ICE_FAR, depth=2, tag="tête", line=1, form=0.5)


def torso(cv, b, p, phase):
    """Its trunk: a chest and belly of dark hide (a gorilla's), a fur loincloth on its hips, a mantle of snow fur over
    its shoulders, open in front, its fringe hanging over the chest; a brass harness holds the hourglass."""
    hx, hy = b.hip
    cx, cy = b.chest
    cv.tag = "torse"
    cv.vol(cv.m_ell((hx + 2, hy - 8), 32, 18), HIDE, depth=5, tag="torse", bias=-0.04)
    loin = cv.m_ell((hx + 1, hy - 2), 36, 10) | fringe(cv, (hx - 36, hy), (hx + 38, hy), 1, 7, 12, seed=3, slant=0.1)
    cv.vol(loin, FUR, depth=4, tag="torse")
    cv.vol(cv.m_ell((cx, cy), 40, 32) | cv.m_ell((cx - 2, cy + 18), 32, 18), HIDE, depth=8, tag="torse")
    # Its pectorals and the line of its belly.
    for s in (-1, 1):
        cv.vol(cv.m_ell((cx + 15 * s + 4, cy - 6), 17, 12, 0.25 * s), HIDE, depth=5, tag="torse", line=1, bias=0.04)
    cv.tlines([(cx + 3, cy + 6), (cx + 2, cy + 26)], HIDE, 0.25)
    # The mantle: over both shoulders and the upper back, open in front.
    ml, mr = b.sh_l, b.sh_r
    mid = ((ml[0] + mr[0]) / 2, (ml[1] + mr[1]) / 2 - 8)
    m = cv.m_ell(mid, 56, 26) | cv.m_ell((ml[0] - 2, ml[1] + 2), 26, 24) | cv.m_ell((mr[0] + 2, mr[1] + 2), 24, 22)
    m |= fringe(cv, (ml[0] - 22, ml[1] + 14), (cx - 10, cy - 12), 1, 4, 13, seed=1)
    m |= fringe(cv, (cx + 22, cy - 14), (mr[0] + 22, mr[1] + 14), 1, 4, 13, seed=2)
    m &= ~cv.m_ell((cx + 6, cy + 4), 20, 26)
    cv.vol(m, FUR, depth=10, tag="torse", form=0.4)
    for k in range(6):  # tufts on the mantle
        a = (ml[0] - 20 + k * 17, mid[1] - 16 + abs(k - 2.5) * 4)
        cv.tlines([a, (a[0] + 4, a[1] + 6), (a[0] + 2, a[1] + 11)], FUR, 0.3)
    if phase == 2:
        cv.tag = "torse"
        cv.tlines([(cx - 14, cy + 2), (cx - 8, cy + 10), (cx - 12, cy + 18), (cx - 4, cy + 26)], CRACK, 0.85)
        cv.tlines([(cx + 16, cy - 4), (cx + 22, cy + 4), (cx + 18, cy + 12)], CRACK, 0.85)


def ruff(cv, b):
    """The ruff of snow fur under its jaw, joining the mantle (its beard of frost)."""
    h = b.head
    m = fringe(cv, (h[0] - 22, h[1] + 14), (h[0] + 22, h[1] + 16), 1, 6, 11, seed=7, slant=0.05)
    m &= ~cv.m_ell((h[0] + 6, h[1] + 9), 15, 7)
    cv.vol(m, FUR, depth=4, tag="tête", line=1)


def shoulder(cv, b, side, phase):
    sh = b.sh_l if side < 0 else b.sh_r
    near = side < 0
    ice = ICE if near else ICE_FAR
    sizes = [(13, 5), (20, 6), (15, 5)] if phase == 0 else [(18, 5), (28, 7), (34, 8), (20, 6)]
    cluster(cv, (sh[0] + 4 * side, sh[1] - 14), -math.pi / 2 + 0.45 * side, sizes, ice, spread=0.42, tag="glace")
    x, y = sh[0] + 3 * side, sh[1] - 6
    plate = cv.m_poly([(x - 19, y + 6), (x - 15, y - 6), (x - 4, y - 12), (x + 8, y - 12), (x + 18, y - 4), (x + 20, y + 6), (x + 8, y + 2),
                       (x - 8, y + 2)])
    cv.vol(plate, ice, depth=4, tag="glace", line=1, form=0.45)
    cv.tlines([(x - 16, y - 3), (x - 6, y - 10), (x + 6, y - 10)], ice, 1.0)
    cv.tlines([(x - 16, y + 3), (x - 6, y - 1), (x + 8, y - 1), (x + 18, y + 3)], ice, 0.2)


def back_spears(cv, b):
    """Its second phase: spears of ice burst from its back, behind its shoulders."""
    cx = (b.sh_l[0] + b.sh_r[0]) / 2
    cy = (b.sh_l[1] + b.sh_r[1]) / 2
    for k, (dx, dy, a, L, w) in enumerate(((-46, -6, -2.55, 40, 7), (-30, -18, -2.15, 50, 8), (36, -18, -1.0, 46, 8), (52, -6, -0.6, 36, 7))):
        crystal(cv, (cx + dx, cy + dy), a, L, w, ICE_FAR, tag="glace")


# ============================================================================ a frame
def draw(p, phase):
    b = Body(p, phase)
    cv = Rig.design(PARTS, SCALE)
    hg = p.get("hg", None)  # the hourglass in its hands (lifted, turned): its centre and angle
    if hg is None:
        hourglass(cv, b.back, -0.12 + b.lean * 0.3, phase, p, scale=1.0)
    if phase >= 1:
        back_spears(cv, b)
    leg(cv, b, 1)
    leg(cv, b, -1)
    arm(cv, b, 1, p, phase)
    torso(cv, b, p, phase)
    shoulder(cv, b, 1, phase)
    head(cv, b, p, phase)
    shoulder(cv, b, -1, phase)
    if hg is not None and hg[2] < 0:
        hourglass(cv, hg[0], hg[1], phase, p)
    arm(cv, b, -1, p, phase)
    if hg is not None and hg[2] >= 0:
        hourglass(cv, hg[0], hg[1], phase, p)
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
        img = glow(img, emis, GLOW[phase], radius=2 + (phase == 2), alpha=150)
    if p.burst > 0:
        sparks(img, cv.T(p.get("bc", (112, 110))), 50 + 60 * p.burst, int(10 + 16 * p.burst), [C("#ffffff"), C("#bff6ff"), C("#7cd4f0")], SEED + p.seed)
    if p.dust > 0:
        dust(img, cv.T((30, GY))[0], cv.T((210, GY))[0], p.dust, C("#e6f4ff"), SEED + 7 * p.seed)
    if p.get("breath", 0.0) > 0:
        frost_breath(img, cv.T((b.head[0] + 20, b.head[1] + 10)), p.get("breath"), SEED + p.seed)
    if p.fade < 0.9:
        img = ghost(img, GHOST[phase], p.seed)
    img = flash(img, p.flash)
    img = fade(img, p.fade, SEED + p.seed)
    return trim(img)


def frost_breath(img, mouth, k, seed):
    """Its breath of frost: a cone of cold from its mouth toward the ground in front (dithered: denser near its mouth),
    glittering."""
    h, w = img.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    dx, dy = xx - mouth[0], yy - mouth[1]
    d = np.hypot(dx, dy)
    ang = np.arctan2(dy, dx) - 0.35
    reach_ = 110 * k
    cone = (d < reach_) & (np.abs(ang) < 0.12 + d * 0.0035) & (dx > 0)
    dens = np.clip(1.15 - d / max(1.0, reach_), 0, 1)
    th = bayer(h, w)
    core = cone & (th < dens * 0.85) & (np.abs(ang) < 0.05 + d * 0.002)
    outer = cone & (th < dens * 0.45) & ~core
    for m_, col in ((outer, C("#9ff6ff", 190)), (core, C("#e6fffb", 235))):
        sel = m_ & (yy < K.GY + 2)
        img[sel] = col
    rng = np.random.RandomState(seed)
    for i in range(int(18 * k)):
        t = rng.uniform(0.1, 1.0)
        a = 0.35 + rng.uniform(-0.25, 0.25)
        dot(img, mouth[0] + math.cos(a) * reach_ * t, min(K.GY, mouth[1] + math.sin(a) * reach_ * t), 0, C("#ffffff"))
    return img


# ============================================================================ poses
def P(**k):
    return Pose(**k)


def lerp_(a, b, t):
    return a + (b - a) * t


REST_L, REST_R = (48.0, GY - 12.0), (170.0, GY - 12.0)


def idle():
    return [P(dy=wave(i / 6, 1.5), crouch=0.04 + 0.04 * wave(i / 6), hy=wave(i / 6 + 0.1, 1.0), seed=i) for i in range(6)]


def move():
    out = []
    for i in range(8):
        t = i / 8
        s = math.sin(t * TAU)
        # Knuckle-walking: a fist and the opposite foot lift together, then the other pair.
        out.append(P(dx=wave(t, 2), dy=-abs(s) * 3, lean=0.06 + 0.03 * s,
                     hl=(REST_L[0] + 12 * s, REST_L[1] - max(0.0, s) * 14), hr=(REST_R[0] - 12 * s, REST_R[1] - max(0.0, -s) * 14),
                     fl=-6 * s, fr=6 * s, ll=max(0.0, -s) * 7, lr=max(0.0, s) * 7, seed=10 + i))
    return out


def poing_tele():
    return [P(lean=-0.15 * k, crouch=-0.05 * k, hr=lp(REST_R, (150, 34), k), br=-1.0 if k > 0.5 else 1.0, hy=-3 * k, jaw=0.3 * k, seed=20 + i)
            for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def poing():
    out = []
    for i, (k, l, cr, d) in enumerate(((0.35, 0.0, 0.1, 0.0), (1.0, 0.5, 0.42, 1.0), (1.0, 0.52, 0.45, 0.6), (0.8, 0.36, 0.32, 0.2),
                                       (0.45, 0.16, 0.14, 0.0))):
        hr = lp((150, 34), (232, GY - 13), k)
        out.append(P(lean=l, crouch=cr, hr=hr, br=1.0 if k > 0.6 else -1.0, dust=d, jaw=0.5 if i in (1, 2) else 0.1, burst=d * 0.6,
                     bc=(hr[0], GY - 8), seed=30 + i))
    return out


def hold(c, a, layer, **k):
    """Both fists on its hourglass (centre `c`, turned by `a`)."""
    ca, sa = math.cos(a), math.sin(a)
    left = (c[0] - 24 * ca, c[1] - 24 * sa + 8)
    right = (c[0] + 24 * ca, c[1] + 24 * sa + 8)
    return P(hg=(c, a, layer), hl=left, hr=right, bl=1.0, br=-1.0, **k)


def sablier_tele():
    """It reaches back for its hourglass and lifts it over its head."""
    out = []
    for i, k in enumerate((0.0, 0.3, 0.6, 0.85, 1.0)):
        c = lp((98, 50), (112, 30), k)
        out.append(hold(c, lerp_(-0.12, 0.0, k), -1 if k < 0.5 else 1, lean=-0.1 - 0.15 * k, hy=-3 * k, jaw=0.2 * k, seed=40 + i))
    return out


def sablier():
    """It turns it over (half a turn): the cold bursts out; then lowers it back."""
    out = []
    for i, (a, k, burst) in enumerate(((0.7, 1.0, 0.0), (1.5, 1.0, 0.2), (2.4, 1.0, 0.5), (math.pi, 1.0, 1.0), (math.pi, 0.6, 0.6),
                                       (math.pi, 0.2, 0.2))):
        c = lp((98, 50), (112, 30), k)
        out.append(hold(c, a, 1 if k > 0.5 else -1, lean=-0.25 * k, crouch=0.08 * (i == 3), jaw=0.7 if i == 3 else 0.2, burst=burst, bc=c,
                        seed=50 + i))
    return out


def suspension_tele():
    return [P(lean=-0.15 * k, crouch=0.15 * k, hl=lp(REST_L, (50, 150), k), hr=lp(REST_R, (164, 146), k), bl=-1.0, br=1.0, jaw=0.4 * k,
              hy=-2 * k, seed=60 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def suspension():
    out = []
    for i, k in enumerate((1.0, 0.9, 0.7, 0.4)):
        out.append(P(lean=0.25 * k, hl=lp((50, 150), (156, 126), k), hr=lp((164, 146), (208, 112), k), bl=1.0, br=-1.0, jaw=0.7 * k,
                     burst=0.5 if i == 0 else 0.0, bc=(204, 112), seed=70 + i))
    return out


def flocons_tele():
    return [P(lean=-0.25 * k, crouch=-0.2 * k, hl=lp(REST_L, (86, 22), k), hr=lp(REST_R, (136, 18), k), bl=1.0 if k > 0.4 else -1.0,
              br=-1.0 if k > 0.4 else 1.0, jaw=0.5 * k, hy=-5 * k, seed=80 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def flocons():
    out = []
    for i, (k, d) in enumerate(((0.5, 0.0), (1.0, 1.0), (1.0, 0.7), (0.8, 0.4), (0.5, 0.1))):
        out.append(P(lean=0.3 * k, crouch=0.5 * k, hl=lp((86, 22), (92, GY - 13), min(1.0, k * 1.4)), hr=lp((136, 18), (164, GY - 13), min(1.0, k * 1.4)),
                     bl=-1.0, br=1.0, jaw=0.6 if i in (1, 2) else 0.2, dust=d, burst=d * 0.8, bc=(160, GY - 14), seed=90 + i))
    return out


def gel_tele():
    return [P(lean=0.45 * k, crouch=0.5 * k, hx=14 * k, hy=18 * k, jaw=0.2 + 0.6 * k, hl=lp(REST_L, (76, GY - 12), k), hr=lp(REST_R, (196, GY - 12), k),
              seed=100 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def gel():
    return [P(lean=0.5, crouch=0.5, hx=18, hy=18, jaw=1.0, hl=(76, GY - 12), hr=(196, GY - 12), breath=k, seed=110 + i)
            for i, k in enumerate((0.5, 1.0, 1.0, 0.75))]


def hurt():
    return [P(dx=-5, lean=-0.15, jaw=0.6, hy=-3, flash=0.6, seed=120), P(dx=-2, lean=-0.06, jaw=0.3, flash=0.2, seed=121)]


def roar():
    out = []
    for i, k in enumerate((0.2, 0.6, 1.0, 1.0, 0.7, 0.3)):
        out.append(P(lean=-0.3 * k, crouch=-0.15 * k, hl=lp(REST_L, (22, 64), k), hr=lp(REST_R, (204, 58), k), bl=-1.0, br=1.0, jaw=k,
                     hy=-6 * k, burst=k if i in (2, 3) else 0.0, bc=(120, 90), flash=0.25 if i == 2 else 0.0, seed=130 + i))
    return out


def death():
    out = []
    for i in range(10):
        t = i / 9
        out.append(P(lean=0.4 * ease(t * 1.5), crouch=0.9 * ease(t * 1.3), dy=8 * t, hl=(56, GY - 12), hr=(178, GY - 12), jaw=0.8,
                     hy=10 * t, fade=max(0.0, (t - 0.35) / 0.65), flash=0.4 if i == 1 else 0.0, dust=0.8 if i >= 3 else 0.0, seed=140 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("walk", move, dict(fps=8, loop=True, events=[(0, "step"), (4, "step")])),
    ("poing_tele", poing_tele, dict(durations=[0.12, 0.14, 0.16, 0.24], loop=False)),
    ("poing", poing, dict(durations=[0.06, 0.1, 0.16, 0.16, 0.18], loop=False, events=[(1, "impact")])),
    ("sablier_tele", sablier_tele, dict(durations=[0.14, 0.14, 0.16, 0.18, 0.3], loop=False)),
    ("sablier", sablier, dict(durations=[0.1, 0.1, 0.12, 0.3, 0.16, 0.2], loop=False, events=[(3, "slow")])),
    ("suspension_tele", suspension_tele, dict(durations=[0.12, 0.14, 0.16, 0.26], loop=False)),
    ("suspension", suspension, dict(durations=[0.1, 0.14, 0.16, 0.2], loop=False, events=[(0, "shards")])),
    ("flocons_tele", flocons_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("flocons", flocons, dict(durations=[0.06, 0.12, 0.16, 0.18, 0.2], loop=False, events=[(1, "impact")])),
    ("gel_tele", gel_tele, dict(durations=[0.12, 0.14, 0.18, 0.24], loop=False)),
    ("gel", gel, dict(fps=10, loop=True)),
    ("hurt", hurt, dict(durations=[0.08, 0.14], loop=False)),
    ("roar", roar, dict(durations=[0.12, 0.12, 0.14, 0.2, 0.16, 0.2], loop=False)),
    ("death", death, dict(durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.4], loop=False)),
]
ALIASES = {"move": "walk", "telegraph": "poing_tele", "attack": "poing", "telegraph_special": "sablier_tele", "special": "sablier",
           "summon": "flocons"}


# ============================================================================ its attacks
FW = FH = 64
FX = (FW / 2.0, FH / 2.0)


def fx_canvas():
    return Rig(size=(FW, FH), center=FX)


def shard(k=1.0, frozen=0.0, flying=0.0, seed=0):
    """A shard of ice (forming: k < 1), hanging in slowed time (`frozen`: a ring of dashes round it), or flying (a trail
    behind it, pointing right: the game turns it)."""
    cv = fx_canvas()
    c = FX
    if k > 0.15:
        L, w = 22 * k, 6 * k
        cv.facet([(c[0] - L * 0.55, c[1] - w), (c[0] + L * 0.6, c[1]), (c[0] - L * 0.55, c[1] + w), (c[0] - L * 0.7, c[1])], ICE, split=((c[0] - L * 0.7, c[1]),
                                                                                                                                    (c[0] + L * 0.6, c[1])))
        cv.tlines([(c[0] - L * 0.5, c[1] - w + 2), (c[0] + L * 0.5, c[1] - 1)], ICE, 1.0)
    img = cv.render(outline=True)
    rng = np.random.RandomState(SEED + 300 + seed)
    if k < 1.0:  # motes of frost gathering into it
        for i in range(int(14 * (1.0 - k)) + 4):
            a = rng.uniform(0, TAU)
            d = 6 + 20 * (1.0 - k) * rng.uniform(0.5, 1.0)
            dot(img, c[0] + math.cos(a) * d, c[1] + math.sin(a) * d, 0, C("#d6fbff"))
    if frozen > 0:  # a ring of dashes: it hangs in slowed time
        for i in range(12):
            if (i + seed) % 3 == 0:
                continue
            a0 = i * TAU / 12 + seed * 0.13
            for t in np.linspace(0, 0.3, 4):
                dot(img, c[0] + math.cos(a0 + t) * 20, c[1] + math.sin(a0 + t) * 13, 0, C("#9ff6ff", int(110 + 120 * frozen)))
    if flying > 0:
        for i in range(10):
            dot(img, c[0] - 14 - i * 2.2, c[1] + rng.uniform(-3, 3) * (i / 10), 0, C("#bff6ff", 220 - i * 18))
    return glow(img, cv.mat >= 0, C("#9ff6ff"), radius=1, alpha=120)


def snowflake(turn, crush=0.0, seed=0):
    """A giant snowflake (six branches of ice, turning slowly as it falls) or crushing the ground (`crush`: it shatters
    into shards and powder; drawn at the bottom of its frame)."""
    cv = fx_canvas()
    c = (FX[0], FX[1] if crush == 0 else FH - 10)
    if crush < 0.6:
        s = 1.0 - crush * 0.6
        for i in range(6):
            a = i * TAU / 6 + turn
            tip = polar(c, a, 27 * s)
            cv.vol(cv.m_cap(c, tip, 3.0 * s, 1.4 * s), ICE, depth=2, form=0.4)
            for d, L in ((0.45, 9), (0.7, 6)):
                q = polar(c, a, 27 * s * d)
                for side in (-1, 1):
                    cv.vol(cv.m_cap(q, polar(q, a + side * 0.9, L * s), 1.6 * s, 0.8 * s), ICE, depth=1, line=1, form=0.4)
        cv.vol(cv.m_ell(c, 6 * s, 6 * s), ICE, depth=3, line=1, bias=0.08)
        cv.facet([polar(c, -1.57, 5 * s), polar(c, 0.5, 5 * s), polar(c, 2.6, 5 * s)], ICE)
    img = cv.render(outline=True)
    if crush > 0:
        rng = np.random.RandomState(SEED + 400 + seed)
        for i in range(int(26 * crush)):
            a = rng.uniform(math.pi * 1.05, math.pi * 1.95)
            d = 6 + 30 * crush * rng.uniform(0.4, 1.0)
            dot(img, c[0] + math.cos(a) * d, c[1] + math.sin(a) * d * 0.7 + 4, int(rng.randint(0, 2)),
                [C("#ffffff"), C("#d6fbff"), C("#7cd4f0")][i % 3])
        img[FH - 3:] = 0
    return glow(img, cv.mat >= 0, C("#d6fbff"), radius=1, alpha=110)


def ice_block(stage, seed=0):
    """The ice that holds a frozen player (a block of 40x52 around them): forming (stage 0..2), holding (3, 4: a glint),
    cracked by the blows of the allies (5, 6, 7: more cracks) and bursting (8..11). Bottom-centre in its frame."""
    cv = fx_canvas()
    c = (FX[0], FH - 2)
    rng = np.random.RandomState(SEED + 500 + seed)
    if stage <= 7:
        g = min(1.0, (stage + 1) / 3.0)
        top = FH - 2 - 54 * g
        pts = [(c[0] - 18, FH - 2), (c[0] - 20, top + 14), (c[0] - 12, top + 2), (c[0] - 2, top), (c[0] + 10, top + 4), (c[0] + 19, top + 16),
               (c[0] + 17, FH - 2)]
        cv.vol(cv.m_poly(pts), ICE, depth=6, form=0.5)
        cv.facet([(c[0] - 14, FH - 6), (c[0] - 9, top + 8), (c[0] - 4, FH - 6)], ICE, light_side=0.95, dark_side=0.7, line=False)
        cv.tlines([(c[0] - 16, top + 16), (c[0] - 10, top + 6), (c[0] - 2, top + 3)], ICE, 1.0)
        if stage in (4,):
            cv.tlines([(c[0] + 6, top + 10), (c[0] + 10, top + 14)], ICE, 1.0)
        cracks = [[(c[0] - 2, top + 20), (c[0] + 4, top + 28), (c[0] + 1, top + 36), (c[0] + 8, top + 44)],
                  [(c[0] + 4, top + 28), (c[0] + 13, top + 30), (c[0] + 16, top + 38)],
                  [(c[0] - 6, top + 10), (c[0] - 12, top + 22), (c[0] - 8, top + 30), (c[0] - 15, top + 42)]]
        for line in cracks[:max(0, stage - 4)]:
            cv.tlines(line, CRACK, 0.9)
    img = cv.render(outline=True)
    if stage >= 8:
        t = (stage - 7) / 4.0
        for i in range(30):
            a = rng.uniform(-math.pi, 0)
            d = 6 + 30 * t * rng.uniform(0.3, 1.0)
            x, y = c[0] + math.cos(a) * d, FH - 26 + math.sin(a) * d * 0.8 + 18 * t * t
            r = int(rng.randint(0, 3)) if t < 0.6 else int(rng.randint(0, 2))
            dot(img, x, y, r, [C("#ffffff"), C("#bff6ff"), C("#7cd4f0"), C("#3f9ad6")][i % 4])
    return img


def slow_ring(k, seed=0):
    """The ring of slowed time when it turns its hourglass: a dial of frost spreading out, its marks ticking."""
    img = np.zeros((FH, FW, 4), np.uint8)
    r = 6 + 24 * k
    a = int(230 * (1.0 - 0.6 * k))
    for i in range(48):
        t = i / 48 * TAU
        dot(img, FX[0] + math.cos(t) * r, FX[1] + math.sin(t) * r * 0.62, 0, C("#bff6ff", a))
    for i in range(12):
        t = i / 12 * TAU + seed * 0.05
        for d in (r - 3, r - 2):
            dot(img, FX[0] + math.cos(t) * d, FX[1] + math.sin(t) * d * 0.62, 0, C("#ffffff", a))
    for i in range(int(16 * (1 - k)) + 4):
        t = (i * 2.39 + k * 3) % TAU
        dot(img, FX[0] + math.cos(t) * r * 0.7, FX[1] + math.sin(t) * r * 0.45, 0, C("#e6fffb", a))
    return img


def fx_frames():
    clips = [("eclat_forme", [shard(k, seed=i) for i, k in enumerate((0.0, 0.35, 0.7, 1.0))], dict(fps=10, loop=False)),
             ("eclat", [shard(1.0, frozen=1.0, seed=i) for i in range(4)], dict(fps=6, loop=True)),
             ("eclat_vol", [shard(1.0, flying=1.0, seed=10 + i) for i in range(2)], dict(fps=12, loop=True)),
             ("flocon", [snowflake(i * TAU / 6 / 4, seed=i) for i in range(4)], dict(fps=4, loop=True)),
             ("flocon_impact", [snowflake(0.0, crush=k, seed=20 + i) for i, k in enumerate((0.2, 0.45, 0.7, 0.9, 1.0))], dict(fps=12, loop=False)),
             ("gel_forme", [ice_block(s) for s in (0, 1, 2)], dict(fps=10, loop=False, next="gel")),
             ("gel", [ice_block(3), ice_block(4)], dict(durations=[0.9, 0.15], loop=True)),
             ("gel_fele", [ice_block(s) for s in (5, 6, 7)], dict(fps=1, loop=False)),
             ("gel_brise", [ice_block(s, seed=s) for s in (8, 9, 10, 11)], dict(fps=12, loop=False)),
             ("ralenti", [slow_ring(k, seed=i) for i, k in enumerate((0.1, 0.3, 0.5, 0.7, 0.85, 1.0))], dict(fps=10, loop=False))]
    return pack(clips, FW, FH, columns=12)


def fx_strips():
    img, meta = fx_frames()
    from boss_o_kit import frames_of
    names = [("Éclat : il se forme, suspendu, il part", ["eclat_forme", "eclat", "eclat_vol"]),
             ("Flocon géant : sa chute, il écrase le sol", ["flocon", "flocon_impact"]),
             ("Glace qui tient un joueur : elle se forme, tient, se fêle sous les coups des alliés, éclate", ["gel_forme", "gel", "gel_fele", "gel_brise"]),
             ("Temps ralenti : l'anneau du sablier", ["ralenti"])]
    return [(lab, strip([f for c in clips for f in frames_of(img, meta, FW, FH, c)])) for lab, clips in names]


def fight_animations(meta):
    """Its fight's two small enemies, drawn with its effects sheet (no frame of their own): its hourglass bare (the ring of
    slowed time round it, ticking; struck, it flickers; broken, it bursts) and the ice that holds a frozen player (it holds,
    cracks under the blows of the allies, bursts). Their pivot at their feet (bottom centre)."""
    def clip(name, **over):
        c = {k: v for k, v in meta[name].items() if k != "next"}
        c.update(over)
        return c
    tex = "sprites/enemies/%s_fx.png" % NAME
    weak = {"texture": tex, "frameWidth": FW, "frameHeight": FH, "pivot": [FW // 2, FH - 8],
            "clips": {"idle": clip("ralenti", fps=8, loop=True), "hurt": clip("eclat_forme", fps=16, loop=False), "death": clip("gel_brise")}}
    ice = {"texture": tex, "frameWidth": FW, "frameHeight": FH, "pivot": [FW // 2, FH - 2],
           "clips": {"idle": clip("gel"), "hurt": clip("gel_fele", fps=8), "death": clip("gel_brise")}}
    return [("animations/%s_sablier.json" % NAME, (dumps(weak) + "\n").encode()), ("animations/%s_glace.json" % NAME, (dumps(ice) + "\n").encode())]


def outputs():
    fx = fx_frames()
    return boss_outputs(NAME, draw, CLIPS, PARTS, ALIASES, [("%s_fx" % NAME, fx, FW, FH, [FW // 2, FH // 2])]) + fight_animations(fx[1])


PICKS = [("Repos", idle()[0]), ("Marche", move()[2]), ("Poing levé", poing_tele()[3]), ("Coup de poing", poing()[1]),
         ("Il soulève son sablier", sablier_tele()[4]), ("Il le retourne", sablier()[2]), ("Tout ralentit", sablier()[3]),
         ("Éclats : il prend son élan", suspension_tele()[3]), ("Éclats lancés", suspension()[0]), ("Flocons : poings levés", flocons_tele()[3]),
         ("Flocons : il frappe le sol", flocons()[1]), ("Gel : il baisse la tête", gel_tele()[3]), ("Souffle de gel", gel()[1]),
         ("Touché", hurt()[0]), ("Rugissement de phase", roar()[3]), ("Mort", death()[5])]


def do_review(path):
    return review(path, "LE COLOSSE DE GIVRE — gardien du Glacier de Demain (raid « L'Horloger »), aperçu ×3",
                  "Un géant de neige tassée et de glace de glacier qui marche sur ses poings, son sablier gelé sanglé sur le dos. "
                  "Phase 1 : entier, le sable figé en plein vol. Phase 2 : des lances de glace lui sortent du dos et des épaules, "
                  "une défense cassée, le verre fêlé. Phase 3 : le sablier brisé, son sable devenu une couronne de cristaux ; "
                  "l'avant-bras pris dans une massue de glace ; il se redresse.", PHASES, PICKS, draw, fx_strips())


if __name__ == "__main__":
    from boss_o_kit import main
    main(sys.argv, outputs, do_review, NAME, "boss_o_colosse.py")
