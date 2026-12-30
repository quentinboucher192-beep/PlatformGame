"""Outremonde, les Jardins à l'envers: La Ressorelle (34x38, box 18x22), a spring-flower: a wide rose corolla for a head (its top
is a spring: Nova bounces off it, very high), a coiled green stem for a body that squashes and stretches, two leaf feet, two eyes
in the heart of the flower, an orchid heart in the coil. It hops; it leaps on Nova. Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #357060 17,9 17,5 15,3 [tige]
P #357060 8,31 13,28 16,31 [pied : gauche]
P #357060 26,31 21,28 18,31 [pied : droit]
T2 #5aa886 17,30 13,27 21,24 13,21 21,18 17,16 [ressort]
T1 #9fe0b8 14,27 19,24 [ressort : reflet]
P #d8608e 6,13 9,9 14,10 17,7 20,10 25,9 28,13 24,16 10,16 [corolle]
P #ff9cc4 9,12 12,10 17,9 22,10 25,12 22,14 12,14 [corolle : clair]
T1 #ffe4ee 11,11 15,10 [corolle : bord]
E #8e3460 13,11 21,15 [coeur de fleur]
E #140e1c 14,12 15,13 [oeil : gauche]
E #140e1c 19,12 20,13 [oeil : droit]
E #5e2678 15,20 19,24 [logement du coeur]
E #e07cff 16,21 18,23 [coeur]
E #fbe4ff 16,21 16,21 [point blanc]
"""

FOOT = (17, 31)
TOP = ("tige", "corolle", "coeur de fleur", "oeil")
COIL = ("ressort",)
HEART = ("logement du coeur", "coeur", "point blanc")


class Ressorelle(Bete):
    ID = "ressorelle"
    REGION = "jardins"
    W, H = 34, 38
    SHIFT = (0, 4)                         # room for the stretched coil
    BOX = (8, 13, 26, 35)                  # pivot [17, 35]
    MARKS = lis(DESSIN)
    COEUR = COEUR

    def rangees(self):
        F = self.f

        def spring(k):  # k < 0 squashed, k > 0 stretched: the coil scales, the head rides on it
            sy = 1.0 + 0.25 * k
            return [(COIL, scale(FOOT, 1.0 - 0.08 * k, sy)), (HEART, move(0, round(-9 * 0.25 * k))), (TOP, move(0, round(-15 * 0.25 * k)))]
        idle = [F(moves=spring(0), add=goutte(27, 6)), F(moves=spring(-0.4), add=goutte(27, 4)), F(moves=spring(-0.6), coeur=1, add=goutte(27, 2)),
                F(moves=spring(-0.2))]
        hop = [F(moves=spring(-0.8)), F(moves=spring(0.8)), F(moves=spring(0.4)), F(moves=spring(0)), F(moves=spring(-0.6))]
        tele = [F(moves=spring(-0.8), coeur=1), F(moves=spring(-1.2), coeur=1), F(moves=spring(-1.4), coeur=2),
                F(dx=tremble(3, 4), moves=spring(-1.4), coeur=2)]
        attack = [F(moves=spring(1.2), coeur=2), F(moves=spring(0.8), coeur=1), F(moves=spring(-0.4))]
        hurt = [F(dx=-2, coeur="h", moves=spring(-0.6), add=miettes("#ff9cc4", [(4, 10), (30, 8)])), F(dx=-1, moves=spring(-0.2))]
        dull = {"corolle": "#8e3460", "ressort": "#357060", "coeur de fleur": "#4c1a38"}
        sag = lambda k: spring(-0.5 * k) + [(TOP, turn((17, 16), 20 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sag(1)), F(coeur=-2, cols=dull, moves=sag(2)),
                 F(coeur=-2, cols=dull, moves=sag(3), keep={"*": 0.5}),
                 self.vide(poussiere("#d8608e", [(11, 30), (21, 30)]) + poussiere("#5aa886", [(16, 29)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", hop, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.16, 0.14]),
            clip("attack", attack, durations=[0.12, 0.14, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Ressorelle, __name__)
