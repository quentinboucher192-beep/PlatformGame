"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Tarentelle (60x36, box 22x14, flying), a
spinning spool of the mills that flies on its thread: a wooden spool wound with steel thread, a brass flange on each side,
the double heart in the dark of its bore, and the loose end of its thread trailing. It draws the player towards it by the
thread (pullAura) and spins into them (toupie). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
joue arrière : P #4f3c22 19,20 19,9 23,8 23,21
lueur du réverbère : T1 #e8b878 19,19 19,10
fil enroulé : P #5d6b80 23,19 23,10 37,10 37,19
spires claires : T1 #8393a8 23,12 37,12
spires claires 2 : T1 #8393a8 23,16 37,16
alésage : P #2a2015 27,18 27,11 33,11 33,18
joue avant : P #7d6236 37,21 37,8 41,9 41,20
bord de la joue : T1 #a3854b 38,9 38,20
bout de fil : T1 #a9b6c6 41,14 46,17 44,21
"""

THREAD = ("bout de fil",)


class Tarentelle(Machine):
    ID = "tarentelle"
    W, H = 60, 36
    BOX = (19, 8, 41, 22)           # flying: 12 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (30, 11, 1, 1, 0)
    LAMES = [(1, [(34, 9), (36, 7)], [(35, 9), (36, 5)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (30, 14)
    PIED = (30, 22)
    ECAILLE = (38, 11)

    def repos(self, i):
        return {"dy": (0, -1, 0, 1)[i], "moves": [(THREAD, tourne((41, 14), (0, 8, 0, -8)[i]))]}

    def pas(self, i):
        return {"dy": (0, -1, -1, 0, 1, 1)[i], "moves": [(THREAD, tourne((41, 14), (-10, 0, 10, 10, 0, -10)[i]))]}

    def arme(self, g, k):
        return {"tilt": -10 * k, "center": (30, 14)}

    def frappe(self, g, k):
        return {"tilt": 20 * k, "center": (30, 14), "dx": entier(2 * k)}

    def effet(self, g, i):
        return son((30, 14), (14 + 2 * i,), -40, 60, ACIER[4])


emit(Tarentelle, __name__)
