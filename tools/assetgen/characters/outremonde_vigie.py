"""Outremonde, le Ciel des épaves: La Vigie (32x44, box 18x34), the lookout of a wreck who never came down: a stump of mast with
its shrouds, a barrel of a crow's nest bound with iron, and peeping over its rim a sea-green ghost in a black tricorne with a brass
spyglass to its eye. Its heart, a wisp, glows on the front of the barrel. It never moves; its spyglass sweeps a burning beam across
the deck (« laser » with « sweepDegrees »): duck under it or jump over it. Drawn by the kit om_kit_ciel."""
from om_kit_ciel import *  # noqa: F401,F403

DESSIN = """
T1 #b89a72 12,30 7,43 [hauban : gauche]
T1 #b89a72 18,30 23,43 [hauban : droit]
P #5a4434 13,24 17,24 18,43 12,43 [mât]
T1 #86694c 14,25 14,42 [mât : reflet]
E #9ff2e0 9,6 19,16 [tête]
P #343a48 7,9 10,4 18,3 21,8 14,7 [chapeau]
E #10141c 13,10 13,11 [oeil]
P #b88a3a 16,9 27,7 27,11 16,12 [longue-vue]
T1 #fff0b8 18,9 26,8 [longue-vue : reflet]
T1 #7a5626 21,8 21,11 [longue-vue : bague]
E #5ff0d8 27,8 28,10 [lentille]
P #86694c 7,14 23,14 22,25 8,25 [nid]
T1 #b89a72 9,15 21,15 [nid : reflet]
T1 #525a6a 7,16 23,16 [nid : cercle haut]
T1 #525a6a 8,23 22,23 [nid : cercle bas]
E #174a56 12,17 18,22 [logement du coeur]
E #5ff0d8 13,18 17,21 [coeur]
E #e4fff8 13,18 13,18 [point blanc]
"""

HEAD = ("tête", "chapeau", "oeil", "longue-vue", "lentille")
EYE_AT = (14, 10)


class Vigie(Bete):
    ID = "vigie"
    REGION = "ciel"
    W, H = 32, 44
    BOX = (6, 10, 24, 44)                  # x 6..24, y 10..44: pivot [15, 44]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        look = lambda d, dy=0: [(HEAD, chain(turn(EYE_AT, d), move(0, dy)))]  # noqa: E731
        idle = [F(moves=look(d, dy)) for d, dy in ((0, 0), (-4, 0), (-8, 0), (-4, 0), (0, 1), (4, 1), (6, 0), (2, 0))]
        tele = [F(moves=look(-6, -1), coeur=1), F(moves=look(-10, -2), coeur=1, cols={"lentille": "#e4fff8"}),
                F(moves=look(-12, -2), coeur=2, cols={"lentille": "#e4fff8"}),
                F(dx=tremble(3, 4), moves=look(-12, -2), coeur=2, cols={"lentille": "#e4fff8"})]
        attack = [F(moves=look(-10, -2), coeur=2, cols={"lentille": "#e4fff8"}), F(moves=look(0, -2), coeur=2, cols={"lentille": "#e4fff8"}),
                  F(moves=look(10, -2), coeur=1, cols={"lentille": "#e4fff8"})]
        recover = [F(moves=look(6, -1)), F(moves=look(0))]
        hurt = [F(dx=-1, coeur="h", moves=look(10, 2), add=miettes("#9ff2e0", [(4, 6), (25, 4)])), F(moves=look(4, 1))]
        dull = {"tête": "#2a8a88", "nid": "#5a4434", "mât": "#33261e", "longue-vue": "#7a5626", "lentille": "#174a56"}
        sink = lambda k: [(HEAD, move(0, 3 * k))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sink(1)), F(coeur=-2, cols=dull, moves=sink(2)),
                 F(coeur=-2, cols=dull, moves=sink(3), keep={"tête": 0.5, "chapeau": 0.5}),
                 F(coeur=-2, cols=dull, moves=sink(3), keep={"*": 0.5}),
                 self.vide([eclat("#86694c", (10, 43)), eclat("#5a4434", (19, 43), -0.3)] + brume("#9ff2e0", [(14, 30)]))]
        return [
            clip("idle", idle, fps=5),
            clip("telegraph", tele, durations=[0.16, 0.18, 0.2, 0.26]),
            clip("attack", attack, durations=[0.2, 0.25, 0.25]),
            clip("recover", recover, durations=[0.2, 0.24]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.18, 0.3]),
        ]


emit(Vigie, __name__)
