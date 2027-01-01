"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Chaconne (72x36, box 30x16), a long carriage of
armour plates on small wheels: three enamel plates overlap on its back from the front, and at its rear, where the plates
stop, the dark gap where the double heart beats (armorPlates, weakBack: strike it from behind). It rolls along and rams
with its front plate (coup d'étrave). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
roue arrière : E #1c222c 23,30 29,36
roue du milieu : E #1c222c 33,30 39,36
roue avant : E #1c222c 43,30 49,36
moyeux : px #5d6b80 26,33 36,33 46,33
châssis : P #384353 21,32 21,26 51,26 51,32
lueur du réverbère : T1 #e8b878 21,31 21,27
creux de la poupe : P #1c222c 22,31 22,22 30,22 30,31
plaque 1 : P #9d978c 29,26 30,21 39,20 40,26
plaque 2 : P #b9b3a6 37,26 38,20 46,20 48,26
plaque 3 : P #cbc6ba 45,26 46,21 51,22 53,26
bord des plaques : T1 #726d66 29,26 53,26
fêlure : T1 #3d3a38 41,21 42,24
étrave : P #5d6b80 51,32 51,24 55,27 55,32
"""

FRONT = ("plaque 3", "étrave")


class Chaconne(Machine):
    ID = "chaconne"
    W, H = 72, 36
    BOX = (21, 20, 51, 36)          # pivot [36, 36]
    DESSIN = DESSIN
    COEUR_AT = (26, 22, 1, 2, 0)    # in the dark of the stern, where no plate covers it
    LAMES = [(1, [(33, 20), (35, 17)], [(34, 20), (35, 15)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (26, 24)
    ECAILLES = [(18, 35), (54, 35)]
    ECAILLE = (44, 20)

    def pas(self, i):
        return {"dy": (0, 0, -1, 0, 0, -1)[i]}

    def arme(self, g, k):
        return {"dx": -entier(2 * k), "tilt": -3 * k, "center": (22, 35)}

    def frappe(self, g, k):
        return {"dx": entier(3 * k), "moves": [(FRONT, decale(entier(2 * k), 0))]}

    def effet(self, g, i):
        return etincelle((60, 29), 2 - i) + vitesse(12, 18, (24, 28))


emit(Chaconne, __name__)
