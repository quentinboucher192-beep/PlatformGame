"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Crosselle (48x40, box 16x28), a young fern on its stump:
four fronds along a dark stem, its crosier still rolled at the top, an amber heart in the stump. It keeps its place, then
unrolls its crosier like a whip at arm's length (« Crosse dépliée ») — further from the Seuil, further still. Drawn by the kit
om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #4a3228 18,39 20,33 28,33 30,39 [souche]
T2 #1f6b45 24,34 24,16 [tige]
P #2f9a5c 24,30 16,26 13,28 18,31 [fronde 1]
P #2f9a5c 24,30 32,26 35,28 30,31 [fronde 2]
P #6fd58a 24,24 17,20 15,22 19,25 [fronde 3]
P #6fd58a 24,24 31,20 33,22 29,25 [fronde 4]
T2 #6fd58a 24,16 25,11 29,9 32,11 31,14 28,14 [crosse]
P #b9f5a8 28,14 27,11 29,10 30,12 [crête : bourgeon]
E #8a4a1c 21,33 27,38 [logement du coeur]
E #ffc24a 22,34 26,37 [coeur]
E #fff2b0 23,35 23,35 [point blanc]
"""

FRONDS = ("fronde 1", "fronde 2", "fronde 3", "fronde 4")
CROOK = ("crosse", "crête : bourgeon")
TOP = (24.0, 16.0)


class Crosselle(Bete):
    ID = "crosselle"
    W, H = 52, 40
    BOX = (20, 12, 36, 40)             # x 20..36, y 12..40: pivot [28, 40]
    SHIFT = (4, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : bourgeon": [(28, 14), (27, 9), (30, 8), (30, 12)]}

    def rangees(self):
        F = self.f
        sway = lambda d: [("tige", turn((24, 34), d)), (FRONDS + CROOK, turn((24, 34), d))]  # noqa: E731
        idle = [F(), F(moves=sway(3)), F(coeur=1, moves=sway(4)), F(moves=sway(1)), F(moves=[(FRONDS[2:], move(0, -1))])]
        # Its crosier drawn back, then thrown open at arm's length: it unrolls (scaled out) toward where it faces.
        back = [(CROOK, turn(TOP, -40))]
        tele = [F(moves=sway(-3) + back), F(moves=sway(-5) + back, coeur=1, crete=0.5),
                F(moves=sway(-6) + [(CROOK, turn(TOP, -60))], coeur=2, crete=1),
                F(dx=-1, moves=sway(-6) + [(CROOK, turn(TOP, -66))], coeur=2, crete=1, cols={CROOK: "#b9f5a8"})]
        out = lambda k: [(CROOK, chain(scale(TOP, k, 1.0), turn(TOP, 25)))]  # noqa: E731
        attack = [F(moves=sway(6) + out(1.8), coeur=2, crete=1), F(moves=sway(8) + out(2.4), coeur=1, crete=1),
                  F(moves=sway(4) + out(1.4), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, coeur="h", moves=sway(-10)), F(dx=-1, moves=sway(-4)), F()]
        dead = {FRONDS: "#143d2c", CROOK: "#1f6b45"}
        death = [F(coeur=1, moves=sway(-6)),
                 F(coeur=-1, moves=sway(-20), keep={FRONDS: 0.6}),
                 F(coeur=-2, cols=dead, moves=sway(-50), hide=FRONDS[2:]),
                 F(coeur=-2, cols=dead, moves=sway(-80), hide=FRONDS),
                 self.vide([Tm(2, "#1f6b45", [(14, 39), (24, 39)], "tige"), eclat("#4a3228", (24, 39)),
                            Pm("#143d2c", [(28, 39), (31, 36), (33, 39)], "fronde")]),
                 self.vide([eclat("#4a3228", (22, 39), -0.3), eclat("#1f6b45", (27, 39), 0.4)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", idle[:4], fps=6),
            clip("telegraph", tele, durations=[0.16, 0.18, 0.18, 0.2]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Crosselle, __name__)
