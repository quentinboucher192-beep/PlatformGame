"""Outremonde, la Cité des engrenages (the creatures of the second wave): le Soupir (44x36, box 14x12, flying), a small pair
of bellows of leather and brass that sighs along: two boards hinged at the nozzle, the leather between them, the double
heart in the dark of its valve. It fades in and out of sight (phase) and puffs at the player (souffle). Drawn by the kit
om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
planche du haut : P #6e5a4a 15,12 17,9 27,10 29,13
planche du bas : P #4a3c34 15,17 29,16 27,19 17,20
cuir : P #2b2320 16,16 16,13 28,13 28,16
plis du cuir : T1 #4a3c34 19,13 19,16
plis du cuir 2 : T1 #4a3c34 23,13 23,16
lueur du réverbère : T1 #e8b878 15,12 15,16
buse : P #7d6236 28,15 28,13 33,14 33,15
bout de la buse : px #c4a868 33,14
"""

TOP = ("planche du haut", "lueur du réverbère")
BOT = ("planche du bas",)


class Soupir(Machine):
    ID = "soupir"
    W, H = 44, 36
    BOX = (15, 8, 29, 20)           # flying: 14 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (21, 13, 1, 1, 0)
    LAMES = [(1, [(24, 10), (26, 8)], [(25, 10), (26, 6)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "tir")]
    RESSORT = (21, 14)
    PIED = (22, 20)
    ECAILLE = (27, 12)

    def breathe(self, n):
        return [(TOP, monte(n)), (BOT, monte(-n))]

    def repos(self, i):
        return {"dy": (0, -1, 0, 1)[i], "moves": self.breathe((0, 1, 0, -1)[i])}

    def pas(self, i):
        return {"dy": (0, -1, -1, 0, 1, 1)[i], "moves": self.breathe((1, 1, 0, -1, -1, 0)[i])}

    def arme(self, g, k):
        return {"moves": self.breathe(entier(2 * k))}

    def frappe(self, g, k):
        return {"moves": self.breathe(-entier(1 * k)), "dx": -entier(1 * k)}

    def effet(self, g, i):
        return son((34, 14), (2 + 2 * i, 4 + 2 * i), -50, 50, EMAIL[4])


emit(Soupir, __name__)
