"""Outremonde, les Cavernes de cristal (seconde vague) : Le Stalagmard (56x52, box 26x34), une stalagmite qui s'est arrachée du sol. Un haut cône de roche des cavernes à anneaux, la pointe de quartz, des pointes de cristal sur les flancs, deux yeux de quartz, une base large sur deux pieds courts ; le cœur de quartz dans la base. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2e2a44 17,46 16,50 24,50 24,46 [pied : gauche]
P #2e2a44 32,46 32,50 40,50 39,46 [pied : droit]
P #45405f 14,46 20,30 26,16 30,16 36,30 42,46 [corps]
P #625e84 16,44 21,30 26,18 27,30 24,44 [corps : clair]
T1 #2e2a44 19,38 37,38 [corps : anneau]
T1 #2e2a44 22,30 34,30 [corps : anneau haut]
P #9ef0f6 25,18 28,6 31,18 [pointe]
T1 #e6fcff 26,17 28,8 [pointe : arête]
P #4fc8d8 14,36 8,30 16,32 [flanc : gauche]
P #4fc8d8 41,34 48,28 40,30 [flanc : droit]
E #7ff8ff 24,24 25,25 [oeil]
E #7ff8ff 31,24 32,25 [oeil droit]
E #1b4f6e 24,38 32,46 [logement du coeur]
E #7ff8ff 25,39 31,45 [coeur]
E #e6fcff 26,40 27,41 [point blanc]
"""

PIEDS = ('pied : gauche', 'pied : droit')
AILES = ('flanc', 'pointe')
PIVOT = (28, 30)
BOUCHE = (28, 6)


class Stalagmard(Cristalline):
    ID = "stalagmard"
    W, H = 62, 56
    BOX = (18, 20, 44, 54)
    SHIFT = (3, 4)
    MARKS = lis(DESSIN)
    VOL = False
    CORPS = "*"

    def rangees(self):
        def marche(k):
            moves = [(PIEDS[k // 3], move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] if len(PIEDS) > 1 else [(PIEDS, scale((28, 50), (1.0, 1.06, 1.1, 1.06, 1.0, 0.96)[k], 1))]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=moves)

        def armer(t):
            return dict(dx=-round(2 * t), tilt=-6 * t, moves=[(AILES, turn(PIVOT, -20 * t))])

        def frapper(t):
            return dict(dx=round(3 * (1 - t)), tilt=4 * (1 - t), moves=[(AILES, turn(PIVOT, 20 * (1 - t)))],
                        add=etincelles(QUARTZ_C[0], BOUCHE, 3 + 3 * t, 5) if t in (0.25, 0.5) else [])

        def armer_tir(t):
            return dict(dy=-round(t), moves=[(AILES, turn(PIVOT, -12 * t))], cols={"coeur": QUARTZ_C[0]} if t >= 0.75 else {})

        def tir(t):
            return dict(moves=[(AILES, turn(PIVOT, 10 * (1 - t)))],
                        add=etincelles(LUEUR, BOUCHE, 2 + 5 * t, 5, t) if t < 1 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")])


emit(Stalagmard, __name__)
