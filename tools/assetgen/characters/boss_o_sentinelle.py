"""LA SENTINELLE, la gardienne du Cadran Central (gigaboss du raid de clan « L'Horloger », docs/HORLOGER.md « Les gigaboss
de l'Horloger »), drawn before its fight is coded (no data/enemies yet: nothing of it shows in the game).

A tall, regal knight of white porcelain and gold whose face is a clock: a round dial of white enamel ringed in gold (its
twelve marks, two little hands telling the hour — its expression — and two points of light at ten and two for its eyes),
a gorget of gold, a cuirass and tassets of porcelain trimmed in gold, pauldrons like the bezels of watches, a cape of
night blue behind it.  Its weapons are the two hands of a giant clock: the minute hand, a lance of gold longer than it is
tall, its tip a fleur; the hour hand, a broad sword of gold, its tip a spade.  Three-quarter view facing right (the game
flips it).  The light of the game: top left.

Three phase sheets, its silhouette changing with its health:
  * 1 « L'heure juste »   sprites/enemies/sentinelle_cadran.png     whole: its face tells ten past ten;
  * 2 « Le contretemps »  sprites/enemies/sentinelle_cadran_p2.png  its porcelain cracked, the glass of its face
    starred, the hands of its face running backward, and from its back a great balance wheel spinning behind its
    shoulders;
  * 3 « Midi »            sprites/enemies/sentinelle_cadran_p3.png  its armour shattered on a skeleton of gold gears, its
    face showing noon (its two hands joined on XII), a crown of golden rays behind its head, and its two weapons joined
    into one great two-handed blade.
Clips: idle 6, walk 6 (= move), estoc_tele 4 / estoc 4 (its lance drawn back, then thrust; = telegraph / attack),
balayage_tele 4 / balayage 5 (its lance swept across the dial at arm's length: the giant hands sweeping the arena),
heure_tele 4 / heure 4 (its sword raised, the numeral of the hour blazing on its face: the attack it announces; = summon),
midi_tele 4 / midi 4 (both its weapons raised together over its head, joined: noon; = telegraph_special / special),
hurt 2, roar 6, death 10.

Also the sheet of its attacks (sentinelle_cadran_fx, 64x64 frames, pivot at the centre): the twelve numerals I to XII
(clip `chiffres`, one frame each: the game shows the hour's; `chiffre_eclat` their flash), the safe tile of noon (a ring
of gold on the dial) and its warning, the spark of a sweep; and the sheet of its giant hands drawn over the arena
(sentinelle_cadran_aiguilles, 288x32, pivot at their axis on the left: the minute hand, the hour hand, lit and in
warning).  And its starting hit parts (assets/hitparts/sentinelle_cadran*.json: cadran, torse, cape, bras, lance, épée,
jambes, roue).

    python3 tools/assetgen/characters/boss_o_sentinelle.py [--check | --review out.png]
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
from boss_o_kit import (DESIGN_GY, TAU, Pose, Rig, boss_outputs, dot, ease, fade, flash, folds, frames_of, gear, ghost, glow, ik,  # noqa: E402
                        label_frame, lp, mat, pack, polar, review, smooth, sparks, strip, trim, wave)

NAME = "sentinelle_cadran"
GY = DESIGN_GY
SEED = 86101
SCALE = 1.08
PARTS = ["torse", "cadran", "cape", "bras", "lance", "épée", "jambes", "roue"]
PHASES = ["L'heure juste", "Le contretemps", "Midi"]

PORC = mat("sc_porc", ["#ffffff", "#f6f0e4", "#e2d6bc", "#c4b48e", "#9a8664", "#6a5a40"])
PORC_DK = mat("sc_porc_dk", ["#e2d6bc", "#c4b48e", "#9a8664", "#6a5a40", "#463a28"])
GOLD = mat("sc_gold", ["#fff8dc", "#ffe08a", "#e8b84a", "#b4842c", "#7a561c", "#4a3410"])
GOLD_DK = mat("sc_gold_dk", ["#e8b84a", "#b4842c", "#7a561c", "#4a3410"])
CAPE = mat("sc_cape", ["#6a7cbc", "#4a5896", "#323e72", "#222a52", "#151a36", "#0c0e20"])
ENAMEL = mat("sc_enamel", ["#ffffff", "#fbf6ea", "#ece2ca", "#d4c6a4"])
INK = mat("sc_ink", ["#3a3e5c", "#24263c", "#141626"])
BLUED = mat("sc_blued", ["#8a9ae0", "#5a6ab8", "#3a4688", "#242c5c"])
LIGHT = [mat("sc_light%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#ffffff", "#fff8dc", "#ffe08a", "#e8b84a"],
    ["#ffffff", "#fff2c0", "#ffd070", "#e89a3a"],
    ["#ffffff", "#ffffff", "#fff8dc", "#ffe08a"]))]
BURN = mat("sc_burn", ["#fff2c0", "#ffc050", "#f08a28", "#c85a18"], emissive=True, outline=None)
GHOST = [C("#fff2c0", 70), C("#ffd070", 70), C("#ffffff", 90)]
GLOW = [C("#fff2c0"), C("#ffd070"), C("#ffffff")]
NUMERALS = ["XII", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI"]


# ============================================================================ the skeleton
class Body:
    """Its joints for a pose: its hips (`crouch`), its chest (leaning), its shoulders, its dial-head, its hands
    (targets) holding its lance (grip, angle) and its sword (grip, angle), its feet."""

    def __init__(self, p, phase):
        cr = p.get("crouch", 0.0)
        lean = p.get("lean", 0.0)
        bx, by = 104.0 + p.dx, p.dy
        self.lean = lean
        self.hip = (bx, 136.0 + 14 * cr + by)
        ox, oy = 26 * lean, 8 * abs(lean) + 14 * cr
        self.chest = (bx + 4 + ox * 0.6, 98.0 + oy + by)
        self.sh_l = (bx - 24 + ox, 74.0 + oy + by)
        self.sh_r = (bx + 28 + ox, 72.0 + oy + by)
        self.head = (bx + 8 + ox * 1.2 + p.get("hx", 0.0), 34.0 + oy + by + p.get("hy", 0.0))
        self.hand_r = p.get("hr", (bx + 48 + ox * 0.5, 120.0 + by + oy * 0.5))
        self.hand_l = p.get("hl", (bx - 40 + ox * 0.5, 124.0 + by + oy * 0.5))
        self.elbow_r = ik(self.sh_r, self.hand_r, 30, 30, bend=p.get("br", -1.0))
        self.elbow_l = ik(self.sh_l, self.hand_l, 30, 30, bend=p.get("bl", 1.0))
        self.feet = [(bx - 18 + p.get("fl", 0.0), GY - 5 - p.get("ll", 0.0)), (bx + 22 + p.get("fr", 0.0), GY - 5 - p.get("lr", 0.0))]
        self.knees = [ik((bx - 11, self.hip[1] + 6), self.feet[0], 34, 36, bend=1.0), ik((bx + 13, self.hip[1] + 6), self.feet[1], 34, 36, bend=1.0)]
        self.lance_a = p.get("la", -math.pi / 2 + 0.03)  # from its grip toward its tip
        self.lance_g = p.get("lg", self.hand_r)
        self.sword_a = p.get("sa", math.pi / 2 + 0.25)
        self.sword_g = p.get("sg", self.hand_l)
        self.time = p.get("time", 0.0)  # how its face's hands turn (hours)


# ============================================================================ its parts
def cape(cv, b, p, phase):
    """Its cape of night blue from its shoulders, falling behind it in folds, stirring."""
    sl, sr = b.sh_l, b.sh_r
    wind = p.get("wind", 0.0)
    cv.tag = "cape"
    hem = GY - 6
    pts = [(sl[0] - 4, sl[1] - 6), (sr[0] - 6, sr[1] - 8), (sr[0] - 10, sr[1] + 20), (b.hip[0] - 4, hem - 30), (b.hip[0] - 10, hem),
           (b.hip[0] - 50 - 8 * math.sin(wind), hem - 2), (b.hip[0] - 64 - 12 * math.sin(wind + 0.7), hem - 26), (sl[0] - 26, sl[1] + 40)]
    m = cv.m_poly(smooth(pts, 2))
    folds(cv, m, CAPE, 2.0, 5.0, sway=0.4 * math.sin(wind), tag="cape", depth_=0.8)
    cv.vol(cv.m_cap((b.hip[0] - 60, hem - 4), (b.hip[0] - 10, hem), 1.6) & m, GOLD_DK, depth=1, tag="cape", line=1)


def wheel(cv, b, p, phase):
    """From its second phase: a great balance wheel spinning behind its shoulders (its rim, its spokes, its hairspring);
    at its last, a crown of golden rays behind its head instead."""
    c = (b.head[0] - 6, b.head[1] + 22)
    if phase == 1:
        cv.tag = "roue"
        turn = p.get("spin", 0.0)
        cv.vol(cv.m_ring(c, 50, 55), GOLD, depth=2, tag="roue", line=1, form=0.6)
        for k in range(4):
            a = turn + k * math.pi / 2
            cv.vol(cv.m_cap(polar(c, a, 8), polar(c, a, 51), 2.2), GOLD_DK, depth=1, tag="roue", line=1)
        for k in range(8):
            a = turn * 0.5 + k * TAU / 8
            cv.vol(cv.m_ell(polar(c, a, 53), 3.4, 3.4), GOLD, depth=1, tag="roue", line=1, bias=0.1)
        pts = [polar(c, turn * 2 + t * TAU * 2.5, 6 + t * 26) for t in np.linspace(0, 1, 40)]
        cv.vol(cv.m_chain(pts, [1.2] * 40), BLUED, depth=1, tag="roue", line=1)
    elif phase == 2:
        cv.tag = "roue"
        hc = (b.head[0], b.head[1])
        for k in range(16):
            a = k * TAU / 16 + p.get("spin", 0.0) * 0.2
            L = 52 if k % 2 == 0 else 38
            base = polar(hc, a, 26)
            tip = polar(hc, a, L)
            n = a + math.pi / 2
            cv.vol(cv.m_poly([polar(base, n, 4), tip, polar(base, n, -4)]), LIGHT[2], depth=1, tag="roue", line=False, flat=0.6 + 0.3 * (k % 2 == 0))


def leg(cv, b, k, phase):
    """A leg in porcelain greaves trimmed with gold, a sabaton."""
    side = -1 if k == 0 else 1
    hip = (b.hip[0] + (-12 if side < 0 else 14), b.hip[1] + 6)
    knee, foot = b.knees[k], b.feet[k]
    mt = PORC_DK if side < 0 else PORC
    cv.tag = "jambes"
    cv.vol(cv.m_cap(hip, knee, 11, 9) | cv.m_cap(knee, foot, 9, 7), mt, depth=4, tag="jambes", form=0.5)
    cv.vol(cv.m_ell(knee, 8, 7), GOLD_DK if side < 0 else GOLD, depth=2, tag="jambes", line=1)
    fx, fy = foot
    sab = [(fx - 9, GY), (fx - 7, fy - 6), (fx + 8, fy - 6), (fx + 18, GY - 2), (fx + 16, GY)]
    cv.vol(cv.m_poly(sab), mt, depth=2, tag="jambes", line=1)
    cv.vol(cv.m_poly([(fx - 7, fy - 6), (fx + 8, fy - 6), (fx + 8, fy - 3), (fx - 7, fy - 3)]), GOLD_DK if side < 0 else GOLD, depth=1, tag="jambes", line=1)
    if phase == 2:
        gear(cv, lp(knee, foot, 0.45), 4.5, 8, 0.3, GOLD, tag="jambes")


def torso(cv, b, p, phase):
    """Its cuirass of porcelain trimmed with gold, its tassets, its gorget; cracked at its second phase, shattered on
    gold gears at its last."""
    hx, hy = b.hip
    cx, cy = b.chest
    cv.tag = "torse"
    tas = []
    for k in range(5):  # its tassets: plates over its hips, fanning
        x = hx - 22 + k * 11
        tas.append(cv.m_poly(smooth([(x - 7, hy - 6), (x + 7, hy - 6), (x + 9 + (k - 2) * 2, hy + 28 - abs(k - 2) * 2), (x - 6 + (k - 2) * 2,
                                                                                                              hy + 30 - abs(k - 2) * 2)], 1)))
    for k, m in enumerate(tas):
        cv.vol(m, PORC if k >= 2 else PORC_DK, depth=3, tag="torse", line=1, form=0.5)
        cv.vol(m & ~cv.m_ell((hx - 22 + k * 11, hy + 4), 6, 30), GOLD, depth=1, tag="torse", line=False, decal=True, flat=0.7)
    cuir = [(cx - 28, cy - 26), (cx + 26, cy - 28), (cx + 30, cy - 2), (cx + 20, cy + 30), (cx + 4, cy + 42), (cx - 14, cy + 40), (cx - 26, cy + 20)]
    m = cv.m_poly(smooth(cuir, 2))
    cv.vol(m, PORC, depth=8, tag="torse", form=0.5)
    cv.tlines([(cx + 2, cy - 24), (cx + 4, cy + 4), (cx + 4, cy + 36)], PORC, 0.3)  # its keel
    cv.vol(cv.m_cap((cx - 22, cy + 30), (cx + 22, cy + 28), 2.4) & m, GOLD, depth=1, tag="torse", line=1)
    # A small dial on its breast: the clock of its heart.
    hc = (cx + 6, cy + 2)
    cv.vol(cv.m_ell(hc, 9, 9), GOLD, depth=2, tag="torse", line=1)
    cv.vol(cv.m_ell(hc, 6.5, 6.5), ENAMEL, depth=2, tag="torse", line=1)
    cv.tlines([hc, polar(hc, -math.pi / 2 + b.time * 0.5, 5)], INK, 0.2)
    if phase >= 1:
        for line in ([(cx - 18, cy - 20), (cx - 12, cy - 12), (cx - 16, cy - 4), (cx - 8, cy + 6)], [(cx + 18, cy - 10), (cx + 12, cy), (cx + 20, cy + 12)]):
            cv.tlines(line, PORC, 0.1)
    if phase == 2:  # shattered on gears of gold
        hole = cv.m_poly(smooth([(cx - 20, cy - 16), (cx - 6, cy - 22), (cx - 2, cy - 8), (cx - 10, cy + 8), (cx - 22, cy + 4)], 1)) & m
        cv.vol(hole, GOLD_DK, depth=2, tag="torse", line=1)
        gear(cv, (cx - 12, cy - 6), 7, 10, p.seed * 0.3, GOLD, tag="torse")
        gear(cv, (cx - 6, cy + 3), 4.5, 8, -p.seed * 0.4, GOLD, tag="torse")
    cv.vol(cv.m_ell((cx + 2, cy - 30), 20, 8), GOLD, depth=3, tag="torse", line=1, form=0.5)  # its gorget


def pauldron(cv, b, side, phase):
    """A pauldron like the bezel of a watch: a dome of porcelain in a ring of gold."""
    sh = b.sh_l if side < 0 else b.sh_r
    x, y = sh[0] + 2 * side, sh[1] - 4
    cv.tag = "bras"
    cv.vol(cv.m_ell((x, y), 17, 14, 0.2 * side), GOLD if side > 0 else GOLD_DK, depth=3, tag="bras", form=0.5)
    cv.vol(cv.m_ell((x - 1, y - 1), 13, 10, 0.2 * side), PORC if side > 0 else PORC_DK, depth=4, tag="bras", line=1, form=0.5)
    for k in range(4):
        a = -math.pi / 2 + (k - 1.5) * 0.5
        cv.tlines([polar((x, y), a, 9), polar((x, y), a, 12)], GOLD_DK, 0.5)


def arm(cv, b, side, p, phase):
    """An arm: a porcelain upper arm, a vambrace of gold, a gauntlet."""
    sh, el, ha = (b.sh_l, b.elbow_l, b.hand_l) if side < 0 else (b.sh_r, b.elbow_r, b.hand_r)
    mt = PORC_DK if side < 0 else PORC
    cv.tag = "bras"
    cv.vol(cv.m_cap(sh, el, 9, 8), mt, depth=4, tag="bras", form=0.5)
    a2 = math.atan2(ha[1] - el[1], ha[0] - el[0])
    cv.vol(cv.m_cap(el, polar(ha, a2, -4), 8, 9), GOLD_DK if side < 0 else GOLD, depth=3, tag="bras", form=0.5)
    cv.vol(cv.m_ell(el, 6, 6), mt, depth=2, tag="bras", line=1)
    cv.vol(cv.m_ell(ha, 7.5, 6.5, a2), mt, depth=3, tag="bras", line=1)


def lance(cv, b, p, phase):
    """Its minute hand: a lance of gold longer than it is tall, a counterweight ring at its foot, a fleur at its tip (at
    its last phase joined with its sword into one great blade)."""
    g, a = b.lance_g, b.lance_a
    tip = polar(g, a, 120)
    butt = polar(g, a, -56)
    n = a + math.pi / 2
    cv.tag = "lance"
    if phase == 2:  # the two hands joined: a great double blade
        pts = [polar(butt, n, 3), polar(polar(g, a, 20), n, 9), polar(polar(tip, a, -30), n, 11), polar(tip, a, 14), polar(polar(tip, a, -30), n, -11),
               polar(polar(g, a, 20), n, -9), polar(butt, n, -3)]
        cv.facet(pts, GOLD, tag="lance", line=True, split=(butt, polar(tip, a, 14)))
        cv.tlines([polar(polar(g, a, 24), n, 0), polar(tip, a, 6)], LIGHT[2], 0.9)
        cv.vol(cv.m_ell(polar(g, a, 14), 7, 7), BLUED, depth=2, tag="lance", line=1)
        return
    cv.vol(cv.m_cap(butt, tip, 3.6, 2.6), GOLD, depth=2, tag="lance", form=0.6)
    cv.vol(cv.m_ell(butt, 7, 7) & ~cv.m_ell(butt, 3.5, 3.5), GOLD, depth=2, tag="lance", line=1)  # its counterweight ring
    cv.vol(cv.m_ell(polar(g, a, 16), 5, 5), BLUED, depth=2, tag="lance", line=1)  # its axis
    fleur = [polar(polar(tip, a, -14), n, 3), polar(polar(tip, a, -8), n, 10), polar(polar(tip, a, -2), n, 6), polar(tip, a, 12),
             polar(polar(tip, a, -2), n, -6), polar(polar(tip, a, -8), n, -10), polar(polar(tip, a, -14), n, -3)]
    cv.facet(fleur, GOLD, tag="lance", line=True, split=(polar(tip, a, -14), polar(tip, a, 12)))
    cv.vol(cv.m_ell(polar(tip, a, -8), 3, 3), BLUED, depth=1, tag="lance", line=1)


def sword(cv, b, p, phase):
    """Its hour hand: a broad sword of gold, its tip a spade, its guard a ring (gone at its last phase: joined with the
    lance)."""
    if phase == 2:
        return
    g, a = b.sword_g, b.sword_a
    tip = polar(g, a, 70)
    n = a + math.pi / 2
    cv.tag = "épée"
    cv.vol(cv.m_cap(polar(g, a, -12), polar(g, a, 4), 2.6), GOLD_DK, depth=1, tag="épée", line=1)
    cv.vol(cv.m_ell(polar(g, a, 6), 6, 6) & ~cv.m_ell(polar(g, a, 6), 3, 3), GOLD, depth=1, tag="épée", line=1)
    mid = polar(g, a, 46)
    blade = [polar(polar(g, a, 10), n, 4), polar(mid, n, 6), polar(polar(tip, a, -10), n, 11), tip, polar(polar(tip, a, -10), n, -11), polar(mid, n, -6),
             polar(polar(g, a, 10), n, -4)]
    cv.facet(blade, GOLD, tag="épée", line=True, split=(polar(g, a, 10), tip))


def dial(cv, b, p, phase):
    """Its face: a dial of white enamel in a ring of gold, its twelve marks, two little hands telling the hour, two
    points of light at ten and two for its eyes; the glass starred at its second phase; noon at its last."""
    h = b.head
    cv.tag = "cadran"
    cv.vol(cv.m_cap((h[0] - 4, h[1] + 22), (h[0] - 2, h[1] + 34), 6), GOLD_DK, depth=2, tag="cadran", line=1)  # its neck
    cv.vol(cv.m_ell(h, 27, 27), GOLD, depth=4, tag="cadran", form=0.5)
    cv.vol(cv.m_ell(h, 27, 27) & ~cv.m_ell(h, 24.5, 24.5), GOLD_DK, depth=1, tag="cadran", line=1, bias=0.1)
    cv.vol(cv.m_ell((h[0] + 1, h[1]), 22, 22), ENAMEL, depth=4, tag="cadran", line=1, form=0.4)
    for k in range(12):
        a = k * TAU / 12 - math.pi / 2
        q0, q1 = polar((h[0] + 1, h[1]), a, 17 - 2 * (k % 3 == 0)), polar((h[0] + 1, h[1]), a, 20)
        cv.tlines([q0, q1], INK, 0.3 if k % 3 else 0.1)
    light = LIGHT[phase]
    num = p.get("numeral", -1)
    if num >= 0:  # the numeral of the hour blazing on its face (burning orange on the white enamel)
        glyph(cv, (h[0] + 1, h[1] + 1), NUMERALS[num], 2.2, BURN, inten=0.55)
    else:
        for ex in (-8, 10):  # its eyes: points of light at ten and two, in sockets of gold
            cv.vol(cv.m_ell((h[0] + 1 + ex, h[1] - 7), 4.4, 3.4), GOLD_DK, depth=1, tag="cadran", line=False)
            cv.vol(cv.m_ell((h[0] + 1 + ex, h[1] - 7), 3.0, 2.2), light, depth=1, tag="cadran", line=False, flat=0.75 + 0.25 * p.get("look", 0.0))
    c = (h[0] + 1, h[1] + 1)
    if phase == 2:
        mh = mm = -math.pi / 2
    else:
        t = b.time
        mh = -math.pi / 2 + (10 + t) * TAU / 12 * (1 if phase == 0 else -1)
        mm = -math.pi / 2 + (2 + t * 12) * TAU / 12 * (1 if phase == 0 else -1)
    if num < 0:
        cv.vol(cv.m_cap(c, polar(c, mh, 11), 2.0, 0.9), BLUED, depth=1, tag="cadran", line=False)
        cv.vol(cv.m_cap(c, polar(c, mm, 17), 1.5, 0.7), BLUED, depth=1, tag="cadran", line=False)
    cv.vol(cv.m_ell(c, 2.2, 2.2), GOLD, depth=1, tag="cadran", line=False)
    if phase >= 1:  # the glass starred
        for a in (0.4, 1.6, 2.6, 4.2):
            cv.tlines([polar(c, a, 3), polar(c, a + 0.2, 10), polar(c, a, 17)], ENAMEL, 0.15)
    cv.tlines([polar(c, -2.6, 16), polar(c, -2.2, 17), polar(c, -1.8, 17)], ENAMEL, 1.0)  # a glint
    # Its crown: a little winding crown of gold at twelve.
    cv.vol(cv.m_ell((h[0] + 1, h[1] - 29), 5, 4), GOLD, depth=2, tag="cadran", line=1)


def glyph(cv, c, text, s, mt, inten=1.0):
    """A Roman numeral drawn with strokes (I, V, X), centred on `c`, `s` its scale."""
    widths = {"I": 2.0, "V": 5.0, "X": 5.0}
    total = sum(widths[ch] for ch in text) + 1.2 * (len(text) - 1)
    x = c[0] - total * s / 2
    hgt = 7 * s
    for ch in text:
        w = widths[ch] * s
        if ch == "I":
            cv.vol(cv.m_cap((x + w / 2, c[1] - hgt / 2), (x + w / 2, c[1] + hgt / 2), 0.9 * s), mt, depth=1, line=False, flat=inten)
        elif ch == "V":
            cv.vol(cv.m_cap((x, c[1] - hgt / 2), (x + w / 2, c[1] + hgt / 2), 0.8 * s) | cv.m_cap((x + w, c[1] - hgt / 2), (x + w / 2, c[1] + hgt / 2), 0.8 * s),
                   mt, depth=1, line=False, flat=inten)
        else:
            cv.vol(cv.m_cap((x, c[1] - hgt / 2), (x + w, c[1] + hgt / 2), 0.8 * s) | cv.m_cap((x + w, c[1] - hgt / 2), (x, c[1] + hgt / 2), 0.8 * s),
                   mt, depth=1, line=False, flat=inten)
        x += w + 1.2 * s


# ============================================================================ a frame
def draw(p, phase):
    b = Body(p, phase)
    cv = Rig.design(PARTS, SCALE)
    wheel(cv, b, p, phase)
    cape(cv, b, p, phase)
    if p.get("sword_front", 0.0) == 0:
        sword(cv, b, p, phase)
    arm(cv, b, -1, p, phase)
    leg(cv, b, 0, phase)
    leg(cv, b, 1, phase)
    torso(cv, b, p, phase)
    pauldron(cv, b, -1, phase)
    dial(cv, b, p, phase)
    if p.get("sword_front", 0.0) > 0:
        sword(cv, b, p, phase)
    pauldron(cv, b, 1, phase)
    if p.get("lance_back", 0.0) > 0:
        lance(cv, b, p, phase)
    arm(cv, b, 1, p, phase)
    if p.get("lance_back", 0.0) == 0:
        lance(cv, b, p, phase)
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
        img = glow(img, emis, GLOW[phase], radius=2 + (p.get("numeral", -1) >= 0), alpha=160)
    if p.get("sweep", 0.0) > 0:  # the arc of its sweep
        c = cv.T(b.lance_g)
        a0, a1 = p.get("arc", (0.0, 0.0))
        for i in range(60):
            t = i / 59
            a = a0 + (a1 - a0) * t
            for r in (100, 106, 112):
                dot(img, c[0] + math.cos(a) * r, c[1] + math.sin(a) * r, 0, C("#fff2c0", int(80 + 160 * t * p.get("sweep"))))
    if p.burst > 0:
        sparks(img, cv.T(p.get("bc", b.head)), 30 + 40 * p.burst, int(12 + 14 * p.burst), [C("#ffffff"), C("#fff2c0"), C("#e8b84a")], SEED + p.seed)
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


def idle():
    return [P(dy=wave(i / 6, 1.0), wind=i / 6 * TAU, time=i * 0.02, spin=i * TAU / 12, seed=i) for i in range(6)]


def move():
    out = []
    for i in range(6):
        t = i / 6
        s = math.sin(t * TAU)
        out.append(P(dy=-abs(s) * 3, lean=0.06, fl=-10 * s, fr=10 * s, ll=max(0.0, s) * 8, lr=max(0.0, -s) * 8, wind=t * TAU * 2, time=0.1, spin=i * TAU / 12,
                     la=-math.pi / 2 + 0.25, seed=10 + i))
    return out


def estoc_tele():
    """Its lance drawn back, level, its weight on its back foot."""
    return [P(lean=-0.15 * k, crouch=0.15 * k, hr=lp((154, 128), (116, 108), k), la=lerp(-math.pi / 2 + 0.03, 0.05, ease(k)), lance_back=1.0 if k > 0.5 else 0.0,
              fr=-8 * k, look=k, wind=k, spin=k, seed=20 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def estoc():
    return [P(lean=0.3 * k, crouch=0.2, hr=lp((116, 108), (176, 104), k), la=0.05, fr=12 * k, look=1.0, wind=1 + i, spin=1 + i, burst=0.6 if i == 1 else 0.0,
              bc=(300, 100), seed=30 + i) for i, k in enumerate((0.6, 1.0, 1.0, 0.7))]


def balayage_tele():
    """Its lance swung round behind it, at arm's length, low."""
    return [P(lean=-0.1 * k, crouch=0.2 * k, hr=lp((154, 128), (130, 120), k), la=lerp(-math.pi / 2 + 0.03, math.pi - 0.15, ease(k)), lance_back=1.0,
              look=k, wind=k * 2, spin=k, seed=40 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def balayage():
    out = []
    for i, k in enumerate((0.3, 0.6, 0.85, 1.0, 1.0)):
        a = lerp(math.pi - 0.15, 0.1, ease(k))
        out.append(P(lean=0.25 * k, crouch=0.25, hr=lp((130, 120), (172, 118), k), la=a, lance_back=1.0 if k < 0.5 else 0.0, look=1.0, wind=2 + i,
                     spin=2 + i, sweep=k, arc=(math.pi - 0.15, a), seed=50 + i))
    return out


def heure_tele():
    """It raises its sword before its face: the numeral of the hour begins to burn."""
    return [P(lean=-0.08 * k, hl=lp((64, 124), (52, 50), k), sa=lerp(math.pi / 2 + 0.25, -math.pi / 2 - 0.15, ease(k)), bl=1.0, numeral=3 if k > 0.6 else -1,
              look=k, wind=k, spin=k, seed=60 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def heure():
    return [P(lean=-0.1, hl=(52, 46), sa=-math.pi / 2 - 0.15, bl=1.0, numeral=3, look=1.0, wind=2 + i, spin=2 + i, burst=0.7 if i == 0 else 0.0,
              bc=(112, 30), seed=70 + i) for i in range(4)]


def midi_tele():
    """Both its weapons raised beside its head, their tips closing over it like the hands of a clock toward noon (its face
    telling XII)."""
    out = []
    for i, k in enumerate((0.0, 0.4, 0.8, 1.0)):
        out.append(P(lean=-0.1 * k, hr=lp((152, 120), (140, 16), k), hl=lp((64, 124), (82, 18), k), la=lerp(-math.pi / 2 + 0.03, -math.pi / 2 - 0.36 * k, k),
                     sa=lerp(math.pi / 2 + 0.25, -math.pi / 2 + 0.3 * k, ease(k)), br=-1.0, bl=1.0, numeral=0 if k > 0.6 else -1, look=k, wind=k,
                     spin=k * 2, seed=80 + i))
    return out


def midi():
    return [P(lean=-0.1, hr=(140, 16), hl=(82, 18), la=-math.pi / 2 - 0.36, sa=-math.pi / 2 + 0.3, br=-1.0, bl=1.0, numeral=0, look=1.0, wind=2 + i,
              spin=2 + i, burst=1.0 if i == 0 else 0.4, bc=(112, -60), seed=90 + i) for i in range(4)]


def hurt():
    return [P(dx=-5, lean=-0.16, flash=0.6, wind=1.0, seed=100), P(dx=-2, lean=-0.06, flash=0.2, wind=1.5, seed=101)]


def roar():
    out = []
    for i, k in enumerate((0.2, 0.6, 1.0, 1.0, 0.7, 0.3)):
        out.append(P(lean=-0.2 * k, hr=lp((154, 128), (190, 60), k), hl=lp((62, 132), (22, 70), k), la=lerp(-math.pi / 2 + 0.03, -math.pi / 2 + 0.5, k),
                     sa=lerp(math.pi / 2 + 0.25, -2.4, k), br=1.0, bl=1.0, look=k, wind=i, spin=i, burst=k if i in (2, 3) else 0.0,
                     flash=0.25 if i == 2 else 0.0, time=k * 3, seed=110 + i))
    return out


def death():
    out = []
    for i in range(10):
        t = i / 9
        out.append(P(lean=0.3 * ease(t * 1.4), crouch=0.9 * ease(t * 1.2), dy=6 * t, hr=(160, 150 + 30 * t), hl=(60, 150 + 30 * t), la=-math.pi / 2 + 1.2 * t,
                     sa=math.pi / 2 + 0.25 + 0.6 * t, look=1 - t, wind=i, time=-t * 6, fade=max(0.0, (t - 0.3) / 0.7), flash=0.4 if i == 1 else 0.0,
                     seed=120 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("walk", move, dict(fps=7, loop=True, events=[(0, "step"), (3, "step")])),
    ("estoc_tele", estoc_tele, dict(durations=[0.12, 0.14, 0.18, 0.24], loop=False)),
    ("estoc", estoc, dict(durations=[0.05, 0.1, 0.16, 0.2], loop=False, events=[(1, "impact")])),
    ("balayage_tele", balayage_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("balayage", balayage, dict(durations=[0.06, 0.06, 0.08, 0.12, 0.2], loop=False, events=[(2, "sweep")])),
    ("heure_tele", heure_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("heure", heure, dict(fps=8, loop=False, events=[(0, "hour")])),
    ("midi_tele", midi_tele, dict(durations=[0.2, 0.2, 0.3, 0.5], loop=False)),
    ("midi", midi, dict(durations=[0.1, 0.2, 0.3, 0.5], loop=False, events=[(0, "noon")])),
    ("hurt", hurt, dict(durations=[0.08, 0.14], loop=False)),
    ("roar", roar, dict(durations=[0.12, 0.12, 0.14, 0.2, 0.16, 0.2], loop=False)),
    ("death", death, dict(durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.4], loop=False)),
]
ALIASES = {"move": "walk", "telegraph": "estoc_tele", "attack": "estoc", "telegraph_special": "midi_tele", "special": "midi", "summon": "heure"}


# ============================================================================ its attacks
FW = FH = 64
AW, AH = 288, 32


def numeral(k, bright=1.0):
    """The numeral of an hour (I to XII, `k` 0 = XII), burning gold on the dial of the arena."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    glyph(cv, (FW / 2, FH / 2), NUMERALS[k], 3.4, LIGHT[0 if bright < 1.2 else 2])
    img = cv.render(outline=False)
    return glow(img, img[:, :, 3] > 0, C("#ffe08a"), radius=2, alpha=150)


def safe_tile(k, warn=False):
    """A safe tile of the dial at noon: a ring of gold light (`k`: its pulse); in warning, a ring of red closing in."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH / 2)
    r = (26 - 10 * k) if warn else 24 + 2 * math.sin(k * TAU)
    col = C("#ff6a4a", 220) if warn else C("#ffe08a", 230)
    for i in range(72):
        t = i / 72 * TAU
        dot(img, c[0] + math.cos(t) * r, c[1] + math.sin(t) * r * 0.5, 0, col)
        if not warn and i % 6 == 0:
            dot(img, c[0] + math.cos(t) * (r - 4), c[1] + math.sin(t) * (r - 4) * 0.5, 0, C("#fff8dc", 200))
    return img


def spark(k, seed=0):
    """The spark where its sweeping hand grazes the dial."""
    img = np.zeros((FH, FW, 4), np.uint8)
    rng = np.random.RandomState(SEED + 300 + seed)
    for i in range(24):
        a = rng.uniform(math.pi, TAU)
        d = 4 + 24 * k * rng.uniform(0.4, 1.0)
        dot(img, FW / 2 + math.cos(a) * d, FH / 2 + 10 + math.sin(a) * d * 0.8, int(rng.randint(0, 2)), [C("#ffffff"), C("#fff2c0"), C("#e8b84a")][i % 3])
    return img


def giant_hand(kind, warn=False):
    """A giant hand of the arena's clock (the minute hand: long, a fleur; the hour hand: shorter, a spade), pointing right
    from its axis at the left of its frame; in warning, outlined in red light."""
    cv = Rig(size=(AW, AH), center=(0, AH / 2))
    c = (12, AH / 2)
    L = 270 if kind == "minute" else 190
    tip = (c[0] + L, c[1])
    if kind == "minute":
        pts = [(c[0] - 8, c[1] - 3), (tip[0] - 26, c[1] - 4), (tip[0] - 16, c[1] - 12), (tip[0] - 6, c[1] - 6), tip, (tip[0] - 6, c[1] + 6),
               (tip[0] - 16, c[1] + 12), (tip[0] - 26, c[1] + 4), (c[0] - 8, c[1] + 3)]
    else:
        pts = [(c[0] - 8, c[1] - 4), (c[0] + L * 0.6, c[1] - 6), (tip[0] - 20, c[1] - 13), tip, (tip[0] - 20, c[1] + 13), (c[0] + L * 0.6, c[1] + 6),
               (c[0] - 8, c[1] + 4)]
    cv.facet(pts, GOLD, line=True, split=((c[0] - 8, c[1]), tip))
    cv.vol(cv.m_ell(c, 9, 9), GOLD, depth=2, line=1)
    cv.vol(cv.m_ell(c, 4, 4), BLUED, depth=1, line=1)
    img = cv.render(outline=True)
    if warn:
        a = img[:, :, 3] > 0
        from boss_o_kit import dilate
        ring = dilate(a, 2) & ~a
        img[ring] = C("#ff6a4a", 200)
    return img


def fx_frames():
    clips = [("chiffres", [numeral(k) for k in range(12)], dict(fps=1, loop=False)),
             ("chiffre_eclat", [numeral(0, 1.5), numeral(0)], dict(durations=[0.08, 0.2], loop=False)),
             ("case_sure", [safe_tile(i / 6) for i in range(6)], dict(fps=8, loop=True)),
             ("case_alerte", [safe_tile(i / 4, warn=True) for i in range(4)], dict(fps=8, loop=True)),
             ("etincelle", [spark(k, seed=i) for i, k in enumerate((0.3, 0.6, 0.85, 1.0))], dict(fps=14, loop=False))]
    return pack(clips, FW, FH, columns=12)


def hands_frames():
    clips = [("minute", [giant_hand("minute")], dict(fps=1, loop=True)), ("minute_alerte", [giant_hand("minute", True)], dict(fps=1, loop=True)),
             ("heure", [giant_hand("heure")], dict(fps=1, loop=True)), ("heure_alerte", [giant_hand("heure", True)], dict(fps=1, loop=True))]
    return pack(clips, AW, AH, columns=1)


def fx_strips():
    img, meta = fx_frames()
    himg, hmeta = hands_frames()
    names = [("Les chiffres des heures (I à XII) : chaque heure annonce son attaque", ["chiffres"]),
             ("Midi : une case sûre du cadran, puis l'alerte", ["case_sure", "case_alerte"]), ("Étincelle d'un balayage", ["etincelle"])]
    out = [(lab, strip([f for c in clips for f in frames_of(img, meta, FW, FH, c)])) for lab, clips in names]
    out.append(("Ses aiguilles géantes qui balaient l'arène (minute, heure ; en alerte)",
                np.concatenate([f for c in ("minute", "minute_alerte", "heure", "heure_alerte") for f in frames_of(himg, hmeta, AW, AH, c)], axis=0)))
    return out


def outputs():
    return boss_outputs(NAME, draw, CLIPS, PARTS, ALIASES, [("%s_fx" % NAME, fx_frames(), FW, FH, [FW // 2, FH // 2]),
                                                            ("%s_aiguilles" % NAME, hands_frames(), AW, AH, [12, AH // 2])])


PICKS = [("Repos", idle()[0]), ("Marche", move()[1]), ("Lance ramenée", estoc_tele()[3]), ("Estoc", estoc()[1]), ("Balayage : elle arme", balayage_tele()[3]),
         ("Balayage", balayage()[3]), ("L'heure : épée levée", heure_tele()[3]), ("Son chiffre flamboie", heure()[0]), ("Midi approche", midi_tele()[2]),
         ("Midi : les aiguilles jointes", midi()[1]), ("Touché", hurt()[0]), ("Rugissement de phase", roar()[3]), ("Mort", death()[5])]


def do_review(path):
    return review(path, "LA SENTINELLE — gardienne du Cadran Central (raid « L'Horloger »), aperçu ×3",
                  "Une grande chevalière de porcelaine blanche et d'or au visage de cadran (émail blanc cerclé d'or, ses douze marques, deux "
                  "petites aiguilles qui disent l'heure, deux points de lumière à dix heures et deux heures pour yeux), épaulières en lunettes "
                  "de montre, cape bleu nuit. Ses armes sont les deux aiguilles d'une horloge géante : la grande aiguille, une lance d'or à "
                  "fleuron, et la petite, une large épée à pointe en pique. Chaque heure annonce son attaque par son chiffre sur son visage ; "
                  "à midi, ses deux aiguilles se rejoignent. Phase 1 : entière, il est dix heures dix. Phase 2 : porcelaine fêlée, verre étoilé, "
                  "ses aiguilles tournent à l'envers, un grand balancier spirale tourne dans son dos. Phase 3 : armure éclatée sur des "
                  "engrenages d'or, midi sur son visage, une couronne de rayons, ses deux armes jointes en une grande lame.", PHASES, PICKS, draw,
                  fx_strips())


if __name__ == "__main__":
    from boss_o_kit import main
    main(sys.argv, outputs, do_review, NAME, "boss_o_sentinelle.py")
