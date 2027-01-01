"""Outremonde, les Cavernes de cristal (seconde vague) : La Plasméduse (52x48, box 24x28), une méduse de plasma. Une ombrelle de plasma rose bombée, plus claire au sommet, son bord festonné, des filaments qui pendent en dessous ; le cœur de plasma blanc dans l'ombrelle. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T1 #a8288c 18,26 16,40 [filament : un]
T1 #f24fc8 22,26 22,42 [filament : deux]
T1 #a8288c 28,26 30,42 [filament : trois]
T1 #f24fc8 34,26 36,40 [filament : quatre]
E #a8288c 12,10 40,30 [ombrelle]
E #f24fc8 14,12 38,26 [ombrelle : chair]
E #ff9be6 17,13 30,20 [ombrelle : clair]
T1 #fff0fb 19,15 23,13 [ombrelle : reflet]
E #1b4f6e 22,16 30,24 [logement du coeur]
E #7ff8ff 23,17 29,23 [coeur]
E #e6fcff 24,18 24,18 [point blanc]
"""

PIEDS = ()
AILES = ('filament',)
PIVOT = (26, 26)
BOUCHE = (26, 34)


class Plasmeduse(Cristalline):
    ID = "plasmeduse"
    W, H = 52, 48
    BOX = (14, 12, 38, 40)
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -1, 0, 1, 1)[k], moves=[(AILES, turn(PIVOT, (-30, -15, 10, 25, 10, -15)[k]))])

        def armer(t):
            return dict(dx=-round(2 * t), tilt=-6 * t, moves=[(AILES, turn(PIVOT, -20 * t))])

        def frapper(t):
            return dict(dx=round(3 * (1 - t)), tilt=4 * (1 - t), moves=[(AILES, turn(PIVOT, 20 * (1 - t)))],
                        add=etincelles(QUARTZ_C[0], BOUCHE, 3 + 3 * t, 5) if t in (0.25, 0.5) else [])

        def armer_tir(t):
            return dict(dy=-round(t), moves=[(AILES, turn(PIVOT, -12 * t))], cols={"coeur": QUARTZ_C[0]} if t >= 0.75 else {})

        def tir(t):
            return dict(moves=[(AILES, turn(PIVOT, 10 * (1 - t)))],
                        add=etincelles(LUEUR, BOUCHE, 2 + 5 * t, 5, t) if t < 1 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("tir", armer_tir, tir, "fire")])


emit(Plasmeduse, __name__)
