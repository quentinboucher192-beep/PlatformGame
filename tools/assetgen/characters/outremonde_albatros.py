"""Outremonde, le Ciel des épaves (seigneur 2) : L'Albatros de suie (132x72, box 60x32), le grand oiseau noir qui suit les
épaves depuis qu'elles sont tombées dans le ciel. Deux très longues ailes étroites de plumes de suie, grises dessous, un
corps fuselé, la tête au bec crochu de corne pâle, un œil de lueur verte, la queue courte ; un bout de cordage pris à sa
patte. Le cœur, un feu follet, sous les plumes de la poitrine, dans un anneau de laiton (une bague de marin). Il pique serres
en avant, lâche ses plumes de suie, fait tomber une grêle de suie et soulève la tempête. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
P #343a48 60,40 40,26 22,22 10,24 24,30 40,38 52,46 [aile : arrière]
T1 #525a6a 24,25 44,32 [aile : arrière reflet]
P #1e2230 36,46 30,50 26,48 30,44 [queue]
P #343a48 34,46 44,40 64,38 78,40 84,44 78,50 60,52 44,50 [corps]
P #7e8898 46,48 62,50 76,48 70,52 56,54 [corps : ventre]
E #b88a3a 52,44 62,52 [logement du coeur]
E #5ff0d8 54,45 60,51 [coeur]
E #e4fff8 56,46 56,46 [point blanc]
E #343a48 78,34 92,46 [tête]
E #5ff0d8 85,37 87,39 [oeil]
P #e6d6b8 90,40 104,42 106,46 102,44 90,45 [bec]
T1 #86694c 92,43 104,44 [bec : fente]
T1 #c4b49a 56,52 52,60 [patte]
T1 #94846e 52,60 48,66 [cordage]
P #343a48 62,40 74,26 92,20 110,20 100,26 84,34 70,44 [aile : avant]
T1 #525a6a 76,28 104,22 [aile : avant reflet]
T1 #1e2230 88,24 98,22 [aile : avant rémiges]
"""

AILE_AV = ("aile : avant",)
AILE_AR = ("aile : arrière",)


def ailes(deg):
    return [(AILE_AV, turn((66, 40), deg)), (AILE_AR, turn((58, 40), -deg))]


class Albatros(Epave):
    ID = "albatros"
    W, H = 132, 72
    BOX = (32, 30, 92, 62)          # x 32..92, y 30..62 : pivot [62, 62]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -1, 0, 1)[k], moves=ailes((0, 12, 20, 12, 0, -10)[k]))

        def armer(t):
            return dict(dy=-4 * t, tilt=-8 * t, moves=ailes(24 * t))

        def frapper(t):
            d = {0.0: 6, 0.25: 8, 0.5: 6, 0.75: 3, 1.0: 1}[t]
            return dict(dx=d, dy=d // 2, tilt=14 if t <= 0.5 else 4, moves=ailes(-14) + [("patte", turn((56, 52), -30))])

        def armer_plumes(t):
            return dict(tilt=-4 * t, moves=ailes(30 * t))

        def plumes(t):
            pl = [Tm(1, IRON[3], [(92 + 8 * i + int(8 * t), 30 + 6 * i), (97 + 8 * i + int(8 * t), 30 + 6 * i)], "plume") for i in range(3)] if t < 0.75 else []
            return dict(moves=ailes(30 - 44 * t), add=pl)

        def armer_grele(t):
            return dict(dy=-4 * t, moves=ailes(26 * t), cols={"oeil": GHOST[0]} if t >= 0.5 else {})

        def grele(t):
            g = [Em(IRON[3], 40 + 10 * i, 58 + int(8 * t), 41 + 10 * i, 59 + int(8 * t), "suie") for i in range(5)] if t < 0.75 else []
            return dict(moves=ailes(26 - 30 * t), add=g)

        def armer_tempete(t):
            return dict(tilt=-6 * t, moves=ailes(34 * t))

        def tempete(t):
            return dict(moves=ailes(34 - 60 * t), add=vent(104, 46, int(6 * t)) + vent(100, 30, int(6 * t)) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("plumes", armer_plumes, plumes, "fire"),
                                   ("grele", armer_grele, grele, "fire"), ("tempete", armer_tempete, tempete, "fire")],
                          repos=lambda k: dict(moves=ailes((0, 4, 8, 4, 0, -4)[k])),
                          cri=lambda k: dict(moves=ailes(24 if 1 <= k <= 4 else 0)))


emit(Albatros, __name__)
