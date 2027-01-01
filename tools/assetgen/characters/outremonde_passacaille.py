"""Outremonde, la Cité des engrenages (the creatures of the second wave): la Passacaille (56x40, box 18x20), a cast-iron
clock weight that walks on three short legs: a heavy cylinder with a brass band, its hook on top, the double heart in the
dark of the groove of its band. It walks slowly, rears and drops its weight (coup de poids) and, once hurt enough, grows
angry (enrage: the clip rage, its comb erect and its heart hot). Drawn by the kit om_kit_cite2 (no face, no dial, no
teeth)."""
from om_kit_cite2 import *  # noqa: F401,F403

DESSIN = """
patte arrière : T2 #1c222c 22,39 23,34
patte du milieu : T2 #384353 28,39 28,34
patte avant : T2 #384353 34,39 33,34
poids de fonte : P #384353 20,35 20,22 36,22 36,35
face claire du poids : P #5d6b80 20,35 20,22 24,22 24,35
lueur du réverbère : T1 #e8b878 20,34 20,23
bandeau de laiton : P #7d6236 20,30 20,25 36,25 36,30
gorge du bandeau : P #2a2015 25,30 25,25 32,25 32,30
dessus du poids : T1 #8393a8 20,22 36,22
crochet : T2 #5d6b80 28,22 28,19 31,19 31,20
"""


class Passacaille(Machine):
    ID = "passacaille"
    W, H = 56, 40
    BOX = (19, 20, 37, 40)          # pivot [28, 40]
    DESSIN = DESSIN
    COEUR_AT = (28, 25, 1, 1, 0)    # in the groove of its band
    LAMES = [(1, [(33, 21), (36, 18)], [(34, 21), (35, 16)], VIOLET[2], VIOLET[3])]
    GESTES = [("telegraph", "attack", "pres")]
    RESSORT = (28, 23)
    ECAILLE = (34, 22)
    EXTRA = [("rage", [{"crete": 1, "coeur": "chaud", "dy": -1}, {"crete": 1, "coeur": "frappe", "dx": 1},
                       {"crete": 1, "coeur": "frappe", "dx": -1}, {"crete": 1, "coeur": "chaud"}], [0.08, 0.08, 0.08, 0.12])]

    def pas(self, i):
        return {"dy": (0, -1, 0, 0, -1, 0)[i], "tilt": (-2, 0, 2, 2, 0, -2)[i], "center": (28, 39)}

    def arme(self, g, k):
        return {"tilt": -8 * k, "center": (22, 39), "dy": -entier(2 * k)}

    def frappe(self, g, k):
        return {"tilt": 10 * k, "center": (36, 39)}

    def effet(self, g, i):
        return etincelle((42, 37), 2 - i) + son((40, 39), (4 + 2 * i,), 200, 340, ACIER[4])


emit(Passacaille, __name__)
