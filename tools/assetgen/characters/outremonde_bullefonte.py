"""Outremonde, La Forge noyée : la Bullefonte (56x52, box 22x22), une bulle de lave qui ne crève jamais. La peau de fonte
rouge tendue sur la braise, quatre plaques de croûte noire qui flottent dessus, deux yeux blancs de chaleur entre elles,
le cœur de braise au fond ; des gouttes pendent sous elle. Elle gonfle puis éclate en anneau de gouttes et se reforme ;
elle crache une bulle plus petite. Elle vit dans la lave des salles noyées. Kit om_kit_forge2."""
import math

from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
E #5a1a0c 16,17 40,41 [peau : bord]
E #c2481c 17,18 39,40 [peau]
E #ff7a3a 19,20 37,38 [peau : chair]
E #5a1a0c 23,25 33,35 [logement du coeur]
E #ff9a3a 24,26 32,34 [coeur]
E #fff2d0 27,28 27,28 [point blanc]
P #23282e 18,27 21,21 28,19 25,25 [croûte : 1]
P #3b4249 30,19 37,22 39,29 33,25 [croûte : 2]
P #23282e 18,33 24,31 26,38 21,38 [croûte : 3]
P #3b4249 32,34 39,31 37,37 30,39 [croûte : 4]
T1 #5b656e 22,22 26,20 [croûte : reflet]
E #fff2d0 30,26 31,27 [yeux : 1]
E #fff2d0 34,27 35,28 [yeux : 2]
E #fff2d0 21,22 23,23 [reflet]
E #ff7a3a 27,41 29,44 [goutte : 1]
E #c2481c 22,40 23,42 [goutte : 2]
E #c2481c 33,40 34,43 [goutte : 3]
"""

C = (28, 29)


def gonfle(s):
    return [("*", scale(C, s, s))]


def anneau_de_gouttes(r, col):
    return [Em(col, round(C[0] + r * math.cos(TAU * k / 10)) - 1, round(C[1] + r * math.sin(TAU * k / 10)) - 1,
               round(C[0] + r * math.cos(TAU * k / 10)) + 1, round(C[1] + r * math.sin(TAU * k / 10)) + 1, "goutte")
            for k in range(10)]


class Bullefonte(Forgee):
    ID = "bullefonte"
    W, H = 56, 52
    BOX = (17, 18, 39, 40)          # pivot [28, 40]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 40
    CORPS = ("croûte", "yeux", "reflet")

    def rangees(self):
        def marche(k):
            s = (0, 1, 2, 1, 0, -1)[k]
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=[("*", scale(C, 1 + 0.03 * s, 1 - 0.03 * s)),
                                                          ("goutte", move(0, (0, 1, 1, 0, 1, 2)[k]))])

        def armer(t):
            return dict(moves=gonfle(1 + 0.16 * t), cols={"peau : chair": LUEUR[0]} if t >= 0.5 else {})

        def frapper(t):
            s = {0.0: 0.82, 0.25: 0.9, 0.5: 0.96, 0.75: 1.0, 1.0: 1.0}[t]
            r = min(20, 13 + 8 * t)
            return dict(moves=gonfle(s), add=anneau_de_gouttes(r, BRAISE[0] if t < 0.5 else BRAISE[1]) if t < 1 else [],
                        hide=("goutte",) if t < 0.75 else ())

        def armer_crachat(t):
            return dict(tilt=-8 * t, moves=[("*", scale(C, 1 - 0.05 * t, 1 + 0.06 * t))])

        def crachat(t):
            b = [Em(BRAISE[1], 38 + 8 * t, 17 - 5 * t, 44 + 8 * t, 23 - 5 * t, "bulle"),
                 Em(LUEUR[0], 40 + 8 * t, 19 - 5 * t, 42 + 8 * t, 21 - 5 * t, "bulle : coeur")] if t < 0.75 else []
            return dict(tilt={0.0: 6, 0.25: 4, 0.5: 2, 0.75: 0, 1.0: 0}[t], add=b)

        return self.rangs(marche, [("", armer, frapper, "fire"), ("crachat", armer_crachat, crachat, "fire")],
                          repos=lambda k: dict(moves=[("croûte", move((0, 1, 1, 0, -1, -1)[k], 0))]),
                          cri=lambda k: dict(moves=gonfle(1.12) if 1 <= k <= 4 else []))


emit(Bullefonte, __name__)
