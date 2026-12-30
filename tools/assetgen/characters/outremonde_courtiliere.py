"""Outremonde, les Jardins à l'envers: La Courtilière (40x26, box 22x14), a mole-cricket that digs under the hanging beds: a long
soil-brown body, a velvet cape on its back, two broad digging claws in front, long feelers, a sprout on its head (it grew from
above), an orchid heart under its cape. It burrows a bump under the ground up to Nova, and a root springs up (the engine's
« tracker »). Drawn by the kit om_kit_jardins."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #9a7458 26,13 33,6 [antenne]
T1 #9a7458 25,13 30,5 [antenne]
T1 #44302c 9,20 7,23 [patte : arrière]
T1 #44302c 14,20 13,23 [patte : arrière]
E #6c4c3c 5,12 26,21 [corps]
P #44302c 7,13 12,9 20,9 24,13 20,16 9,16 [cape]
T1 #9a7458 10,11 18,10 [cape : reflet]
E #9a7458 22,10 30,18 [tête]
T1 #357060 25,10 25,6 23,4 [pousse]
P #5aa886 23,5 20,3 21,6 [pousse : feuille]
E #140e1c 26,12 27,13 [oeil]
P #c8a888 26,17 33,16 34,20 30,22 26,20 [pince]
T1 #9a7458 29,18 33,18 [pince : griffe]
E #5e2678 13,15 18,19 [logement du coeur]
E #e07cff 14,16 17,18 [coeur]
E #fbe4ff 14,16 14,16 [point blanc]
"""

CLAW = ("pince",)
ELBOW = (27, 18)


class Courtiliere(Bete):
    ID = "courtiliere"
    REGION = "jardins"
    W, H = 40, 26
    SHIFT = (1, 2)                         # room for its feelers and its claws
    BOX = (8, 11, 30, 25)                  # pivot [19, 25]
    MARKS = lis(DESSIN)
    COEUR = COEUR

    def rangees(self):
        F = self.f
        dig = lambda d: [(CLAW, turn(ELBOW, d))]  # noqa: E731
        feel = lambda d: [(("antenne",), turn((26, 13), d))]  # noqa: E731
        idle = [F(moves=feel(0), add=goutte(17, 6)), F(moves=feel(-6), add=goutte(17, 4)), F(moves=feel(-10), coeur=1, add=goutte(17, 2)), F(moves=feel(-4))]
        walk = [F(moves=dig(0)), F(moves=dig(-20), dy=0), F(moves=dig(-35)), F(moves=dig(-15))]
        tele = [F(moves=dig(-30), coeur=1), F(moves=dig(-50), coeur=1), F(moves=dig(-30), coeur=2, dy=1), F(dx=tremble(3, 4), moves=dig(-50), coeur=2, dy=1)]
        dirt = lambda k: miettes("#6c4c3c", [(33 + k, 21 - k), (31 + k, 19 - 2 * k)])  # noqa: E731
        attack = [F(moves=dig(20), coeur=2, dy=1, add=dirt(0)), F(moves=dig(-40), coeur=1, add=dirt(1)), F(moves=dig(0))]
        hurt = [F(dx=-2, coeur="h", add=miettes("#9a7458", [(4, 10), (32, 6)])), F(dx=-1)]
        dull = {"corps": "#44302c", "cape": "#281c1e", "tête": "#6c4c3c", "pince": "#9a7458"}
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, tilt=-20), F(coeur=-2, cols=dull, tilt=-25),
                 F(coeur=-2, cols=dull, tilt=-35, keep={"*": 0.5}),
                 self.vide(poussiere("#6c4c3c", [(12, 22), (22, 22)]) + poussiere("#c8a888", [(17, 21)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", walk, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, durations=[0.08, 0.1, 0.16]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Courtiliere, __name__)
