"""Outremonde, le Ciel des épaves (seigneur 3) : Le Nœud-Coulant (112x80, box 48x44), un nœud de haubans goudronnés qui a pris
vie dans la mâture d'une épave. Une grosse pelote de cordages bruns et noirs de goudron, des boucles qui en sortent, deux
poulies de bois qui lui font des yeux (la lueur verte dans leurs réas), un bout qui finit en nœud coulant, le bras dont il
fouette ; le goudron qui goutte dessous. Le cœur, un feu follet, pris au milieu de la pelote dans une cosse de laiton. Il
fouette, serre son nœud et tire Nova vers lui, l'enferme dans un filet de haubans, balaie le pont de son cordage.
Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #33261e 38,74 42,66 50,64 62,64 70,66 74,74 [pied]
E #86694c 36,36 76,74 [pelote]
T2 #5a4434 38,48 74,60 [cordage : 1]
T2 #5a4434 40,64 72,44 [cordage : 2]
T2 #33261e 44,40 56,72 [cordage : 3]
T2 #b89a72 62,38 66,72 [cordage : 4]
T1 #b89a72 40,56 70,54 [cordage : 5]
E #1e2230 60,66 66,72 [goudron]
E #1e2230 44,68 48,72 [goudron : second]
E #b88a3a 49,49 63,61 [logement du coeur]
E #5ff0d8 51,51 61,59 [coeur]
E #e4fff8 53,52 53,52 [point blanc]
E #5a4434 40,28 52,40 [poulie]
E #9ff2e0 44,32 48,36 [poulie : lueur]
E #5a4434 60,28 72,40 [poulie : seconde]
E #9ff2e0 64,32 68,36 [poulie : seconde lueur]
T2 #86694c 70,52 90,44 [bras]
E #86694c 88,36 100,48 [noeud]
EFFACE (transparent) ellipse 91,39 97,45 [noeud : boucle]
T2 #5a4434 38,50 26,60 [boucle : gauche]
T2 #5a4434 26,60 32,66 [boucle : gauche bout]
"""

BRAS = ("bras", "noeud")
EPAULE = (70, 52)
SOL = 74


def bras(deg):
    return [(BRAS, turn(EPAULE, deg))]


class NoeudCoulant(Epave):
    ID = "noeud_coulant"
    W, H = 112, 80
    BOX = (32, 30, 80, 74)          # x 32..80, y 30..74 : pivot [56, 74]
    MARKS = lis(DESSIN)
    CORPS = ("pelote", "cordage", "goudron", "logement du coeur", "coeur", "point blanc", "poulie", "bras", "noeud", "boucle")

    def rangees(self):
        def marche(k):
            s = (0, 2, 3, 2, 0, -2)[k]
            return dict(moves=[("*", scale((56, SOL), 1 + 0.01 * s, 1 - 0.015 * s))] + bras(-3 * s), dx=(0, 1, 1, 2, 2, 1)[k] - 1)

        def armer(t):
            return dict(tilt=-4 * t, moves=bras(-70 * t))

        def frapper(t):
            deg = {0.0: 10, 0.25: 20, 0.5: 20, 0.75: 10, 1.0: 2}[t]
            return dict(dx=3 if t <= 0.5 else 1, moves=bras(deg), add=[souffle((86, 60), (100, 58))] if t <= 0.5 else [])

        def armer_cordage(t):
            return dict(moves=bras(-40 * t) + [("boucle", turn((38, 50), 30 * t))])

        def cordage(t):
            return dict(moves=bras(-40 + 60 * t) + [("boucle", turn((38, 50), 30 - 30 * t))],
                        add=[souffle((80, 56), (104, 56)), Em(IRON[4], 98 + int(4 * t), 55, 101 + int(4 * t), 58, "goutte")] if t < 0.5 else [])

        def armer_noeud(t):
            return dict(moves=bras(-10 * t) + [("noeud", scale((94, 42), 1 + 0.2 * t))])

        def noeud(t):
            return dict(moves=bras(-10 + 10 * t) + [("noeud", scale((94, 42), 1.2 - 0.2 * t))],
                        add=[anneau((94, 42), 8 + 6 * t, GHOST[1])] if t < 0.75 else [])

        def armer_filet(t):
            return dict(dy=-2 * t, moves=bras(-80 * t), cols={"poulie : lueur": GHOST[0], "poulie : seconde lueur": GHOST[0]} if t >= 0.5 else {})

        def filet(t):
            return dict(moves=bras(-80 + 80 * t), add=[anneau((56, 50), 18 + 10 * t, WOOD[2]), anneau((56, 50), 24 + 10 * t, WOOD[3])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("cordage", armer_cordage, cordage, "fire"),
                                   ("noeud", armer_noeud, noeud, "fire"), ("filet", armer_filet, filet, "fire")],
                          repos=lambda k: dict(moves=bras((0, -3, -5, -3, 0, 2)[k])),
                          cri=lambda k: dict(moves=bras(-50 if 1 <= k <= 4 else 0)))


emit(NoeudCoulant, __name__)
