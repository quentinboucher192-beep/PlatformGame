"""Outremonde, le Ciel des épaves (seconde vague) : le Gabier (38x38, box 14x24), le fantôme d'un gabier, le marin des hunes : maillot rayé, foulard, coutelas ; le cœur dans sa poitrine. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T2 #2a8a88 17,32 15,38 [jambe]
T2 #2a8a88 21,32 23,38 [jambe : 2]
P #fbf6ea 14,33 14,23 24,23 24,33 [maillot]
T1 #525a6a 14,26 24,26 [maillot : rayure]
T1 #525a6a 14,30 24,30 [maillot : rayure 2]
E #174a56 17,26 21,30 [logement du coeur]
E #5ff0d8 18,27 20,29 [coeur]
E #e4fff8 18,27 18,27 [point blanc]
E #9ff2e0 14,13 24,23 [tête]
E #10141c 20,17 20,18 [oeil]
P #c4b49a 13,15 15,12 24,12 25,16 [foulard]
T1 #9ff2e0 23,25 28,22 [bras]
T2 #b4bcc8 28,22 33,16 [coutelas]
"""

PIVOT = (19, 44)


class Gabier(Epave):
    ID = "gabier"
    W, H = 48, 44
    BOX = (12, 20, 26, 44)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('bras', 'coutelas')
        C = (23, 25)

        def marche(k):
            return dict(tilt=(-2, 0, 2, 2, 0, -2)[k], dy=(0, -1, 0, 0, -1, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[Tm(1, IRON[0], [(32 + int(6 * t), 14), (35 + int(6 * t), 14)], 'épissoir')] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("epissoirs", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Gabier, __name__)
