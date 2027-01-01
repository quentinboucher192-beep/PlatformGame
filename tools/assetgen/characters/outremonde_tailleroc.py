"""Outremonde, les Cavernes de cristal (seconde vague) : Le Tailleroc (64x40, box 30x20), un crabe de roche dont la pince est un burin de cristal. Une carapace de roche bosselée hérissée de deux pointes d'améthyste, la grosse pince avant en burin de quartz, la petite derrière, quatre pattes ; deux yeux sur tiges. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T1 #2e2a44 20,32 16,38 [patte : arrière]
T1 #2e2a44 26,33 24,38 [patte : arrière droite]
T1 #2e2a44 38,33 40,38 [patte : avant]
T1 #2e2a44 43,32 47,38 [patte : avant droite]
T2 #45405f 20,28 14,24 [pince arrière]
P #4fc8d8 12,22 16,20 15,26 [pince arrière : burin]
P #45405f 18,32 20,24 30,20 40,22 46,28 44,33 [corps]
P #625e84 20,30 22,25 30,22 28,26 [corps : clair]
P #9468d6 26,22 28,14 31,21 [pointes : une]
P #c9a2f2 33,21 36,13 38,22 [pointes : deux]
E #a8288c 29,25 35,31 [logement du coeur]
E #f24fc8 30,26 34,30 [coeur]
E #fff0fb 31,26 31,26 [point blanc]
T1 #2e2a44 38,22 38,18 [oeil : tige]
E #101428 37,16 39,18 [oeil]
T2 #45405f 44,28 50,26 [pince]
P #9ef0f6 48,22 58,25 48,30 [pince : burin]
T1 #e6fcff 49,23 56,25 [pince : arête]
"""

PIEDS = ('patte : arrière', 'patte : avant droite')
AILES = ('pince',)
PIVOT = (44, 28)
BOUCHE = (58, 25)


class Tailleroc(Cristalline):
    ID = "tailleroc"
    W, H = 74, 40
    BOX = (17, 18, 47, 38)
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


emit(Tailleroc, __name__)
