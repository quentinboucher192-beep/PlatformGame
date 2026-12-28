"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Libelline (36x25, box 18x8), a dragonfly of the roots,
a long ringed teal abdomen, two glassy wings, a dark head with a pale eye, a mint heart in its thorax. It draws a line
towards Nova, dives along it and climbs back (« Piqué de libelline »); further from the Seuil, faster and from further.
Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #cfe8c0 15,11 9,4 6,6 12,12 [aile arrière]
P #eafff4 20,11 24,3 27,5 22,12 [aile avant]
T3 #2fb98a 5,14 17,14 [abdomen]
T1 #1f6b45 8,13 8,15 [anneau 1]
T1 #1f6b45 11,13 11,15 [anneau 2]
T1 #1f6b45 14,13 14,15 [anneau 3]
E #2fb98a 16,11 24,17 [thorax]
E #1f6b45 23,11 29,16 [tête]
E #eafff4 26,12 27,13 [oeil]
T1 #1f6b45 28,11 31,8 [crête : antenne]
E #1f6b45 17,11 23,17 [logement du coeur]
E #7cf0a8 18,12 22,16 [coeur]
E #eafff4 19,13 19,13 [point blanc]
"""

WINGS = ("aile arrière", "aile avant")
ROOT = (19.0, 11.0)


def beat(d):
    """The two wings opened by d degrees."""
    return [("aile arrière", turn(ROOT, -d)), ("aile avant", turn(ROOT, d))]


class Libelline(Bete):
    ID = "libelline"
    W, H = 36, 25
    BOX = (9, 13, 27, 21) # x 9..27, y 13..21: pivot [18, 21]
    SHIFT = (0, 3)
    CENTER = (18, 17)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(28, 11), (30, 6)]}

    def rangees(self):
        F = self.f
        idle = [F(moves=beat(0)), F(dy=-1, moves=beat(15)), F(dy=-1, coeur=1, moves=beat(25)), F(moves=beat(8))]
        move_ = [F(tilt=6, moves=beat(-8)), F(tilt=6, dy=-1, moves=beat(20)), F(tilt=4, dy=-1, moves=beat(30)), F(tilt=6, moves=beat(5))]
        tele = [F(tilt=-6, moves=beat(10), coeur=1), F(tilt=-10, moves=beat(25), coeur=1, crete=0.5),
                F(tilt=-14, moves=beat(30), coeur=2, crete=1), F(tilt=-14, dx=-1, moves=beat(12), coeur=2, crete=1)]
        attack = [F(tilt=20, moves=beat(-15), coeur=2, crete=1), F(tilt=24, moves=beat(-20), coeur=1, crete=1),
                  F(tilt=10, moves=beat(10), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-16, coeur="h", moves=beat(-10)), F(dx=-1, tilt=-6), F()]
        death = [F(coeur=1, tilt=-12, moves=beat(-20)),
                 F(coeur=-1, dy=1, tilt=-18, moves=beat(-30), keep={WINGS: 0.6}),
                 F(coeur=-2, dy=2, tilt=-22, hide=("aile avant",), keep={"aile arrière": 0.4}),
                 self.vide([eclat("#2fb98a", (16, 20)), Px("#7cf0a8", (20, 20), "lueur")]),
                 self.vide([Px("#1f6b45", (18, 20), "lueur")])]
        return [
            clip("idle", idle, fps=14),
            clip("move", move_, fps=16),
            clip("telegraph", tele, durations=[0.14, 0.18, 0.22, 0.26]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Libelline, __name__)
