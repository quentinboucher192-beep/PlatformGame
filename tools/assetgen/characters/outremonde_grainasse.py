"""Outremonde, le Ciel des épaves (seconde vague) : la Grainasse (50x36, box 26x18), un petit grain d'orage, un nuage noir gros comme un tonneau, la pluie qui pend dessous et deux yeux de lueur ; le cœur, un éclair pris dedans. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T1 #7e8898 16,28 15,33 [pluie]
T1 #7e8898 24,29 23,34 [pluie : 2]
T1 #7e8898 32,28 31,33 [pluie : 3]
E #343a48 10,16 24,28 [nuage]
E #343a48 18,10 34,26 [nuage : haut]
E #525a6a 28,16 40,28 [nuage : droit]
T1 #7e8898 20,12 30,12 [nuage : reflet]
E #1e2230 21,17 29,25 [logement du coeur]
E #5ff0d8 22,18 28,24 [coeur]
E #e4fff8 24,19 24,19 [point blanc]
E #9ff2e0 31,19 32,20 [oeil]
E #9ff2e0 35,19 36,20 [oeil : second]
"""

PIVOT = (25, 36)


class Grainasse(Epave):
    ID = "grainasse"
    W, H = 60, 42
    BOX = (12, 18, 38, 36)
    MARKS = lis(DESSIN)
    VOL = True
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('pluie',)
        C = (24, 28)

        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], tilt=(-3, 0, 3, 0, -3, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={'oeil': GHOST[0], 'oeil : second': GHOST[0]} if t >= 0.5 else {})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=vent(40, 22, int(4 * t)) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("bourrasque", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Grainasse, __name__)
