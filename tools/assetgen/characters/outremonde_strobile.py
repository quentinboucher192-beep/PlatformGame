"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Strobile (32x32, box 14x16), a pine cone rolled up tight,
its scales in rows round an amber heart, a tuft of needles on top. It rolls along the ground, then stops and throws its scales
in a fan (« Écailles en éventail ») — further from the Seuil, twice as many. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
E #6e4b36 9,10 23,29 [cône]
P #96704c 10,14 16,11 22,14 16,17 [écaille 1]
P #96704c 9,20 13,17 16,20 12,23 [écaille 2]
P #96704c 23,20 19,17 16,20 20,23 [écaille 3]
P #96704c 10,25 13,23 16,26 13,28 [écaille 4]
P #96704c 22,25 19,23 16,26 19,28 [écaille 5]
P #c49a6c 13,13 16,12 19,13 16,15 [écaille 6]
P #2f9a5c 15,11 13,4 16,7 19,4 17,11 [crête : aiguilles]
E #8a4a1c 13,17 19,23 [logement du coeur]
E #ffc24a 14,18 18,22 [coeur]
E #fff2b0 15,19 15,19 [point blanc]
"""

SCALES = tuple("écaille %d" % i for i in range(1, 7))
MID = (16.0, 20.0)


class Strobile(Bete):
    ID = "strobile"
    W, H = 36, 32
    BOX = (11, 14, 25, 30)              # x 11..25, y 14..30: pivot [18, 30]
    SHIFT = (2, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : aiguilles": [(15, 11), (12, 2), (16, 5), (20, 2), (17, 11)]}
    CENTER = (18, 20)

    def rangees(self):
        F = self.f
        open_ = [(SCALES, toward(MID, -0.18))]
        idle = [F(), F(moves=[(SCALES[5:], move(0, -1))]), F(coeur=1), F()]
        # It rolls along the ground (the engine plays « walk »): a quarter turn at each frame.
        move_ = [F(tilt=a) for a in (0, 90, 180, 270)]
        tele = [F(moves=open_), F(moves=open_, coeur=1, crete=0.5), F(moves=[(SCALES, toward(MID, -0.3))], coeur=2, crete=1),
                F(dx=1, moves=[(SCALES, toward(MID, -0.3))], coeur=2, crete=1, cols={SCALES[:5]: "#c49a6c"})]
        attack = [F(moves=[(SCALES, toward(MID, -0.4))], hide=SCALES[1:3], coeur=2, crete=1),
                  F(moves=[(SCALES, toward(MID, -0.2))], hide=SCALES[1:5], coeur=1, crete=1),
                  F(moves=open_, coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-20, coeur="h"), F(dx=-1, tilt=-8), F()]
        dead = {"cône": "#4a3228", "crête : aiguilles": "#143d2c"}
        death = [F(coeur=1, moves=open_),
                 F(coeur=-1, moves=[(SCALES, toward(MID, -0.5))], keep={SCALES: 0.6}),
                 F(coeur=-2, cols=dead, dy=2, moves=[(SCALES, toward(MID, -0.7)), ("*", scale((16, 29), 1.1, 0.8))], hide=SCALES[::2]),
                 self.vide([eclat("#96704c", (10, 29)), eclat("#96704c", (22, 29), 0.5), eclat("#6e4b36", (16, 29), -0.2),
                            eclat("#c49a6c", (13, 29), 0.3)]),
                 self.vide([eclat("#6e4b36", (14, 29)), eclat("#96704c", (19, 29), -0.4)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", move_, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Strobile, __name__)
