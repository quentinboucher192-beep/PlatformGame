"""Outremonde, le Ciel des épaves (seconde vague) : le Bernaclier (52x34, box 30x20), un crabe d'épave couvert de bernacles, gros comme un tonneau, ses yeux de lueur sur leurs tiges ; le cœur sous la carapace. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T2 #5a4434 14,28 10,34 [patte]
T2 #5a4434 20,30 18,34 [patte : 2]
T2 #5a4434 32,30 34,34 [patte : 3]
T2 #5a4434 38,28 42,34 [patte : 4]
E #86694c 12,16 40,32 [carapace]
E #e6d6b8 16,18 19,21 [bernacle]
E #e6d6b8 30,17 33,20 [bernacle : 2]
E #e6d6b8 35,23 38,26 [bernacle : 3]
E #e6d6b8 14,24 16,26 [bernacle : 4]
E #174a56 22,20 30,28 [logement du coeur]
E #5ff0d8 23,21 29,27 [coeur]
E #e4fff8 25,22 25,22 [point blanc]
T1 #5a4434 34,17 36,12 [tige]
E #9ff2e0 35,10 37,12 [tige : oeil]
P #b89a72 38,22 46,18 48,22 44,26 [pince]
"""

PIVOT = (26, 40)


class Bernaclier(Epave):
    ID = "bernaclier"
    W, H = 62, 40
    BOX = (11, 20, 41, 40)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('pince',)
        C = (38, 24)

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
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[poussiere(26, 33, 4)] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("roulade", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Bernaclier, __name__)
