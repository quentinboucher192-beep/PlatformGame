"""Outremonde, les Cavernes de cristal (seconde vague) : La Lamelle (68x28, box 34x12), un lézard mince comme une lame de mica. Un long corps plat de mica pâle à bords tranchants, une queue effilée, une tête en pointe, quatre pattes écartées ; le cœur de quartz au milieu du dos. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T1 #2a8aa6 22,22 19,26 [patte : arrière]
T1 #2a8aa6 44,22 47,26 [patte : avant]
P #4fc8d8 6,21 20,18 40,17 52,19 58,20 52,22 40,23 20,23 [corps]
P #9ef0f6 12,20 22,18 40,18 50,19 40,20 22,21 [corps : clair]
T1 #e6fcff 20,18 42,17 [corps : arête]
E #1b4f6e 30,18 35,23 [logement du coeur]
E #7ff8ff 31,19 34,22 [coeur]
E #e6fcff 32,19 32,19 [point blanc]
E #101428 53,19 53,19 [oeil]
T1 #4fc8d8 26,22 23,26 [patte : arrière droite]
T1 #4fc8d8 40,22 42,26 [patte : avant droite]
"""

PIEDS = ('patte : arrière', 'patte : avant')
AILES = ('corps',)
PIVOT = (32, 20)
BOUCHE = (58, 20)


class Lamelle(Cristalline):
    ID = "lamelle"
    W, H = 68, 28
    BOX = (17, 14, 51, 26)
    MARKS = lis(DESSIN)
    VOL = False
    CORPS = "*"

    def rangees(self):
        def marche(k):
            moves = [(PIEDS[k // 3], move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] if len(PIEDS) > 1 else [(PIEDS, scale((34, 26), (1.0, 1.06, 1.1, 1.06, 1.0, 0.96)[k], 1))]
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


emit(Lamelle, __name__)
