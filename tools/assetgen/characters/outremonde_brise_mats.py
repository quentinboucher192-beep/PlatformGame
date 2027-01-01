"""Outremonde, le Ciel des épaves (seigneur 5) : Le Brise-Mâts (128x96, box 52x60), le géant de la tempête qui a brisé la
flotte. Un corps trapu de nuée d'orage gris sombre, des éclats de bordages plantés dans ses épaules, deux yeux de lueur
blanche sous un front bas, de grosses jambes de nuée, et dans son poing le tronçon d'un grand mât cerclé de fer dont il
frappe. Le cœur, un feu follet pris dans la nuée, au milieu de sa poitrine, dans un anneau de fer arraché à un mât. Il frappe
du mât, charge, fait tomber les mâts du ciel, son pas fait courir une onde et ses clous pleuvent. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #525a6a 40,92 42,76 50,72 52,92 [jambe : gauche]
P #525a6a 60,92 62,72 70,76 72,92 [jambe : droite]
P #7e8898 34,70 30,54 36,40 48,34 66,34 78,40 82,54 78,70 66,76 46,76 [corps]
P #525a6a 70,38 78,40 82,54 78,70 70,74 [corps : ombre]
T1 #b4bcc8 38,46 36,62 [corps : reflet]
P #86694c 36,40 30,30 34,28 40,38 [éclat : gauche]
P #86694c 74,38 80,26 84,28 78,40 [éclat : droit]
P #b89a72 46,34 44,26 48,26 50,34 [éclat : haut]
E #7e8898 46,26 68,44 [tête]
T2 #343a48 48,34 66,34 [front]
E #e4fff8 52,36 54,38 [oeil]
E #e4fff8 60,36 62,38 [oeil : second]
E #343a48 48,50 64,64 [logement du coeur]
E #5ff0d8 50,52 62,62 [coeur]
E #e4fff8 53,53 53,53 [point blanc]
T2 #525a6a 48,50 64,50 [anneau]
T4 #7e8898 76,56 86,58 [bras]
T5 #5a4434 84,64 98,20 [mât]
T1 #86694c 86,60 98,22 [mât : reflet]
T2 #343a48 88,52 92,53 [mât : cercle]
T2 #343a48 93,36 97,37 [mât : cercle haut]
P #e6d6b8 96,20 98,12 102,18 100,22 [mât : cassure]
"""

MAT = ("mât", "bras")
EPAULE = (78, 56)
SOL = 92


def mat(deg):
    return [(MAT, turn(EPAULE, deg))]


class BriseMats(Epave):
    ID = "brise_mats"
    W, H = 128, 96
    BOX = (32, 32, 84, 92)          # x 32..84, y 32..92 : pivot [58, 92]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "éclat", "tête", "front", "oeil", "logement du coeur", "coeur", "point blanc", "anneau", "bras", "mât")

    def rangees(self):
        def marche(k):
            lift = ("jambe : gauche", "jambe : droite")[k // 3]
            return dict(tilt=(-2, 0, 2, 2, 0, -2)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else 0))] + mat((-3, 0, 3, 3, 0, -3)[k]),
                        add=[poussiere(46 if k < 3 else 66, SOL - 1)] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, moves=mat(-40 * t))

        def frapper(t):
            deg = {0.0: 30, 0.25: 45, 0.5: 45, 0.75: 30, 1.0: 8}[t]
            return dict(dx=3 if t <= 0.5 else 1, tilt=2, moves=mat(deg), add=[poussiere(96, SOL - 1, 5)] if t in (0.25, 0.5) else [])

        def armer_onde(t):
            return dict(moves=[("*", scale((58, SOL), 1 + 0.03 * t, 1 - 0.06 * t))] + mat(-30 * t))

        def onde(t):
            return dict(dy=1 if t < 0.5 else 0, moves=mat(30),
                        add=[anneau((58, SOL - 2), 10 + 18 * t, IRON[0]), poussiere(36, SOL - 1, 5), poussiere(80, SOL - 1, 5)] if t < 0.75 else [])

        def armer_mats(t):
            return dict(tilt=-4 * t, moves=mat(-70 * t), cols={"oeil": GHOST[1], "oeil : second": GHOST[1]} if t >= 0.5 else {})

        def mats(t):
            return dict(moves=mat(-70 + 60 * t), add=[anneau((58, 22), 6 + 10 * t, IRON[0])] if t < 0.75 else [])

        def armer_ruee(t):
            return dict(tilt=6 * t, dx=-2 * t, moves=mat(-20 * t))

        def ruee(t):
            d = {0.0: 6, 0.25: 8, 0.5: 8, 0.75: 4, 1.0: 1}[t]
            return dict(dx=d, tilt=8, moves=mat(10), add=vent(20, 60, int(6 * t), SAIL[1]) if t <= 0.5 else [])

        def armer_grele(t):
            return dict(dy=-2 * t, moves=mat(-50 * t))

        def grele(t):
            g = [Tm(1, BRASS[2], [(40 + 10 * i, 14 + int(8 * t)), (40 + 10 * i, 17 + int(8 * t))], "clou") for i in range(5)] if t < 0.75 else []
            return dict(moves=mat(-50 + 50 * t), add=g)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("onde", armer_onde, onde, "fire"),
                                   ("mats", armer_mats, mats, "fire"), ("ruee", armer_ruee, ruee, "fire"),
                                   ("grele", armer_grele, grele, "fire")],
                          cri=lambda k: dict(moves=mat(-50 if 1 <= k <= 4 else 0)))


emit(BriseMats, __name__)
