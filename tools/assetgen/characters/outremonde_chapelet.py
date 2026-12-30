"""Outremonde, le Cœur de l'Outremonde: Le Chapelet (44x40, box 24x28), a stump of the stone of flesh rooted to its place, crowned
by a ring of eight beads, one of each thread (gold, blue, turquoise, green, coral, sun, violet, white); the orchid heart in its
middle. It lets the beads go round it, far out (« Ronde des huit », the engine's « orbit »): wait for the gap. Drawn by the kit
om_kit_coeur."""
import math

from om_kit_coeur import *  # noqa: F401,F403

DESSIN = """
P #2e1c3a 9,39 12,31 28,31 31,39 [souche : racines]
P #4a3058 12,33 13,17 27,17 28,33 [souche]
P #74365e 14,28 26,28 25,33 15,33 [souche : couture]
P #6e4e80 14,18 18,18 17,24 15,24 [souche : reflet]
E #1a1024 16,20 24,28 [logement du coeur]
E #e070ff 17,21 23,27 [coeur]
E #fbe8ff 18,22 18,22 [point blanc]
T1 #f6f0ff 15,17 13,13 [crête : blanc]
T1 #9cf04a 25,17 27,13 [crête : vert]
"""

RING = (20, 16)


def perles(r, a0, scale_=1.0):
    """The eight beads on a ring of radius r round RING, turned by a0 degrees (the gold one first)."""
    out = []
    for k, name in enumerate(ORDER):
        a = math.radians(a0 + 45 * k)
        x, y = RING[0] + r * math.cos(a), RING[1] + r * 0.55 * math.sin(a) * scale_
        out.append(Em(THREADS[name], round(x) - 1, round(y) - 1, round(x) + 1, round(y) + 1, "perle : " + name))
    return out


class Chapelet(Bete):
    ID = "chapelet"
    REGION = "coeur"
    W, H = 44, 40
    SHIFT = (2, 0)
    BOX = (10, 11, 34, 39)                  # x 10..34, y 11..39 (drawn 2 right): pivot [22, 39]
    MARKS = lis(DESSIN) + fils((13, 30), (27, 30), ("blanc", "vert", "or"), waves=2)
    COEUR = HEART_LABELS
    CRETE = {"crête : blanc": [(15, 17), (12, 9)], "crête : vert": [(25, 17), (28, 9)]}

    def rangees(self):
        F = self.f
        beat = lambda s: [(("souche", "logement du coeur", "coeur", "point blanc"), scale((20, 33), s, 2.0 - s))]  # noqa: E731
        ring = lambda r, a: perles(r, a)  # noqa: E731
        idle = [F(moves=beat(battement(k)), coeur=1 if k == 1 else 0, under=ring(9, 15 * k)) for k in range(6)]
        tele = [F(crete=0.5, coeur=1, under=ring(10, 0)), F(crete=1, coeur=1, under=ring(12, 15)), F(crete=1, coeur=2, under=ring(14, 30)),
                F(crete=1, coeur=2, dx=tremble(3, 4), under=ring(16, 45))]
        attack = [F(crete=1, coeur=2 if k % 2 == 0 else 1, under=ring(18, 60 + 25 * k)) for k in range(4)]
        hurt = [F(dx=-1, coeur="h", under=ring(9, 0)), F(under=ring(9, 0))]
        dull = {"souche": "#2e1c3a"}
        fall = lambda k: [Em(THREADS[n], 10 + 3 * i, min(37, 16 + 6 * k + (i % 3)), 12 + 3 * i, min(39, 18 + 6 * k + (i % 3)), "perle")  # noqa: E731
                          for i, n in enumerate(ORDER)]
        death = [F(coeur="h", under=ring(9, 0)), F(coeur=-1, cols=dull, under=fall(1)), F(coeur=-2, cols=dull, under=fall(2)),
                 F(coeur=-2, cols=dull, add=fall(4), keep={"souche": 0.5}),
                 self.vide(fall(4) + poussiere("#4a3058", [(14, 39), (24, 39)]))]
        return [
            clip("idle", idle, durations=[0.2, 0.1, 0.12, 0.1, 0.2, 0.25]),
            clip("telegraph", tele, durations=[0.15, 0.15, 0.2, 0.2]),
            clip("attack", attack, fps=10, loop=True),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Chapelet, __name__)
