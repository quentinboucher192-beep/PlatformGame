"""Outremonde, le Ciel des épaves (seconde vague) : la Goélandre (48x32, box 24x16), un goéland fantôme aux ailes de brume, le bec de corne, l'œil de lueur ; le cœur dans sa poitrine. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #9ff2e0 22,18 14,10 6,8 12,14 20,20 [aile : arrière]
P #e4fff8 14,22 22,18 32,18 36,21 32,24 20,24 [corps]
P #c4b49a 10,22 14,20 16,23 [queue]
E #2a8a88 21,19 27,24 [logement du coeur]
E #5ff0d8 22,20 26,23 [coeur]
E #e4fff8 23,20 23,20 [point blanc]
E #e4fff8 32,14 40,21 [tête]
E #10141c 36,16 37,17 [oeil]
P #e8c060 39,18 45,19 39,20 [bec]
P #9ff2e0 24,18 30,8 38,4 34,10 28,20 [aile : avant]
"""

PIVOT = (24, 34)


class Goelandre(Epave):
    ID = "goelandre"
    W, H = 58, 38
    BOX = (12, 18, 36, 34)
    MARKS = lis(DESSIN)
    VOL = True
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('aile : avant',)
        C = (26, 19)

        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], tilt=(-3, 0, 3, 0, -3, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[Tm(1, IRON[3], [(40 + int(6 * t), 22 + 3 * i), (43 + int(6 * t), 22 + 3 * i)], 'plume') for i in range(2)] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("plumes", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Goelandre, __name__)
