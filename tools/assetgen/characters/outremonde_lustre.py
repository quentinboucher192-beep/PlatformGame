"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Lustre (104x88, box 56x44, flying), the gas
chandelier of the opera that broke its chain: a brass crown ring on a broken chain, four curved arms with their gas jets,
glass drops hanging all round and, under the ring, the dark bowl where the double heart beats. It floats and sways, swings
its arms (balancement), shakes down its glass drops (pluie de pampilles), drops on the player (chute) and breathes out a
cloud of verdigris (nuage). Drawn by the kit om_kit_cite2 (no face, no dial, no teeth: the light of the street lamp on the
rear edges)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
chaîne rompue : T1 #5d6b80 52,22 52,14
maillon du haut : E #384353 50,9 54,14
maillon rompu : T1 #8393a8 50,8 49,6
coupe : P #4f3c22 40,40 43,48 48,52 56,52 61,48 64,40
ombre de la coupe : P #2a2015 46,42 48,49 56,49 58,42
bord de la coupe : T1 #a3854b 40,40 64,40
pendeloque de la coupe : T1 #8aa3ab 52,52 52,56
goutte de la coupe : E #b4c6c8 51,56 53,59
bras arrière : T2 #7d6236 40,32 32,34 27,39 27,43
bras avant : T2 #4f3c22 64,32 72,34 77,39 77,43
bras du fond gauche : T1 #4f3c22 44,32 38,31 35,34
bras du fond droit : T1 #4f3c22 60,32 66,31 69,34
lueur du bras arrière : T1 #e8b878 27,39 27,43
couronne : P #7d6236 32,34 34,28 70,28 72,34
face claire de la couronne : P #a3854b 32,34 34,28 46,28 44,34
lueur de la couronne : T1 #e8b878 32,33 34,29
bord de la couronne : T1 #4f3c22 32,34 72,34
perles de la couronne : px #c4a868 38,31 50,31 58,31 66,31
bobèche gauche : P #7d6236 24,44 24,42 30,42 30,44
bobèche droite : P #4f3c22 74,44 74,42 80,42 80,44
bec de gaz gauche : E #e8782a 25,37 29,42
cœur du bec gauche : T1 #fff0d8 27,39 27,41
bec de gaz droit : E #e8782a 75,37 79,42
cœur du bec droit : T1 #fff0d8 77,39 77,41
pampille 1 : T1 #8aa3ab 35,35 35,40
goutte 1 : E #b4c6c8 34,40 36,43
pampille 2 : T1 #8aa3ab 44,35 44,43
goutte 2 : E #8aa3ab 43,43 45,46
pampille 3 : T1 #8aa3ab 60,35 60,43
goutte 3 : E #8aa3ab 59,43 61,46
pampille 4 : T1 #5f7883 69,35 69,40
goutte 4 : E #8aa3ab 68,40 70,43
"""

DROPS = ("pampille 1", "goutte 1", "pampille 2", "goutte 2", "pampille 3", "goutte 3", "pampille 4", "goutte 4",
         "pendeloque de la coupe", "goutte de la coupe")
FLAMES = ("bec de gaz gauche", "cœur du bec gauche", "bec de gaz droit", "cœur du bec droit")
HANG = (52.0, 14.0)


class Lustre(Machine):
    ID = "lustre"
    W, H = 104, 88
    BOX = (24, 20, 80, 64)          # flying: 22 px under the box for its fall
    DESSIN = DESSIN
    FLY = True
    COEUR_AT = (52, 41, 2, 3, 1)    # in the dark of the bowl
    LAMES = [(1, [(62, 27), (68, 21)], [(63, 26), (66, 17)], VIOLET[2], VIOLET[3]),
             (1, [(58, 27), (62, 21)], [(58, 26), (58, 19)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_pluie", "pluie", "tir"), ("telegraph_chute", "chute", "pres"),
              ("telegraph_nuage", "nuage", "tir")]
    RESSORT = (52, 36)
    PIED = (52, 52)
    ECAILLE = (74, 30)

    @staticmethod
    def pend(n, flame=0):
        return [(DROPS, decale(0, n)), (FLAMES, monte(flame))]

    def repos(self, i):
        return {"tilt": (-3, 0, 3, 0)[i], "center": HANG, "moves": self.pend((0, 1, 0, 1)[i], (0, 1, 0, 0)[i])}

    def pas(self, i):
        return {"tilt": (-5, -3, 0, 5, 3, 0)[i], "center": HANG, "dy": (0, -1, -1, 0, -1, -1)[i]}

    def arme(self, g, k):
        if g == "attack":   # swung back on its chain
            return {"tilt": -16 * k, "center": HANG}
        if g == "pluie":
            return {"moves": self.pend(entier(2 * k), entier(2 * k)), "dy": -entier(2 * k)}
        if g == "chute":
            return {"dy": -entier(4 * k), "moves": self.pend(-entier(1 * k))}
        return {"tilt": 6 * k, "center": HANG, "moves": self.pend(0, entier(3 * k))}

    def frappe(self, g, k):
        if g == "attack":
            return {"tilt": 20 * k, "center": HANG}
        if g == "pluie":
            return {"dy": entier(2 * k), "moves": self.pend(-entier(2 * k))}
        if g == "chute":
            return {"dy": entier(14 * k), "moves": self.pend(-entier(3 * k))}
        return {"tilt": -4 * k, "center": HANG, "moves": self.pend(0, entier(1 * k))}

    def effet(self, g, i):
        if g == "attack":
            return son(HANG, (44 + 2 * i,), 20, 70, ACIER[4]) + etincelle((86, 50), 3 - i)
        if g == "pluie":
            return son((52, 50), (8 + 4 * i, 14 + 4 * i), 30, 150, VERRE[4])
        if g == "chute":
            return vitesse(38, 38, ()) + son((52, 70), (18 + 4 * i,), 200, 340, ACIER[4])
        return son((52, 56), (6 + 4 * i, 10 + 4 * i), 20, 160, VERDET[3])

    def affaisse(self, k):
        return {"dy": entier(2 * k), "moves": self.pend(entier(1 * k))}

    def chute(self, k):
        drop = self.H - 2 - self.BOX[3]
        return {"moves": [("*", enchaine(tourne(HANG, 10 * k), decale(0, min(drop, entier(drop * k / 2)))))]}


emit(Lustre, __name__)
