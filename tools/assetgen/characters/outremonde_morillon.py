"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Morillon (36x32, box 16x22), a morel on a short pale stalk: its
cap a honeycomb of brown ridges and dark pits, an amber heart in the stalk. It keeps its place, then puffs its spores up in three arcs
(« Spores du morillon ») — further from the Seuil, five. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #cfe8c0 13,30 14,20 22,20 23,30 [pied]
T1 #96704c 14,30 22,30 [ourlet]
P #96704c 11,21 12,12 15,6 18,4 21,6 24,12 25,21 [chapeau]
E #4a3228 14,9 16,12 [alvéole 1]
E #4a3228 19,7 21,10 [alvéole 2]
E #4a3228 13,14 15,17 [alvéole 3]
E #4a3228 17,12 19,15 [alvéole 4]
E #4a3228 21,12 23,15 [alvéole 5]
E #4a3228 15,17 17,20 [alvéole 6]
E #4a3228 19,17 21,20 [alvéole 7]
T1 #c49a6c 12,13 24,13 [crête : arête]
E #8a4a1c 15,22 21,28 [logement du coeur]
E #ffc24a 16,23 20,27 [coeur]
E #fff2b0 17,24 17,24 [point blanc]
"""

CAP = ("chapeau",) + tuple("alvéole %d" % i for i in range(1, 8)) + ("crête : arête",)
PITS = tuple("alvéole %d" % i for i in range(1, 8))
FOOT = (18.0, 30.0)


class Morillon(Bete):
    ID = "morillon"
    W, H = 36, 32
    BOX = (10, 10, 26, 32)             # x 10..26, y 10..32: pivot [18, 32]
    SHIFT = (0, 1)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : arête": [(12, 12), (24, 12)]}

    def rangees(self):
        F = self.f
        squash = lambda k: [("*", scale(FOOT, 1 + k, 1 - k))]  # noqa: E731
        idle = [F(), F(moves=[(CAP, move(0, -1))]), F(coeur=1), F(moves=squash(0.03))]
        tele = [F(moves=squash(0.06)), F(moves=squash(0.1), coeur=1, crete=0.5), F(moves=squash(0.14), coeur=2, crete=1),
                F(dx=1, moves=squash(0.14), coeur=2, crete=1, cols={PITS: "#ff7cc0"})]
        puff = [Px("#ffe0f2", (18, 2), "spore"), Px("#ff7cc0", (14, 3), "spore"), Px("#ff7cc0", (22, 3), "spore")]
        attack = [F(moves=squash(-0.1), coeur=2, crete=1, cols={PITS: "#c2408c"}, add=puff),
                  F(moves=squash(-0.05), coeur=1, crete=1, add=[Px("#ff7cc0", (17, 1), "spore"), Px("#ffe0f2", (12, 2), "spore")]),
                  F(coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-10, coeur="h"), F(dx=-1, moves=squash(0.05)), F()]
        dead = {CAP: "#4a3228", "pied": "#96704c"}
        death = [F(coeur=1, moves=squash(0.1), add=[fente([(18, 6), (17, 12), (19, 18)])]),
                 F(coeur=-1, cut=[Moitie((18, 0), (18, 32), -8, -1, about=(18, 30)), Moitie((18, 0), (18, 32), 8, about=(18, 30))]),
                 F(coeur=-2, cols=dead, cut=[Moitie((18, 0), (18, 32), -22, -1, about=(18, 30), dy=1), Moitie((18, 0), (18, 32), 22, about=(18, 30), dy=1)]),
                 self.vide([eclat("#96704c", (12, 30)), eclat("#4a3228", (23, 30), 0.4), eclat("#cfe8c0", (18, 30), -0.2)]),
                 self.vide([eclat("#96704c", (15, 30), -0.3)])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Morillon, __name__)
