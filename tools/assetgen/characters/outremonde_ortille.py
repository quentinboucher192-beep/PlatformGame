"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Ortille (34x33, box 12x16), a tuft of nettle walking
on two root feet, four toothed leaves on its stem, pale stinging hairs on top, a mint heart at the fork. Its sting burns and
slows Nova (« Piqûre d'ortie »); further from the Seuil, longer and for longer. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 12,26 10,29 [pied gauche]
T1 #4a3228 16,26 18,29 [pied droit]
T2 #2f9a5c 14,27 14,13 [tige]
P #2f9a5c 14,24 7,22 5,18 9,19 8,15 14,19 [feuille basse gauche]
P #2f9a5c 14,22 21,20 23,16 19,17 20,13 14,17 [feuille basse droite]
P #6fd58a 14,17 9,13 8,9 11,11 11,7 14,12 [feuille haute gauche]
P #6fd58a 14,16 19,12 20,8 17,10 17,6 14,11 [feuille haute droite]
P #cfe8c0 13,12 12,5 14,8 16,4 15,12 [crête : poils]
E #1f6b45 11,17 17,23 [logement du coeur]
E #7cf0a8 12,18 16,22 [coeur]
E #eafff4 13,19 13,19 [point blanc]
"""

LEAVES = ("feuille basse gauche", "feuille basse droite", "feuille haute gauche", "feuille haute droite")
UPPER = LEAVES + ("tige", "crête : poils")
FOOT = (14.0, 29.0)


def sway(d):
    """The tuft bent by d degrees round its feet (positive: forward, towards where it looks)."""
    return [(UPPER, turn(FOOT, d))]


class Ortille(Bete):
    ID = "ortille"
    W, H = 34, 33
    BOX = (11, 17, 23, 33) # x 11..23, y 17..33: pivot [17, 33]
    SHIFT = (3, 3)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : poils": [(13, 12), (11, 2), (14, 5), (17, 1), (15, 12)]}

    def rangees(self):
        F = self.f
        feet = lambda a: [("pied gauche", move(a, 0)), ("pied droit", move(-a, 0))]  # noqa: E731
        idle = [F(), F(moves=sway(3)), F(coeur=1), F(moves=sway(-3))]
        walk = [F(moves=feet(-1) + sway(4)), F(dy=-1), F(moves=feet(1) + sway(-4)), F(dy=-1)]
        tele = [F(moves=sway(-6)), F(moves=sway(-10), coeur=1, crete=0.5), F(moves=sway(-14), coeur=2, crete=1),
                F(dx=-1, moves=sway(-14), coeur=2, crete=1)]
        attack = [F(moves=sway(18), coeur=2, crete=1), F(moves=sway(10), coeur=1, crete=1), F(moves=sway(4), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-12, coeur="h"), F(dx=-1, moves=sway(-4)), F()]
        dead = {LEAVES: "#143d2c", "tige": "#1f6b45"}
        death = [F(coeur=1, moves=sway(-6), add=[fente([(14, 14), (14, 26)])]),
                 F(coeur=-1, moves=sway(14), keep={LEAVES: 0.7}),
                 F(coeur=-2, moves=sway(24), dy=2, cols=dead, keep={LEAVES: 0.45}),
                 self.vide([eclat("#2f9a5c", (10, 29)), eclat("#6fd58a", (18, 29), 0.4), eclat("#4a3228", (14, 29), -0.2)]),
                 self.vide([eclat("#1f6b45", (13, 29), -0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Ortille, __name__)
