"""Outremonde, les Jardins à l'envers: La Pendeloque (32x40, box 18x26), a fruit hanging from the ceiling: a short stem from the
top of the frame, a leafy cap, a heavy pear-shaped gourd of dew blue, seeds showing through its skin, a sleepy face, an orchid
heart. It hangs still (a flying, stationary creature); it swells and lets fall its heavy seeds, which take root where they land
(enemy shots « mine »). Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #357060 16,0 16,7 [tige]
P #5aa886 9,10 12,7 16,9 20,7 23,10 19,12 13,12 [chapeau]
T1 #9fe0b8 12,9 15,10 [chapeau : reflet]
P #5cc0e0 13,11 19,11 23,20 25,28 21,33 16,34 11,33 7,28 9,20 [fruit]
P #9ff0ff 14,13 18,13 20,20 18,26 13,26 11,20 [fruit : clair]
E #2e7898 10,27 12,29 [graine]
E #2e7898 20,27 22,29 [graine]
E #2e7898 15,30 17,32 [graine]
T1 #140e1c 12,17 14,18 [paupière]
T1 #140e1c 18,18 20,17 [paupière]
E #5e2678 14,20 18,24 [logement du coeur]
E #e07cff 15,21 17,23 [coeur]
E #fbe4ff 15,21 15,21 [point blanc]
"""

TOP = (16, 0)
FRUIT = ("chapeau", "fruit", "graine", "paupière", "logement du coeur", "coeur", "point blanc")


class Pendeloque(Bete):
    ID = "pendeloque"
    REGION = "jardins"
    W, H = 32, 40
    SHIFT = (0, 0)
    BOX = (7, 8, 25, 34)                   # pivot [16, 34]: the fruit's bottom; the stem runs above, to the ceiling
    MARKS = lis(DESSIN)
    COEUR = COEUR

    def rangees(self):
        F = self.f
        sway = lambda d: [(FRUIT + ("tige",), turn(TOP, d))]  # noqa: E731
        swell = lambda k: [(("fruit", "graine"), scale((16, 22), 1.0 + 0.06 * k, 1.0 + 0.04 * k))]  # noqa: E731
        idle = [F(moves=sway(d), add=goutte(26, 30 - 2 * i)) if i < 4 else F(moves=sway(d)) for i, d in enumerate((0, 2, 3, 2, 0, -2, -3, -2))]
        tele = [F(moves=swell(1), coeur=1), F(moves=swell(2), coeur=1), F(moves=swell(3), coeur=2), F(dx=tremble(3, 4), moves=swell(3), coeur=2)]
        drop = lambda k: [Em("#2e7898", 15, 35 + k, 17, 37 + k, "chute")] if k < 3 else []  # noqa: E731
        attack = [F(moves=swell(-1), coeur=2, hide=("graine",), add=drop(0)), F(moves=swell(-1), coeur=1, hide=("graine",), add=drop(2)),
                  F(moves=swell(0))]
        hurt = [F(coeur="h", moves=sway(8), add=miettes("#9ff0ff", [(5, 24), (27, 22)])), F(moves=sway(3))]
        dull = {"fruit": "#2e7898", "fruit : clair": "#5cc0e0", "chapeau": "#357060"}
        death = [F(coeur="h", cols=dull, moves=sway(6)), F(coeur=-1, cols=dull, moves=swell(-1)),
                 F(coeur=-2, cols=dull, moves=swell(-2), add=[fente([(16, 14), (14, 22), (17, 30)])]),
                 F(coeur=-2, cols=dull, moves=swell(-2), keep={"*": 0.5}),
                 self.vide([Tm(2, "#357060", [(16, 0), (16, 7)], "tige")] + poussiere("#5cc0e0", [(13, 37), (19, 37)]))]
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.16, 0.18, 0.18, 0.18]),
            clip("attack", attack, durations=[0.1, 0.12, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Pendeloque, __name__)
