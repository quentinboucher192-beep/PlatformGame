"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Bourrée (56x28, box 22x10), a snuffbox of
tarnished brass that hops: a flat box on four studs, its lid ajar on the dark where the double heart beats. It hops along,
and when it lands on the player it slams its lid (claquement). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
plots : px #1c222c 19,27 24,27 32,27 37,27
boîte : P #4f3c22 17,27 17,21 39,21 39,27
face claire de la boîte : P #7d6236 17,27 17,21 22,21 22,27
lueur du réverbère : T1 #e8b878 17,26 17,22
filet de la boîte : T1 #a3854b 17,23 39,23
intérieur : P #2a2015 20,21 21,18 37,18 38,21
couvercle : P #7d6236 17,19 19,16 39,16 39,19
dessus du couvercle : T1 #c4a868 19,16 39,16
fermoir : px #c4a868 39,20
"""

LID = ("couvercle", "dessus du couvercle")


class Bourree(Machine):
    ID = "bourree"
    W, H = 56, 28
    BOX = (17, 18, 39, 28)          # pivot [28, 28]
    DESSIN = DESSIN
    COEUR_AT = (30, 18, 1, 1, 0)    # a small heart in the dark under the lid
    LAMES = [(1, [(34, 16), (36, 14)], [(35, 16), (36, 12)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (28, 20)
    ECAILLE = (36, 18)

    def repos(self, i):
        return {"moves": [(LID, monte((0, 1, 0, 0)[i]))]}

    def pas(self, i):   # hops: up, lid open, down
        return {"dy": -(0, 2, 4, 4, 2, 0)[i], "moves": [(LID, enchaine(tourne((17, 18), -(0, 6, 10, 10, 6, 0)[i])))]}

    def arme(self, g, k):
        return {"dy": -entier(3 * k), "moves": [(LID, tourne((17, 18), -20 * k))]}

    def frappe(self, g, k):
        return {"dy": entier(1 * k), "moves": [(LID, monte(-entier(1 * k)))]}

    def effet(self, g, i):
        return son((28, 27), (8 + 2 * i,), 200, 340, ACIER[4])


emit(Bourree, __name__)
