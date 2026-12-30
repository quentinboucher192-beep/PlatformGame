"""Outremonde, les Cavernes de cristal: La Géodine (40x28, box 22x18), a geode that walks on four points: a shell of cave rock split
open on its front, amethyst crystals inside round a heart of plasma, one dark eye on the shell. Its first wound lights its fuse: it
glows, shakes and bursts three seconds later, and its sisters near it burst with it (the engine's « fuse », « chain »). Drawn by the
kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
T1 #2e2a44 12,21 10,25 [patte : arrière]
T1 #2e2a44 22,21 21,25 [patte : arrière droite]
P #45405f 6,16 9,10 15,7 22,7 28,11 30,17 27,22 9,22 [coque]
P #625e84 9,11 15,8 21,8 15,11 10,15 [coque : clair]
T1 #8a86a8 10,10 14,8 [coque : arête]
P #3c2470 14,13 25,12 27,17 23,21 13,20 [géode]
P #9468d6 15,20 17,14 19,20 [cristaux : un]
P #c9a2f2 19,20 21,13 23,20 [cristaux : deux]
P #f0dcff 22,20 24,15 26,20 [cristaux : trois]
E #6440a6 18,15 21,18 [logement du coeur]
E #f24fc8 19,16 20,17 [coeur]
E #fff0fb 19,16 19,16 [point blanc]
E #101428 27,13 27,14 [oeil]
T1 #45405f 14,21 13,25 [patte : avant]
T1 #45405f 25,21 26,25 [patte : avant droite]
"""

HIP = (18, 21)
SHELL = ("coque", "géode", "cristaux", "logement du coeur", "coeur", "point blanc", "oeil")
FAR, NEAR = ("patte : arrière", "patte : arrière droite"), ("patte : avant", "patte : avant droite")
LILAC, PALE, ROCKC = "#c9a2f2", "#f0dcff", "#625e84"


class Geodine(Cristal):
    ID = "geodine"
    W, H = 40, 28
    SHIFT = (2, 0)
    BOX = (9, 8, 31, 26)                   # x 9..31, y 8..26: pivot [20, 26]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        step = lambda a: [(FAR, turn(HIP, a)), (NEAR, turn(HIP, -a))]  # noqa: E731
        bob = lambda d: [(SHELL, move(0, d))]  # noqa: E731
        lit = {"cristaux": PALE, "géode": "#6440a6"}
        idle = [F(), F(moves=bob(-1)), F(moves=bob(-1), coeur=1), F()]
        walk = [F(moves=step(a) + bob(-1 if a else 0)) for a in (0, 14, 22, 14, 0, -14, -22, -14)]
        tele = [F(moves=bob(1), coeur=1), F(moves=bob(1), coeur=1, cols=lit), F(moves=bob(-1), coeur=2, cols=lit),
                F(dx=tremble(3, 4), moves=bob(-1), coeur=2, cols=lit)]
        attack = [F(dx=3, tilt=8, coeur=2, cols=lit), F(dx=2, tilt=4, coeur=1), F(dx=1)]
        hurt = [F(dx=-2, coeur="h", cols=lit, add=eclats([LILAC, PALE], [(4, 12), (31, 9)])), F(dx=-1, cols=lit)]
        halves = lambda d, dy: [Moitie((19, 0), (19, 28), -d, -1, about=(19, 25), dy=dy), Moitie((19, 0), (19, 28), d, about=(19, 25), dy=dy)]  # noqa: E731
        dull = {"cristaux": "#6440a6", "coque": "#2e2a44"}
        death = [F(dx=-1, coeur="h", cols=lit, add=[fente([(19, 8), (19, 21)], col="#1c1a2c")]),
                 F(coeur=-1, cols=dull, cut=halves(6, 0)),
                 F(coeur=-2, cols=dull, cut=halves(12, 1), add=etincelles(PALE, (19, 14), 10, n=6)),
                 F(coeur=-2, cols=dull, cut=halves(16, 2), keep={"*": 0.5}),
                 self.vide([facette(LILAC, 10, 25), facette(PALE, 26, 25), facette(ROCKC, 18, 25, 0)])]
        return [
            clip("idle", idle, fps=5),
            clip("move", walk, fps=10, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.14, 0.16, 0.14]),
            clip("attack", attack, durations=[0.06, 0.08, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Geodine, __name__)
