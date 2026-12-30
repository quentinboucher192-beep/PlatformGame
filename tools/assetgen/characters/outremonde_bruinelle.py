"""Outremonde, les Jardins à l'envers: La Bruinelle (36x30, box 16x20), a sprout that weeps upside down: a sea-green bulb on two
root feet, a drooping stem on top with one leaf, two sad eyes, a curled leaf spout on its front, an orchid heart. Its drops leave
the spout level, then fall upward (a spread of shots with a negative gravity). Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #357060 16,11 16,6 18,3 [tige]
P #5aa886 18,4 23,2 26,4 22,6 [tige : feuille]
T1 #6c4c3c 12,24 10,27 [pied : arrière]
E #5aa886 9,10 23,25 [corps]
E #9fe0b8 11,11 18,17 [corps : reflet]
T1 #6c4c3c 19,24 21,27 [pied : avant]
P #357060 22,14 27,12 28,15 24,16 [bec]
T1 #9fe0b8 24,13 26,13 [bec : bord]
E #140e1c 13,15 14,17 [oeil : gauche]
E #140e1c 18,15 19,17 [oeil : droit]
T1 #1e3f3c 12,14 14,13 [sourcil]
T1 #1e3f3c 18,13 20,14 [sourcil]
E #5e2678 14,20 18,24 [logement du coeur]
E #e07cff 15,21 17,23 [coeur]
E #fbe4ff 15,21 15,21 [point blanc]
"""

FEET = (16, 27)
BODY = ("tige", "corps", "bec", "oeil", "sourcil", "logement du coeur", "coeur", "point blanc")


class Bruinelle(Bete):
    ID = "bruinelle"
    REGION = "jardins"
    W, H = 36, 30
    SHIFT = (1, 2)                         # room for the spout and the drop: the drawing moved in its frame
    BOX = (9, 9, 25, 29)                   # pivot [17, 29]
    MARKS = lis(DESSIN)
    COEUR = COEUR

    def rangees(self):
        F = self.f
        squash = lambda sx, sy: [(BODY, scale(FEET, sx, sy))]  # noqa: E731
        droop = lambda d: [(("tige",), turn((16, 11), d))]  # noqa: E731
        idle = [F(moves=droop(0), add=goutte(25, 8)), F(moves=squash(1.03, 0.97) + droop(3), add=goutte(25, 6)),
                F(moves=squash(1.04, 0.96) + droop(5), coeur=1, add=goutte(25, 4)), F(moves=squash(1.02, 0.98) + droop(3), add=goutte(25, 2)),
                F(moves=droop(0))]
        walk = [F(dy=0, moves=droop(-4) + [(("pied : avant",), turn(FEET, 15))]), F(dy=-1, moves=droop(0)),
                F(dy=0, moves=droop(4) + [(("pied : arrière",), turn(FEET, -15))]), F(dy=-1, moves=droop(0))]
        puff = [(("bec",), scale((22, 14), 1.2, 1.3))]
        tele = [F(moves=squash(1.04, 0.96) + droop(-6), coeur=1), F(moves=squash(1.08, 0.92) + droop(-10) + puff, coeur=1),
                F(moves=squash(1.1, 0.9) + droop(-12) + puff, coeur=2), F(dx=tremble(3, 4), moves=squash(1.1, 0.9) + droop(-12) + puff, coeur=2)]
        spit = lambda k: goutte(29, 11 - 2 * k, "jet") if k < 3 else []  # noqa: E731
        attack = [F(moves=squash(0.94, 1.06) + droop(8), coeur=2, add=spit(0)), F(moves=squash(0.96, 1.04) + droop(6), coeur=1, add=spit(1)),
                  F(moves=squash(1.0, 1.0) + droop(2), add=spit(2))]
        hurt = [F(dx=-2, coeur="h", moves=squash(1.05, 0.94), add=miettes("#9fe0b8", [(6, 12), (26, 8)])), F(dx=-1)]
        dull = {"corps": "#357060", "tige": "#1e3f3c", "bec": "#1e3f3c", "corps : reflet": "#5aa886"}
        wilt = lambda k: [(BODY, scale(FEET, 1.0 + 0.1 * k, 1.0 - 0.2 * k)), (("tige",), turn((16, 11), 25 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=wilt(1)), F(coeur=-2, cols=dull, moves=wilt(2)),
                 F(coeur=-2, cols=dull, moves=wilt(3), keep={"*": 0.5}),
                 self.vide(poussiere("#357060", [(11, 26), (19, 26)]) + poussiere("#9fe0b8", [(15, 25)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", walk, fps=8),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.16, 0.14]),
            clip("attack", attack, durations=[0.08, 0.08, 0.12]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Bruinelle, __name__)
