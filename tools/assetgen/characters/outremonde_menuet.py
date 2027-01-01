"""Outremonde, la Cité des engrenages (the creatures of the second wave): le Menuet (48x32, box 16x14), an oil can of the
workshops that trots on two short feet: a round brass can, its spout forward, the double heart in the dark of its filler,
and on its back a wick that burns down when it is struck (fuse: it bursts in sparks). It trots and squirts from its spout
(giclée). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pied arrière : T2 #384353 20,31 20,28
pied avant : T2 #5d6b80 27,31 27,28
burette : E #7d6236 16,17 31,29
face claire : P #a3854b 17,26 17,21 21,19 21,27
lueur du réverbère : T1 #e8b878 16,21 16,25
goulot : P #4f3c22 29,22 36,18 37,19 31,25
bec : px #c4a868 37,18
goulotte : P #2a2015 20,23 20,19 26,19 26,23
mèche : T1 #726d66 19,18 17,14
braise de la mèche : px #e8782a 17,13
"""

SPOUT = ("goulot", "bec")
WICK = ("mèche", "braise de la mèche")


class Menuet(Machine):
    ID = "menuet"
    W, H = 48, 32
    BOX = (16, 18, 32, 32)          # pivot [24, 32]
    DESSIN = DESSIN
    COEUR_AT = (23, 19, 1, 1, 0)
    LAMES = [(1, [(26, 17), (28, 15)], [(27, 17), (28, 13)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "tir")]
    RESSORT = (23, 20)
    ECAILLE = (29, 19)

    def repos(self, i):
        return {"moves": [(("braise de la mèche",), monte((0, 1, 0, 0)[i]))]}

    def pas(self, i):
        lift = (1, 0, 0, 1, 0, 0)[i]
        return {"dy": -lift, "moves": [((("pied arrière",) if i < 3 else ("pied avant",)), monte(lift))]}

    def arme(self, g, k):
        return {"tilt": -6 * k, "center": (22, 31)}

    def frappe(self, g, k):
        return {"tilt": 8 * k, "center": (26, 31), "moves": [(SPOUT, decale(entier(1 * k), 0))]}

    def effet(self, g, i):
        return son((38, 20), (2 + 2 * i, 4 + 2 * i), -50, 50, FEU[3])


emit(Menuet, __name__)
