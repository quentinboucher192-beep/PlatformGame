"""Outremonde, les Cavernes de cristal (seconde vague) : La Givrelle (64x32, box 32x16), une libellule aux ailes de givre cristallisé. Un long abdomen de quartz en segments, un thorax de roche, une grosse tête à yeux de quartz, quatre ailes longues de givre à nervures ; le cœur de quartz dans le thorax. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #9ef0f6 34,18 20,8 18,12 32,20 [aile : arrière]
P #4fc8d8 6,20 20,18 34,18 34,22 20,22 [abdomen]
T1 #2a8aa6 14,19 14,22 [abdomen : segment]
T1 #2a8aa6 22,18 22,22 [abdomen : segment deux]
E #45405f 32,16 42,24 [thorax]
E #1b4f6e 34,17 40,23 [logement du coeur]
E #7ff8ff 35,18 39,22 [coeur]
E #e6fcff 36,18 36,18 [point blanc]
E #45405f 41,15 49,23 [tête]
E #7ff8ff 45,16 48,20 [oeil]
P #e6fcff 36,18 50,6 52,10 38,20 [aile : avant]
T1 #9ef0f6 40,17 49,9 [aile : avant, nervure]
"""

PIEDS = ()
AILES = ('aile',)
PIVOT = (37, 18)
BOUCHE = (49, 20)


class Givrelle(Cristalline):
    ID = "givrelle"
    W, H = 64, 36
    BOX = (16, 14, 48, 30)
    SHIFT = (0, 4)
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


emit(Givrelle, __name__)
