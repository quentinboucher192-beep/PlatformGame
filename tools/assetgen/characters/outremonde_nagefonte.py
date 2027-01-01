"""Outremonde, La Forge noyée : la Nagefonte (88x40, box 40x16), une anguille de fonte qui nage dans la lave. Le long corps
de fer sombre ondule, son ventre fendu luit de braise, une crête de cuir brûlé sur le dos, la queue en palette ; la tête
plate aux yeux blancs, la mâchoire basse qui s'ouvre sur la fonte. Le cœur de braise bat au milieu du corps. Elle mord en
passant et crache sa scorie. Elle vit dans la lave des salles noyées. Kit om_kit_forge2."""
import math

from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #3b4249 10,20 19,25 10,31 14,25 [queue]
T1 #5b656e 11,21 17,25 [queue : reflet]
T7 #23282e 18,26 28,22 40,27 52,23 62,24 [corps : ombre]
T5 #3b4249 18,25 28,21 40,26 52,22 62,23 [corps]
T1 #5b656e 22,23 28,20 40,25 52,21 60,21 [corps : reflet]
T1 #c2481c 22,28 30,25 40,29 52,26 60,27 [corps : ventre]
P #45222a 29,20 35,14 46,17 44,23 [nageoire : dos]
T1 #6e3a3d 33,18 43,18 [nageoire : rayon]
P #45222a 48,26 51,31 56,27 [nageoire : ventre]
E #5a1a0c 37,21 45,29 [logement du coeur]
E #ff9a3a 38,22 44,28 [coeur]
E #fff2d0 40,23 40,23 [point blanc]
E #3b4249 58,18 74,28 [tête]
T1 #5b656e 60,19 71,19 [tête : reflet]
P #23282e 64,25 76,25 74,29 64,29 [mâchoire]
T1 #ff9a3a 66,25 75,25 [gueule]
E #fff2d0 69,20 70,21 [oeil]
"""

GUEULE = ("mâchoire", "gueule")


def onde(k, a=2.2):
    """Le corps ondule : rien à la tête (x 74), tout à la queue (x 10)."""
    return lambda p: (p[0], p[1] + a * math.sin(p[0] / 8.0 - k * 1.05) * max(0.0, (70 - p[0]) / 60.0))


class Nagefonte(Forgee):
    ID = "nagefonte"
    W, H = 88, 40
    BOX = (24, 16, 64, 32)          # pivot [44, 32]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 32
    CORPS = ("nageoire",)

    def rangees(self):
        def marche(k):
            return dict(moves=[("*", onde(k))])

        def armer(t):
            return dict(dx=-3 * t, moves=[("*", onde(2, 3 * t)), (GUEULE, turn((64, 25), 22 * t))])

        def frapper(t):
            return dict(dx={0.0: 6, 0.25: 5, 0.5: 3, 0.75: 1, 1.0: 0}[t], moves=[("*", onde(4 * t))] +
                        ([(GUEULE, turn((64, 25), 8))] if t < 0.5 else []))

        def armer_crachat(t):
            return dict(tilt=-6 * t, moves=[(GUEULE, turn((64, 25), 28 * t))], cols={"gueule": LUEUR[1]} if t >= 0.5 else {})

        def crachat(t):
            b = [Em(BRAISE[1], 76 + 4 * t, 23, 82 + 3 * t, 28, "scorie"), Px(LUEUR[1], (78 + 4 * t, 25), "scorie : coeur")] if t < 0.75 else []
            return dict(moves=[(GUEULE, turn((64, 25), 20 * (1 - t)))], add=b)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("crachat", armer_crachat, crachat, "fire")],
                          repos=lambda k: dict(moves=[("*", onde(k, 1.2))]),
                          cri=lambda k: dict(moves=[(GUEULE, turn((64, 25), 30))] if 1 <= k <= 4 else []))


emit(Nagefonte, __name__)
