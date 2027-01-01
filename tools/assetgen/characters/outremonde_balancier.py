"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Balancier (112x96, box 52x60), the coin press of
the old mint: a plinth of cast iron, two steel columns under an arched crosshead, a screw that climbs out of it and, over
all, the long brass beam with its two heavy balls; the ram that strikes the coins carries the double heart in its dark
window. It walks on its plinth, lifts its ram and strikes (coup de balancier), spins its beam to fling the blanks it
struck (flans), presses down with all its weight (presses) and shakes the floor until the coins rain (pluie). Drawn by
the kit om_kit_cite2 (no face, no dial, no teeth: the light of the street lamp on the rear edges)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
patin arrière : P #384353 30,95 32,91 44,91 46,95
patin avant : P #384353 66,95 68,91 80,91 82,95
socle de fonte : P #384353 28,91 28,84 84,84 84,91
bord clair du socle : T1 #5d6b80 28,84 84,84
rivets du socle : px #1c222c 32,88 44,88 68,88 80,88
enclume, le coin dormant : P #4f3c22 46,84 46,78 66,78 66,84
bord de l'enclume : T1 #a3854b 46,78 66,78
colonne gauche : P #5d6b80 36,84 36,50 43,50 43,84
colonne droite : P #384353 69,84 69,50 76,50 76,84
arête de la colonne gauche : T1 #8393a8 37,83 37,51
lueur du réverbère : T1 #e8b878 36,83 36,51
arête de la colonne droite : T1 #5d6b80 70,83 70,51
traverse : P #5d6b80 33,52 33,46 40,42 72,42 79,46 79,52
face éclairée de la traverse : P #8393a8 33,52 33,46 40,42 48,42 48,52
lueur de la traverse : T1 #e8b878 33,51 33,47
ombre de la traverse : T1 #384353 33,52 79,52
rivets de la traverse : px #384353 38,48 74,48
vis : P #7d6236 53,42 53,27 59,27 59,42
filets de la vis : T1 #4f3c22 53,31 59,33
filets de la vis 2 : T1 #4f3c22 53,35 59,37
filets de la vis 3 : T1 #4f3c22 53,39 59,41
lueur de la vis : T1 #c4a868 54,28 54,41
fléau : P #7d6236 20,28 20,25 92,25 92,28
dessus du fléau : T1 #c4a868 20,25 92,25
moyeu du fléau : P #a3854b 51,30 51,23 61,23 61,30
boule arrière : E #7d6236 10,20 24,34
lueur de la boule arrière : T1 #e8b878 12,23 12,30
boule avant : E #4f3c22 88,20 102,34
reflet de la boule avant : T1 #a3854b 91,22 96,22
coulisseau : P #5d6b80 46,68 46,53 66,53 66,68
arête du coulisseau : T1 #8393a8 47,54 47,67
fenêtre du coulisseau : P #1c222c 50,67 50,55 62,55 62,67
frappe du coulisseau : P #4f3c22 48,72 48,68 64,68 64,72
bord de la frappe : T1 #a3854b 48,72 64,72
"""

BEAM = ("fléau", "dessus du fléau", "moyeu du fléau", "boule arrière", "lueur de la boule arrière", "boule avant",
        "reflet de la boule avant")
RAM = ("coulisseau", "arête du coulisseau", "fenêtre du coulisseau", "frappe du coulisseau", "bord de la frappe",
       "liseré du cœur", "cœur", "centre du losange")
TOP = lambda lab: not lab.startswith(("patin", "socle", "bord clair du socle", "rivets du socle", "enclume", "bord de l'enclume"))  # noqa: E731
HUB = (56.0, 26.0)


class Balancier(Machine):
    ID = "balancier"
    W, H = 112, 96
    BOX = (30, 36, 82, 96)          # pivot [56, 96]
    DESSIN = DESSIN
    COEUR_AT = (56, 55, 2, 3, 1)    # in the dark window of the ram
    LAMES = [(1, [(64, 22), (70, 16)], [(65, 21), (68, 12)], VIOLET[2], VIOLET[3]),
             (1, [(62, 21), (66, 15)], [(62, 20), (62, 13)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_flans", "flans", "tir"), ("telegraph_presses", "presses", "pres"),
              ("telegraph_pluie", "pluie", "pres")]
    RESSORT = (56, 44)
    ECAILLES = [(26, 95), (40, 95), (86, 95)]
    ECAILLE = (78, 46)

    @staticmethod
    def fleau(deg, ram=0):
        return [(BEAM, tourne(HUB, deg)), (RAM, monte(ram))]

    def repos(self, i):
        return {"moves": self.fleau((0, 2, 0, -2)[i])}

    def pas(self, i):
        return {"dy": (0, -1, 0, 0, -1, 0)[i], "moves": self.fleau((3, 1, -1, -3, -1, 1)[i])}

    def arme(self, g, k):
        if g == "attack":   # the ram drawn up, the beam wound back
            return {"moves": self.fleau(-10 * k, entier(4 * k))}
        if g == "flans":
            return {"moves": self.fleau(-14 * k, entier(1 * k))}
        if g == "presses":
            return {"moves": self.fleau(8 * k, entier(3 * k)) + [(TOP, monte(entier(2 * k)))]}
        return {"dy": entier(2 * k), "moves": self.fleau(-6 * k, entier(2 * k))}

    def frappe(self, g, k):
        if g == "attack":
            return {"moves": self.fleau(14 * k, -entier(6 * k))}
        if g == "flans":
            return {"moves": self.fleau(18 * k)}
        if g == "presses":
            return {"moves": self.fleau(-6 * k, -entier(6 * k)) + [(TOP, monte(-entier(2 * k)))]}
        return {"dy": -entier(2 * k), "moves": self.fleau(8 * k, -entier(4 * k))}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((56, 80), 3 - i) + son((56, 80), (10 + 3 * i,), 190, 350, ACIER[4])
        if g == "flans":
            return son((96, 27), (6 + 3 * i, 10 + 3 * i), -70, 30)
        if g == "presses":
            return son((56, 95), (24 + 4 * i,), 200, 340, ACIER[4])
        return son((56, 95), (16 + 4 * i, 22 + 4 * i), 195, 345, ACIER[4])

    def affaisse(self, k):
        return {"dy": entier(k), "moves": self.fleau(-8 * k, -entier(2 * k))}

    def chute(self, k):
        return {"tilt": 5 * k, "center": (80, 95), "dy": 2 * k, "moves": self.fleau(10 * k, -entier(3 * k))}


emit(Balancier, __name__)
