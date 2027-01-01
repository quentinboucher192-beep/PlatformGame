"""Outremonde, le Ciel des épaves (seconde vague) : le Goudronnier (48x32, box 24x18), un seau de goudron renversé qui rampe, son pinceau planté dedans ; le cœur, un feu follet, dans le goudron. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
E #1e2230 10,27 34,32 [flaque]
P #86694c 14,30 16,18 32,18 34,30 [seau]
T1 #b89a72 17,20 17,28 [seau : reflet]
T1 #525a6a 15,22 33,22 [seau : cercle]
T1 #525a6a 15,27 33,27 [seau : cercle bas]
E #1e2230 15,15 33,21 [goudron]
E #174a56 21,23 27,29 [logement du coeur]
E #5ff0d8 22,24 26,28 [coeur]
E #e4fff8 23,25 23,25 [point blanc]
T2 #5a4434 26,17 36,6 [pinceau]
P #33261e 34,8 38,4 41,6 38,10 [pinceau : poils]
"""

PIVOT = (24, 38)


class Goudronnier(Epave):
    ID = "goudronnier"
    W, H = 58, 38
    BOX = (12, 20, 36, 38)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('pinceau',)
        C = (26, 17)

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
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[Em(IRON[4], 40 + int(6 * t), 6 - int(4 * t), 43 + int(6 * t), 9 - int(4 * t), 'goutte')] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("goutte", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Goudronnier, __name__)
