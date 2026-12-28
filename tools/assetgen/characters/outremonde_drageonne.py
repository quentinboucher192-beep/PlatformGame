"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Drageonne (28x30, box 12x16), a young shoot
pushed up from a root, out of a mound of earth, two small leaves at its tip, a mint heart in its stem. It sinks into the
ground (« teleport_out ») and comes out again near Nova (« teleport_in », « powers.teleport »), then strikes with its
stem (« Coup de rejet »). Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #6e4b36 6,29 9,25 14,24 19,25 22,29 [butte]
T1 #4a3228 9,27 19,27 [terre]
P #96704c 12,26 13,14 15,14 16,26 [rejet]
T1 #c49a6c 13,17 13,24 [écorce]
P #6fd58a 14,14 10,9 13,10 14,13 [crête : feuille gauche]
P #6fd58a 14,14 18,8 19,11 15,13 [crête : feuille droite]
E #1f6b45 12,17 16,21 [logement du coeur]
E #7cf0a8 13,18 15,20 [coeur]
E #eafff4 14,19 14,19 [point blanc]
"""

SHOOT = ("rejet", "écorce", "crête : feuille gauche", "crête : feuille droite", "logement du coeur", "coeur", "point blanc")
FOOT = (14.0, 26.0)
GROUND = Moitie((0, 26), (28, 26))  # what lies above the mound's foot (a line drawn rightwards: its upper part)


class Drageonne(Bete):
    ID = "drageonne"
    W, H = 28, 30
    BOX = (8, 14, 20, 30)  # x 8..20, y 14..30: pivot [14, 30]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : feuille gauche": [(14, 14), (11, 6), (13, 8), (14, 13)],
             "crête : feuille droite": [(14, 14), (17, 5), (18, 8), (15, 13)]}

    def sunk(self, k, **kw):
        """The shoot gone down k pixels into its mound: only what is still above the ground is drawn."""
        return over(self.f(hide=SHOOT, **kw), self.f(moves=[(SHOOT, move(0, k))], hide=("butte", "terre"), cut=GROUND, **kw))

    def rangees(self):
        F = self.f
        sway = lambda d: [(SHOOT, turn(FOOT, d))]  # noqa: E731
        idle = [F(), F(moves=sway(4)), F(coeur=1), F(moves=sway(-4))]
        walk = [F(moves=sway(6)), F(dy=-1), F(moves=sway(-6)), F(dy=-1)]
        out = [self.sunk(0, coeur=1), self.sunk(4, coeur=1), self.sunk(8), self.sunk(14), F(hide=SHOOT)]
        in_ = [F(hide=SHOOT, dx=1), self.sunk(12), self.sunk(6, coeur=1), self.sunk(2, coeur=2, crete=1), F(coeur=1, crete=0.5)]
        tele = [F(coeur=1, moves=sway(-6)), F(coeur=1, crete=0.5, moves=sway(-12)), F(coeur=2, crete=1, moves=sway(-16)),
                F(dx=-1, coeur=2, crete=1, moves=sway(-16))]
        attack = [F(coeur=2, crete=1, moves=sway(24)), F(coeur=1, crete=1, moves=sway(14)), F(coeur=1, moves=sway(6)), F()]
        hurt = [F(dx=-2, coeur="h", moves=sway(-12)), F(dx=-1, moves=sway(-4)), F()]
        death = [F(coeur=1, add=[fente([(14, 15), (14, 25)])]),
                 F(coeur=-1, moves=[(SHOOT, tombe(FOOT, 15))]),
                 self.sunk(6, coeur=-2, keep={("crête : feuille gauche", "crête : feuille droite"): 0.4}),
                 F(hide=SHOOT, add=[eclat("#96704c", (19, 23))]),
                 F(hide=SHOOT)]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8),
            clip("teleport_out", out, durations=[0.06, 0.06, 0.06, 0.08, 0.1], loop=False),
            clip("teleport_in", in_, durations=[0.06, 0.06, 0.06, 0.08, 0.1], loop=False),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Drageonne, __name__)
