"""Drakonys : les cinq dragons mini-boss, un par type, chacun lisible par sa silhouette et sa couleur.

* Braise (feu)    : un dragon de feu dressé et fier, le cou long, la tête haute aux cornes couchées en
                    arrière, une crinière de flammes vivantes de la nuque à la queue, des ailes courtes aux
                    membranes ardentes, le ventre de magma, des écailles sombres fendues de lave ; la queue
                    finit en flamme. Il fonce et crache le feu.
* Givre (glace)   : un dragon assis, dressé, aux ailes repliées en manteau de givre, des bois de
                    cristal sur la tête, la queue enroulée devant ses pattes.
* Orage (foudre)  : un dragon volant aux ailes anguleuses grandes ouvertes, jaune rayé de bleu nuit,
                    des cornes en éclair, la queue en lame d'éclair.
* Ronce (plante)  : un dragon au long cou dressé, le dos un buisson fleuri, des bois de bois vivant,
                    des feuilles en guise d'ailes, la queue une liane épineuse terminée d'un bourgeon.
* Abysse (eau)    : un dragon-anguille des grands fonds qui « nage » dans l'air, en S, de larges
                    nageoires, une voile dorsale, un leurre lumineux au bout d'une antenne.

Cadres 160x112 (128x112 comme frost_hydra, et la place de ses coups devant lui), pivot = le
bas-centre de la boîte de collision (BOX), la dernière rangée de pixels est le sol (les volants planent
au-dessus). Chaque dragon est une classe
dont `draw(pose)` dessine une image ; `idle()` (phase 1 : la première image sert de concept) sera
complétée en phase 2 par les autres clips sans rien redessiner.
Étiquettes de parties (`cv.tag`, tools/assetgen/hitparts.py, profil « rig ») : tête, cou, corps,
ailes, pattes, queue, et la partie propre au type. Déterministe."""
import math

from boss_c_common import Pose
from drakonys_common import (MAW, PAL, PI, SOCKET, TAU, TYPES, Head, bezier, blob, bolt, belly_patch, crystal, eye,
                             fin, finish, flame, flap, foot, gait, glow_motes, horn, leaf, lerp2, limb, mat, polar,
                             ring_points, spike, teeth, tube, wave, wing)
from raster import TCanvas

W, H = 160, 112  # 2.155 : 32 px de plus devant la gueule (ses coups et ses souffles), le dessin ne bouge pas
PIVOT = [64, 112]
GROUND = 111.0


class MPose(Pose):
    DEFAULTS = dict(t=0.0, dx=0.0, dy=0.0, tilt=0.0, jaw=0.0, glow=0.6, head=0.0, wing=0.0, tail=0.0,
                    step=None, breath=0.0)


class Miniboss:
    id = ""
    type = ""
    W, H, PIVOT = W, H, PIVOT
    BOX = (36, 64, 92, 112)  # x0, y0, x1, y1 : la boîte de collision proposée (pixels du cadre)
    OFF = (0.0, 0.0)  # décalage du dessin dans le cadre (pour qu'il y tienne en entier)

    def __init__(self):
        self.pal = PAL[self.type]

    def canvas(self, p, center=(64.0, 100.0)):
        return TCanvas(W, H, rot=p.tilt, center=center, offset=(p.dx + self.OFF[0], p.dy + self.OFF[1]))

    def idle(self, n=6):
        return [self.draw(MPose(t=TAU * i / n)) for i in range(n)]

    def concept(self):
        return self.draw(MPose())

    def snout(self, cv, Hd, x, p):
        """Retient la gueule de l'image (après la pose) : là où partent ses tirs et ses souffles."""
        self.mouth = (cv.T(Hd.L(x, 1.5)), Hd.a + p.tilt)


# ====================================================================== Braise (feu)
MAGMA = mat("dk_braisard_magma", TYPES["braisard"]["belly"], emissive=True, th=[0.84, 0.66, 0.46, 0.26])
WING_GLOW = mat("dk_braisard_wing", TYPES["braisard"]["memb"], emissive=True, th=[0.8, 0.64, 0.48, 0.3])


class Braise(Miniboss):
    """Dragon de feu : dressé et fier, le cou long et la tête haute, des cornes en arrière, une crinière de
    flammes vivantes de la nuque à la queue, des ailes courtes aux membranes ardentes, le ventre de magma
    et des écailles sombres fendues de lave ; la queue finit en flamme."""
    id, type = "dragon_braise", "feu"
    BOX = (42, 52, 102, 112)
    OFF = (4.0, 0.0)

    def __init__(self):
        self.pal = PAL["braisard"]

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p)
        b = 1.2 * math.sin(p.t)  # respiration
        seam = (pal.glow, 0.22, 0.55 + 0.3 * p.glow)
        glow_motes(cv, ring_points((70, 30), 8, 34, 8, 11 + int(p.t * 7)), [pal.glow])
        Hd = Head((100, 32 + b * 0.8), 0.2 + p.head, 1.0, jaw=0.3 + 0.7 * p.jaw, hinge=(-2, 3))
        # ---- aile lointaine, pattes lointaines
        cv.tag = "ailes"
        self._wing(cv, p, b, far=True)
        cv.tag = "pattes"
        self._leg_hind(cv, p, far=True)
        self._leg_fore(cv, p, far=True)
        # ---- queue, sa flamme
        cv.tag = "queue"
        tp = bezier((44, 84 + b * 0.4), (28, 96), (15, 102), (12, 85 - 2 * math.sin(p.t)), 12)
        tp = wave(tp, 1.4, p.t, k=3.0)
        n = len(tp)
        tr = [10.0 - 7.5 * (i / (n - 1)) ** 0.9 for i in range(n)]
        cv.tag = "flammes"
        for i in range(1, n - 2, 2):  # la crinière descend sur la queue
            a = math.atan2(tp[i + 1][1] - tp[i][1], tp[i + 1][0] - tp[i][0])
            flame(cv, polar(tp[i], a - PI / 2, tr[i] * 0.4), -PI / 2 - 0.9 + 0.1 * math.sin(p.t + i), 6 + tr[i] * 0.5,
                  2.4, pal, ph=p.t + i, tongues=2, layers=3)
        cv.tag = "queue"
        tube(cv, tp, tr, pal.body, MAGMA, ventral=-1, belly_from=0.45, scute=3.0, texture=4.5, seam=seam, seed=21)
        flame(cv, tp[-1], -1.85 + 0.15 * math.sin(p.t), 17, 5.0, pal, ph=p.t, tongues=3)
        # ---- la crinière du dos (derrière le torse)
        cv.tag = "flammes"
        back = [(80, 56), (73, 59), (66, 62), (59, 65), (52, 68), (45, 72)]
        for k, (x, y) in enumerate(back):
            flame(cv, (x, y + 4 + b), -PI / 2 - 0.75 - 0.05 * k + 0.12 * math.sin(p.t + k), 15 + 4 * (k % 2) - k,
                  4.2, pal, ph=p.t + k * 1.3, tongues=2 + (k % 2))
        # ---- torse : écailles sombres fendues de lave, ventre de magma
        cv.tag = "corps"
        mask = blob(cv, [((62, 80 + b), 21, 13, -0.35), ((78, 69 + b), 13, 15, -0.55), ((48, 83 + b), 13, 12, 0.25)],
                    pal.body, texture=5.0, seam=seam, seed=5)
        belly_patch(cv, mask, (70, 88 + b), 24, 7.5, -0.4, MAGMA, scute=3.5, scute_ang=-0.4)
        # ---- patte arrière proche
        cv.tag = "pattes"
        self._leg_hind(cv, p, far=False)
        # ---- cou : la crinière sur la nuque, le cou, la tête
        ne = Hd.L(-5, -1)
        n0 = (82, 64 + b)
        npts = bezier(n0, (n0[0] + 13, n0[1] - 8), (ne[0] - 9, ne[1] + 14), ne, 9)
        nr = [11.5 - 4.0 * i / (len(npts) - 1) for i in range(len(npts))]
        cv.tag = "flammes"
        for i in range(1, len(npts) - 1):
            a = math.atan2(npts[i + 1][1] - npts[i][1], npts[i + 1][0] - npts[i][0])
            flame(cv, polar(npts[i], a - PI / 2, nr[i] * 0.5), -PI / 2 - 0.85 + 0.12 * math.sin(p.t * 1.3 + i),
                  12 + 3 * (i % 2), 3.8, pal, ph=p.t + i * 0.9, tongues=2 + (i % 2))
        for k, (x, y) in enumerate(((-6, -7), (-7, -1), (-3, -11))):  # sur la nuque
            flame(cv, Hd.L(x, y), Hd.ang(PI + 0.55 - 0.25 * k) + 0.1 * math.sin(p.t + k), 12 + 2 * k, 3.6, pal,
                  ph=p.t * 1.2 + k, tongues=2)
        cv.tag = "cou"
        tube(cv, npts, nr, pal.body, MAGMA, ventral=1, belly_from=0.3, scute=3.0, texture=4.0, seam=seam, seed=9)
        # ---- aile proche (courte, repliée en arrière)
        cv.tag = "ailes"
        self._wing(cv, p, b, far=False)
        cv.tag = "tête"
        self._head(cv, p, Hd)
        self.snout(cv, Hd, 27, p)
        cv.tag = "pattes"
        self._leg_fore(cv, p, far=False)
        return finish(self, cv)

    def _wing(self, cv, p, b, far):
        pal = self.pal
        o = (7.0, -5.0) if far else (0.0, 0.0)
        sh = (72 + o[0], 62 + b + o[1])
        el, wr = (64 + o[0], 44 + b + o[1]), (50 + o[0], 34 + b + o[1])
        tips = [(34 + o[0], 33 + o[1]), (30 + o[0], 45 + o[1]), (36 + o[0], 56 + o[1])]
        root = (56 + o[0], 68 + b + o[1])
        if p.wing:
            el, wr, root, *tips = flap([el, wr, root] + tips, sh, 1.0 - p.wing)
        wing(cv, sh, el, wr, tips, root, WING_GLOW if not far else pal.memb_far, pal.far if far else pal.body,
             claw=pal.claw, bone_r=(3.2, 2.6, 2.0), finger_r=(1.4, 0.5), scallop=0.24, veins=pal.dark, vein_i=0.2)
        cv.part()
        spike(cv, wr, -1.9, 6, 1.8, pal.horn_far if far else pal.horn)

    def _head(self, cv, p, Hd):
        pal = self.pal
        L, JL = Hd.L, Hd.JL
        gl = 0.5 + 0.3 * p.glow
        # corne lointaine, en arrière
        horn(cv, L(0, -10), Hd.ang(-3.1), 22, 2.2, 0.45, pal.horn_far)
        # la gueule ouverte : des braises au fond
        cv.part(line=False)
        cv.tpoly([L(-3, 2), L(27, 1.5), JL(26, 3.5), JL(-3, 4)], MAW, flat=0.3)
        cv.tpoly([L(-3, 2.2), L(16, 2.0), JL(15, 3.6), JL(-3, 3.8)], pal.glow, flat=0.5 + 0.2 * p.glow)
        for k, (x, y) in enumerate(((4, 3), (9, 3.4), (13, 2.8))):
            cv.tdisc(lerp2(L(x, y - 0.6), JL(x, y), 0.5), 0.6, pal.glow, flat=0.95 - 0.1 * k)
        # mâchoire du bas, ses crocs
        cv.part()
        cv.tpoly([JL(-5, 2), JL(10, 3.6), JL(22, 3.4), JL(27, 1.8), JL(27.5, 5), JL(21, 8.5), JL(6, 9.5),
                  JL(-5, 7.5)], pal.body, bevel=1.4, base=0.5)
        belly_patch(cv, cv.pid == cv.cur, JL(12, 8.5), 13, 2.2, Hd.ang(Hd.ja), MAGMA, scute=2.5)
        teeth(cv, Hd, (11, 15, 19, 23), 3.6, 2.8, down=False, jaw=True, w=0.8)
        teeth(cv, Hd, (26,), 3.0, 4.2, down=False, jaw=True, w=1.0)
        # crâne : allongé, le front haut
        cv.part()
        cv.tpoly([L(-7, -4), L(-4, -9.5), L(3, -11.5), L(11, -10.5), L(18, -7.5), L(24, -4.5), L(28, -2), L(29, 0.6),
                  L(27, 2.2), L(16, 2.6), L(4, 2.8), L(-6, 3)], pal.body, bevel=1.8, base=0.62)
        cv.part(line=False)
        cv.tline(L(4, 2.4), L(26, 1.6), pal.glow, inten=gl, decal=True)  # les lèvres rougeoient
        cv.tline(L(-4, -3), L(6, -8), pal.glow, inten=gl - 0.1, decal=True)  # une fente de lave sur la tempe
        cv.tpx(L(26, -2.6), pal.glow, inten=gl + 0.15, decal=True)  # narine fumante
        teeth(cv, Hd, (8, 12, 16, 20, 24), 2.8, 3.0, down=True, w=0.8)
        teeth(cv, Hd, (27,), 2.4, 3.8, down=True, w=0.9)
        # l'œil, étroit et ardent, sous une arcade lourde qui descend vers le museau
        cv.part(line=False)
        cv.tellipse(L(12.5, -5.3), 3.0, 1.4, SOCKET, ang=Hd.ang(0.25), flat=0.4)
        cv.tellipse(L(12.5, -5.1), 2.5, 0.85, pal.eye, ang=Hd.ang(0.25), flat=0.75)
        cv.tdisc(L(13.5, -4.9), 0.6, pal.eye, flat=0.98)
        cv.part()  # l'arcade : une crête sombre qui plonge vers le museau
        cv.tpoly([L(1, -11.8), L(18, -7.4), L(17, -5.0), L(10, -6.4), L(2, -8.8)], pal.dark, bevel=1.0, base=0.7)
        # les cornes : longues, couchées en arrière, la pointe relevée
        horn(cv, L(-3, -8), Hd.ang(-3.25), 26, 2.6, 0.5, pal.horn)
        horn(cv, L(3, -10.5), Hd.ang(-3.0), 18, 2.0, 0.45, pal.horn)
        cv.part(line=False)
        cv.tline(L(-6, -10.5), L(-15, -12.5), pal.glow, inten=gl - 0.1, decal=True)
        # petite corne de nez, pointes de joue
        cv.part()
        spike(cv, L(22, -7), Hd.ang(-1.35), 4.5, 1.6, pal.horn)
        cv.part()
        spike(cv, L(-4, 1), Hd.ang(PI - 0.2), 8, 1.6, pal.horn)
        spike(cv, L(-2, 5), Hd.ang(PI - 0.6), 6, 1.4, pal.horn)

    def _leg_fore(self, cv, p, far):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (6.0, -3.0) if far else (0.0, 0.0)
        fx, fy = gait(p.step, PI if far else 0.0)
        blob(cv, [((82 + ox, 74 + oy), 8.5, 11, -0.3)], m, texture=4.5, seed=23)
        limb(cv, [(84 + ox, 78 + oy), (89 + ox + fx * 0.5, 92 + oy + fy * 0.5), (87 + ox + fx, GROUND - 5 + fy)],
             [8.0, 6.0, 4.8], m, texture=4.0)
        foot(cv, (88 + ox + fx, GROUND - 3.5 + fy), 0.15, m, pal.claw, toes=3, ln=5.0, r=2.4, spread=0.45, curl=0.6,
             claw_ln=3.4)

    def _leg_hind(self, cv, p, far):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (6.0, -3.0) if far else (0.0, 0.0)
        fx, fy = gait(p.step, 0.0 if far else PI)
        blob(cv, [((50 + ox, 86 + oy), 12, 14, -0.5)], m, texture=5.0, seed=19)
        limb(cv, [(53 + ox, 95 + oy), (46 + ox + fx * 0.5, 102 + oy + fy * 0.5), (50 + ox + fx, GROUND - 4 + fy)],
             [7.0, 5.2, 4.4], m, texture=4.0)
        foot(cv, (51 + ox + fx, GROUND - 3.5 + fy), 0.1, m, pal.claw, toes=3, ln=5.0, r=2.4, spread=0.45, curl=0.6,
             claw_ln=3.4)


# ====================================================================== Givre (glace)
class Givre(Miniboss):
    """Dragon de glace assis, dressé comme une statue : ailes repliées en manteau festonné de glaçons,
    bois de cristal, queue enroulée devant les pattes et terminée d'une grappe de cristaux."""
    id, type = "dragon_givre", "glace"
    BOX = (40, 48, 88, 112)

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, center=(60.0, 108.0))
        glow_motes(cv, ring_points((64, 50), 10, 44, 12, 31 + int(p.t * 7)), [pal.glow])
        b = 0.8 * math.sin(p.t)
        g = 0.5 + 0.25 * p.glow
        # ---- aile lointaine (le bout dépasse au-dessus de l'épaule)
        cv.tag = "ailes"
        self._wing(cv, p, far=True, b=b)
        # ---- patte arrière lointaine, patte avant lointaine
        cv.tag = "pattes"
        limb(cv, [(76, 76 + b), (78, 92), (77, GROUND - 3)], [5.0, 4.0, 3.2], pal.far)
        foot(cv, (78, GROUND - 2.5), 0.1, pal.far, pal.claw, toes=3, ln=3.5, r=1.6, spread=0.5, curl=0.5)
        # ---- cou (derrière la tête), cristaux dorsaux du cou
        cv.tag = "cou"
        npts = bezier((64, 66 + b), (60, 48 + b), (68, 36 + b), (80, 34 + b), 9)
        n = len(npts)
        for i in range(1, n - 1, 2):
            a = math.atan2(npts[i + 1][1] - npts[i][1], npts[i + 1][0] - npts[i][0])
            crystal(cv, polar(npts[i], a - PI / 2, 4.0), a - PI / 2 - 0.7, 9 - 0.5 * i, 1.8, pal.horn, pal.glow, g)
        tube(cv, npts, [9.5 - 4.2 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=1, belly_from=0.3,
             scute=3.0, texture=4.5)
        # ---- torse dressé
        cv.tag = "corps"
        mask = blob(cv, [((58, 86 + b * 0.5), 14, 21, 0.3), ((66, 72 + b), 12, 13, 0.0)], pal.body, texture=5.0)
        belly_patch(cv, mask, (70, 82 + b * 0.5), 8, 22, 0.32, pal.belly, scute=3.0, scute_ang=PI / 2 + 0.3)
        # ---- cuisse et patte arrière proche (assise)
        cv.tag = "pattes"
        cv.part()
        cv.tellipse((52, 97), 14, 12, pal.body, ang=-0.3)
        limb(cv, [(58, 104), (66, GROUND - 3)], [5.0, 3.6], pal.body)
        foot(cv, (67, GROUND - 2.5), 0.05, pal.body, pal.claw, toes=3, ln=4.0, r=1.8, spread=0.5, curl=0.5)
        # ---- patte avant proche : droite, posée
        limb(cv, [(70, 74 + b), (74, 91), (73, GROUND - 3)], [5.6, 4.4, 3.4], pal.body)
        foot(cv, (75, GROUND - 2.5), 0.08, pal.body, pal.claw, toes=3, ln=4.0, r=1.8, spread=0.5, curl=0.5)
        # ---- aile proche repliée en manteau
        cv.tag = "ailes"
        self._wing(cv, p, far=False, b=b)
        # ---- tête
        cv.tag = "tête"
        Hd = Head((79, 35 + b), 0.22 + p.head, 1.0, jaw=p.jaw, hinge=(-2, 2.5))
        self._head(cv, p, Hd, g)
        self.snout(cv, Hd, 25, p)
        # ---- queue enroulée devant les pattes
        cv.tag = "queue"
        tp = bezier((44, 104), (26, 112), (56, 114), (94, 108), 12)
        n = len(tp)
        tube(cv, tp, [7.5 - 4.5 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=1, belly_from=0.45,
             scute=3.0, texture=4.0)
        tip = tp[-1]
        for a, ln, wd in ((-0.9, 11, 2.4), (-0.3, 9, 2.0), (-1.5, 8, 1.8), (0.25, 6, 1.6)):
            crystal(cv, tip, a, ln, wd, pal.horn, pal.glow, g)
        return finish(self, cv)

    def _wing(self, cv, p, far, b):
        pal = self.pal
        ox, oy = (9.0, -5.0) if far else (0.0, 0.0)
        memb, bone = (pal.memb_far, pal.far) if far else (pal.memb, pal.body)
        sh = (60 + ox, 66 + oy + b)
        el = (50 + ox, 40 + oy + b)
        wr = (40 + ox * 0.6, 24 + oy + b)
        tips = [(30 + ox * 0.5, 34 + oy), (22 + ox * 0.4, 54 + oy), (22 + ox * 0.4, 76 + oy), (30 + ox * 0.4, 96)]
        root = (44 + ox * 0.4, 96)

        def icicles(a, c):  # le bord de fuite festonné, un glaçon pendu à chaque creux
            m = lerp2(lerp2(a, c, 0.5), wr, 0.12)
            return [m]
        mask = wing(cv, sh, el, wr, tips, root, memb, bone, claw=pal.claw, bone_r=(3.2, 2.5, 1.9),
                    finger_r=(1.4, 0.5), edge=icicles, veins=pal.glow if not far else None, vein_i=0.2)
        if not far:
            for k in range(len(tips) - 1):
                m = lerp2(lerp2(tips[k], tips[k + 1], 0.5), wr, 0.12)
                crystal(cv, m, PI / 2 + 0.9, 7 - k, 1.6, pal.horn, None, facet=False)
            crystal(cv, tips[0], -2.0, 6, 1.6, pal.horn, None, facet=False)
            for t in tips:  # chaque doigt finit en pointe de glace
                crystal(cv, t, math.atan2(t[1] - wr[1], t[0] - wr[0]), 5, 1.4, pal.horn, None, facet=False)
        return mask

    def _head(self, cv, p, Hd, g):
        pal = self.pal
        L, JL = Hd.L, Hd.JL
        # bois de cristal lointains
        crystal(cv, L(-1, -7), Hd.ang(-2.5), 12, 2.0, pal.horn_far, None)
        crystal(cv, L(-4, -4), Hd.ang(-2.9), 8, 1.6, pal.horn_far, None)
        # mâchoire
        cv.part()
        cv.tpoly([JL(-4, 1.5), JL(10, 2.6), JL(22, 2.0), JL(22, 4.2), JL(11, 6.2), JL(-3, 6.0)], pal.body, bevel=1.4,
                 base=0.52)
        belly_patch(cv, cv.pid == cv.cur, JL(9, 6), 12, 2.0, Hd.ang(Hd.ja), pal.belly, scute=2.5)
        teeth(cv, Hd, (12, 17), 2.4, 2.0, down=False, jaw=True, w=0.8)
        # crâne fin, museau long
        cv.part()
        cv.tpoly([L(-6, -2.5), L(-2, -8), L(7, -9.5), L(15, -7), L(22, -3.5), L(25, -0.5), L(24, 2.0), L(16, 2.4),
                  L(4, 2.6), L(-5, 2.6)], pal.body, bevel=1.8, base=0.62)
        cv.part(line=False)
        cv.tpx(L(22.5, -2.5), pal.dark, inten=0.2, decal=True)
        teeth(cv, Hd, (10, 14, 19), 2.4, 2.2, down=True, w=0.8)
        cv.part()
        cv.tpoly([L(1, -9.5), L(13, -8.2), L(14, -5.2), L(3, -6.0)], pal.horn, bevel=1.0, base=0.7)  # arcade de givre
        eye(cv, L(9.5, -4.4), 1.5, pal.eye, ang=Hd.a, fierce=0.0)
        # bois de cristal proches : une branche maîtresse et ses rameaux
        t0 = crystal(cv, L(0, -8), Hd.ang(-2.25), 15, 2.6, pal.horn, pal.glow, g)
        crystal(cv, lerp2(L(0, -8), t0, 0.45), Hd.ang(-1.5), 8, 1.8, pal.horn, pal.glow, g)
        crystal(cv, lerp2(L(0, -8), t0, 0.7), Hd.ang(-2.9), 7, 1.6, pal.horn, None)
        crystal(cv, L(-4, -3), Hd.ang(-2.95), 10, 2.0, pal.horn, None)
        # barbillons de givre sous la mâchoire
        cv.part()
        spike(cv, JL(2, 5.5), Hd.ang(Hd.ja + 2.4), 7, 1.4, pal.horn)


# ====================================================================== Orage (foudre)
def stripes(cv, mask, m, step=7.0, w=2.2, ang=1.2, keep=None):
    """Rayures sombres en biais sur un masque (`keep` : un masque des pixels à garder clairs)."""
    import numpy as np
    ys, xs = np.mgrid[0:cv.h, 0:cv.w]
    t = (xs + 0.5) * math.cos(ang) + (ys + 0.5) * math.sin(ang)
    sel = mask & (np.mod(t + 0.8 * np.sin((ys + 0.5) * 0.35), step) < w)
    if keep is not None:
        sel &= ~keep
    cv.part(line=False)
    cv.put(sel, cv.inten.copy(), m, decal=True)


class Orage(Miniboss):
    """Dragon de foudre en vol : grandes ailes anguleuses ouvertes en V au bord de fuite en zigzag,
    robe jaune rayée de bleu nuit, cornes en éclair, queue terminée d'une lame d'éclair."""
    id, type = "dragon_orage", "foudre"
    BOX = (44, 70, 92, 112)
    OFF = (4.0, 2.0)

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, center=(64.0, 86.0))
        glow_motes(cv, ring_points((64, 60), 20, 56, 16, 47 + int(p.t * 7)), [pal.glow])
        b = 2.0 * math.sin(p.t)
        # ---- aile lointaine (vers le haut à droite, derrière)
        cv.tag = "ailes"
        self._wing(cv, p, b, far=True)
        # ---- pattes lointaines
        cv.tag = "pattes"
        limb(cv, [(60, 92 + b), (66, 100 + b), (62, 106 + b)], [4.0, 3.0, 2.4], pal.far)
        foot(cv, (63, 106.5 + b), 1.0, pal.far, pal.claw, toes=3, ln=3.0, r=1.3, spread=0.5, curl=0.5)
        # ---- queue et sa lame d'éclair
        cv.tag = "queue"
        tp = bezier((48, 88 + b), (30, 98 + b), (16, 96 + b * 0.5), (10, 81 + 2 * math.sin(p.t + 1)), 12)
        tp = wave(tp, 2.0, p.t, k=3.0)
        n = len(tp)
        tube(cv, tp, [7.5 - 5.5 * (i / (n - 1)) ** 0.9 for i in range(n)], pal.body, pal.belly, ventral=-1,
             belly_from=0.45, scute=3.0, stripes=(pal.horn, 6.0, 2.2))
        t0, t1 = tp[-1], tp[-2]
        a = math.atan2(t0[1] - t1[1], t0[0] - t1[0])
        c, s_ = math.cos(a), math.sin(a)

        def Q(u, v):
            return (t0[0] + c * u - s_ * v, t0[1] + s_ * u + c * v)
        cv.part()
        cv.tpoly([Q(-2, 0), Q(3, -5), Q(5, -1), Q(10, -6), Q(9, 1), Q(15, -2), Q(8, 5), Q(6, 1), Q(1, 4)],
                 pal.horn, bevel=1.0, base=0.62)
        cv.part(line=False)
        cv.tline(Q(0, 0), Q(10, -3), pal.glow, inten=0.95, decal=True)
        # ---- torse rayé
        cv.tag = "corps"
        mask = blob(cv, [((62, 87 + b), 19, 10.5, -0.12), ((78, 82 + b), 11, 11, -0.3)], pal.body, texture=5.0)
        bel = belly_patch(cv, mask, (68, 93 + b), 18, 5.5, -0.18, pal.belly, scute=3.0, scute_ang=0.0)
        stripes(cv, mask, pal.horn, keep=bel)
        # ---- cou + tête
        cv.tag = "cou"
        npts = bezier((82, 81 + b), (90, 78 + b), (94, 70 + b), (100, 66 + b), 8)
        n = len(npts)
        for i in range(1, n - 1, 2):  # crête d'épines-éclairs sur la nuque
            aa = math.atan2(npts[i + 1][1] - npts[i][1], npts[i + 1][0] - npts[i][0])
            cv.part()
            spike(cv, polar(npts[i], aa - PI / 2, 3.5), aa - PI / 2 - 0.9, 7 - 0.6 * i, 1.6, pal.horn)
        tube(cv, npts, [8.0 - 3.2 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=1, belly_from=0.35,
             scute=2.8, stripes=(pal.horn, 6.0, 2.0))
        cv.tag = "tête"
        Hd = Head((99, 65 + b), 0.12 + p.head, 1.0, jaw=p.jaw, hinge=(-2, 2.5))
        self._head(cv, p, Hd)
        self.snout(cv, Hd, 23, p)
        # ---- pattes proches (repliées en vol)
        cv.tag = "pattes"
        cv.part()
        cv.tellipse((56, 92 + b), 7, 8, pal.body, ang=-0.5)
        limb(cv, [(58, 96 + b), (54, 103 + b)], [3.6, 2.8], pal.body)
        foot(cv, (55, 104 + b), 0.9, pal.body, pal.claw, toes=3, ln=3.2, r=1.4, spread=0.5, curl=0.5)
        limb(cv, [(80, 88 + b), (85, 95 + b), (89, 96 + b)], [3.6, 2.8, 2.2], pal.body)
        foot(cv, (89.5, 96 + b), 0.4, pal.body, pal.claw, toes=3, ln=2.8, r=1.2, spread=0.55, curl=0.7)
        # ---- aile proche
        cv.tag = "ailes"
        self._wing(cv, p, b, far=False)
        return finish(self, cv)

    @staticmethod
    def _zig(a, c, wr):
        return [lerp2(lerp2(a, c, 0.3), wr, 0.3), lerp2(lerp2(a, c, 0.5), wr, 0.08), lerp2(lerp2(a, c, 0.72), wr, 0.32)]

    def _wing(self, cv, p, b, far):
        pal = self.pal
        f = 0.15 * math.sin(p.t)  # battement lent
        if far:
            sh, el, wr = (76, 77 + b), (72, 48 + b), (66, 14 + b)
            tips = [(46, 2 + b), (32, 12 + b)]
            root = (60, 80 + b)
            memb, bone = pal.memb_far, pal.far
        else:
            sh, el, wr = (70, 79 + b), (58, 52 + b), (48, 20 + b - 6 * f)
            tips = [(26, 6 + b), (8, 28 + b), (6, 52 + b), (22, 72 + b)]
            root = (52, 86 + b)
            memb, bone = pal.memb, pal.body
        if p.wing:  # battement : tout sauf l'épaule s'écrase autour d'elle
            el, wr, root, *tips = flap([el, wr, root] + tips, sh, 1.0 - p.wing)

        def edge(a, c):
            return self._zig(a, c, wr)
        mask = wing(cv, sh, el, wr, tips, root, memb, bone, claw=pal.claw, bone_r=(3.4, 2.6, 2.0),
                    finger_r=(1.5, 0.5), edge=edge)
        if not far:  # des veines électriques dans la membrane, de l'aile vers chaque creux
            cv.part(line=False)
            for k in range(len(tips) - 1):
                m = lerp2(lerp2(tips[k], tips[k + 1], 0.5), wr, 0.12)
                q0 = lerp2(wr, m, 0.25)
                q1 = lerp2(wr, m, 0.55)
                q1 = (q1[0] + 2.5, q1[1] - 1.5)
                q2 = lerp2(wr, m, 0.85)
                cv.tline(q0, q1, pal.glow, inten=0.62, decal=True)
                cv.tline(q1, q2, pal.glow, inten=0.62, decal=True)
            cv.part(line=False)
            cv.tline(lerp2(sh, el, 0.2), el, pal.glow, inten=0.8, decal=True)
            cv.tline(el, lerp2(el, wr, 0.85), pal.glow, inten=0.8, decal=True)
        return mask

    def _head(self, cv, p, Hd):
        pal = self.pal
        L, JL = Hd.L, Hd.JL
        # corne-éclair lointaine
        bolt(cv, [L(-1, -6), L(-7, -10), L(-5, -13), L(-13, -18)], 1.6, pal.horn_far)
        cv.part()
        cv.tpoly([JL(-4, 1.5), JL(10, 2.6), JL(20, 2.2), JL(20, 4.6), JL(10, 6.4), JL(-3, 6.0)], pal.body, bevel=1.4,
                 base=0.52)
        belly_patch(cv, cv.pid == cv.cur, JL(8, 6), 12, 2.2, Hd.ang(Hd.ja), pal.belly, scute=2.5)
        teeth(cv, Hd, (11, 16), 2.4, 2.0, down=False, jaw=True, w=0.8)
        cv.part()
        cv.tpoly([L(-6, -2), L(-2, -8), L(7, -9), L(15, -6.5), L(21, -3), L(23, 0), L(21, 2.2), L(14, 2.4),
                  L(3, 2.6), L(-5, 2.6)], pal.body, bevel=1.8, base=0.62)
        mk = cv.pid == cv.cur
        stripes(cv, mk, pal.horn, step=6.0, w=1.6, ang=1.0)
        cv.part(line=False)
        cv.tpx(L(20.5, -2), pal.dark, inten=0.2, decal=True)
        teeth(cv, Hd, (9, 13, 18), 2.4, 2.2, down=True, w=0.8)
        cv.part()
        cv.tpoly([L(1, -9), L(13, -7.5), L(14, -4.8), L(3, -5.6)], pal.horn, bevel=1.0, base=0.7)
        eye(cv, L(9.5, -4.0), 1.5, pal.eye, ang=Hd.a, fierce=0.0)
        # cornes-éclairs proches : zigzag, cœur électrique
        bolt(cv, [L(0, -7), L(-6, -12), L(-3, -16), L(-12, -23), L(-10, -26)], 2.0, pal.horn, core=pal.glow)
        bolt(cv, [L(-3, -3), L(-10, -4), L(-9, -7), L(-17, -8)], 1.5, pal.horn, core=pal.glow)
        # barbillon d'éclair
        bolt(cv, [JL(0, 5), JL(-4, 9), JL(-1, 10), JL(-5, 14)], 1.1, pal.horn)


# ====================================================================== Ronce (plante)
class Ronce(Miniboss):
    """Dragon-plante au long cou dressé : le dos un buisson de feuilles et de fleurs, des bois de bois
    vivant, deux grandes feuilles en guise d'ailes, la queue une liane épineuse terminée d'un bourgeon."""
    id, type = "dragon_ronce", "plante"
    BOX = (30, 64, 86, 112)

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p)
        glow_motes(cv, ring_points((56, 60), 14, 40, 10, 61 + int(p.t * 7)), [pal.glow])
        b = 0.8 * math.sin(p.t)
        sw = 1.5 * math.sin(p.t)
        # ---- feuille-aile lointaine, pattes lointaines
        cv.tag = "ailes"
        leaf(cv, (72, 74 + b), -1.95 + 0.05 * math.sin(p.t), 34, 8.5, pal.memb_far, pal.dark, curl=-0.6, notch=1)
        cv.tag = "pattes"
        self._leg(cv, (76, 86 + b), (78, GROUND - 3), far=True, ph=(p.step, PI))
        self._leg(cv, (44, 88 + b), (44, GROUND - 3), far=True, ph=(p.step, 0.0))
        # ---- queue-liane épineuse et son bourgeon
        cv.tag = "queue"
        tp = bezier((36, 88 + b), (16, 96), (6, 84), (10 + sw, 66), 14)
        n = len(tp)
        radii = [7.0 - 5.0 * (i / (n - 1)) ** 0.8 for i in range(n)]
        for i in range(2, n - 2, 2):
            a = math.atan2(tp[i + 1][1] - tp[i][1], tp[i + 1][0] - tp[i][0])
            sgn = 1 if (i // 2) % 2 else -1
            cv.part()
            spike(cv, polar(tp[i], a + sgn * PI / 2, radii[i] * 0.7), a + sgn * (PI / 2 + 0.5), 4.5, 1.2, pal.horn)
        tube(cv, tp, radii, pal.body, pal.belly, ventral=-1, belly_from=0.5, scute=3.0, texture=4.0)
        self._bud(cv, tp[-1], math.atan2(tp[-1][1] - tp[-2][1], tp[-1][0] - tp[-2][0]))
        # ---- torse
        cv.tag = "corps"
        mask = blob(cv, [((54, 89 + b), 21, 14, -0.05), ((70, 85 + b), 13, 14, -0.2), ((40, 89 + b), 12, 12, 0.1)],
                    pal.body, texture=5.0)
        belly_patch(cv, mask, (58, 100 + b), 24, 6.5, 0.0, pal.belly, scute=3.2, scute_ang=0.0)
        # ---- pattes proches
        cv.tag = "pattes"
        self._leg(cv, (40, 92 + b), (38, GROUND - 3), far=False, thigh=True, ph=(p.step, PI))
        # ---- cou (long, dressé) et tête
        cv.tag = "cou"
        npts = bezier((72, 82 + b), (86, 74 + b), (80, 50 + b), (90 + sw * 0.5, 42 + b), 10)
        n = len(npts)
        for i in range(1, n - 1, 2):  # petites feuilles le long de la nuque
            a = math.atan2(npts[i + 1][1] - npts[i][1], npts[i + 1][0] - npts[i][0])
            leaf(cv, polar(npts[i], a - PI / 2, 3.0), a - PI / 2 - 0.9, 8, 2.6, pal.memb, pal.dark)
        tube(cv, npts, [9.0 - 3.6 * i / (n - 1) for i in range(n)], pal.body, pal.belly, ventral=1, belly_from=0.3,
             scute=3.0, texture=4.0)
        cv.tag = "tête"
        Hd = Head((89 + sw * 0.5, 42 + b), 0.2 + p.head, 1.2, jaw=p.jaw, hinge=(-2, 2.5))
        self._head(cv, p, Hd)
        self.snout(cv, Hd, 21, p)
        cv.tag = "pattes"
        self._leg(cv, (72, 90 + b), (72, GROUND - 3), far=False, ph=(p.step, 0.0))
        # ---- le buisson du dos : un tertre de mousse, des feuilles, des fleurs, des épines
        cv.tag = "buisson"
        cv.part()
        for (x, y, rx, ry) in ((44, 76, 11, 7), (56, 72, 12, 8), (67, 74, 9, 6), (36, 81, 7, 5)):
            cv.tellipse((x, y + b), rx, ry, pal.memb_far)
        bm = cv.pid == cv.cur
        import numpy as np
        ys, xs = np.nonzero(bm)
        cv.inten[bm] = np.clip(cv.inten[bm] - 0.12 * ((xs * 7 + ys * 3) % 5 == 0), 0, 1)
        for k, (x, y, a, ln) in enumerate(((36, 76, -2.6, 12), (44, 70, -2.0, 13), (54, 66, -1.7, 12),
                                           (64, 68, -1.2, 11), (72, 72, -0.7, 9), (50, 72, -2.3, 9))):
            leaf(cv, (x, y + b), a + 0.06 * math.sin(p.t + k), ln, 3.4, pal.memb, pal.dark, curl=0.4)
        for (x, y, a) in ((40, 73, -2.3), (60, 66, -1.6), (70, 70, -0.9)):
            cv.part()
            spike(cv, (x, y + b), a, 6, 1.6, pal.horn)
        for (x, y, r) in ((47, 69, 3.2), (59, 70, 2.6), (39, 78, 2.4), (66, 74, 2.2)):
            self._flower(cv, (x, y + b), r, p)
        # ---- feuille-aile proche
        cv.tag = "ailes"
        leaf(cv, (66, 76 + b), -2.3 + 0.05 * math.sin(p.t + 0.5), 38, 9.5, pal.memb, pal.dark, curl=-0.5, notch=1)
        return finish(self, cv)

    def _flower(self, cv, c, r, p):
        pal = self.pal
        cv.part()
        for k in range(5):
            a = TAU * k / 5 - PI / 2 + 0.3
            cv.tdisc(polar(c, a, r * 0.8), r * 0.62, pal.glow_o, flat=0.62)
        cv.part(line=False)
        cv.tdisc(c, r * 0.45, pal.eye, flat=0.8)

    def _bud(self, cv, c, a):
        pal = self.pal
        for k, da in enumerate((-0.5, 0.5, 0.0)):
            leaf(cv, c, a + da, 9 if k < 2 else 8, 3.0, pal.memb, pal.dark)
        cv.part()
        cv.tellipse(polar(c, a, 6), 3.4, 4.2, pal.glow_o, ang=a + PI / 2, flat=0.62)
        cv.part(line=False)
        cv.tline(polar(c, a, 4), polar(c, a, 9), pal.glow, inten=0.95, decal=True)

    def _leg(self, cv, top, ft, far, thigh=False, ph=(None, 0.0)):
        pal = self.pal
        m = pal.far if far else pal.body
        ox, oy = (6.0, -3.0) if far else (0.0, 0.0)
        fx, fy = gait(*ph)
        top = (top[0] + ox, top[1] + oy)
        ft = (ft[0] + ox + fx, ft[1] + fy)
        if thigh:
            cv.part()
            cv.tellipse((top[0] + 1, top[1] - 1), 9, 10, m, ang=-0.4)
        mid = ((top[0] + ft[0]) / 2 + 2, (top[1] + ft[1]) / 2)
        limb(cv, [top, mid, ft], [6.0, 4.8, 4.2], m)
        foot(cv, (ft[0] + 1, ft[1] + 0.5), 0.1, m, pal.claw, toes=3, ln=3.6, r=2.0, spread=0.5, curl=0.5)

    def _head(self, cv, p, Hd):
        pal = self.pal
        L, JL = Hd.L, Hd.JL
        # bois lointain
        cv.part()
        cv.tchain([L(-1, -7), L(-6, -14), L(-4, -21)], [1.8, 1.3, 0.6], pal.horn_far)
        # collerette de feuilles derrière la tête
        for k, a in enumerate((-2.7, -3.1, 2.75, 2.35)):
            leaf(cv, L(-4, 0), Hd.ang(a), 10 - k, 3.2, pal.memb, pal.dark)
        cv.part()
        cv.tpoly([JL(-4, 1.5), JL(9, 2.6), JL(18, 2.4), JL(18, 4.4), JL(9, 6.4), JL(-3, 6.0)], pal.body, bevel=1.4,
                 base=0.52)
        belly_patch(cv, cv.pid == cv.cur, JL(7, 6), 11, 2.2, Hd.ang(Hd.ja), pal.belly, scute=2.5)
        cv.part()
        cv.tpoly([L(-6, -2), L(-3, -8.5), L(6, -10), L(14, -7.5), L(19, -3.5), L(21, 0), L(19, 2.4), L(12, 2.6),
                  L(2, 2.8), L(-5, 2.8)], pal.body, bevel=1.8, base=0.62)
        cv.part(line=False)
        cv.tpx(L(18, -2), pal.dark, inten=0.2, decal=True)
        teeth(cv, Hd, (11, 16), 2.6, 1.8, down=True, w=0.7)
        cv.part()
        cv.tpoly([L(0, -9.5), L(12, -8), L(13, -5), L(2, -5.6)], pal.horn, bevel=1.0, base=0.66)
        eye(cv, L(8.5, -4.2), 1.5, pal.eye, ang=Hd.a, fierce=0.0)
        # bois de bois vivant : deux andouillers en arrière, des feuilles et un bourgeon aux pointes
        cv.part()
        main = [L(1, -9), L(-5, -15), L(-12, -17), L(-18, -23)]
        cv.tchain(main, [2.4, 1.9, 1.4, 0.6], pal.horn)
        cv.part()
        cv.tchain([main[1], L(-3, -21), L(-6, -26)], [1.5, 1.1, 0.5], pal.horn)
        leaf(cv, L(-6, -26), Hd.ang(-2.0), 6, 2.2, pal.memb, None)
        leaf(cv, main[3], Hd.ang(-2.6), 6, 2.2, pal.memb, None)
        cv.part()
        cv.tdisc(L(-12, -17), 1.4, pal.glow_o, flat=0.62)
        # crocs qui dépassent, épines de joue
        teeth(cv, Hd, (17,), 2.4, 2.8, down=False, jaw=True, w=0.9)
        cv.part()
        spike(cv, L(-4, 1), Hd.ang(PI - 0.2), 7, 1.6, pal.horn)


# ====================================================================== Abysse (eau)
class Abysse(Miniboss):
    """Dragon-anguille des abysses qui nage dans l'air : corps en S, grandes nageoires pectorales en
    éventail, voile dorsale, nageoire caudale fourchue, taches lumineuses, leurre au bout d'une antenne."""
    id, type = "dragon_abysse", "eau"
    BOX = (44, 66, 92, 112)
    OFF = (4.0, 0.0)

    def draw(self, p):
        pal = self.pal
        cv = self.canvas(p, center=(64.0, 80.0))
        glow_motes(cv, ring_points((60, 70), 16, 50, 14, 73 + int(p.t * 7)), [pal.glow])
        b = 1.6 * math.sin(p.t)
        from boss_a_common import chaikin
        ctrl = [(92, 55), (81, 60), (71, 72), (67, 88), (58, 99), (44, 98), (35, 87), (30, 74), (23, 64), (16, 60)]
        body = chaikin([(x, y + b * (1 - i / 9) - b * 0.4 * (i / 9)) for i, (x, y) in enumerate(ctrl)], 2)
        body = wave(body, 1.4, p.t, k=4.0)
        n = len(body)
        radii = [10.0 - 7.6 * (i / (n - 1)) ** 1.0 for i in range(n)]

        def at(i, side, d):  # un point à `d` px du bord, côté dos (+1) ou ventre (-1)
            q, r = body[i], body[min(n - 1, i + 1)]
            a = math.atan2(r[1] - q[1], r[0] - q[0])
            return polar(q, a + side * PI / 2, radii[i] + d), a
        # ---- voile dorsale (derrière le corps), du cou au creux du S
        cv.tag = "nageoires"
        k0, k1 = 3, 17
        tips = []
        for i in range(k0, k1, 2):
            h = 9 * math.sin(PI * (i - k0 + 1) / (k1 - k0 + 1)) + 3
            q, a = at(i, 1, h)
            tips.append(polar(q, a + PI, 3.0))
        fin(cv, at(k0 - 1, 1, -2)[0], at(k1, 1, -2)[0], tips, pal.memb_far, pal.far, scallop=0.35)
        # ---- nageoire pectorale lointaine
        fin(cv, (84, 62 + b), (80, 66 + b), [(72, 58 + b), (66, 64 + b), (68, 72 + b)], pal.memb_far, pal.far)
        # ---- nageoire caudale fourchue
        t0, t1 = body[-1], body[-4]
        a = math.atan2(t0[1] - t1[1], t0[0] - t1[0])
        fin(cv, polar(t0, a + PI / 2, 3.0), polar(t0, a - PI / 2, 3.0),
            [polar(t0, a + 0.75, 16), polar(t0, a + 0.3, 10), polar(t0, a - 0.2, 10), polar(t0, a - 0.65, 17)],
            pal.memb, pal.far, scallop=0.15)
        # ---- le corps
        cv.tag = "corps"
        mask, u, vn = tube(cv, body, radii, pal.body, pal.belly, ventral=-1, belly_from=0.25, scute=3.0, texture=4.5)
        # taches lumineuses le long du flanc
        cv.part(line=False)
        for i in range(2, n - 2):
            q = body[i]
            a = math.atan2(body[i + 1][1] - q[1], body[i + 1][0] - q[0])
            if i % 3 == 0:
                cv.tdisc(polar(q, a + PI / 2, radii[i] * 0.35), 0.9 if i % 2 else 0.6, pal.glow, flat=0.75,
                         decal=True)
        # ---- tête et leurre
        cv.tag = "tête"
        Hd = Head((93, 55 + b), 0.1 + p.head, 1.0, jaw=max(p.jaw, 0.25), hinge=(-2, 2.5))
        self._head(cv, p, Hd, b)
        self.snout(cv, Hd, 24, p)
        # ---- nageoire pectorale proche (grande, en éventail)
        cv.tag = "nageoires"
        fin(cv, (82, 64 + b), (76, 70 + b), [(62, 62 + b), (56, 70 + b), (58, 80 + b), (66, 84 + b)], pal.memb,
            pal.far, scallop=0.3)
        return finish(self, cv)

    def _head(self, cv, p, Hd, b):
        pal = self.pal
        L, JL = Hd.L, Hd.JL
        # antenne et leurre (derrière le crâne : partent du front, en avant)
        cv.part()
        stalk = bezier(L(4, -8), L(8, -22), L(20, -26), L(24, -16), 8)
        cv.tchain(stalk, [1.4, 1.2, 1.0, 0.9, 0.8, 0.8, 0.7, 0.7], pal.far)
        cv.part()
        cv.tdisc(stalk[-1], 3.4, pal.eye, flat=0.75)
        cv.part(line=False)
        cv.tdisc((stalk[-1][0] - 0.8, stalk[-1][1] - 0.8), 1.6, pal.eye, flat=0.97)
        # mâchoire du bas : large, des aiguilles
        cv.part()
        cv.tpoly([JL(-5, 2), JL(10, 3), JL(22, 3), JL(24, 5), JL(14, 9), JL(-4, 8)], pal.body, bevel=1.4, base=0.52)
        belly_patch(cv, cv.pid == cv.cur, JL(10, 8), 13, 2.6, Hd.ang(Hd.ja), pal.belly, scute=2.5)
        if Hd.jaw > 0.05:
            cv.part(line=False)
            cv.tpoly([L(-2, 2), L(22, 1.5), JL(22, 3.5), JL(-2, 3.5)], pal.memb_far, flat=0.2)
            cv.part(line=False)
            cv.tdisc(L(1, 3), 1.6, pal.glow, flat=0.7)
        teeth(cv, Hd, (6, 10, 14, 18, 21.5), 3.2, 3.0, down=False, jaw=True, w=0.6)
        # crâne : large, front bombé
        cv.part()
        cv.tpoly([L(-7, -2), L(-4, -9), L(5, -11), L(14, -8.5), L(21, -4.5), L(24, -0.5), L(23, 2.0), L(14, 2.4),
                  L(3, 2.6), L(-6, 3)], pal.body, bevel=1.8, base=0.62)
        teeth(cv, Hd, (8, 12, 16, 20), 2.2, 3.2, down=True, w=0.6)
        cv.part()
        cv.tpoly([L(1, -10.5), L(13, -8.5), L(14, -5.6), L(3, -6.4)], pal.horn, bevel=1.0, base=0.62)
        eye(cv, L(10, -4.6), 1.6, pal.eye, ang=Hd.a, fierce=0.0)
        cv.part(line=False)
        for q in (L(4, -3), L(16, -2), L(20, -5)):
            cv.tpx(q, pal.glow, inten=0.8, decal=True)
        # ouïes-nageoires derrière la tête
        fin(cv, L(-4, -6), L(-4, 4), [L(-14, -10), L(-16, -2), L(-13, 6)], pal.memb, pal.far)


BOSSES = [Braise, Givre, Orage, Ronce, Abysse]


def concept_rows():
    """Phase 1 : l'image de repos de chaque mini-boss (deux rangées)."""
    ims = [b().concept() for b in BOSSES]
    return [ims[:3], ims[3:]] if len(ims) > 3 else [ims]
