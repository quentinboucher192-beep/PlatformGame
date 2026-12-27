"""Outremonde, les Racines suspendues (2.223, les ronces): the Ronceau (60x38, box 22x16), a low tangle of bramble canes that
crawls on its knots: three wine-dark canes arched over an amber heart, pale thorns along them, one long cane held back as a
whip. It lashes with it (« Fouet de ronce »), and further from the Seuil it lashes the whole room's floor with thorns. Drawn by
the kit om_kit_racines2, as the creatures of the second wave."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #6e1f52 6,30 8,20 16,13 25,12 [canne arrière]
T2 #6e1f52 40,30 37,20 30,14 22,13 [canne du fond]
P #4a3228 9,31 12,24 20,20 28,20 35,24 38,31 [souche]
T2 #c2408c 4,31 7,22 14,16 22,15 [canne avant gauche]
T2 #c2408c 42,31 39,23 33,18 25,16 [canne avant droite]
T2 #6e1f52 30,19 36,12 42,9 46,10 [fouet]
P #e9e2c4 8,21 6,18 10,20 [épine 1]
P #e9e2c4 15,15 15,11 18,14 [épine 2]
P #e9e2c4 38,21 41,18 40,22 [épine 3]
P #e9e2c4 33,17 34,13 36,16 [épine 4]
P #e9e2c4 40,9 41,5 43,9 [épine du fouet]
P #2f9a5c 19,15 17,9 22,12 25,7 25,14 [crête : feuilles]
E #8a4a1c 19,21 28,29 [logement du coeur]
E #ffc24a 20,22 27,28 [coeur]
E #fff2b0 22,23 24,25 [point blanc]
"""

BACK = ("canne arrière", "canne du fond")
FRONT = ("canne avant gauche", "canne avant droite", "épine 1", "épine 2", "épine 3", "épine 4")
WHIP = ("fouet", "épine du fouet")
LEAVES = ("crête : feuilles",)
ROOT = (24.0, 31.0)


def squash(px, h=20.0):
    """The whole tangle lower by `px` pixels (negative: higher), its knots on the ground."""
    return ("*", scale(ROOT, 1, (h - px) / h))


class Ronceau(Bete):
    ID = "ronceau"
    W, H = 60, 38                      # the whip lashes out 12 pixels further and 6 higher than at rest
    BOX = (15, 22, 37, 38)             # x 15..37, y 22..38 (the rest drawing moved by SHIFT): pivot [26, 38]
    SHIFT = (2, 6)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : feuilles": [(19, 15), (16, 6), (22, 10), (26, 4), (25, 14)]}

    def rangees(self):
        F = self.f
        whip_back = (WHIP, turn((30, 19), -30))
        whip_out = (WHIP, chain(turn((30, 19), 34), move(2, 4)))
        idle = [F(), F(moves=[(LEAVES, move(0, 1)), (WHIP, turn((30, 19), -6))]), F(coeur=1), F(moves=[(WHIP, turn((30, 19), 6))]), F()]
        walk = [F(moves=[(FRONT, move(1, 0)), squash(1)]), F(dx=1, moves=[(BACK, move(1, 0))]), F(dx=1, moves=[squash(-1)]),
                F(dx=1, moves=[(FRONT, move(-1, 0))]), F(moves=[squash(1)]), F()]
        tele = [F(moves=[whip_back]), F(moves=[whip_back, squash(2)], coeur=1, crete=0.5),
                F(moves=[(WHIP, turn((30, 19), -48)), squash(3)], coeur=2, crete=1),
                F(dx=-1, moves=[(WHIP, turn((30, 19), -52)), squash(3)], coeur=2, crete=1, cols={WHIP[1:]: "#fff2b0"})]
        attack = [F(dx=1, moves=[whip_out, squash(-2)], coeur=2, crete=1),
                  F(dx=2, moves=[(WHIP, chain(turn((30, 19), 52), move(3, 6))), squash(-1)], coeur=1, crete=1),
                  F(dx=1, moves=[(WHIP, turn((30, 19), 20))], coeur=1, crete=0.5),
                  F()]
        hurt = [F(dx=-2, tilt=-6, moves=[(BACK + FRONT, turn((24, 24), -8))], coeur="h"), F(dx=-1, moves=[squash(2)]), F()]
        dead = {LEAVES: "#143d2c", FRONT[:2]: "#6e1f52"}
        death = [F(coeur=1, moves=[squash(3)]),
                 F(coeur=-1, moves=[squash(6), (WHIP, turn((30, 19), 40))]),
                 F(coeur=-2, cols=dead, moves=[squash(9), (BACK, move(-2, 3)), (WHIP, chain(turn((30, 19), 60), move(0, 6)))]),
                 F(coeur=-2, cols=dead, moves=[squash(12), (BACK, move(-3, 5)), (FRONT, move(0, 3)), (WHIP, chain(turn((30, 19), 70), move(0, 9)))]),
                 self.vide([eclat("#c2408c", (12, 31)), eclat("#6e1f52", (30, 31), 0.4), eclat("#e9e2c4", (22, 30), -0.3),
                            Pm("#143d2c", [(18, 31), (21, 28), (24, 31)], "feuille")]),
                 self.vide([eclat("#4a3228", (20, 31)), eclat("#6e1f52", (27, 31), -0.2)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Ronceau, __name__)
