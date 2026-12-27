"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Glandin (32x30, box 12x12), an acorn on two root feet,
its cup pulled down like a cap, a green stalk on top, an amber heart in its belly. It hops about, then leaps onto Nova
(« Saut de gland ») — further from the Seuil, from much further away. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 13,26 11,29 [pied gauche]
T1 #4a3228 19,26 21,29 [pied droit]
E #c49a6c 10,14 22,28 [gland]
E #96704c 12,20 20,27 [ventre]
P #6e4b36 9,17 10,13 14,10 18,10 22,13 23,17 [cupule]
T1 #4a3228 11,15 21,15 [rang de la cupule]
P #2f9a5c 16,11 15,5 18,8 [crête : pédoncule]
E #8a4a1c 13,19 19,25 [logement du coeur]
E #ffc24a 14,20 18,24 [coeur]
E #fff2b0 15,21 15,21 [point blanc]
"""

FEET = ("pied gauche", "pied droit")
CUP = ("cupule", "rang de la cupule")
STALK = ("crête : pédoncule",)
FOOT = (16.0, 29.0)


def squash(px, h=19.0):
    """The acorn lower by `px` pixels (negative: stretched), on its feet."""
    return ("*", scale(FOOT, 1 + px / 30.0, (h - px) / h))


class Glandin(Bete):
    ID = "glandin"
    W, H = 32, 32
    BOX = (10, 20, 22, 32)             # x 10..22, y 20..32: pivot [16, 32]
    SHIFT = (0, 2)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pédoncule": [(16, 11), (16, 3), (18, 6)]}

    def rangees(self):
        F = self.f
        tuck = [(FEET, move(0, -2))]
        idle = [F(), F(moves=[(STALK, move(0, 1))]), F(coeur=1), F(moves=[squash(1)]), F()]
        # In the air (the engine plays « walk » while it hops): stretched, then its feet tucked under.
        walk = [F(moves=[squash(-2)]), F(moves=[squash(-1)] + tuck), F(tilt=8, moves=tuck), F(moves=[squash(1)])]
        tele = [F(moves=[squash(2)]), F(moves=[squash(4)], coeur=1, crete=0.5), F(moves=[squash(5), (CUP, move(0, 1))], coeur=2, crete=1),
                F(dx=1, moves=[squash(5), (CUP, move(0, 1))], coeur=2, crete=1)]
        attack = [F(moves=[squash(-4)] + tuck, coeur=2, crete=1), F(tilt=14, moves=[squash(-2)] + tuck, coeur=1, crete=1),
                  F(moves=[squash(3)], coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-12, coeur="h"), F(dx=-1, moves=[squash(2)]), F()]
        dead = {STALK: "#143d2c", "gland": "#96704c"}
        death = [F(coeur=1, moves=[squash(3)], add=[fente([(16, 14), (15, 21), (17, 27)])]),
                 F(coeur=-1, cut=[Moitie((16, 0), (16, 30), -8, -1, about=(16, 28)), Moitie((16, 0), (16, 30), 8, about=(16, 28))]),
                 F(coeur=-2, cols=dead, cut=[Moitie((16, 0), (16, 30), -20, -1, about=(16, 28), dy=1), Moitie((16, 0), (16, 30), 20, about=(16, 28), dy=1)]),
                 self.vide([eclat("#6e4b36", (11, 28)), eclat("#c49a6c", (20, 28), 0.4), eclat("#96704c", (16, 28), -0.2)]),
                 self.vide([eclat("#6e4b36", (13, 28), -0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.08, 0.12, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Glandin, __name__)
