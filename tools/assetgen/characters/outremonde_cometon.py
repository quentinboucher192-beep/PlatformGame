"""Outremonde, l'Archipel des lunes: le Cométon (46x28, box 18x16), a small comet that lives: a head of opal ice with two cold
eyes, its tail of gold and rust streaming back in three locks. It spits a comet of its own: slow at first, then faster and
faster, it leaves a trail of ice on what it crosses (an enemy shot « accel » > 0 with an icy « trail »). It flies. Drawn by the
kit om_kit_archipel."""
from om_kit_archipel import *  # noqa: F401,F403

DESSIN = """
P #b8642a 18,12 9,8 2,10 8,13 1,16 9,17 3,21 12,19 18,20 [queue : sombre]
P #f0a04a 19,13 11,10 5,12 11,14 6,17 13,17 19,19 [queue]
P #ffd27a 20,14 14,12 10,14 15,15 12,17 20,17 [queue : vive]
E #57aeb4 16,8 32,24 [tête : ombre]
E #86d8d2 16,7 32,22 [tête]
E #b8eee6 18,8 26,14 [tête : clair]
E #367a88 20,15 24,19 [logement du coeur]
E #7fe8ff 21,16 23,18 [coeur]
E #e8fdff 21,16 21,16 [point blanc]
E #0c1218 27,12 28,14 [oeil]
E #0c1218 30,12 30,14 [oeil : loin]
T1 #367a88 27,18 30,18 [bouche]
"""

TAIL = ("queue",)
PALE, GOLD = "#b8eee6", "#f0a04a"


def souffle(x, y):
    return [Em("#e4fbf6", x, y - 1, x + 2, y + 1, "comète"), Px("#ffd27a", (x - 1, y), "comète : traîne")]


class Cometon(Bete):
    ID = "cometon"
    REGION = "archipel"
    W, H = 46, 28
    SHIFT = (5, 2)
    BOX = (20, 8, 38, 24)                  # x 20..38, y 8..24: pivot [29, 24]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (24, 15)

    def rangees(self):
        F = self.f
        whip = lambda k: [(TAIL, along((20, 15), (2, 15), 0, 2 * k, 1.5))]  # noqa: E731
        idle = [F(moves=whip(k), dy=d) for k, d in ((0, 0), (0.5, 0), (1, 1), (0.5, 1), (0, 0), (-0.5, -1), (-1, -1), (-0.5, 0))]
        fly = [F(moves=whip(k), tilt=-6) for k in (0, 1, 1.5, 1, 0, -1, -1.5, -1)]
        tele = [F(moves=whip(-1) + [(TAIL, scale((20, 15), 1.1, 1.0))], coeur=1),
                F(moves=whip(1) + [(TAIL, scale((20, 15), 1.08, 1.1))], coeur=1),
                F(moves=whip(-1) + [(TAIL, scale((20, 15), 1.1, 1.15))], coeur=2),
                F(dx=tremble(3, 4), moves=[(TAIL, scale((20, 15), 1.12, 1.2))], coeur=2)]
        attack = [F(dx=2, coeur=2, add=souffle(34, 18)), F(dx=1, coeur=1, moves=whip(1)), F(moves=whip(-1))]
        hurt = [F(dx=-1, coeur="h", moves=whip(1.5), add=miettes(PALE, [(14, 6), (36, 22)])), F(moves=whip(-1))]
        dull = {"tête": "#57aeb4", "tête : clair": "#86d8d2", "queue : vive": "#f0a04a", "queue": "#b8642a", "queue : sombre": "#6e3a1c"}
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=[(TAIL, scale((20, 15), 0.7, 0.8))]),
                 F(coeur=-2, cols=dull, moves=[(TAIL, scale((20, 15), 0.4, 0.6))], dy=2, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, hide=TAIL, dy=4, tilt=40, keep={"*": 0.3}),
                 self.vide(poussiere(PALE, [(20, 24), (26, 25), (31, 23)]) + poussiere(GOLD, [(16, 24)]))]
        return [
            clip("idle", idle, fps=10),
            clip("move", fly, fps=12),
            clip("telegraph", tele, durations=[0.14, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Cometon, __name__)
