"""Outremonde, les Cavernes de cristal (seconde vague) : L'Irisard (64x36, box 30x18), un lézard aux écailles irisées. Un corps trapu d'écailles roses, lilas et cyan en losanges, une crête de pointes de quartz sur le dos, une queue épaisse, une tête ronde à œil sombre, quatre pattes ; le cœur de plasma sur le flanc. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T2 #6440a6 22,28 19,34 [patte : arrière]
T2 #6440a6 40,28 43,34 [patte : avant]
P #9468d6 8,28 18,24 36,22 48,24 52,28 36,31 18,31 [corps]
P #ff9be6 18,25 26,23 26,30 18,30 [écailles : une]
P #c9a2f2 26,23 34,22 34,30 26,30 [écailles : deux]
P #9ef0f6 34,22 42,23 42,30 34,30 [écailles : trois]
P #9ef0f6 24,23 26,17 28,23 [crête : une]
P #e6fcff 30,22 32,15 34,22 [crête : deux]
P #9ef0f6 36,22 38,17 40,23 [crête : trois]
P #6440a6 46,22 54,22 56,26 52,29 46,28 [tête]
E #101428 51,24 52,25 [oeil]
E #a8288c 28,25 33,30 [logement du coeur]
E #f24fc8 29,26 32,29 [coeur]
E #fff0fb 30,26 30,26 [point blanc]
T2 #9468d6 26,29 24,34 [patte : arrière droite]
T2 #9468d6 36,29 38,34 [patte : avant droite]
"""

PIEDS = ('patte : arrière', 'patte : avant')
AILES = ('crête',)
PIVOT = (32, 22)
BOUCHE = (56, 25)


class Irisard(Cristalline):
    ID = "irisard"
    W, H = 70, 36
    BOX = (17, 16, 47, 34)
    MARKS = lis(DESSIN)
    VOL = False
    CORPS = "*"

    def rangees(self):
        def marche(k):
            moves = [(PIEDS[k // 3], move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] if len(PIEDS) > 1 else [(PIEDS, scale((32, 34), (1.0, 1.06, 1.1, 1.06, 1.0, 0.96)[k], 1))]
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


emit(Irisard, __name__)
