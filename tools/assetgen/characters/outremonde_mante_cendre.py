"""Outremonde, les Galeries de poussière (champion 1) : La Mante de cendre (104x88, box 40x56), une mante religieuse de cendre
tassée, dressée : un long abdomen gris couché en arrière, un corselet étroit, une tête triangulaire et ses deux grands yeux
de lueur froide, deux faux repliées devant elle, quatre pattes fines ; le cœur de lueur dans le corselet, des traînées de
poussière sur l'abdomen. Elle fauche de près (attack), se rue faux levées (faux), lance ses volées et sa pluie de cendre
(cendre), se défait dans le noir et se refait derrière Nova (ombre). Kit om_kit_galeries2."""
from om_kit_galeries2 import *  # noqa: F401,F403

DESSIN = """
T1 #433e4c 44,66 36,76 34,86 [patte : loin]
T1 #433e4c 54,66 62,76 64,86 [patte : loin]
P #625c6a 50,62 38,60 26,64 18,72 20,76 30,74 42,70 52,68 [abdomen]
P #433e4c 20,76 30,74 42,70 52,68 50,66 40,68 28,71 [abdomen : ombre]
T1 #9c8c78 28,66 36,63 [abdomen : poussière]
T1 #9c8c78 24,70 32,68 [abdomen : poussière]
T1 #8a8490 38,62 46,61 [abdomen : reflet]
P #625c6a 50,68 48,60 50,44 56,36 60,38 56,48 56,60 56,68 [corselet]
T1 #8a8490 51,58 53,46 [corselet : reflet]
E #34345a 50,48 56,56 [logement du coeur]
E #c8d0ff 51,49 55,55 [coeur]
E #eef0ff 52,50 52,50 [point blanc]
P #625c6a 56,30 68,32 62,40 56,38 [tête]
T1 #433e4c 61,40 64,41 [tête : mandibule]
E #c8d0ff 64,30 69,35 [tête : oeil]
E #eef0ff 66,31 67,32 [tête : reflet]
T1 #8a8490 58,30 52,20 48,16 [tête : antenne]
T1 #8a8490 60,30 58,20 60,14 [tête : antenne]
T2 #625c6a 56,44 68,52 [faux : bras]
T2 #8a8490 68,52 76,40 [faux : lame]
T1 #e6dccb 69,50 75,42 [faux : fil]
T1 #433e4c 70,48 72,47 [faux : épine]
T1 #433e4c 73,44 75,43 [faux : épine]
T2 #625c6a 54,64 46,74 44,86 [patte : près]
T2 #625c6a 56,64 64,74 70,86 [patte : près]
"""

FAUX = (56, 44)
GROUND = 86


def faux(deg, lame=0):
    out = [("faux", turn(FAUX, deg))]
    return out


class Mante(Galerienne):
    ID = "mante_cendre"
    W, H = 104, 88
    BOX = (32, 30, 72, 86)          # x 32..72, y 30..86 : pivot [52, 86]
    MARKS = lis(DESSIN)
    CORPS = ("abdomen", "corselet", "logement du coeur", "coeur", "point blanc", "tête", "faux")

    def rangees(self):
        def marche(k):
            lift = ("patte : près", "patte : loin")[k // 3]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else 0))] + faux((-4, 0, 4, 4, 0, -4)[k]),
                        add=[poussiere(DUST[2], [(46 if k < 3 else 66, GROUND - 1)])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, moves=faux(-50 * t))

        def frapper(t):
            deg = {0.0: 30, 0.25: 50, 0.5: 50, 0.75: 30, 1.0: 10}[t]
            add = [Tm(1, SILK[1], [(78, 34), (90, 50), (84, 66)], "fauchée", bare=True)] if t in (0.25, 0.5) else []
            return dict(tilt=2 if t <= 0.5 else 0, moves=faux(deg), add=add)

        def armer_faux(t):
            return dict(tilt=-5 * t, dx=-2 * t, moves=faux(-70 * t) + [("*", scale((52, GROUND), 1, 1 - 0.05 * t))])

        def faux_(t):
            add = [poussiere(DUST[2], [(36, GROUND - 1), (42, GROUND - 2), (30, GROUND - 1)])] if t < 0.5 else []
            return dict(tilt=6 - 6 * t, dx=4 - 4 * t, moves=faux(40 - 30 * t), add=add)

        def armer_cendre(t):
            return dict(moves=faux(-30 * t) + [("abdomen", turn((50, 64), -8 * t))], cols={"tête : oeil": GLOW[0]} if t >= 0.75 else {})

        def cendre(t):
            flocons = poussiere(DUST[0], [(round(76 + 12 * t), 30), (round(80 + 14 * t), 36), (round(78 + 10 * t), 24)]) if t < 1 else []
            return dict(moves=faux(20 - 20 * t), add=flocons + [nuage(DUST[1], (74, 32), 4 + 3 * t)[0]] if t < 0.75 else flocons)

        def armer_ombre(t):
            return dict(moves=faux(-20 * t), keep={"*": 1 - 0.5 * t}, add=poussiere(ASH[1], [(40, 50), (62, 40), (48, 70)]))

        def ombre(t):
            if t < 0.5:
                return dict(keep={"*": 0.3 + t}, add=poussiere(ASH[1], [(36, 48), (66, 44), (44, 72), (58, 60)]))
            return dict(moves=faux(40 * (1 - t)), add=poussiere(DUST[2], [(40, GROUND - 1), (64, GROUND - 1)]))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("faux", armer_faux, faux_, "fire"),
                                   ("cendre", armer_cendre, cendre, "fire"), ("ombre", armer_ombre, ombre, "fire")],
                          cri=lambda k: dict(moves=faux(-40 if 1 <= k <= 4 else 0)))


emit(Mante, __name__)
