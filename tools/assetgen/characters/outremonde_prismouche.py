"""Outremonde, les Cavernes de cristal: La Prismouche (32x29, box 18x14), a fly whose wings are two prisms: a small body of amethyst,
two triangular wings of quartz, the near one lit pink where it bends the light, two big dark eyes, a heart of plasma. It bends a beam
that bounces once off the walls (the engine's « prism »). Drawn by the kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
P #2a8aa6 14,12 9,3 18,9 [aile : arrière]
E #3c2470 8,12 20,18 [abdomen]
E #6440a6 9,12 18,16 [abdomen : clair]
T1 #3c2470 10,17 9,21 [patte]
T1 #3c2470 15,18 15,22 [patte : deux]
E #6440a6 18,10 25,17 [tête]
E #101428 21,11 24,14 [oeil]
E #e6fcff 22,11 22,11 [oeil : reflet]
E #5c1450 11,13 15,17 [logement du coeur]
E #f24fc8 12,14 14,16 [coeur]
E #fff0fb 12,14 12,14 [point blanc]
P #4fc8d8 15,11 13,1 23,7 [aile : avant]
P #ff9be6 15,11 19,5 23,7 [aile : avant rose]
T1 #e6fcff 14,9 14,3 [aile : arête]
"""

SHOULDER = (15, 11)
NEARW = ("aile : avant", "aile : avant rose", "aile : arête")
FARW = ("aile : arrière",)
WHITE, PINK = "#e6fcff", "#ff9be6"


class Prismouche(Cristal):
    ID = "prismouche"
    W, H = 32, 29
    SHIFT = (0, 3)
    BOX = (7, 9, 25, 23)                   # x 7..25, y 9..23: pivot [16, 23]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (16, 14)

    def rangees(self):
        F = self.f
        flap = lambda a, b: [(NEARW, turn(SHOULDER, a)), (FARW, turn(SHOULDER, b))]  # noqa: E731
        beats = ((0, 0, 0), (-30, -20, -1), (-55, -40, -1), (-30, -20, 0), (10, 8, 1), (5, 4, 0))
        fly = [F(dy=dy, moves=flap(a, b)) for a, b, dy in beats]
        idle = [F(dy=dy, moves=flap(a * 0.7, b * 0.7), coeur=1 if i == 2 else 0) for i, (a, b, dy) in enumerate(beats)]
        lit = {"aile : avant": PINK}
        tele = [F(tilt=-6, moves=flap(-20, -10), coeur=1), F(tilt=-10, moves=flap(-40, -30), coeur=1, cols=lit),
                F(tilt=-12, moves=flap(-55, -40), coeur=2, cols=lit), F(dx=tremble(3, 4), tilt=-12, moves=flap(-55, -40), coeur=2, cols=lit)]
        attack = [F(tilt=-12, moves=flap(-60, -45), coeur=2, cols=lit, add=[Em(WHITE, 27, 13, 29, 15, "éclat de tir")]),
                  F(tilt=-6, moves=flap(-20, -10), coeur=1, cols=lit), F(moves=flap(10, 6))]
        hurt = [F(dx=-2, coeur="h", moves=flap(-60, -40), add=eclats([WHITE, PINK], [(4, 6), (28, 4)])), F(dx=-1)]
        dull = {"abdomen": "#1c1a2c", "tête": "#3c2470", "aile : avant rose": "#4fc8d8"}
        limp = [(NEARW + FARW, turn(SHOULDER, 50))]
        death = [F(dx=-2, coeur="h", cols=dull, moves=flap(-60, -40)), F(coeur=-1, cols=dull, tilt=40, moves=limp),
                 F(coeur=-2, cols=dull, tilt=90, dy=3, moves=limp), F(coeur=-2, cols=dull, tilt=130, dy=4, moves=limp, keep={"*": 0.5}),
                 self.vide([facette("#4fc8d8", 12, 24), facette(PINK, 20, 24, 0)])]
        return [
            clip("idle", idle, fps=14),
            clip("move", fly, fps=16),
            clip("telegraph", tele, durations=[0.2, 0.22, 0.24, 0.24]),
            clip("attack", attack, durations=[0.2, 0.16, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Prismouche, __name__)
