"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Manège (108x84, box 60x44), the carousel of the square
torn from its axle: a round wooden floor on a brass skirt and two steel wheels, a brass centre pole and two twisted side poles
with their empty brass seats (no horse: nothing of the city imitates a beast), a steel canopy with an enamel valance; the double
heart beats on the centre pole. Its poles redden with friction: it strikes with a burning bar (coup de barre), rolls over on its
skirt (roulade), throws reddened rivets round it (ronde, volée) and, at last, turns its floor under Nova's feet (plancher
tournant). Drawn by om_kit_cite2."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
roue arrière : E #384353 29,74 39,83
moyeu arrière : E #8393a8 33,77 35,79
roue avant : E #384353 69,74 79,83
moyeu avant : E #8393a8 73,77 75,79
jupe de laiton : P #4f3c22 26,80 26,70 82,70 82,80
bord clair de la jupe : T1 #7d6236 26,70 82,70
rivets de la jupe : px #a84a1a 30,75 42,75 54,75 66,75 78,75
plancher de bois : E #6e5a4a 24,63 84,73
bord éclairé du plancher : T1 #8c7561 26,67 50,64
mât gauche : T2 #7d6236 34,66 34,31
torsade du mât gauche : px #c4a868 34,36 34,42 34,48 34,54 34,60
mât droit : T2 #7d6236 74,66 74,31
torsade du mât droit : px #c4a868 74,36 74,42 74,48 74,54 74,60
nacelle gauche : P #7d6236 29,59 40,59 39,53 30,53
dossier de la nacelle gauche : T1 #a3854b 30,53 30,49
nacelle droite : P #4f3c22 68,59 79,59 78,53 69,53
mât central : T3 #a3854b 54,66 54,26
lueur du réverbère : T1 #e8b878 52,65 52,27
dais d'acier : P #5d6b80 25,31 54,13 83,31
pan éclairé du dais : P #8393a8 25,31 54,13 47,31
arête du dais : T1 #a9b6c6 26,30 53,14
lambrequin d'émail : P #b9b3a6 24,31 84,31 84,34 80,36 76,34 72,36 68,34 64,36 60,34 56,36 52,34 48,36 44,34 40,36 36,34 32,36 28,34 24,36
fêlure du lambrequin : T1 #4a443f 62,31 63,33 66,33 67,34
pommeau : E #c4a868 52,8 56,13
"""

HOT = {"mât gauche": FEU[2], "mât droit": FEU[2], "mât central": FEU[3], "rivets de la jupe": FEU[3]}


class Manege(Machine):
    ID = "manege"
    W, H = 108, 84
    BOX = (24, 40, 84, 84)          # pivot [54, 84]
    DESSIN = DESSIN
    COEUR_AT = (54, 40, 2, 3, 1)
    LAMES = [(1, [(66, 21), (75, 27)], [(67, 20), (72, 10)], VIOLET[2], VIOLET[3]),
             (1, [(63, 23), (70, 28)], [(63, 22), (63, 14)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_roulade", "roulade", "pres"), ("telegraph_ronde", "ronde", "tir"),
              ("telegraph_plancher", "plancher", "tir")]
    RESSORT = (54, 24)
    ECAILLES = [(20, 83), (50, 83), (88, 83)]
    ECAILLE = (70, 33)

    def repos(self, i):
        return {"dx": (0, 1, 0, -1)[i]}

    def pas(self, i):
        return {"dy": (0, -1, 0, 0, -1, 0)[i], "dx": (0, 1, 1, 0, -1, -1)[i]}

    def arme(self, g, k):
        if g == "attack":
            return {"tilt": -7 * k, "center": (30, 82), "cols": HOT if k >= 1 else {}}
        if g == "roulade":
            return {"dy": entier(2 * k), "tilt": -4 * k}
        if g == "ronde":
            return {"cols": HOT, "dx": entier(1 * k)}
        return {"dy": entier(1 * k)}

    def frappe(self, g, k):
        if g == "attack":
            return {"tilt": 10 * k, "center": (80, 82), "cols": HOT}
        if g == "roulade":
            return {"tilt": 22 * k, "center": (54, 66), "dy": -entier(2 * k)}
        if g == "ronde":
            return {"cols": HOT}
        return {"dx": entier(2 * k)}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((96, 60), 3 - i) + [Px(FEU[3], [(92, 54 + 2 * i), (99, 64 - i), (94, 68)], "étincelles de frottement")]
        if g == "roulade":
            return vitesse(4, 18, (52, 62, 72))
        if g == "ronde":
            return son((54, 48), (30 + 4 * i,), -180, 0, FEU[3]) + son((54, 48), (34 + 4 * i,), 0, 180, FEU[3])
        return son((54, 82), (36 + 3 * i,), 190, 350, ACIER[4]) + vitesse(8, 20, (80,)) + vitesse(88, 100, (80,))

    def affaisse(self, k):
        return {"dy": entier(k), "tilt": -2 * k}

    def chute(self, k):
        return {"tilt": 9 * k, "center": (82, 82), "dy": k}


emit(Manege, __name__)
