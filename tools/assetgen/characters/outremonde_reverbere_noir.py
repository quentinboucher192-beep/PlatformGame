"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Réverbère noir (80x100, box 32x72), the street lamp
of the dead alley, the only one whose light went dark: a cast-iron base with a swollen foot, a tall fluted post, a ladder
bar, and at its top the lantern of soot-black glass under a hood of steel, where a low gas flame burns over the double
heart. It walks on its foot, swings its lantern (coup de lanterne), throws a beam of its dark light (rayon), breathes a
cloud of burning gas (flamme de gaz) and makes jets of gas spring from the floor (jets). Drawn by the kit om_kit_cite2 (no
face, no dial, no teeth: the light of the other street lamps on the rear edges)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pied de fonte : P #1c222c 26,99 28,92 52,92 54,99
bord du pied : T1 #384353 28,92 52,92
renflement du pied : P #384353 31,92 33,84 47,84 49,92
lueur du pied : T1 #e8b878 31,91 33,85
bague du fût : P #384353 34,84 34,80 46,80 46,84
fût : P #384353 36,80 36,40 44,40 44,80
cannelure claire : T1 #5d6b80 38,79 38,41
cannelure sombre : T1 #1c222c 42,79 42,41
lueur du fût : T1 #e8b878 36,79 36,41
barre d'échelle : T2 #5d6b80 30,48 50,48
bout gauche de la barre : px #8393a8 30,48
bague du haut : P #5d6b80 33,40 33,37 47,37 47,40
porte-lanterne : P #384353 32,37 35,33 45,33 48,37
lanterne : P #22303a 30,33 30,18 50,18 50,33
vitre éclairée : P #3b4f5c 30,33 30,18 34,18 34,33
lueur de la lanterne : T1 #e8b878 30,32 30,19
montants de la lanterne : T1 #1c222c 40,18 40,33
chapeau : P #384353 27,18 40,8 53,18
pan clair du chapeau : P #5d6b80 27,18 40,8 36,18
bord du chapeau : T1 #1c222c 27,18 53,18
bouton du chapeau : E #5d6b80 38,4 42,8
flamme basse : E #a84a1a 36,19 44,25
flamme vive : E #e8782a 38,20 42,24
pointe de la flamme : px #ffb45a 40,20
"""

HEAD = ("porte-lanterne", "lanterne", "vitre éclairée", "lueur de la lanterne", "montants de la lanterne", "chapeau",
        "pan clair du chapeau", "bord du chapeau", "bouton du chapeau", "flamme basse", "flamme vive", "pointe de la flamme",
        "liseré du cœur", "cœur", "centre du losange", "crête couchée, lame 1", "crête couchée, lame 2")
FLAME = ("flamme basse", "flamme vive", "pointe de la flamme")
POST = lambda lab: not lab.startswith(("pied", "bord du pied", "renflement", "lueur du pied"))  # noqa: E731
NECK = (40.0, 40.0)


class ReverbereNoir(Machine):
    ID = "reverbere_noir"
    W, H = 80, 100
    BOX = (24, 28, 56, 100)         # pivot [40, 100]
    DESSIN = DESSIN
    COEUR_AT = (40, 20, 2, 3, 1)    # behind the black glass, under the flame
    LAMES = [(1, [(47, 13), (51, 8)], [(48, 12), (49, 6)], VIOLET[2], VIOLET[3]),
             (1, [(44, 12), (47, 8)], [(44, 11), (44, 7)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_rayon", "rayon", "tir"), ("telegraph_flamme", "flamme", "tir"),
              ("telegraph_jets", "jets", "tir")]
    RESSORT = (40, 36)
    PIED = (40, 99)
    ECAILLES = [(22, 99), (34, 99), (58, 99)]
    ECAILLE = (52, 30)

    @staticmethod
    def tete(deg, flame=0):
        return [(HEAD, tourne(NECK, deg)), (FLAME, monte(flame))]

    def repos(self, i):
        return {"moves": self.tete((0, 1, 0, -1)[i], (0, 1, 0, 0)[i])}

    def pas(self, i):
        lift = (1, 0, 0, 1, 0, 0)[i]
        return {"moves": [(POST, monte(lift))] + self.tete((3, 1, -1, -3, -1, 1)[i])}

    def arme(self, g, k):
        if g == "attack":   # the lantern drawn back on its neck
            return {"tilt": -5 * k, "center": (40, 99), "moves": self.tete(-14 * k)}
        if g == "rayon":
            return {"moves": self.tete(-6 * k, entier(2 * k))}
        if g == "flamme":
            return {"moves": self.tete(8 * k, entier(3 * k))}
        return {"dy": entier(2 * k), "moves": self.tete(0, entier(2 * k))}

    def frappe(self, g, k):
        if g == "attack":
            return {"tilt": 5 * k, "center": (40, 99), "moves": self.tete(15 * k)}
        if g == "rayon":
            return {"moves": self.tete(10 * k, entier(1 * k))}
        if g == "flamme":
            return {"moves": self.tete(-4 * k, entier(4 * k))}
        return {"dy": -entier(2 * k), "moves": self.tete(0, entier(3 * k))}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((64, 40), 3 - i) + son(NECK, (30 + 2 * i,), -40, 20, ACIER[4])
        if g == "rayon":
            return vitesse(54, 78, (24, 27), FEU[2]) if i == 0 else vitesse(54, 74, (25,), FEU[3])
        if g == "flamme":
            return son((50, 22), (6 + 3 * i, 10 + 3 * i), -60, 40, FEU[3])
        return son((40, 99), (14 + 4 * i, 20 + 4 * i), 195, 345, FEU[2])

    def affaisse(self, k):
        return {"dy": entier(k), "moves": self.tete(-8 * k, -entier(1 * k))}

    def chute(self, k):
        return {"tilt": 6 * k, "center": (50, 99), "dy": k, "moves": self.tete(6 * k)}


emit(ReverbereNoir, __name__)
