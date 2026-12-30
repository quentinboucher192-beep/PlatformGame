"""Outremonde, les Galeries de poussière: La Suivante (26x36, box 14x26), a silhouette of dust that will not leave Nova: a tall hooded
shape of grey-violet ash, frayed at the foot, a hollow black face with two cold eyes, two long arms, a lavender heart in its chest.
It comes undone in the dark (its telegraph crumbles it) and is made again just behind Nova (the engine's « blink »), arm swung.
Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #2c2834 9,14 7,19 7,23 [bras : loin]
P #433e4c 8,10 10,4 13,2 16,3 18,7 18,14 19,22 20,28 17,31 15,29 13,31 11,29 9,31 6,28 7,20 7,14 [corps]
P #625c6a 12,4 15,4 17,8 17,20 18,27 15,26 13,14 12,8 [corps : clair]
E #1a1820 13,6 17,11 [visage]
E #eef0ff 14,8 15,9 [oeil]
E #c8d0ff 17,8 17,9 [oeil]
E #2c2834 10,15 13,18 [logement du coeur]
E #c8d0ff 11,16 12,17 [coeur]
E #eef0ff 11,16 11,16 [point blanc]
T1 #8a8490 16,14 20,18 21,22 [bras : près]
E #7a6c5c 5,29 6,30 [poussière]
E #9c8c78 20,30 21,31 [poussière]
"""

FEET = (13, 31)
DUSTY, PALE, ASH = "#9c8c78", "#e6dccb", "#625c6a"


class Suivante(Bete):
    ID = "suivante"
    REGION = "galeries"
    W, H = 26, 36
    SHIFT = (1, 3)
    BOX = (7, 9, 21, 35)                   # x 7..21, y 9..35: pivot [14, 35]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        lean = lambda deg: [("*", turn(FEET, deg))]  # noqa: E731
        hem = lambda dx: [(("corps",), where(lambda x, y: y > 26, move(dx, 0))), (("poussière",), move(-dx, -1))]  # noqa: E731
        arm = lambda deg: [(("bras : près",), turn((16, 14), deg))]  # noqa: E731
        idle = [F(), F(moves=lean(2) + hem(1)), F(moves=lean(3) + hem(1), coeur=1), F(moves=lean(1) + hem(-1)), F(moves=hem(-1))]
        move_ = [F(dy=(0, -1, -1, 0, 1, 1)[i], moves=lean(4) + hem((1, 1, 0, -1, -1, 0)[i])) for i in range(6)]
        tele = [F(moves=arm(-20), coeur=1, keep={"*": 0.85}), F(moves=arm(-35), coeur=1, keep={"*": 0.65}),
                F(moves=arm(-45), coeur=2, keep={"*": 0.45}), F(coeur=2, keep={"*": 0.25}, add=nuage(DUSTY, (13, 20), 4))]
        attack = [F(moves=arm(-50) + lean(-4), coeur=2, keep={"*": 0.6}, add=nuage(DUSTY, (13, 24), 4)),
                  F(dx=2, moves=arm(40) + lean(6), coeur=2), F(dx=1, moves=arm(25) + lean(3), coeur=1), F(moves=arm(5))]
        hurt = [F(dx=-2, coeur="h", moves=lean(-6), add=miettes(PALE, [(4, 10), (6, 6)])), F(dx=-1, moves=lean(-2))]
        dull = {"corps": "#2c2834", "corps : clair": "#433e4c", "oeil": "#5a5c8c", "bras : près": "#433e4c"}
        slump = lambda k: [("*", scale(FEET, 1.0 + 0.15 * k, 1.0 - 0.25 * k))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=slump(1), keep={"*": 0.8}),
                 F(coeur=-2, cols=dull, moves=slump(2), keep={"*": 0.55}), F(coeur=-2, cols=dull, moves=slump(3), keep={"*": 0.3}),
                 self.vide(poussiere(DUSTY, [(8, 31), (13, 30), (18, 31)]) + poussiere(ASH, [(10, 29), (16, 30)]))]
        return [
            clip("idle", idle, fps=5),
            clip("walk", move_, fps=8),
            clip("telegraph", tele, durations=[0.18, 0.2, 0.22, 0.2]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.14], events=[(1, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Suivante, __name__)
