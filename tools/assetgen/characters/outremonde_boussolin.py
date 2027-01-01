"""Outremonde, le Ciel des épaves (seconde vague) : le Boussolin (36x36, box 16x16), une boussole de bord qui flotte dans son cerclage de laiton, l'aiguille folle ; le cœur, un feu follet, au pivot de l'aiguille. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
E #b88a3a 9,11 27,29 [cerclage]
E #fff0b8 11,13 25,27 [cadran]
T1 #94846e 18,14 18,26 [cadran : trait]
T1 #94846e 12,20 24,20 [cadran : trait 2]
T2 #2a8a88 13,25 23,15 [aiguille]
E #174a56 15,17 21,23 [logement du coeur]
E #5ff0d8 16,18 20,22 [coeur]
E #e4fff8 17,19 17,19 [point blanc]
T1 #7a5626 18,9 18,11 [anneau]
"""

PIVOT = (18, 34)


class Boussolin(Epave):
    ID = "boussolin"
    W, H = 46, 42
    BOX = (10, 18, 26, 34)
    MARKS = lis(DESSIN)
    VOL = True
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('aiguille',)
        C = (18, 20)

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
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=lueurs([(30 + int(2 * t), 14 - int(4 * t))], GHOST[1]) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("cap", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Boussolin, __name__)
