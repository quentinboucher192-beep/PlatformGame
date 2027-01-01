"""Outremonde, les Galeries de poussière (seigneur 1) : Le Cloporte-Roi (120x76, box 60x36), un cloporte de cendre grand comme
une charrette, vu de profil : une carapace en dôme de sept plaques grises qui se chevauchent (chacune son reflet, son bord de
poussière, ses lobes sur le flanc), le cœur de lueur entre deux plaques, une petite tête sous la plaque de devant, un œil
d'encre, deux antennes coudées, deux uropodes à l'arrière et sept paires de pattes courtes. Il frappe de sa carapace
(attack), se roule en boule et roule d'un mur à l'autre (boule : la boule de plaques tourne sous une lumière fixe), se cabre
et retombe pour faire crouler la voûte (seisme). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

GROUND = 76
C, RX, RY = (61, 66), 31, 28           # le dôme : une demi-ellipse
BC, BR = (60, 53), 22                  # la boule


def haut(x):
    """Le haut du dôme au-dessus de x."""
    u = max(-1.0, min(1.0, (x - C[0]) / RX))
    return C[1] - RY * math.sqrt(1 - u * u)


def _dome():
    top = [(x, round(haut(x))) for x in range(30, 94, 4)] + [(93, round(haut(93)))]
    ms = [Pm(ASH[1], [(30, 66)] + top + [(93, 66)], "carapace"),
          Pm(ASH[2], [(30, 66), (31, 60), (93, 60), (93, 66)], "carapace : ombre")]
    bords = [34, 42, 50, 58, 66, 74, 82, 89]
    for k, (xa, xb) in enumerate(zip(bords[:-1], bords[1:])):
        ms.append(Tm(1, ASH[0], [(xa + 2, haut(xa + 2) + 2), ((xa + xb) / 2, haut((xa + xb) / 2) + 1.5), (xb - 2, haut(xb - 2) + 2)], "carapace : reflet"))
        ms.append(Em(ASH[2], xa, 60, xb, 68, "carapace : lobe"))
        ms.append(Tm(1, DUST[2], [(xa + 1, 67), (xb - 1, 67)], "carapace : bord de poussière"))
    for x in bords:
        ms.append(Tm(1, ASH[3], [(x + 1, haut(x + 1) + 1), (x - 1, 56), (x - 2, 66)], "carapace : plaque"))
        ms.append(Tm(1, DUST[3], [(x + 2, haut(x + 2) + 2), (x + 1, haut(x + 1) + 6)], "carapace : poussière"))
    ms.append(Tm(1, DUST[1], [(50, 41), (56, 39)], "carapace : poussière"))
    ms.append(Tm(1, DUST[1], [(70, 40), (74, 41)], "carapace : poussière"))
    return ms


def _pattes(loin):
    ms = []
    for i, x in enumerate(range(38, 90, 8)):
        tag = "patte %d : %s" % (i, "loin" if loin else "près")
        if loin:
            ms.append(Tm(1, ASH[3], [(x + 3, 64), (x + 1, 70), (x + 3, GROUND - 2)], tag))
        else:
            ms += [Tm(2, ASH[3], [(x, 66), (x - 2, 71)], tag), Tm(1, ASH[2], [(x - 2, 71), (x - 1, GROUND - 1)], tag),
                   Em(DUST[2], x - 2, GROUND - 1, x - 1, GROUND - 1, tag)]
    return ms


def _boule():
    ms = [Em(ASH[1], BC[0] - BR, BC[1] - BR, BC[0] + BR, BC[1] + BR, "boule"),
          Em(ASH[2], BC[0] - BR + 6, BC[1] - BR + 8, BC[0] + BR, BC[1] + BR, "boule : ombre")]
    for d in (-17, -11, -5, 5, 11, 17):
        h = math.sqrt(BR * BR - d * d) - 1
        ms.append(Tm(1, ASH[3], [(BC[0] + d, BC[1] - h), (BC[0] + d + 1, BC[1]), (BC[0] + d, BC[1] + h)], "boule : bande"))
        ms.append(Tm(1, DUST[3], [(BC[0] + d + 2, BC[1] - h + 2), (BC[0] + d + 2, BC[1] - h + 6)], "boule : bande"))
    ms += [Em(ASH[0], BC[0] - 14, BC[1] - 18, BC[0] - 2, BC[1] - 10, "boule : reflet"),
           Em(SILK[2], BC[0] - 11, BC[1] - 16, BC[0] - 7, BC[1] - 14, "boule : lustre")]
    return ms


TETE_DESSIN = """
T1 #433e4c 30,62 24,66 20,66 [uropode : loin]
P #433e4c 88,56 97,58 99,64 94,67 88,66 [tête]
T1 #625c6a 90,58 96,59 [tête : reflet]
E #1a1820 92,59 94,61 [tête : oeil]
E #8e96d8 93,59 93,59 [tête : lustre]
T2 #625c6a 97,60 103,54 [antenne : base]
T1 #8a8490 103,54 110,55 113,61 [antenne : fouet]
T1 #433e4c 96,62 102,60 108,62 [antenne : loin]
T2 #625c6a 31,63 24,68 [uropode : près]
T1 #9c8c78 29,64 25,67 [uropode : reflet]
"""

COEUR_DESSIN = """
E #34345a 57,47 65,55 [logement du coeur]
E #c8d0ff 58,48 64,54 [coeur]
E #eef0ff 59,49 59,49 [point blanc]
"""

MARKS_ALL = _pattes(True) + lis(TETE_DESSIN)[:1] + _dome() + lis(TETE_DESSIN)[1:] + _pattes(False) + _boule() + lis(COEUR_DESSIN)
DEPLIE = ("carapace", "tête", "antenne", "uropode") + tuple("patte %d" % i for i in range(7))
TETE = ("tête", "antenne")


def rouler(deg):
    return [("boule : bande", turn(BC, deg))]


def pattes(lift):
    out = []
    for i in range(7):
        dx, dy = lift(i)
        if dx or dy:
            out.append(("patte %d" % i, move(dx, dy)))
    return out


class CloporteRoi(Galerienne):
    ID = "cloporte_roi"
    W, H = 120, 76
    BOX = (30, 40, 90, 76)          # x 30..90, y 40..76 : pivot [60, 76]
    MARKS = MARKS_ALL
    CORPS = ("carapace", "tête", "antenne", "uropode", "logement du coeur", "coeur", "point blanc")

    def f(self, dx=0, dy=0, tilt=0.0, center=None, cut=None, boule=False, **kw):
        """Une image ; `boule` : roulé (la boule montrée, le reste caché), sinon la boule cachée."""
        kw.setdefault("hide", DEPLIE if boule else ("boule",))
        return Galerienne.f(self, dx, dy, tilt, center, cut, **kw)

    def rangees(self):
        def marche(k):
            lift = pattes(lambda i: (1, -2) if (i + k) % 2 == 0 and k % 3 != 2 else (0, 0))
            return dict(dy=(0, -1, 0, 0, -1, 0)[k], moves=lift + [(TETE, move(0, (0, 1, 0, 0, 1, 0)[k]))],
                        add=[poussiere(DUST[2], [(28, GROUND - 1), (34, GROUND - 2)])] if k in (2, 5) else [])

        def armer(t):
            return dict(dx=round(-3 * t), tilt=-4 * t, center=(30, GROUND), moves=[(TETE, turn((90, 62), 10 * t))])

        def frapper(t):
            add = [Tm(1, SILK[1], [(96, 44), (102, 54), (100, 66)], "choc", bare=True), Tm(1, SILK[2], [(100, 40), (106, 52), (104, 66)], "choc", bare=True)] \
                + nuage(DUST[1], (98, 72), 4) if t in (0.0, 0.25) else []
            return dict(dx={0.0: 4, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t], tilt=1 if t <= 0.25 else 0, center=(30, GROUND),
                        moves=[(TETE, turn((90, 62), -8 if t <= 0.5 else 0))], add=add)

        def armer_boule(t):
            if t < 0.75:  # il rentre la tête, se tasse et se courbe
                return dict(moves=[("*", scale((60, GROUND), 1 - 0.12 * t / 0.5, 1 + 0.08 * t / 0.5))] + [(TETE, chain(turn((90, 64), 40 * t), move(-6 * t, 0)))]
                            + [("uropode", turn((31, 63), -40 * t))])
            return dict(boule=True, moves=rouler(30 if t == 0.75 else 75), add=[poussiere(DUST[2], [(40, GROUND - 1), (78, GROUND - 1)])])

        def boule(t):
            add = []
            if t < 1:
                add = nuage(DUST[1], (30 - 4 * t, 70), 4 + 3 * t) + nuage(DUST[2], (40, 72), 3 + 2 * t) + [
                    Tm(1, SILK[2], [(8, 44), (28, 44)], "vitesse", bare=True), Tm(1, SILK[2], [(4, 54), (26, 54)], "vitesse", bare=True),
                    Tm(1, DUST[1], [(10, 64), (30, 64)], "vitesse", bare=True)]
                return dict(boule=True, dx=round(8 - 4 * t), dy=-2 if t == 0.5 else 0, moves=rouler(120 + 45 * 4 * t), add=add)
            return dict(moves=[("*", scale((60, GROUND), 0.94, 1.04))])

        def armer_seisme(t):
            return dict(tilt=-12 * t, center=(32, GROUND), moves=pattes(lambda i: (2 * t, -3 * t) if i >= 4 else (0, 0)) + [(TETE, turn((90, 62), -12 * t))],
                        add=[poussiere(DUST[2], [(28, GROUND - 1), (36, GROUND - 1)])] if t >= 0.5 else [])

        def seisme(t):
            add = []
            if t <= 0.5:
                add += nuage(DUST[1], (22, 72), 5 + 4 * t) + nuage(DUST[1], (98, 72), 5 + 4 * t) + nuage(DUST[0], (60, 74), 3 + 2 * t)
                add += [Tm(1, DUST[2], [(6, GROUND - 1), (20, GROUND - 3), (30, GROUND - 1)], "onde", bare=True),
                        Tm(1, DUST[2], [(90, GROUND - 1), (102, GROUND - 3), (114, GROUND - 1)], "onde", bare=True)]
            if t < 1:
                y = round(10 + 24 * t)
                add += [eclat(DUST[3], (26, y), 0.4, 2), eclat(ASH[1], (54, y + 6), -0.3, 3), eclat(DUST[2], (82, y - 2), 0.2, 2),
                        eclat(ASH[2], (100, y + 4), 0.5, 2)] + poussiere(DUST[1], [(40, y - 4), (70, y + 2), (92, y - 4)])
            return dict(dy=1 if t == 0.0 else 0, moves=[("*", scale((60, GROUND), 1.04 if t == 0 else 1, 0.92 if t == 0 else 1))], add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("boule", armer_boule, boule, "fire"),
                                   ("seisme", armer_seisme, seisme, "fire")],
                          repos=lambda k: dict(moves=[("antenne", turn((97, 60), (0, -4, -6, -4, 0, 2)[k]))]),
                          cri=lambda k: dict(tilt=-6 if 1 <= k <= 4 else 0, center=(32, GROUND),
                                             moves=[(TETE, turn((90, 62), -14 if 1 <= k <= 4 else 0))]))


emit(CloporteRoi, __name__)
