"""Outremonde, le Ciel des épaves (seconde vague) : le Sabordeur (40x40, box 16x26), le fantôme d'un marin qui a sabordé son navire : corps de lueur, bonnet, vareuse, hache levée ; le cœur dans sa poitrine. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #2a8a88 16,34 18,40 22,40 24,34 [traîne]
P #9ff2e0 14,34 14,24 26,24 26,34 [corps]
P #5e5446 14,32 14,25 26,25 26,32 [vareuse]
E #174a56 18,26 22,30 [logement du coeur]
E #5ff0d8 19,27 21,29 [coeur]
E #e4fff8 19,27 19,27 [point blanc]
E #9ff2e0 15,14 25,24 [tête]
E #10141c 21,18 21,19 [oeil]
P #94846e 14,17 16,12 24,12 26,17 [bonnet]
T2 #5a4434 25,26 32,14 [hache]
P #7e8898 30,11 36,12 35,17 31,16 [hache : fer]
"""

PIVOT = (20, 46)


class Sabordeur(Epave):
    ID = "sabordeur"
    W, H = 50, 46
    BOX = (12, 20, 28, 46)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('hache',)
        C = (25, 26)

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
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[Em(IRON[1], 34 + int(6 * t), 14 - int(4 * t), 37 + int(6 * t), 17 - int(4 * t), 'hachette')] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("hachette", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Sabordeur, __name__)
