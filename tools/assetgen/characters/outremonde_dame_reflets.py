"""Outremonde, les Cavernes de cristal (seigneur 1) : La Dame des reflets (96x104, box 36x60), une dame de miroirs debout. Une
longue robe de verre en lames de miroir roses et blanches qui s'évase jusqu'au sol, un buste étroit de quartz, une tête en
ovale de miroir sans visage coiffée d'une haute couronne de pointes, deux bras minces terminés en lames ; le cœur de plasma
sur la poitrine. Elle passe d'un reflet à l'autre, coupe de sa robe et plie la lumière. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T2 #45405f 42,52 32,64 [bras arrière]
P #ff9be6 32,62 28,74 34,70 [bras arrière : lame]
P #a8288c 34,96 40,66 56,66 62,96 [robe]
P #ff9be6 36,96 41,68 47,68 44,96 [robe : clair]
P #fff0fb 46,96 48,68 52,68 52,96 [robe : lame]
P #f24fc8 54,96 54,68 57,68 62,96 [robe : ombre]
T1 #fff0fb 37,94 41,70 [robe : arête]
P #9ef0f6 42,66 44,50 52,50 54,66 [buste]
P #e6fcff 43,64 45,51 48,51 47,64 [buste : clair]
E #a8288c 44,53 52,61 [logement du coeur]
E #f24fc8 45,54 51,60 [coeur]
E #fff0fb 46,55 47,56 [point blanc]
P #4fc8d8 44,38 48,32 52,38 52,46 48,50 44,46 [tête]
P #e6fcff 45,40 48,34 48,46 45,44 [tête : reflet]
P #c9a2f2 42,32 44,22 46,30 48,18 50,30 52,22 54,32 [couronne]
T1 #f0dcff 44,31 44,24 [couronne : arête]
T2 #45405f 53,52 64,60 [bras]
P #fff0fb 62,56 76,62 62,64 [bras : lame]
T1 #e6fcff 63,57 74,61 [bras : arête]
"""

SHOULDER, BACK = (53, 52), (42, 52)
GROUND = 96


def bras(deg, arriere=0):
    return [("bras", turn(SHOULDER, deg)), (("bras arrière", "bras arrière : lame"), turn(BACK, arriere))]


class DameReflets(Cristalline):
    ID = "dame_reflets"
    W, H = 96, 104
    BOX = (30, 36, 66, 96)          # x 30..66, y 36..96 : pivot [48, 96]
    MARKS = lis(DESSIN)
    CORPS = ("buste", "tête", "couronne", "logement du coeur", "coeur", "point blanc", "bras", "bras arrière")

    def rangees(self):
        def marche(k):
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[("robe", scale((48, 96), (1.0, 1.03, 1.05, 1.03, 1.0, 0.98)[k], 1))]
                        + bras((-6, 0, 6, 6, 0, -6)[k], (6, 0, -6, -6, 0, 6)[k]))

        def armer(t):
            return dict(tilt=-4 * t, moves=bras(-60 * t, 20 * t))

        def frapper(t):
            deg = {0.0: 30, 0.25: 40, 0.5: 30, 0.75: 14, 1.0: 0}[t]
            return dict(dx=round(4 * (1 - t)), tilt=3 if t <= 0.5 else 0, moves=bras(deg, -10),
                        add=etincelles(PLASMA_C[0], (78, 66), 4 + 4 * t, 5) if t in (0.25, 0.5) else [])

        def armer_pas(t):
            return dict(keep={"*": 1 - 0.6 * t}, moves=bras(-20 * t, 20 * t))

        def pas(t):
            return dict(keep={"*": 0.4 + 0.6 * t}, moves=bras(20 * (1 - t), -20 * (1 - t)),
                        add=etincelles(QUARTZ_C[0], (48, 66), 14 * (1 - t) + 4, 8) if t < 1 else [])

        def armer_rayon(t):
            return dict(moves=bras(-100 * t, 0), cols={"tête": QUARTZ_C[0]} if t >= 0.5 else {})

        def rayon(t):
            return dict(moves=bras(-100 + 30 * t, 0), cols={"tête": QUARTZ_C[0]},
                        add=[jet((48, 40), (90, 20 + round(20 * t)), PLASMA_C[1], 2)] if t < 0.75 else [])

        def armer_glaces(t):
            return dict(moves=bras(-80 * t, 80 * t), cols={"robe : lame": QUARTZ_C[0]})

        def glaces(t):
            return dict(moves=bras(-80, 80), add=[anneau((48, 66), 12 + 18 * t, PLASMA_C[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("pas", armer_pas, pas, "fire"),
                                   ("rayon", armer_rayon, rayon, "fire"), ("glaces", armer_glaces, glaces, "fire")],
                          cri=lambda k: dict(moves=bras(-70 if 1 <= k <= 4 else 0, 70 if 1 <= k <= 4 else 0)))


emit(DameReflets, __name__)
