"""Outremonde, La Forge noyée (seigneur 4) : Le Creuset-Roi (116x104, box 44x50), le plus grand creuset de la forge sur ses
deux pieds de fonte, couronné de ses propres coulures figées, plein à ras bord de fonte blanche ; un bras court, l'autre qui
tient une grande louche ; le cœur de braise au milieu de sa panse. Il verse un trait de fonte qui balaie la salle et lance
ses lingots rouges. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #23282e 40,92 36,104 47,104 46,92 [pied : gauche]
P #23282e 66,92 66,104 77,104 72,92 [pied : droit]
T3 #23282e 38,66 28,74 26,82 [bras : gauche]
P #3b4249 36,60 76,60 72,92 40,92 [creuset]
P #23282e 76,60 72,92 66,92 70,60 [creuset : ombre]
T2 #5b656e 40,63 43,90 [creuset : reflet]
T2 #c2481c 38,61 37,70 [coulure]
T2 #c2481c 74,61 75,72 [coulure]
E #5a1a0c 50,70 62,82 [logement du coeur]
E #ff9a3a 51,71 61,81 [coeur]
E #fff2d0 54,73 55,74 [point blanc]
E #ff9a3a 36,51 76,59 [fonte]
E #fff2d0 48,53 58,55 [fonte : reflet]
P #5b656e 33,56 79,56 79,61 33,61 [bord]
T1 #87939d 34,57 78,57 [bord : reflet]
P #c2481c 36,56 38,46 41,56 [couronne : 1]
P #c2481c 46,56 49,42 52,56 [couronne : 2]
P #c2481c 58,56 61,40 64,56 [couronne : 3]
P #c2481c 70,56 73,44 76,56 [couronne : 4]
E #ff7a3a 38,47 38,47 [couronne : pointe]
E #ff7a3a 49,43 49,43 [couronne : pointe]
E #ff7a3a 61,41 61,41 [couronne : pointe]
E #ff7a3a 73,45 73,45 [couronne : pointe]
T3 #23282e 74,66 84,70 88,62 [bras : droit]
T2 #5b656e 88,62 90,48 [louche : manche]
E #5b656e 85,41 97,50 [louche : cuiller]
E #ff7a3a 87,42 94,46 [louche : fonte]
"""

GROUND = 104
SHOULDER = (74, 66)
LADLE = ("bras : droit", "louche")


def louche(deg):
    return [(LADLE, turn(SHOULDER, deg))]


class CreusetRoi(Forgee):
    ID = "creuset_roi"
    W, H = 116, 104
    BOX = (34, 54, 78, 104)         # x 34..78, y 54..104 : pivot [56, 104]
    MARKS = lis(DESSIN)
    CORPS = ("creuset", "coulure", "logement du coeur", "coeur", "point blanc", "fonte", "bord", "couronne", "bras", "louche")

    def rangees(self):
        def marche(k):
            a = ("pied : gauche", "pied : droit")[k // 3]
            return dict(tilt=(-2, 0, 2, 2, 0, -2)[k], moves=[(a, move(0, -2 if k % 3 == 1 else 0))] + louche((-4, 0, 4, 4, 0, -4)[k]))

        def armer(t):
            return dict(tilt=-2 * t, moves=louche(-60 * t))

        def frapper(t):
            deg = {0.0: 30, 0.25: 60, 0.5: 60, 0.75: 36, 1.0: 8}[t]
            return dict(moves=louche(deg), add=gouttes([(102, 86), (106, 92)], LUEUR[0]) if t in (0.25, 0.5) else [])

        def armer_coulee(t):
            return dict(tilt=-8 * t, center=(40, GROUND), cols={"fonte": LUEUR[1]} if t >= 0.5 else {})

        def coulee(t):
            beam = [jet((80, 54), (114, 60 + 20 * t), LUEUR[0], 3), jet((80, 54), (112, 58 + 20 * t), LUEUR[1], 1)] if t < 1 else []
            return dict(tilt=10 if t < 1 else 0, center=(70, GROUND), add=beam)

        def armer_lingots(t):
            return dict(moves=[("fonte", move(0, -1 if t >= 0.5 else 0))], add=gouttes([(44, 48 - 4 * t), (66, 46 - 6 * t)], LUEUR[0]))

        def lingot(x, y):
            return [Pm(BRAISE[1], [(x - 3, y - 2), (x + 3, y - 2), (x + 3, y + 2), (x - 3, y + 2)], "lingot"), Tm(1, BRAISE[0], [(x - 2, y - 1), (x + 2, y - 1)], "lingot : reflet")]

        def lingots(t):
            ls = lingot(44, 40 - 30 * t) + lingot(56, 34 - 30 * t) + lingot(68, 40 - 30 * t) if t < 1 else []
            return dict(add=ls, dy=1 if t == 0 else 0)

        def armer_couronne(t):
            return dict(cols={"couronne : pointe": LUEUR[1], "couronne": BRAISE[0]} if t >= 0.5 else {}, moves=louche(-20 * t))

        def couronne(t):
            ring = etincelles(BRAISE[0], (56, 64), 34, 6, t) + etincelles(LUEUR[0], (56, 64), 28, 6, t + 0.5) if t < 1 else []
            return dict(add=ring, moves=louche(-20 + 20 * t))

        return self.rangs(marche, [("", armer, frapper, "hit"), ("coulee", armer_coulee, coulee, "fire"),
                                   ("lingots", armer_lingots, lingots, "fire"), ("couronne", armer_couronne, couronne, "fire")],
                          repos=lambda k: dict(moves=[("fonte : reflet", move((0, 1, 2, 1, 0, -1)[k], 0))]),
                          cri=lambda k: dict(moves=louche(-40) if 1 <= k <= 4 else [], cols={"fonte": LUEUR[1]} if 1 <= k <= 4 else {}))


emit(CreusetRoi, __name__)
