"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Gavotte (56x40, box 18x22), the drummer of a
music box that walked out of it: a brass drum on two steel legs, the double heart in the dark of its open side, and in
front of it the cymbal it holds as a shield (frontShield: strike it from behind). It marches, raises its cymbal and brings
it down (coup de cymbale). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
jambe arrière : T2 #384353 25,39 25,32
jambe avant : T2 #5d6b80 31,39 31,32
semelle arrière : T1 #1c222c 23,39 27,39
semelle avant : T1 #384353 29,39 33,39
tambour : P #7d6236 21,33 21,20 35,20 35,33
face claire du tambour : P #a3854b 21,33 21,20 25,20 25,33
lueur du réverbère : T1 #e8b878 21,32 21,21
cercle du haut : T1 #c4a868 21,20 35,20
cercle du bas : T1 #4f3c22 21,33 35,33
flanc ouvert : P #2a2015 26,31 26,22 32,22 32,31
cordage : T1 #4f3c22 26,31 32,22
"""

SHIELD = """
poignée de la cymbale : T1 #384353 35,26 37,26
cymbale : E #8393a8 36,17 42,35
reflet de la cymbale : T1 #a9b6c6 38,20 38,31
bord de la cymbale : T1 #5d6b80 41,20 41,32
"""

CYM = ("poignée de la cymbale", "cymbale", "reflet de la cymbale", "bord de la cymbale")
LEGS = ("jambe arrière", "jambe avant", "semelle arrière", "semelle avant")


class Gavotte(Machine):
    ID = "gavotte"
    W, H = 56, 40
    BOX = (19, 18, 37, 40)          # pivot [28, 40]
    DESSIN = DESSIN
    COEUR_AT = (29, 22, 1, 2, 1)    # in the dark of its open side
    LAMES = [(1, [(30, 19), (33, 16)], [(31, 18), (32, 13)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (28, 24)
    ECAILLE = (34, 22)

    def devant(self):
        return lis(SHIELD)

    def pas(self, i):
        lift = (1, 0, 0, 1, 0, 0)[i]
        legs = ("jambe arrière", "semelle arrière") if i < 3 else ("jambe avant", "semelle avant")
        return {"dy": -lift, "moves": [(legs, monte(lift))]}

    def arme(self, g, k):
        return {"tilt": -4 * k, "moves": [(CYM, enchaine(tourne((36, 26), -30 * k), monte(entier(2 * k))))]}

    def frappe(self, g, k):
        return {"tilt": 4 * k, "moves": [(CYM, enchaine(tourne((36, 26), 30 * k), decale(entier(2 * k), 0)))]}

    def effet(self, g, i):
        return etincelle((47, 34), 2 - i) + son((44, 30), (4 + 2 * i,), -60, 40, ACIER[4])


emit(Gavotte, __name__)
