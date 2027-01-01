"""Outremonde, les Cavernes de cristal (seconde vague) : Le Miroiton (64x40, box 32x22), une tortue qui porte un miroir en guise de carapace. Une carapace bombée de roche sertie d'un grand miroir de quartz clair à deux reflets, une tête à bec et deux pinces de verre devant, quatre pattes épaisses ; le cœur de quartz au milieu du miroir. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2e2a44 18,34 18,38 24,38 24,34 [patte : arrière]
P #2e2a44 38,34 38,38 44,38 44,34 [patte : avant]
P #45405f 14,34 18,22 28,16 38,16 46,22 50,34 [carapace]
P #9ef0f6 18,32 21,23 29,18 37,18 44,23 46,32 [miroir]
P #e6fcff 22,30 24,24 30,20 28,26 [miroir : clair]
T1 #e6fcff 34,22 38,20 [miroir : reflet]
E #1b4f6e 29,23 35,29 [logement du coeur]
E #7ff8ff 30,24 34,28 [coeur]
E #e6fcff 31,24 31,24 [point blanc]
P #45405f 48,26 56,26 58,30 50,32 [tête]
E #101428 53,27 53,27 [oeil]
P #9ef0f6 52,32 60,34 52,36 [pince]
P #2e2a44 24,34 24,38 30,38 30,34 [patte : arrière droite]
P #2e2a44 44,34 44,38 50,38 49,34 [patte : avant droite]
"""

PIEDS = ('patte : arrière', 'patte : avant droite')
AILES = ('pince',)
PIVOT = (50, 32)
BOUCHE = (56, 22)


class Miroiton(Cristalline):
    ID = "miroiton"
    W, H = 72, 40
    BOX = (16, 16, 48, 38)
    MARKS = lis(DESSIN)
    VOL = False
    CORPS = "*"

    def rangees(self):
        def marche(k):
            moves = [(PIEDS[k // 3], move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] if len(PIEDS) > 1 else [(PIEDS, scale((32, 38), (1.0, 1.06, 1.1, 1.06, 1.0, 0.96)[k], 1))]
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


emit(Miroiton, __name__)
