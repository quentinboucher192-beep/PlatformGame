"""LE BIBLIOTHÉCAIRE, le gardien des Archives Figées (gigaboss du raid de clan « L'Horloger », docs/HORLOGER.md « Les
gigaboss de l'Horloger »), drawn before its fight is coded (no data/enemies yet: nothing of it shows in the game).

A tall archivist of silver and brass in a long frock coat of slate-grey cloth falling to the ground in deep folds (its hem
cut into tabs like the edges of pages, bookmarks hanging from it, its feet like a lectern's claws peeking out), open on a
chest of book spines; a high collar of book covers fanned round its neck, and for a head a lantern on a long neck: a
pointed brass roof, a glass in which a pale flame burns, one great round lens framed in brass for its eye.  From its sides come
six thin jointed arms of brass, each holding its own tool, each its own attack (and each can be broken):
  * the quill (its nib a spear: it stabs),             * the open book (it throws its pages, blades of paper),
  * the paper knife (a long blade: it cuts),           * the seal (a stamp of brass: it pounds the ground),
  * the magnifying glass (it focuses a beam of light), * the pocket watch on its chain (it stops time).
Three-quarter view facing right (the game flips it).  The light of the game: top left.

Three phase sheets, its silhouette changing with its health:
  * 1 « Le catalogue »  sprites/enemies/bibliothecaire.png     neat: its coat of pages folded, its lantern whole;
  * 2 « Les feuillets »  sprites/enemies/bibliothecaire_p2.png  its chest opened like a book: two covers spread from its
    back like wings, a fan of pages behind them;
  * 3 « L'index »        sprites/enemies/bibliothecaire_p3.png  its lantern's glass shattered (its flame a white blaze),
    its roof askew, its coat's bottom torn: it floats on a whirl of pages.
Clips: idle 6, walk 6 (= move), plume_tele 4 / plume 4 (the quill drawn back, then stabbing; = telegraph / attack),
pages_tele 4 / pages 4 (the book opened before it: its pages fly as blades — while time is frozen they hang in the air,
steps up to its head; = summon), tampon_tele 4 / tampon 4 (the seal raised, then stamped on the ground), coupe_tele 4 /
coupe 4 (the paper knife swept across), rayon_tele 4 / rayon 4 (its magnifying glass aimed: a beam), fige_tele 4 / fige 4
(the pocket watch held up, its other hands spread: time stops; = telegraph_special / special), hurt 2, roar 6, death 10.

Also the sheet of its attacks (bibliothecaire_fx, 64x64 frames, pivot at the centre): a page-blade (spinning, then held in
the frozen air, a step to stand on), the seal's mark on the ground, a splash of ink, the beam's spot of light, the ring of
frozen time (the colours drained) and the pieces of a broken arm.  And its starting hit parts
(assets/hitparts/bibliothecaire*.json: tête, torse, jambes, pages and its six arms: bras plume, bras livre, bras coupe-papier,
bras tampon, bras loupe, bras montre).

    python3 tools/assetgen/characters/boss_o_bibliothecaire.py [--check | --review out.png]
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
from boss_o_kit import (DESIGN_GY, TAU, Pose, Rig, boss_outputs, dot, ease, fade, flash, folds, frames_of, ghost, glow, ik, label_frame, lp, mat,  # noqa: E402
                        pack, polar, review, smooth, sparks, strip, trim, wave)

NAME = "bibliothecaire"
GY = DESIGN_GY
SEED = 85101
SCALE = 1.1
ARMS = ["bras plume", "bras livre", "bras coupe-papier", "bras tampon", "bras loupe", "bras montre"]
PARTS = ["torse", "tête", "jambes", "pages"] + ARMS
PHASES = ["Le catalogue", "Les feuillets", "L'index"]

SILVER = mat("bb_silver", ["#f4f6fa", "#c8ccd6", "#9aa0ae", "#6c7282", "#4a4e5c", "#2e303c"])
COAT = mat("bb_coat", ["#b4bac8", "#868ea2", "#606880", "#444a60", "#2e3246", "#1c1e2c"])
COAT_DK = mat("bb_coat_dk", ["#868ea2", "#646c84", "#4a5068", "#343a50", "#22263a", "#141624"])
SILVER_DK = mat("bb_silver_dk", ["#9aa0ae", "#727888", "#525666", "#383c4a", "#24262e"])
PAPER = mat("bb_paper", ["#ffffff", "#eceef4", "#c8ccd8", "#9ea4b4", "#727888", "#4c5060"])
BRASS = mat("bb_brass", ["#fff2c0", "#e9c672", "#c29440", "#8a6230", "#54401e"])
BRASS_DK = mat("bb_brass_dk", ["#c29440", "#8a6230", "#5e4a24", "#383018"])
COVER = mat("bb_cover", ["#b05a72", "#843a52", "#5a2236", "#3a1422", "#220a14"])
SPINES = [mat("bb_spine%d" % k, r) for k, r in enumerate((["#6a7ab8", "#4a5690", "#323a66", "#20243e"], ["#b05a72", "#843a52", "#5a2236", "#3a1422"],
                                                          ["#5a9a8a", "#3e7266", "#284e46", "#18302a"]))]
INK = mat("bb_ink", ["#4a4e74", "#2e3050", "#1a1c30", "#0e0f1c"])
INK_DK = mat("bb_ink_dk", ["#2e3050", "#1a1c30", "#0e0f1c", "#08080e"])
GLASS = mat("bb_glass", ["#ffffff", "#e8eef8", "#c4cee0", "#98a4bc"])
FLAME = [mat("bb_flame%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#ffffff", "#f4f8ff", "#d8e2f6", "#a8b6d8"],
    ["#ffffff", "#fff8e8", "#ffe6b0", "#e8c07a"],
    ["#ffffff", "#ffffff", "#e8f0ff", "#c4d2f0"]))]
GLASS_LIT = [mat("bb_glass_lit%d" % k, r, emissive=True) for k, r in enumerate((
    ["#fffdf4", "#fff4d8", "#f4e2b8", "#d8c08e"],
    ["#fffaf0", "#ffecc8", "#f8d8a0", "#e0b878"],
    ["#ffffff", "#f4f8ff", "#dfe6f6", "#b4bcd4"]))]
GHOST = [C("#e6eaf2", 70), C("#ffe6b0", 70), C("#ffffff", 90)]
GLOW = [C("#e6eaf2"), C("#ffe6b0"), C("#ffffff")]


# ============================================================================ the skeleton
class Body:
    """Its joints for a pose: its hips on thin legs, its cinched waist, its padded shoulders (its two main arms, in the
    sleeves of its coat), the four arms of brass that come out of its back in two pairs (an upper pair from its shoulder
    blades, a lower pair from the small of its back), its lantern, its hands (targets) and its feet."""

    def __init__(self, p, phase):
        cr = p.get("crouch", 0.0)
        lean = p.get("lean", 0.0)
        bx, by = 104.0 + p.dx, p.dy
        self.float_ = phase == 2
        self.lean = lean
        lift = 8.0 if self.float_ else 0.0
        oy = 10 * cr - lift + by
        ox = 26 * lean
        self.waist = (bx + 2 + ox * 0.5, 124.0 + oy)
        self.hip = (bx + 1 + ox * 0.3, 140.0 + oy)
        self.sh_l = (bx - 22 + ox, 76.0 + oy + 6 * abs(lean))
        self.sh_r = (bx + 22 + ox, 74.0 + oy + 6 * abs(lean))
        self.neck = (bx + 4 + ox * 1.1, 66.0 + oy)
        self.head = (bx + 8 + ox * 1.3 + p.get("hx", 0.0), 36.0 + oy + p.get("hy", 0.0))
        self.roots = [self.sh_l, self.sh_r, (bx - 12 + ox, 84.0 + oy), (bx + 12 + ox, 82.0 + oy), (bx - 10 + ox * 0.6, 112.0 + oy),
                      (bx + 10 + ox * 0.6, 110.0 + oy)]
        rest = [(68, 134), (140, 118), (58, 40), (158, 34), (56, 152), (158, 150)]
        self.hands = [p.get("h%d" % i, (rest[i][0] + p.dx + 20 * lean, rest[i][1] + oy)) for i in range(6)]
        lens = [(30, 34), (30, 34), (30, 32), (30, 32), (26, 28), (26, 28)]
        bends = [1.0, -1.0, 1.0, -1.0, -1.0, 1.0]
        self.elbows = [ik(self.roots[i], self.hands[i], lens[i][0], lens[i][1], bend=p.get("b%d" % i, bends[i])) for i in range(6)]
        self.feet = [(bx - 12 + p.get("fl", 0.0), GY - 3 - p.get("ll", 0.0)), (bx + 18 + p.get("fr", 0.0), GY - 3 - p.get("lr", 0.0))]
        self.knees = [ik((bx - 8, self.hip[1]), self.feet[0], 34, 36, bend=1.0), ik((bx + 10, self.hip[1]), self.feet[1], 34, 36, bend=1.0)]


# ============================================================================ its parts
# The tool of each arm: its two main arms (the sleeves of its coat) hold the book (near) and the quill (far); its four
# arms of brass: the seal and the magnifying glass (the upper pair), the watch and the paper knife (the lower pair).
TOOLS = ["livre", "plume", "tampon", "loupe", "montre", "coupe-papier"]


def tool(cv, kind, hand, ang, p, phase):
    """A tool in a hand at `hand`, pointing along `ang`."""
    n = ang + math.pi / 2
    if kind == "plume":  # a long quill: its brass nib a spear, its feather of paper
        tip = polar(hand, ang, 46)
        cv.vol(cv.m_cap(polar(hand, ang, -16), tip, 1.6, 1.0), BRASS_DK, depth=1, line=1)
        vane = [polar(polar(hand, ang, -18), n, 2), polar(polar(hand, ang, -4), n, 9), polar(polar(hand, ang, 18), n, 6), polar(hand, ang, 24),
                polar(polar(hand, ang, 8), n, -4), polar(polar(hand, ang, -12), n, -3)]
        cv.vol(cv.m_poly(smooth(vane, 1)), PAPER, depth=3, line=1, form=0.5)
        nib = [polar(polar(tip, ang, -14), n, 3.2), tip, polar(polar(tip, ang, -14), n, -3.2)]
        cv.facet(nib, BRASS, line=1)
        cv.tlines([polar(tip, ang, -12), polar(tip, ang, -4)], INK, 0.2)
    elif kind == "livre":  # an open book, its covers burgundy, its pages fanning
        c = polar(hand, ang, 12)
        o = p.get("bookopen", 0.3)
        for s in (-1, 1):
            a2 = ang + s * (0.25 + 0.9 * o)
            cover = [c, polar(c, a2, 22), polar(polar(c, a2, 22), a2 + s * math.pi / 2, 16), polar(c, a2 + s * math.pi / 2, 16)]
            cv.vol(cv.m_poly(cover), COVER, depth=2, line=1, form=0.5)
            pg = [polar(c, a2 - s * 0.05, 1), polar(polar(c, a2, 20), a2 + s * math.pi / 2, 1), polar(polar(polar(c, a2, 20), a2 + s * math.pi / 2, 14), a2, -1),
                  polar(c, a2 + s * math.pi / 2, 14)]
            cv.vol(cv.m_poly(pg), PAPER, depth=2, line=1, form=0.5, bias=0.05)
    elif kind == "coupe-papier":  # a long thin blade of silver, a brass guard
        tip = polar(hand, ang, 54)
        cv.vol(cv.m_cap(polar(hand, ang, -8), hand, 2.0), BRASS_DK, depth=1, line=1)
        cv.vol(cv.m_cap(polar(polar(hand, ang, 3), n, -6), polar(polar(hand, ang, 3), n, 6), 1.8), BRASS, depth=1, line=1)
        blade = [polar(polar(hand, ang, 4), n, 3.6), polar(polar(tip, ang, -10), n, 2.8), tip, polar(polar(tip, ang, -10), n, -1.6),
                 polar(polar(hand, ang, 4), n, -2.6)]
        cv.facet(blade, SILVER, line=1, split=(polar(hand, ang, 4), tip))
    elif kind == "tampon":  # a seal: a handle, a heavy brass head, its face engraved
        head = polar(hand, ang, 18)
        cv.vol(cv.m_cap(polar(hand, ang, -6), head, 2.6, 2.2), COVER, depth=1, line=1)
        cv.vol(cv.m_ell(polar(hand, ang, -7), 4.5, 4.5), COVER, depth=2, line=1)
        foot = [polar(polar(head, ang, 0), n, 9), polar(polar(head, ang, 10), n, 11), polar(polar(head, ang, 10), n, -11), polar(polar(head, ang, 0), n, -9)]
        cv.vol(cv.m_poly(foot), BRASS, depth=3, line=1, form=0.5)
        cv.tlines([polar(polar(head, ang, 10), n, 8), polar(polar(head, ang, 10), n, -8)], BRASS_DK, 0.1)
    elif kind == "loupe":  # a magnifying glass: a brass ring, its glass shining
        c = polar(hand, ang, 20)
        cv.vol(cv.m_cap(hand, polar(hand, ang, 9), 2.2), COVER, depth=1, line=1)
        cv.vol(cv.m_ell(c, 11, 11) & ~cv.m_ell(c, 8, 8), BRASS, depth=2, line=1, form=0.5)
        cv.vol(cv.m_ell(c, 8, 8), GLASS, depth=3, line=False, form=0.5)
        cv.tlines([polar(c, -2.4, 5), polar(c, -2.0, 6)], GLASS, 1.0)
        if p.get("beam", 0.0) > 0:
            cv.vol(cv.m_ell(c, 5, 5), FLAME[phase], depth=1, line=False, flat=0.9)
    elif kind == "montre":  # a pocket watch hanging from its chain
        sw = p.get("watch", 0.0)
        c = polar(hand, math.pi / 2 + sw, 18)
        for k in range(5):
            cv.vol(cv.m_ell(lp(hand, c, (k + 0.5) / 5.5), 1.4, 1.4), BRASS, depth=1, line=1)
        cv.vol(cv.m_ell(c, 9, 9), BRASS, depth=2, line=1, form=0.5)
        cv.vol(cv.m_ell(c, 6.5, 6.5), PAPER, depth=2, line=1, bias=0.1)
        cv.vol(cv.m_ell(polar(c, -math.pi / 2, 9.5), 2, 1.6), BRASS, depth=1, line=1)
        t = p.get("tick", 0.0)
        cv.tlines([c, polar(c, -math.pi / 2 + t, 5)], INK, 0.2)
        cv.tlines([c, polar(c, 0.6 + t * 0.1, 3.5)], INK, 0.2)


def brass_hand(cv, ha, ang, mt, tag, bias=0.0):
    """A hand of worked brass: a palm, a thumb, three fingers curled round what it holds."""
    n = ang + math.pi / 2
    cv.vol(cv.m_ell(polar(ha, ang, -2), 5.2, 4.4, ang), mt, depth=2, tag=tag, line=1, bias=bias)
    for f in range(3):
        base = polar(polar(ha, ang, 2), n, (f - 1) * 2.8)
        cv.vol(cv.m_chain([base, polar(base, ang, 4), polar(polar(base, ang, 5), n, -3)], [1.7, 1.5, 1.2]), mt, depth=1, tag=tag, line=1, bias=bias + 0.05)
    cv.vol(cv.m_cap(polar(polar(ha, ang, -2), n, 4), polar(polar(ha, ang, 3), n, 5), 1.6, 1.3), mt, depth=1, tag=tag, line=1, bias=bias + 0.08)


def main_arm(cv, b, i, p, phase):
    """A main arm in the sleeve of its coat: a full sleeve that bends at the elbow (folds at the crook), a cuff of white
    pages, a hand of brass."""
    sh, el, ha = b.roots[i], b.elbows[i], b.hands[i]
    near = i == 0
    cv.tag = ARMS[["plume", "livre", "coupe-papier", "tampon", "loupe", "montre"].index(TOOLS[i])]
    ang = p.get("a%d" % i, math.atan2(ha[1] - el[1], ha[0] - el[0]))
    wrist = polar(ha, ang, -7)
    m = cv.m_cap(sh, el, 10, 8.5) | cv.m_cap(el, polar(wrist, ang, -2), 8.5, 9)
    folds(cv, m, COAT if near else COAT_DK, 1.0, 1.6, tag=cv.tag, depth_=0.5)
    a1 = math.atan2(el[1] - sh[1], el[0] - sh[0])
    cv.tlines([polar(el, a1 + 2.4, 6), el, polar(el, ang - 2.4, 6)], COAT, 0.1)  # the folds at its crook
    cuff = cv.m_cap(polar(wrist, ang, -2), polar(wrist, ang, 2), 10.5)
    cv.vol(cuff, PAPER, depth=2, tag=cv.tag, line=1, form=0.5, bias=0.0 if near else -0.1)
    for k in range(5):
        q = polar(polar(wrist, ang, 2), ang + math.pi / 2, (k - 2) * 4)
        cv.vol(cv.m_ell(polar(q, ang, 2), 2.2, 2.2), PAPER, depth=1, tag=cv.tag, line=1, bias=-0.05 if near else -0.15)
    brass_hand(cv, ha, ang, BRASS if near else BRASS_DK, cv.tag)
    tool(cv, TOOLS[i], ha, ang, p, phase)


def back_arm(cv, b, i, p, phase):
    """An arm of worked brass from its back (like the arms of an articulated lectern): a shoulder joint in a socket, an
    upper arm, a curved forearm swelling then narrowing to a wrist (rivets, a seam), a hand holding its tool."""
    rt, el, ha = b.roots[i], b.elbows[i], b.hands[i]
    cv.tag = ARMS[["plume", "livre", "coupe-papier", "tampon", "loupe", "montre"].index(TOOLS[i])]
    mt = BRASS_DK if i % 2 == 0 else BRASS
    bias = -0.06 if i >= 4 else 0.0
    ang = p.get("a%d" % i, math.atan2(ha[1] - el[1], ha[0] - el[0]))
    wrist = polar(ha, ang, -6)
    cv.vol(cv.m_cap(rt, el, 6.5, 5.5), mt, depth=3, tag=cv.tag, form=0.5, bias=bias)
    mid = lp(el, wrist, 0.45)
    n = ang + math.pi / 2
    fore = cv.m_poly(smooth([polar(el, n, 5.5), polar(mid, n, 8.0), polar(wrist, n, 4.0), polar(wrist, n, -4.0), polar(mid, n, -6.5), polar(el, n, -5.5)], 2))
    cv.vol(fore, mt, depth=3, tag=cv.tag, form=0.5, bias=bias)
    cv.tlines([polar(polar(el, ang, 4), n, 1), polar(polar(wrist, ang, -3), n, 1)], mt, 0.3)  # its seam
    cv.vol(cv.m_ell(el, 5.5, 5.5), SILVER_DK, depth=2, tag=cv.tag, line=1, bias=bias)
    cv.vol(cv.m_ell(el, 2.2, 2.2), mt, depth=1, tag=cv.tag, line=1)
    cv.vol(cv.m_cap(polar(wrist, ang, -1), polar(wrist, ang, 1.5), 4.2), SILVER_DK, depth=1, tag=cv.tag, line=1, bias=bias)
    brass_hand(cv, ha, ang, mt, cv.tag, bias)
    tool(cv, TOOLS[i], ha, ang, p, phase)


def legs(cv, b, phase):
    """Thin legs in dark trousers between the tails of its coat, buckled shoes (none at its last phase: it floats on a
    whirl of pages)."""
    if b.float_:
        cv.tag = "pages"
        for k in range(4):
            y = b.hip[1] + 30 + k * 9
            cv.vol(cv.m_ell((b.hip[0] + 3 * k - 4, y), 30 - 6 * k, 4.5), PAPER, depth=2, tag="pages", line=1, bias=-0.05 * k)
        return
    cv.tag = "jambes"
    for k, side in ((0, -1), (1, 1)):
        hip = (b.hip[0] + (-8 if side < 0 else 10), b.hip[1])
        knee, foot = b.knees[k], b.feet[k]
        cv.vol(cv.m_cap(hip, knee, 6.5, 5.5) | cv.m_cap(knee, foot, 5.5, 4.5), INK if side > 0 else INK_DK, depth=3, tag="jambes", form=0.5)
        fx, fy = foot
        shoe = [(fx - 7, GY), (fx - 5, fy - 4), (fx + 6, fy - 4), (fx + 14, GY - 1), (fx + 12, GY)]
        cv.vol(cv.m_poly(shoe), INK, depth=2, tag="jambes", line=1, bias=0.1)
        cv.vol(cv.m_ell((fx + 3, fy - 3), 3, 2), BRASS, depth=1, tag="jambes", line=1)


def coat_tails(cv, b, p, phase):
    """The tails of its coat behind its legs: two long panels parting, hems cut like the edges of pages that ripple."""
    w = b.waist
    trail = p.get("trail", 0.0)
    flut = p.get("flutter", 0.0)
    cv.tag = "torse"
    for k, (dx, L, spread) in enumerate(((-8, 62, -0.3), (4, 56, -0.1))):
        root = (w[0] + dx - 4, w[1] + 2)
        a = math.pi / 2 + 0.12 - spread * 0.5 + 0.35 * trail + 0.05 * math.sin(flut + k)
        tip = polar(root, a + 0.15, L)
        n = a + math.pi / 2
        pts = [polar(root, n, -10), polar(root, n, 8), polar(polar(root, a, L * 0.6), n, 12 + 3 * k), polar(tip, n, 11), polar(tip, n, -9),
               polar(polar(root, a, L * 0.5), n, -12)]
        m = cv.m_poly(smooth(pts, 2))
        theta = folds(cv, m, COAT_DK if k == 0 else COAT, 1.5, 3.5, sway=0.5 * math.sin(flut + k), tag="torse", depth_=0.8)
        page_hem(cv, m, theta, tip, phase)


def page_hem(cv, m, theta, tip, phase):
    """The hem of a panel: cut in tabs like the edges of pages (rippling with its folds), lined with white."""
    rows = np.nonzero(m.any(1))[0]
    if len(rows) == 0:
        return
    bottom = rows.max()
    edge = m & (cv.py > bottom - 10)
    tab = 0.5 + 0.5 * np.sin(theta * 1.0)
    cut = edge & ((cv.py - (bottom - 10)) > 5 + 4 * tab)
    if phase == 2:
        cut |= edge & ((((np.floor(cv.px / 4) * 5 + np.floor(cv.py / 5) * 3) % 4) == 0))
    cv.erase(cut)
    lining = m & ~cut & (cv.py > bottom - 8)
    cv.vol(lining & (cv.mat >= 0), PAPER, depth=1, tag="pages", decal=True, flat=0.45)


def coat(cv, b, p, phase):
    """Its frock coat: padded shoulders, a cinched waist (a belt of brass), its front panels parting over its legs (their
    hems cut like pages), lively folds; open on a chest of book spines."""
    sl, sr, w, hp = b.sh_l, b.sh_r, b.waist, b.hip
    flut = p.get("flutter", 0.0)
    cv.tag = "torse"
    body = [(sl[0] - 8, sl[1] - 2), (sl[0] + 4, sl[1] - 8), (sr[0] - 4, sr[1] - 8), (sr[0] + 8, sr[1] - 1), (sr[0] + 4, sr[1] + 16), (w[0] + 18, w[1] - 4),
            (w[0] + 20, w[1] + 6), (w[0] - 18, w[1] + 6), (w[0] - 17, w[1] - 4), (sl[0] - 4, sl[1] + 16)]
    m = cv.m_poly(smooth(body, 2))
    folds(cv, m, COAT, 1.5, 3.0, tag="torse", depth_=0.6)
    # The front panels over its hips, parting (each a flared skirt), hems of pages.
    for k, (x0, x1, L) in enumerate(((w[0] - 18, w[0] - 2, 44), (w[0] + 2, w[0] + 20, 38))):
        sgn = -1 if k == 0 else 1
        pts = [(x0, w[1] + 2), (x1, w[1] + 2), (x1 + sgn * 6 + 4 * math.sin(flut + k), w[1] + L), (x0 + sgn * 10 + 4 * math.sin(flut + k + 1), w[1] + L + 4)]
        pm = cv.m_poly(smooth(pts, 1))
        theta = folds(cv, pm, COAT if k else COAT_DK, 1.0, 2.5, sway=0.4 * math.sin(flut + k), tag="torse", depth_=0.7)
        page_hem(cv, pm, theta, None, phase)
    # The chest of book spines between its lapels.
    top = (b.neck[0] - 2, sl[1] - 4)
    opening = [(top[0] - 8, top[1] + 2), (top[0] + 10, top[1] + 2), (w[0] + 8, w[1] - 4), (w[0] - 4, w[1] - 4)]
    om = cv.m_poly(opening)
    cv.vol(om, INK, depth=2, tag="torse", line=1)
    for k in range(5):
        q0_ = lp((top[0] - 7, top[1] + 4), (w[0] - 3, w[1] - 10), k / 5.0)
        q1_ = lp((top[0] + 9, top[1] + 4), (w[0] + 7, w[1] - 10), k / 5.0)
        sp = [q0_, q1_, (q1_[0], q1_[1] + 8), (q0_[0], q0_[1] + 8)]
        cv.vol(cv.m_poly(sp) & om, SPINES[k % 3], depth=2, tag="torse", line=1)
        cv.tlines([(q0_[0] + 1, q0_[1] + 3), (q1_[0] - 1, q1_[1] + 3)], BRASS, 0.8)
    for s_, (a0, a1) in enumerate((((top[0] - 9, top[1] + 1), (w[0] - 5, w[1] - 4)), ((top[0] + 11, top[1] + 1), (w[0] + 9, w[1] - 4)))):
        cv.vol(cv.m_cap(a0, a1, 2.6), SILVER, depth=1, tag="torse", line=1, bias=-0.06 * s_)  # its lapels
    cv.vol(cv.m_cap((w[0] - 19, w[1]), (w[0] + 20, w[1] - 1), 3.2), BRASS_DK, depth=2, tag="torse", line=1)  # its belt
    cv.vol(cv.m_ell((w[0] + 2, w[1]), 5, 4.4), BRASS, depth=2, tag="torse", line=1)
    for q in (sl, sr):  # its padded shoulders, a seam of silver
        cv.tlines([(q[0] - 8, q[1] - 3), (q[0], q[1] - 7), (q[0] + 8, q[1] - 3)], SILVER, 0.6)


def wings(cv, b, p, phase):
    """Its second phase on: the covers of its chest spread from its back like wings, a fan of pages behind them."""
    if phase < 1:
        return
    cv.tag = "pages"
    flut = p.get("flutter", 0.0)
    base = (b.neck[0] - 12, b.sh_l[1] + 6)
    for k in range(9):
        a = -math.pi / 2 - 0.7 - k * 0.2 + 0.05 * math.sin(flut + k)
        tip = polar(base, a, 82 - abs(k - 4) * 5)
        n = a + math.pi / 2
        pg = [polar(base, n, 3), polar(tip, n, 8), polar(polar(tip, a, 3), n, -6), polar(base, n, -3)]
        cv.vol(cv.m_poly(pg), PAPER, depth=2, tag="pages", line=1, form=0.5, bias=-0.04 * (k % 2))
    for s in (0, 1):
        a = -math.pi / 2 - 0.35 - s * 1.15
        tip = polar(base, a, 72)
        n = a + math.pi / 2
        cover = [polar(base, n, 4), polar(tip, n, 17), polar(polar(tip, a, 5), n, -14), polar(base, n, -7)]
        cv.vol(cv.m_poly(cover), COVER, depth=3, tag="torse", line=1, form=0.5)
        cv.tlines([polar(polar(base, a, 10), n, 1), polar(polar(tip, a, -3), n, 5)], BRASS, 0.8)


def collar(cv, b, phase):
    """A high collar of book covers fanned round the back of its neck."""
    c = (b.neck[0] - 2, b.neck[1] + 8)
    cv.tag = "torse"
    for k in range(5):
        a = -math.pi / 2 - 1.15 + k * 0.45
        tip = polar(c, a, 30 - abs(k - 2) * 3)
        n = a + math.pi / 2
        cv.vol(cv.m_poly([polar(c, n, 6), polar(tip, n, 7), polar(tip, n, -7), polar(c, n, -6)]), COVER, depth=2, tag="torse", line=1, form=0.5,
               bias=-0.05 * (k % 2))
        cv.tlines([polar(polar(c, a, 8), n, 0), polar(polar(tip, a, -3), n, 0)], BRASS, 0.7)


def lantern(cv, b, p, phase):
    """Its head, the focus of it: a big lantern on its neck, a pointed brass roof with a finial, its glass glowing warm
    with the pale flame inside, and on its front one great lens lit by the flame (its eye); at its last phase the glass
    shattered, the flame a white blaze, the roof knocked askew."""
    h = b.head
    cv.tag = "tête"
    cv.vol(cv.m_cap(b.neck, (h[0] - 1, h[1] + 22), 4.5, 3.6), BRASS_DK, depth=1, tag="tête", line=1)
    fl = FLAME[phase]
    base = [(h[0] - 19, h[1] + 20), (h[0] + 19, h[1] + 20), (h[0] + 15, h[1] + 28), (h[0] - 15, h[1] + 28)]
    cv.vol(cv.m_poly(base), BRASS, depth=3, tag="tête", line=1, form=0.5)
    if phase < 2:
        case = [(h[0] - 17, h[1] + 20), (h[0] - 18, h[1] - 14), (h[0] + 18, h[1] - 14), (h[0] + 17, h[1] + 20)]
        cv.vol(cv.m_poly(case), GLASS_LIT[phase], depth=4, tag="tête", form=0.5, line=1)
        cv.vol(cv.m_ell((h[0] - 4, h[1] + 4), 7, 11), fl, depth=3, tag="tête", line=False, form=0.0, bias=0.1)
        cv.vol(cv.m_ell((h[0] - 4, h[1] + 6), 3, 5), fl, depth=1, tag="tête", line=False, flat=1.0)
        for x in (h[0] - 17, h[0] + 17):
            cv.vol(cv.m_cap((x, h[1] - 14), (x, h[1] + 20), 2.0), BRASS_DK, depth=1, tag="tête", line=1)
        cv.tlines([(h[0] - 12, h[1] - 10), (h[0] - 12, h[1] + 14)], fl, 1.0)
    else:
        for k, (x0, top) in enumerate(((h[0] - 17, h[1] - 6), (h[0] + 17, h[1] + 4))):
            shard = [(x0 - 1, h[1] + 20), (x0, top), (x0 + (6 if k == 0 else -6), top + 8), (x0 + (5 if k == 0 else -5), h[1] + 20)]
            cv.vol(cv.m_poly(shard), GLASS, depth=1, tag="tête", line=1)
        blaze = cv.m_chain([(h[0], h[1] + 20), (h[0] - 5, h[1] + 4), (h[0] + 4, h[1] - 12), (h[0] - 4, h[1] - 32)], [12, 9, 6, 0.8])
        cv.vol(blaze, fl, depth=5, tag="tête", line=False, form=0.0, bias=0.05)
    tilt = 1.0 if phase == 2 else 0.0
    rc = (h[0], h[1] - 14)
    roof = [(rc[0] - 24, rc[1] + 3 * tilt), (rc[0] + 7 * tilt, rc[1] - 24), (rc[0] + 24, rc[1] - 3 * tilt)]
    cv.facet(roof, BRASS, tag="tête", line=1)
    cv.vol(cv.m_cap((roof[0][0] + 2, roof[0][1] - 1), (roof[2][0] - 2, roof[2][1] - 1), 2.0), BRASS_DK, depth=1, tag="tête", line=1)
    cv.vol(cv.m_ell((roof[1][0], roof[1][1] - 4), 3.6, 3.6), BRASS, depth=1, tag="tête", line=1)
    eye = (h[0] + 13, h[1] + 3)
    cv.vol(cv.m_ell(eye, 12, 12) & ~cv.m_ell(eye, 9, 9), BRASS, depth=2, tag="tête", line=1, form=0.5)
    cv.vol(cv.m_ell(eye, 9, 9), fl, depth=3, tag="tête", line=False, form=0.3, bias=-0.1 + 0.35 * p.get("look", 0.0))
    cv.vol(cv.m_ell((eye[0] + 1, eye[1]), 3.6, 3.6), fl, depth=1, tag="tête", line=False, flat=1.0)
    cv.tlines([(eye[0] - 5, eye[1] - 6), (eye[0] - 1, eye[1] - 7)], fl, 1.0)


# ============================================================================ a frame
def draw(p, phase):
    b = Body(p, phase)
    cv = Rig.design(PARTS, SCALE)
    wings(cv, b, p, phase)
    for i in (2, 4, 3, 5):  # the four arms of brass from its back, behind it
        back_arm(cv, b, i, p, phase)
    main_arm(cv, b, 1, p, phase)  # its far arm (the quill)
    coat_tails(cv, b, p, phase)
    legs(cv, b, phase)
    coat(cv, b, p, phase)
    collar(cv, b, phase)
    lantern(cv, b, p, phase)
    main_arm(cv, b, 0, p, phase)  # its near arm (the book)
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
        img = glow(img, emis, GLOW[phase], radius=4, alpha=140, inner=0.8)
    rng = np.random.RandomState(SEED + p.seed * 7 + phase)
    if p.fade < 0.5:  # dust motes that do not fall (it is all frozen between two seconds)
        for _ in range(5 + 2 * phase):
            q = cv.T((b.waist[0] + rng.uniform(-80, 80), rng.uniform(b.head[1], GY)))
            dot(img, q[0], q[1], 0, C("#e6eaf2", 200))
    if p.get("beam", 0.0) > 0:
        c = cv.T(polar(b.hands[3], p.get("a3", 0.6), 20))
        for d in range(4, int(80 * p.get("beam"))):
            for w in (-1, 0, 1):
                y = c[1] + d * 0.55 + w
                if y < K_GY:
                    dot(img, c[0] + d, y, 0, C("#fff8e8") if w == 0 else C("#ffe6b0", 160))
    if p.get("freeze", 0.0) > 0:  # time stops: its colours drain, a ring of grey round it
        k = p.get("freeze")
        a = img[:, :, 3] > 0
        g = img[a, :3].astype(np.float32).mean(axis=1, keepdims=True)
        img[a, :3] = (img[a, :3].astype(np.float32) * (1 - 0.6 * k) + g * 0.6 * k).astype(np.uint8)
        c = cv.T(b.hands[4])
        for i in range(60):
            t = i / 60 * TAU
            dot(img, c[0] + math.cos(t) * 40 * k, c[1] + math.sin(t) * 26 * k, 0, C("#ffffff", 220))
    if p.burst > 0:
        sparks(img, cv.T(p.get("bc", b.head)), 30 + 40 * p.burst, int(10 + 14 * p.burst), [C("#ffffff"), C("#e6eaf2"), C("#9aa0ae")], SEED + p.seed)
    if p.fade < 0.9:
        img = ghost(img, GHOST[phase], p.seed)
    img = flash(img, p.flash)
    img = fade(img, p.fade, SEED + p.seed)
    return trim(img)


K_GY = 308


# ============================================================================ poses
def P(**k):
    return Pose(**k)


REST = [(68, 134), (140, 118), (58, 40), (158, 34), (56, 152), (158, 150)]


def lerp(a, b, t):
    return a + (b - a) * t


def idle():
    return [P(dy=wave(i / 6, 1.2), flutter=i / 6 * TAU, watch=0.3 * math.sin(i / 6 * TAU), tick=i * 0.5,
              **{"h%d" % j: (REST[j][0] + wave(i / 6 + j * 0.15, 1.5), REST[j][1] + wave(i / 6 + j * 0.2, 1.5)) for j in range(2, 6)}, seed=i) for i in range(6)]


def move():
    out = []
    for i in range(6):
        t = i / 6
        s = math.sin(t * TAU)
        out.append(P(dy=-abs(s) * 2, lean=0.1, fl=12 * s, fr=-12 * s, ll=max(0.0, s) * 8, lr=max(0.0, -s) * 8, trail=1.0, flutter=t * TAU * 2,
                     watch=0.4 * s, tick=i * 0.5, seed=10 + i))
    return out


def plume_tele():
    """It draws its quill back by its shoulder (its far main arm)."""
    return [P(lean=-0.12 * k, h1=lp(REST[1], (138, 66), k), a1=lerp(-0.4, -2.5, k), b1=1.0 if k > 0.5 else -1.0, look=k, flutter=k, seed=20 + i)
            for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def plume():
    return [P(lean=0.3 * k, h1=lp((138, 66), (206, 100), k), a1=lerp(-2.5, 0.3, min(1.0, k * 1.3)), look=1.0, flutter=2 + i, burst=0.5 if i == 1 else 0.0,
              bc=(250, 110), seed=30 + i) for i, k in enumerate((0.5, 1.0, 1.0, 0.7))]


def pages_tele():
    """It raises its book high before its lantern and opens it (its near main arm)."""
    return [P(lean=-0.05 * k, h0=lp(REST[0], (112, 30), k), a0=lerp(0.6, -1.57, k), b0=1.0, bookopen=0.3 + 0.7 * k, look=k, flutter=k * 2, seed=40 + i)
            for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def pages():
    return [P(lean=0.05, h0=(112, 30), a0=-1.57, b0=1.0, bookopen=1.0, look=1.0, flutter=3 + i, burst=0.7 if i == 0 else 0.25, bc=(112, -10),
              seed=50 + i) for i in range(4)]


def tampon_tele():
    """Its seal raised high behind it (upper left arm of brass)."""
    return [P(lean=-0.12 * k, h2=lp(REST[2], (44, 22), k), a2=lerp(1.2, 1.57, k), look=k, flutter=k, seed=60 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def tampon():
    return [P(lean=0.2 * k, crouch=0.3 * k, h2=lp((44, 22), (60, 186), k), a2=1.57, b2=-1.0 if k > 0.5 else 1.0, look=1.0, flutter=2 + i,
              burst=0.8 if i == 1 else 0.0, bc=(60, GY - 4), seed=70 + i) for i, k in enumerate((0.5, 1.0, 1.0, 0.75))]


def coupe_tele():
    """Its paper knife raised behind it (lower right arm of brass), its blade back."""
    return [P(lean=-0.1 * k, h5=lp(REST[5], (190, 70), k), a5=lerp(0.4, -2.4, k), b5=-1.0, look=k, flutter=k, seed=80 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def coupe():
    return [P(lean=0.25 * k, h5=lp((190, 70), (212, 164), k), a5=lerp(-2.4, 0.5, k), b5=-1.0, look=1.0, flutter=2 + i, burst=0.5 if i == 1 else 0.0,
              bc=(250, 170), seed=90 + i) for i, k in enumerate((0.45, 0.9, 1.0, 0.8))]


def rayon_tele():
    """Its magnifying glass (upper right arm of brass) brought before it, aimed at the ground ahead."""
    return [P(lean=0.05 * k, h3=lp(REST[3], (196, 98), k), a3=lerp(-0.6, 0.6, k), look=k, flutter=k, seed=100 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def rayon():
    return [P(lean=0.08, h3=(196, 98), a3=0.6, look=1.0, beam=k, flutter=2 + i, seed=110 + i) for i, k in enumerate((0.5, 1.0, 1.0, 1.0))]


def fige_tele():
    """Its pocket watch held up (lower left arm of brass), its other hands spread."""
    return [P(lean=-0.12 * k, h4=lp(REST[4], (72, 58), k), b4=1.0, h2=lp(REST[2], (24, 60), k), h3=lp(REST[3], (204, 56), k), h5=lp(REST[5], (204, 130), k),
              h1=lp(REST[1], (176, 96), k), look=k, watch=0.5 * (1 - k), tick=k, seed=120 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def fige():
    return [P(lean=-0.12, h4=(72, 58), b4=1.0, h2=(24, 60), h3=(204, 56), h5=(204, 130), h1=(176, 96), look=1.0, watch=0.0, tick=1.0, freeze=k,
              seed=130 + i) for i, k in enumerate((0.4, 0.8, 1.0, 1.0))]


def hurt():
    return [P(dx=-5, lean=-0.18, flash=0.6, flutter=1.0, seed=140), P(dx=-2, lean=-0.08, flash=0.2, flutter=1.5, seed=141)]


def roar():
    out = []
    spread = [(40, 80), (196, 70), (10, 40), (214, 30), (14, 130), (214, 128)]
    for i, k in enumerate((0.2, 0.6, 1.0, 1.0, 0.7, 0.3)):
        out.append(P(lean=-0.2 * k, **{"h%d" % j: lp(REST[j], spread[j], k) for j in range(6)}, look=k, flutter=i, burst=k if i in (2, 3) else 0.0,
                     flash=0.25 if i == 2 else 0.0, seed=150 + i))
    return out


def death():
    out = []
    for i in range(10):
        t = i / 9
        out.append(P(lean=0.3 * ease(t * 1.4), crouch=0.9 * ease(t * 1.2), dy=8 * t, look=1 - t, flutter=i,
                     **{"h%d" % j: (REST[j][0] * (1 - 0.3 * t) + 104 * 0.3 * t, REST[j][1] + 30 * t) for j in range(6)},
                     fade=max(0.0, (t - 0.3) / 0.7), flash=0.4 if i == 1 else 0.0, seed=160 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("walk", move, dict(fps=7, loop=True, events=[(0, "step"), (3, "step")])),
    ("plume_tele", plume_tele, dict(durations=[0.12, 0.14, 0.18, 0.24], loop=False)),
    ("plume", plume, dict(durations=[0.05, 0.12, 0.16, 0.2], loop=False, events=[(1, "impact")])),
    ("pages_tele", pages_tele, dict(durations=[0.12, 0.14, 0.18, 0.24], loop=False)),
    ("pages", pages, dict(fps=8, loop=False, events=[(0, "pages")])),
    ("tampon_tele", tampon_tele, dict(durations=[0.12, 0.14, 0.18, 0.26], loop=False)),
    ("tampon", tampon, dict(durations=[0.05, 0.12, 0.18, 0.2], loop=False, events=[(1, "impact")])),
    ("coupe_tele", coupe_tele, dict(durations=[0.12, 0.14, 0.18, 0.24], loop=False)),
    ("coupe", coupe, dict(durations=[0.04, 0.06, 0.14, 0.2], loop=False, events=[(1, "impact")])),
    ("rayon_tele", rayon_tele, dict(durations=[0.12, 0.14, 0.18, 0.24], loop=False)),
    ("rayon", rayon, dict(fps=10, loop=True)),
    ("fige_tele", fige_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("fige", fige, dict(durations=[0.1, 0.1, 0.2, 0.4], loop=False, events=[(2, "freeze")])),
    ("hurt", hurt, dict(durations=[0.08, 0.14], loop=False)),
    ("roar", roar, dict(durations=[0.12, 0.12, 0.14, 0.2, 0.16, 0.2], loop=False)),
    ("death", death, dict(durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.4], loop=False)),
]
ALIASES = {"move": "walk", "telegraph": "plume_tele", "attack": "plume", "telegraph_special": "fige_tele", "special": "fige", "summon": "pages"}


# ============================================================================ its attacks
FW = FH = 64


def page_blade(k, frozen=False, seed=0):
    """A page-blade: a sheet of paper with a silver edge, spinning (k: its turn); frozen in the air it hangs flat, a
    step to stand on (a grey rim of stopped time round it)."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    c = (FW / 2, FH / 2)
    a = 0.0 if frozen else k * TAU / 2
    w, h = 24, 9 if frozen else 9 * abs(math.cos(k * TAU / 2)) + 3
    pts = [polar(polar(c, a, -w), a + math.pi / 2, -h), polar(polar(c, a, w), a + math.pi / 2, -h), polar(polar(c, a, w), a + math.pi / 2, h),
           polar(polar(c, a, -w), a + math.pi / 2, h)]
    cv.vol(cv.m_poly(pts), PAPER, depth=2, form=0.5)
    cv.tlines([pts[0], pts[1]], SILVER, 1.0)
    for j in range(3):
        y0 = lp(pts[0], pts[3], 0.3 + 0.2 * j)
        y1 = lp(pts[1], pts[2], 0.3 + 0.2 * j)
        cv.tlines([lp(y0, y1, 0.15), lp(y0, y1, 0.85)], PAPER, 0.25)
    img = cv.render(outline=True)
    if frozen:
        for i in range(40):
            t = i / 40 * TAU
            if i % 5 != 0:
                dot(img, c[0] + math.cos(t) * 28, c[1] + math.sin(t) * 13, 0, C("#e6eaf2", 160))
    return img


def seal_mark(k):
    """The mark of its seal on the ground: a ring and a dial stamped in brass light, fading."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH - 12)
    al = int(255 * (1.0 - 0.7 * k))
    for i in range(48):
        t = i / 48 * TAU
        dot(img, c[0] + math.cos(t) * 24 * (0.6 + 0.4 * min(1.0, k * 3)), c[1] + math.sin(t) * 7, 0, C("#ffe6b0", al))
    for i in range(12):
        t = i / 12 * TAU
        dot(img, c[0] + math.cos(t) * 17, c[1] + math.sin(t) * 5, 0, C("#e9c672", al))
    for d in range(10):
        dot(img, c[0] + d * 0.8, c[1] - d * 0.25, 0, C("#fff2c0", al))
    return img


def ink(k, seed=0):
    """A splash of ink where its quill strikes."""
    img = np.zeros((FH, FW, 4), np.uint8)
    rng = np.random.RandomState(SEED + 300 + seed)
    c = (FW / 2, FH / 2)
    for i in range(30):
        a = rng.uniform(0, TAU)
        d = rng.uniform(2, 22) * (0.4 + 0.6 * k)
        dot(img, c[0] + math.cos(a) * d, c[1] + math.sin(a) * d * 0.7 + 8 * k * k, int(rng.randint(0, 3)), [C("#2e3050"), C("#4a4e74"), C("#1a1c30")][i % 3])
    return img


def beam_spot(k):
    """The spot of light its magnifying glass focuses on a player (it tightens and burns)."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH / 2)
    r = 22 * (1 - k) + 4
    for i in range(40):
        t = i / 40 * TAU
        dot(img, c[0] + math.cos(t) * r, c[1] + math.sin(t) * r * 0.5, 0, C("#ffe6b0", 200))
    dot(img, c[0], c[1], int(1 + 3 * k), C("#fff8e8"))
    return img


def freeze_ring(k):
    """The ring of frozen time spreading from its watch (the colours drained inside it)."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH / 2)
    r = 4 + 26 * k
    for i in range(64):
        t = i / 64 * TAU
        dot(img, c[0] + math.cos(t) * r, c[1] + math.sin(t) * r, 0, C("#ffffff", int(240 * (1 - 0.5 * k))))
        if i % 4 == 0:
            dot(img, c[0] + math.cos(t) * (r - 3), c[1] + math.sin(t) * (r - 3), 0, C("#9aa0ae", 200))
    return img


def broken_arm(k, seed=0):
    """The pieces of a broken arm: its rods and its gear falling apart."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    rng = np.random.RandomState(SEED + 500 + seed)
    for j in range(4):
        a = rng.uniform(0, TAU)
        d = 4 + 18 * k
        c = (FW / 2 + math.cos(a) * d, FH / 2 + math.sin(a) * d * 0.6 + 14 * k * k)
        aa = rng.uniform(0, TAU) + k * 3
        if j < 3:
            cv.vol(cv.m_cap(polar(c, aa, -7), polar(c, aa, 7), 2.4), BRASS, depth=1, line=1)
        else:
            cv.vol(cv.m_ell(c, 4.5, 4.5) & ~cv.m_ell(c, 1.5, 1.5), BRASS, depth=1, line=1)
    return cv.render(outline=True)


def fx_frames():
    clips = [("page", [page_blade(i / 6, seed=i) for i in range(6)], dict(fps=14, loop=True)),
             ("page_figee", [page_blade(0.0, frozen=True, seed=i) for i in range(2)], dict(fps=2, loop=True)),
             ("sceau", [seal_mark(k) for k in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)], dict(fps=8, loop=False)),
             ("encre", [ink(k, seed=i) for i, k in enumerate((0.3, 0.6, 0.85, 1.0))], dict(fps=12, loop=False)),
             ("loupe", [beam_spot(k) for k in (0.0, 0.35, 0.7, 1.0)], dict(fps=8, loop=False)),
             ("fige", [freeze_ring(k) for k in (0.1, 0.3, 0.5, 0.7, 0.9, 1.0)], dict(fps=12, loop=False)),
             ("bras_brise", [broken_arm(k, seed=1) for k in (0.0, 0.3, 0.6, 1.0)], dict(fps=10, loop=False))]
    return pack(clips, FW, FH, columns=12)


def fx_strips():
    img, meta = fx_frames()
    names = [("Page-lame : elle tourne ; figée, elle sert de marche", ["page", "page_figee"]),
             ("Marque du sceau au sol", ["sceau"]), ("Éclaboussure d'encre (la plume)", ["encre"]),
             ("Tache de lumière de la loupe", ["loupe"]), ("Le temps se fige (sa montre)", ["fige"]), ("Un bras brisé", ["bras_brise"])]
    return [(lab, strip([f for c in clips for f in frames_of(img, meta, FW, FH, c)])) for lab, clips in names]


def outputs():
    return boss_outputs(NAME, draw, CLIPS, PARTS, ALIASES, [("%s_fx" % NAME, fx_frames(), FW, FH, [FW // 2, FH // 2])])


PICKS = [("Repos", idle()[0]), ("Marche", move()[1]), ("Plume tirée en arrière", plume_tele()[3]), ("Coup de plume", plume()[1]),
         ("Livre levé, ouvert", pages_tele()[3]), ("Pages-lames", pages()[0]), ("Sceau levé", tampon_tele()[3]), ("Coup de sceau", tampon()[1]),
         ("Coupe-papier armé", coupe_tele()[3]), ("Coupe", coupe()[1]), ("Loupe : le rayon", rayon()[1]), ("Il lève sa montre", fige_tele()[3]),
         ("Le temps se fige", fige()[2]),
         ("Touché", hurt()[0]), ("Rugissement de phase", roar()[3]), ("Mort", death()[5])]


def do_review(path):
    return review(path, "LE BIBLIOTHÉCAIRE — gardien des Archives Figées (raid « L'Horloger »), aperçu ×3",
                  "Un grand archiviste d'argent et de laiton : une longue redingote gris ardoise qui tombe en plis profonds (son ourlet "
                  "découpé en onglets comme des tranches de pages, des signets qui pendent), ouverte sur une poitrine de dos de livres, un haut "
                  "col de couvertures en éventail, et pour tête une lanterne (toit de laiton, flamme pâle, une grande lentille : son œil). "
                  "Six bras articulés, chacun son outil et son attaque (et chacun peut être brisé) : la plume, le livre, le sceau, le "
                  "coupe-papier, la loupe, la montre de gousset. Phase 1 : rangé. Phase 2 : sa poitrine s'ouvre comme un livre, deux "
                  "couvertures déployées en ailes, un éventail de pages. Phase 3 : le verre de la lanterne brisé (flamme blanche), le toit "
                  "de travers, le bas de la redingote déchiré : il flotte sur un tourbillon de pages.", PHASES, PICKS, draw, fx_strips())


if __name__ == "__main__":
    from boss_o_kit import main
    main(sys.argv, outputs, do_review, NAME, "boss_o_bibliothecaire.py")
