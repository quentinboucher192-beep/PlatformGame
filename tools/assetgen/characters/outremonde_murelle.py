"""Outremonde, les Racines suspendues (2.223, les ronces): the Mûrelle (40x36, box 14x14), a bramble blossom that floats under the
vault: five pink petals round a cluster of dark berries, a thorny sepal ring, a short cane hanging below like a tail. It hovers,
then shakes its berries down on Nova (« Grêle de mûres ») — further from the Seuil, a whole downpour of them. Drawn by the kit
om_kit_racines2, as the creatures of the second wave."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #6e1f52 20,24 19,29 21,33 [queue]
P #e9e2c4 18,29 15,28 19,31 [épine de la queue]
P #ffe0f2 20,16 12,9 9,15 14,20 [pétale 1]
P #ffe0f2 20,16 28,9 31,15 26,20 [pétale 2]
P #ffe0f2 20,16 14,22 18,26 21,21 [pétale 3]
P #ffe0f2 20,16 26,22 22,26 19,21 [pétale 4]
P #ff7cc0 20,16 16,6 20,3 24,6 [crête : pétale du haut]
P #2f9a5c 14,16 11,19 16,21 20,22 24,21 29,19 26,16 [sépales]
P #e9e2c4 11,19 8,20 12,21 [épine 1]
P #e9e2c4 29,19 32,20 28,21 [épine 2]
E #6e1f52 15,11 20,16 [mûre 1]
E #6e1f52 20,11 25,16 [mûre 2]
E #6e1f52 17,15 23,20 [mûre 3]
E #c2408c 16,12 18,14 [reflet 1]
E #c2408c 21,12 23,14 [reflet 2]
E #8a4a1c 17,13 23,19 [logement du coeur]
E #ffc24a 18,14 22,18 [coeur]
E #fff2b0 19,15 20,16 [point blanc]
"""

PETALS = ("pétale 1", "pétale 2", "pétale 3", "pétale 4")
TOP = ("crête : pétale du haut",)
BERRIES = ("mûre 1", "mûre 2", "mûre 3", "reflet 1", "reflet 2")
TAIL = ("queue", "épine de la queue")
HUB = (20.0, 16.0)


class Murelle(Bete):
    ID = "murelle"
    W, H = 40, 36
    BOX = (13, 10, 27, 24)             # x 13..27, y 10..24 (the rest drawing moved by SHIFT): pivot [20, 24]
    SHIFT = (0, 2)
    CENTER = (20, 18)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : pétale du haut": [(20, 16), (16, 5), (20, 2), (24, 5)]}

    def rangees(self):
        F = self.f
        open_ = [(PETALS, toward(HUB, -0.12))]
        close = [(PETALS, toward(HUB, 0.25))]
        sway = lambda d: (TAIL, turn((20, 24), d))  # noqa: E731
        idle = [F(), F(dy=-1, moves=open_ + [sway(8)]), F(dy=-1, coeur=1), F(moves=[sway(-8)]), F(dy=1, moves=[sway(-4)])]
        move_ = [F(tilt=6, moves=[sway(-14)]), F(tilt=8, dy=-1, moves=open_ + [sway(-18)]), F(tilt=6, dy=-1),
                 F(tilt=4, moves=close + [sway(-10)]), F(tilt=6, dy=1, moves=[sway(-14)])]
        tele = [F(moves=close), F(moves=close, coeur=1, crete=0.5), F(dy=-1, moves=close + [sway(20)], coeur=2, crete=1),
                F(dy=-1, dx=1, moves=close + [sway(-20)], coeur=2, crete=1, cols={BERRIES[:3]: "#c2408c"})]
        # It throws its petals open and shakes: the berries drop (the engine's rain falls from above Nova).
        attack = [F(dy=1, moves=[(PETALS, toward(HUB, -0.3)), sway(16)], coeur=2, crete=1),
                  F(dy=2, moves=[(PETALS, toward(HUB, -0.3)), sway(-16)], hide=BERRIES[2:3], coeur=1, crete=1),
                  F(dy=1, moves=open_ + [sway(8)], coeur=1, crete=0.5),
                  F()]
        hurt = [F(dx=-2, tilt=-14, coeur="h", moves=close), F(dx=-1, tilt=-6), F()]
        dead = {PETALS + TOP: "#c2408c", "sépales": "#143d2c"}
        death = [F(coeur=1, moves=close, tilt=-10),
                 F(coeur=-1, dy=3, tilt=-24, moves=close, keep={PETALS: 0.6}),
                 F(coeur=-2, dy=7, tilt=-40, cols=dead, hide=PETALS[2:]),
                 F(coeur=-2, dy=11, tilt=-60, cols=dead, hide=PETALS),
                 self.vide([Pm("#c2408c", [(12, 32), (15, 29), (17, 32)], "pétale"), Pm("#c2408c", [(24, 32), (27, 30), (28, 32)], "pétale"),
                            eclat("#6e1f52", (20, 32)), eclat("#e9e2c4", (16, 32), 0.4)]),
                 self.vide([eclat("#6e1f52", (18, 32), -0.3), Pm("#c2408c", [(24, 32), (26, 31), (27, 32)], "pétale")])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.08, 0.12, 0.12, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Murelle, __name__)
