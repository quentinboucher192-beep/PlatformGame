"""Outremonde, les Cavernes de cristal: La Ricochelle (28x24, box 14x14), a marble of quartz that never stops: an octagon of facets,
cyan with one white edge, two small eyes, a heart of plasma in its middle. It bounces off floors, walls and ceilings (the engine's
« bounce »); Nova who lands on its head bounces very high (« bouncyTop »). Drawn by the kit om_kit_cristal."""
from om_kit_cristal import *  # noqa: F401,F403

DESSIN = """
P #2a8aa6 9,6 15,6 19,10 19,16 15,20 9,20 5,16 5,10 [bille]
P #4fc8d8 9,7 15,7 18,10 18,16 15,19 9,19 6,16 6,10 [bille : face]
P #9ef0f6 9,7 12,7 12,13 6,13 6,10 [bille : facette]
T1 #e6fcff 9,7 6,10 [bille : arête]
T1 #2a8aa6 12,7 12,19 [bille : arête du milieu]
T1 #2a8aa6 6,13 18,13 [bille : arête du travers]
E #101428 14,10 14,11 [oeil : gauche]
E #101428 17,10 17,11 [oeil : droit]
E #1b4f6e 10,13 14,17 [logement du coeur]
E #f24fc8 11,14 13,16 [coeur]
E #fff0fb 11,14 11,14 [point blanc]
"""

MID = (12, 13)
WHITE, PALE = "#e6fcff", "#9ef0f6"


class Ricochelle(Cristal):
    ID = "ricochelle"
    W, H = 28, 24
    SHIFT = (2, 0)
    BOX = (7, 6, 21, 20)                   # x 7..21, y 6..20: pivot [14, 20]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        squash = lambda sx, sy: [("*", scale((12, 20), sx, sy))]  # noqa: E731
        idle = [F(), F(moves=squash(1.06, 0.94)), F(coeur=1), F(moves=squash(0.96, 1.04))]
        roll = [F(tilt=45 * i) for i in range(8)]
        tele = [F(moves=squash(1.1, 0.9), coeur=1), F(moves=squash(1.16, 0.84), coeur=1, cols={"bille : arête": "#f24fc8"}),
                F(moves=squash(1.2, 0.8), coeur=2, cols={"bille : arête": "#f24fc8"}),
                F(dx=tremble(3, 4), moves=squash(1.2, 0.8), coeur=2, cols={"bille : arête": "#f24fc8"})]
        attack = [F(dx=3, tilt=30, coeur=2), F(dx=2, tilt=60, coeur=1), F(dx=1, tilt=90)]
        hurt = [F(dx=-2, coeur="h", add=eclats([WHITE, PALE], [(2, 8), (21, 6)])), F(dx=-1)]
        quarters = lambda d: [Moitie((12, 0), (12, 24), -d, -1, about=(12, 19), dy=d // 6), Moitie((12, 0), (12, 24), d, about=(12, 19), dy=d // 6)]  # noqa: E731
        dull = {"bille": "#2a8aa6"}
        death = [F(dx=-1, coeur="h", add=[fente([(12, 7), (12, 19)], col="#1b4f6e")]),
                 F(coeur=-1, cols=dull, cut=quarters(8)),
                 F(coeur=-2, cols=dull, cut=quarters(16), keep={"*": 0.6}),
                 self.vide([facette(PALE, 7, 19), facette(WHITE, 16, 19)])]
        return [
            clip("idle", idle, fps=6),
            clip("move", roll, fps=16),
            clip("telegraph", tele, durations=[0.1, 0.1, 0.1, 0.08]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.08, 0.12, 0.14, 0.3], loop=False),
        ]


emit(Ricochelle, __name__)
