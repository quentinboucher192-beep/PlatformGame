"""Outremonde, les Cavernes de cristal (champion 1) : Le Facetteur (120x96, box 48x52), un bloc de quartz qui se taille lui-même.
Une colonne de quartz à six pans sur deux pieds de roche, une pointe de cristal pour tête et deux fentes sombres pour yeux, le
cœur de quartz au milieu du torse ; ses deux bras sont des burins de cristal, l'un levé devant, l'autre en arrière. Il fonce,
fait pleuvoir les stalactites de la voûte et retombe de tout son poids. Kit om_kit_cristal2."""
from om_kit_cristal2 import *  # noqa: F401,F403

DESSIN = """
T4 #2e2a44 46,60 38,70 [bras arrière]
P #4fc8d8 40,68 28,74 38,77 [bras arrière : burin]
T1 #e6fcff 39,69 30,73 [bras arrière : arête]
P #2e2a44 45,84 44,92 56,92 55,84 [pied : gauche]
P #2e2a44 65,84 64,92 76,92 75,84 [pied : droit]
P #4fc8d8 46,56 52,48 68,48 74,56 74,84 46,84 [corps]
P #9ef0f6 46,56 52,48 58,48 54,58 54,84 46,84 [corps : clair]
P #2a8aa6 66,58 74,56 74,84 66,84 [corps : ombre]
T1 #e6fcff 47,56 52,49 [corps : arête]
T1 #2a8aa6 54,58 66,58 [corps : ceinture]
P #9ef0f6 52,48 60,32 68,48 [tête]
P #2a8aa6 60,32 68,48 60,48 [tête : ombre]
T1 #e6fcff 53,47 59,35 [tête : arête]
E #101428 55,43 56,44 [oeil]
E #101428 62,43 63,44 [oeil droit]
E #1b4f6e 55,63 65,73 [logement du coeur]
E #7ff8ff 56,64 64,72 [coeur]
E #e6fcff 58,65 59,66 [point blanc]
T4 #45405f 73,60 86,68 [bras : avant-bras]
P #9ef0f6 84,63 100,68 84,74 [bras : burin]
P #2a8aa6 84,69 100,68 84,74 [bras : ombre du burin]
T1 #e6fcff 85,64 98,67 [bras : arête]
"""

ARM, BACK = (73, 60), (46, 60)
GROUND = 92


def bras(deg, arriere=0):
    return [("bras", turn(ARM, deg)), (("bras arrière", "bras arrière : burin", "bras arrière : arête"), turn(BACK, arriere))]


class Facetteur(Cristalline):
    ID = "facetteur"
    W, H = 120, 96
    BOX = (36, 40, 84, 92)          # x 36..84, y 40..92 : pivot [60, 92]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "tête", "oeil", "oeil droit", "logement du coeur", "coeur", "point blanc", "bras", "bras arrière")

    def rangees(self):
        def marche(k):
            lift = ("pied : gauche", "pied : droit")[k // 3]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))]
                        + bras((-4, 0, 4, 4, 0, -4)[k], (4, 0, -4, -4, 0, 4)[k]),
                        add=[poussiere(50 if k < 3 else 70, GROUND - 1, 3, ROCHE[1])] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-3 * t, moves=bras(-40 * t, 10 * t))

        def frapper(t):
            deg = {0.0: 20, 0.25: 30, 0.5: 28, 0.75: 16, 1.0: 4}[t]
            add = etincelles(QUARTZ_C[0], (100, 74), 5 + 4 * t, 6) if t in (0.25, 0.5) else []
            return dict(dx=round(3 * (1 - t)), tilt=2 if t <= 0.5 else 0, moves=bras(deg, -8), add=add)

        def armer_gerbe(t):
            return dict(moves=bras(-70 * t, 20 * t), cols={"bras : burin": QUARTZ_C[0]} if t >= 0.75 else {})

        def gerbe(t):
            sparks = etincelles(QUARTZ_C[0], (88, 44), 4 + 7 * t, 7, t) + etincelles(LUEUR, (88, 44), 2 + 4 * t, 5)
            return dict(moves=bras(-70 + 50 * t, 20 - 10 * t), add=sparks if t < 1 else [])

        def armer_stalactites(t):
            return dict(dy=-round(2 * t), moves=bras(-95 * t, 60 * t), coeur=1 if t < 0.75 else 2)

        def stalactites(t):
            deg = -95 + 110 * min(1.0, t * 2)
            add = [poussiere(44, GROUND - 1, 5, ROCHE[1]), poussiere(76, GROUND - 1, 5, ROCHE[1])] + \
                etincelles(QUARTZ_C[1], (60, 30), 6 + 8 * t, 8) if t in (0.25, 0.5) else []
            return dict(dy=1 if t in (0.25, 0.5) else 0, moves=bras(deg, -deg * 0.6), add=add)

        def armer_bond(t):
            return dict(moves=[("*", scale((60, GROUND), 1 + 0.04 * t, 1 - 0.1 * t))] + bras(-20 * t, 20 * t))

        def bond(t):
            if t < 0.75:
                return dict(dy=-6 + 4 * t, moves=[("pied", move(0, -3))] + bras(-30, 30),
                            add=[poussiere(48, GROUND - 1, 4, ROCHE[1]), poussiere(72, GROUND - 1, 4, ROCHE[1])] if t == 0 else [])
            return dict(moves=[("*", scale((60, GROUND), 1.05, 0.92))] + bras(14, -14),
                        add=[poussiere(40, GROUND - 1, 6, ROCHE[1]), poussiere(80, GROUND - 1, 6, ROCHE[1])])

        return self.rangs(marche, [("", armer, frapper, "hit"), ("gerbe", armer_gerbe, gerbe, "fire"),
                                   ("stalactites", armer_stalactites, stalactites, "fire"), ("bond", armer_bond, bond, "fire")],
                          cri=lambda k: dict(moves=bras(-50 if 1 <= k <= 4 else 0, 30 if 1 <= k <= 4 else 0)))


emit(Facetteur, __name__)
