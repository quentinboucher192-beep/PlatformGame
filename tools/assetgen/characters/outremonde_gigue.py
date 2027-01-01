"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Gigue (48x36, box 14x16), a brass weight on a
loose spring that bounces: the weight pierced on the dark where the double heart beats, its spring under it, a steel foot.
It bounces on and on, and squeezes its spring to bounce into the player (rebond). Drawn by the kit om_kit_cite2 (no face,
no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pied : P #384353 18,35 19,33 29,33 30,35
ressort 1 : T1 #a9b6c6 19,32 29,30
ressort 2 : T1 #8393a8 19,30 29,28
ressort 3 : T1 #a9b6c6 19,28 29,26
poids : P #7d6236 18,26 18,21 21,19 27,19 30,21 30,26
face claire du poids : P #a3854b 18,26 18,21 21,19 22,19 22,26
lueur du réverbère : T1 #e8b878 18,25 18,22
ajour du poids : P #2a2015 22,25 22,21 27,21 27,25
anneau du haut : E #4f3c22 22,15 26,19
"""

TOP = ("poids", "face claire du poids", "lueur du réverbère", "ajour du poids", "anneau du haut",
       "liseré du cœur", "cœur", "centre du losange", "crête couchée, lame 1")
SPR = ("ressort 2", "ressort 3")


class Gigue(Machine):
    ID = "gigue"
    W, H = 48, 36
    BOX = (17, 20, 31, 36)          # pivot [24, 36]
    DESSIN = DESSIN
    COEUR_AT = (24, 21, 1, 1, 0)
    LAMES = [(1, [(27, 19), (29, 17)], [(28, 19), (29, 15)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (24, 24)
    ECAILLE = (29, 21)

    def squeeze(self, n):
        return [(TOP, monte(n)), (("ressort 3",), monte(n)), (("ressort 2",), monte(entier(n / 2.0)))]

    def repos(self, i):
        return {"moves": self.squeeze((0, 1, 0, -1)[i])}

    def pas(self, i):
        return {"dy": -(0, 3, 5, 5, 3, 0)[i], "moves": self.squeeze((-2, 1, 2, 2, 1, -2)[i])}

    def arme(self, g, k):
        return {"moves": self.squeeze(-entier(3 * k))}

    def frappe(self, g, k):
        return {"dy": -entier(4 * k), "moves": self.squeeze(entier(2 * k))}

    def effet(self, g, i):
        return son((24, 35), (6 + 2 * i,), 200, 340, ACIER[4])


emit(Gigue, __name__)
