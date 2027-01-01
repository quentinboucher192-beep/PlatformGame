"""Outremonde, les Jardins à l'envers (1er janvier): la Cocciflore (40x32, box 16x12), a ladybird that walks on its back: its red
dome with orchid spots underneath, its six black legs up in the air, its small black head with white cheeks. It flips itself over
in a leap and throws its spots like seeds. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #140e1c 14,16 12,10 [patte]
T1 #140e1c 20,15 20,9 [patte]
T1 #140e1c 26,16 28,10 [patte]
P #281c1e 11,18 29,18 27,21 13,21 [ventre]
E #d8608e 10,19 30,29 [dôme]
E #ff9cc4 13,20 22,24 [dôme : reflet]
E #140e1c 14,24 17,27 [pois]
E #140e1c 23,23 26,26 [pois]
E #a848c8 19,26 21,28 [pois : orchidée]
E #140e1c 28,18 34,24 [tête]
E #e8fdff 30,19 31,20 [tête : joue]
E #e8fdff 32,21 33,22 [tête : joue]
E #5e2678 17,20 21,24 [logement du coeur]
E #e07cff 18,21 20,23 [coeur]
E #fbe4ff 18,21 18,21 [point blanc]
"""


class Cocciflore(PetiteJardin):
    ID = "cocciflore"
    W, H = 52, 32
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (18, 17, 34, 29)                 # pivot [26, 29]: the top of its dome (it walks on its back)
    MARKS = lis(DESSIN)
    ARME = (("dôme", "pois"), (20, 24))
    TETE = (("tête",), (28, 21))
    PATTES = (("patte",), (20, 18))
    PIED = (20, 29)
    A = "culbute"
    SWING = (-15, 15)
    TERNE = {"dôme": "#8e3460", "pois : orchidée": "#5e2678"}
    POUSSIERE = poussiere("#d8608e", [(14, 28), (24, 28)])

    def fx_a(self, k):
        return miettes("#ff9cc4", [(8 - k, 28), (32 + k, 28)])


emit(Cocciflore, __name__)
