"""Outremonde, La Forge noyée (seigneur 1) : La Coulée-Mère (128x100, box 52x52), la première coulée de la forge levée comme
une femme de lave : une colonne de fonte vive qui monte d'une flaque, des plaques de croûte noire aux épaules et aux flancs,
une tête sans visage coiffée de croûte, deux longs bras qui dégouttent ; le cœur de braise dans sa poitrine. Quand elle
gonfle, la salle se noie. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #c2481c 30,100 34,94 50,92 78,92 96,94 100,100 [flaque]
T1 #ff7a3a 38,96 90,96 [flaque : reflet]
T4 #c2481c 56,60 46,70 42,82 [bras : gauche]
E #c2481c 39,81 46,88 [bras : gauche, main]
P #ff7a3a 50,94 52,80 54,66 58,56 64,50 70,50 76,56 80,66 82,80 84,94 [corps]
P #c2481c 84,94 82,80 80,66 76,56 74,62 76,80 78,94 [corps : ombre]
T1 #ff9a3a 60,80 62,90 [veine]
T1 #ff9a3a 70,78 70,90 [veine]
P #45222a 54,66 58,56 64,52 62,60 58,68 [croûte : épaule gauche]
P #45222a 70,52 76,56 80,66 76,64 72,58 [croûte : épaule droite]
P #24131a 54,82 60,78 62,86 56,88 [croûte : flanc gauche]
P #45222a 74,78 80,80 80,88 74,86 [croûte : flanc droit]
P #ff7a3a 60,52 58,44 62,36 67,32 72,36 74,44 72,52 [tête]
P #45222a 60,44 63,37 67,34 66,40 62,46 [tête : croûte]
T1 #ff9a3a 69,37 72,46 [tête : reflet]
E #5a1a0c 62,64 72,74 [logement du coeur]
E #ff9a3a 63,65 71,73 [coeur]
E #fff2d0 65,66 66,67 [point blanc]
T4 #ff7a3a 78,60 90,66 98,74 [bras : droit]
E #ff7a3a 96,72 104,80 [bras : droit, main]
E #c2481c 100,83 102,86 [bras : droit, goutte]
"""

GROUND = 100
L_ARM, R_ARM = (56, 60), (78, 60)


def bras(g, d):
    return [("bras : gauche", turn(L_ARM, g)), (("bras : droit",), turn(R_ARM, d))]


def flaque(k):
    return [("flaque", scale((65, GROUND), k, 1.0 + (k - 1) * 0.6))]


class CouleeMere(Forgee):
    ID = "coulee_mere"
    W, H = 128, 100
    BOX = (38, 48, 90, 100)         # x 38..90, y 48..100 : pivot [64, 100]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "veine", "croûte", "tête", "logement du coeur", "coeur", "point blanc", "bras")

    def rangees(self):
        def marche(k):
            return dict(moves=bras((-6, 0, 6, 6, 0, -6)[k], (6, 0, -6, -6, 0, 6)[k]) + [("tête", move((0, 1, 0, -1, 0, 0)[k], 0))] + flaque((1.0, 1.04, 1.06, 1.04, 1.0, 0.98)[k]),
                        tilt=(-1, 0, 1, 0, -1, 0)[k])

        def armer(t):
            return dict(tilt=-2 * t, moves=bras(0, -70 * t))

        def frapper(t):
            deg = {0.0: 10, 0.25: 35, 0.5: 40, 0.75: 25, 1.0: 8}[t]
            add = gouttes([(104, 86), (108, 80), (100, 92)], LUEUR[0]) if t in (0.25, 0.5) else []
            return dict(tilt=2 if t <= 0.5 else 0, moves=bras(0, deg), add=add)

        def armer_jets(t):
            return dict(moves=bras(50 * t, -60 * t) + [("tête", move(0, -2 * t))])

        def jets(t):
            gs = gouttes([(38 - 2 * t, 64 - 20 * t), (100 + 4 * t, 52 - 24 * t), (70, 28 - 20 * t)], LUEUR[0]) if t < 0.75 else []
            return dict(moves=bras(50 - 50 * t, -60 + 60 * t), add=gs, dy=-1 if t < 0.5 else 0)

        def armer_maree(t):
            return dict(moves=flaque(1 + 0.15 * t) + bras(20 * t, -20 * t) + [("*", scale((64, GROUND), 1.0, 1 - 0.06 * t))])

        def maree(t):
            k = {0.0: 1.3, 0.25: 1.35, 0.5: 1.3, 0.75: 1.15, 1.0: 1.0}[t]
            vague = [Tm(2, LUEUR[0], [(8, 96), (20, 92), (32, 96)], "vague"), Tm(2, LUEUR[0], [(96, 96), (108, 92), (120, 96)], "vague")] if t < 0.75 else []
            return dict(moves=flaque(k) + bras(-30 * (1 - t), 30 * (1 - t)), add=vague, dy=-2 if t < 0.5 else 0)

        def armer_couronne(t):
            return dict(moves=bras(60 * t, -60 * t))

        def couronne(t):
            ring = [Em(BRAISE[0] if i % 2 else LUEUR[0], 64 + 30 * math.cos(TAU * (i / 5 + t / 3)) - 2, 66 + 24 * math.sin(TAU * (i / 5 + t / 3)) - 2,
                       64 + 30 * math.cos(TAU * (i / 5 + t / 3)) + 2, 66 + 24 * math.sin(TAU * (i / 5 + t / 3)) + 2, "boule") for i in range(5)] if t < 1 else []
            return dict(moves=bras(60 - 40 * t, -60 + 40 * t), add=ring)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("jets", armer_jets, jets, "fire"),
                                   ("maree", armer_maree, maree, "fire"), ("couronne", armer_couronne, couronne, "fire")],
                          repos=lambda k: dict(moves=flaque((1.0, 1.02, 1.04, 1.02, 1.0, 0.99)[k]) + bras((0, 2, 3, 2, 0, -1)[k], (0, -2, -3, -2, 0, 1)[k])),
                          cri=lambda k: dict(moves=bras(50, -50) + flaque(1.1) if 1 <= k <= 4 else []))


emit(CouleeMere, __name__)
