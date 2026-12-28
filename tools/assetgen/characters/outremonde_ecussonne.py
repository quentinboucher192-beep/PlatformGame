"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Écussonne (34x22, box 16x10), a shield bug, its green
shell like a coat of arms with a dark seam down the middle, three legs, a dark head forward, and its amber heart on its
rump, behind its shell. Every blow from the front is stopped (frontShield); Nova must pass behind it or jump over. It rushes
(« Coup d'écusson »); further from the Seuil, from further away. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 11,18 9,21 [patte 1]
T1 #4a3228 16,19 16,21 [patte 2]
T1 #4a3228 21,18 23,21 [patte 3]
P #1f6b45 6,18 8,12 16,9 24,12 25,18 [écusson]
P #2f9a5c 9,16 10,12 16,10 20,12 [reflet]
T1 #143d2c 16,10 16,18 [suture]
E #4a3228 24,13 29,18 [tête]
E #eafff4 26,14 27,15 [oeil]
T1 #4a3228 28,13 30,10 [crête : antenne]
E #8a4a1c 5,13 11,18 [logement du coeur]
E #ffc24a 6,14 10,17 [coeur]
E #fff2b0 7,15 7,15 [point blanc]
"""

SHELL = ("écusson", "reflet", "suture", "logement du coeur", "coeur", "point blanc")
LEGS = ("patte 1", "patte 2", "patte 3")
SPLIT = ((16, 0), (16, 22))  # down its seam: its rear half (side 1, its right hand: the left of the picture) and its front


class Ecussonne(Bete):
    ID = "ecussonne"
    W, H = 34, 22
    BOX = (9, 12, 25, 22) # x 9..25, y 12..22: pivot [17, 22]
    SHIFT = (1, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(28, 13), (29, 8)]}

    def rangees(self):
        F = self.f
        legs = lambda a: [("patte 1", move(a, 0)), ("patte 3", move(-a, 0))]  # noqa: E731
        crouch = [(SHELL + ("tête", "oeil", "crête : antenne"), move(0, 1))]
        idle = [F(), F(moves=[(SHELL, move(0, -1))]), F(coeur=1), F()]
        walk = [F(moves=legs(-1)), F(dy=-1), F(moves=legs(1)), F(dy=-1)]
        tele = [F(moves=crouch), F(moves=crouch, coeur=1, crete=0.5), F(moves=crouch, coeur=2, crete=1, cols={"reflet": "#6fd58a"}),
                F(dx=-1, moves=crouch, coeur=2, crete=1, cols={"reflet": "#6fd58a"})]
        attack = [F(dx=1, coeur=2, crete=1, moves=legs(2)), F(coeur=1, crete=1, moves=legs(-1)), F(coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-10, coeur="h"), F(dx=-1), F()]
        death = [F(coeur=1, add=[fente([(16, 10), (16, 18)])], moves=crouch),
                 F(coeur=-1, hide=LEGS, cut=[Moitie(*SPLIT, -8, 1, about=(16, 20)), Moitie(*SPLIT, 8, -1, about=(16, 20))]),
                 F(coeur=-2, hide=LEGS, cols={"écusson": "#143d2c", "reflet": "#1f6b45"},
                   cut=[Moitie(*SPLIT, -20, 1, about=(16, 20), dy=1), Moitie(*SPLIT, 20, -1, about=(16, 20), dy=1)]),
                 self.vide([eclat("#1f6b45", (11, 21)), eclat("#2f9a5c", (21, 21), 0.4), eclat("#4a3228", (16, 21), -0.2)]),
                 self.vide([eclat("#143d2c", (15, 21), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Ecussonne, __name__)
