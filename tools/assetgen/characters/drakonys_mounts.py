"""Drakonys : les quatre montures, de petits dragons que Nova apprivoise et chevauche.

* volant   : un mini-dragon ailé (vole, plane) ;
* coureur  : un drake bipède sans ailes, longues pattes arrière (court vite, grand saut) ;
* grimpeur : un drake-gecko aux doigts en ventouses (s'accroche aux murs et aux plafonds) ;
* nageur   : un petit serpent de mer à nageoires (nage, plonge).

Apprivoisées : de bonnes couleurs franches, de grands yeux ronds (pas d'yeux luisants d'ennemi), une
selle de cuir sanglée, une gemme cyan (la technologie de Nova). Chaque monture dessine son corps seul
(`draw`) ; `SEAT` est le point de la selle où se pose la hanche de Nova, et `rider()` dessine Nova
assise (nova_rig, à califourchon, les mains en avant) : en phase 2, le jeu pourra superposer
l'animation de Nova sur celle de la monture. `concept()` assemble les deux pour juger l'échelle.
Déterministe."""
import math

from boss_c_common import Pose
from drakonys_common import (CORE, LEATHER, PAL, PI, STRAP, TAU, Head, bezier, blob, belly_patch, fin, finish, flap,
                             foot, gait, kind_eye, limb, polar, spike, tube, wave, wing)
from raster import TCanvas, paste


class MPose(Pose):
    DEFAULTS = dict(t=0.0, dx=0.0, dy=0.0, tilt=0.0, step=None, wing=0.6, jaw=0.0)


def rider(lean=0.12, bob=0.0):
    """Nova assise à califourchon (32x32, hanche au point (16, 24)) : la jambe proche pliée le long du
    flanc, les mains en avant sur les rênes."""
    from nova_rig import Pose as NPose, draw
    return draw(NPose(hip=(16, 24), lean=lean, bob=bob, foot_f=(18.5, 27.6), foot_b=(18, 27.6), knee_f=1, knee_b=1,
                      hand_f=(20.5, 22), hand_b=(20, 22.5), toe_f=0.5, toe_b=0.5, scarf_ang=3.0, elbow_f=1))


RIDER_HIP = (16, 24)


def saddle(cv, c, ang=0.0, w=6.0, girth=None):
    """Une selle de cuir posée sur le dos en `c` : un pommeau, une sangle sous le ventre (`girth` = le
    point bas de la sangle), une gemme cyan sur le flanc."""
    ca, sa = math.cos(ang), math.sin(ang)

    def S(u, v):
        return (c[0] + u * ca - v * sa, c[1] + u * sa + v * ca)
    if girth is not None:
        cv.part()
        cv.tcapsule(S(0, 1), girth, 1.0, 1.0, STRAP)
    cv.part()
    cv.tpoly([S(-w, -1.5), S(-w + 1, 0.5), S(w - 1, 0.5), S(w, -1.0), S(w + 1, -3.5), S(w - 1.5, -1.5),
              S(-w + 2, -1.5), S(-w - 0.5, -3.5)], LEATHER, bevel=1.0, base=0.6)
    cv.part()
    cv.tpoly([S(-w + 1, 0), S(w - 1, 0), S(w - 2, 3.0), S(-w + 2, 3.0)], LEATHER, bevel=0.8, base=0.45)
    cv.part(line=False)
    cv.tdisc(S(0, 1.6), 1.1, CORE, flat=0.7)


class Mount:
    id = ""
    type = ""
    W = H = 64
    PIVOT = [32, 64]
    SEAT = (32, 32)  # en coordonnées du dessin (avant OFF)
    LEAN = 0.12
    OFF = (0.0, 0.0)  # décalage du dessin dans le cadre

    def canvas(self, p, center):
        return TCanvas(self.W, self.H, rot=p.tilt, center=center, offset=(p.dx + self.OFF[0], p.dy + self.OFF[1]))

    def __init__(self):
        self.pal = PAL[self.type]

    def idle(self, n=6):
        return [self.draw(MPose(t=TAU * i / n)) for i in range(n)]

    def snout(self, cv, Hd, x, p):
        """Retient la gueule de l'image (après la pose) : là où partent ses tirs et ses souffles."""
        self.mouth = (cv.T(Hd.L(x, 1.0)), Hd.a + p.tilt)

    def concept(self):
        p = MPose()
        img = self.draw(p)
        r = rider(self.LEAN)
        paste(img, r, int(self.SEAT[0] + self.OFF[0] - RIDER_HIP[0]), int(self.SEAT[1] + self.OFF[1] - RIDER_HIP[1]))
        return img


# ====================================================================== volant
class Volant(Mount):
    """Mini-dragon ailé, turquoise au ventre crème, ailes orangées ; Nova sur ses épaules, devant les ailes."""
    id, type = "wyverne", "m_volant"
    W, H = 96, 64
    PIVOT = [40, 60]
    SEAT = (44, 33)
    OFF = (2.0, 0.0)

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, (40.0, 40.0))
        b = 1.0 * math.sin(p.t)
        k = 1.0 - (p.wing - 0.6)  # wing : 0.6 au repos (la pose du concept), 1.9 rabattues
        self._wing(cv, b, far=True, k=k)
        # queue terminée d'une petite nageoire en flèche
        tp = wave(bezier((32, 42 + b), (20, 48), (11, 46), (5, 39), 9), 1.2, p.t, k=3.0)
        n = len(tp)
        tube(cv, tp, [5.0 - 3.8 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=-1, belly_from=0.4,
             scute=2.5)
        t0, t1 = tp[-1], tp[-2]
        a = math.atan2(t0[1] - t1[1], t0[0] - t1[0])
        cv.part()
        cv.tpoly([polar(t0, a + PI / 2, 2.5), polar(t0, a, 5.5), polar(t0, a - PI / 2, 2.5), polar(t0, a + PI, 1)],
                 pal.memb, bevel=0.8, base=0.6)
        # pattes lointaines repliées
        limb(cv, [(36, 46 + b), (33, 51 + b)], [2.6, 2.0], pal.far)
        limb(cv, [(50, 45 + b), (54, 49 + b)], [2.4, 1.8], pal.far)
        # torse
        mask = blob(cv, [((40, 40 + b), 13, 8, -0.1), ((50, 37 + b), 7, 7, -0.3)], pal.body, texture=3.5)
        belly_patch(cv, mask, (44, 46 + b), 13, 4.0, -0.15, pal.belly, scute=2.5, scute_ang=0.0)
        # cou et tête
        npts = bezier((52, 36 + b), (58, 34 + b), (60, 26 + b), (64, 22 + b), 7)
        tube(cv, npts, [6.0, 5.6, 5.0, 4.6, 4.2, 4.0, 3.8], pal.body, pal.belly, ventral=1, belly_from=0.3, scute=2.5)
        Hd = Head((64, 22 + b), 0.15, 1.0, jaw=p.jaw, hinge=(-1, 2))
        self._head(cv, Hd)
        self.snout(cv, Hd, 12, p)
        # pattes proches repliées
        limb(cv, [(34, 45 + b), (31, 51 + b)], [3.0, 2.2], pal.body)
        foot(cv, (31, 51.5 + b), 1.2, pal.body, pal.claw, toes=3, ln=2.2, r=1.0, spread=0.5, curl=0.4, claw_ln=1.6)
        limb(cv, [(52, 44 + b), (56, 48 + b)], [2.6, 2.0], pal.body)
        foot(cv, (56.5, 48.5 + b), 0.6, pal.body, pal.claw, toes=3, ln=2.0, r=0.9, spread=0.5, curl=0.5, claw_ln=1.5)
        saddle(cv, (self.SEAT[0], self.SEAT[1] + 2 + b), -0.12, 5.5, girth=(45, 47 + b))
        self._wing(cv, b, far=False, k=k)
        return finish(self, cv)

    def _wing(self, cv, b, far, k=1.0):
        pal = self.pal
        if far:
            sh, el, wr, tips, root = (36, 36 + b), (36, 20 + b), (34, 8 + b), [(24, 2), (18, 10)], (32, 40 + b)
            m, bone = pal.memb_far, pal.far
        else:
            sh, el, wr = (34, 37 + b), (26, 22 + b), (20, 10 + b)
            tips, root = [(8, 4), (2, 16), (6, 28), (16, 36)], (28, 42 + b)
            m, bone = pal.memb, pal.body
        if k != 1.0:
            el, wr, root, *tips = flap([el, wr, root] + tips, sh, k)
        wing(cv, sh, el, wr, tips, root, m, bone, claw=pal.claw, bone_r=(2.2, 1.8, 1.4), finger_r=(1.0, 0.4),
             scallop=0.2)

    def _head(self, cv, Hd):
        pal = self.pal
        L = Hd.L
        cv.part()
        cv.tchain([L(0, -4), L(-4, -8), L(-8, -9)], [1.4, 1.0, 0.4], pal.horn)
        cv.part()
        cv.tpoly([Hd.JL(-2, 1), Hd.JL(7, 1.6), Hd.JL(11, 1.4), Hd.JL(10, 3.4), Hd.JL(4, 4.2), Hd.JL(-2, 4)],
                 pal.body, bevel=1.0, base=0.55)
        cv.part()
        cv.tellipse(L(3, -1.5), 5.0, 4.4, pal.body)
        cv.tpoly([L(3, -5), L(9, -3.4), L(12, -1), L(12, 1.4), L(6, 1.8), L(2, 1.8)], pal.body, bevel=1.2, base=0.62)
        cv.part(line=False)
        cv.tpx(L(10.5, -1.4), pal.dark, inten=0.2, decal=True)
        kind_eye(cv, L(4.2, -1.6), 1.9)
        cv.part()
        cv.tchain([L(1, -4.5), L(-3, -9), L(-7, -11)], [1.5, 1.1, 0.4], pal.horn)
        cv.part()
        spike(cv, L(-1, 0), Hd.ang(PI - 0.3), 4, 1.0, pal.memb)


# ====================================================================== coureur
class Coureur(Mount):
    """Drake bipède sans ailes, orange sable rayé de brun : de longues pattes arrière de coureur, de petits
    bras, une queue de balancier ; Nova en selle au-dessus des hanches."""
    id, type = "drake_coureur", "m_coureur"
    W, H = 88, 64
    PIVOT = [34, 64]
    SEAT = (29, 30)
    OFF = (4.0, 0.0)
    LEAN = 0.18

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, (30.0, 50.0))
        b = 0.8 * math.sin(p.t)
        G = 63.0
        # patte arrière lointaine
        self._leg(cv, (26, 38 + b), far=True, st=(p.step, PI))
        # queue de balancier (droite, à l'horizontale)
        tp = wave(bezier((20, 36 + b), (12, 36), (6, 34), (1, 31), 8), 0.8, p.t, k=3.0)
        n = len(tp)
        tube(cv, tp, [5.5 - 4.3 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=-1, belly_from=0.45,
             scute=2.5, stripes=(pal.dark, 5.0, 1.6))
        # torse
        mask = blob(cv, [((30, 36 + b), 11, 7.5, -0.15), ((38, 33 + b), 7, 7, -0.4), ((23, 37 + b), 7, 6.5, 0.1)],
                    pal.body, texture=3.5)
        belly_patch(cv, mask, (34, 42 + b), 11, 3.5, -0.2, pal.belly, scute=2.5, scute_ang=0.0)
        from drakonys_minibosses import stripes
        stripes(cv, mask, pal.dark, step=6.0, w=1.6, ang=1.35)
        # cou et tête
        npts = bezier((40, 32 + b), (45, 28 + b), (46, 20 + b), (50, 16 + b), 7)
        tube(cv, npts, [5.5, 5.0, 4.6, 4.2, 4.0, 3.8, 3.6], pal.body, pal.belly, ventral=1, belly_from=0.3, scute=2.5)
        Hd = Head((50, 16 + b), 0.18, 1.0, jaw=p.jaw, hinge=(-1, 2))
        self._head(cv, Hd)
        self.snout(cv, Hd, 13, p)
        # petits bras
        limb(cv, [(41, 37 + b), (44, 41 + b), (47, 40 + b)], [2.0, 1.5, 1.2], pal.body)
        foot(cv, (47.5, 40 + b), 0.3, pal.body, pal.claw, toes=2, ln=1.6, r=0.8, spread=0.6, curl=0.8, claw_ln=1.4)
        # patte arrière proche
        self._leg(cv, (25, 38 + b), far=False, st=(p.step, 0.0))
        saddle(cv, (self.SEAT[0], self.SEAT[1] + 2 + b), -0.12, 5.5, girth=(31, 43 + b))
        # crête de plumes-écailles sur la nuque
        return finish(self, cv)

    def _leg(self, cv, hip, far, st=(None, 0.0)):
        pal = self.pal
        m = pal.far if far else pal.body
        ox = 4.0 if far else 0.0
        fx, fy = gait(*st, stride=6.0, lift=6.0)  # une grande foulée de coureur
        hip = (hip[0] + ox, hip[1] - (1.5 if far else 0))
        cv.part()
        cv.tellipse((hip[0] + 1, hip[1] + 3), 6.5, 8, m, ang=-0.5)
        knee = (hip[0] + 5 + fx * 0.3, hip[1] + 10 + fy * 0.3)
        ankle = (hip[0] - 1 + fx * 0.7, hip[1] + 19 + fy * 0.8)
        limb(cv, [knee, ankle, (hip[0] + 1 + fx, 61 + fy)], [3.4, 2.2, 1.8], m)
        foot(cv, (hip[0] + 1.5 + fx, 61.5 + fy), 0.0 - 0.06 * fy, m, pal.claw, toes=3, ln=3.0, r=1.2, spread=0.45,
             curl=0.5, claw_ln=1.8)

    def _head(self, cv, Hd):
        pal = self.pal
        L = Hd.L
        cv.part()
        cv.tchain([L(0, -4), L(-5, -6), L(-9, -5)], [1.3, 0.9, 0.4], pal.horn_far)
        cv.part()
        cv.tpoly([Hd.JL(-2, 1), Hd.JL(8, 1.6), Hd.JL(12, 1.4), Hd.JL(11, 3.6), Hd.JL(4, 4.4), Hd.JL(-2, 4)],
                 pal.body, bevel=1.0, base=0.55)
        cv.part()
        cv.tellipse(L(3, -1.5), 4.8, 4.2, pal.body)
        cv.tpoly([L(3, -5), L(10, -3.6), L(13, -1.2), L(13, 1.4), L(6, 1.8), L(2, 1.8)], pal.body, bevel=1.2, base=0.62)
        cv.part(line=False)
        cv.tpx(L(11.5, -1.6), pal.dark, inten=0.2, decal=True)
        kind_eye(cv, L(4.4, -1.6), 1.8)
        # deux cornes en arrière et une crête
        cv.part()
        cv.tchain([L(1, -4.5), L(-4, -7), L(-9, -7)], [1.4, 1.0, 0.4], pal.horn)
        for k, (x, y, a) in enumerate(((-2, -2, PI - 0.5), (-3, 1, PI - 0.2))):
            cv.part()
            spike(cv, L(x, y), Hd.ang(a), 4.5 - k, 1.0, pal.dark)


# ====================================================================== grimpeur
class Grimpeur(Mount):
    """Drake-gecko vert pomme tacheté de rose : bas et long, pattes écartées aux doigts en ventouses,
    collerette et crête roses, queue enroulée ; Nova couchée en selle sur son dos."""
    id, type = "drake_grimpeur", "m_grimpeur"
    W, H = 96, 48
    PIVOT = [38, 48]
    SEAT = (36, 30)
    LEAN = 0.2

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, (38.0, 40.0))
        b = 0.5 * math.sin(p.t)
        G = 46.5
        # pattes lointaines (écartées)
        self._leg(cv, (50, 37 + b), (58, G), 0.3, far=True, st=(p.step, PI))
        self._leg(cv, (26, 38 + b), (18, G), PI - 0.3, far=True, st=(p.step, 0.0))
        # queue enroulée en spirale
        pts = [(22, 37 + b)]
        x, y, a = 22.0, 37.0 + b, PI - 0.15
        for i in range(18):
            ln = 2.4 * (1.0 - i / 26)
            a += 0.1 + 0.035 * i
            x, y = x + math.cos(a) * ln, y + math.sin(a) * ln
            pts.append((x, y))
        n = len(pts)
        tube(cv, pts, [4.6 - 3.6 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=-1, belly_from=0.45,
             scute=2.5)
        # torse : long et plat, taches roses
        mask = blob(cv, [((38, 37 + b), 15, 6, 0.0), ((50, 36 + b), 7, 5.5, -0.15), ((26, 37.5 + b), 7, 5.5, 0.1)],
                    pal.body, texture=3.0)
        belly_patch(cv, mask, (40, 42 + b), 16, 2.6, 0.0, pal.belly, scute=2.5, scute_ang=0.0)
        cv.part(line=False)
        for (x, y, r) in ((30, 34, 1.4), (38, 33, 1.1), (45, 34.5, 1.3), (24, 36, 1.0), (34, 37, 0.9)):
            cv.tdisc((x, y + b), r, pal.memb, flat=0.7, decal=True)
        # crête dorsale rose
        for k, x in enumerate((24, 28, 42, 46, 50)):
            cv.part()
            spike(cv, (x, 32 + b - 0.5 * (k % 2)), -1.9, 3.0, 1.3, pal.memb)
        # cou court et tête plate, collerette
        Hd = Head((57, 34 + b), 0.05, 1.0, jaw=p.jaw, hinge=(-1, 2))
        self._head(cv, Hd)
        self.snout(cv, Hd, 14, p)
        # pattes proches (écartées, ventouses)
        self._leg(cv, (49, 39 + b), (56, G), 0.25, far=False, st=(p.step, 0.0))
        self._leg(cv, (27, 40 + b), (19, G), PI - 0.25, far=False, st=(p.step, PI))
        saddle(cv, (self.SEAT[0], self.SEAT[1] + 1.5 + b), 0.0, 5.0, girth=(37, 42 + b))
        return finish(self, cv)

    def _leg(self, cv, top, ft, toe_ang, far, st=(None, 0.0)):
        pal = self.pal
        m = pal.far if far else pal.body
        fx, fy = gait(*st, stride=3.0, lift=2.5)
        ft = (ft[0] + fx, ft[1] + fy)
        if far:
            top, ft = (top[0] + 3, top[1] - 2), (ft[0] + 3, ft[1] - 1.5)
        knee = ((top[0] + ft[0]) / 2 + (2 if ft[0] > top[0] else -2), top[1] - 3)
        limb(cv, [top, knee, (ft[0], ft[1] - 2)], [2.8, 2.2, 1.7], m)
        cv.part()
        for k in range(4):  # quatre doigts en éventail, terminés de ventouses
            q = polar((ft[0], ft[1] - 1.5), toe_ang + (k - 1.5) * 0.45, 3.0)
            q = (q[0], min(ft[1], q[1]))
            cv.tcapsule((ft[0], ft[1] - 1.5), q, 0.8, 0.7, m)
            cv.tdisc(q, 1.1, pal.claw, flat=0.6)

    def _head(self, cv, Hd):
        pal = self.pal
        L = Hd.L
        fin(cv, L(-3, -4), L(-3, 4), [L(-7, -9), L(-10, -3), L(-10, 3), L(-6, 8)], pal.memb, pal.claw, scallop=0.3)
        cv.part()
        cv.tellipse(L(-2, 0), 5.0, 4.4, pal.body)
        cv.part()
        cv.tpoly([Hd.JL(-2, 1), Hd.JL(8, 1.6), Hd.JL(13, 1.2), Hd.JL(12, 3.2), Hd.JL(4, 4.0), Hd.JL(-2, 3.8)],
                 pal.belly, bevel=1.0, base=0.6)
        cv.part()
        cv.tpoly([L(-1, -4.5), L(7, -4.2), L(12, -2.2), L(14, 0), L(13, 1.4), L(4, 1.8), L(-2, 1.8)], pal.body,
                 bevel=1.2, base=0.62)
        cv.part(line=False)
        cv.tline(L(4, 1.4), L(12, 1.0), pal.dark, inten=0.2, decal=True)  # le sourire
        kind_eye(cv, L(3.5, -3.6), 2.2, look=(0.6, 0.2))


# ====================================================================== nageur
class Nageur(Mount):
    """Petit serpent de mer bleu au ventre crème, nageoires et oreilles-nageoires orangées : le cou dressé
    devant, le dos ondulant ; Nova en selle derrière le cou."""
    id, type = "drake_nageur", "m_nageur"
    W, H = 104, 48
    PIVOT = [44, 48]
    SEAT = (46, 29)
    OFF = (5.0, 0.0)
    LEAN = 0.08

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, (40.0, 36.0))
        b = 0.8 * math.sin(p.t)
        from boss_a_common import chaikin
        ctrl = [(66, 16), (62, 24), (56, 32), (46, 35), (36, 34), (28, 38), (20, 42), (12, 40), (5, 33)]
        body = chaikin([(x, y + b * (0.4 + 0.6 * math.sin(p.t + i * 0.8)) * (i / 8)) for i, (x, y) in enumerate(ctrl)],
                       2)
        n = len(body)
        radii = [5.6 - 3.6 * (i / (n - 1)) ** 1.2 for i in range(n)]
        # nageoire pectorale lointaine
        fin(cv, (54, 37), (50, 38), [(56, 44), (50, 46), (46, 43)], pal.memb_far, pal.far)
        # nageoire caudale
        t0, t1 = body[-1], body[-4]
        a = math.atan2(t0[1] - t1[1], t0[0] - t1[0])
        fin(cv, polar(t0, a + PI / 2, 1.5), polar(t0, a - PI / 2, 1.5),
            [polar(t0, a + 0.8, 8), polar(t0, a + 0.1, 5), polar(t0, a - 0.7, 8)], pal.memb, pal.far, scallop=0.4)
        # crête dorsale (petite voile) sur la queue
        tips = []
        for i in range(n // 2, n - 4, 2):
            q, r_ = body[i], body[i + 1]
            aa = math.atan2(r_[1] - q[1], r_[0] - q[0])
            tips.append(polar(q, aa + PI / 2 - 0.3, radii[i] + 3.5))
        fin(cv, body[n // 2 - 1], body[n - 4], tips, pal.memb, pal.far, scallop=0.35)
        tube(cv, body, radii, pal.body, pal.belly, ventral=-1, belly_from=0.3, scute=2.5, texture=3.0)
        cv.part(line=False)
        for i in range(4, n - 4, 3):  # des taches claires sur le dos
            q, r_ = body[i], body[i + 1]
            aa = math.atan2(r_[1] - q[1], r_[0] - q[0])
            cv.tdisc(polar(q, aa + PI / 2, radii[i] * 0.45), 0.8, pal.belly, flat=0.8, decal=True)
        Hd = Head((66, 15 + b * 0.3), -0.05, 1.0, jaw=p.jaw, hinge=(-1, 2))
        self._head(cv, Hd)
        self.snout(cv, Hd, 11, p)
        # nageoire pectorale proche
        fin(cv, (52, 37), (46, 38), [(54, 45), (48, 47), (43, 44)], pal.memb, pal.far)
        saddle(cv, (self.SEAT[0], self.SEAT[1] + 2), -0.05, 5.0, girth=(46, 38.5))
        return finish(self, cv)

    def _head(self, cv, Hd):
        pal = self.pal
        L = Hd.L
        # oreilles-nageoires
        fin(cv, L(-2, -3), L(0, -5), [L(-6, -11), L(-9, -7), L(-8, -3)], pal.memb, pal.far)
        cv.part()
        cv.tpoly([Hd.JL(-2, 1), Hd.JL(6, 1.6), Hd.JL(10, 1.4), Hd.JL(9, 3.4), Hd.JL(3, 4.0), Hd.JL(-2, 3.8)],
                 pal.belly, bevel=1.0, base=0.6)
        cv.part()
        cv.tellipse(L(2, -1.5), 5.0, 4.6, pal.body)
        cv.tpoly([L(2, -5), L(8, -3.4), L(11, -1), L(11, 1.4), L(5, 1.8), L(1, 1.8)], pal.body, bevel=1.2, base=0.62)
        cv.part(line=False)
        cv.tpx(L(9.5, -1.6), pal.dark, inten=0.2, decal=True)
        kind_eye(cv, L(3.4, -1.8), 2.0)
        cv.part()
        cv.tdisc(L(-1, -6), 1.2, pal.memb, flat=0.7)  # une petite perle sur le front
        cv.part()
        spike(cv, L(-1, 1), Hd.ang(PI - 0.2), 4.5, 1.0, pal.memb)


MOUNTS = [Volant, Coureur, Grimpeur, Nageur]


def concept_rows():
    ims = [m().concept() for m in MOUNTS]
    return [ims[:2], ims[2:]]
