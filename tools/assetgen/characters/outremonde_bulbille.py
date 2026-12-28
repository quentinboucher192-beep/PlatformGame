"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Bulbille (32x28, box 16x14), a pot-bellied pale
bulb studded with small amber bulbils, a green sprout on top, short roots under it, an amber heart in its belly. It
throws its bulbils in an arc (« Bulbille lancée »); when it dies two Radicelles come out of the ground in its place
(« deathSpawn »). Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #6e4b36 13,27 11,25 [racine gauche]
T1 #6e4b36 19,27 21,25 [racine droite]
E #c49a6c 9,12 23,27 [bulbe]
T1 #96704c 12,14 11,24 [strie gauche]
T1 #96704c 20,14 21,24 [strie droite]
E #e08a2c 8,17 10,19 [bulbille 1]
E #e08a2c 22,16 24,18 [bulbille 2]
E #e08a2c 11,11 13,13 [bulbille 3]
E #e08a2c 20,23 22,25 [bulbille 4]
P #2f9a5c 15,12 13,6 16,9 19,5 17,12 [crête : pousse]
E #8a4a1c 14,17 18,21 [logement du coeur]
E #ffc24a 15,18 17,20 [coeur]
E #fff2b0 16,19 16,19 [point blanc]
"""

BULBILS = tuple("bulbille %d" % i for i in range(1, 5))
BODY = ("bulbe", "strie gauche", "strie droite", "crête : pousse", "logement du coeur", "coeur", "point blanc") + BULBILS


def squat(k):
    """The bulb pressed down by k (0 at rest), wider."""
    return [(BODY, scale((16.0, 27.0), 1.0 + k, 1.0 - k))]


class Bulbille(Bete):
    ID = "bulbille"
    W, H = 32, 28
    BOX = (8, 14, 24, 28)  # x 8..24, y 14..28: pivot [16, 28]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pousse": [(15, 12), (13, 5), (16, 7), (19, 4), (17, 12)]}

    def rangees(self):
        F = self.f
        idle = [F(), F(moves=squat(0.04)), F(coeur=1), F(moves=squat(-0.03))]
        walk = [F(moves=[(BODY, turn((16, 27), 5))]), F(dy=-1), F(moves=[(BODY, turn((16, 27), -5))]), F(dy=-1)]
        tele = [F(moves=squat(0.06), coeur=1), F(moves=squat(0.1), coeur=1, crete=0.5), F(moves=squat(0.12), coeur=2, crete=1),
                F(dx=1, moves=squat(0.12), coeur=2, crete=1)]
        attack = [F(moves=squat(-0.08), coeur=2, crete=1, hide=BULBILS[2:3]), F(moves=squat(-0.04), coeur=1, crete=1, hide=BULBILS[2:3]),
                  F(coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, coeur="h", moves=[(BODY, turn((16, 27), -8))]), F(dx=-1), F()]
        death = [F(coeur=1, add=[fente([(12, 15), (16, 19), (20, 24)])]),
                 F(coeur=-1, moves=squat(0.12), hide=BULBILS[:2]),
                 F(coeur=-2, dy=2, moves=squat(0.3), hide=BULBILS, cols={"bulbe": "#96704c", "crête : pousse": "#1f6b45"}),
                 self.vide([eclat("#c49a6c", (12, 27)), eclat("#e08a2c", (20, 27), 0.4), Px("#2f9a5c", (16, 27), "pousse")]),
                 self.vide([eclat("#96704c", (16, 27), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Bulbille, __name__)
