"""Outremonde, les Cavernes de cristal: Le Drusard (54x41, box 34x30), a heavy druse that walks hunched: a body of cave rock on two
short legs, two big arms of rock, its back a druse of amethyst and quartz points, two small eyes under a brow, a heart of plasma in its
chest. It drinks light: Nova's shots heal it (negative damage multipliers); the blade splits it. Drawn by the kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
T3 #2e2a44 17,28 16,36 [jambe : arrière]
P #6440a6 9,17 7,6 13,14 [druse : un]
P #9468d6 12,14 13,2 17,12 [druse : deux]
P #4fc8d8 16,12 19,1 22,11 [druse : trois]
P #c9a2f2 21,12 25,4 26,13 [druse : quatre]
P #9ef0f6 25,13 30,7 30,15 [druse : cinq]
T1 #e6fcff 18,3 17,9 [druse : reflet]
T1 #f0dcff 13,4 13,9 [druse : reflet lilas]
T3 #2e2a44 10,21 6,30 [bras : arrière]
P #45405f 8,16 14,11 28,11 36,16 38,26 33,31 12,31 7,24 [corps]
P #625e84 10,17 15,12 26,12 19,17 12,22 [corps : clair]
T1 #8a86a8 11,16 15,12 [corps : arête]
P #45405f 32,13 40,14 41,20 35,21 [tête]
T1 #2e2a44 33,15 40,15 [tête : sourcil]
E #101428 36,17 36,18 [oeil : un]
E #101428 39,17 39,18 [oeil : deux]
E #5c1450 23,19 29,25 [logement du coeur]
E #f24fc8 24,20 28,24 [coeur]
E #fff0fb 24,20 24,20 [point blanc]
T3 #45405f 29,29 31,36 [jambe : avant]
T4 #625e84 32,21 40,30 [bras : avant]
E #8a86a8 38,28 43,33 [bras : poing]
"""

HIP = (24, 29)
SHOULDER = (32, 20)
ARM = ("bras : avant", "bras : poing")
BODY = ("druse", "corps", "tête", "oeil", "logement du coeur", "coeur", "point blanc", "bras")
LILAC, PALE, ROCKC = "#c9a2f2", "#9ef0f6", "#625e84"


class Drusard(Cristal):
    ID = "drusard"
    W, H = 54, 41
    SHIFT = (2, 3)
    BOX = (9, 11, 43, 41)                  # x 9..43, y 11..41: pivot [26, 41]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        legs = lambda a: [(("jambe : arrière",), turn(HIP, a)), (("jambe : avant",), turn((30, 29), -a))]  # noqa: E731
        arm = lambda a: [(ARM, turn(SHOULDER, a))]  # noqa: E731
        bob = lambda d: [(BODY, move(0, d))]  # noqa: E731
        idle = [F(), F(moves=bob(1)), F(moves=bob(1), coeur=1), F()]
        walk = [F(moves=legs(a) + bob(0 if a == 0 else -1) + arm(-a * 0.5)) for a in (0, 12, 18, 12, 0, -12, -18, -12)]
        lit = {"druse : trois": "#e6fcff", "druse : cinq": "#e6fcff"}
        tele = [F(moves=arm(-50), coeur=1), F(moves=arm(-100) + bob(-1), coeur=1, cols=lit), F(moves=arm(-140) + bob(-1), coeur=2, cols=lit),
                F(dx=tremble(3, 4), moves=arm(-140) + bob(-1), coeur=2, cols=lit)]
        attack = [F(dx=1, moves=arm(10) + bob(1), coeur=2, add=eclats([ROCKC, LILAC], [(42, 37), (45, 36)])),
                  F(moves=arm(20) + bob(1), coeur=1), F(moves=arm(0))]
        hurt = [F(dx=-2, coeur="h", add=eclats([LILAC, PALE], [(4, 8), (34, 4)])), F(dx=-1)]
        halves = lambda d, dy: [Moitie((24, 0), (24, 38), -d, -1, about=(24, 37), dy=dy), Moitie((24, 0), (24, 38), d, about=(24, 37), dy=dy)]  # noqa: E731
        dull = {"druse": "#3c2470", "corps": "#2e2a44"}
        death = [F(dx=-2, coeur="h", add=[fente([(24, 4), (25, 30)], col="#1c1a2c")]),
                 F(coeur=-1, cols=dull, cut=halves(4, 0)), F(coeur=-2, cols=dull, cut=halves(8, 1)),
                 F(coeur=-2, cols=dull, cut=halves(11, 2), keep={"*": 0.5}),
                 self.vide([facette(LILAC, 14, 37), facette(PALE, 33, 37), facette(ROCKC, 24, 37, 2)])]
        return [
            clip("idle", idle, fps=5),
            clip("move", walk, fps=9, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.2, 0.22, 0.24, 0.2]),
            clip("attack", attack, durations=[0.06, 0.12, 0.2], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Drusard, __name__)
