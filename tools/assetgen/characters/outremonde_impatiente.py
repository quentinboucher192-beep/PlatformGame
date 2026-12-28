"""Outremonde, les Racines suspendues (2.231, la cinquième vague): the Impatiente (28x28, box 12x14), a striped green
seed pod standing on two short roots, a pink heart in its middle, a pointed tip on top. Lit as soon as it sees Nova, it
bursts three seconds later (« fuse »; the engine shows the count); it hits with its pod (« Coup de cosse »). Drawn by
the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 12,27 11,23 [patte gauche]
T1 #4a3228 16,27 17,23 [patte droite]
P #2f9a5c 14,9 18,13 18,20 14,24 10,20 10,13 [cosse]
T1 #6fd58a 12,13 12,20 [côte gauche]
T1 #1f6b45 16,13 16,20 [côte droite]
P #6fd58a 13,9 14,4 15,9 [crête : pointe]
E #6e1f52 12,15 16,19 [logement du coeur]
E #ff7cc0 13,16 15,18 [coeur]
E #ffe0f2 14,17 14,17 [point blanc]
"""

POD = ("cosse", "côte gauche", "côte droite", "crête : pointe", "logement du coeur", "coeur", "point blanc")
FOOT = (14.0, 24.0)


def swell(k):
    """The pod swollen by k (0 at rest): wider at the middle, before it bursts."""
    return [(POD, scale((14.0, 17.0), 1.0 + k, 1.0 + k / 4))]


class Impatiente(Bete):
    ID = "impatiente"
    W, H = 28, 28
    BOX = (8, 14, 20, 28)  # x 8..20, y 14..28: pivot [14, 28]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pointe": [(13, 9), (14, 3), (15, 9)]}

    def rangees(self):
        F = self.f
        sway = lambda d: [(POD, turn(FOOT, d))]  # noqa: E731
        idle = [F(), F(moves=sway(3)), F(coeur=1), F(moves=sway(-3))]
        walk = [F(moves=sway(6) + [("patte gauche", move(-1, 0))]), F(dy=-1), F(moves=sway(-6) + [("patte droite", move(1, 0))]), F(dy=-1)]
        tele = [F(moves=swell(0.05), coeur=1), F(moves=swell(0.1), coeur=1, crete=0.5), F(moves=swell(0.15), coeur=2, crete=1),
                F(dx=1, moves=swell(0.15), coeur=2, crete=1)]
        attack = [F(moves=sway(18), coeur=2, crete=1), F(moves=sway(10), coeur=1, crete=1), F(moves=sway(4), coeur=1), F()]
        hurt = [F(dx=-2, coeur="h", moves=sway(-10)), F(dx=-1, moves=sway(-4)), F()]
        split = lambda d, k=0: [Moitie((14, 0), (14, 28), -d, -1, about=FOOT, dy=k), Moitie((14, 0), (14, 28), d, about=FOOT, dy=k)]  # noqa: E731
        death = [F(coeur=1, moves=swell(0.15), add=[fente([(14, 10), (14, 23)])]),
                 F(coeur=-1, cut=split(12)),
                 F(coeur=-2, cut=split(26, 1), add=[miettes("#c49a6c", [(8, 22), (21, 21), (6, 25), (23, 25)])]),
                 self.vide([eclat("#2f9a5c", (10, 26)), eclat("#1f6b45", (18, 26), 0.4), Px("#c49a6c", (14, 26), "graine")]),
                 self.vide([eclat("#1f6b45", (14, 26), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=10, loop=False),
        ]


emit(Impatiente, __name__)
