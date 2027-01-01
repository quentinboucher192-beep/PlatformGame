"""Outremonde, la Cité des engrenages (the bosses of the second wave): La Herse (100x84, box 56x44), the portcullis of the city
gate come off its chains: six steel bars pointed at their feet, their points eaten green by verdigris, two brass crossbars, a
brass beam on top with an enamel cartouche and the two stubs of its torn chains; the double heart beats in the gap between the two
middle bars, on the dark of the back plate. It goes by short hops on its points, rises and falls with all its weight (chute de
herse), spits its verdigris points in a fan, charges, and at last makes grids fall from the ceiling. Drawn by om_kit_cite2."""
from om_kit_cite2 import *  # noqa: F401,F403

BARS = (28, 36, 44, 52, 60, 68)


def _barreaux():
    out = []
    for k, x in enumerate(BARS):
        out += [Tm(3, ACIER[2], [(x, 43), (x, 74)], "barreau %d" % k),
                Tm(1, ACIER[4] if k == 0 else ACIER[3], [(x - 1, 44), (x - 1, 73)], "arête du barreau %d" % k),
                Pm(VERDET[2], [(x - 2, 74), (x + 2, 74), (x, 80)], "pointe %d" % k),
                Px(VERDET[3], [(x - 1, 75), (x, 76)], "vert-de-gris de la pointe %d" % k),
                Px(VERDET[1], [(x + 1, 58 + 3 * (k % 3)), (x, 70 - 2 * (k % 2))], "vert-de-gris du barreau %d" % k)]
    return out


DESSIN = """
chaîne arrachée gauche : T2 #384353 31,38 31,28
maillon gauche : E #5d6b80 29,24 33,29
chaîne arrachée droite : T2 #384353 69,38 69,30
maillon droit : E #5d6b80 67,26 71,31
plaque du fond : P #1c222c 26,45 74,45 74,73 26,73
"""

DEVANT = """
traverse du haut : T3 #7d6236 23,51 77,51
lumière de la traverse du haut : T1 #a3854b 23,50 77,50
traverse du bas : T3 #7d6236 23,65 77,65
lumière de la traverse du bas : T1 #a3854b 23,64 77,64
poutre de laiton : P #7d6236 20,45 20,38 80,38 80,45
face éclairée de la poutre : P #a3854b 20,45 20,38 30,38 30,45
lueur du réverbère : T1 #e8b878 20,44 20,39
cartouche d'émail : P #b9b3a6 41,39 59,39 59,44 41,44
fêlure du cartouche : T1 #4a443f 47,39 48,41 51,41 52,44
rivets de la poutre : px #4f3c22 24,41 35,41 65,41 76,41
"""


class Herse(Machine):
    ID = "herse"
    W, H = 100, 84
    BOX = (22, 40, 78, 84)         # pivot [50, 84]
    DESSIN = DESSIN
    COEUR_AT = (48, 53, 2, 3, 1)
    LAMES = [(1, [(72, 37), (80, 33)], [(73, 37), (77, 27)], VIOLET[2], VIOLET[3]),
             (1, [(70, 37), (75, 35)], [(70, 37), (69, 30)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_pointes", "pointes", "tir"), ("telegraph_ruee", "ruee", "pres"),
              ("telegraph_herses", "herses", "tir")]
    RESSORT = (50, 38)
    ECAILLES = [(18, 83), (46, 83), (82, 83)]
    ECAILLE = (56, 44)

    def corps(self):
        return _barreaux()

    def devant(self):
        return lis(DEVANT)

    def repos(self, i):
        return {"dy": (0, 0, -1, 0)[i]}

    def pas(self, i):
        return {"dy": (0, -2, -3, -2, 0, 1)[i]}

    def arme(self, g, k):
        if g == "attack":
            return {"dy": -entier(7 * k)}
        if g in ("pointes", "ruee"):
            return {"tilt": -8 * k, "center": (28, 80)}
        return {"dy": -entier(5 * k), "tilt": -3 * k}

    def frappe(self, g, k):
        if g == "attack":
            return {"dy": entier(1 * k)}
        if g == "pointes":
            return {"tilt": 6 * k, "center": (72, 80)}
        if g == "ruee":
            return {"tilt": 10 * k, "center": (72, 80), "dx": entier(3 * k)}
        return {"dy": entier(1 * k)}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((28, 82), 3 - i) + etincelle((68, 82), 3 - i) + son((48, 84), (30 + 4 * i,), 195, 345, ACIER[4])
        if g == "pointes":
            return etincelle((84, 60), 3 - i) + [Px(VERDET[3], [(88 + 2 * i, 56), (90 + 2 * i, 62)], "vert-de-gris projeté")]
        if g == "ruee":
            return vitesse(6, 16, (50, 58, 66))
        return son((50, 36), (12 + 4 * i, 18 + 4 * i), -160, -20)

    def affaisse(self, k):
        return {"dy": entier(2 * k)}

    def chute(self, k):
        return {"tilt": 8 * k, "center": (76, 82), "dy": k}


emit(Herse, __name__)
