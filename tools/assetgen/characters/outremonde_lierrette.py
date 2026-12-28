"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Lierrette (32x39, box 12x22), a sprig of ivy on two
roots, four pointed leaves up its twisted stem, a cluster of dark berries on top, a tendril, a pink heart low in the stem.
It keeps its place and throws berries of glue that stick to the walls a moment before they fall (« Baie de glu », from its
berries: origin [0, -18]); further from the Seuil, three. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 13,32 11,35 [racine gauche]
T1 #4a3228 19,32 21,35 [racine droite]
T2 #4a3228 16,33 15,26 17,20 16,15 [tige]
P #1f6b45 15,29 8,26 9,22 13,24 [feuille 1]
P #1f6b45 17,26 24,23 23,19 19,22 [feuille 2]
P #2f9a5c 16,21 10,17 12,13 15,16 [feuille 3]
P #2f9a5c 17,18 22,14 21,11 18,14 [feuille 4]
E #6e1f52 12,8 16,12 [baie 1]
E #6e1f52 16,7 20,11 [baie 2]
E #c2408c 14,10 18,14 [baie 3]
T1 #2f9a5c 18,8 21,4 [crête : vrille]
E #6e1f52 13,25 19,31 [logement du coeur]
E #ff7cc0 14,26 18,30 [coeur]
E #ffe0f2 15,27 15,27 [point blanc]
"""

LEAVES = ("feuille 1", "feuille 2", "feuille 3", "feuille 4")
BERRIES = ("baie 1", "baie 2", "baie 3")
UPPER = ("tige",) + LEAVES + BERRIES + ("crête : vrille",)
FOOT = (16.0, 35.0)
RIPE = {"baie 3": "#ff7cc0"}


def sway(d):
    """The sprig bent by d degrees round its roots (positive: forward)."""
    return [(UPPER, turn(FOOT, d))]


class Lierrette(Bete):
    ID = "lierrette"
    W, H = 32, 39
    BOX = (10, 17, 22, 39) # x 10..22, y 17..39: pivot [16, 39]
    SHIFT = (0, 3)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : vrille": [(18, 8), (19, 1)]}

    def rangees(self):
        F = self.f
        idle = [F(), F(moves=sway(2)), F(coeur=1), F(moves=sway(-2))]
        tele = [F(moves=sway(-4)), F(moves=sway(-7), coeur=1, crete=0.5, cols=RIPE), F(moves=sway(-10), coeur=2, crete=1, cols=RIPE),
                F(dx=-1, moves=sway(-10), coeur=2, crete=1, cols=RIPE)]
        attack = [F(moves=sway(10), coeur=2, crete=1, hide=("baie 3",)), F(moves=sway(5), coeur=1, crete=1, hide=("baie 3",)),
                  F(moves=sway(2), coeur=1, crete=0.5, hide=("baie 3",)), F()]
        hurt = [F(dx=-2, tilt=-8, coeur="h"), F(dx=-1, moves=sway(-3)), F()]
        death = [F(coeur=1, add=[fente([(16, 16), (15, 26), (16, 32)])]),
                 F(coeur=-1, moves=sway(8), keep={LEAVES: 0.7}, hide=("baie 1",)),
                 F(coeur=-2, moves=sway(16), cols={LEAVES: "#143d2c"}, keep={LEAVES: 0.4}, hide=BERRIES),
                 self.vide([eclat("#1f6b45", (11, 35)), eclat("#4a3228", (20, 35), 0.4), Px("#6e1f52", (16, 35), "baie")]),
                 self.vide([eclat("#1f6b45", (15, 35), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Lierrette, __name__)
