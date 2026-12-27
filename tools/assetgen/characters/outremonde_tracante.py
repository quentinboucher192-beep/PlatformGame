"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Traçante (40x28, box 20x16), a crown of roots knotted round an
amber heart, its root tips splayed on the ground like fingers. It keeps its place, then drives its roots into the ground: one comes up
under Nova and follows her along the floor (« Racine traçante ») — further from the Seuil, faster and sooner. Drawn by the kit
om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #4a3228 14,22 7,26 4,27 [racine 1]
T2 #4a3228 17,23 13,27 [racine 2]
T2 #4a3228 23,23 27,27 [racine 3]
T2 #4a3228 26,22 33,26 36,27 [racine 4]
E #6e4b36 11,12 29,26 [noeud]
P #96704c 13,16 17,13 23,13 27,16 24,15 16,15 [écorce]
T1 #4a3228 15,20 19,18 [ride 1]
T1 #4a3228 25,20 21,18 [ride 2]
P #2f9a5c 18,13 16,7 20,10 24,6 22,13 [crête : pousses]
E #8a4a1c 17,17 23,23 [logement du coeur]
E #ffc24a 18,18 22,22 [coeur]
E #fff2b0 19,19 19,19 [point blanc]
"""

ROOTS = ("racine 1", "racine 2", "racine 3", "racine 4")
KNOT = (20.0, 20.0)


class Tracante(Bete):
    ID = "tracante"
    W, H = 40, 30
    BOX = (10, 14, 30, 30)             # x 10..30, y 14..30: pivot [20, 30]
    SHIFT = (0, 2)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pousses": [(18, 13), (15, 4), (20, 8), (25, 3), (22, 13)]}

    def rangees(self):
        F = self.f
        body = ("noeud", "écorce", "ride 1", "ride 2", "crête : pousses", "logement du coeur", "coeur", "point blanc")
        curl = lambda k: [(ROOTS, toward(KNOT, k))]  # noqa: E731
        idle = [F(), F(moves=[(body, move(0, -1))]), F(coeur=1, moves=[(body, move(0, -1))]), F(moves=curl(0.05))]
        tele = [F(moves=[(body, move(0, -2))] + curl(0.1)), F(moves=[(body, move(0, -3))] + curl(0.15), coeur=1, crete=0.5),
                F(moves=[(body, move(0, -3))] + curl(0.2), coeur=2, crete=1),
                F(dx=1, moves=[(body, move(0, -3))] + curl(0.2), coeur=2, crete=1, cols={ROOTS: "#6e4b36"})]
        # It slams down: its roots sink into the ground (they leave the frame at its foot).
        sink = [(ROOTS, where(lambda x, y: y > 24, move(0, 3)))]
        attack = [F(moves=[(body, move(0, 2))] + sink, coeur=2, crete=1), F(moves=[(body, move(0, 1))] + sink, coeur=1, crete=1),
                  F(coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, coeur="h", moves=curl(0.1)), F(dx=-1), F()]
        dead = {("noeud", "écorce"): "#4a3228", "crête : pousses": "#143d2c"}
        death = [F(coeur=1, moves=curl(0.15), add=[fente([(15, 15), (20, 19), (24, 24)])]),
                 F(coeur=-1, cut=[Moitie((20, 0), (20, 28), -10, -1, about=(20, 27)), Moitie((20, 0), (20, 28), 10, about=(20, 27))]),
                 F(coeur=-2, cols=dead, cut=[Moitie((20, 0), (20, 28), -24, -1, about=(20, 27), dy=2), Moitie((20, 0), (20, 28), 24, about=(20, 27), dy=2)]),
                 self.vide([Tm(2, "#4a3228", [(6, 27), (14, 27)], "racine"), Tm(2, "#4a3228", [(26, 27), (34, 27)], "racine"),
                            eclat("#6e4b36", (20, 27)), eclat("#96704c", (16, 27), 0.4)]),
                 self.vide([Tm(1, "#4a3228", [(8, 27), (13, 27)], "racine"), eclat("#6e4b36", (22, 27), -0.3)])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.06, 0.1, 0.14, 0.14], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Tracante, __name__)
