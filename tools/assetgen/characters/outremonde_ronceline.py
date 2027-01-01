"""Outremonde, les Jardins à l'envers (1er janvier): la Ronceline (36x36, box 16x16), a ball of bramble that rolls: a tangle of
green canes, wine-red thorns all round, two small amber eyes deep in it, a red berry. It charges (its thorns poison) and throws
thorns. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
E #357060 10,12 26,28 [boule]
T1 #5aa886 12,16 24,24 [boule : cane]
T1 #5aa886 12,24 22,14 [boule : cane]
T1 #1e3f3c 10,20 26,20 [boule : ombre]
P #8e3460 18,12 18,7 20,12 [épine]
P #8e3460 26,18 31,18 26,20 [épine]
P #8e3460 18,28 18,32 20,28 [épine]
P #8e3460 10,18 5,18 10,20 [épine]
P #8e3460 24,13 28,9 25,15 [épine]
P #8e3460 12,26 8,30 11,25 [épine]
E #ffc24a 20,17 22,19 [oeil]
E #ffc24a 24,17 25,19 [oeil]
E #d8608e 13,14 15,16 [baie]
E #1e3f3c 14,21 18,25 [logement du coeur]
E #e07cff 15,22 17,24 [coeur]
E #fbe4ff 15,22 15,22 [point blanc]
"""


class Ronceline(PetiteJardin):
    ID = "ronceline"
    W, H = 48, 36
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (16, 13, 32, 29)                 # pivot [24, 29]
    MARKS = lis(DESSIN)
    ARME = (("épine",), (18, 20))
    TETE = (("oeil", "baie", "boule"), (18, 20))
    PIED = (18, 28)
    A = "roule"
    SWING = (-30, 45)
    TERNE = {"boule": "#1e3f3c", "épine": "#4c1a38"}
    POUSSIERE = poussiere("#357060", [(12, 28), (22, 28)])

    def fx_a(self, k):
        return miettes("#5aa886", [(6 - k, 28), (4 - k, 26)])


emit(Ronceline, __name__)
