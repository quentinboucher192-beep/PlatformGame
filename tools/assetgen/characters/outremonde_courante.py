"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Courante (48x36, box 16x10, flying), a closed
pocket-watch case that flies on two fan blades of steel: the brass case shut (no dial), its bow on top, the double heart in
the dark of its half-open lid. It darts about and, when it brushes the player, steals the power it carries (stealPower).
Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pale arrière : P #8393a8 17,11 22,9 24,12 18,13
pale avant : P #a9b6c6 31,12 38,9 38,12 32,14
boîtier : E #7d6236 20,8 30,18
face claire du boîtier : T1 #a3854b 21,11 21,15
lueur du réverbère : T1 #e8b878 20,12 20,14
entrebâillement : P #2a2015 23,10 27,10 28,13 22,13
bélière : E #4f3c22 23,5 27,8
"""

BLADES = ("pale arrière", "pale avant")


class Courante(Machine):
    ID = "courante"
    W, H = 48, 36
    BOX = (16, 8, 32, 18)           # flying: 16 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (25, 10, 1, 1, 0)
    LAMES = [(1, [(28, 8), (30, 6)], [(29, 8), (30, 4)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (25, 12)
    PIED = (25, 18)
    ECAILLE = (30, 10)

    def repos(self, i):
        return {"dy": (0, -1, 0, 1)[i], "moves": [(BLADES, monte((0, 1, 0, -1)[i]))]}

    def pas(self, i):
        return {"dy": (0, -1, -1, 0, 1, 1)[i], "moves": [(BLADES, monte((1, 0, -1, 1, 0, -1)[i]))]}

    def arme(self, g, k):
        return {"tilt": -12 * k, "center": (25, 13), "dx": -entier(1 * k)}

    def frappe(self, g, k):
        return {"tilt": 14 * k, "center": (25, 13), "dx": entier(2 * k)}

    def effet(self, g, i):
        return vitesse(8, 14, (10, 14)) + son((34, 14), (3 + 2 * i,), -60, 60, VIOLET[3])


emit(Courante, __name__)
