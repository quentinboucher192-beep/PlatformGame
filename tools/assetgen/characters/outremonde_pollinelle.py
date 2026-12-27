"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Pollinelle (32x32, box 14x14), a ball of golden down that floats
on four pale petals, a pink heart deep in the fluff. It drifts, then lifts a crown of pollen grains that turn round it and hurt whoever
they touch (« Couronne de pollen ») — further from the Seuil, one grain more. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #e9e2c4 16,16 7,12 5,16 9,19 [pétale 1]
P #e9e2c4 16,16 25,12 27,16 23,19 [pétale 2]
P #cfe8c0 16,16 11,23 14,26 17,22 [pétale 3]
P #cfe8c0 16,16 21,23 18,26 15,22 [pétale 4]
E #ffc24a 9,9 23,23 [duvet]
P #fff2b0 10,13 12,10 16,9 13,12 [lumière]
P #e08a2c 11,20 16,23 21,20 16,21 [ombre du duvet]
P #ffc24a 14,10 13,4 16,7 19,4 18,10 [crête : aigrette]
E #6e1f52 13,13 19,19 [logement du coeur]
E #ff7cc0 14,14 18,18 [coeur]
E #ffe0f2 15,15 15,15 [point blanc]
"""

PETALS = ("pétale 1", "pétale 2", "pétale 3", "pétale 4")
MID = (16.0, 16.0)


class Pollinelle(Bete):
    ID = "pollinelle"
    W, H = 36, 32
    BOX = (11, 10, 25, 24)             # x 11..25, y 10..24: pivot [18, 24]
    SHIFT = (2, 1)
    CENTER = (18, 17)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : aigrette": [(14, 10), (12, 2), (16, 5), (20, 2), (18, 10)]}

    def rangees(self):
        F = self.f
        flap = lambda k: [(PETALS, toward(MID, k))]  # noqa: E731
        idle = [F(), F(dy=-1, moves=flap(-0.1)), F(dy=-1, coeur=1, moves=flap(-0.15)), F(moves=flap(0.08))]
        move_ = [F(tilt=8, moves=flap(0.1)), F(tilt=8, dy=-1, moves=flap(-0.12)), F(tilt=6, dy=-1, moves=flap(-0.18)), F(tilt=8)]
        grains = lambda r, t: etincelles("#fff2b0", (16, 16), r, n=3, turn_=t)  # noqa: E731
        tele = [F(moves=flap(0.15)), F(moves=flap(0.2), coeur=1, crete=0.5, add=grains(9, 0.0)), F(moves=flap(0.25), coeur=2, crete=1, add=grains(11, 0.1)),
                F(dx=1, moves=flap(0.25), coeur=2, crete=1, add=grains(13, 0.2))]
        attack = [F(moves=flap(-0.2), coeur=2, crete=1, add=grains(14, 0.3)), F(moves=flap(-0.1), coeur=1, crete=1, add=grains(14, 0.45)),
                  F(coeur=1, crete=0.5, add=grains(14, 0.6)), F()]
        hurt = [F(dx=-2, tilt=-16, coeur="h", moves=flap(0.2)), F(dx=-1, tilt=-6), F()]
        dead = {("duvet", "crête : aigrette"): "#e08a2c", "lumière": "#ffc24a"}
        death = [F(coeur=1, moves=flap(0.2)),
                 F(coeur=-1, dy=3, tilt=-30, cols=dead, keep={"duvet": 0.7}, add=etincelles("#fff2b0", (16, 16), 10, n=8)),
                 F(coeur=-2, dy=6, tilt=-60, cols=dead, keep={("duvet",) + PETALS: 0.4}, add=etincelles("#ffc24a", (16, 18), 13, n=8, turn_=0.5)),
                 self.vide([Pm("#e9e2c4", [(10, 31), (13, 28), (15, 31)], "pétale"), eclat("#e08a2c", (20, 31))]),
                 self.vide([Px("#ffc24a", (18, 31), "pollen"), Px("#e08a2c", (13, 31), "pollen")])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Pollinelle, __name__)
