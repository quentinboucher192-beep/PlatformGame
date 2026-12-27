"""Outremonde, les Racines suspendues (2.223, les ronces): the Épinette (40x34, box 14x14), a small bulb of bramble bristling
with pale thorns, two leaves and a pink bud on top, an amber heart showing between the thorns. It hops, then drives its thorns
into the ground: they spring up under Nova (« Épines du sol ») — further from the Seuil, a whole hedge of them. Drawn by the kit
om_kit_racines2, as the creatures of the second wave."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
E #4a3228 12,18 27,32 [bulbe]
E #6e4b36 14,19 24,28 [joue claire]
P #e9e2c4 12,22 7,20 12,25 [épine 1]
P #e9e2c4 14,18 11,13 16,17 [épine 2]
P #e9e2c4 24,17 27,12 26,18 [épine 3]
P #e9e2c4 27,22 32,20 27,25 [épine 4]
P #e9e2c4 13,29 9,31 14,31 [épine 5]
P #e9e2c4 26,29 30,31 25,31 [épine 6]
P #2f9a5c 19,18 13,14 18,15 [feuille gauche]
P #2f9a5c 20,18 26,14 22,15 [feuille droite]
P #ff7cc0 18,17 17,11 20,8 23,11 22,17 [crête : bouton]
E #8a4a1c 16,22 23,29 [logement du coeur]
E #ffc24a 17,23 22,28 [coeur]
E #fff2b0 18,24 19,25 [point blanc]
"""

THORNS = tuple("épine %d" % i for i in range(1, 7))
LEAVES = ("feuille gauche", "feuille droite")
BUD = ("crête : bouton",)
BULB = ("bulbe", "joue claire", "logement du coeur", "coeur", "point blanc")
FOOT = (20.0, 32.0)


def squash(px, h=14.0):
    """The bulb lower by `px` pixels (negative: stretched), on the ground."""
    return ("*", scale(FOOT, 1 + px / 40.0, (h - px) / h))


class Epinette(Bete):
    ID = "epinette"
    W, H = 40, 34
    BOX = (13, 20, 27, 34)             # x 13..27, y 20..34 (the rest drawing moved by SHIFT): pivot [20, 34]
    SHIFT = (0, 2)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : bouton": [(18, 17), (16, 7), (20, 3), (24, 7), (22, 17)]}

    def rangees(self):
        F = self.f
        bristle = [(THORNS, toward((20, 25), -0.15))]   # the thorns stand out a little
        idle = [F(), F(moves=[(BUD, move(0, 1))]), F(coeur=1, moves=bristle), F(), F(moves=[(LEAVES, move(0, -1))])]
        walk = [F(moves=[squash(2)]), F(dy=-3, moves=[squash(-2)]), F(dy=-5, moves=[squash(-1)]), F(dy=-3), F(moves=[squash(3)]), F()]
        tele = [F(moves=[squash(2)] + bristle), F(moves=[squash(4)] + bristle, coeur=1, crete=0.5),
                F(moves=[squash(5), (THORNS, toward((20, 25), -0.2))], coeur=2, crete=1),
                F(dx=1, moves=[squash(5), (THORNS, toward((20, 25), -0.2))], coeur=2, crete=1, cols={THORNS: "#fff2b0"})]
        # It drives its thorns down: the bulb drops, its lower thorns sink out of sight, those of the top lie back.
        attack = [F(dy=2, moves=[squash(6), (THORNS[4:], move(0, 3))], coeur=2, crete=1),
                  F(dy=2, moves=[squash(5)], hide=THORNS[4:], coeur=1, crete=1),
                  F(dy=1, moves=[squash(2)], hide=THORNS[4:], coeur=1, crete=0.5),
                  F()]
        hurt = [F(dx=-2, tilt=-10, coeur="h"), F(dx=-1, moves=[squash(2)]), F()]
        dead = {BUD: "#c2408c", LEAVES: "#143d2c"}
        death = [F(coeur=1, moves=[squash(3)], keep={THORNS: 0.6}),
                 F(coeur=-1, moves=[squash(6)], hide=THORNS[::2]),
                 F(coeur=-2, cols=dead, moves=[squash(9)], hide=THORNS),
                 F(coeur=-2, cols=dead, moves=[squash(12), (BUD + LEAVES, move(0, 4))], hide=THORNS),
                 self.vide([eclat("#e9e2c4", (12, 31)), eclat("#e9e2c4", (28, 31), 0.5), eclat("#4a3228", (20, 31), -0.2),
                            Pm("#c2408c", [(18, 31), (20, 28), (22, 31)], "bouton")]),
                 self.vide([eclat("#6e4b36", (17, 31)), eclat("#e9e2c4", (24, 31), 0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.12, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Epinette, __name__)
