"""Outremonde, les Racines suspendues (2.225, la troisième vague): the Chardonne (40x40, box 14x30), a thistle that walks on its roots:
two spiny leaves along its stem, a green bulb bristling with pale spines under a tuft of pink florets, an amber heart in the bulb. It
keeps its distance and shoots one spine, straight and fast (« Épine de chardon ») — further from the Seuil, a fan of three. Drawn by the
kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 18,35 15,39 [racine gauche]
T1 #4a3228 22,35 25,39 [racine droite]
T2 #1f6b45 20,36 20,18 [tige]
P #2f9a5c 20,30 12,24 9,27 13,27 11,31 16,30 [feuille gauche]
P #2f9a5c 20,26 28,20 31,23 27,23 29,27 24,26 [feuille droite]
P #e9e2c4 9,27 7,26 9,25 [épine de feuille 1]
P #e9e2c4 31,23 33,22 31,21 [épine de feuille 2]
E #2f9a5c 14,12 26,21 [bulbe]
P #e9e2c4 14,16 11,15 14,14 [épine 1]
P #e9e2c4 26,16 29,15 26,14 [épine 2]
P #e9e2c4 16,20 14,22 17,21 [épine 3]
P #e9e2c4 24,20 26,22 23,21 [épine 4]
P #ff7cc0 14,12 15,5 18,8 20,3 22,8 25,5 26,12 [crête : fleurons]
T1 #c2408c 17,11 17,7 [fleuron sombre 1]
T1 #c2408c 23,11 23,7 [fleuron sombre 2]
E #1f6b45 16,13 24,20 [logement du coeur]
E #ffc24a 17,14 23,19 [coeur]
E #fff2b0 18,15 19,16 [point blanc]
"""

ROOTS = ("racine gauche", "racine droite")
LEAVES = ("feuille gauche", "feuille droite", "épine de feuille 1", "épine de feuille 2")
SPINES = ("épine 1", "épine 2", "épine 3", "épine 4")
HEAD = ("bulbe",) + SPINES + ("crête : fleurons", "fleuron sombre 1", "fleuron sombre 2", "logement du coeur", "coeur", "point blanc")
BULB = (20.0, 16.0)


class Chardonne(Bete):
    ID = "chardonne"
    W, H = 44, 40
    BOX = (17, 10, 31, 40)             # x 17..31, y 10..40: pivot [24, 40]
    SHIFT = (4, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : fleurons": [(14, 12), (14, 3), (18, 6), (20, 1), (22, 6), (26, 3), (26, 12)]}

    def rangees(self):
        F = self.f
        nod = lambda d: [(HEAD, turn((20, 36), d)), ("tige", where(lambda x, y: y < 26, turn((20, 36), d)))]  # noqa: E731
        idle = [F(), F(moves=nod(2)), F(coeur=1, moves=nod(3)), F(moves=nod(1)), F(moves=[(LEAVES[:2], move(0, -1))])]
        step = lambda a, b: [(ROOTS[0], move(a, -abs(a))), (ROOTS[1], move(b, -abs(b)))]  # noqa: E731
        walk = [F(moves=step(-2, 0) + nod(3)), F(dy=-1, moves=step(0, 0) + nod(1)), F(moves=step(0, 2) + nod(-2)), F(dy=-1, moves=nod(-1))]
        bristle = [(SPINES, toward(BULB, -0.35))]
        tele = [F(moves=nod(-4)), F(moves=nod(-6) + bristle, coeur=1, crete=0.5), F(moves=nod(-8) + bristle, coeur=2, crete=1),
                F(dx=-1, moves=nod(-8) + bristle, coeur=2, crete=1, cols={SPINES: "#fff2b0"})]
        attack = [F(moves=nod(8) + bristle, hide=SPINES[1:2], coeur=2, crete=1), F(moves=nod(5), hide=SPINES[1:2], coeur=1, crete=1),
                  F(moves=nod(2), coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-10, coeur="h", moves=nod(-6)), F(dx=-1, moves=nod(-2)), F()]
        dead = {"crête : fleurons": "#6e1f52", ("bulbe",) + LEAVES[:2]: "#143d2c"}
        fall = lambda d, dy=0: [("*", tombe((20, 39), d, dy))]  # noqa: E731
        death = [F(coeur=1, moves=nod(-6), add=[fente([(18, 14), (21, 17), (19, 20)])]),
                 F(coeur=-1, moves=fall(-25)),
                 F(coeur=-2, cols=dead, moves=fall(-55, 2), keep={"crête : fleurons": 0.6}),
                 F(coeur=-2, cols=dead, moves=fall(-80, 3), hide=SPINES + ("crête : fleurons",)),
                 self.vide([Tm(2, "#1f6b45", [(4, 38), (19, 38)], "tige"), eclat("#2f9a5c", (8, 39)), Pm("#6e1f52", [(4, 38), (6, 36), (7, 38)], "fleuron")]),
                 self.vide([eclat("#1f6b45", (11, 39), 0.3), eclat("#6e1f52", (5, 39), -0.4)])]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Chardonne, __name__)
