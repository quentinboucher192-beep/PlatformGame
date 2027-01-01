"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Fugue (40x40, box 12x16, flying), a candle
snuffer that slipped out of the chapel: a small steel cone on a long brass stem, the double heart in the dark of its mouth.
It vanishes and reappears elsewhere (teleport) and caps the player with its cone (étouffoir). Drawn by the kit om_kit_cite2
(no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
tige : T1 #a3854b 20,8 24,4
bout de la tige : px #c4a868 25,3
cône : P #5d6b80 15,22 18,10 22,10 25,22
face claire du cône : P #8393a8 15,22 18,10 19,10 17,22
lueur du réverbère : T1 #e8b878 15,21 17,12
bouche : P #1c222c 17,22 17,14 23,14 23,22
bord de la bouche : T1 #a9b6c6 14,23 26,23
"""


class Fugue(Machine):
    ID = "fugue"
    W, H = 40, 40
    BOX = (14, 8, 26, 24)           # flying: 14 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (20, 15, 1, 1, 0)
    LAMES = [(1, [(23, 11), (25, 9)], [(24, 11), (25, 7)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (20, 16)
    PIED = (20, 24)
    ECAILLE = (24, 12)

    def repos(self, i):
        return {"dy": (0, -1, 0, 1)[i]}

    def pas(self, i):
        return {"dy": (0, -1, -1, 0, 1, 1)[i], "tilt": (-3, 0, 3, 3, 0, -3)[i], "center": (20, 8)}

    def arme(self, g, k):
        return {"tilt": -8 * k, "center": (20, 22)}

    def frappe(self, g, k):
        return {"dy": entier(3 * k)}

    def effet(self, g, i):
        return son((20, 26), (5 + 2 * i,), 200, 340, ACIER[4])


emit(Fugue, __name__)
