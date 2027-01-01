"""Outremonde, La Forge noyée : la Cendreuse (60x64, box 24x32), un voile de cendre chaude qui a gardé la forme d'une robe.
Une capuche vide où brûlent deux yeux, la robe de cendre pâle qui s'effiloche en lambeaux vers le bas, deux manches longues,
des braises prises dans les plis ; le cœur de braise luit au creux de la poitrine. Elle jette un nuage qui alourdit les pas
et souffle Nova vers la lave. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #857b6a 22,30 18,44 20,54 24,48 27,56 30,49 34,56 36,48 40,54 42,44 38,30 [robe : ombre]
P #cfc6b0 23,30 20,42 23,50 26,45 29,52 31,46 34,52 36,45 39,48 40,42 37,30 [robe]
T1 #857b6a 27,34 26,46 [robe : pli 1]
T1 #857b6a 33,34 34,46 [robe : pli 2]
E #ff7a3a 25,44 25,44 [robe : braise 1]
E #ff7a3a 35,42 35,42 [robe : braise 2]
E #5a1a0c 26,31 34,38 [logement du coeur]
E #ff9a3a 27,32 33,37 [coeur]
E #fff2d0 29,33 29,33 [point blanc]
T3 #857b6a 23,31 16,38 12,44 [manche : arrière]
T3 #cfc6b0 37,31 44,37 48,42 [manche : avant]
P #857b6a 22,31 22,22 30,16 38,22 38,31 [capuche]
P #cfc6b0 23,30 24,22 30,17 36,22 37,30 [capuche : dessus]
E #0e0b0d 26,21 36,30 [capuche : creux]
E #ff9a3a 29,24 30,25 [yeux : 1]
E #ff9a3a 33,24 34,25 [yeux : 2]
"""

EPAULE = (37, 31)
MANCHE = ("manche : avant",)


class Cendreuse(Forgee):
    ID = "cendreuse"
    W, H = 60, 64
    BOX = (18, 24, 42, 56)          # pivot [30, 56]
    MARKS = lis(DESSIN)
    VOL = True
    SOL = 56
    CORPS = ("capuche", "yeux", "manche")

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], tilt=(0, 2, 3, 2, 0, -2)[k], moves=[("robe", lambda p, k=k: (p[0] + (p[1] - 30) * 0.08 * (0, -1, -2, -1, 0, 1)[k], p[1]))])

        def armer(t):
            return dict(moves=[(MANCHE, turn(EPAULE, -40 * t))], cols={"yeux": LUEUR[1]} if t >= 0.5 else {})

        def frapper(t):
            n = [Em(CENDRE[1], 46 + 4 * t, 30 - 2 * t, 54, 38 - 2 * t, "nuage"), Em(CENDRE[0], 47 + 4 * t, 31 - 2 * t, 53, 36 - 2 * t, "nuage")] if t < 0.75 else []
            return dict(moves=[(MANCHE, turn(EPAULE, {0.0: 20, 0.25: 24, 0.5: 16, 0.75: 6, 1.0: 0}[t]))], add=n)

        def armer_souffle(t):
            return dict(dx=-2 * t, moves=[(("capuche", "yeux"), move(-t, 0)), ("manche", turn(EPAULE, -20 * t))])

        def souffle(t):
            s = [jet((40, 28), (56, 26), CENDRE[0], 1), jet((40, 32), (56, 34), CENDRE[1], 1), Em(BRAISE[0], 50, 29, 51, 30, "braise")] if t < 1 else []
            return dict(dx=1 if t < 1 else 0, moves=[("robe", lambda p: (p[0] - (p[1] - 30) * 0.12, p[1]))] if t < 1 else [], add=s)

        return self.rangs(marche, [("", armer, frapper, "fire"), ("souffle", armer_souffle, souffle, "fire")],
                          repos=lambda k: dict(moves=[("robe", lambda p, k=k: (p[0] + (p[1] - 30) * 0.05 * (0, 1, 2, 1, 0, -1)[k], p[1]))]),
                          cri=lambda k: dict(moves=[("manche", turn(EPAULE, -30))] if 1 <= k <= 4 else [], cols={"yeux": LUEUR[1]} if 1 <= k <= 4 else {}))


emit(Cendreuse, __name__)
