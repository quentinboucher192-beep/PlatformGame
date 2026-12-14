"""Drakonys : le gigaboss, un dragon des ténèbres à trois têtes.

Un dragon massif à quatre pattes, d'écailles presque noires fendues de lueurs violettes, deux grandes
ailes déchirées à demi ouvertes (des épines à chaque jointure, un crochet au bout de chaque doigt), une
crête d'épines du dos à la queue, la queue terminée d'une lame en fer de lance ; trois cous hérissés
d'épines partent de son poitrail, chacun porte une tête différente qui pourra attaquer seule (parties
de coup séparées, tools/assetgen/hitparts.py, profil « rig »). Chaque tête est menaçante : une
couronne de longues cornes courbes, une arcade lourde qui plonge sur un œil étroit et luisant, la
gueule toujours ouverte en grondement (SNARL), hérissée de longs crocs :

* la tête couronnée (haute, en arrière), le sorcier violet : une couronne de cornes en éventail
  veinées de runes, un troisième œil en fente ; elle lance les sorts (orbes du vide, étoiles noires) ;
* la tête centrale (la plus grosse, en avant), le mordeur : un crâne massif au museau crochu, de
  grosses cornes en arrière, une gueule qui rougeoit de magenta ; elle mord et souffle un rayon d'ombre ;
* la tête serpent (basse, la plus longue), le poison vert : un museau étroit, une collerette d'épines,
  deux paires de crochets qui suintent de venin ; elle frappe en détente et crache du poison.

Cadres 256x192 (comme Pyrrhax), dessiné à l'échelle 1.25 en jeu ; le sol est la dernière rangée,
pivot [128, 192] = le bas-centre de la boîte de collision proposée (corps et pattes, 112x72 :
x 72..184, y 120..192). `draw(pose)` dessine une image ; la pose donne à chaque tête sa position,
son angle et sa mâchoire, pour animer chaque tête seule en phase 2. Déterministe."""
import math

import numpy as np

from boss_c_common import Pose
from drakonys_common import (PAL, PI, SOCKET, TAU, TOOTH, Head, _scales, bezier, blob, belly_patch, fin, finish, flap,
                             foot, glow_motes, horn, lerp2, limb, mat, polar, ring_points, spike, tube, wave, wing)
from raster import TCanvas

W, H = 256, 192
PIVOT = [128, 192]
GROUND = 191.0
BOX = (72, 120, 184, 192)
SHIFT = -8.0  # 2.155 : le dessin recule de 10 px, la place des têtes qui frappent devant lui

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
    "couronnee": ((172.0, 47.0), 0.12, 1.3),
    "centrale": ((196.0, 86.0), 0.2, 1.6),
    "serpent": ((200.0, 136.0), 0.26, 1.3),
}
NECK_BASE = {"couronnee": (150.0, 116.0), "centrale": (160.0, 126.0), "serpent": (160.0, 140.0)}


class GPose(Pose):
    DEFAULTS = dict(t=0.0, dx=0.0, dy=0.0, tilt=0.0, glow=0.6, wing=0.0, air=0.0,
                    heads={"couronnee": (0.0, 0.0, 0.0, 0.15), "centrale": (0.0, 0.0, 0.0, 0.4),
                           "serpent": (0.0, 0.0, 0.0, 0.35)})  # (dx, dy, da, jaw) de chaque tête
# wing : le battement des ailes (0 au repos, 1 à l'horizontale, 1.3 rabattues) ; air : les pattes repliées en vol
SNOUT = {"couronnee": 23.0, "centrale": 29.0, "serpent": 28.0}
SNARL = 0.35


class Gigaboss:
    id = "tricephale"
    W, H, PIVOT, BOX = W, H, PIVOT, BOX

    def __init__(self):
        self.pal = PAL_D

    def idle(self, n=8):
        return [self.draw(GPose(t=TAU * i / n)) for i in range(n)]

    def head(self, p, k):
        (x, y), a, s = HEADS[k]
        dx, dy, da, jaw = p.heads[k]
        # 2.155 : chaque gueule reste ouverte, babines retroussées (SNARL), même au repos
        return Head((x + dx, y + dy), a + da, s, jaw=SNARL + (1.0 - SNARL) * jaw, hinge=(-2, 3))

    def draw(self, p):
        pal = self.pal
        cv = TCanvas(W, H, rot=p.tilt, center=(128.0, 160.0), offset=(p.dx + SHIFT, p.dy))
        self.mouths = {}
        for k in HEADS:  # la gueule de chaque tête (après la pose) : là où partent ses tirs
            Hd = self.head(p, k)
            self.mouths[k] = (cv.T(Hd.L(SNOUT[k], 1.5)), Hd.a + p.tilt)
        b = 1.5 * math.sin(p.t)
        seam = (GLOW_A, 0.16, 0.5 + 0.25 * p.glow)
        # des étincelles du vide autour de lui, le venin qui goutte de la tête serpent (derrière le corps)
        glow_motes(cv, ring_points((120, 70), 20, 90, 26, 97 + int(p.t * 7)), [GLOW_A])
        hb = self.head(p, "serpent")
        glow_motes(cv, [hb.L(22.6, 7.5 + k * 3.0) for k in range(1, 4)], [GLOW_C])
        # ---- aile lointaine
        cv.tag = "ailes"
        self._wing(cv, p, b, far=True)
        # ---- cou et tête couronnée (en arrière)
        self._neck(cv, p, "couronnee", b, [10.0, 6.5], seam)
        cv.tag = "tête couronnée"
        self._head_crowned(cv, p, self.head(p, "couronnee"))
        # ---- queue
        cv.tag = "queue"
        tp = bezier((84, 150 + b * 0.5), (58, 168), (38, 176), (32, 146 + 2 * math.sin(p.t)), 16)
        tp = wave(tp, 2.0, p.t, k=3.0)
        n = len(tp)
        radii = [15.0 - 12.0 * (i / (n - 1)) ** 0.9 for i in range(n)]
        for i in range(1, n - 1):  # une épine à chaque anneau, longue et couchée vers la pointe
            a = math.atan2(tp[i + 1][1] - tp[i][1], tp[i + 1][0] - tp[i][0])
            cv.part()
            ln = 5 + radii[i] * (0.8 if i % 2 else 0.5)
            spike(cv, polar(tp[i], a + PI / 2, radii[i] * 0.6), a + PI / 2 - 0.75, ln, 1.4 + radii[i] * 0.16, pal.horn,
                  curve=0.6)
        tube(cv, tp, radii, pal.body, pal.belly, ventral=-1, belly_from=0.45, scute=4.0, texture=6.0, seam=seam,
             seed=3)
        self._tail_blade(cv, p, tp)
        # ---- pattes lointaines
        cv.tag = "pattes"
        self._leg_hind(cv, p, b, far=True)
        self._leg_fore(cv, p, b, far=True)
        # ---- épines du dos, torse
        cv.tag = "corps"
        for k, (x, y, a, ln) in enumerate(((156, 106, -1.7, 14), (148, 102, -1.85, 20), (140, 100, -1.95, 16),
                                           (131, 99, -2.05, 24), (122, 100, -2.15, 18), (113, 102, -2.25, 24),
                                           (104, 105, -2.35, 17), (95, 110, -2.45, 20), (86, 116, -2.55, 14),
                                           (78, 123, -2.65, 12))):
            cv.part()
            tip = spike(cv, (x, y + 6 + b), a, ln, 3.6 if ln > 16 else 3.0, pal.horn, curve=0.7)
            if ln > 19:  # les grandes épines du dos luisent d'une veine
                cv.part(line=False)
                q = (x, y + 6 + b)
                cv.tline(lerp2(q, tip, 0.2), lerp2(q, tip, 0.6), GLOW_A, inten=0.4 + 0.3 * p.glow, decal=True)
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
        return finish(self, cv)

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
        for i in range(1, n - 1):  # une crête d'épines tout le long du cou, couchées en arrière
            a = math.atan2(pts[i + 1][1] - pts[i][1], pts[i + 1][0] - pts[i][0])
            cv.part()
            spike(cv, polar(pts[i], a - PI / 2, radii[i] * 0.6), a - PI / 2 - 0.85,
                  4 + radii[i] * (0.75 if i % 2 else 0.45), 1.3 + radii[i] * 0.14, pal.horn, curve=0.6)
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
            tips = [(40, 20 - lift), (20, 52 - lift), (18, 88 - lift * 0.5), (32, 118), (56, 136)]
            root = (92, 134 + b)
            memb, bone = pal.memb, pal.body
        if p.wing:
            el, wr, root, *tips = flap([el, wr, root] + tips, sh, 1.0 - p.wing)

        def ragged(a, c):  # un bord de fuite déchiré, des dents irrégulières
            out = []
            for k, t in enumerate((0.22, 0.4, 0.58, 0.78)):
                q = lerp2(a, c, t)
                out.append(lerp2(q, wr, 0.1 + (0.12 if k % 2 else 0.0) + 0.04 * ((k * 7 + int(a[0])) % 3)))
            return out
        wing(cv, sh, el, wr, tips, root, memb, bone, claw=pal.claw, bone_r=(4.2, 3.4, 2.6), finger_r=(1.9, 0.6),
             edge=ragged, veins=GLOW_A if not far else None, vein_i=0.18)
        # des épines aux jointures : coude, poignet, le bord d'attaque et un crochet au bout de chaque doigt
        hm = pal.horn_far if far else pal.horn
        k = 0.8 if far else 1.0
        cv.part()
        spike(cv, el, -2.3, 13 * k, 2.6 * k, hm, curve=0.6)
        spike(cv, wr, -1.9, 16 * k, 3.0 * k, hm, curve=0.6)
        spike(cv, sh, -2.6, 8 * k, 2.4 * k, hm, curve=0.5)
        for t in (0.35, 0.7):
            q = lerp2(el, wr, t)
            spike(cv, q, -2.1, 6 * k, 1.6 * k, hm, curve=0.5)
        for t in tips:
            d = math.atan2(t[1] - wr[1], t[0] - wr[0])
            spike(cv, t, d - 0.6, 4 * k, 1.1 * k, hm, curve=0.8)

    def _leg_fore(self, cv, p, b, far):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (10.0, -4.0) if far else (0.0, 0.0)
        a = p.air  # en vol : la patte avant se replie sous le poitrail, les griffes en avant
        knee = lerp2((160, 162), (166, 150 + b), a)
        ank = lerp2((156, GROUND - 6), (178, 158 + b), a)
        limb(cv, [(152 + ox, 138 + b + oy), (knee[0] + ox, knee[1] + oy), (ank[0] + ox, ank[1] + oy)], [13.0, 9.0, 7.0],
             m, texture=5.0)
        foot(cv, (ank[0] + 2 + ox, ank[1] + 1 + oy), 0.1 + 0.9 * a, m, pal.claw, toes=3, ln=7.0, r=3.4, spread=0.45,
             curl=0.6 + 0.3 * a, claw_ln=5.0)
        if not far:
            cv.part()
            spike(cv, (knee[0] + 2, knee[1] - 2), -0.5, 8, 2.6, pal.horn)

    def _leg_hind(self, cv, p, b, far):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (10.0, -4.0) if far else (0.0, 0.0)
        a = p.air  # en vol : la patte arrière traîne en arrière, les griffes vers le bas
        blob(cv, [((90 + ox, 152 + b + oy), 17, 21, -0.4)], m, texture=6.0, seed=17)
        hock = lerp2((98, 166), (92, 164 + b), a)
        ank = lerp2((88, GROUND - 6), (70, 172 + b), a)
        limb(cv, [(hock[0] + ox, hock[1] + oy), (ank[0] + ox, ank[1] + oy)], [10.0, 7.0], m, texture=5.0)
        foot(cv, (ank[0] + 2 - 4 * a + ox, ank[1] + 1 + oy), 0.05 + 1.1 * a, m, pal.claw, toes=3, ln=7.0, r=3.4,
             spread=0.45, curl=0.6, claw_ln=5.0)

    def _tail_blade(self, cv, p, tp):
        pal = self.pal
        t0, t1 = tp[-1], tp[-3]
        a = math.atan2(t0[1] - t1[1], t0[0] - t1[0])
        c, s = math.cos(a), math.sin(a)

        def Q(u, v):
            return (t0[0] + c * u - s * v, t0[1] + s * u + c * v)
        cv.part()
        # une lame en fer de lance, deux crochets recourbés vers la queue
        cv.tpoly([Q(-3, 0), Q(3, -5), Q(-2, -12), Q(9, -5.5), Q(18, 0), Q(9, 5.5), Q(-2, 12), Q(3, 5)], pal.horn_far,
                 bevel=1.4, base=0.6)
        cv.part()
        spike(cv, Q(-4, -3), a - 2.5, 8, 1.6, pal.horn, curve=0.6)
        spike(cv, Q(-4, 3), a + 2.5, 8, 1.6, pal.horn, curve=-0.6)
        cv.part(line=False)
        cv.tline(Q(0, 0), Q(15, 0), GLOW_A, inten=0.75, decal=True)
        cv.tline(Q(4, -4.5), Q(-1, -11), GLOW_A, inten=0.55, decal=True)
        cv.tline(Q(4, 4.5), Q(-1, 11), GLOW_A, inten=0.55, decal=True)

    # ------------------------------------------------------------ têtes
    def _skull(self, cv, Hd, pts, m, glow, base=0.6, seed=0):
        """Le crâne : écailles fines, quelques fentes qui luisent de la lumière de la tête."""
        cv.part()
        cv.tpoly([Hd.L(*q) for q in pts], m, bevel=1.8, base=base)
        mask = cv.pid == cv.cur
        ys, xs = np.nonzero(mask)
        _scales(cv, mask, xs + 0.5, ys + 0.5, 2.6 * Hd.s, 31 + seed, (glow, 0.12, 0.55))
        return mask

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

    def _fangs(self, cv, Hd, xs, y, ln, down=True, jaw=False, w=0.8):
        """Une rangée de crocs, longs et pointus (`ln` : une longueur par croc, ou la même pour tous)."""
        f = Hd.JL if jaw else Hd.L
        sgn = 1.0 if down else -1.0
        cv.part(line=1)
        for i, x in enumerate(xs):
            n = ln[i] if isinstance(ln, (list, tuple)) else ln
            cv.tpoly([f(x - w, y), f(x + w, y), f(x + 0.35 * sgn, y + sgn * n * 0.6), f(x + 0.15, y + sgn * n)],
                     TOOTH, flat=0.85)

    def _glare(self, cv, Hd, c, m, brow, ln=2.6):
        """Un œil étroit et luisant, en biais, écrasé sous une arcade lourde qui plonge vers le museau."""
        L = Hd.L
        s = Hd.s
        cv.part(line=False)
        cv.tellipse(L(*c), (ln + 0.7) * s, 1.5 * s, SOCKET, ang=Hd.ang(0.28), flat=0.4)
        cv.tellipse(L(c[0], c[1] + 0.2), ln * s, 0.95 * s, m, ang=Hd.ang(0.28), flat=0.5)
        cv.tellipse(L(c[0] + 0.6, c[1] + 0.35), ln * 0.45 * s, 0.5 * s, m, ang=Hd.ang(0.28), flat=0.98)
        cv.part()
        cv.tpoly([L(*q) for q in brow], self.pal.dark, bevel=1.0, base=0.72)

    def _head_crowned(self, cv, p, Hd):
        """Le sorcier : une couronne de longues cornes courbes en éventail, un troisième œil, des runes violettes."""
        pal = self.pal
        L = Hd.L
        g = 0.5 + 0.3 * p.glow
        crown = ((5, -9.5, -1.6, 13, -0.45), (2, -10, -1.95, 17, -0.45), (-1.5, -9, -2.3, 19, -0.4),
                 (-4.5, -7, -2.65, 18, -0.35), (-6.5, -3.5, -2.95, 15, -0.3), (-7, 0, -3.25, 11, -0.25))
        for (bx, by, a, ln, bend) in crown[1::2]:  # la couronne lointaine (décalée)
            horn(cv, L(bx + 1.5, by - 1), Hd.ang(a + 0.12), ln * 0.8 * Hd.s, 1.5 * Hd.s, bend, pal.horn_far)
        self._maw(cv, Hd, 20, GLOW_A)
        self._jaw(cv, Hd, [(-4, 1.5), (10, 2.6), (20, 2.4), (22, 1.0), (22, 4.4), (12, 6.4), (-3, 6.0)], pal.body)
        self._fangs(cv, Hd, (8, 11, 14, 17, 20), 2.4, (2.4, 2.8, 2.8, 2.6, 3.4), down=False, jaw=True)
        cv.part()
        spike(cv, Hd.JL(2, 5.8), Hd.ang(Hd.ja + 2.3), 8 * Hd.s, 1.4 * Hd.s, pal.horn, curve=0.6)  # barbe d'épines
        spike(cv, Hd.JL(8, 6.2), Hd.ang(Hd.ja + 2.0), 6 * Hd.s, 1.2 * Hd.s, pal.horn, curve=0.6)
        self._skull(cv, Hd, [(-7, -2), (-4, -8), (4, -10), (11, -8.5), (17, -5.5), (22, -2.8), (25, -0.5), (24.5, 1.6),
                             (23, 3.4), (21, 2.4), (13, 2.5), (2, 2.8), (-6, 2.8)], pal.body, GLOW_A, seed=1)
        self._fangs(cv, Hd, (6, 9, 12, 15, 18, 21.5), 2.4, (3.2, 2.6, 3.0, 2.6, 3.0, 4.0), down=True)
        cv.part(line=False)
        for a_, b_ in (((-5, -1), (3, -6.5)), ((14, -6.5), (21, -2.5)), ((4, 2.2), (19, 1.8))):
            cv.tline(L(*a_), L(*b_), GLOW_A, inten=g, decal=True)
        self._glare(cv, Hd, (9, -4.6), EYE_A, [(1, -10.2), (14, -7.4), (13.4, -4.4), (7, -5.4), (1, -7.4)])
        # le troisième œil, une fente verticale sur le front
        cv.part(line=False)
        cv.tellipse(L(3.2, -9.2), 0.7, 1.9, EYE_A, ang=Hd.a, flat=0.85)
        # la couronne proche : de longues cornes courbes en éventail, des runes qui luisent
        for k, (bx, by, a, ln, bend) in enumerate(crown):
            tip = horn(cv, L(bx, by), Hd.ang(a), ln * Hd.s, 1.6 * Hd.s, bend, pal.horn)
            if k in (1, 2, 3):
                cv.part(line=False)
                cv.tline(lerp2(L(bx, by), tip, 0.25), lerp2(L(bx, by), tip, 0.55), GLOW_A, inten=g, decal=True)

    def _head_central(self, cv, p, Hd):
        """Le mordeur : un crâne massif, des cornes épaisses en couronne, une gueule béante hérissée de crocs."""
        pal = self.pal
        L = Hd.L
        # cornes lointaines
        horn(cv, L(1, -11.5), Hd.ang(-2.95), 13 * Hd.s, 2.2 * Hd.s, 0.35, pal.horn_far)
        horn(cv, L(5, -12.5), Hd.ang(-2.7), 9 * Hd.s, 1.6 * Hd.s, 0.3, pal.horn_far)
        self._maw(cv, Hd, 24, GLOW_B)
        self._jaw(cv, Hd, [(-5, 2), (10, 3.2), (24, 3.0), (28, 1.2), (28.5, 5.5), (21, 9.5), (6, 10.5), (-4, 8.5)],
                  pal.body)
        self._fangs(cv, Hd, (9, 13, 17, 21, 25.5), 3.0, (3.0, 3.6, 3.2, 3.6, 5.0), down=False, jaw=True, w=0.9)
        cv.part()
        spike(cv, Hd.JL(3, 9.5), Hd.ang(Hd.ja + 2.4), 7 * Hd.s, 1.5 * Hd.s, pal.horn, curve=0.6)
        spike(cv, Hd.JL(10, 10.3), Hd.ang(Hd.ja + 2.0), 5 * Hd.s, 1.2 * Hd.s, pal.horn, curve=0.6)
        self._skull(cv, Hd, [(-8, -4), (-5, -11), (4, -13.5), (12, -12), (19, -9), (25, -6), (28.5, -3.5), (31, -1),
                             (30.5, 1.5), (28.6, 3.8), (26.5, 2.6), (18, 3), (4, 3.2), (-7, 3)], pal.body, GLOW_B,
                    seed=2)
        self._fangs(cv, Hd, (7, 10.5, 14, 17.5, 21, 24.5, 27.5), 2.8, (3.2, 5.2, 3.4, 3.8, 3.4, 3.8, 5.0), down=True,
                    w=0.9)
        cv.part(line=False)
        cv.tpx(L(26, -3.5), GLOW_B, inten=0.7, decal=True)
        gb = 0.5 + 0.3 * p.glow
        for a_, b_ in (((-6, -2), (4, -8)), ((19, -8), (26, -4)), ((4, 2.6), (25, 1.8))):
            cv.tline(L(*a_), L(*b_), GLOW_B, inten=gb, decal=True)
        self._glare(cv, Hd, (11.5, -6.0), EYE_B, [(0, -13.6), (18, -9.4), (17.2, -5.4), (10, -6.6), (1, -9.6)],
                    ln=2.8)
        # la couronne : de grosses cornes courbes, la pointe relevée, et des épines de joue
        horn(cv, L(-6, -6), Hd.ang(-3.2), 10 * Hd.s, 2.0 * Hd.s, 0.25, pal.horn)
        horn(cv, L(-2, -10), Hd.ang(-3.1), 15 * Hd.s, 3.0 * Hd.s, 0.4, pal.horn)
        horn(cv, L(3, -12.5), Hd.ang(-2.85), 11 * Hd.s, 2.2 * Hd.s, 0.35, pal.horn)
        cv.part()
        spike(cv, L(23, -6.5), Hd.ang(-1.25), 6 * Hd.s, 1.6 * Hd.s, pal.horn, curve=0.5)  # corne de nez
        spike(cv, L(-5, 2), Hd.ang(PI - 0.3), 10 * Hd.s, 1.8 * Hd.s, pal.horn, curve=0.5)
        spike(cv, L(-3, 6), Hd.ang(PI - 0.7), 7 * Hd.s, 1.5 * Hd.s, pal.horn, curve=0.5)

    def _head_serpent(self, cv, p, Hd):
        """Le serpent : un museau long et étroit, une collerette d'épines, des crochets qui suintent de venin."""
        pal = self.pal
        L = Hd.L
        # collerette (derrière) tendue sur des rayons qui la dépassent en épines
        rays = [L(-12, -18), L(-19, -9), L(-20, 2), L(-13, 13)]
        fin(cv, L(-2, -7), L(-2, 6), rays, pal.memb, GLOW_C, scallop=0.35)
        base = lerp2(L(-2, -7), L(-2, 6), 0.5)
        cv.part()
        for r in rays:
            d = math.atan2(r[1] - base[1], r[0] - base[0])
            spike(cv, r, d, 6 * Hd.s, 1.0 * Hd.s, pal.horn, curve=0.4)
        horn(cv, L(-1, -7), Hd.ang(-2.6), 13 * Hd.s, 1.4 * Hd.s, -0.3, pal.horn_far)
        self._maw(cv, Hd, 24, GLOW_C)
        self._jaw(cv, Hd, [(-4, 1.5), (12, 2.4), (25, 2.0), (26, 3.8), (12, 5.6), (-3, 5.4)], pal.body)
        self._fangs(cv, Hd, (10, 14, 18, 22), 2.2, 2.2, down=False, jaw=True, w=0.6)
        # deux paires de crochets à venin, longs, une goutte au bout
        cv.part(line=1)
        for x, ln in ((8, 7.5), (22, 5.0)):
            cv.tpoly([L(x - 1.1, 2.0), L(x + 1.1, 2.0), L(x + 0.6, 2.0 + ln)], TOOTH, flat=0.85)
        self._skull(cv, Hd, [(-6, -2), (-2, -7), (8, -7.8), (17, -5.4), (25, -2.4), (28, 0.2), (26.5, 2.0), (14, 2.2),
                             (2, 2.4), (-5, 2.6)], pal.body, GLOW_C, seed=3)
        cv.part(line=False)
        for x, ln in ((8, 7.5), (22, 5.0)):
            cv.tline(L(x + 0.6, 1.5 + ln), L(x + 0.6, 2.8 + ln), GLOW_C, inten=0.8, decal=False)
        self._fangs(cv, Hd, (12, 15, 18, 25), 2.2, 2.2, down=True, w=0.6)
        cv.part(line=False)
        for q in (L(16, -4), L(20, -3), L(6, -6)):
            cv.tpx(q, GLOW_C, inten=0.35, decal=True)
        self._glare(cv, Hd, (10, -3.4), EYE_C, [(2, -7.8), (14.5, -5.8), (14, -3.2), (8, -4.2), (2, -5.4)], ln=2.4)
        cv.part(line=False)
        cv.tline(L(10.2, -4.4), L(10.2, -2.6), pal.dark, inten=0.2, decal=True)  # la pupille en fente
        # la couronne : de longues cornes fines couchées en arrière, des épines sur le crâne
        horn(cv, L(-5, -3), Hd.ang(-3.05), 12 * Hd.s, 1.5 * Hd.s, -0.2, pal.horn)
        horn(cv, L(-2, -6), Hd.ang(-2.8), 17 * Hd.s, 1.8 * Hd.s, -0.3, pal.horn)
        horn(cv, L(3, -7.4), Hd.ang(-2.45), 13 * Hd.s, 1.5 * Hd.s, -0.35, pal.horn)
        cv.part()
        for x, y in ((9, -7.6), (14, -6.4)):
            spike(cv, L(x, y), Hd.ang(-2.1), 4 * Hd.s, 0.9 * Hd.s, pal.horn, curve=0.5)


def concept():
    return Gigaboss().draw(GPose())


def concept_rows():
    return [[concept()]]
