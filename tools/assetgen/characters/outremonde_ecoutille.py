"""Outremonde, le Ciel des épaves (seconde vague) : l'Écoutille (52x28, box 28x12), une trappe de pont qui n'en est pas une : deux battants de planches, un anneau de laiton, des dents de clous et la lueur verte dessous ; le cœur au fond. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #33261e 12,28 12,22 40,22 40,28 [fond]
E #174a56 21,22 31,28 [logement du coeur]
E #5ff0d8 22,23 30,27 [coeur]
E #e4fff8 24,24 24,24 [point blanc]
P #86694c 11,22 25,20 26,17 11,19 [battant]
P #86694c 27,17 41,19 41,22 27,20 [battant : second]
T1 #b89a72 13,19 24,18 [battant : reflet]
T1 #b89a72 29,18 39,19 [battant : second reflet]
E #b88a3a 24,16 28,19 [anneau]
T1 #b4bcc8 14,22 16,23 [dents]
T1 #b4bcc8 36,22 38,23 [dents : second]
"""

PIVOT = (26, 34)


class Ecoutille(Epave):
    ID = "ecoutille"
    W, H = 62, 34
    BOX = (12, 22, 40, 34)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = ("battant", "anneau", "dents")

    def rangees(self):
        P = ('battant : second', 'battant : second reflet')
        C = (27, 20)

        def marche(k):
            return dict(dy=(0, 0, -1, -1, 0, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=[Em(IRON[3], 30 + int(8 * t), 12 - int(6 * t), 33 + int(8 * t), 15 - int(6 * t), 'boulet')] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("crachat", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Ecoutille, __name__)
