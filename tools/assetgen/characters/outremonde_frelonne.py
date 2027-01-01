"""Outremonde, les Jardins à l'envers (1er janvier): la Frelonne (36x32, box 16x12), a wasp of the greenhouses striped with amber
and night: a slender banded abdomen with its sting, a dark thorax, a head with great amber eyes, two glassy wings beating above.
It dives and stings (it stuns) and fires its dart. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #e8fdff 14,14 10,6 18,10 [aile : gauche]
P #9ff0ff 18,14 20,4 24,10 [aile : droite]
P #2b1d1a 4,20 6,19 6,21 [dard]
E #ffc24a 6,16 18,24 [abdomen]
T1 #2b1d1a 10,16 10,24 [abdomen : rayure]
T1 #2b1d1a 14,16 14,24 [abdomen : rayure]
E #2b1d1a 17,15 24,22 [thorax]
E #2b1d1a 23,14 30,21 [tête]
E #ffc24a 26,15 29,18 [oeil]
T1 #2b1d1a 20,22 18,26 [patte]
T1 #2b1d1a 23,22 24,26 [patte]
E #4a3228 18,17 21,20 [logement du coeur]
E #e07cff 19,18 20,19 [coeur]
E #fbe4ff 19,18 19,18 [point blanc]
"""


class Frelonne(PetiteJardin):
    ID = "frelonne"
    W, H = 48, 32
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (16, 14, 32, 26)                 # pivot [24, 26]
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("dard", "abdomen"), (17, 19))
    TETE = (("tête", "oeil"), (23, 18))
    AILES = (("aile : gauche", "aile : droite"), (18, 14))
    PIED = (18, 24)
    A = "pique"
    SWING = (20, -30)
    TERNE = {"abdomen": "#8a4a1c", "aile": "#5cc0e0"}
    POUSSIERE = poussiere("#ffc24a", [(12, 28), (22, 28)])

    def fx_a(self, k):
        return [Tm(1, "#e8fdff", [(30 + 2 * k, 10 + 4 * i), (33 + 2 * k, 10 + 4 * i)], "sillage") for i in range(2)]


emit(Frelonne, __name__)
