"""Outremonde, le Ciel des épaves (champion 2) : La Voile-Spectre (112x84, box 48x44), la grand-voile du vaisseau amiral
restée gonflée d'un vent que plus rien ne souffle. Une vergue de bois en haut, le tronçon du mât derrière, la toile gonflée
vers l'avant, rapiécée, son bas déchiré en lambeaux qui flottent ; deux trous dans la toile où brille la lueur verte, comme
des yeux, et des haubans qui pendent. Le cœur, un feu follet, pris dans une cosse de laiton au milieu de la toile. Elle
vole : elle fond sur Nova, pousse de sa traîne, fait pleuvoir la mitraille, lâche ses feux de Saint-Elme. Kit om_kit_ciel2."""
from om_kit_ciel2 import *  # noqa: F401,F403

DESSIN = """
T3 #5a4434 56,18 56,44 [mât]
T1 #86694c 55,19 55,42 [mât : reflet]
T1 #94846e 38,24 34,52 [hauban : gauche]
T1 #94846e 76,24 82,50 [hauban : droit]
P #e8dcc4 36,26 76,26 82,36 84,48 78,58 72,62 66,58 60,64 54,58 48,64 42,58 36,62 34,48 34,36 [toile]
P #c4b49a 36,26 44,26 42,40 40,54 36,62 34,48 34,36 [toile : ombre]
T1 #fbf6ea 60,30 78,36 [toile : pli]
T1 #fbf6ea 58,44 80,48 [toile : pli bas]
P #94846e 66,40 72,40 72,46 66,46 [pièce]
T1 #5e5446 66,43 72,43 [pièce : couture]
E #174a56 45,36 50,42 [oeil]
E #9ff2e0 46,37 49,41 [oeil : lueur]
E #174a56 58,36 63,42 [oeil : second]
E #9ff2e0 59,37 62,41 [oeil : second lueur]
E #7a5626 50,46 58,54 [logement du coeur]
E #5ff0d8 51,47 57,53 [coeur]
E #e4fff8 53,48 53,48 [point blanc]
P #c4b49a 42,58 44,66 40,70 38,62 [lambeau : 1]
P #c4b49a 54,58 56,68 52,72 50,62 [lambeau : 2]
P #c4b49a 66,58 68,66 64,70 62,62 [lambeau : 3]
T4 #5a4434 30,24 84,24 [vergue]
T1 #86694c 31,23 83,23 [vergue : reflet]
E #b88a3a 29,22 32,26 [vergue : bout]
E #b88a3a 82,22 85,26 [vergue : bout droit]
"""

TOILE_ = ("toile", "pièce", "oeil", "logement du coeur", "coeur", "point blanc", "lambeau")
LAMBEAUX = ("lambeau",)


def gonfle(k):
    return [(TOILE_, scale((56, 26), 1 + 0.03 * k, 1 + 0.02 * k))]


class VoileSpectre(Epave):
    ID = "voile_spectre"
    W, H = 112, 84
    BOX = (32, 24, 80, 68)          # x 32..80, y 24..68 : pivot [56, 68]
    MARKS = lis(DESSIN)
    VOL = True
    CORPS = "*"

    def rangees(self):
        def marche(k):
            return dict(dy=(0, -1, -2, -2, -1, 0)[k], tilt=(-2, -1, 0, 1, 0, -1)[k],
                        moves=gonfle((0, 1, 2, 1, 0, -1)[k]) + [(LAMBEAUX, move((0, -1, -2, -1, 0, 1)[k], 0))])

        def armer(t):
            return dict(dy=-4 * t, tilt=-6 * t, moves=gonfle(2 * t))

        def frapper(t):
            d = {0.0: 6, 0.25: 8, 0.5: 6, 0.75: 3, 1.0: 1}[t]
            return dict(dx=d, dy=d // 2, tilt=12 if t <= 0.5 else 4, moves=gonfle(-1),
                        add=vent(20, 40, int(6 * t), SAIL[0]) if t <= 0.5 else [])

        def armer_pluie(t):
            return dict(dy=-3 * t, moves=gonfle(3 * t), cols={"oeil : lueur": GHOST[0], "oeil : second lueur": GHOST[0]} if t >= 0.5 else {})

        def pluie(t):
            balles = [Em(IRON[3], 44 + 8 * i, 66 + int(8 * t), 46 + 8 * i, 68 + int(8 * t), "balle") for i in range(4)] if t < 0.75 else []
            return dict(moves=gonfle(3 - 3 * t), add=balles)

        def armer_traine(t):
            return dict(tilt=-8 * t, moves=gonfle(-2 * t))

        def traine(t):
            return dict(tilt=8 - 8 * t, moves=gonfle(4 - 4 * t), add=vent(86, 44, int(8 * t)) if t < 0.75 else [])

        def armer_feux(t):
            return dict(dy=-2 * t, add=lueurs([(30, 20), (86, 20)], GHOST[2]) if t >= 0.5 else [])

        def feux(t):
            return dict(add=lueurs([(30 + int(10 * t), 20 - int(4 * t)), (86 - int(6 * t), 18 - int(4 * t))], GHOST[1]) if t < 0.75 else [])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("pluie", armer_pluie, pluie, "fire"),
                                   ("traine", armer_traine, traine, "fire"), ("feux", armer_feux, feux, "fire")],
                          repos=lambda k: dict(moves=gonfle((0, 1, 1, 0, -1, -1)[k])),
                          cri=lambda k: dict(moves=gonfle(4 if 1 <= k <= 4 else 0)))


emit(VoileSpectre, __name__)
