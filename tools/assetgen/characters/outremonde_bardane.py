"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Bardane (34x33, box 14x14), a burdock head bristling
with hooks on a short stem between two broad leaves, a purple tuft on top, a pink heart in the middle of the head. It
throws its burrs, which bounce along the ground (« Capitule rebondissant »); further from the Seuil, three. Drawn by the
kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #2f9a5c 15,29 4,29 6,25 13,26 [feuille gauche]
P #2f9a5c 15,29 26,29 24,25 17,26 [feuille droite]
T2 #4a3228 15,28 15,20 [tige]
E #6e4b36 8,8 22,22 [capitule]
E #96704c 10,10 20,20 [fond]
T1 #c49a6c 22,15 25,15 [crochet 1]
T1 #c49a6c 8,15 5,15 [crochet 2]
T1 #c49a6c 20,10 22,8 [crochet 3]
T1 #c49a6c 10,10 8,8 [crochet 4]
T1 #c49a6c 20,20 22,22 [crochet 5]
T1 #c49a6c 10,20 8,22 [crochet 6]
P #c2408c 12,9 13,4 15,7 17,4 18,9 [crête : houppe]
E #6e1f52 12,12 18,18 [logement du coeur]
E #ff7cc0 13,13 17,17 [coeur]
E #ffe0f2 14,14 14,14 [point blanc]
"""

HOOKS = tuple("crochet %d" % i for i in range(1, 7))
HEAD = ("capitule", "fond", "crête : houppe", "logement du coeur", "coeur", "point blanc") + HOOKS
NECK = (15.0, 27.0)


def nod(d):
    """The head bent by d degrees on its stem (positive: forward)."""
    return [(HEAD + ("tige",), turn(NECK, d))]


class Bardane(Bete):
    ID = "bardane"
    W, H = 34, 33
    BOX = (10, 19, 24, 33) # x 10..24, y 19..33: pivot [17, 33]
    SHIFT = (2, 3)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : houppe": [(12, 9), (12, 1), (15, 4), (18, 1), (18, 9)]}

    def rangees(self):
        F = self.f
        out = [(HOOKS, toward((15, 15), -0.2))]
        idle = [F(), F(moves=[(HEAD, move(0, 1))]), F(coeur=1), F()]
        walk = [F(moves=[("feuille gauche", turn((15, 29), -6))] + nod(4)), F(dy=-1), F(moves=[("feuille droite", turn((15, 29), 6))] + nod(-4)), F(dy=-1)]
        tele = [F(moves=nod(-6)), F(moves=nod(-10) + out, coeur=1, crete=0.5), F(moves=nod(-14) + out, coeur=2, crete=1),
                F(dy=-1, moves=nod(-14) + out, coeur=2, crete=1)]
        attack = [F(moves=nod(14), coeur=2, crete=1, hide=HOOKS[:2]), F(moves=nod(8), coeur=1, crete=1, hide=HOOKS[:2]),
                  F(moves=nod(3), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, coeur="h", moves=nod(-10)), F(dx=-1, moves=nod(-4)), F()]
        death = [F(coeur=1, moves=nod(-6) + out, add=[fente([(11, 11), (15, 15), (19, 19)])]),
                 F(coeur=-1, moves=nod(5) + [(HOOKS, toward((15, 15), -0.25))], keep={HOOKS: 0.6}),
                 F(coeur=-2, moves=nod(24), dy=2, cols={("capitule", "fond"): "#4a3228", "crête : houppe": "#6e1f52"}, hide=HOOKS),
                 self.vide([eclat("#6e4b36", (11, 29)), eclat("#2f9a5c", (19, 29), 0.4), Px("#c49a6c", (15, 29), "crochet")]),
                 self.vide([eclat("#4a3228", (15, 29), -0.3)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Bardane, __name__)
