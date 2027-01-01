"""Outremonde, les Cavernes de cristal (seconde vague) : La Quartzelle (56x36, box 24x16), un scarabée dont les élytres sont deux lames de quartz. Un corps de roche des cavernes, deux élytres de quartz en triangles, une tête sombre à mandibules, six pattes fines ; le cœur de quartz sous les élytres. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T1 #2e2a44 20,30 17,34 [patte : arrière]
T1 #2e2a44 28,30 27,34 [patte : milieu]
T1 #2e2a44 35,30 37,34 [patte : avant]
P #45405f 16,28 20,22 34,21 40,26 38,31 18,31 [corps]
E #1b4f6e 24,23 30,29 [logement du coeur]
E #7ff8ff 25,24 29,28 [coeur]
E #e6fcff 26,24 26,24 [point blanc]
P #9ef0f6 18,27 22,19 30,20 26,26 [élytre : haut]
P #4fc8d8 24,26 30,20 36,22 32,27 [élytre : bas]
T1 #e6fcff 19,26 22,20 [élytre : arête]
P #2e2a44 37,24 42,23 44,27 40,29 [tête]
T1 #9ef0f6 43,26 46,28 [tête : mandibule]
E #7ff8ff 41,24 41,24 [oeil]
"""

PIEDS = ('patte : arrière', 'patte : avant')
AILES = ('élytre',)
PIVOT = (24, 24)
BOUCHE = (46, 27)


class Quartzelle(Cristalline):
    ID = "quartzelle"
    W, H = 56, 36
    BOX = (16, 18, 40, 34)
    MARKS = lis(DESSIN)
    VOL = False
    CORPS = "*"

    def rangees(self):
        def marche(k):
            moves = [(PIEDS[k // 3], move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] if len(PIEDS) > 1 else [(PIEDS, scale((28, 34), (1.0, 1.06, 1.1, 1.06, 1.0, 0.96)[k], 1))]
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


emit(Quartzelle, __name__)
