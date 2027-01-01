"""Outremonde, la Cité des engrenages (the bosses of the second wave): Le Beffroi (96x92, box 48x56), the bell tower of the
square that left its roof: a square tower of tarnished brass on a plinth and four stubby cast-iron feet, an enamel cornice, a
pyramid roof of steel with a brass finial, and in the open arch of the belfry its bell; the double heart hangs under the bell
as its clapper. It walks on its four feet, leans back and brings its whole weight down (coup de battant), swings its bell to
throw clappers (volée), rings a knell all round (glas) and, at last, rings the tocsin (pluie de cloches). Drawn by the kit
om_kit_cite2 (no face, no dial, no teeth: the light of the street lamp on the rear edges)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
pied arrière gauche : P #384353 25,91 27,82 34,82 35,91
pied arrière droit : P #384353 61,91 62,82 69,82 71,91
pied avant gauche : P #5d6b80 36,91 37,83 45,83 46,91
pied avant droit : P #5d6b80 50,91 51,83 59,83 60,91
arête des pieds : T1 #8393a8 37,83 45,83
arête des pieds, droite : T1 #8393a8 51,83 59,83
socle, une corniche de laiton : P #4f3c22 23,84 23,79 73,79 73,84
bord clair du socle : T1 #7d6236 23,79 73,79
tour : P #7d6236 27,79 27,42 69,42 69,79
face éclairée de la tour : P #a3854b 27,79 27,42 36,42 36,79
lueur du réverbère : T1 #e8b878 27,78 27,43
baie du beffroi : P #1c222c 36,75 36,55 39,50 44,47 52,47 57,50 60,55 60,75
chambranle de la baie : T1 #4f3c22 36,75 36,55 39,50 44,47 52,47 57,50 60,55 60,75
abat-son, lame 1 : T1 #5d6b80 61,54 68,54
abat-son, lame 2 : T1 #5d6b80 61,60 68,60
abat-son, lame 3 : T1 #5d6b80 61,66 68,66
rivets de la tour : px #4f3c22 29,46 29,56 29,66 29,76 67,46 67,76
corniche d'émail : P #b9b3a6 24,42 24,38 72,38 72,42
ombre de la corniche : T1 #9d978c 24,42 72,42
fêlure de la corniche : T1 #4a443f 50,38 51,40 54,40 55,42
toit : P #5d6b80 25,38 48,15 71,38
pan éclairé du toit : P #8393a8 25,38 48,15 43,38
arête du toit : T1 #a9b6c6 26,37 47,16
ardoises : T1 #384353 34,31 62,31
ardoises 2 : T1 #384353 29,35 67,35
ardoises 3 : T1 #384353 40,25 56,25
épi de faîtage : T1 #a3854b 48,15 48,8
boule de l'épi : E #c4a868 46,5 50,9
cloche : P #a3854b 41,53 44,50 52,50 55,53 56,62 59,66 37,66 40,62
ombre de la cloche : P #7d6236 52,50 55,53 56,62 59,66 52,66 52,60
lueur de la cloche : T1 #c4a868 41,54 40,62
lèvre de la cloche : T1 #9d978c 37,66 59,66
anse de la cloche : T2 #4f3c22 46,47 46,49 50,49 50,47
"""

BELL = ("cloche", "ombre de la cloche", "lueur de la cloche", "lèvre de la cloche", "anse de la cloche")
HEART = ("liseré du cœur", "cœur", "centre du losange")
TOWER = lambda lab: not lab.startswith("pied")  # noqa: E731  everything over the feet
PIV_BELL = (48.0, 48.0)


class Beffroi(Machine):
    ID = "beffroi"
    W, H = 96, 92
    BOX = (24, 36, 72, 92)          # pivot [48, 92]
    DESSIN = DESSIN
    COEUR_AT = (48, 67, 2, 3, 1)    # the clapper under the bell: y 67..80, in the dark of the arch
    LAMES = [(1, [(57, 27), (66, 33)], [(58, 26), (62, 16)], VIOLET[2], VIOLET[3]),
             (1, [(55, 30), (61, 35)], [(55, 29), (55, 21)], VIOLET[1], VIOLET[2])]
    GESTES = [("telegraph", "attack", "pres"), ("telegraph_volee", "volee", "tir"), ("telegraph_glas", "glas", "tir"),
              ("telegraph_pluie", "pluie", "tir")]
    RESSORT = (48, 46)
    ECAILLES = [(22, 91), (30, 91), (74, 91)]
    ECAILLE = (70, 40)

    @staticmethod
    def cloche(deg, clap=(0, 0)):
        """The bell swung by `deg` round its hanger (> 0: its mouth to the front), the clapper (the heart) `clap` px further."""
        rot = tourne(PIV_BELL, deg)
        lip = rot((48, 66))
        hang = (entier(lip[0] - 48 + clap[0]), entier(lip[1] - 66 + clap[1]))
        return [(BELL, rot), (HEART, decale(*hang))]

    def repos(self, i):
        return {"moves": self.cloche((0, 3, 0, -3)[i])}

    def pas(self, i):
        lift = (1, 0, 0, 1, 0, 0)[i]
        feet = ("pied arrière gauche", "pied avant droit") if i < 3 else ("pied avant gauche", "pied arrière droit")
        return {"moves": [(feet, monte(2 * lift)), (TOWER, monte(lift))] + self.cloche((4, 2, -2, -4, -2, 2)[i])}

    def arme(self, g, k):
        if g == "attack":   # it rears: leans back on its rear feet, the bell swung back
            return {"tilt": -6 * k, "center": (30, 91), "moves": self.cloche(-18 * k, (-2 * k, 0))}
        if g == "volee":
            return {"moves": self.cloche(-24 * k) + [(TOWER, monte(entier(k)))]}
        if g == "glas":
            return {"moves": self.cloche(10 * k)}
        return {"dy": entier(2 * k), "moves": self.cloche(-12 * k)}   # the tocsin: it crouches

    def frappe(self, g, k):
        if g == "attack":   # its whole weight brought down forwards
            return {"tilt": 9 * k, "center": (66, 91), "moves": self.cloche(26 * k, (3 * k, 1 * k))}
        if g == "volee":
            return {"moves": self.cloche(30 * k, (2 * k, -1 * k))}
        if g == "glas":
            return {"moves": self.cloche(-14 * k)}
        return {"dy": -entier(2 * k), "moves": self.cloche(18 * k)}

    def effet(self, g, i):
        if g == "attack":
            return etincelle((82, 86), 3 - i) + son((80, 88), (6 + 3 * i,), 190, 350, ACIER[4])
        if g == "volee":
            return son((62, 60), (8 + 3 * i, 12 + 3 * i), -60, 20)
        if g == "glas":
            return son((48, 60), (20 + 4 * i, 26 + 4 * i), -170, -10) + son((48, 60), (22 + 4 * i,), 10, 170)
        return son((48, 30), (10 + 4 * i, 16 + 4 * i), -160, -20)

    def affaisse(self, k):
        return {"dy": entier(k), "moves": self.cloche(-6 * k) + [(TOWER, monte(-entier(k)))]}

    def chute(self, k):
        return {"tilt": 7 * k, "center": (70, 91), "dy": k, "moves": self.cloche(20 * k, (2 * k, 2 * k))}


emit(Beffroi, __name__)
