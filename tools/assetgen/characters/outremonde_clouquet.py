"""Outremonde, le Ciel des épaves (seconde vague) : le Clouquet (50x32, box 26x16), une planche de bordage hérissée de clous rouillés, qui marche sur ses clous ; le cœur dans un nœud du bois. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T1 #86694c 16,26 14,32 [clou : patte 1]
T1 #86694c 22,26 21,32 [clou : patte 2]
T1 #86694c 29,26 30,32 [clou : patte 3]
T1 #86694c 35,26 37,32 [clou : patte 4]
P #b89a72 11,18 39,16 40,26 11,27 [planche]
T1 #e6d6b8 13,19 37,18 [planche : reflet]
T1 #86694c 12,23 38,22 [planche : fil]
E #5a4434 21,18 29,26 [logement du coeur]
E #5ff0d8 22,19 28,25 [coeur]
E #e4fff8 24,20 24,20 [point blanc]
T1 #b88a3a 15,16 14,11 [clous]
T1 #b88a3a 33,16 34,11 [clous : second]
T1 #b88a3a 38,17 41,12 [clous : troisième]
E #9ff2e0 36,20 37,21 [oeil]
"""

PIVOT = (25, 38)


class Clouquet(Epave):
    ID = "clouquet"
    W, H = 60, 38
    BOX = (12, 22, 38, 38)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('clous',)
        C = (25, 16)

        def marche(k):
            return dict(tilt=(-2, 0, 2, 2, 0, -2)[k], dy=(0, -1, 0, 0, -1, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={'oeil': GHOST[0]} if t >= 0.5 else {})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[Tm(1, BRASS[2], [(40 + int(6 * t), 12 - 2 * i), (43 + int(6 * t), 12 - 2 * i)], 'clou') for i in range(3)] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("clous", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Clouquet, __name__)
