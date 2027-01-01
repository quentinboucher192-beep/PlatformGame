"""Outremonde, les Jardins à l'envers (1er janvier): le Chardonnet (36x40, box 16x22), a thistle planted in the earth: a green
stalk with spiny leaves, a round spiny head topped by a violet tuft. It lets its down fly in a fan and its spiny leaves prick
(poison). Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #357060 18,38 18,20 [tige]
P #5aa886 18,32 8,28 12,32 6,34 14,34 [feuille : gauche]
P #5aa886 18,28 28,24 24,28 30,30 22,30 [feuille : droite]
T1 #9fe0b8 17,36 17,22 [tige : reflet]
E #357060 12,14 24,24 [tête]
T1 #1e3f3c 12,19 24,19 [tête : écaille]
T1 #1e3f3c 14,22 22,22 [tête : écaille]
P #a848c8 12,14 14,6 18,10 22,5 24,14 [touffe]
T1 #e07cff 15,8 17,12 [touffe : clair]
T1 #e07cff 21,7 20,12 [touffe : clair]
E #1e3f3c 16,17 20,21 [logement du coeur]
E #e07cff 17,18 19,20 [coeur]
E #fbe4ff 17,18 17,18 [point blanc]
"""


class Chardonnet(PetiteJardin):
    ID = "chardonnet"
    W, H = 48, 44
    SHIFT = (6, 4)                         # room for its strikes and its death
    BOX = (16, 20, 32, 42)                 # pivot [24, 42]
    MARKS = lis(DESSIN)
    ARME = (("feuille : droite", "feuille : gauche"), (18, 30))
    TETE = (("tête", "touffe"), (18, 24))
    PIED = (18, 38)
    A = "epines"
    SWING = (-15, 20)
    TERNE = {"touffe": "#5e2678", "tête": "#1e3f3c", "feuille": "#357060"}
    POUSSIERE = poussiere("#357060", [(14, 37), (22, 37)])

    def fx_a(self, k):
        return [Tm(1, "#e9e2c4", [(18 + (i - 1) * (6 + 3 * k), 5 - k), (18 + (i - 1) * (7 + 3 * k), 3 - k)], "aigrette")
                for i in range(3) if 3 - k > 0]


emit(Chardonnet, __name__)
