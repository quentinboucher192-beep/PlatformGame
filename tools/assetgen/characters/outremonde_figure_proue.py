"""Outremonde, le Ciel des épaves (champion 1) : La Figure de proue (116x80, box 40x52), la sirène de bois sculptée sous le
beaupré du vaisseau amiral, arrachée à sa proue. Son bas est une volute de bois qui lui sert de pied, son buste de bois peint
écaillé, une longue chevelure sculptée rejetée en arrière, une couronne de laiton, deux yeux de lueur verte ; elle tient
devant elle le tronçon brisé du beaupré comme une lance. Le cœur, un feu follet, dans une cage de laiton sur sa poitrine.
Elle éperonne, crache ses échardes, bondit, et les vergues tombent du ciel. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #5a4434 36,76 38,68 46,62 58,62 66,66 70,72 68,76 [volute]
P #86694c 40,74 42,68 48,65 57,65 63,68 64,73 56,71 48,72 [volute : clair]
E #33261e 52,68 57,73 [volute : enroulement]
P #33261e 38,40 34,48 32,58 36,64 42,60 42,44 [chevelure : dos]
P #5a4434 40,30 36,38 36,50 40,58 44,56 44,36 [chevelure]
T1 #86694c 38,40 38,52 [chevelure : mèche]
P #b89a72 44,62 42,50 44,40 60,40 62,50 60,62 [buste]
T1 #e6d6b8 46,44 46,58 [buste : reflet]
T1 #86694c 56,46 58,58 [buste : écaille]
E #45301a 48,46 56,54 [logement du coeur]
E #5ff0d8 49,47 55,53 [coeur]
E #e4fff8 51,48 51,48 [point blanc]
T1 #b88a3a 47,45 57,45 [cage : haut]
T1 #b88a3a 47,55 57,55 [cage : bas]
E #b89a72 44,26 58,40 [tête]
T1 #e6d6b8 46,29 48,28 [tête : reflet]
E #5ff0d8 52,32 53,33 [oeil]
E #5ff0d8 56,32 57,33 [oeil : second]
T1 #86694c 53,37 56,37 [bouche]
P #e8c060 43,27 45,20 48,25 51,18 54,25 57,20 59,27 [couronne]
T1 #fff0b8 46,25 56,25 [couronne : reflet]
T3 #86694c 56,46 66,44 [bras]
T4 #5a4434 58,46 94,38 [beaupré]
T1 #86694c 60,44 92,37 [beaupré : reflet]
P #e6d6b8 92,35 98,36 95,38 98,40 92,41 [beaupré : cassure]
T1 #b88a3a 74,40 74,44 [beaupré : cercle]
"""

EPAULE = (58, 46)
LANCE = ("beaupré", "bras")
SOL = 76


def lance(deg):
    return [(LANCE, turn(EPAULE, deg))]


class FigureProue(Epave):
    ID = "figure_proue"
    W, H = 116, 80
    BOX = (32, 24, 72, 76)          # x 32..72, y 24..76 : pivot [52, 76]
    MARKS = lis(DESSIN)
    CORPS = ("buste", "tête", "oeil", "bouche", "couronne", "chevelure", "logement du coeur", "coeur", "point blanc", "cage",
             "bras", "beaupré")

    def rangees(self):
        def marche(k):
            return dict(tilt=(-3, -1, 2, 3, 1, -2)[k], dy=(0, -1, -2, -1, 0, 0)[k], moves=lance((-2, 0, 2, 2, 0, -2)[k]),
                        add=[poussiere(44 if k < 3 else 62, SOL - 1)] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-4 * t, dx=-2 * t, moves=lance(-8 * t))

        def frapper(t):
            d = {0.0: 6, 0.25: 8, 0.5: 7, 0.75: 4, 1.0: 1}[t]
            return dict(dx=d, tilt=6 if t <= 0.5 else 2, moves=lance(4),
                        add=vent(34, 50, int(8 * t), SAIL[1]) if t <= 0.5 else [])

        def armer_echardes(t):
            return dict(tilt=-3 * t, moves=lance(-20 * t), cols={"oeil": GHOST[0]} if t >= 0.75 else {})

        def echardes(t):
            sp = [Em(WOOD[1], 96 - 2 * i + int(8 * t), 30 + 4 * i - int(6 * t), 97 - 2 * i + int(8 * t), 30 + 4 * i - int(6 * t), "écharde")
                  for i in range(3)] if t < 0.75 else []
            return dict(moves=lance(-20 + 20 * t), add=sp)

        def armer_plongeon(t):
            return dict(moves=[("*", scale((52, SOL), 1 + 0.05 * t, 1 - 0.1 * t))] + lance(-16 * t))

        def plongeon(t):
            if t < 0.75:
                return dict(dy=-8 + 6 * t, tilt=10, moves=lance(12), add=[poussiere(44, SOL - 1, 4), poussiere(62, SOL - 1, 4)] if t == 0 else [])
            return dict(moves=[("*", scale((52, SOL), 1.05, 0.92))] + lance(14),
                        add=[poussiere(38, SOL - 1, 5), poussiere(68, SOL - 1, 5), anneau((52, SOL - 3), 12, GHOST[1])])

        def armer_vergues(t):
            return dict(tilt=-6 * t, moves=lance(-60 * t), cols={"couronne": BRASS[0]} if t >= 0.5 else {})

        def vergues(t):
            return dict(tilt=-6 + 6 * t, moves=lance(-60 + 50 * t),
                        add=[anneau((52, 20), 6 + 10 * t, GHOST[1])] if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("echardes", armer_echardes, echardes, "fire"),
                                   ("plongeon", armer_plongeon, plongeon, "fire"), ("vergues", armer_vergues, vergues, "fire")],
                          repos=lambda k: dict(moves=[("chevelure", turn((40, 30), (0, 1, 2, 1, 0, -1)[k]))]),
                          cri=lambda k: dict(moves=lance(-30 if 1 <= k <= 4 else 0)))


emit(FigureProue, __name__)
