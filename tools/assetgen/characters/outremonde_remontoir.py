"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Remontoir (104x100, box 44x52, flying), the
winding key of the great clock that wound itself loose: a brass bow of two lobes round a dark boss where the double heart
beats, a steel shaft wrapped in a loose mainspring, and the plain bit of the key at its foot. It hovers and turns, swipes
with its bow (tour de clé), unwinds in a dive (détente), draws the air round its spring (aspiration) and throws the turns
of its spring (spirale). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth: the light of the street lamp on the rear
edges)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
lobe arrière : E #7d6236 29,25 51,45
lueur du lobe arrière : T1 #e8b878 30,30 30,40
ajour du lobe arrière : E #2a2015 36,31 44,39
lobe avant : E #4f3c22 53,25 75,45
reflet du lobe avant : T1 #a3854b 58,27 68,27
ajour du lobe avant : E #2a2015 60,31 68,39
moyeu de l'anneau : E #a3854b 44,26 60,44
bord du moyeu : T1 #c4a868 46,28 46,41
creux du moyeu : E #1c222c 47,29 57,41
col de la clé : P #7d6236 47,48 47,44 57,44 57,48
tige : P #5d6b80 49,76 49,48 55,48 55,76
arête de la tige : T1 #8393a8 50,49 50,75
lueur de la tige : T1 #e8b878 49,50 49,74
panneton : P #384353 55,76 55,66 64,66 64,70 61,70 61,73 64,73 64,76
bord du panneton : T1 #5d6b80 55,66 64,66
ressort, spire 1 : T1 #a9b6c6 43,52 61,50
ressort, spire 2 : T1 #8393a8 42,57 62,55
ressort, spire 3 : T1 #a9b6c6 43,62 61,60
ressort, bout lâche : T1 #8393a8 61,60 66,63
"""

HEART = ("liseré du cœur", "cœur", "centre du losange")
SPRING = ("ressort, spire 1", "ressort, spire 2", "ressort, spire 3", "ressort, bout lâche")
MID = (52.0, 50.0)


class Remontoir(Machine):
    ID = "remontoir"
    W, H = 104, 100
    BOX = (30, 24, 74, 76)          # flying: 22 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (52, 29, 2, 3, 1)    # in the dark boss of the bow
    LAMES = [(1, [(60, 24), (66, 18)], [(61, 23), (64, 14)], VIOLET[2], VIOLET[3]),
             (1, [(58, 23), (62, 17)], [(58, 22), (58, 15)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_detente", "detente", "pres"),
              ("telegraph_aspiration", "aspiration", "tir"), ("telegraph_spirale", "spirale", "tir")]
    RESSORT = (52, 50)
    PIED = (52, 76)
    ECAILLE = (72, 30)

    @staticmethod
    def spire(n):
        return [(SPRING, decale(0, n))]

    def repos(self, i):
        return {"dy": (0, -1, -2, -1)[i], "moves": self.spire((0, 1, 0, -1)[i])}

    def pas(self, i):
        return {"dy": (0, -1, -2, -2, -1, 0)[i], "tilt": (-2, -1, 0, 2, 1, 0)[i], "center": MID}

    def arme(self, g, k):
        if g == "attack":   # the bow turned back to swipe
            return {"tilt": -18 * k, "center": MID}
        if g == "detente":   # wound up: it rises and tightens its spring
            return {"dy": -entier(3 * k), "moves": self.spire(-entier(3 * k))}
        if g == "aspiration":
            return {"tilt": 8 * k, "center": MID, "moves": self.spire(entier(2 * k))}
        return {"tilt": -10 * k, "center": MID, "moves": self.spire(-entier(2 * k))}

    def frappe(self, g, k):
        if g == "attack":
            return {"tilt": 24 * k, "center": MID}
        if g == "detente":
            return {"dy": entier(6 * k), "tilt": 14 * k, "center": MID, "moves": self.spire(entier(4 * k))}
        if g == "aspiration":
            return {"tilt": -6 * k, "center": MID}
        return {"tilt": 16 * k, "center": MID, "moves": self.spire(entier(3 * k))}

    def effet(self, g, i):
        if g == "attack":
            return son(MID, (26 + 2 * i,), -60, 20, ACIER[4]) + etincelle((82, 44), 3 - i)
        if g == "detente":
            return vitesse(30, 40, (30 - 2 * i, 40 - 2 * i, 50 - 2 * i))
        if g == "aspiration":
            return son(MID, (30 - 4 * i, 36 - 4 * i), 0, 330)
        return son((64, 62), (6 + 3 * i, 10 + 3 * i), -80, 40)

    def affaisse(self, k):
        return {"dy": entier(2 * k), "moves": self.spire(entier(2 * k))}

    def chute(self, k):   # it falls, turning less than a quarter, and lies on the floor of its frame
        drop = self.H - 2 - self.BOX[3]
        return {"moves": [("*", enchaine(tourne(MID, -14 * k), decale(0, min(drop, entier(drop * k / 2)))))]}


emit(Remontoir, __name__)
