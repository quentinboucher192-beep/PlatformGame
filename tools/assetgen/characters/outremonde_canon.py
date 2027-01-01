"""Outremonde, la Cité des engrenages (the creatures of the second wave): le Canon (52x40, box 18x16, flying), a little
hand bell that flies in pairs, tied to its twin by a thread of light (link): a brass bell, its wooden handle up, the double
heart as its clapper in the dark of its mouth. It rings when it dives (coup de clochette). Drawn by the kit om_kit_cite2
(no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
manche : P #6e5a4a 24,13 24,6 28,6 28,13
bout du manche : E #8c7561 23,3 29,7
clochette : P #7d6236 20,22 21,17 23,14 29,14 31,17 32,22
face claire : P #a3854b 20,22 21,17 23,14 24,14 23,22
lueur du réverbère : T1 #e8b878 20,21 21,17
bouche : P #2a2015 22,23 22,21 30,21 30,23
lèvre : T1 #c4a868 19,23 33,23
"""

BELL = lambda lab: True  # noqa: E731


class Canon(Machine):
    ID = "canon"
    W, H = 52, 40
    BOX = (17, 8, 35, 24)           # flying: 14 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (26, 18, 1, 1, 0)
    LAMES = [(1, [(30, 14), (33, 11)], [(31, 14), (32, 9)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (26, 16)
    PIED = (26, 24)
    ECAILLE = (32, 16)

    def repos(self, i):
        return {"tilt": (-4, 0, 4, 0)[i], "center": (26, 6)}

    def pas(self, i):
        return {"tilt": (-6, -3, 0, 6, 3, 0)[i], "center": (26, 6), "dy": (0, -1, -1, 0, 1, 1)[i]}

    def arme(self, g, k):
        return {"tilt": -14 * k, "center": (26, 8)}

    def frappe(self, g, k):
        return {"tilt": 18 * k, "center": (26, 6), "dy": entier(2 * k)}

    def effet(self, g, i):
        return son((30, 22), (5 + 2 * i, 8 + 2 * i), 0, 120, ACIER[4])


emit(Canon, __name__)
