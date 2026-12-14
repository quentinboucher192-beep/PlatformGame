"""Drakonys : le gigaboss, un dragon des ténèbres à trois têtes.

Un dragon massif à quatre pattes, d'écailles noir violet fendues de lueurs, deux grandes ailes
déchirées à demi ouvertes, une longue queue terminée d'une lame en croissant ; trois cous partent
de son poitrail, chacun porte une tête différente qui pourra attaquer seule (parties de coup
séparées, tools/assetgen/hitparts.py, profil « rig ») :

* la tête couronnée (haute, en arrière) : une couronne de cornes, un troisième œil violet ; elle
  lance les sorts (orbes du vide, pluie d'étoiles noires) ;
* la tête centrale (la plus grosse, en avant) : de lourdes cornes en arrière, une gueule qui
  rougeoit de magenta ; elle mord et souffle un rayon d'ombre ;
* la tête serpent (basse, la plus longue) : un museau étroit, une collerette, des crocs qui
  suintent d'un venin vert ; elle frappe en détente et crache du poison.

Cadres 256x192 (comme Pyrrhax), dessiné à l'échelle 1.25 en jeu ; le sol est la dernière rangée,
pivot [128, 192] = le bas-centre de la boîte de collision proposée (corps et pattes, 112x72 :
x 72..184, y 120..192). `draw(pose)` dessine une image ; la pose donne à chaque tête sa position,
son angle et sa mâchoire, pour animer chaque tête seule en phase 2. Déterministe."""
import math

from boss_c_common import Pose
from drakonys_common import (C3, PAL, PI, TAU, TOOTH, Head, bezier, blob, belly_patch, eye, fin, foot, lerp2, limb, mat,
                             motes, polar, ring_motes, spike, teeth, tube, wave, wing)
from raster import TCanvas

W, H = 256, 192
PIVOT = [128, 192]
GROUND = 191.0
BOX = (72, 120, 184, 192)

PAL_D = PAL["tenebres"]
# la lumière de chaque tête : violet (couronnée), magenta (centrale), vert venin (serpent)
GLOW_A = PAL_D.glow
GLOW_B = mat("dk_gb_glow_b", ["#fff0f4", "#ff86b0", "#e8346e", "#a01848", "#520a26"], emissive=True, outline=None,
             th=[0.86, 0.68, 0.48, 0.28])
GLOW_C = mat("dk_gb_glow_c", ["#f4ffd6", "#bcff5e", "#66da2c", "#2e8c1e", "#14441a"], emissive=True, outline=None,
             th=[0.86, 0.68, 0.48, 0.28])
EYE_A = PAL_D.eye
EYE_B = mat("dk_gb_eye_b", ["#ffffff", "#ffc0d4", "#ff5a8e", "#c0205a"], emissive=True, th=[0.86, 0.6, 0.34])
EYE_C = mat("dk_gb_eye_c", ["#ffffff", "#e4ffb0", "#9dff3a", "#4fbf26"], emissive=True, th=[0.86, 0.6, 0.34])

# les trois têtes au repos : (origine de la tête, angle, échelle)
HEADS = {
    "couronnee": ((172.0, 42.0), 0.12, 1.3),
    "centrale": ((196.0, 86.0), 0.2, 1.6),
    "serpent": ((200.0, 136.0), 0.26, 1.3),
}
NECK_BASE = {"couronnee": (150.0, 116.0), "centrale": (160.0, 126.0), "serpent": (160.0, 140.0)}


class GPose(Pose):
    DEFAULTS = dict(t=0.0, dx=0.0, dy=0.0, tilt=0.0, glow=0.6, wing=0.0,
                    heads={"couronnee": (0.0, 0.0, 0.0, 0.15), "centrale": (0.0, 0.0, 0.0, 0.4),
                           "serpent": (0.0, 0.0, 0.0, 0.35)})  # (dx, dy, da, jaw) de chaque tête


class Gigaboss:
    id = "drakonys_gigaboss"
    W, H, PIVOT, BOX = W, H, PIVOT, BOX

    def __init__(self):
        self.pal = PAL_D

    def idle(self, n=8):
        return [self.draw(GPose(t=TAU * i / n)) for i in range(n)]

    def head(self, p, k):
        (x, y), a, s = HEADS[k]
        dx, dy, da, jaw = p.heads[k]
        return Head((x + dx, y + dy), a + da, s, jaw=jaw, hinge=(-2, 3))

    def draw(self, p):
        pal = self.pal
        cv = TCanvas(W, H, rot=p.tilt, center=(128.0, 160.0), offset=(p.dx, p.dy))
        b = 1.5 * math.sin(p.t)
        seam = (GLOW_A, 0.16, 0.5 + 0.25 * p.glow)
        # ---- aile lointaine
        cv.tag = "ailes"
        self._wing(cv, p, b, far=True)
        # ---- cou et tête couronnée (en arrière)
        self._neck(cv, p, "couronnee", b, [10.0, 6.5], seam)
        cv.tag = "tête couronnée"
        self._head_crowned(cv, p, self.head(p, "couronnee"))
        # ---- queue
        cv.tag = "queue"
        tp = bezier((84, 150 + b * 0.5), (52, 168), (26, 176), (18, 146 + 2 * math.sin(p.t)), 16)
        tp = wave(tp, 2.0, p.t, k=3.0)
        n = len(tp)
        radii = [15.0 - 12.0 * (i / (n - 1)) ** 0.9 for i in range(n)]
        for i in range(1, n - 2, 2):
            a = math.atan2(tp[i + 1][1] - tp[i][1], tp[i + 1][0] - tp[i][0])
            cv.part()
            spike(cv, polar(tp[i], a + PI / 2, radii[i] * 0.6), a + PI / 2 - 0.55, 4 + radii[i] * 0.5,
                  1.5 + radii[i] * 0.18, pal.horn)
        tube(cv, tp, radii, pal.body, pal.belly, ventral=-1, belly_from=0.45, scute=4.0, texture=6.0, seam=seam,
             seed=3)
        self._tail_blade(cv, p, tp)
        # ---- pattes lointaines
        cv.tag = "pattes"
        self._leg_hind(cv, p, b, far=True)
        self._leg_fore(cv, p, b, far=True)
        # ---- épines du dos, torse
        cv.tag = "corps"
        for k, (x, y, a, ln) in enumerate(((150, 104, -1.75, 12), (136, 100, -1.95, 15), (121, 101, -2.1, 16),
                                           (106, 105, -2.25, 15), (92, 112, -2.4, 12), (80, 122, -2.55, 10))):
            cv.part()
            spike(cv, (x, y + 6 + b), a, ln, 4.0, pal.horn)
        mask = blob(cv, [((116, 138 + b), 38, 26, -0.05), ((150, 128 + b), 22, 24, -0.4), ((88, 142 + b), 22, 21, 0.2)],
                    pal.body, texture=7.0, seam=seam, seed=5)
        belly_patch(cv, mask, (130, 160 + b), 40, 9.0, -0.05, pal.belly, scute=4.5, scute_ang=0.0)
        # ---- aile proche
        cv.tag = "ailes"
        self._wing(cv, p, b, far=False)
        # ---- patte arrière proche
        cv.tag = "pattes"
        self._leg_hind(cv, p, b, far=False)
        # ---- tête centrale
        self._neck(cv, p, "centrale", b, [14.0, 9.5], seam)
        cv.tag = "tête centrale"
        self._head_central(cv, p, self.head(p, "centrale"))
        # ---- patte avant proche
        cv.tag = "pattes"
        self._leg_fore(cv, p, b, far=False)
        # ---- tête serpent (devant)
        self._neck(cv, p, "serpent", b, [9.5, 6.0], seam)
        cv.tag = "tête serpent"
        self._head_serpent(cv, p, self.head(p, "serpent"))
        img = cv.render()
        ring_motes(img, (120, 70), 20, 90, 26, [C3("#f492ff"), C3("#b850ff"), C3("#ffd0ff")], seed=97 + int(p.t * 7))
        hb = self.head(p, "serpent")
        venom = [hb.JL(24 + k * 0.3, 9 + k * 3.0) for k in range(1, 4)]
        motes(img, venom, [C3("#bcff5e"), C3("#66da2c")])
        return img

    # ------------------------------------------------------------ pièces
    def _neck(self, cv, p, k, b, r, seam):
        pal = self.pal
        cv.tag = "cous"
        Hd = self.head(p, k)
        n0 = NECK_BASE[k]
        n0 = (n0[0], n0[1] + b)
        ne = Hd.L(-6, 1)
        d = math.hypot(ne[0] - n0[0], ne[1] - n0[1])
        ha = Hd.a
        p1 = (n0[0] + d * 0.3, n0[1] - d * 0.35)
        p2 = (ne[0] - math.cos(ha) * d * 0.4, ne[1] - math.sin(ha) * d * 0.4)
        pts = bezier(n0, p1, p2, ne, 10)
        n = len(pts)
        radii = [r[0] + (r[1] - r[0]) * i / (n - 1) for i in range(n)]
        for i in range(1, n - 1, 2):
            a = math.atan2(pts[i + 1][1] - pts[i][1], pts[i + 1][0] - pts[i][0])
            cv.part()
            spike(cv, polar(pts[i], a - PI / 2, radii[i] * 0.6), a - PI / 2 - 0.7, 3 + radii[i] * 0.45,
                  1.4 + radii[i] * 0.14, pal.horn)
        tube(cv, pts, radii, pal.body, pal.belly, ventral=1, belly_from=0.35, scute=3.5, texture=5.0,
             seam=(seam[0], 0.08, seam[2]), seed=11 + len(k))

    def _wing(self, cv, p, b, far):
        pal = self.pal
        lift = 3.0 * math.sin(p.t)
        if far:
            sh, el, wr = (138, 112 + b), (132, 64 + b - lift), (118, 26 + b - lift)
            tips = [(92, 10 - lift), (72, 22 - lift), (66, 42 - lift)]
            root = (112, 120 + b)
            memb, bone = pal.memb_far, pal.far
        else:
            sh, el, wr = (126, 116 + b), (100, 72 + b - lift), (76, 34 + b - lift)
            tips = [(40, 20 - lift), (16, 52 - lift), (14, 88 - lift * 0.5), (30, 118), (56, 136)]
            root = (92, 134 + b)
            memb, bone = pal.memb, pal.body

        def ragged(a, c):  # un bord de fuite déchiré, des dents irrégulières
            out = []
            for k, t in enumerate((0.22, 0.4, 0.58, 0.78)):
                q = lerp2(a, c, t)
                out.append(lerp2(q, wr, 0.1 + (0.12 if k % 2 else 0.0) + 0.04 * ((k * 7 + int(a[0])) % 3)))
            return out
        wing(cv, sh, el, wr, tips, root, memb, bone, claw=pal.claw, bone_r=(4.2, 3.4, 2.6), finger_r=(1.9, 0.6),
             edge=ragged, veins=GLOW_A if not far else None, vein_i=0.18)
        if not far:
            # des épines de corne aux jointures
            cv.part()
            spike(cv, el, -2.2, 9, 2.4, pal.horn)
            spike(cv, wr, -2.0, 11, 2.8, pal.horn)

    def _leg_fore(self, cv, p, b, far):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (10.0, -4.0) if far else (0.0, 0.0)
        limb(cv, [(152 + ox, 138 + b + oy), (160 + ox, 162 + oy), (156 + ox, GROUND - 6)], [13.0, 9.0, 7.0], m,
             texture=5.0)
        foot(cv, (158 + ox, GROUND - 5), 0.1, m, pal.claw, toes=3, ln=7.0, r=3.4, spread=0.45, curl=0.6, claw_ln=5.0)
        if not far:
            cv.part()
            spike(cv, (162, 160), -0.5, 8, 2.6, pal.horn)

    def _leg_hind(self, cv, p, b, far):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (10.0, -4.0) if far else (0.0, 0.0)
        blob(cv, [((90 + ox, 152 + b + oy), 17, 21, -0.4)], m, texture=6.0, seed=17)
        limb(cv, [(98 + ox, 166 + oy), (88 + ox, GROUND - 6)], [10.0, 7.0], m, texture=5.0)
        foot(cv, (90 + ox, GROUND - 5), 0.05, m, pal.claw, toes=3, ln=7.0, r=3.4, spread=0.45, curl=0.6, claw_ln=5.0)

    def _tail_blade(self, cv, p, tp):
        pal = self.pal
        t0, t1 = tp[-1], tp[-3]
        a = math.atan2(t0[1] - t1[1], t0[0] - t1[0])
        c, s = math.cos(a), math.sin(a)

        def Q(u, v):
            return (t0[0] + c * u - s * v, t0[1] + s * u + c * v)
        cv.part()
        cv.tpoly([Q(-3, 0), Q(2, -9), Q(10, -15), Q(7, -6), Q(14, 0), Q(7, 6), Q(10, 15), Q(2, 9)], pal.horn, bevel=1.4,
                 base=0.6)
        cv.part(line=False)
        cv.tline(Q(0, 0), Q(12, 0), GLOW_A, inten=0.75, decal=True)

    # ------------------------------------------------------------ têtes
    def _skull(self, cv, Hd, pts, m, base=0.6):
        cv.part()
        cv.tpoly([Hd.L(*q) for q in pts], m, bevel=1.8, base=base)
        return cv.pid == cv.cur

    def _jaw(self, cv, Hd, pts, m, glow=None):
        pal = self.pal
        cv.part()
        cv.tpoly([Hd.JL(*q) for q in pts], m, bevel=1.4, base=0.5)
        belly_patch(cv, cv.pid == cv.cur, Hd.JL(pts[2][0] * 0.5, pts[-2][1]), pts[2][0] * 0.6, 2.4, Hd.ang(Hd.ja),
                    pal.belly, scute=3.0)

    def _maw(self, cv, Hd, x1, glow):
        """L'intérieur de la gueule ouverte, qui luit au fond."""
        if Hd.jaw < 0.05:
            return
        cv.part(line=False)
        cv.tpoly([Hd.L(-2, 2), Hd.L(x1, 1.5), Hd.JL(x1 - 2, 3.5), Hd.JL(-2, 4)], self.pal.belly_far, flat=0.2)
        cv.tpoly([Hd.L(-2, 2.2), Hd.L(x1 * 0.5, 2.0), Hd.JL(x1 * 0.45, 3.6), Hd.JL(-2, 3.8)], glow, flat=0.55)

    def _head_crowned(self, cv, p, Hd):
        pal = self.pal
        L = Hd.L
        g = 0.5 + 0.3 * p.glow
        # couronne lointaine
        for (bx, by, a, ln) in ((2, -9, -2.0, 10), (-3, -6, -2.5, 10)):
            cv.part()
            spike(cv, L(bx, by), Hd.ang(a), ln, 1.8, pal.horn_far)
        self._maw(cv, Hd, 20, GLOW_A)
        self._jaw(cv, Hd, [(-4, 1.5), (10, 2.6), (20, 2.4), (21, 4.6), (10, 6.6), (-3, 6.2)], pal.body)
        teeth(cv, Hd, (12, 17), 2.6, 2.0, down=False, jaw=True, w=0.8)
        self._skull(cv, Hd, [(-6, -2), (-3, -8.5), (6, -10), (14, -7.5), (20, -3.5), (23, 0), (21, 2.4), (13, 2.6),
                             (2, 2.8), (-5, 2.8)], pal.body)
        teeth(cv, Hd, (9, 14, 19), 2.6, 2.4, down=True, w=0.8)
        cv.part()
        cv.tpoly([L(0, -9.5), L(13, -8), L(14, -5), L(2, -5.6)], pal.horn, bevel=1.0, base=0.62)
        eye(cv, L(9, -4.3), 1.3 * Hd.s, EYE_A, ang=Hd.a)
        cv.part(line=False)
        for a_, b_ in (((-4, -1), (4, -6)), ((14, -6.5), (20, -3))):
            cv.tline(L(*a_), L(*b_), GLOW_A, inten=g, decal=True)
        # le troisième œil, sur le front
        cv.part(line=False)
        cv.tellipse(L(5, -10.5), 1.2, 1.8, EYE_A, ang=Hd.a, flat=0.8)
        # la couronne : des cornes en éventail derrière le crâne
        for k, (bx, by, a, ln) in enumerate(((5, -10, -1.75, 9), (1, -10, -2.05, 13), (-3, -8, -2.4, 14),
                                             (-6, -4, -2.75, 12), (-6, 0, -3.05, 9))):
            cv.part()
            tip = spike(cv, L(bx, by), Hd.ang(a), ln * Hd.s, 2.0 * Hd.s, pal.horn, curve=0.5)
            if k in (1, 2):
                cv.part(line=False)
                cv.tline(lerp2(L(bx, by), tip, 0.3), lerp2(L(bx, by), tip, 0.7), GLOW_A, inten=g, decal=True)

    def _head_central(self, cv, p, Hd):
        pal = self.pal
        L = Hd.L
        # corne lointaine
        cv.part()
        cv.tchain([L(0, -8), L(-8, -12), L(-15, -11), L(-19, -6)], [3.0, 2.4, 1.6, 0.4], pal.horn_far)
        self._maw(cv, Hd, 24, GLOW_B)
        self._jaw(cv, Hd, [(-5, 2), (10, 3.2), (24, 3.0), (27, 1.0), (27, 5.0), (20, 8.5), (6, 9.5), (-4, 8)], pal.body)
        teeth(cv, Hd, (12, 16, 20, 24.5), 3.0, 2.6, down=False, jaw=True, w=0.9)
        self._skull(cv, Hd, [(-8, -4), (-5, -11), (4, -13), (12, -11.5), (19, -8.5), (25, -5.5), (28.5, -3),
                             (29, 0), (27, 2.4), (18, 3), (4, 3.2), (-7, 3)], pal.body)
        teeth(cv, Hd, (9, 14, 19, 23.5), 3.0, 2.8, down=True, w=0.9)
        cv.part(line=False)
        cv.tpx(L(25, -3.5), GLOW_B, inten=0.7, decal=True)
        cv.part(line=False)
        cv.tpoly([L(5, -8.5), L(16, -7.5), L(16, -3.6), L(6, -4.2)], pal.belly_far, flat=0.1)
        cv.part()
        cv.tpoly([L(1, -13), L(18, -10), L(20, -6.4), L(3, -7.6)], pal.horn, bevel=1.0, base=0.62)
        eye(cv, L(11.5, -5.2), 1.3 * Hd.s, EYE_B, ang=Hd.a - 0.1)
        cv.part(line=False)
        gb = 0.5 + 0.3 * p.glow
        for a_, b_ in (((-5, -2), (5, -7)), ((19, -7.5), (25, -3.5)), ((4, 2.6), (24, 1.8))):
            cv.tline(L(*a_), L(*b_), GLOW_B, inten=gb, decal=True)
        # grosses cornes de bélier, enroulées en arrière, annelées
        cv.part()
        horn = [L(-1, -9), L(-8, -13), L(-13, -10), L(-13, -4), L(-9, -1)]
        cv.tchain(horn, [3.8, 3.3, 2.7, 1.9, 0.6], pal.horn)
        cv.part(line=False)
        for q0, q1 in zip(horn[1:-2], horn[2:-1]):
            cv.tpx(lerp2(q0, q1, 0.5), pal.horn, inten=0.05, decal=True)
        # épines de joue
        cv.part()
        spike(cv, L(-5, 2), Hd.ang(PI - 0.3), 8, 1.8, pal.horn)
        spike(cv, L(-3, 6), Hd.ang(PI - 0.7), 6, 1.5, pal.horn)

    def _head_serpent(self, cv, p, Hd):
        pal = self.pal
        L, JL = Hd.L, Hd.JL
        # collerette (derrière) tendue sur des rayons
        fin(cv, L(-2, -7), L(-2, 6), [L(-12, -18), L(-19, -9), L(-20, 2), L(-13, 13)], pal.memb, GLOW_C,
            scallop=0.35)
        self._maw(cv, Hd, 24, GLOW_C)
        self._jaw(cv, Hd, [(-4, 1.5), (12, 2.4), (25, 2.0), (26, 3.8), (12, 5.6), (-3, 5.4)], pal.body)
        # crochets à venin
        cv.part(line=1)
        for x, ln in ((8, 6.5),):
            cv.tpoly([L(x - 1.1, 2.0), L(x + 1.1, 2.0), L(x + 0.6, 2.0 + ln)], TOOTH, flat=0.85)
        self._skull(cv, Hd, [(-6, -2), (-2, -7), (8, -7.5), (18, -5), (26, -2), (28, 0.5), (26, 2.0), (14, 2.2),
                             (2, 2.4), (-5, 2.6)], pal.body)
        cv.part(line=False)
        cv.tline(L(9, 7.5), L(9, 9), GLOW_C, inten=0.8, decal=False)  # une goutte au bout du crochet
        cv.part()
        cv.tpoly([L(2, -7.5), L(14, -6.2), L(15, -3.8), L(4, -4.4)], pal.horn, bevel=1.0, base=0.62)
        eye(cv, L(10.5, -3.4), 1.25 * Hd.s, EYE_C, ang=Hd.a, slit=pal.dark)
        cv.part(line=False)
        for q in (L(16, -4), L(20, -3), L(6, -6)):
            cv.tpx(q, pal.belly, inten=0.2, decal=True)
        teeth(cv, Hd, (14, 19, 23), 2.0, 1.8, down=True, w=0.6)


def concept():
    return Gigaboss().draw(GPose())


def concept_rows():
    return [[concept()]]
