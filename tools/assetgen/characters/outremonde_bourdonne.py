"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Bourdonne (34x28, box 14x12), a round bumblebee
dusted with pollen, two dark bands, small pale wings, a dark head, a pink heart in its belly. It throws a ball of pollen
that follows Nova (« Pelote de pollen »); further from the Seuil, three. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #eafff4 13,11 8,4 5,7 10,12 [aile gauche]
P #eafff4 17,11 22,4 25,7 20,12 [aile droite]
E #e08a2c 7,10 23,24 [corps]
T2 #4a3228 9,14 21,14 [bande 1]
T2 #4a3228 8,20 22,20 [bande 2]
E #ffc24a 9,11 13,13 [poudre]
E #2b1d1a 20,14 25,19 [tête]
E #eafff4 22,15 23,16 [oeil]
T1 #2b1d1a 23,14 26,10 [crête : antenne]
E #6e1f52 11,15 17,21 [logement du coeur]
E #ff7cc0 12,16 16,20 [coeur]
E #ffe0f2 13,17 13,17 [point blanc]
"""

WINGS = ("aile gauche", "aile droite")
ROOT = (15.0, 11.0)


def beat(d):
    """The two wings opened by d degrees."""
    return [("aile gauche", turn(ROOT, -d)), ("aile droite", turn(ROOT, d))]


class Bourdonne(Bete):
    ID = "bourdonne"
    W, H = 34, 28
    BOX = (10, 14, 24, 26) # x 10..24, y 14..26: pivot [17, 26]
    SHIFT = (2, 2)
    CENTER = (17, 19)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(23, 14), (25, 8)]}

    def rangees(self):
        F = self.f
        idle = [F(moves=beat(0)), F(dy=-1, moves=beat(25)), F(dy=-1, coeur=1, moves=beat(35)), F(moves=beat(10))]
        move_ = [F(tilt=6, moves=beat(-10)), F(tilt=6, dy=-1, moves=beat(25)), F(tilt=4, dy=-1, moves=beat(35)), F(tilt=6, moves=beat(5))]
        tele = [F(moves=beat(10), coeur=1), F(moves=beat(25), coeur=1, crete=0.5, cols={"poudre": "#fff2b0"}),
                F(dy=-1, moves=beat(35), coeur=2, crete=1, cols={"poudre": "#fff2b0"}),
                F(dy=-1, dx=-1, moves=beat(15), coeur=2, crete=1, cols={"poudre": "#fff2b0"})]
        attack = [F(tilt=-10, moves=beat(30), coeur=2, crete=1, hide=("poudre",)), F(tilt=-5, moves=beat(10), coeur=1, crete=1, hide=("poudre",)),
                  F(moves=beat(20), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-16, coeur="h", moves=beat(-10)), F(dx=-1, tilt=-6), F()]
        death = [F(coeur=1, tilt=-16, moves=beat(-20)),
                 F(coeur=-1, dy=2, tilt=-40, moves=beat(-30), keep={WINGS: 0.6}),
                 F(coeur=-2, dy=3, tilt=-80, hide=("aile droite",), keep={"aile gauche": 0.4}),
                 self.vide([eclat("#e08a2c", (13, 24)), eclat("#4a3228", (18, 24), 0.4), Px("#ffc24a", (10, 24), "poudre")]),
                 self.vide([Px("#4a3228", (14, 24), "poudre")])]
        return [
            clip("idle", idle, fps=14),
            clip("move", move_, fps=16),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Bourdonne, __name__)
