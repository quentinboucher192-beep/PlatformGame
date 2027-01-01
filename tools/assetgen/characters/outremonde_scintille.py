"""Outremonde, les Cavernes de cristal (seconde vague) : La Scintille (44x36, box 18x16), une luciole de quartz grosse comme le poing. Un corps de roche à tête ronde, un abdomen de quartz qui luit, quatre ailes fines de lumière pâle ; le cœur de quartz dans l'abdomen. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #9ef0f6 20,18 14,8 18,8 23,17 [aile : arrière]
P #45405f 14,22 18,17 26,17 30,20 26,24 18,24 [corps]
P #4fc8d8 10,24 14,19 20,20 18,27 12,28 [abdomen]
E #1b4f6e 12,21 17,26 [logement du coeur]
E #7ff8ff 13,22 16,25 [coeur]
E #e6fcff 14,22 14,22 [point blanc]
E #45405f 28,16 33,21 [tête]
E #7ff8ff 31,17 31,17 [oeil]
P #e6fcff 22,18 26,6 30,8 25,18 [aile : avant]
"""

PIEDS = ()
AILES = ('aile',)
PIVOT = (23, 18)
BOUCHE = (33, 19)


class Scintille(Cristalline):
    ID = "scintille"
    W, H = 44, 36
    BOX = (13, 12, 31, 28)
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


emit(Scintille, __name__)
