"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Guêpine (32x26, box 14x10), a wasp of the roots,
its abdomen banded amber and dark, an amber sting, pale wings, a dark thorax with a pink heart, two antennae. It dives
on Nova (« Dard de guêpine »); hurt down to half, it flies into a rage, faster and more often on her (« enrage »: its
clip « rage »). Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #eafff4 16,12 12,5 9,7 13,12 [aile gauche]
P #eafff4 17,12 21,5 24,7 20,12 [aile droite]
E #ffc24a 6,13 15,20 [abdomen]
T1 #2b1d1a 9,13 9,20 [bande 1]
T1 #2b1d1a 12,13 12,20 [bande 2]
P #e08a2c 6,16 3,17 6,18 [dard]
E #4a3228 14,12 21,19 [thorax]
E #2b1d1a 20,11 25,16 [tête]
E #eafff4 23,12 24,13 [oeil]
T1 #2b1d1a 24,11 27,8 [crête : antenne]
E #6e1f52 15,13 19,17 [logement du coeur]
E #ff7cc0 16,14 18,16 [coeur]
E #ffe0f2 17,15 17,15 [point blanc]
"""

WINGS = ("aile gauche", "aile droite")
ROOT = (16.0, 12.0)


def beat(d):
    """The two wings opened by d degrees."""
    return [("aile gauche", turn(ROOT, -d)), ("aile droite", turn(ROOT, d))]


class Guepine(Bete):
    ID = "guepine"
    W, H = 32, 26
    BOX = (9, 12, 23, 22)  # x 9..23, y 12..22: pivot [16, 22]
    CENTER = (16, 16)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(24, 11), (26, 6)]}

    def rangees(self):
        F = self.f
        red = {"abdomen": "#e08a2c", "dard": "#8a4a1c"}
        idle = [F(moves=beat(0)), F(dy=-1, moves=beat(25)), F(dy=-1, coeur=1, moves=beat(35)), F(moves=beat(10))]
        move_ = [F(tilt=6, moves=beat(-10)), F(tilt=6, dy=-1, moves=beat(25)), F(tilt=4, dy=-1, moves=beat(35)), F(tilt=6, moves=beat(5))]
        rage = [F(coeur=2, crete=1, cols=red, moves=beat(-10)), F(dy=-1, coeur=2, crete=1, cols=red, moves=beat(35)),
                F(dy=-1, dx=1, coeur=1, crete=1, cols=red, moves=beat(20)), F(coeur=2, crete=1, cols=red, moves=beat(40))]
        tele = [F(moves=beat(10), coeur=1), F(moves=beat(25), coeur=1, crete=0.5, tilt=-6),
                F(dy=-1, moves=beat(35), coeur=2, crete=1, tilt=-10), F(dy=-1, dx=-1, moves=beat(15), coeur=2, crete=1, tilt=-10)]
        attack = [F(tilt=20, moves=beat(30), coeur=2, crete=1), F(tilt=12, moves=beat(10), coeur=1, crete=1),
                  F(tilt=4, moves=beat(20), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-16, coeur="h", moves=beat(-10)), F(dx=-1, tilt=-6), F()]
        death = [F(coeur=1, tilt=-16, moves=beat(-20)),
                 F(coeur=-1, dy=2, tilt=-40, moves=beat(-30), keep={WINGS: 0.6}),
                 F(coeur=-2, dy=3, tilt=-80, hide=("aile droite",), keep={"aile gauche": 0.4}),
                 self.vide([eclat("#ffc24a", (13, 24)), eclat("#4a3228", (18, 24), 0.4), Px("#e08a2c", (10, 24), "dard")]),
                 self.vide([Px("#4a3228", (14, 24), "aile")])]
        return [
            clip("idle", idle, fps=14),
            clip("move", move_, fps=16),
            clip("rage", rage, fps=20, loop=True),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Guepine, __name__)
