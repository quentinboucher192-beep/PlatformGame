"""Outremonde, le Ciel des épaves (seconde vague) : la Cornebrume (44x36, box 22x22), la corne de brume d'une épave qui souffle encore seule : un pavillon de laiton sur un soufflet de cuir et son pied de bois ; le cœur dans le soufflet. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #5a4434 12,36 14,30 30,30 32,36 [pied]
E #5e5446 12,18 28,32 [soufflet]
T1 #94846e 14,22 26,22 [soufflet : pli]
T1 #94846e 14,28 26,28 [soufflet : pli 2]
E #45301a 16,21 24,29 [logement du coeur]
E #5ff0d8 17,22 23,28 [coeur]
E #e4fff8 19,23 19,23 [point blanc]
P #e8c060 26,22 36,14 40,16 40,26 36,28 26,26 [pavillon]
E #45301a 37,17 40,25 [pavillon : gueule]
T1 #fff0b8 28,22 36,16 [pavillon : reflet]
"""

PIVOT = (22, 42)


class Cornebrume(Epave):
    ID = "cornebrume"
    W, H = 54, 42
    BOX = (11, 20, 33, 42)
    MARKS = lis(DESSIN)
    VOL = False
    SHIFT = (0, 6)  # the drawing moved 6 px down in its frame (its raised frames keep their outline): BOX moved with it
    CORPS = "*"

    def rangees(self):
        P = ('pavillon',)
        C = (26, 24)

        def marche(k):
            return dict(dy=(0, 0, -1, -1, 0, 0)[k])

        def armer(t):
            return dict(tilt=-4 * t, moves=[(P, turn(C, -20 * t))])

        def frapper(t):
            d = {0.0: 3, 0.25: 4, 0.5: 3, 0.75: 2, 1.0: 0}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=[(P, turn(C, 15 * (1 - t)))])

        def armer2(t):
            return dict(dy=-t, moves=[(P, turn(C, -30 * t))], cols={'pavillon : gueule': GHOST[1]} if t >= 0.75 else {})

        def tir(t):
            return dict(moves=[(P, turn(C, -30 + 30 * t))], add=vent(40, 20, int(4 * t)) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("souffle", armer2, tir, "fire")],
                          cri=lambda k: dict(moves=[(P, turn(C, -15))] if 1 <= k <= 4 else []))


emit(Cornebrume, __name__)
