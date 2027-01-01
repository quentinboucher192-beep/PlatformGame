"""Outremonde, le Ciel des épaves (champion 4) : La Sainte-Barbe (116x84, box 52x48), la soute à poudre du vaisseau amiral,
levée sur ses tonneaux. Un grand tonneau de poudre cerclé de fer fait son corps, deux petits tonneaux ses pieds, un refouloir
(la longue perche à tampon des canonniers) en guise de bras, un pierrier (un petit canon pivotant) posé sur son épaule ; des
mèches qui fument sur le dessus. Le cœur, un feu follet, dans la trappe ouverte au milieu du tonneau. Elle frappe du
refouloir, lance ses tonnelets, fait sauter le pont, tire en salve. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
E #86694c 38,66 52,82 [pied : gauche]
T1 #525a6a 39,72 51,72 [pied : gauche cercle]
E #86694c 60,66 74,82 [pied : droit]
T1 #525a6a 61,72 73,72 [pied : droit cercle]
E #86694c 36,34 76,70 [corps]
P #5a4434 66,36 76,52 72,66 64,68 [corps : ombre]
T1 #b89a72 42,40 40,62 [corps : reflet]
T2 #525a6a 38,42 74,42 [cercle : haut]
T2 #525a6a 37,62 75,62 [cercle : bas]
P #33261e 48,46 62,46 62,58 48,58 [trappe]
E #45301a 50,47 60,57 [logement du coeur]
E #5ff0d8 51,48 59,56 [coeur]
E #e4fff8 53,49 53,49 [point blanc]
T1 #b88a3a 47,45 63,45 [trappe : cadre]
T1 #e8c060 48,34 46,26 [mèche]
E #fff0b8 45,24 47,26 [mèche : feu]
T1 #e8c060 56,34 58,27 [mèche : seconde]
E #fff0b8 57,25 59,27 [mèche : second feu]
P #343a48 64,30 84,26 86,32 66,36 [pierrier]
E #1e2230 84,27 88,32 [pierrier : gueule]
T1 #7e8898 66,31 82,28 [pierrier : reflet]
E #b88a3a 66,32 70,36 [pierrier : pivot]
T3 #5a4434 44,52 30,40 [bras : gauche]
T3 #86694c 70,52 96,46 [refouloir]
E #c4b49a 94,42 102,50 [refouloir : tampon]
"""

PERCHE = ("refouloir",)
EPAULE = (70, 52)
CANON = ("pierrier",)
SOL = 82


def perche(deg):
    return [(PERCHE, turn(EPAULE, deg))]


class SainteBarbe(Epave):
    ID = "sainte_barbe"
    W, H = 116, 84
    BOX = (30, 34, 82, 82)          # x 30..82, y 34..82 : pivot [56, 82]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "cercle", "trappe", "logement du coeur", "coeur", "point blanc", "mèche", "pierrier", "bras", "refouloir")

    def rangees(self):
        def marche(k):
            lift = ("pied : gauche", "pied : droit")[k // 3]
            return dict(tilt=(-2, 0, 2, 2, 0, -2)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else 0))] + perche((-3, 0, 3, 3, 0, -3)[k]),
                        add=[poussiere(45 if k < 3 else 67, SOL - 1)] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, dx=-2 * t, moves=perche(-10 * t))

        def frapper(t):
            d = {0.0: 6, 0.25: 8, 0.5: 7, 0.75: 4, 1.0: 1}[t]
            return dict(dx=d, tilt=4 if t <= 0.5 else 1, moves=perche(4))

        def armer_tonnelets(t):
            return dict(tilt=-4 * t, moves=perche(-50 * t), cols={"mèche : feu": BRASS[1], "mèche : second feu": BRASS[1]} if t >= 0.5 else {})

        def tonnelets(t):
            kegs = [Em(WOOD[2], 58 + 10 * i + int(10 * t), 20 - int(8 * t) + 3 * i, 62 + 10 * i + int(10 * t), 24 - int(8 * t) + 3 * i, "tonnelet")
                    for i in range(3)] if t < 0.75 else []
            return dict(moves=perche(-50 + 50 * t), add=kegs)

        def armer_mine(t):
            return dict(moves=[("*", scale((56, SOL), 1 + 0.04 * t, 1 - 0.08 * t))] + perche(-20 * t))

        def mine(t):
            return dict(dy=1 if t < 0.5 else 0, moves=perche(10),
                        add=[anneau((56, SOL - 3), 10 + 16 * t, BRASS[1]), poussiere(36, SOL - 1, 5), poussiere(76, SOL - 1, 5)] if t < 0.75 else [])

        def armer_salve(t):
            return dict(moves=[(CANON, turn((68, 34), -18 * t))], cols={"pierrier : gueule": BRASS[1]} if t >= 0.75 else {})

        def salve(t):
            return dict(dx=-2 if t < 0.5 else 0, moves=[(CANON, turn((68, 34), -18 + 10 * t))],
                        add=[Em(SAIL[1], 88, 20 - int(6 * t), 94, 26 - int(6 * t), "fumée"), Em(SAIL[2], 92, 16 - int(8 * t), 96, 20 - int(8 * t), "fumée")] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tonnelets", armer_tonnelets, tonnelets, "fire"),
                                   ("mine", armer_mine, mine, "fire"), ("salve", armer_salve, salve, "fire")],
                          repos=lambda k: dict(cols={"mèche : feu": (BRASS[0], BRASS[1])[k % 2]}),
                          cri=lambda k: dict(moves=perche(-40 if 1 <= k <= 4 else 0)))


emit(SainteBarbe, __name__)
