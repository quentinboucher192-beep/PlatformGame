"""Outremonde, les Jardins à l'envers (1er janvier): la Papillombre (44x36, box 20x14), a moth with wings of dead leaves: four
brown wings veined like leaves, a furry grey-brown body, feathery antennae, two dark eye-spots on its wings. Its powder weighs Nova
down, it dives with its wings closed. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #9a7458 20,16 8,8 4,16 10,22 20,20 [aile : gauche]
P #6c4c3c 20,20 10,22 8,28 18,26 [aile : gauche bas]
T1 #44302c 20,17 8,12 [aile : gauche nervure]
E #281c1e 10,13 13,16 [aile : gauche oeil]
P #9a7458 24,16 36,8 40,16 34,22 24,20 [aile : droite]
P #6c4c3c 24,20 34,22 36,28 26,26 [aile : droite bas]
T1 #44302c 24,17 36,12 [aile : droite nervure]
E #281c1e 31,13 34,16 [aile : droite oeil]
E #c8a888 19,12 25,28 [corps]
T1 #9a7458 19,20 25,20 [corps : anneau]
T1 #c8a888 20,12 16,6 [antenne]
T1 #c8a888 24,12 28,6 [antenne]
E #6c4c3c 20,14 24,18 [logement du coeur]
E #e07cff 21,15 23,17 [coeur]
E #fbe4ff 21,15 21,15 [point blanc]
"""


class Papillombre(PetiteJardin):
    ID = "papillombre"
    W, H = 56, 36
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (18, 14, 38, 28)                 # pivot [28, 28]
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("corps",), (22, 20))
    TETE = (("antenne",), (22, 12))
    AILES = (("aile : gauche", "aile : gauche bas", "aile : gauche nervure", "aile : gauche oeil"), (20, 18))
    PIED = (22, 26)
    A = "pique"
    SWING = (10, -10)
    TERNE = {"aile : gauche": "#44302c", "aile : droite": "#44302c", "corps": "#6c4c3c"}
    POUSSIERE = poussiere("#9a7458", [(16, 32), (28, 32)])

    def fx_a(self, k):
        return miettes("#e9e2c4", [(22 - 4 - 2 * k, 30 + k), (22 + 4 + 2 * k, 30 + k)])


emit(Papillombre, __name__)
