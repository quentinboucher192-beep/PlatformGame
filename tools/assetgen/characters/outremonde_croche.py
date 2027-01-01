"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Croche (44x44, box 14x18, flying), the hook of
a hoist that flies off with its pulley: a steel pulley block on top, the iron hook hanging under it, the double heart in the
dark of the block. It swings at the player with its hook (coup de crochet) and, broken, lets out the sigh it held (deathSpawn:
a Soupir). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
chape : P #384353 16,17 16,9 28,9 28,17
face claire de la chape : P #5d6b80 16,17 16,9 19,9 19,17
lueur du réverbère : T1 #e8b878 16,16 16,10
réa : P #1c222c 19,16 19,10 25,10 25,16
axe du réa : px #8393a8 25,13
œil du haut : E #384353 20,5 24,9
tige du crochet : T2 #5d6b80 22,17 22,21
crochet : T2 #384353 22,21 20,24 21,26 25,26 27,23
pointe du crochet : px #a9b6c6 27,22
"""

HOOK = ("tige du crochet", "crochet", "pointe du crochet")


class Croche(Machine):
    ID = "croche"
    W, H = 44, 44
    BOX = (15, 8, 29, 26)           # flying: 16 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (22, 10, 1, 1, 0)
    LAMES = [(1, [(26, 9), (28, 7)], [(27, 9), (28, 5)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (22, 12)
    PIED = (22, 26)
    ECAILLE = (27, 11)

    def hook(self, deg):
        return [(HOOK, tourne((22, 17), deg))]

    def repos(self, i):
        return {"dy": (0, -1, 0, 1)[i], "moves": self.hook((-6, 0, 6, 0)[i])}

    def pas(self, i):
        return {"dy": (0, -1, -1, 0, 1, 1)[i], "moves": self.hook((-10, -4, 4, 10, 4, -4)[i])}

    def arme(self, g, k):
        return {"moves": self.hook(30 * k)}

    def frappe(self, g, k):
        return {"moves": self.hook(-40 * k), "dx": entier(1 * k)}

    def effet(self, g, i):
        return son((22, 17), (10 + i,), 60, 130, ACIER[4])


emit(Croche, __name__)
