"""Outremonde, les Jardins à l'envers (1er janvier): la Vrillette (28x40, box 12x24), a vine tendril hanging from the clods: a
green stem from the ceiling that curls into a spring, two vine leaves, a bunch of acid-green berries at its tip. It lashes whoever
passes under it and drops acid berries. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #357060 14,0 14,10 [tige]
T1 #2f9a5c 14,10 10,14 14,18 18,22 14,26 [vrille]
P #5aa886 14,8 6,6 8,12 [feuille]
P #5aa886 14,12 22,10 20,16 [feuille]
T1 #9fe0b8 8,8 12,10 [feuille : reflet]
E #2fb98a 10,26 15,31 [baie]
E #2fb98a 14,28 19,33 [baie]
E #2fb98a 11,31 16,36 [baie]
E #eafff4 12,27 12,27 [baie : reflet]
E #1e3f3c 11,14 15,18 [logement du coeur]
E #e07cff 12,15 14,17 [coeur]
E #fbe4ff 12,15 12,15 [point blanc]
"""


class Vrillette(PetiteJardin):
    ID = "vrillette"
    W, H = 40, 40
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (14, 12, 26, 36)                  # pivot [20, 36]: its berries; the stem runs above, to the ceiling
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("vrille", "baie"), (14, 10))
    TETE = (("feuille",), (14, 10))
    PIED = (14, 10)
    A = "fouet"
    SWING = (-25, 30)
    TERNE = {"baie": "#1f6b45", "feuille": "#357060"}
    POUSSIERE = poussiere("#2fb98a", [(10, 36), (18, 36)])

    def fx_a(self, k):
        return miettes("#7cf0a8", [(4 + k, 30), (24 - k, 32)])


emit(Vrillette, __name__)
