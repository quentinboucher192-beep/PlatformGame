"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Lucelle (28x24, box 12x10), a firefly of the deep roots: a dark
body, two pale wings that blur when it flies, and its lantern, the amber heart, at the end of its belly. It hovers, then aims and spits
one glowing grain of pollen at Nova (« Grain de lueur ») — further from the Seuil, three in a fan. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #cfe8c0 12,10 6,4 4,7 9,12 [aile gauche]
P #cfe8c0 14,10 20,4 22,7 17,12 [aile droite]
E #2b1d1a 10,9 18,15 [corps]
E #4a3228 16,8 20,12 [tête]
T1 #4a3228 19,9 22,6 [crête : antenne]
P #e08a2c 6,12 10,11 11,16 7,16 [abdomen]
E #8a4a1c 5,11 11,17 [logement du coeur]
E #ffc24a 6,12 10,16 [coeur]
E #fff2b0 7,13 8,14 [point blanc]
"""

WINGS = ("aile gauche", "aile droite")
ROOT = (13.0, 10.0)


class Lucelle(Bete):
    ID = "lucelle"
    W, H = 28, 24
    BOX = (8, 11, 20, 21)              # x 8..20, y 11..21: pivot [14, 21]
    SHIFT = (1, 3)
    CENTER = (14, 16)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(19, 9), (21, 4)]}

    def rangees(self):
        F = self.f
        beat = lambda d: [("aile gauche", turn(ROOT, -d)), ("aile droite", turn(ROOT, d))]  # noqa: E731
        idle = [F(moves=beat(0)), F(dy=-1, moves=beat(20)), F(dy=-1, coeur=1, moves=beat(30)), F(moves=beat(10))]
        move_ = [F(tilt=8, moves=beat(-10)), F(tilt=8, dy=-1, moves=beat(25)), F(tilt=6, dy=-1, moves=beat(35)), F(tilt=8, moves=beat(5))]
        tele = [F(moves=beat(10), coeur=1), F(moves=beat(25), coeur=1, crete=0.5), F(dy=-1, moves=beat(35), coeur=2, crete=1),
                F(dy=-1, dx=1, moves=beat(15), coeur=2, crete=1)]
        attack = [F(tilt=-12, moves=beat(30), coeur=2, crete=1), F(tilt=-6, moves=beat(10), coeur=1, crete=1), F(moves=beat(20), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-20, coeur="h", moves=beat(-10)), F(dx=-1, tilt=-8), F()]
        death = [F(coeur=1, tilt=-20, moves=beat(-20)),
                 F(coeur=-1, dy=3, tilt=-60, moves=beat(-30), keep={WINGS: 0.6}),
                 F(coeur=-2, dy=6, tilt=-110, hide=("aile gauche",), keep={"aile droite": 0.4}),
                 self.vide([eclat("#2b1d1a", (13, 22)), Px("#e08a2c", (10, 22), "lueur")]),
                 self.vide([Px("#8a4a1c", (11, 22), "lueur")])]
        return [
            clip("idle", idle, fps=12),
            clip("move", move_, fps=14),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Lucelle, __name__)
