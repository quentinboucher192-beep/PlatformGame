"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Belladone (28x26, box 12x12), a glossy black
berry with a green star of a calyx on top, set on two dark leaves, a pink heart in the berry. Until Nova comes near it
looks like a life orb (« disguise », drawn by the engine with the orb's own sheet); then it rises on its leaves
(« reveal ») and bites (« Morsure de belladone »). Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #1f6b45 14,25 4,25 6,21 12,22 [feuille gauche]
P #1f6b45 14,25 24,25 22,21 16,22 [feuille droite]
E #2b1d1a 9,13 19,23 [baie]
E #6e1f52 11,14 13,16 [reflet]
P #2f9a5c 11,13 12,10 14,12 16,10 17,13 [crête : calice]
E #6e1f52 12,16 16,20 [logement du coeur]
E #ff7cc0 13,17 15,19 [coeur]
E #ffe0f2 14,18 14,18 [point blanc]
"""

BERRY = ("baie", "reflet", "crête : calice", "logement du coeur", "coeur", "point blanc")
LEAVES = ("feuille gauche", "feuille droite")


def up(k):
    """The berry raised by k pixels on its leaves, the leaves lifted under it."""
    return [(BERRY, move(0, -k)), ("feuille gauche", turn((14, 25), k * 4)), ("feuille droite", turn((14, 25), -k * 4))]


class Belladone(Bete):
    ID = "belladone"
    W, H = 28, 26
    BOX = (8, 14, 20, 26)  # x 8..20, y 14..26: pivot [14, 26]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : calice": [(11, 13), (11, 7), (14, 10), (17, 7), (17, 13)]}

    def rangees(self):
        F = self.f
        reveal = [F(hide=LEAVES, moves=[(BERRY, move(0, 2))]), F(moves=up(0)), F(moves=up(2), coeur=1, crete=0.5),
                  F(moves=up(3), coeur=2, crete=1), F(moves=up(2), coeur=1)]
        idle = [F(moves=up(2)), F(moves=up(3)), F(moves=up(3), coeur=1), F(moves=up(2))]
        walk = [F(moves=up(2) + [(BERRY, move(1, 0))]), F(moves=up(3)), F(moves=up(2) + [(BERRY, move(-1, 0))]), F(moves=up(3))]
        tele = [F(moves=up(1), coeur=1), F(moves=up(1), coeur=1, crete=0.5), F(moves=up(0), coeur=2, crete=1),
                F(dx=-1, moves=up(0), coeur=2, crete=1)]
        attack = [F(moves=up(4) + [(BERRY, turn((14, 22), 20))], coeur=2, crete=1), F(moves=up(3) + [(BERRY, turn((14, 22), 10))], coeur=1, crete=1),
                  F(moves=up(2), coeur=1, crete=0.5), F(moves=up(2))]
        hurt = [F(dx=-2, coeur="h", moves=up(1) + [(BERRY, turn((14, 22), -12))]), F(dx=-1, moves=up(2)), F(moves=up(2))]
        death = [F(coeur=1, moves=up(2), add=[fente([(11, 13), (14, 18), (17, 22)])]),
                 F(coeur=-1, moves=up(1), keep={LEAVES: 0.7}),
                 F(coeur=-2, moves=[(BERRY, move(0, 2))], keep={LEAVES: 0.4}, cols={"baie": "#4a3228"}),
                 self.vide([eclat("#2b1d1a", (11, 25)), eclat("#1f6b45", (18, 25), 0.4), Px("#6e1f52", (14, 25), "jus")]),
                 self.vide([eclat("#1f6b45", (14, 25), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("reveal", reveal, durations=[0.1, 0.1, 0.12, 0.14, 0.12]),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Belladone, __name__)
