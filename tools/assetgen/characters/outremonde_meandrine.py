"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Méandrine (32x27, box 14x10), a fern crosier rolled
on itself that drifts under the vault, two pale leaflets as fins, a point on top, a mint heart in the heart of its curl. Its
seeds weave up and down in flight (« Graine ondoyante »); further from the Seuil, two that weave wider. Drawn by the kit
om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #b9f5a8 9,14 3,11 4,17 [foliole 1]
P #b9f5a8 21,14 27,11 26,17 [foliole 2]
T1 #2f9a5c 15,21 12,23 [queue]
E #2f9a5c 8,8 22,22 [crosse]
E #6fd58a 10,9 21,20 [tour 1]
E #2f9a5c 11,11 19,19 [tour 2]
P #6fd58a 14,8 15,3 17,8 [crête : pointe]
E #1f6b45 12,12 18,18 [logement du coeur]
E #7cf0a8 13,13 17,17 [coeur]
E #eafff4 14,14 14,14 [point blanc]
"""

FINS = ("foliole 1", "foliole 2")
C = (15.0, 15.0)


def flap(d):
    """The two leaflets opened by d degrees."""
    return [("foliole 1", turn((9, 14), -d)), ("foliole 2", turn((21, 14), d))]


class Meandrine(Bete):
    ID = "meandrine"
    W, H = 32, 27
    BOX = (9, 14, 23, 24) # x 9..23, y 14..24: pivot [16, 24]
    SHIFT = (1, 3)
    CENTER = (16, 18)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pointe": [(14, 8), (15, 1), (17, 8)]}

    def rangees(self):
        F = self.f
        idle = [F(moves=flap(0)), F(tilt=8, dy=-1, moves=flap(15)), F(tilt=14, dy=-1, coeur=1, moves=flap(25)), F(tilt=6, moves=flap(10))]
        move_ = [F(tilt=12, moves=flap(-10)), F(tilt=16, dy=-1, moves=flap(20)), F(tilt=20, dy=-1, moves=flap(30)), F(tilt=14, moves=flap(5))]
        tele = [F(tilt=-8, moves=flap(10), coeur=1), F(tilt=-14, moves=flap(25), coeur=1, crete=0.5),
                F(tilt=-20, dy=-1, moves=flap(30), coeur=2, crete=1), F(tilt=-20, dy=-1, dx=-1, moves=flap(12), coeur=2, crete=1)]
        attack = [F(tilt=16, moves=flap(-15), coeur=2, crete=1), F(tilt=8, moves=flap(-5), coeur=1, crete=1),
                  F(moves=flap(15), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-1, tilt=-24, coeur="h", moves=flap(-10)), F(tilt=-10), F()]
        death = [F(coeur=1, tilt=-20, moves=flap(-20)),
                 F(coeur=-1, dy=2, tilt=-60, moves=flap(-30), keep={FINS: 0.5}),
                 F(coeur=-2, dy=4, tilt=-110, hide=FINS, keep={("crosse", "tour 1", "tour 2"): 0.6}),
                 self.vide([eclat("#2f9a5c", (13, 22)), Px("#7cf0a8", (17, 22), "lueur")]),
                 self.vide([Px("#1f6b45", (15, 22), "lueur")])]
        return [
            clip("idle", idle, fps=8),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Meandrine, __name__)
