"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Vesseloup (36x28, box 18x16), a puffball sat on the moss: a
round tan skin with darker warts, a pore on top, a pink heart under the skin. It never moves; when Nova comes near it squashes and
blows a ring of spores all round it, one gap left to slip through (« Bouffée de spores ») — further from the Seuil, a wider ring.
Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #2f9a5c 7,27 11,24 25,24 29,27 [mousse]
E #c49a6c 9,11 27,27 [vesse]
E #96704c 11,20 25,27 [dessous]
E #96704c 12,14 14,16 [verrue 1]
E #96704c 21,13 23,15 [verrue 2]
E #96704c 24,18 26,20 [verrue 3]
E #96704c 10,18 12,20 [verrue 4]
P #96704c 16,12 18,8 20,12 [crête : pore]
E #6e1f52 15,16 21,22 [logement du coeur]
E #ff7cc0 16,17 20,21 [coeur]
E #ffe0f2 17,18 17,18 [point blanc]
"""

BALL = ("vesse", "dessous", "verrue 1", "verrue 2", "verrue 3", "verrue 4", "crête : pore", "logement du coeur", "coeur", "point blanc")
FOOT = (18.0, 27.0)


class Vesseloup(Bete):
    ID = "vesseloup"
    W, H = 36, 32
    BOX = (9, 16, 27, 32)              # x 9..27, y 16..32: pivot [18, 32]
    SHIFT = (0, 4)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pore": [(16, 12), (18, 6), (20, 12)]}

    def rangees(self):
        F = self.f
        sq = lambda k: [(BALL, scale(FOOT, 1 + k, 1 - k))]  # noqa: E731
        idle = [F(), F(moves=sq(0.03)), F(coeur=1, moves=sq(0.04)), F(moves=sq(0.01))]
        tele = [F(moves=sq(0.08)), F(moves=sq(0.14), coeur=1, crete=0.5), F(moves=sq(0.2), coeur=2, crete=1),
                F(dx=1, moves=sq(0.2), coeur=2, crete=1, cols={"vesse": "#cfe8c0"})]
        ring = etincelles("#ff7cc0", (18, 16), 13, n=8) + etincelles("#ffe0f2", (18, 16), 9, n=6, turn_=0.5)
        attack = [F(moves=sq(-0.1), coeur=2, crete=1, add=etincelles("#ffe0f2", (18, 16), 9, n=6, turn_=0.5)),
                  F(moves=sq(-0.04), coeur=1, crete=1, add=ring), F(coeur=1, crete=0.5, add=etincelles("#c2408c", (18, 16), 15, n=8, turn_=0.25)), F()]
        hurt = [F(dx=-2, coeur="h", moves=sq(0.12)), F(dx=-1, moves=sq(0.05)), F()]
        dead = {("vesse", "dessous"): "#6e4b36"}
        death = [F(coeur=1, moves=sq(0.2), add=[fente([(15, 13), (18, 17), (21, 14)])]),
                 F(coeur=-1, moves=sq(0.35), cols=dead, add=etincelles("#ffe0f2", (18, 18), 12, n=8)),
                 F(coeur=-2, moves=sq(0.55), cols=dead, keep={BALL: 0.6}, add=etincelles("#ff7cc0", (18, 18), 15, n=8, turn_=0.5)),
                 self.vide([Pm("#2f9a5c", [(7, 27), (11, 24), (25, 24), (29, 27)], "mousse"), eclat("#6e4b36", (14, 27)), eclat("#96704c", (22, 27), 0.4)]),
                 self.vide([Pm("#2f9a5c", [(7, 27), (11, 25), (25, 25), (29, 27)], "mousse"), eclat("#6e4b36", (18, 27), -0.3)])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Vesseloup, __name__)
