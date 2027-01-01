"""Outremonde, les Cavernes de cristal (seigneur 3) : La Plasmère (112x100, box 52x52), la bulle de plasma d'où naissent les
plasmides. Une grosse bulle de plasma rose, plus sombre en bas, deux reflets blancs en haut, au-dessus d'un socle de druses
d'améthyste où elle repose, trois bulles-filles collées à son flanc ; au milieu, son cœur brûlant, gros et blanc. La seule
bête ronde des Cavernes : elle est de plasma. Elle aspire, crache des nuées et roule ses anneaux. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
P #6440a6 34,92 38,82 48,80 64,80 74,82 78,92 [socle]
P #9468d6 36,92 40,84 46,88 44,92 [socle : druse]
P #c9a2f2 60,92 64,82 68,92 [socle : pointe]
P #9468d6 70,92 72,85 76,92 [socle : pointe droite]
E #a8288c 30,40 82,90 [bulle]
E #f24fc8 32,42 80,84 [bulle : chair]
E #ff9be6 36,44 66,70 [bulle : clair]
T2 #fff0fb 42,52 48,46 [bulle : reflet]
T1 #fff0fb 40,58 41,56 [bulle : reflet second]
E #a8288c 74,52 86,64 [fille : une]
E #ff9be6 76,54 84,62 [fille : une, clair]
E #a8288c 76,68 84,76 [fille : deux]
E #a8288c 26,62 34,70 [fille : trois]
E #1b4f6e 48,56 66,74 [logement du coeur]
E #7ff8ff 50,58 64,72 [coeur]
E #e6fcff 54,60 56,62 [point blanc]
"""

MID = (56, 64)
GROUND = 92
BULLE = ("bulle", "fille", "logement du coeur", "coeur", "point blanc")


def gonfle(k):
    return [(BULLE, scale((56, 88), 1 + k, 1 + k))]


class Plasmere(Cristalline):
    ID = "plasmere"
    W, H = 112, 100
    BOX = (30, 40, 82, 92)          # x 30..82, y 40..92 : pivot [56, 92]
    MARKS = lis(DESSIN)
    CORPS = BULLE

    def rangees(self):
        def marche(k):
            return dict(moves=gonfle((0, 0.02, 0.04, 0.02, 0, -0.02)[k]) + [("fille", turn(MID, (-4, -2, 0, 2, 4, 2)[k]))])

        def armer(t):
            return dict(moves=gonfle(-0.06 * t), dx=-round(2 * t))

        def frapper(t):
            return dict(dx=round(5 * (1 - t)), moves=gonfle(0.06 * (1 - t)),
                        add=etincelles(PLASMA_C[1], (84, 64), 5 + 5 * t, 6) if t in (0.25, 0.5) else [])

        def armer_nuee(t):
            return dict(moves=gonfle(0.05 * t), cols={"bulle : chair": PLASMA_C[1]} if t >= 0.5 else {})

        def nuee(t):
            return dict(moves=gonfle(0.05 * (1 - t)), add=etincelles(PLASMA_C[0], (56, 38), 4 + 8 * t, 7, t) if t < 1 else [])

        def armer_aspire(t):
            return dict(moves=gonfle(0.08 * t) + [("fille", toward(MID, 0.3 * t))])

        def aspire(t):
            return dict(moves=gonfle(0.08) + [("fille", toward(MID, 0.3))],
                        add=[anneau(MID, 40 - 18 * t, PLASMA_C[1]), anneau(MID, 30 - 14 * t, PLASMA_C[0])] if t < 1 else [])

        def armer_anneaux(t):
            return dict(dy=-round(3 * t), moves=gonfle(-0.04 * t))

        def anneaux(t):
            return dict(dy=1 if t in (0.0, 0.25) else 0, add=[anneau((56, GROUND - 4), 16 + 20 * t, PLASMA_C[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("nuee", armer_nuee, nuee, "fire"),
                                   ("aspire", armer_aspire, aspire, "fire"), ("anneaux", armer_anneaux, anneaux, "fire")],
                          cri=lambda k: dict(moves=gonfle(0.05 if 1 <= k <= 4 else 0)))


emit(Plasmere, __name__)
