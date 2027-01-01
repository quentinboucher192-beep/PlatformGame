"""Outremonde, les Cavernes de cristal (seconde vague) : L'Améthis (60x40, box 28x22), un escargot dont la coquille est une géode d'améthyste. Un pied de roche sombre qui s'allonge, une coquille ronde fendue sur des pointes d'améthyste, deux cornes à yeux ; le cœur de plasma au fond de la géode. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #2e2a44 14,38 18,32 40,32 48,34 50,38 [pied]
T1 #2e2a44 44,32 46,24 [corne]
T1 #2e2a44 48,33 51,26 [corne droite]
E #101428 45,23 47,25 [oeil]
E #101428 50,25 52,27 [oeil droit]
P #45405f 18,32 18,22 24,16 34,15 40,20 42,32 [coquille]
P #625e84 20,30 20,22 25,17 30,17 24,24 [coquille : clair]
P #3c2470 24,24 36,22 38,32 24,32 [géode]
P #9468d6 25,32 27,25 29,32 [pointes : une]
P #c9a2f2 29,32 31,23 33,32 [pointes : deux]
P #f0dcff 33,32 35,25 37,32 [pointes : trois]
E #a8288c 28,24 33,29 [logement du coeur]
E #f24fc8 29,25 32,28 [coeur]
E #fff0fb 30,25 30,25 [point blanc]
"""

PIEDS = ('pied',)
AILES = ('corne', 'oeil')
PIVOT = (44, 32)
BOUCHE = (40, 14)


class Amethis(Cristalline):
    ID = "amethis"
    W, H = 60, 40
    BOX = (16, 16, 44, 38)
    MARKS = lis(DESSIN)
    VOL = False
    CORPS = "*"

    def rangees(self):
        def marche(k):
            moves = [(PIEDS[k // 3], move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] if len(PIEDS) > 1 else [(PIEDS, scale((30, 38), (1.0, 1.06, 1.1, 1.06, 1.0, 0.96)[k], 1))]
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


emit(Amethis, __name__)
