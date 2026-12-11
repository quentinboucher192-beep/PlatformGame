"""L'INNOMMÉ, the true master of the Échappement: the last fight of the raid « L'Horloger » (docs/HORLOGER.md « La Montée,
l'Horloger et l'Innommé »), shared by every group of the event. Never killed: pushed back behind the watch.

Not a giant monster: a PRESENCE. A tall silhouette of night with no feet, its lower body a trail of shadow that never
quite touches the ground; inside its mantle, a sky of stars (the dark behind the six worlds); no face, an ovoid head
with a slit of white light and a broken halo; in its chest, a dial without numbers whose hands turn backward; long arms
of shadow ending in fingers like clock hands; around it, FRAGMENTS of the six worlds it fed on (a leaf of the Serre, an
ice crystal of the Glacier, hot iron of the Forge, a stone of the Ruines, a page of the Archives, a piece of the Cadran),
each in its world's colour; and around its edges, its SILHOUETTES: copies of itself a moment early or late (it stands
out of time). Its own colours (indigo night, white light, the six worlds' small colours) are none of the six guardians'.
Three-quarter view facing right (the game flips it). The light of the game: top left.

It is REVEALED by phases (three sheets):
  * 1 « L'ombre »        sprites/enemies/innomme.png     veiled: its mantle closed over it, two fragments, its dial a
    faint ring under the mantle, its halo dim;
  * 2 « Les fragments »  sprites/enemies/innomme_p2.png  its mantle open on its sky of stars, its dial bared, four
    fragments, one silhouette a moment late behind it;
  * 3 « Hors du temps »  sprites/enemies/innomme_p3.png  its mantle torn into ribbons of time, its dial blazing, seven
    eyes open round its slit, the six fragments, two silhouettes (early and late).
Clips: idle 6, walk 6 (= move: it glides), balayage_tele 4 / balayage 5 (its long arm sweeps: « Effleurement de
l'ombre »; = telegraph / attack), eclats_tele 4 / eclats 4 (its arms flung up: its fragments burst outward; = special),
efface_tele 4 / efface 4 (both hands spread over the ground: it erases a second; = summon), hurt 2, roar 6, death 10 (it is
PUSHED BACK: it bends, shrinks into its own dial and fades, never falls).

Also the sheet of its fight (innomme_fx, 96x64 frames, pivot at the bottom centre: the marks of its routine,
game/raid/InnommeRoutine.cpp), never a flat shape: « effacement » (a band of the arena announced, then erased: tiled
across it), « mecanisme » / « mecanisme_efface » (a mechanism of the watch on the floor, that the Horloger holds; its
shadow eating it), « lois » (the dial of the law it takes: one frame per world, in the order of the hours), « fenetre »
(the window the Horloger opens: its silhouette behind the six worlds), « marque » (where its law strikes: a ring of
night closing). And the sheet of its shadow hands (innomme_main: idle, hurt, death), and its starting hit parts
(assets/hitparts/innomme*.json: tête, cœur, manteau, bras, fragments, traîne).

    python3 tools/assetgen/characters/boss_o_innomme.py [--check | --review out.png]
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
from boss_o_kit import (DESIGN_GY, TAU, Pose, Rig, boss_outputs, dot, ease, fade, flash, frames_of, ghost, glow, ik, label_frame,  # noqa: E402
                        lp, mat, pack, polar, review, smooth, sparks, strip, trim, wave)

NAME = "innomme"
GY = DESIGN_GY
SEED = 70707
SCALE = 1.0
PARTS = ["manteau", "traîne", "tête", "cœur", "bras", "fragments"]
PHASES = ["L'ombre", "Les fragments", "Hors du temps"]

NIGHT = mat("in_night", ["#5a5c98", "#3c3e72", "#282a54", "#1a1b3a", "#101026", "#080814"])
NIGHT_DK = mat("in_night_dk", ["#2c2e5a", "#1c1d3e", "#121228", "#0a0a18"])
SKY = mat("in_sky", ["#2a2060", "#1c1648", "#120e32", "#0a0820"], outline=None)
DIAL = mat("in_dial", ["#fffbe8", "#e8dcb0", "#bba878", "#7e6e48", "#4a4028"])
LIGHT = [mat("in_light%d" % k, r, emissive=True, outline=None) for k, r in enumerate((
    ["#e8eeff", "#b8c8ff", "#8a9ce8", "#5e6cc0"],
    ["#ffffff", "#e0e8ff", "#b8c8ff", "#8a9ce8"],
    ["#ffffff", "#ffffff", "#f0f4ff", "#c8d4ff"]))]
# The six worlds' fragments, in the order of the hours (their colours: the Dôme's).
WORLDS = ["serre", "glacier", "forge", "ruines", "archives", "cadran"]
FRAG = {
    "serre": mat("in_f_serre", ["#c8ffb0", "#7fe08a", "#3fa85a", "#22683a"]),
    "glacier": mat("in_f_glacier", ["#ffffff", "#c8f4ff", "#80c8f2", "#3e7cb0"]),
    "forge": mat("in_f_forge", ["#fff0c0", "#ffb46a", "#e0701e", "#8a3a10"], emissive=True),
    "ruines": mat("in_f_ruines", ["#ecdcff", "#c89cff", "#8a52c8", "#4e2a7a"]),
    "archives": mat("in_f_archives", ["#ffffff", "#e4e6ee", "#9aa0ae", "#5c6070"]),
    "cadran": mat("in_f_cadran", ["#fff6d0", "#e8d49a", "#b8984e", "#6e5a2a"]),
}
GLOW = [C("#8a9ce8"), C("#b8c8ff"), C("#ffffff")]
GHOST = [C("#5e6cc0", 70), C("#8a9ce8", 80), C("#c8d4ff", 90)]
STAR = [C("#ffffff"), C("#e0e8ff"), C("#b8c8ff"), C("#fff6d0")]


# ============================================================================ the skeleton
class Body:
    """Its joints for a pose: it floats (`lift`), leans (`lean`), bends (`bow`); its head, shoulders, chest (its dial),
    waist and the tip of its trail; its hands (targets), the turn of its fragments (`spin`) and of its dial's hands."""

    def __init__(self, p, phase):
        lean, bow = p.get("lean", 0.0), p.get("bow", 0.0)
        sh = p.get("shrink", 0.0)
        bx, by = 108.0 + p.dx, p.dy - p.get("lift", 0.0) + 40 * sh
        self.lean, self.bow, self.sh = lean, bow, sh
        k = 1.0 - 0.45 * sh
        self.k = k
        self.head = (bx + 10 + 22 * lean + 14 * bow + p.get("hx", 0.0), by + 40 + 26 * (1 - k) + 14 * bow + p.get("hy", 0.0))
        self.sh_f = (bx + 22 + 18 * lean + 8 * bow, by + 66 + 20 * (1 - k) + 8 * bow)
        self.sh_b = (bx - 8 + 18 * lean + 8 * bow, by + 68 + 20 * (1 - k) + 8 * bow)
        self.chest = (bx + 8 + 14 * lean + 4 * bow, by + 96 + 16 * (1 - k))
        self.waist = (bx + 4 + 8 * lean, by + 130 + 10 * (1 - k))
        self.tip = (bx - 14 - 16 * lean - 10 * p.get("trail", 0.0), GY - 8 - 6 * p.get("float", 0.0))
        self.hand_f = p.get("hf", (bx + 46 + 20 * lean, by + 118))
        self.hand_b = p.get("hb", (bx - 30 + 10 * lean, by + 124))
        self.elbow_f = ik(self.sh_f, self.hand_f, 36 * k, 38 * k, bend=p.get("bf", -1.0))
        self.elbow_b = ik(self.sh_b, self.hand_b, 34 * k, 36 * k, bend=p.get("bb", 1.0))
        self.spin = p.get("spin", 0.0)
        self.open = min(1.0, max(0.0, {0: 0.15, 1: 0.85, 2: 1.0}[phase] + p.get("open", 0.0)))


# ============================================================================ its parts
def frag_shape(c, a, s, world):
    """A fragment of a world (a small polygon about `c`, turned `a`, size `s`)."""
    if world == "serre":  # a leaf
        return [polar(c, a, s * 1.3), polar(c, a + 1.9, s * 0.55), polar(c, a + math.pi, s * 0.9), polar(c, a - 1.9, s * 0.55)]
    if world == "glacier":  # an ice crystal
        return [polar(c, a + j * TAU / 6, s * (1.2 if j % 2 == 0 else 0.5)) for j in range(6)]
    if world == "forge":  # a bar of hot iron
        return [polar(c, a + 0.35, s * 1.2), polar(c, a + math.pi - 0.35, s * 1.2), polar(c, a + math.pi + 0.35, s * 1.2), polar(c, a - 0.35, s * 1.2)]
    if world == "ruines":  # a stone
        return [polar(c, a + j * TAU / 5 + (0.25 if j % 2 else -0.1), s * (0.85 + 0.25 * (j % 2))) for j in range(5)]
    if world == "archives":  # a page, bent
        return [polar(c, a + 0.6, s * 1.1), polar(c, a + math.pi - 0.6, s * 1.1), polar(c, a + math.pi + 0.45, s * 1.0), polar(c, a - 0.7, s * 1.0)]
    return [polar(c, a + j * TAU / 3, s * 1.1) for j in range(3)]  # a piece of the dial: a wedge


def fragments(cv, b, p, phase, behind):
    """The fragments of the worlds about its shoulders on an ellipse; those whose orbit passes behind it drawn first."""
    n = (2, 4, 6)[phase]
    c = (b.chest[0] - 2, b.chest[1] - 30)
    for k in range(n):
        world = WORLDS[(k * 5 + 1) % 6] if n < 6 else WORLDS[k]
        a = b.spin + k * TAU / n + 0.4
        q = (c[0] + math.cos(a) * 68 * b.k * (1 + 0.4 * p.get("burst", 0.0)), c[1] + math.sin(a) * 20 * b.k - 14 * p.get("burst", 0.0))
        back = math.sin(a) < 0
        if back != behind:
            continue
        s = (9.0 if not back else 7.0) * b.k
        cv.vol(cv.m_poly(frag_shape(q, a * 1.7 + k, s, world)), FRAG[world], depth=2, tag="fragments", line=1, form=0.5)


def mantle(cv, b, p, phase):
    """Its mantle from the shoulders: high points of night over them, flaring wide to a hem torn in points; closed over it at
    first (its night), open on its sky of stars, then torn in ribbons."""
    o = b.open
    sf, sb, w, t = b.sh_f, b.sh_b, b.waist, b.tip
    k = b.k
    flare = (46 + 26 * o) * k
    wind = math.sin(p.get("wind", 0.0)) * 3
    back = [(sb[0] - 4, sb[1] - 4), (sb[0] - 14 * k, sb[1] - 20 * k), (sb[0] - 22 * k, sb[1] + 6), (w[0] - flare, w[1] + 4),
            (t[0] - 44 * k - 12 * o + wind, GY - 12), (t[0] - 30 * k, GY - 24), (t[0] - 22 * k + wind, GY - 4), (t[0] - 8 * k, GY - 20),
            (t[0] + 4 * k + wind, GY - 2), (t[0] + 14 * k, GY - 18), (w[0] + 26 * k + 10 * o, w[1] + 40 * k), (w[0] + 22 * k, w[1] + 6),
            (sf[0] + 12 * k, sf[1] + 8), (sf[0] + 10 * k, sf[1] - 18 * k), (sf[0] - 2, sf[1] - 6)]
    m = cv.m_poly(back)
    if phase == 2:
        # Torn: ribbons of time with gaps of nothing between them.
        yy = cv.py
        cut = (np.sin((cv.px - cv.T(b.tip)[0]) * 0.22 + yy * 0.05) > 0.55) & (yy > cv.T(b.waist)[1])
        m &= ~cut
    cv.vol(m, NIGHT_DK, depth=5, tag="manteau", line=True, form=0.4)
    if o > 0.3:
        # The inside of the mantle: its sky (stars added after the render).
        inner = [(sb[0] - 10 * k, sb[1] + 10), (w[0] - flare + 12, w[1] + 8), (t[0] - 34 * k - 8 * o, GY - 18), (t[0] - 4, GY - 16),
                 (w[0] + 6, w[1] + 18), (b.chest[0] - 8, b.chest[1])]
        mi = cv.m_poly(smooth(inner, 2)) & m
        cv.vol(mi, SKY, depth=2, tag="manteau", line=False, form=0.2, decal=False)


def body(cv, b, p, phase):
    """Its body of night: shoulders, chest, a waist that thins into its trail (no feet: it never quite touches the ground)."""
    sf, sb, ch, w, t = b.sh_f, b.sh_b, b.chest, b.waist, b.tip
    wob = math.sin(p.get("wind", 0.0)) * 4
    pts = [(sb[0] - 2, sb[1] - 4), (sf[0] + 2, sf[1] - 6), (sf[0] + 6, sf[1] + 8), (ch[0] + 14, ch[1] + 6), (w[0] + 10, w[1]),
           (lp(w, t, 0.5)[0] + 6 + wob, lp(w, t, 0.5)[1]), (t[0] + 2, t[1]), (lp(w, t, 0.6)[0] - 10 + wob, lp(w, t, 0.6)[1]),
           (w[0] - 12, w[1] - 4), (ch[0] - 14, ch[1]), (sb[0] - 8, sb[1] + 10)]
    cv.vol(cv.m_poly(smooth(pts, 2)), NIGHT, depth=6, tag="traîne", line=True, form=0.45)
    # Its trail's tendrils curling over the ground.
    for k in range(3):
        a0 = lp(w, t, 0.75)
        e = (t[0] - 16 + 14 * k + wob * (k - 1), GY - 2 - 3 * (k % 2))
        cv.vol(cv.m_chain([a0, lp(a0, e, 0.5), e], [5 - k, 3, 1.4]), NIGHT, depth=3, tag="traîne", line=True)
    chest_m = cv.m_ell((ch[0] + 2, ch[1] - 8), 26 * b.k, 28 * b.k)
    cv.vol(chest_m, NIGHT, depth=6, tag="traîne", line=False, form=0.5)


def dial(cv, b, p, phase):
    """Its heart: a dial without numbers, its hands turning backward. Veiled at first (a faint ring), bared, then blazing."""
    c = b.chest
    r = 11.0 * b.k
    lit = LIGHT[phase]
    cv.tag = "cœur"
    if phase == 0:
        cv.vol(cv.m_ring(c, r - 1.6, r), lit, depth=1, tag="cœur", line=False, form=0.0)
        return
    cv.vol(cv.m_ell(c, r + 2, r + 2), DIAL, depth=3, tag="cœur", line=True, form=0.6)
    cv.vol(cv.m_ell(c, r - 1, r - 1), NIGHT_DK, depth=2, tag="cœur", line=False, form=0.3)
    for j in range(12):
        a = j * TAU / 12
        cv.vol(cv.m_cap(polar(c, a, r - 3), polar(c, a, r - 1), 0.7), DIAL, depth=1, tag="cœur", line=False)
    turn = -p.get("tick", 0.0)
    for k, (L_, w_) in enumerate(((r - 2, 0.9), (r - 4, 1.3), (r - 3, 0.6))):
        a = turn * (1 + k * 0.7) + k * 2.1 - math.pi / 2
        cv.vol(cv.m_cap(c, polar(c, a, L_), w_), lit, depth=1, tag="cœur", line=False)
    cv.vol(cv.m_ell(c, 1.6, 1.6), lit, depth=1, tag="cœur", line=False)


def head(cv, b, p, phase):
    """No face: an ovoid of night, a slit of white light, a broken halo behind it; at its last phase seven eyes open."""
    c = b.head
    lit = LIGHT[phase]
    halo_a = p.get("spin", 0.0) * 0.5
    ring = cv.m_ring((c[0] - 4, c[1] - 2), 19 * b.k, 21.5 * b.k)
    ang = np.arctan2(cv.py - cv.T(c)[1], cv.px - cv.T(c)[0]) - halo_a
    gap = (np.mod(ang, TAU) > 0.6) & (np.mod(ang, TAU) < 1.5)
    gap |= (np.mod(ang, TAU) > 3.6) & (np.mod(ang, TAU) < 3.9)
    cv.vol(ring & ~gap, lit if phase else DIAL, depth=1, tag="tête", line=phase == 0, form=0.0)
    cv.vol(cv.m_ell(c, 13 * b.k, 17 * b.k, -0.15), NIGHT, depth=5, tag="tête", line=True, form=0.55)
    slit = cv.m_ell((c[0] + 6, c[1] - 1), 1.4, 7.5 * b.k, -0.12)
    cv.vol(slit, lit, depth=1, tag="tête", line=False)
    if phase == 2:
        for j in range(7):
            a = -math.pi / 2 + (j - 3) * 0.42
            q = polar((c[0] + 4, c[1] + 2), a, 10 * b.k)
            cv.vol(cv.m_ell(q, 1.1, 1.1), lit, depth=1, tag="tête", line=False)


def arm(cv, b, side, p, phase):
    """A long arm of shadow, its hand of fingers like clock hands."""
    sh, el, hd = (b.sh_f, b.elbow_f, b.hand_f) if side > 0 else (b.sh_b, b.elbow_b, b.hand_b)
    mat_ = NIGHT if side > 0 else NIGHT_DK
    cv.vol(cv.m_chain([sh, el, hd], [8.5 * b.k, 5.0 * b.k, 3.4 * b.k]), mat_, depth=4, tag="bras", line=True, form=0.4)
    spread = p.get("spread", 0.0)
    a0 = math.atan2(hd[1] - el[1], hd[0] - el[0])
    lit = LIGHT[phase]
    for j in range(4):
        a = a0 + (j - 1.5) * (0.22 + 0.25 * spread)
        L_ = (17 if j in (1, 2) else 12) * b.k
        tip = polar(hd, a, L_)
        nrm = a + math.pi / 2
        pts = [polar(hd, nrm, 1.3), polar(lp(hd, tip, 0.7), nrm, 1.6), tip, polar(lp(hd, tip, 0.7), nrm, -1.6), polar(hd, nrm, -1.3)]
        cv.vol(cv.m_poly(pts), DIAL if phase == 0 else lit, depth=1, tag="bras", line=True, form=0.5)


# ============================================================================ a frame
def draw(p, phase):
    b = Body(p, phase)
    cv = Rig.design(PARTS, SCALE)
    fragments(cv, b, p, phase, behind=True)
    arm(cv, b, -1, p, phase)
    mantle(cv, b, p, phase)
    body(cv, b, p, phase)
    dial(cv, b, p, phase)
    if phase == 0:
        # Veiled: the front of its mantle closes over its chest (the dial a faint ring under it).
        sf, w = b.sh_f, b.waist
        flap = [(sf[0] - 2, sf[1] - 2), (sf[0] + 10, sf[1] + 14), (w[0] + 16, w[1] + 24), (w[0] - 2, w[1] + 34), (b.chest[0] - 10, b.chest[1] + 4)]
        cv.vol(cv.m_poly(smooth(flap, 2)), NIGHT_DK, depth=4, tag="manteau", line=True, form=0.4)
        dial(cv, b, p, phase)
    head(cv, b, p, phase)
    arm(cv, b, 1, p, phase)
    fragments(cv, b, p, phase, behind=False)
    img = cv.render(outline=True)
    drawn = img[:, :, 3] > 0
    img = post(img, cv, b, p, phase)
    return img, label_frame(img, cv.lab, drawn)


def post(img, cv, b, p, phase):
    emis = np.zeros(img.shape[:2], bool)
    sky = np.zeros(img.shape[:2], bool)
    for i, m in enumerate(cv.mats):
        if m.emissive:
            emis |= cv.mat == i
        if m is SKY:
            sky |= cv.mat == i
    rng = np.random.RandomState(SEED + p.seed * 7 + phase)
    # Its sky of stars inside the mantle (and a few in its night everywhere at its last phase).
    ys, xs = np.nonzero(sky)
    for _ in range(min(len(xs), 26 + 10 * phase)):
        i = rng.randint(len(xs))
        img[ys[i], xs[i]] = STAR[rng.randint(len(STAR))]
    if phase == 2:
        ys, xs = np.nonzero(img[:, :, 3] > 0)
        for _ in range(22):
            i = rng.randint(len(xs))
            img[ys[i], xs[i]] = STAR[rng.randint(len(STAR))]
    if p.fade < 0.5:
        img = glow(img, emis, GLOW[phase], radius=2, alpha=160)
    # Its silhouettes: copies of it a moment early or late (out of time), behind what is drawn.
    a = img[:, :, 3] > 0
    for shift, alpha in (((-14, 70),) if phase == 1 else ((-16, 64), (12, 50)) if phase == 2 else ()):
        g = np.roll(a, int(shift * (1.0 + 0.2 * math.sin(p.seed))), axis=1)
        g[:, :4] = False
        g[:, -4:] = False
        th = (np.add.outer(np.arange(img.shape[0]), np.arange(img.shape[1])) % 3) == 0
        put = g & ~a & th
        col = GHOST[phase]
        img[put] = (col[0], col[1], col[2], alpha)
    if p.burst > 0:
        sparks(img, cv.T(p.get("bc", b.chest)), 26 + 40 * p.burst, int(10 + 14 * p.burst), [C("#ffffff"), C("#b8c8ff"), C("#e8d49a")], SEED + p.seed)
    if p.fade < 0.9:
        img = ghost(img, GHOST[phase], p.seed)
    img = flash(img, p.flash)
    img = fade(img, p.fade, SEED + p.seed)
    return trim(img)


# ============================================================================ poses
def P(**k):
    return Pose(**k)


def idle():
    return [P(lift=6 + wave(i / 6, 2.5), spin=i * TAU / 36, tick=i * 0.3, wind=i / 6 * TAU, float=wave(i / 6), seed=i) for i in range(6)]


def move():
    """It glides, leaning, its trail streaming back."""
    return [P(lift=8 + wave(i / 6, 2.0), lean=0.18, trail=1.0, spin=i * TAU / 30, tick=i * 0.4, wind=i / 6 * TAU * 2, float=1.0,
              hf=(160, 118 - 4 * wave(i / 6)), seed=10 + i) for i in range(6)]


def balayage_tele():
    """Its long arm drawn back over its shoulder."""
    return [P(lift=6, lean=-0.12 * k, hf=lp((154, 118), (110, 34), ease(k)), bf=1.0, spread=0.6 * k, spin=0.2 * k, tick=k, wind=k * 2, seed=20 + i)
            for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def balayage():
    out = []
    for i, k in enumerate((0.3, 0.8, 1.0, 0.8, 0.4)):
        hf = lp((110, 34), (196, 178), ease(min(1.0, k * 1.15)))
        out.append(P(lift=6, lean=0.25 * k, bow=0.2 * k, hf=hf, bf=-1.0, spread=0.9, spin=0.3, tick=1 + k, wind=2 + k, burst=0.6 if i == 1 else 0.0,
                     bc=hf, seed=30 + i))
    return out


def eclats_tele():
    """It draws its fragments in, its arms gathering."""
    return [P(lift=8 + 6 * k, hf=lp((154, 118), (138, 80), k), hb=lp((78, 124), (90, 82), k), bb=1.0, spin=-k * 1.2, tick=2 * k, wind=k * 3,
              burst=0.25 * k, seed=40 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def eclats():
    """Its arms flung up and out: its fragments burst outward."""
    return [P(lift=14, lean=-0.1, hf=(176, 30), hb=(44, 40), bb=1.0, bf=1.0, spread=1.0, spin=-1.2 + 0.5 * i, tick=3 + i, burst=0.9 - 0.2 * i,
              bc=(112, 60), wind=3 + i, seed=50 + i) for i in range(4)]


def efface_tele():
    """It bends, both hands spreading over the ground."""
    return [P(lift=6 - 6 * k, bow=0.9 * k, hf=lp((154, 118), (186, 190), k), hb=lp((78, 124), (36, 190), k), bb=-1.0, spread=k, spin=0.4 * k,
              tick=-k, wind=k, seed=60 + i) for i, k in enumerate((0.0, 0.4, 0.8, 1.0))]


def efface():
    return [P(lift=0, bow=0.9, hf=(186 + 4 * i, 196), hb=(36 - 4 * i, 196), bb=-1.0, spread=1.0, spin=0.4 + 0.2 * i, tick=-2 - i,
              burst=0.8 if i == 0 else 0.3, bc=(112, GY - 6), wind=2 + i, seed=70 + i) for i in range(4)]


def hurt():
    return [P(dx=-6, lean=-0.2, lift=8, flash=0.6, spin=0.3, wind=1.0, seed=80), P(dx=-3, lean=-0.1, lift=7, flash=0.2, spin=0.35, wind=1.5, seed=81)]


def roar():
    out = []
    for i, k in enumerate((0.2, 0.6, 1.0, 1.0, 0.7, 0.3)):
        out.append(P(lift=8 + 10 * k, lean=-0.18 * k, hf=lp((154, 118), (186, 40), k), hb=lp((78, 124), (40, 50), k), bb=1.0, bf=1.0, spread=k,
                     hy=-3 * k, spin=k * 1.5, tick=k * 4, wind=i, burst=k if i in (2, 3) else 0.0, flash=0.25 if i == 2 else 0.0, seed=90 + i))
    return out


def death():
    """Pushed back: it bends, shrinks into its own dial and fades (it is not killed)."""
    out = []
    for i in range(10):
        t = i / 9
        out.append(P(lift=6 - 4 * t, bow=0.6 * ease(t), shrink=ease(t), hf=lp((154, 118), (130, 120), t), hb=lp((78, 124), (96, 120), t),
                     spin=t * 3, tick=-t * 6, fade=max(0.0, (t - 0.35) / 0.65), flash=0.4 if i == 1 else 0.0, burst=0.5 if i == 3 else 0.0,
                     wind=i * 0.5, seed=100 + i))
    return out


CLIPS = [
    ("idle", idle, dict(fps=6, loop=True)),
    ("walk", move, dict(fps=6, loop=True)),
    ("balayage_tele", balayage_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("balayage", balayage, dict(durations=[0.06, 0.08, 0.12, 0.16, 0.2], loop=False, events=[(1, "impact")])),
    ("eclats_tele", eclats_tele, dict(durations=[0.12, 0.14, 0.18, 0.26], loop=False)),
    ("eclats", eclats, dict(durations=[0.08, 0.12, 0.2, 0.3], loop=False, events=[(0, "burst")])),
    ("efface_tele", efface_tele, dict(durations=[0.14, 0.16, 0.2, 0.3], loop=False)),
    ("efface", efface, dict(fps=8, loop=False, events=[(0, "erase")])),
    ("hurt", hurt, dict(durations=[0.08, 0.14], loop=False)),
    ("roar", roar, dict(durations=[0.12, 0.12, 0.14, 0.2, 0.16, 0.2], loop=False)),
    ("death", death, dict(durations=[0.12, 0.12, 0.14, 0.14, 0.16, 0.16, 0.18, 0.2, 0.24, 0.5], loop=False)),
]
ALIASES = {"move": "walk", "telegraph": "balayage_tele", "attack": "balayage", "telegraph_special": "eclats_tele", "special": "eclats",
           "summon": "efface"}


# ============================================================================ its fight's marks (innomme_fx, 96x64)
FW, FH = 96, 64


def erasure(k, seed=0):
    """A band of the arena erased (tiled across it): announced (`k` < 0.5: a dotted edge of white light, the first
    squares of night), then erased (a wall of night full of stars, its edges torn in squares of light)."""
    img = np.zeros((FH, FW, 4), np.uint8)
    rng = np.random.RandomState(SEED + 500 + seed)
    if k < 0.5:
        a = k / 0.5
        for x in range(0, FW, 4):
            img[FH - 3:FH - 1, x + (seed % 2) * 2:x + (seed % 2) * 2 + 2] = C("#e0e8ff", int(160 + 90 * a))
            if x % 8 == 0:
                img[1:3, x:x + 2] = C("#b8c8ff", int(120 + 120 * a))
        img[3:FH - 3] = C("#1c1c48", int(40 + 60 * a))
        for _ in range(int(14 + 36 * a)):
            x, y = rng.randint(0, FW - 4), rng.randint(4, FH - 4)
            s = rng.randint(2, 6)
            img[y:y + s, x:x + s] = C("#0c0c26", int(140 + 100 * a))
        return img
    a = (k - 0.5) / 0.5
    img[:, :] = C("#0a0a1e", int(170 + 70 * a))
    for _ in range(18):
        img[rng.randint(0, FH), rng.randint(0, FW)] = C("#ffffff")
    for _ in range(14):
        x, y = rng.randint(0, FW - 6), rng.choice([rng.randint(0, 6), rng.randint(FH - 8, FH - 2)])
        s = rng.randint(2, 6)
        img[y:y + s, x:x + s] = C("#e0e8ff", 230)
    for x in range(0, FW, 2):
        img[0, x] = C("#ffffff", 200)
    return img


def mechanism(k, eaten=0.0, seed=0):
    """A mechanism of the watch lying on the floor (bottom centre): a brass gear and its bridge, turning (`k`: its turn);
    `eaten` 0..1: squares of night eating it from its edges."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    c = (FW / 2, FH - 16)
    cv.vol(cv.m_poly([(c[0] - 34, FH - 2), (c[0] - 28, FH - 10), (c[0] + 28, FH - 10), (c[0] + 34, FH - 2)]), DIAL, depth=3, form=0.5)
    teeth = 12
    m = cv.m_ell(c, 15, 15)
    ang = np.arctan2(cv.py - c[1], cv.px - c[0]) - k * TAU / teeth
    m |= cv.m_ell(c, 18, 18) & (np.cos(ang * teeth) > 0.2)
    cv.vol(m & ~cv.m_ell(c, 5, 5), FRAG["cadran"], depth=3, form=0.6)
    for j in range(4):
        a = k * TAU / teeth + j * TAU / 4
        cv.vol(cv.m_cap(polar(c, a, 6), polar(c, a, 13), 1.4), DIAL, depth=1, line=False)
    img = cv.render(outline=True)
    if eaten > 0:
        rng = np.random.RandomState(SEED + 600 + seed)
        for _ in range(int(60 * eaten)):
            x, y = rng.randint(0, FW - 5), rng.randint(FH - 40, FH - 2)
            s = rng.randint(2, 5)
            img[y:y + s, x:x + s] = C("#0c0c22", 235)
        for _ in range(int(10 * eaten)):
            dot(img, rng.randint(0, FW), rng.randint(FH - 40, FH), 0, C("#ffffff"))
    return img


LAW_SYMBOL = {"serre": "leaf", "glacier": "flake", "forge": "loop", "ruines": "back", "archives": "page", "cadran": "hand"}


def law_dial(world):
    """The dial of the law it takes: a small clock face of its world's colour and the law's sign (a leaf for the growth,
    a flake for the slow motion, a loop, an arrow turning back, a frozen page, a hand that wavers). Bottom centre."""
    cv = Rig(size=(FW, FH), center=(FW / 2, FH / 2))
    c = (FW / 2, FH / 2)
    f = FRAG[world]
    cv.vol(cv.m_ell(c, 27, 27), DIAL, depth=3, form=0.5)
    cv.vol(cv.m_ell(c, 23, 23), NIGHT_DK, depth=2, line=False, form=0.3)
    for j in range(12):
        a = j * TAU / 12
        cv.vol(cv.m_cap(polar(c, a, 19), polar(c, a, 22), 1.0), DIAL, depth=1, line=False)
    s = LAW_SYMBOL[world]
    if s == "leaf":
        cv.vol(cv.m_poly(frag_shape(c, -0.6, 13, "serre")), f, depth=2, form=0.5)
    elif s == "flake":
        for j in range(3):
            a = j * math.pi / 3
            cv.vol(cv.m_cap(polar(c, a, -14), polar(c, a, 14), 2.0), f, depth=1, line=False)
    elif s == "loop":
        cv.vol(cv.m_ring(c, 9, 13) & ~cv.m_poly([c, (c[0] + 20, c[1] - 6), (c[0] + 20, c[1] + 4)]), f, depth=2, form=0.5)
        cv.vol(cv.m_poly([(c[0] + 8, c[1] - 2), (c[0] + 18, c[1] - 2), (c[0] + 13, c[1] + 6)]), f, depth=1)
    elif s == "back":
        cv.vol(cv.m_ring(c, 9, 13) & (cv.py < c[1] + 2), f, depth=2, form=0.5)
        cv.vol(cv.m_poly([(c[0] - 18, c[1] + 2), (c[0] - 4, c[1] + 2), (c[0] - 11, c[1] + 10)]), f, depth=1)
    elif s == "page":
        cv.vol(cv.m_poly([(c[0] - 11, c[1] - 13), (c[0] + 9, c[1] - 11), (c[0] + 11, c[1] + 13), (c[0] - 9, c[1] + 11)]), f, depth=2, form=0.5)
        for j in range(3):
            cv.tline((c[0] - 6, c[1] - 6 + 6 * j), (c[0] + 6, c[1] - 5 + 6 * j), NIGHT_DK, inten=0.6, decal=True)
    else:
        cv.vol(cv.m_cap(c, polar(c, -1.1, 17), 1.8), f, depth=1, line=False)
        cv.vol(cv.m_cap(c, polar(c, -2.4, 11), 2.4), f, depth=1, line=False)
        cv.vol(cv.m_ell(c, 2.5, 2.5), DIAL, depth=1, line=False)
    return cv.render(outline=True)


def window(k):
    """The window the Horloger opens: an oval rift of white light, opening (`k`), its silhouette standing in its sky."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH / 2)
    ry, rx = 28 * min(1.0, k * 1.3), 20 * k
    if rx < 1:
        dot(img, c[0], c[1], 1, C("#ffffff"))
        return img
    yy, xx = np.mgrid[0:FH, 0:FW]
    e = ((xx - c[0]) / rx) ** 2 + ((yy - c[1]) / ry) ** 2
    img[e <= 1.0] = C("#0c0a24", 240)
    rng = np.random.RandomState(SEED + 700)
    for _ in range(int(30 * k)):
        x, y = rng.uniform(c[0] - rx, c[0] + rx), rng.uniform(c[1] - ry, c[1] + ry)
        if ((x - c[0]) / rx) ** 2 + ((y - c[1]) / ry) ** 2 < 0.8:
            dot(img, x, y, 0, STAR[rng.randint(len(STAR))])
    if k > 0.4:
        a = min(1.0, (k - 0.4) / 0.6)
        s = [(c[0] - 4, c[1] + ry * 0.9), (c[0] - 5, c[1] + 2), (c[0] - 7, c[1] - 6), (c[0] - 3, c[1] - 14), (c[0] + 3, c[1] - 14), (c[0] + 7, c[1] - 6),
             (c[0] + 5, c[1] + 2), (c[0] + 4, c[1] + ry * 0.9)]
        from PIL import Image, ImageDraw
        im = Image.new("L", (FW, FH), 0)
        ImageDraw.Draw(im).polygon(s, fill=255)
        ImageDraw.Draw(im).ellipse([c[0] - 5, c[1] - 22, c[0] + 5, c[1] - 12], fill=255)
        m = (np.array(im) > 0) & (e <= 1.0)
        img[m] = C("#000006", int(200 + 55 * a))
        dot(img, c[0] + 2, c[1] - 17, 0, C("#ffffff", int(255 * a)))
    ring = (e > 0.86) & (e <= 1.12)
    img[ring] = C("#ffffff", 235)
    return glow(img, ring, C("#b8c8ff"), radius=2, alpha=150)


def ring_mark(k):
    """Where its law strikes: a ring of night closing on the spot (`k` 0..1), flat on the ground (bottom of its frame)."""
    img = np.zeros((FH, FW, 4), np.uint8)
    c = (FW / 2, FH - 10)
    r = 44 * (1.0 - 0.8 * k) + 4
    for i in range(48):
        t = i / 48 * TAU
        dot(img, c[0] + math.cos(t) * r, c[1] + math.sin(t) * r * 0.25, 1 if k > 0.6 else 0, C("#e0e8ff", int(140 + 110 * k)))
    for i in range(12):
        t = i / 12 * TAU + k * 2
        dot(img, c[0] + math.cos(t) * r * 0.6, c[1] + math.sin(t) * r * 0.15, 0, C("#5e6cc0", 220))
    if k > 0.8:
        dot(img, c[0], c[1], 2, C("#ffffff"))
    return img


def fx_frames():
    clips = [("effacement", [erasure(k, seed=i) for i, k in enumerate((0.0, 0.2, 0.4, 0.6, 0.8, 1.0))], dict(fps=10, loop=False)),
             ("mecanisme", [mechanism(i / 4, seed=i) for i in range(4)], dict(fps=8, loop=True)),
             ("mecanisme_efface", [mechanism(i / 4, eaten=0.3 + 0.2 * i, seed=i) for i in range(4)], dict(fps=8, loop=True)),
             ("lois", [law_dial(w) for w in WORLDS], dict(fps=1, loop=False)),
             ("fenetre", [window(k) for k in (0.1, 0.3, 0.5, 0.7, 0.85, 1.0)], dict(fps=8, loop=False)),
             ("marque", [ring_mark(k) for k in (0.0, 0.25, 0.5, 0.75, 1.0)], dict(fps=10, loop=False))]
    return pack(clips, FW, FH, columns=12)


# ============================================================================ its shadow hands (innomme_main, 64x80)
HW, HH = 64, 80


def hand_frame(k=0.0, hurt_=0.0, gone=0.0, seed=0):
    """A hand of shadow rising out of the ground, its fingers like clock hands spread over a mechanism."""
    cv = Rig(["main"], size=(HW, HH), center=(HW / 2, HH / 2))
    base = (HW / 2, HH - 2)
    wrist = (HW / 2 + 2 * math.sin(k * TAU), HH - 40 - 3 * math.sin(k * TAU))
    cv.vol(cv.m_chain([base, lp(base, wrist, 0.5), wrist], [9, 7, 6]), NIGHT, depth=4, tag="main", form=0.5)
    for j in range(5):
        a = -math.pi / 2 + (j - 2) * 0.38 + 0.08 * math.sin(k * TAU + j)
        tip = polar(wrist, a, 22 if j in (1, 2, 3) else 15)
        nrm = a + math.pi / 2
        pts = [polar(wrist, nrm, 2.0), polar(lp(wrist, tip, 0.6), nrm, 2.2), tip, polar(lp(wrist, tip, 0.6), nrm, -2.2), polar(wrist, nrm, -2.0)]
        cv.vol(cv.m_poly(pts), LIGHT[1], depth=1, tag="main", line=True, form=0.5)
    img = cv.render(outline=True)
    emis = np.zeros(img.shape[:2], bool)
    for i, m in enumerate(cv.mats):
        if m.emissive:
            emis |= cv.mat == i
    img = glow(img, emis, GLOW[1], radius=2, alpha=150)
    img = flash(img, hurt_)
    if gone:
        img = fade(img, gone, SEED + seed)
    return img


def hand_frames():
    clips = [("idle", [hand_frame(i / 4, seed=i) for i in range(4)], dict(fps=6, loop=True)),
             ("hurt", [hand_frame(0.1, hurt_=0.6), hand_frame(0.2, hurt_=0.2)], dict(durations=[0.08, 0.12], loop=False)),
             ("death", [hand_frame(0.3, gone=g, seed=i) for i, g in enumerate((0.2, 0.45, 0.7, 0.95))], dict(fps=10, loop=False))]
    return pack(clips, HW, HH, columns=12)


def fx_strips():
    img, meta = fx_frames()
    himg, hmeta = hand_frames()
    names = [("Une seconde effacée : annoncée, puis effacée", ["effacement"]), ("Un mécanisme de la montre, puis rongé", ["mecanisme", "mecanisme_efface"]),
             ("La loi qu'il prend (dans l'ordre des heures)", ["lois"]), ("La fenêtre de l'Horloger : la silhouette derrière les mondes", ["fenetre"]),
             ("Où sa loi frappe", ["marque"])]
    out = [(lab, strip([f for c in clips for f in frames_of(img, meta, FW, FH, c)])) for lab, clips in names]
    out.append(("Main d'ombre (sur un mécanisme)", strip([f for c in ("idle", "hurt", "death") for f in frames_of(himg, hmeta, HW, HH, c)])))
    return out


def outputs():
    return boss_outputs(NAME, draw, CLIPS, PARTS, ALIASES, [("%s_fx" % NAME, fx_frames(), FW, FH, [FW // 2, FH]),
                                                            ("%s_main" % NAME, hand_frames(), HW, HH, [HW // 2, HH])])


PICKS = [("Repos", idle()[0]), ("Il glisse", move()[2]), ("Bras en arrière", balayage_tele()[3]), ("Effleurement", balayage()[2]),
         ("Il rassemble ses fragments", eclats_tele()[3]), ("Éclats de mondes", eclats()[0]), ("Il efface une seconde", efface()[0]),
         ("Touché", hurt()[0]), ("Rugissement de phase", roar()[3]), ("Repoussé (début)", death()[3]), ("Repoussé", death()[6]),
         ("Repoussé (fin)", death()[8])]


def do_review(path):
    return review(path, "L'INNOMMÉ — le vrai maître de l'Échappement (raid « L'Horloger »), aperçu ×3",
                  "Une présence, pas un monstre : une haute silhouette de nuit sans pieds, sa traîne d'ombre qui n'atteint jamais "
                  "tout à fait le sol ; dans son manteau, un ciel d'étoiles (le noir derrière les six mondes) ; pas de visage, une "
                  "tête ovale fendue de lumière blanche et un halo brisé ; dans sa poitrine, un cadran sans chiffres dont les aiguilles "
                  "tournent à l'envers ; de longs bras d'ombre aux doigts en aiguilles d'horloge ; autour de lui, des fragments des six "
                  "mondes (feuille de la Serre, cristal du Glacier, fer de la Forge, pierre des Ruines, page des Archives, éclat du "
                  "Cadran) et ses silhouettes, des copies de lui un instant en avance ou en retard. Phase 1 : voilé (manteau fermé, "
                  "deux fragments, le cadran deviné). Phase 2 : le manteau ouvert sur ses étoiles, le cadran à nu, quatre fragments, "
                  "une silhouette en retard. Phase 3 : le manteau en rubans de temps, le cadran éclatant, sept yeux ouverts, les six "
                  "fragments, deux silhouettes. Vaincu, il n'est pas tué : il est repoussé (il rétrécit dans son cadran et s'efface).",
                  PHASES, PICKS, draw, fx_strips())


if __name__ == "__main__":
    from boss_o_kit import main
    main(sys.argv, outputs, do_review, NAME, "boss_o_innomme.py")
