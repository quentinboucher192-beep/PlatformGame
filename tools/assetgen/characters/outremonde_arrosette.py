"""Outremonde, les Jardins à l'envers (1er janvier): l'Arrosette (44x36, box 18x16), an old tin watering can come to life: its
pale blue-grey body walking on its base, a dent, its long spout pointing up with its rose, its handle over its back, two eyes
painted on its side. It waters upward (the rain that rises) and hits with its handle. Drawn by the kit om_kit_jardins
(PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #2e7898 14,18 18,12 26,12 28,18 [anse]
P #5cc0e0 12,18 28,18 30,32 10,32 [corps]
P #9ff0ff 14,20 20,20 20,30 14,30 [corps : clair]
T1 #2e7898 27,20 28,31 [corps : ombre]
T1 #183c58 11,32 29,32 [corps : fond]
T2 #5cc0e0 28,24 36,12 [bec]
E #9ff0ff 34,8 39,12 [bec : pomme]
E #140e1c 16,22 18,24 [oeil]
E #140e1c 21,22 23,24 [oeil]
T1 #2e7898 22,27 25,28 [bosse]
E #183c58 17,25 21,29 [logement du coeur]
E #e07cff 18,26 20,28 [coeur]
E #fbe4ff 18,26 18,26 [point blanc]
"""


class Arrosette(PetiteJardin):
    ID = "arrosette"
    W, H = 56, 36
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (17, 17, 35, 33)                 # pivot [26, 33]
    MARKS = lis(DESSIN)
    ARME = (("anse",), (20, 18))
    TETE = (("bec",), (28, 24))
    PIED = (20, 32)
    A = "anse"
    SWING = (-20, 30)
    TERNE = {"corps": "#2e7898", "bec": "#2e7898"}
    POUSSIERE = poussiere("#5cc0e0", [(14, 32), (24, 32)])

    def fx_a(self, k):
        return miettes("#e8fdff", [(32 + k, 18 - k), (8 - k, 18)])


emit(Arrosette, __name__)
