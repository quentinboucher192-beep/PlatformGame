"""Outremonde, les Cavernes de cristal (seigneur 4) : Le Druse-Roi (136x100, box 60x52), une druse lourde qui porte sa couronne
de pointes comme un roi. Un corps massif de roche des cavernes sur deux jambes courtes, un manteau de druses d'améthyste sur les
épaules, une couronne de hautes pointes de quartz et d'améthyste sur la tête, deux yeux de plasma, un sceptre de roche coiffé
d'une grosse pointe de quartz dans sa main avant ; le cœur d'améthyste dans la poitrine. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2e2a44 52,84 50,92 62,92 62,84 [pied : gauche]
P #2e2a44 74,84 74,92 86,92 84,84 [pied : droit]
P #45405f 42,84 44,60 52,52 84,52 92,60 94,84 [corps]
P #625e84 44,82 46,62 52,55 62,55 56,64 54,82 [corps : clair]
T1 #8a86a8 46,62 52,56 [corps : arête]
P #6440a6 42,62 40,52 48,48 54,56 [manteau : gauche]
P #9468d6 44,56 46,44 50,54 [manteau : pointe]
P #6440a6 82,56 88,48 96,52 94,62 [manteau : droit]
P #c9a2f2 88,54 92,42 94,54 [manteau : pointe droite]
P #45405f 56,52 58,40 78,40 80,52 [tête]
E #f24fc8 62,44 64,46 [oeil]
E #f24fc8 72,44 74,46 [oeil droit]
P #9ef0f6 56,40 58,26 62,40 [couronne : une]
P #c9a2f2 62,40 66,22 70,40 [couronne : deux]
P #e6fcff 68,40 72,20 76,40 [couronne : trois]
P #9468d6 74,40 78,28 80,40 [couronne : quatre]
E #a8288c 62,62 74,74 [logement du coeur]
E #f24fc8 63,63 73,73 [coeur]
E #fff0fb 65,64 66,65 [point blanc]
T3 #2e2a44 94,88 100,46 [sceptre : manche]
P #9ef0f6 96,48 100,32 106,48 100,52 [sceptre : pointe]
P #2a8aa6 100,32 106,48 100,52 [sceptre : ombre]
T3 #45405f 90,62 97,68 [sceptre : main]
"""

GROUND = 92
MAIN = (92, 62)


def sceptre(deg):
    return [("sceptre", turn(MAIN, deg))]


class DruseRoi(Cristalline):
    ID = "druse_roi"
    W, H = 136, 100
    BOX = (38, 40, 98, 92)          # x 38..98, y 40..92 : pivot [68, 92]
    MARKS = lis(DESSIN)
    RESTES = (AMETHYSTE_C[2], QUARTZ_C[2], AMETHYSTE_C[1], ROCHE[2])
    CORPS = ("corps", "manteau", "tête", "oeil", "oeil droit", "couronne", "logement du coeur", "coeur", "point blanc", "sceptre")

    def rangees(self):
        def marche(k):
            lift = ("pied : gauche", "pied : droit")[k // 3]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] + sceptre((-3, 0, 3, 3, 0, -3)[k]),
                        add=[poussiere(56 if k < 3 else 80, GROUND - 1, 3, ROCHE[1])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, moves=sceptre(-50 * t))

        def frapper(t):
            deg = {0.0: 40, 0.25: 60, 0.5: 60, 0.75: 40, 1.0: 10}[t]
            add = [poussiere(112, GROUND - 1, 6, ROCHE[1]), anneau((112, GROUND - 2), 6 + 10 * t, AMETHYSTE_C[1])] if t in (0.25, 0.5) else []
            return dict(tilt=2 if t <= 0.5 else 0, moves=sceptre(deg), add=add, dy=1 if t in (0.25, 0.5) else 0)

        def armer_herse(t):
            return dict(moves=sceptre(-20 * t), cols={"couronne": AMETHYSTE_C[0]} if t >= 0.5 else {})

        def herse(t):
            add = [pointe(44 + 12 * i, GROUND, 6 + round(12 * (1 - abs(t - 0.5) * 2)), 2, AMETHYSTE_C, "jet") for i in range(5)] if t < 1 else []
            return dict(moves=sceptre(20), add=add)

        def armer_ruee(t):
            return dict(tilt=6 * t, dx=-round(3 * t), moves=sceptre(30 * t))

        def ruee(t):
            return dict(tilt=8, dx=round(4 * (1 - t)), moves=sceptre(40),
                        add=[poussiere(40, GROUND - 1, 4, ROCHE[1])] if t in (0.0, 0.5) else [])

        def armer_chute(t):
            return dict(moves=sceptre(-100 * t), cols={"sceptre : pointe": QUARTZ_C[0]} if t >= 0.75 else {})

        def chute(t):
            return dict(moves=sceptre(-100 + 60 * t), add=etincelles(QUARTZ_C[0], (88, 20), 4 + 8 * t, 7) if t < 1 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("herse", armer_herse, herse, "fire"),
                                   ("ruee", armer_ruee, ruee, "fire"), ("chute", armer_chute, chute, "fire")],
                          cri=lambda k: dict(moves=sceptre(-60 if 1 <= k <= 4 else 0)))


emit(DruseRoi, __name__)
