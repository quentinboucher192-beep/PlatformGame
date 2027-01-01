"""Outremonde, le Ciel des épaves (seconde vague) : le Cordelier (54x24, box 30x12), un bout de cordage qui ondule comme un serpent, un nœud pour tête aux yeux de lueur ; le cœur dans une cosse de laiton. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T3 #86694c 10,20 16,17 22,21 28,17 34,20 [corde]
T1 #b89a72 12,19 20,18 [corde : reflet]
E #b88a3a 21,16 28,23 [logement du coeur]
E #5ff0d8 22,17 27,22 [coeur]
E #e4fff8 23,18 23,18 [point blanc]
E #86694c 33,13 42,22 [noeud]
T1 #5a4434 35,17 40,18 [noeud : tour]
E #9ff2e0 39,15 40,16 [oeil]
T1 #5a4434 7,22 11,20 [queue]
"""

PIVOT = (27, 30)


class Cordelier(Epave):
    ID = "cordelier"
    W, H = 64, 30
    BOX = (12, 18, 42, 30)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('noeud', 'oeil')
        C = (34, 20)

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
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[anneau((46, 18), 3 + 2 * t, WOOD[2])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("boucle", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Cordelier, __name__)
