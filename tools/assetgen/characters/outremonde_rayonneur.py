"""Outremonde, les Cavernes de cristal (seigneur 2) : Le Rayonneur (112x100, box 44x56), une grande lentille de quartz sur trois
pieds de roche. Un disque de quartz clair cerclé de roche, bombé, avec ses deux reflets blancs, porté par un corps trapu de
roche sombre sur trois pieds écartés, deux bras courts de roche qui tiennent le cercle ; le cœur de plasma au foyer de la
lentille. Il croise ses lasers, tourne en spirale de plasma et enferme Nova dans une cage de lumière. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T3 #2e2a44 50,78 40,92 [pied : arrière]
T3 #2e2a44 62,78 72,92 [pied : droit]
P #45405f 46,82 48,66 64,66 66,82 [corps]
P #625e84 47,80 49,68 55,68 53,80 [corps : clair]
T3 #45405f 56,82 56,92 [pied : milieu]
T2 #2e2a44 47,68 40,56 [bras arrière]
T2 #2e2a44 65,68 72,56 [bras]
E #45405f 36,34 76,72 [cercle]
E #4fc8d8 40,38 72,68 [lentille]
E #9ef0f6 43,41 66,62 [lentille : clair]
T2 #e6fcff 46,48 52,42 [lentille : reflet]
T1 #e6fcff 46,56 48,54 [lentille : reflet second]
E #a8288c 50,47 62,59 [logement du coeur]
E #f24fc8 51,48 61,58 [coeur]
E #fff0fb 53,49 54,50 [point blanc]
"""

MID = (56, 53)
GROUND = 92
DISQUE = ("cercle", "lentille", "logement du coeur", "coeur", "point blanc")


class Rayonneur(Cristalline):
    ID = "rayonneur"
    W, H = 112, 100
    BOX = (34, 36, 78, 92)          # x 34..78, y 36..92 : pivot [56, 92]
    MARKS = lis(DESSIN)
    CORPS = ("corps",) + DISQUE + ("bras", "bras arrière")

    def rangees(self):
        def marche(k):
            lift = ("pied : arrière", "pied : droit")[k // 3]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))],
                        add=[poussiere(46 if k < 3 else 66, GROUND - 1, 3, ROCHE[1])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-6 * t, dx=-round(2 * t))

        def frapper(t):
            return dict(dx=round(5 * (1 - t)), tilt=4 if t <= 0.5 else 0,
                        add=etincelles(QUARTZ_C[0], (78, 53), 5 + 4 * t, 6) if t in (0.25, 0.5) else [])

        def armer_croix(t):
            return dict(cols={"lentille": QUARTZ_C[1], "lentille : clair": QUARTZ_C[0]} if t >= 0.5 else {})

        def croix(t):
            add = [jet(MID, (108, 20), PLASMA_C[1], 2), jet(MID, (108, 86), PLASMA_C[1], 2)] if t < 0.75 else []
            return dict(cols={"lentille : clair": QUARTZ_C[0]}, add=add)

        def armer_spirale(t):
            return dict(moves=[(DISQUE, turn(MID, 30 * t))], cols={"coeur": PLASMA_C[1]} if t >= 0.5 else {})

        def spirale(t):
            return dict(moves=[(DISQUE, turn(MID, 30 + 180 * t))], add=etincelles(PLASMA_C[1], MID, 8 + 14 * t, 4, t) if t < 1 else [])

        def armer_cage(t):
            return dict(dy=-round(2 * t), moves=[(("bras", "bras arrière"), move(0, -2 * t))])

        def cage(t):
            return dict(add=[anneau(MID, 16 + 16 * t, QUARTZ_C[0]), anneau(MID, 10 + 16 * t, LUEUR)] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("croix", armer_croix, croix, "fire"),
                                   ("spirale", armer_spirale, spirale, "fire"), ("cage", armer_cage, cage, "fire")],
                          cri=lambda k: dict(cols={"lentille : clair": QUARTZ_C[0]} if 1 <= k <= 4 else {}))


emit(Rayonneur, __name__)
