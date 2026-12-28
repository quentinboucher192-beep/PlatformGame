"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Résinelle (34x28, box 14x14), a knot of pine wood
stuck in the moss, its growth rings showing, a short spout on its side with a bead of resin, a curl of shaving on top, an
amber heart under the rings. It never moves, but spits a jet of burning resin straight ahead (« Jet de résine », from its
spout: origin [8, -8]); further from the Seuil, longer and sweeping. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #2f9a5c 6,27 9,25 23,25 26,27 [mousse]
E #6e4b36 8,13 24,27 [noeud]
E #96704c 10,15 16,20 [cerne 1]
E #4a3228 11,16 15,19 [cerne 2]
P #4a3228 22,18 27,19 27,22 22,23 [bec]
E #ffc24a 25,19 28,22 [goutte]
P #c49a6c 14,13 15,8 17,10 18,13 [crête : copeau]
E #8a4a1c 15,19 21,25 [logement du coeur]
E #ffc24a 16,20 20,24 [coeur]
E #fff2b0 17,21 17,21 [point blanc]
"""

KNOT = ("noeud", "cerne 1", "cerne 2", "bec", "goutte", "crête : copeau", "logement du coeur", "coeur", "point blanc")
FOOT = (16.0, 26.0)
HOT = {"goutte": "#fff2b0"}


def sq(k):
    """The knot squashed by the share k (negative: stretched), in its moss."""
    return [(KNOT, scale(FOOT, 1 + k, 1 - k))]


class Resinelle(Bete):
    ID = "resinelle"
    W, H = 34, 28
    BOX = (10, 14, 24, 28) # x 10..24, y 14..28: pivot [17, 28]
    SHIFT = (1, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : copeau": [(14, 13), (14, 5), (17, 7), (18, 13)]}

    def rangees(self):
        F = self.f
        idle = [F(), F(moves=sq(0.02)), F(coeur=1), F(moves=[("goutte", move(0, 1))])]
        tele = [F(moves=sq(0.05)), F(moves=sq(0.08), coeur=1, crete=0.5, cols=HOT), F(moves=sq(0.1), coeur=2, crete=1, cols=HOT),
                F(dx=-1, moves=sq(0.1), coeur=2, crete=1, cols=HOT)]
        attack = [F(moves=sq(-0.06), coeur=2, crete=1, hide=("goutte",)), F(coeur=1, crete=1, hide=("goutte",)),
                  F(coeur=1, crete=0.5, hide=("goutte",)), F()]
        hurt = [F(dx=-2, coeur="h", moves=sq(0.08)), F(dx=-1, moves=sq(0.03)), F()]
        moss = lambda y: Pm("#2f9a5c", [(6, 27), (9, y), (23, y), (26, 27)], "mousse")  # noqa: E731
        death = [F(coeur=1, add=[fente([(12, 14), (16, 19), (20, 15)])]),
                 F(coeur=-1, cols={"noeud": "#4a3228"}, moves=sq(0.15), hide=("goutte",)),
                 F(coeur=-2, cols={("noeud", "bec"): "#2b1d1a"}, moves=sq(0.3), keep={KNOT: 0.6}, hide=("goutte",)),
                 self.vide([moss(25), eclat("#6e4b36", (12, 26)), eclat("#4a3228", (20, 26), 0.4)]),
                 self.vide([moss(26), eclat("#6e4b36", (16, 26), -0.3)])]
        return [
            clip("idle", idle, fps=4),
            clip("telegraph", tele, durations=[0.12, 0.16, 0.2, 0.22]),
            clip("attack", attack, durations=[0.08, 0.14, 0.14, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Resinelle, __name__)
