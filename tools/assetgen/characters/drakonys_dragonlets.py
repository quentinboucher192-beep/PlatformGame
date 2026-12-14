"""Drakonys : les dragonnets, les ennemis ordinaires de la planète, un par type (feu, glace, foudre,
plante, eau). Un même petit corps rond qui vole (grosse tête, œil luisant d'ennemi, ailes battantes,
queue courte) ; le type change la couleur, les ailes (membrane, cristal, membrane rayée d'éclairs,
feuilles, nageoires), la corne et le bout de la queue (flamme, cristal, éclair, bourgeon, nageoire).

Cadres 32x24 comme les chauves-souris de cendre et de givre (ash_wing, frost_wing) : la place des
ailes ouvertes ; boîte de collision 12x12 comme le dragonnet de Pyrrhax (x 10..22, y 10..22), pivot
[16, 22]. Les contours intérieurs n'assombrissent que d'un ton (à cette taille, deux tons brouillent).
`draw(pose)` dessine une image. Déterministe."""
import math

from boss_c_common import Pose
from drakonys_common import (PAL, PI, TAU, Head, blob, bolt, crystal, eye, fin, finish, flame, glow_motes, leaf,
                             limb, polar, spike, tube)
from raster import TCanvas

W, H = 32, 24
PIVOT = [16, 22]
BOX = (10, 10, 22, 22)


class DPose(Pose):
    DEFAULTS = dict(t=0.0, dx=0.0, dy=0.0, tilt=0.0, wing=1.0, jaw=0.0)


class Dragonlet:
    W, H, PIVOT, BOX = W, H, PIVOT, BOX

    def __init__(self, kind):
        self.kind = kind
        self.id = "dragonnet_" + NAMES[kind]
        self.pal = PAL[kind]

    def idle(self, n=6):
        return [self.draw(DPose(t=TAU * i / n, wing=math.cos(TAU * i / n))) for i in range(n)]

    def draw(self, p):
        pal = self.pal
        k = self.kind
        cv = TCanvas(W, H, rot=p.tilt, center=(16.0, 15.0), offset=(p.dx + 2.0, p.dy + 1.0))
        b = 0.6 * math.sin(p.t)
        wl = p.wing  # 1 ailes levées .. -0.5 baissées
        sparks = {"feu": [(5, 9 + b), (24, 4)], "foudre": [(26, 7), (2, 9)], "glace": [(27, 18), (3, 4)],
                  "plante": [(27, 19)], "eau": [(27, 17), (2, 6)]}[k]  # derrière le corps (repère du canevas)
        glow_motes(cv, sparks, [pal.glow])
        # ---- aile lointaine
        self._wing(cv, b, wl, far=True)
        # ---- queue
        tp = [(12.5, 17 + b), (9.5, 19 + b), (6.5, 19 + b), (5.0, 16.8 + b)]
        tube(cv, tp, [2.0, 1.6, 1.1, 0.7], pal.body)
        self._tail_tip(cv, tp[-1], math.atan2(tp[-1][1] - tp[-2][1], tp[-1][0] - tp[-2][0]), p)
        # ---- patte lointaine
        limb(cv, [(17, 18.5 + b), (18.5, 21 + b)], [1.1, 0.9], pal.far)
        # ---- corps rond, ventre clair
        blob(cv, [((15.5, 16 + b), 4.6, 3.9, -0.25)], pal.body)
        cv.part(line=False)
        cv.tellipse((17.2, 17.8 + b), 2.6, 1.7, pal.belly, ang=-0.4, flat=0.62, decal=True)
        if k == "foudre":
            for x in (13.0, 15.5):
                cv.tline((x, 12.5 + b), (x - 1, 15 + b), pal.horn, inten=0.5, decal=True)
        # ---- patte proche
        limb(cv, [(14.5, 19 + b), (14, 21.5 + b)], [1.2, 1.0], pal.body)
        # ---- tête
        self._head(cv, (20.5, 10.5 + b), p)
        # ---- aile proche
        self._wing(cv, b, wl, far=False)
        for pid in cv.part_line:  # contours intérieurs d'un seul ton
            cv.part_line[pid] = min(cv.part_line[pid], 1)
        return finish(self, cv)

    def _head(self, cv, c, p):
        pal, k = self.pal, self.kind
        Hd = Head(c, 0.1, 1.0, jaw=p.jaw, hinge=(0, 1.5))
        self.mouth = (cv.T(Hd.L(6.5, 1.0)), Hd.a + p.tilt)
        L = Hd.L
        # corne / ornement derrière la tête
        if k == "feu":
            cv.part()
            spike(cv, L(-1.5, -2.8), -2.5, 4.0, 1.1, pal.horn)
        elif k == "glace":
            crystal(cv, L(-1, -3), -2.0, 5.5, 1.3, pal.horn, None, facet=False)
            crystal(cv, L(-2.6, -1.6), -2.6, 4.0, 1.0, pal.horn, None, facet=False)
        elif k == "foudre":
            bolt(cv, [L(-1, -2.8), L(-2.8, -4.8), L(-1.6, -5.8), L(-4, -8)], 0.75, pal.horn)
        elif k == "plante":
            leaf(cv, L(-0.5, -3.2), -2.1, 5.5, 1.7, pal.memb, None)
            leaf(cv, L(-1.8, -2.4), -2.9, 4.2, 1.4, pal.memb, None)
        elif k == "eau":
            fin(cv, L(-1.2, -3.2), L(-3.2, -0.5), [L(-4, -6.5), L(-6.5, -3.5)], pal.memb, pal.far)
        cv.part()
        cv.tdisc(L(0, -0.6), 3.6, pal.body)
        cv.tpoly([L(0, -3.4), L(4.8, -2.4), L(6.6, -0.5), L(6.4, 1.5), L(2, 2.4), L(-1, 2.4)], pal.body, bevel=0.8,
                 base=0.62)
        cv.part(line=False)
        cv.tline(L(2.4, 1.3), L(6.0, 0.9), pal.dark, inten=0.2, decal=True)
        if k == "feu":
            cv.tpx(L(6.0, 1.0), pal.glow, inten=0.9, decal=True)
        eye(cv, L(1.8, -1.4), 1.05, pal.eye, ang=Hd.a)

    def _wing(self, cv, b, wl, far):
        pal, k = self.pal, self.kind
        m, bone = (pal.memb_far, pal.far) if far else (pal.memb, pal.body)
        if far:  # l'aile lointaine dépasse derrière, vers le haut à droite
            sh = (17.0, 12.5 + b)
            pts = [sh, (18.5, sh[1] - 7 * wl), (18, sh[1] - 12 * wl), (14.5, sh[1] - 9 * wl),
                   (13.5, sh[1] - 5 * wl), (14.5, sh[1] + 1)]
        else:
            sh = (14.0, 13.0 + b)
            u = wl
            pts = [sh, (13.0, sh[1] - 6 * u), (11.5, sh[1] - 10.5 * u), (4.5, sh[1] - 10 * u), (7.0, sh[1] - 7 * u),
                   (2.0, sh[1] - 5.5 * u), (6.0, sh[1] - 3.0 * u), (3.5, sh[1] + 1.0), (10.0, sh[1] + 1.5)]
        if k == "plante":  # des feuilles
            if far:
                leaf(cv, sh, -1.9, 9.0, 2.4, m, pal.dark)
            else:
                leaf(cv, sh, -2.2 - 0.3 * (1 - wl), 11.0, 3.0, m, pal.dark)
                leaf(cv, (sh[0] - 0.5, sh[1] + 0.5), -2.8 - 0.2 * (1 - wl), 8.5, 2.4, m, pal.dark)
            return
        if k == "eau":  # des nageoires à rayons
            if far:
                fin(cv, sh, (sh[0] - 2, sh[1] + 1), [(sh[0] + 0.5, sh[1] - 8 * wl), (sh[0] - 3, sh[1] - 7 * wl)], m,
                    bone)
            else:
                fin(cv, sh, (sh[0] - 3, sh[1] + 2), [(sh[0] - 2, sh[1] - 10 * wl), (sh[0] - 6, sh[1] - 9 * wl),
                                                     (sh[0] - 10, sh[1] - 6 * wl), (sh[0] - 12, sh[1] - 1)],
                    m, bone, scallop=0.35)
            return
        cv.part()
        cv.tpoly(pts, m, flat=0.76 if not far else 0.45)
        if not far:  # le bord d'attaque (os) et deux doigts
            cv.part(line=False)
            cv.tline(sh, pts[1], bone, inten=0.75, decal=True)
            cv.tline(pts[1], pts[2], bone, inten=0.75, decal=True)
            cv.tline(pts[2], pts[4], m, inten=0.3, decal=True)
            cv.tline(pts[2], pts[6], m, inten=0.3, decal=True)
            if k == "glace":  # des éclats de glace au bout des doigts
                for t in (pts[3], pts[5]):
                    cv.tpx(t, pal.horn, inten=1.0)
            if k == "foudre":
                cv.tline(pts[2], (pts[2][0] - 2.0, pts[2][1] + 3.0), pal.glow, inten=0.95, decal=True)
                cv.tline((pts[2][0] - 2.0, pts[2][1] + 3.0), (pts[2][0] - 0.8, pts[2][1] + 4.5), pal.glow, inten=0.95,
                         decal=True)
                cv.tline((pts[2][0] - 0.8, pts[2][1] + 4.5), (pts[2][0] - 3.0, pts[2][1] + 8), pal.glow, inten=0.95,
                         decal=True)
            if k == "feu":
                cv.tline(pts[3], pts[4], pal.glow, inten=0.5, decal=True)

    def _tail_tip(self, cv, tip, a, p):
        pal, k = self.pal, self.kind
        if k == "feu":
            flame(cv, tip, -2.1, 7.0, 2.2, pal, ph=p.t, tongues=2, layers=3)
        elif k == "glace":
            crystal(cv, tip, a - 0.5, 4.5, 1.2, pal.horn, None, facet=False)
        elif k == "foudre":
            q1 = polar(tip, a - 1.2, 2.4)
            q2 = polar(q1, a + 0.3, 2.0)
            bolt(cv, [tip, q1, q2, polar(q2, a - 1.3, 2.6)], 0.8, pal.horn, core=pal.glow)
        elif k == "plante":
            leaf(cv, tip, a - 0.7, 5.0, 1.8, pal.memb, None)
            cv.part()
            cv.tdisc(polar(tip, a - 0.3, 1.2), 1.0, pal.glow_o, flat=0.62)
        elif k == "eau":
            fin(cv, polar(tip, a + PI / 2, 0.9), polar(tip, a - PI / 2, 0.9),
                [polar(tip, a + 0.9, 4.5), polar(tip, a - 0.7, 4.5)], pal.memb, pal.far, scallop=0.5)


KINDS = ["feu", "glace", "foudre", "plante", "eau"]
NAMES = {"feu": "braise", "glace": "givre", "foudre": "orage", "plante": "ronce", "eau": "abysse"}  # leurs identifiants


def concept_rows():
    return [[Dragonlet(k).draw(DPose()) for k in KINDS]]
