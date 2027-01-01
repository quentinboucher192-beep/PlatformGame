"""Outremonde, La Forge noyée (champion 4) : La Crassière (144x96, box 56x48), un tas de crasse de fonte qui s'est levé :
une motte de scorie bosselée, croûtée de cendre, fendue de laitier rouge, deux bras courts de scorie dont l'un tient une
grande pelle de fer ; trois cheminées de braise fument sur son dos ; le cœur de braise bat au fond d'une fente.
Ni visage ni yeux. Elle pellette, fait jaillir la lave, son laitier roule en ondes. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #45222a 36,96 38,84 46,72 58,60 70,56 82,58 92,66 98,78 100,96 [corps]
P #24131a 100,96 98,78 92,66 88,70 92,84 92,96 [corps : ombre]
P #6e3a3d 44,80 52,68 62,62 72,60 64,66 54,74 48,84 [corps : croûte]
E #857b6a 60,60 68,64 [cendre : 1]
E #857b6a 80,60 88,65 [cendre : 2]
E #cfc6b0 62,60 65,61 [cendre : reflet]
E #857b6a 46,78 52,82 [cendre : 3]
T2 #c2481c 50,88 58,80 62,70 [laitier : gauche]
T2 #c2481c 84,88 88,78 86,68 [laitier : droite]
T1 #ff7a3a 56,82 60,74 [laitier : lueur]
P #45222a 60,60 58,50 62,50 64,58 [cheminée : 1]
P #45222a 72,56 72,44 77,44 77,56 [cheminée : 2]
P #45222a 84,60 86,50 90,52 88,62 [cheminée : 3]
E #ff7a3a 58,48 62,51 [braise : 1]
E #ff7a3a 72,42 77,45 [braise : 2]
E #ff7a3a 86,49 90,52 [braise : 3]
E #24131a 64,70 80,86 [fente]
E #5a1a0c 66,72 78,84 [logement du coeur]
E #ff9a3a 67,73 77,83 [coeur]
E #fff2d0 70,75 71,76 [point blanc]
P #45222a 38,80 30,82 26,88 32,92 40,88 [bras : gauche]
P #6e3a3d 96,72 104,74 110,80 106,84 98,80 [bras : droit]
T3 #4a3228 104,80 112,62 [pelle : manche]
P #5b656e 108,62 116,62 120,48 112,44 104,50 [pelle : fer]
T1 #87939d 110,50 116,48 [pelle : reflet]
P #c2481c 108,60 114,58 116,52 110,52 [pelle : charge]
E #ff7a3a 111,54 113,56 [pelle : braise]
"""

MID = (68, 78)
GROUND = 96
SHOVEL = (106, 80)


def pelle(deg):
    return [(("pelle", "bras : droit"), turn(SHOVEL, deg))]


def fumee(k):
    return [Em(CENDRE[1], 57 - k, 44 - 3 * k, 61 - k, 47 - 3 * k, "fumée"), Em(CENDRE[1], 72 + k, 38 - 3 * k, 76 + k, 41 - 3 * k, "fumée")]


class Crassiere(Forgee):
    ID = "crassiere"
    W, H = 144, 96
    BOX = (40, 48, 96, 96)          # x 40..96, y 48..96 : pivot [68, 96]
    MARKS = lis(DESSIN)
    CORPS = ("cendre", "cheminée", "braise", "fente", "logement du coeur", "coeur", "point blanc", "bras", "pelle")

    def rangees(self):
        def marche(k):
            return dict(tilt=(-2, -1, 0, 2, 1, 0)[k], moves=pelle((-4, 0, 4, 4, 0, -4)[k]),
                        add=[poussiere(44 if k < 3 else 94, GROUND - 1)] if k in (1, 4) else [])

        def armer(t):
            return dict(tilt=-3 * t, moves=pelle(-40 * t))

        def frapper(t):
            deg = {0.0: 30, 0.25: 52, 0.5: 52, 0.75: 30, 1.0: 8}[t]
            add = [poussiere(112, GROUND - 1, 6), anneau((112, GROUND - 2), 6 + 10 * t, LUEUR[0])] if t in (0.25, 0.5) else []
            return dict(tilt=2 if t <= 0.5 else 0, moves=pelle(deg), add=add)

        def armer_eruption(t):
            return dict(moves=[("*", scale((68, GROUND), 1 + 0.04 * t, 1 - 0.06 * t))],
                        cols={"laitier : gauche": LUEUR[0], "laitier : droite": LUEUR[0]} if t >= 0.5 else {})

        def eruption(t):
            gs = gouttes([(58 - 10 * t, 50 - 10 * t), (76, 40 - 14 * t), (90 + 10 * t, 48 - 10 * t)], BRAISE[0]) if t < 1 else []
            return dict(dy=-1 if t < 0.5 else 0, add=gs + fumee(int(2 * t)))

        def armer_pluie(t):
            return dict(moves=pelle(-60 * t), cols={"braise : 1": LUEUR[1], "braise : 2": LUEUR[1], "braise : 3": LUEUR[1]} if t >= 0.75 else {})

        def pluie(t):
            gs = gouttes([(100 + 4 * t, 30 - 12 * t), (110, 24 - 12 * t), (118 - 4 * t, 30 - 12 * t)], LUEUR[0]) if t < 0.75 else []
            return dict(moves=pelle(-60 + 50 * t), add=gs, cols={"pelle : charge": CENDRE[1], "pelle : braise": CENDRE[1]} if t >= 0.25 else {})

        def armer_onde(t):
            return dict(dy=-2 * t, moves=[("*", scale((68, GROUND), 1 - 0.03 * t, 1 + 0.04 * t))])

        def onde(t):
            add = [anneau((68, GROUND - 2), 10 + 30 * t, LUEUR[0] if t < 0.5 else BRAISE[0]), poussiere(40, GROUND - 1, 5), poussiere(96, GROUND - 1, 5)] if t < 1 else []
            return dict(dy=1 if t < 0.5 else 0, moves=[("*", scale((68, GROUND), 1.04, 0.94))] if t < 0.5 else [], add=add)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("eruption", armer_eruption, eruption, "fire"),
                                   ("pluie", armer_pluie, pluie, "fire"), ("onde", armer_onde, onde, "fire")],
                          repos=lambda k: dict(add=fumee(k % 3)),
                          cri=lambda k: dict(moves=pelle(-30 if 1 <= k <= 4 else 0), add=fumee(2)))


emit(Crassiere, __name__)
