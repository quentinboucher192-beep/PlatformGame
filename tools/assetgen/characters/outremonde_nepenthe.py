"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Népenthe (30x36, box 14x22), a green pitcher on
its stem between two leaves, a pink lip round its dark mouth, its lid raised above it, a pink heart in the urn. It never
moves: it draws Nova slowly to its mouth, which burns (« pullAura »), and slaps with its lip (« Lèvre gluante »). Drawn
by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #1f6b45 15,35 5,33 8,29 14,31 [feuille gauche]
P #1f6b45 15,35 25,33 22,29 16,31 [feuille droite]
T2 #2f9a5c 15,35 15,26 [tige]
P #2f9a5c 10,13 20,13 22,20 19,27 11,27 8,20 [urne]
T1 #6fd58a 11,16 10,23 [reflet]
E #143d2c 11,11 19,14 [bouche]
T1 #c2408c 10,13 20,13 [lèvre]
P #6fd58a 12,10 18,10 21,6 15,5 [crête : couvercle]
E #6e1f52 13,18 17,22 [logement du coeur]
E #ff7cc0 14,19 16,21 [coeur]
E #ffe0f2 15,20 15,20 [point blanc]
"""

URN = ("urne", "reflet", "bouche", "lèvre", "crête : couvercle", "logement du coeur", "coeur", "point blanc")
FOOT = (15.0, 30.0)


class Nepenthe(Bete):
    ID = "nepenthe"
    W, H = 30, 36
    BOX = (8, 14, 22, 36)  # x 8..22, y 14..36: pivot [15, 36]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : couvercle": [(12, 10), (18, 10), (19, 3), (13, 2)]}

    def rangees(self):
        F = self.f
        sway = lambda d: [(URN + ("tige",), turn(FOOT, d))]  # noqa: E731
        idle = [F(), F(moves=sway(3)), F(coeur=1, crete=0.3), F(moves=sway(-3))]
        tele = [F(coeur=1, crete=0.5), F(coeur=1, crete=1, moves=sway(-4)), F(coeur=2, crete=1, moves=sway(-8)),
                F(dx=-1, coeur=2, crete=1, moves=sway(-8))]
        attack = [F(coeur=2, crete=1, moves=sway(18)), F(coeur=1, crete=1, moves=sway(10)), F(coeur=1, crete=0.5, moves=sway(4)), F()]
        hurt = [F(dx=-2, coeur="h", moves=sway(-10)), F(dx=-1, moves=sway(-4)), F()]
        death = [F(coeur=1, add=[fente([(12, 15), (15, 20), (18, 26)])]),
                 F(coeur=-1, moves=sway(14), keep={("feuille gauche", "feuille droite"): 0.7}),
                 F(coeur=-2, moves=[(URN + ("tige",), tombe((15.0, 35.0), -20, 6))], keep={("feuille gauche", "feuille droite"): 0.4},
                   cols={"urne": "#1f6b45", "lèvre": "#6e1f52"}),
                 self.vide([eclat("#2f9a5c", (12, 35)), eclat("#1f6b45", (19, 35), 0.4), Px("#c2408c", (15, 35), "lèvre")]),
                 self.vide([eclat("#1f6b45", (15, 35), -0.3)])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=8, loop=False),
        ]


emit(Nepenthe, __name__)
