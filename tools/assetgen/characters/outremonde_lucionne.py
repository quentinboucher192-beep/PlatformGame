"""Outremonde, les Jardins à l'envers (1er janvier): la Lucionne (32x32, box 12x12), a green firefly: a small dark body, a great
glowing abdomen of pale green, two little wings, two antennae. Its glows follow it and burn, it lunges as it goes out. Drawn by
the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #e8fdff 14,14 10,8 16,10 [aile : gauche]
P #e8fdff 18,14 20,7 23,12 [aile : droite]
E #7cf0a8 6,14 16,22 [lanterne]
E #eafff4 8,15 12,19 [lanterne : lueur]
E #2b1d1a 15,13 22,20 [corps]
E #2b1d1a 21,12 26,17 [tête]
T1 #2b1d1a 24,12 28,8 [antenne]
E #b9f5a8 23,13 24,14 [oeil]
E #1f6b45 9,17 13,21 [logement du coeur]
E #e07cff 10,18 12,20 [coeur]
E #fbe4ff 10,18 10,18 [point blanc]
"""


class Lucionne(PetiteJardin):
    ID = "lucionne"
    W, H = 44, 32
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (16, 12, 28, 24)                 # pivot [22, 24]
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("lanterne",), (15, 17))
    TETE = (("tête", "antenne", "oeil"), (20, 15))
    AILES = (("aile : gauche", "aile : droite"), (17, 14))
    PIED = (16, 22)
    A = "eclair"
    SWING = (15, -15)
    TERNE = {"lanterne": "#1f6b45", "aile": "#9ff0ff"}
    POUSSIERE = poussiere("#7cf0a8", [(12, 28), (20, 28)])

    def fx_a(self, k):
        return etincelles("#b9f5a8", (11, 18), 6 + 3 * k, 5, 0.4 * k)


emit(Lucionne, __name__)
