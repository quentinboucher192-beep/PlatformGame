"""Outremonde, les Jardins à l'envers (1er janvier): la Taupine (40x32, box 18x12), a velvet mole: a round body of dark violet
velvet, a pink star-nose, tiny hidden eyes, two great pale shovel-claws forward, clods of earth on its back. It digs, its clod runs
under the floor to Nova; it claws. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
E #321244 10,17 30,30 [corps]
E #5e2678 13,18 22,23 [corps : reflet]
E #6c4c3c 14,14 19,18 [motte]
E #9a7458 20,15 24,18 [motte]
E #ff9cc4 30,22 35,27 [nez]
E #ffe4ee 31,23 32,24 [nez : reflet]
E #140e1c 27,20 28,21 [oeil]
P #c8a888 26,26 34,28 32,31 25,30 [griffe : avant]
T1 #e9e2c4 28,29 33,30 [griffe : avant]
P #c8a888 10,27 16,28 15,31 9,30 [griffe : arrière]
E #321244 17,22 21,26 [logement du coeur]
E #e07cff 18,23 20,25 [coeur]
E #fbe4ff 18,23 18,23 [point blanc]
"""


class Taupine(PetiteJardin):
    ID = "taupine"
    W, H = 52, 32
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (17, 19, 35, 31)                 # pivot [26, 31]
    MARKS = lis(DESSIN)
    ARME = (("griffe : avant",), (28, 26))
    TETE = (("nez", "oeil"), (28, 22))
    PATTES = (("griffe : arrière",), (14, 27))
    PIED = (20, 30)
    A = "griffes"
    SWING = (-25, 30)
    TERNE = {"corps": "#140e1c", "nez": "#8e3460"}
    POUSSIERE = poussiere("#6c4c3c", [(14, 30), (24, 30)])

    def fx_a(self, k):
        return miettes("#9a7458", [(34 + k, 30 - k), (36 + 2 * k, 28 - 2 * k)])


emit(Taupine, __name__)
