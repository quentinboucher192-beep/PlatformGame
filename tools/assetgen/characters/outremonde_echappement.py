"""Outremonde, la Cité des engrenages (the bosses of the second wave): L'Échappement (104x84, box 52x48), the anchor of the
great clock that escaped its wheel: a steel anchor with two curved arms ending in brass pallets, a fork that climbs from its
dark hub where the double heart beats, the whole standing on a short pillar and a foot of cast iron. It rocks from pallet
to pallet, strikes with a pallet (coup de palette), steps out of time (pas de côté), throws its pallets (palettes) and
locks the player in the cage of its arms (cage). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth, no wheel: the
light of the street lamp on the rear edges)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pied de fonte : P #1c222c 34,83 36,78 68,78 70,83
bord du pied : T1 #384353 36,78 68,78
pilier : P #384353 48,78 48,62 56,62 56,78
lueur du pilier : T1 #e8b878 48,77 48,63
arête du pilier : T1 #5d6b80 50,77 50,63
bras arrière : P #5d6b80 50,52 30,62 27,70 31,71 34,65 52,57
lueur du bras arrière : T1 #e8b878 29,63 27,69
bras avant : P #384353 54,52 74,62 77,70 73,71 70,65 52,57
arête du bras avant : T1 #5d6b80 56,53 74,62
palette arrière : P #a3854b 25,70 25,75 33,75 33,70
bord de la palette arrière : T1 #c4a868 25,70 33,70
palette avant : P #7d6236 71,70 71,75 79,75 79,70
bord de la palette avant : T1 #a3854b 71,70 79,70
fourchette : P #5d6b80 50,48 50,38 54,38 54,48
cornes de la fourchette : T1 #8393a8 48,37 48,40
cornes de la fourchette 2 : T1 #8393a8 56,37 56,40
dard : T1 #a9b6c6 52,37 52,33
moyeu : E #384353 44,44 60,60
bord du moyeu : T1 #5d6b80 46,47 46,56
creux du moyeu : E #1c222c 47,46 57,58
goupille : px #8393a8 52,60
"""

ANCHOR = lambda lab: not lab.startswith(("pied", "bord du pied", "pilier", "lueur du pilier", "arête du pilier"))  # noqa: E731
PALLETS = ("palette arrière", "bord de la palette arrière", "palette avant", "bord de la palette avant")
HUB = (52.0, 52.0)


class Echappement(Machine):
    ID = "echappement"
    W, H = 104, 84
    BOX = (26, 36, 78, 84)          # pivot [52, 84]
    DESSIN = DESSIN
    COEUR_AT = (52, 46, 2, 3, 1)    # in the dark of the hub
    LAMES = [(1, [(58, 40), (64, 34)], [(59, 39), (62, 30)], VIOLET[2], VIOLET[3]),
             (1, [(56, 39), (60, 33)], [(56, 38), (56, 31)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_pas", "pas", "pres"), ("telegraph_palettes", "palettes", "tir"),
              ("telegraph_cage", "cage", "pres")]
    RESSORT = (52, 50)
    PIED = (52, 83)
    ECAILLES = [(24, 83), (36, 83), (80, 83)]
    ECAILLE = (74, 56)

    @staticmethod
    def ancre(deg):
        return [(ANCHOR, tourne(HUB, deg))]

    def repos(self, i):
        return {"moves": self.ancre((-6, 0, 6, 0)[i])}

    def pas(self, i):
        return {"dy": (0, -1, 0, 0, -1, 0)[i], "moves": self.ancre((-8, -3, 3, 8, 3, -3)[i])}

    def arme(self, g, k):
        if g == "attack":   # rocked back, the front pallet raised
            return {"moves": self.ancre(-14 * k)}
        if g == "pas":
            return {"dy": entier(2 * k), "moves": self.ancre(4 * k)}
        if g == "palettes":
            return {"moves": self.ancre(10 * k) + [(PALLETS, monte(entier(1 * k)))]}
        return {"moves": self.ancre(0) + [(PALLETS, monte(entier(3 * k)))]}

    def frappe(self, g, k):
        if g == "attack":
            return {"moves": self.ancre(18 * k)}
        if g == "pas":
            return {"dx": entier(3 * k), "dy": -entier(3 * k), "moves": self.ancre(-6 * k)}
        if g == "palettes":
            return {"moves": self.ancre(-14 * k)}
        return {"moves": [(PALLETS, monte(-entier(2 * k)))]}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((84, 76), 3 - i) + son(HUB, (28 + 2 * i,), 20, 70, ACIER[4])
        if g == "pas":
            return vitesse(24, 34, (48 - 2 * i, 58 - 2 * i, 68 - 2 * i))
        if g == "palettes":
            return son((82, 64), (6 + 3 * i, 10 + 3 * i), -60, 40)
        return son(HUB, (32 - 4 * i, 38 - 4 * i), 190, 350, VIOLET[3])

    def affaisse(self, k):
        return {"dy": entier(k), "moves": self.ancre(10 * k)}

    def chute(self, k):
        return {"tilt": 7 * k, "center": (64, 83), "dy": k, "moves": self.ancre(14 * k)}


emit(Echappement, __name__)
