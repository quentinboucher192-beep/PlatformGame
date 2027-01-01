"""Outremonde, les Jardins à l'envers (1er janvier): la Crapaudine (44x32, box 20x14), a toad covered in moss: a warty olive body,
tufts of bright moss on its back, two golden eyes with black slits, a wide mouth, folded back legs. Its sticky tongue snaps from
afar (it stuns), it leaps and lands with all its weight. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #357060 10,28 14,22 20,17 28,16 34,20 35,27 32,30 12,30 [corps]
P #5aa886 14,24 20,19 28,18 31,22 26,24 18,26 [corps : clair]
E #2f9a5c 16,16 21,20 [mousse]
E #6fd58a 22,14 27,18 [mousse]
E #2f9a5c 12,21 15,24 [verrue]
E #2f9a5c 24,22 26,24 [verrue]
E #ffc24a 28,14 33,19 [oeil]
T1 #140e1c 30,15 30,18 [oeil : fente]
T1 #1e3f3c 28,25 35,25 [bouche]
P #357060 8,30 12,25 16,30 [patte : arrière]
P #357060 30,30 34,28 36,30 [patte : avant]
E #1e3f3c 18,22 22,26 [logement du coeur]
E #e07cff 19,23 21,25 [coeur]
E #fbe4ff 19,23 19,23 [point blanc]
"""


class Crapaudine(PetiteJardin):
    ID = "crapaudine"
    W, H = 56, 32
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (18, 16, 38, 30)                 # pivot [28, 30]
    MARKS = lis(DESSIN)
    ARME = (("bouche",), (28, 25))
    TETE = (("oeil",), (30, 20))
    PATTES = (("patte",), (22, 28))
    PIED = (22, 30)
    A = "saut"
    SWING = (-10, 10)
    TERNE = {"corps": "#1e3f3c", "mousse": "#357060", "oeil": "#8a4a1c"}
    POUSSIERE = poussiere("#357060", [(16, 29), (28, 29)])

    def fx_a(self, k):
        return miettes("#6fd58a", [(8 - k, 30), (38 + k, 30)])


emit(Crapaudine, __name__)
