"""Outremonde, les Galeries de poussière: La Poudrille (28x24, box 14x12), a ball of dust and fluff on six legs of thread: a grey-beige
lumpy body with lighter tufts on its back, two cold glowing eyes in front, two dark mandibles, a lavender heart on its flank. It hops;
its bite sticks (the engine slows Nova). Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #4e4540 8,13 5,19 [patte : arrière]
T1 #4e4540 12,14 11,19 [patte : arrière]
T1 #4e4540 15,13 17,19 [patte : arrière]
P #7a6c5c 5,10 3,7 6,8 6,5 9,7 10,3 12,6 15,4 15,7 18,6 18,9 20,11 17,15 8,15 4,13 [corps]
E #9c8c78 6,7 17,14 [corps : pelage]
P #c4b49a 8,7 10,5 11,7 13,5 14,7 16,6 15,9 9,9 [corps : touffes]
T1 #e6dccb 10,6 11,6 [corps : reflet]
E #4e4540 8,10 11,13 [logement du coeur]
E #c8d0ff 9,11 10,12 [coeur]
E #eef0ff 9,11 9,11 [point blanc]
E #eef0ff 15,9 16,10 [oeil]
E #1a1820 16,10 16,10 [oeil : pupille]
T1 #4e4540 18,11 19,13 [mandibule]
T1 #7a6c5c 9,14 7,19 [patte : avant]
T1 #7a6c5c 13,14 13,19 [patte : avant]
T1 #7a6c5c 16,14 19,19 [patte : avant]
"""

FEET = (12, 19)
BODY = ("corps", "logement du coeur", "coeur", "point blanc", "oeil", "mandibule")
LEGS = ("patte",)
PALE, DUSTY, DARK = "#e6dccb", "#9c8c78", "#4e4540"


class Poudrille(Bete):
    ID = "poudrille"
    REGION = "galeries"
    W, H = 28, 24
    SHIFT = (2, 4)                         # room for the hop and the lunge: the drawing moved in its frame
    BOX = (7, 12, 21, 24)                  # x 7..21, y 12..24: pivot [14, 24]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        body = lambda sx, sy: [(BODY, scale(FEET, sx, sy))]  # noqa: E731
        lift = lambda dy: [(BODY, move(0, dy))]  # noqa: E731
        tuck = lambda k: [(LEGS, toward((12, 13), k))]  # noqa: E731
        blink = [(("oeil",), scale((16, 10), 1.0, 0.4))]
        idle = [F(), F(moves=body(1.03, 0.97)), F(moves=body(1.05, 0.95), coeur=1), F(moves=body(1.03, 0.97)), F(moves=blink), F()]
        hop = [F(moves=body(1.08, 0.9)), F(dy=-2, moves=body(0.96, 1.06) + tuck(0.2)), F(dy=-4, moves=tuck(0.35)),
               F(dy=-4, moves=tuck(0.35)), F(dy=-2, moves=body(0.98, 1.03) + tuck(0.2)), F(moves=body(1.1, 0.88))]
        tele = [F(moves=body(1.08, 0.92), coeur=1), F(dx=-1, moves=body(1.12, 0.86), coeur=1), F(dx=-1, moves=body(1.14, 0.84), coeur=2),
                F(dx=tremble(3, 4) - 1, moves=body(1.14, 0.84), coeur=2)]
        bite = [(("mandibule",), chain(move(1, 0), turn((18, 12), -30)))]
        attack = [F(dx=2, dy=-1, moves=body(0.92, 1.06) + bite, coeur=2), F(dx=2, moves=bite, coeur=1, add=nuage(PALE, (20, 13), 2)),
                  F(dx=1), F()]
        hurt = [F(dx=-2, coeur="h", moves=body(1.06, 0.94), add=miettes(PALE, [(3, 8), (6, 5)])), F(dx=-1)]
        dull = {"corps": "#7a6c5c", "corps : pelage": "#7a6c5c", "corps : touffes": DUSTY, "oeil": "#5a5c8c"}
        sink = lambda k: [(BODY + LEGS, scale(FEET, 1.0 + 0.1 * k, 1.0 - 0.2 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sink(1)), F(coeur=-2, cols=dull, moves=sink(2), keep={"patte": 0.5}),
                 F(coeur=-2, cols=dull, moves=sink(3), keep={"*": 0.45}, add=nuage(DUSTY, (12, 16), 3)),
                 self.vide(poussiere(DUSTY, [(7, 19), (12, 18), (17, 19)]) + poussiere(PALE, [(10, 17), (15, 18)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", hop, fps=12, events=[(0, "footstep"), (5, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.12, 0.11]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.14, 0.3]),
        ]


emit(Poudrille, __name__)
