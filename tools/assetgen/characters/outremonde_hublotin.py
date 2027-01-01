"""Outremonde, le Ciel des épaves (seconde vague) : le Hublotin (40x34, box 18x18), un hublot de laiton resté accroché à son bout de bordage, et derrière sa vitre un œil de feu follet qui est son cœur. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #5a4434 9,34 9,14 31,14 31,34 [bordage]
T1 #86694c 10,20 30,20 [bordage : fil]
T1 #86694c 10,28 30,28 [bordage : fil 2]
E #b88a3a 11,15 29,33 [cerclage]
E #e8c060 12,16 28,32 [cerclage : reflet]
E #174a56 13,17 27,31 [vitre]
E #2a8a88 16,20 24,28 [logement du coeur]
E #5ff0d8 17,21 23,27 [coeur]
E #e4fff8 18,22 18,22 [point blanc]
E #e4fff8 14,18 16,20 [vitre : reflet]
"""

PIVOT = (20, 40)


class Hublotin(Epave):
    ID = "hublotin"
    W, H = 50, 40
    BOX = (11, 22, 29, 40)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = ()

    def rangees(self):
        P = ('vitre : reflet',)
        C = (20, 24)

        def marche(k):
            return dict(dy=(0, 0, -1, -1, 0, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={'vitre': GHOST[3]} if t >= 0.5 else {})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=lueurs([(20 + int(14 * t * dx), 24 + int(10 * t * dy)) for dx, dy in ((1, 0), (0.7, -0.7), (1, 0.5))], GHOST[0]) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("gerbe", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Hublotin, __name__)
