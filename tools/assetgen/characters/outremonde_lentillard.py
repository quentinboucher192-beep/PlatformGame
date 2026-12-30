"""Outremonde, les Cavernes de cristal: Le Lentillard (40x35, box 24x26), a lens set in a mound of cave rock: a big round lens of
quartz ringed in deep teal on its front, a crown of three small crystals on top, a heart of plasma in the rock under the lens. It
gathers the light of the cave, then gives it back in one beam (the engine's « laser », at 15 px from the ground). Drawn by the kit
om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
P #45405f 5,31 7,20 11,12 18,8 25,10 30,16 31,31 [roche]
P #625e84 8,20 12,13 18,9 22,10 16,15 11,22 [roche : clair]
T1 #8a86a8 12,13 17,9 [roche : arête]
P #9468d6 13,9 14,3 16,9 [couronne : un]
P #c9a2f2 16,8 18,1 20,8 [couronne : deux]
P #9468d6 20,9 22,4 23,10 [couronne : trois]
T1 #f0dcff 17,3 17,6 [couronne : reflet]
E #1b4f6e 20,10 33,23 [monture]
E #4fc8d8 22,12 31,21 [lentille]
E #9ef0f6 23,13 28,18 [lentille : clair]
E #e6fcff 23,13 24,14 [lentille : reflet]
E #101428 27,16 28,17 [lentille : pupille]
E #5c1450 10,23 15,28 [logement du coeur]
E #f24fc8 11,24 14,27 [coeur]
E #fff0fb 11,24 11,24 [point blanc]
"""

LENS = ("monture", "lentille")
WHITE, PALE, GLOWC = "#e6fcff", "#9ef0f6", "#7ff8ff"


class Lentillard(Cristal):
    ID = "lentillard"
    W, H = 40, 35
    SHIFT = (1, 3)
    BOX = (7, 9, 31, 35)                   # x 7..31, y 9..35: pivot [19, 35]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        crown = lambda d: [(("couronne",), move(0, d))]  # noqa: E731
        lit = {"lentille": GLOWC, "lentille : clair": WHITE}
        idle = [F(), F(coeur=1), F(moves=crown(1)), F()]
        tele = [F(coeur=1, cols={"lentille": PALE}), F(coeur=1, cols=lit, moves=crown(-1)), F(coeur=2, cols=lit, moves=crown(-1)),
                F(dx=tremble(3, 4), coeur=2, cols=lit, moves=crown(-1))]
        flare = [Em(WHITE, 33, 15, 35, 18, "éclat de tir")]
        attack = [F(coeur=2, cols=lit, add=flare), F(coeur=2, cols=lit), F(coeur=1, cols={"lentille": PALE})]
        hurt = [F(dx=-1, coeur="h", add=eclats([WHITE, PALE], [(3, 12), (33, 7)])), F(dx=1)]
        dull = {"lentille": "#2a8aa6", "lentille : clair": "#4fc8d8", "couronne": "#3c2470"}
        death = [F(dx=-1, coeur="h", add=[fente([(26, 12), (24, 22)], col="#1b4f6e")]),
                 F(coeur=-1, cols=dull),
                 F(coeur=-2, cols=dull, hide=("lentille : reflet", "lentille : pupille"), add=etincelles(PALE, (26, 16), 7, n=6)),
                 F(coeur=-2, cols=dull, hide=LENS + ("lentille : clair", "lentille : reflet", "lentille : pupille", "couronne"),
                   add=[facette(PALE, 30, 31), facette(WHITE, 34, 31, 0)])]
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.24, 0.26, 0.26, 0.24]),
            clip("attack", attack, durations=[0.2, 0.4, 0.2], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.12, 0.14, 0.4], loop=False),
        ]


emit(Lentillard, __name__)
