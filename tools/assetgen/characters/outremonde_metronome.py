"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Métronome (112x96, box 36x60), the beat-keeper of the
whole city: a tall pyramid case of dark wood on a brass plinth and four steel feet, an enamel plaque (no scale, no figure), the
open slot of its front, and the steel rod that swings from its foot with its brass weight; the double heart beats on the rod's
pivot, in the dark of the slot. It swings its rod to strike (coup de balancier), sweeps steel pallets, jumps on the measure and,
at last, beats presto. Drawn by om_kit_cite2."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pied gauche : P #384353 38,95 40,91 45,91 46,95
pied droit : P #384353 66,95 67,91 72,91 74,95
socle de laiton : P #4f3c22 37,92 37,87 75,87 75,92
bord clair du socle : T1 #7d6236 37,87 75,87
caisse de bois, une pyramide : P #6e5a4a 40,88 50,40 62,40 72,88
pan éclairé de la caisse : P #8c7561 40,88 50,40 53,40 46,88
lueur du réverbère : T1 #e8b878 40,87 50,41
chapeau de laiton : P #7d6236 48,41 49,37 63,37 64,41
arête du chapeau : T1 #c4a868 49,37 56,37
fente de la caisse : P #1c222c 51,84 54,46 58,46 61,84
plaque d'émail : P #b9b3a6 44,86 44,82 68,82 68,86
fêlure de la plaque : T1 #4a443f 60,82 61,84 64,84 65,86
"""

TIGE = """
tige d'acier : T2 #8393a8 56,84 56,14
arête de la tige : T1 #a9b6c6 55,80 55,15
masse de laiton : P #a3854b 51,22 61,22 62,31 50,31
ombre de la masse : P #7d6236 57,22 61,22 62,31 57,31
lueur de la masse : T1 #c4a868 51,23 50,30
vis de la masse : px #384353 56,26
"""

ROD = ("tige", "arête de la tige", "masse", "ombre de la masse", "lueur de la masse", "vis de la masse")
PIV = (56.0, 84.0)


class Metronome(Machine):
    ID = "metronome"
    W, H = 112, 96
    BOX = (38, 36, 74, 96)          # pivot [56, 96]
    DESSIN = DESSIN
    COEUR_AT = (56, 64, 2, 3, 1)
    LAMES = [(1, [(62, 52), (68, 60)], [(63, 52), (70, 44)], VIOLET[2], VIOLET[3]),
             (1, [(61, 58), (65, 64)], [(62, 58), (67, 53)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_balayage", "balayage", "pres"), ("telegraph_saut", "saut", "pres"),
              ("telegraph_accelerando", "accelerando", "tir")]
    RESSORT = (56, 38)
    ECAILLES = [(34, 95), (52, 95), (78, 95)]
    ECAILLE = (66, 84)

    def corps(self):
        return lis(TIGE)

    @staticmethod
    def tige(deg):
        return [(ROD, tourne(PIV, deg))]

    def repos(self, i):
        return {"moves": self.tige((-14, -5, 14, 5)[i])}

    def pas(self, i):
        return {"dy": (0, -1, 0, 0, -1, 0)[i], "moves": self.tige((-16, -6, 6, 16, 6, -6)[i])}

    def arme(self, g, k):
        if g in ("attack", "balayage"):
            return {"moves": self.tige(-34 * k), "tilt": -3 * k}
        if g == "saut":
            return {"dy": entier(2 * k), "moves": self.tige(-8 * k)}
        return {"moves": self.tige(-12 * k)}

    def frappe(self, g, k):
        if g == "attack":
            return {"moves": self.tige(38 * k), "tilt": 3 * k}
        if g == "balayage":
            return {"moves": self.tige(42 * k), "tilt": 2 * k}
        if g == "saut":
            return {"dy": -entier(6 * k), "moves": self.tige(10 * k)}
        return {"moves": self.tige(16 * k)}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((92, 40), 3 - i) + son(PIV, (50,), -80, -30, ACIER[4])
        if g == "balayage":
            return son(PIV, (46 - 4 * i, 52 - 4 * i), -110, -40, ACIER[4])
        if g == "saut":
            return son((56, 96), (20 + 4 * i,), 200, 340, ACIER[4])
        return son((62, 22), (6 + 3 * i, 10 + 3 * i), -50, 30)

    def affaisse(self, k):
        return {"dy": entier(k), "moves": self.tige(-24 * k)}

    def chute(self, k):
        return {"tilt": 5 * k, "center": (68, 95), "dy": k, "moves": self.tige(18 * k)}


emit(Metronome, __name__)
