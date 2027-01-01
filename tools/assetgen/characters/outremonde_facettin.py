"""Outremonde, les Cavernes de cristal (seconde vague) : Le Facettin (64x36, box 30x18), une chauve-souris aux ailes taillées en facettes. Un petit corps de roche à grandes oreilles pointues, deux ailes de quartz découpées en triangles clairs et sombres ; les yeux de plasma, le cœur de quartz sur la poitrine. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2a8aa6 28,20 14,12 8,22 16,20 18,26 [aile : arrière]
P #4fc8d8 14,12 8,22 12,20 [aile : arrière, facette]
P #45405f 28,18 32,14 36,18 36,28 28,28 [corps]
P #45405f 29,15 29,9 32,14 [oreille]
P #45405f 33,14 36,9 36,16 [oreille droite]
E #f24fc8 30,16 30,16 [oeil]
E #f24fc8 34,16 34,16 [oeil droit]
E #1b4f6e 29,20 35,26 [logement du coeur]
E #7ff8ff 30,21 34,25 [coeur]
E #e6fcff 31,21 31,21 [point blanc]
P #9ef0f6 36,20 50,10 56,20 48,20 46,26 [aile : avant]
P #e6fcff 50,10 56,20 52,18 [aile : avant, facette]
"""

PIEDS = ()
AILES = ('aile',)
PIVOT = (32, 20)
BOUCHE = (32, 30)


class Facettin(Cristalline):
    ID = "facettin"
    W, H = 64, 36
    BOX = (17, 12, 47, 30)
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], moves=[(AILES, turn(PIVOT, (-30, -15, 10, 25, 10, -15)[k]))])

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


emit(Facettin, __name__)
