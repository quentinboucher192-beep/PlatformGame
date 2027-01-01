"""Outremonde, La Forge noyée (champion 1) : Le Marteleur (120x92, box 48x48), un martinet de forge qui a appris à marcher.
Une enclume de fonte sur deux pieds trapus, un mât à l'arrière et sa roue à cames, le long manche du marteau couché vers
l'avant, la tête de fer et sa face rougie ; le cœur de braise dans le flanc de l'enclume, des fentes de braise. Ni visage ni
yeux. Il frappe ce qui passe comme il battait le fer ; la voûte retombe en presses à chaque coup. Kit om_kit_forge2."""
from om_kit_forge2 import *  # noqa: F401,F403

DESSIN = """
P #23282e 41,84 40,88 52,88 51,84 [pied : gauche]
P #3b4249 42,74 50,74 50,85 42,85 [pied : gauche, jambe]
P #23282e 67,84 66,88 78,88 77,84 [pied : droit]
P #3b4249 68,74 76,74 76,85 68,85 [pied : droit, jambe]
P #23282e 42,58 48,58 48,40 42,40 [mât]
T1 #5b656e 43,41 43,57 [mât : reflet]
P #3b4249 38,74 82,74 86,68 88,60 78,58 44,58 36,62 34,68 [corps]
P #23282e 82,74 86,68 88,60 84,61 80,70 [corps : ombre]
T2 #5b656e 45,59 78,59 [corps : table]
T1 #87939d 47,59 64,59 [corps : reflet]
T1 #c2481c 39,66 45,71 [fente : gauche]
T1 #c2481c 81,63 84,70 [fente : droite]
T1 #c2481c 70,66 74,72 [fente : milieu]
E #5a1a0c 56,62 64,70 [logement du coeur]
E #ff9a3a 57,63 63,69 [coeur]
E #fff2d0 59,64 60,65 [point blanc]
E #5b656e 39,36 51,48 [roue]
E #87939d 43,40 47,44 [roue : moyeu]
E #23282e 45,37 45,37 [roue : came]
E #23282e 40,42 40,42 [roue : came]
E #23282e 50,42 50,42 [roue : came]
T4 #6e3a3d 45,42 90,46 [bras : manche]
T1 #955851 47,41 88,44 [bras : reflet du manche]
T1 #87939d 60,42 60,47 [bras : bague]
T1 #87939d 75,43 75,48 [bras : bague]
P #3b4249 86,34 100,34 100,54 86,54 [bras : tête]
P #23282e 96,35 100,34 100,54 96,53 [bras : ombre]
T1 #5b656e 87,35 98,35 [bras : reflet]
T2 #ff7a3a 87,53 99,53 [bras : face]
E #87939d 89,38 89,38 [bras : rivet]
E #87939d 96,38 96,38 [bras : rivet]
"""

ARM = (45, 42)
GROUND = 88


def bras(deg):
    return [("bras", turn(ARM, deg))]


class Marteleur(Forgee):
    ID = "marteleur"
    W, H = 120, 92
    BOX = (36, 40, 84, 88)          # x 36..84, y 40..88 : pivot [60, 88]
    MARKS = lis(DESSIN)
    CORPS = ("corps", "fente", "logement du coeur", "coeur", "point blanc", "mât", "roue", "bras")

    def rangees(self):
        def marche(k):
            lift = ("pied : gauche", "pied : droit")[k // 3]
            return dict(tilt=(-1, 0, 1, 1, 0, -1)[k], moves=[(lift, move(0, -2 if k % 3 == 1 else -1 if k % 3 == 0 else 0))] + bras((-3, 0, 3, 3, 0, -3)[k]),
                        add=[poussiere(46 if k < 3 else 72, GROUND - 1)] if k % 3 == 2 else [])

        def armer(t):
            return dict(tilt=-2 * t, moves=bras(-30 * t))

        def frapper(t):
            deg = {0.0: 22, 0.25: 32, 0.5: 32, 0.75: 20, 1.0: 8}[t]
            add = [poussiere(84, GROUND - 1, 5), poussiere(96, GROUND - 1, 4)] + etincelles(LUEUR[0], (90, 80), 8, 6) if t in (0.25, 0.5) else []
            return dict(tilt=1 if t <= 0.5 else 0, moves=bras(deg), add=add)

        def armer_etincelles(t):
            return dict(moves=bras(-8 * t + (1 if t == 1 else 0)), cols={"bras : face": LUEUR[1]} if t >= 0.75 else {})

        def tir(t):
            sparks = etincelles(LUEUR[0], (102, 50), 5 + 6 * t, 6, t) + etincelles(LUEUR[1], (102, 50), 3 + 4 * t, 4)
            return dict(moves=bras(6 - 6 * t), add=sparks if t < 1 else [])

        def armer_bond(t):
            return dict(moves=[("*", scale((60, GROUND), 1 + 0.04 * t, 1 - 0.1 * t))] + bras(-14 * t))

        def bond(t):
            if t < 0.75:
                return dict(dy=-6 + 4 * t, moves=[("pied", move(0, -3))] + bras(-20), add=[poussiere(46, GROUND - 1, 4), poussiere(72, GROUND - 1, 4)] if t == 0 else [])
            return dict(moves=[("*", scale((60, GROUND), 1.04, 0.92))] + bras(10), add=[poussiere(40, GROUND - 1, 5), poussiere(80, GROUND - 1, 5)])

        def armer_martinets(t):
            return dict(moves=bras(-34 * t) + [("roue", turn((45, 42), 90 * t))], tilt=-2 * t)

        def martinets(t):
            deg = {0.0: 24, 0.25: 34, 0.5: 34, 0.75: 22, 1.0: 10}[t]
            add = [anneau((90, GROUND - 2), 10 + 14 * t, LUEUR[0]), poussiere(84, GROUND - 1, 6)] if t in (0.25, 0.5) else []
            return dict(moves=bras(deg), add=add, dy=1 if t in (0.25, 0.5) else 0)

        return self.rangs(marche, [("", armer, frapper, "hit"), ("etincelles", armer_etincelles, tir, "fire"),
                                   ("bond", armer_bond, bond, "fire"), ("martinets", armer_martinets, martinets, "fire")],
                          cri=lambda k: dict(moves=bras(-24 if 1 <= k <= 4 else 0)))


emit(Marteleur, __name__)
