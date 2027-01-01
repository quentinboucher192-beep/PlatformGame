"""Outremonde, les Jardins à l'envers (1er janvier, a champion): La Chauve-Fleur (112x84, box 60x44), a bat with wings of
petals: a furry violet body, two great wings whose membranes are rose petals between dark fingers, big ears like sepals, a snout
with two white fangs, its clawed feet up (it sleeps hanging). It dives twice, spits a rain of dew that falls upward and screams (the
ring stuns). Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #321244 50,28 48,18 [patte : gauche]
T1 #321244 60,28 62,18 [patte : droite]
T1 #c49a6c 46,18 48,14 [griffe : gauche]
T1 #c49a6c 64,18 62,14 [griffe : droite]
P #d8608e 48,34 30,22 14,26 4,40 12,44 20,52 30,50 40,56 [aile : gauche]
P #ff9cc4 44,36 30,28 18,32 24,42 34,46 [aile : gauche, pétale]
T1 #4c1a38 48,34 30,22 [aile : gauche, doigt]
T1 #4c1a38 46,38 14,30 [aile : gauche, doigt]
T1 #4c1a38 44,42 12,44 [aile : gauche, doigt]
P #d8608e 62,34 80,22 96,26 106,40 98,44 90,52 80,50 70,56 [aile : droite]
P #ff9cc4 66,36 80,28 92,32 86,42 76,46 [aile : droite, pétale]
T1 #4c1a38 62,34 80,22 [aile : droite, doigt]
T1 #4c1a38 64,38 96,30 [aile : droite, doigt]
T1 #4c1a38 66,42 98,44 [aile : droite, doigt]
E #5e2678 44,28 66,60 [corps]
E #a848c8 48,32 60,48 [corps : poil]
T1 #321244 46,52 64,52 [corps : ombre]
E #5e2678 46,52 64,70 [tête]
E #a848c8 50,54 58,60 [tête : reflet]
P #ff9cc4 46,58 38,66 46,64 [oreille : gauche]
P #ff9cc4 64,58 72,66 64,64 [oreille : droite]
E #140e1c 49,60 52,63 [oeil : gauche]
E #140e1c 58,60 61,63 [oeil : droit]
E #e07cff 50,61 50,61 [oeil : gauche, lueur]
E #e07cff 59,61 59,61 [oeil : droit, lueur]
P #a848c8 52,64 58,64 55,70 [museau]
T1 #e8fdff 53,68 53,71 [croc]
T1 #e8fdff 57,68 57,71 [croc]
E #321244 48,38 56,46 [logement du coeur]
E #e07cff 49,39 55,45 [coeur]
E #fbe4ff 49,39 50,40 [point blanc]
"""


def rosee(k):
    """The dew it spits: drops leaving its mouth, rising."""
    return [p for i in range(3) for p in goutte(60 + 6 * i + 4 * k, 72 - 6 * k - 3 * i, "rosée crachée")
            if 60 + 6 * i + 4 * k < 104 and 72 - 6 * k - 3 * i > 4]


class ChauveFleur(BossJardin):
    ID = "chauve_fleur"
    W, H = 124, 84
    SHIFT = (6, 6)                         # room above for its claws
    BOX = (32, 34, 92, 78)                 # pivot [62, 78]: under its head (it flies)
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("patte", "griffe"), (55, 28))
    TETE = (("tête", "oreille", "oeil", "museau", "croc"), (55, 52))
    AILES = (("aile : gauche", "aile : droite"), (55, 36))
    PIED = (55, 60)
    A, B = "cri", "pique"
    SWING = (-30, 35)
    TERNE = {"aile": "#8e3460", "corps": "#321244", "tête": "#321244", "oreille": "#8e3460"}
    POUSSIERE = poussiere("#ff9cc4", [(44, 76), (66, 76)]) + poussiere("#5e2678", [(55, 75)])

    def fx_a(self, k):
        return rosee(k) + etincelles("#ffe4ee", (55, 66), 8 + 5 * k, 6, 0.4 * k)

    def fx_b(self, k):
        return [Tm(1, "#ffe4ee", [(40 - 4 * k, 20 + 4 * i), (34 - 4 * k, 18 + 4 * i)], "sillage") for i in range(3)]


emit(ChauveFleur, __name__)
