"""Outremonde, les Galeries de poussière: L'Acarine (30x22, box 12x10), a dust mite as big as a marble: a round swollen body of
pale dust, ringed by a groove, bristling with silk hairs at the back, a small dark head (the capitulum) with two pincers in front,
eight short jointed legs; the lavender heart shines through its back. It never stops hopping (the engine's « hop »), bites
(its bite poisons) and leaps pincers first. Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #7a6c5c 10,17 8,18 7,21 [patte : loin]
T1 #7a6c5c 14,18 13,21 [patte : loin]
T1 #7a6c5c 18,16 21,17 23,20 [patte : loin]
E #9c8c78 7,10 18,19 [corps]
E #c4b49a 7,10 17,17 [corps : dos]
E #e6dccb 9,11 12,12 [corps : reflet]
E #e6dccb 15,12 16,12 [corps : reflet]
T1 #9c8c78 14,11 13,14 13,17 [corps : sillon]
T1 #ddd6ca 7,13 5,11 [soie]
T1 #b8b0a4 7,16 4,15 [soie]
T1 #ddd6ca 10,10 9,8 [soie]
E #7a6c5c 16,13 21,17 [tête]
E #c4b49a 17,14 18,14 [tête : reflet]
T1 #9c8c78 21,15 23,14 [pince]
T1 #9c8c78 21,16 23,17 [pince : bas]
E #1a1820 19,14 19,14 [oeil]
E #34345a 9,12 12,15 [logement du coeur]
E #c8d0ff 10,13 11,14 [coeur]
E #eef0ff 10,13 10,13 [point blanc]
T1 #c4b49a 9,17 6,18 5,21 [patte : près]
T1 #c4b49a 12,18 11,19 10,21 [patte : près]
T1 #c4b49a 15,18 16,19 17,21 [patte : près]
T1 #c4b49a 17,17 20,18 21,21 [patte : près]
"""

UPPER = ("corps", "soie", "tête", "pince", "oeil", "logement du coeur", "coeur", "point blanc")
FEET = (14, 21)


class Acarine(Bete):
    ID = "acarine"
    REGION = "galeries"
    W, H = 30, 22
    BOX = (8, 12, 20, 22)                  # x 8..20, y 12..22: pivot [14, 22]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        down = lambda k: [(UPPER, move(0, k))]  # noqa: E731
        legs = lambda k: [(("patte : près",), move(k, 0)), (("patte : loin",), move(-k, 0))]  # noqa: E731
        tuck = lambda k: [(("patte",), scale(FEET, 1, 1 - 0.3 * k))]  # noqa: E731
        jaws = lambda deg: [(("pince",), turn((21, 15), -deg)), (("pince : bas",), turn((21, 16), 2 * deg))]  # noqa: E731
        lift = lambda deg: [(("tête", "pince", "oeil"), turn((17, 16), -deg))]  # noqa: E731
        idle = [F(), F(moves=legs(1)), F(moves=down(1) + jaws(10), coeur=1), F(moves=down(1)), F(moves=legs(-1)), F()]
        hop = [F(moves=down(1) + tuck(0.5)), F(moves=down(2) + tuck(1)), F(dy=-3, moves=legs(1)), F(dy=-5, moves=tuck(0.5) + jaws(10)),
               F(dy=-3, moves=legs(-1)), F(moves=down(1))]
        tele = [F(moves=down(1) + lift(8), coeur=1), F(moves=down(2) + lift(14) + jaws(20) + tuck(0.5), coeur=1),
                F(moves=down(2) + lift(18) + jaws(30) + tuck(1), coeur=2), F(dx=tremble(3, 4), moves=down(2) + lift(18) + jaws(30) + tuck(1), coeur=2)]
        bite = [F(dx=3, dy=-2, moves=lift(-6) + jaws(-10), coeur=2, add=miettes(DUST[0], [(25, 14), (26, 17)])), F(dx=2, dy=-1, moves=lift(-4), coeur=1),
                F(dx=1, moves=jaws(10), coeur=1), F(moves=down(1))]
        hurt = [F(dx=-2, coeur="h", moves=jaws(20) + legs(1), add=miettes(DUST[0], [(4, 12), (7, 9)])), F(dx=-1)]
        dull = {"corps": "#7a6c5c", "corps : dos": "#9c8c78", "corps : reflet": "#c4b49a", "corps : sillon": "#7a6c5c", "tête": "#4e4540", "patte": "#7a6c5c", "soie": "#b8b0a4"}
        flip = lambda k: [("*", scale((13, 15), 1, 1 - 2 * k))]  # noqa: E731
        death = [F(dx=-1, coeur="h", moves=jaws(20)), F(coeur=-1, cols=dull, tilt=-35, moves=jaws(20) + tuck(0.5)),
                 F(coeur=-2, cols=dull, moves=tuck(1) + flip(1.0)), F(coeur=-2, cols=dull, moves=tuck(1) + flip(1.0), keep={"*": 0.5}),
                 self.vide(poussiere(DUST[2], [(8, 21), (14, 21), (19, 21)]) + poussiere(DUST[0], [(11, 20), (16, 21)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", hop, fps=10, events=[(0, "footstep"), (5, "footstep")]),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.1, 0.12]),
            clip("attack", bite, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Acarine, __name__)
