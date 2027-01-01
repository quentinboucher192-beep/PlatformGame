"""Outremonde, les Cavernes de cristal (seconde vague) : La Luminelle (60x44, box 28x22), un papillon de nuit aux ailes de lumière pâle. Deux grandes ailes de rose pâle et de blanc à ocelles de plasma, un corps velu de roche, deux antennes plumeuses ; le cœur de plasma sur le thorax. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #ff9be6 28,24 14,10 10,20 18,30 [aile : arrière]
E #f24fc8 14,16 17,19 [aile : arrière, ocelle]
P #45405f 24,24 28,18 34,18 36,24 32,34 26,34 [corps]
T1 #45405f 33,18 38,10 [antenne]
T1 #45405f 35,19 42,14 [antenne droite]
E #a8288c 27,22 33,28 [logement du coeur]
E #f24fc8 28,23 32,27 [coeur]
E #fff0fb 29,23 29,23 [point blanc]
P #fff0fb 32,24 46,8 52,16 44,30 [aile : avant]
E #f24fc8 44,14 47,17 [aile : avant, ocelle]
P #ff9be6 32,28 44,30 40,38 [aile : avant basse]
"""

PIEDS = ()
AILES = ('aile',)
PIVOT = (30, 24)
BOUCHE = (38, 10)


class Luminelle(Cristalline):
    ID = "luminelle"
    W, H = 66, 44
    BOX = (16, 14, 44, 36)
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


emit(Luminelle, __name__)
