"""Outremonde, les Jardins à l'envers (1er janvier, a champion): Le Bourdon pendu (104x84, box 56x48), a bumblebee as big as a
barrel that flies upside down: its furry striped body (amber and soot) belly up, its six legs folded above it, its two glassy
wings beating under it, its head low with two black eyes and a curled tongue, its stinger behind. It dives, lets clouds of pollen
fall and its buzzing pushes Nova away. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #2b1d1a 36,34 32,24 36,18 [patte : 1]
T1 #2b1d1a 48,32 48,20 52,14 [patte : 2]
T1 #2b1d1a 60,34 64,24 62,18 [patte : 3]
E #ffc24a 34,20 38,24 [patte : 2, pollen]
E #ffc24a 60,14 64,18 [patte : 3, pollen]
P #2b1d1a 14,52 8,56 14,58 [dard]
T1 #6e4b36 10,56 4,57 [dard : pointe]
E #2b1d1a 14,36 66,70 [corps]
E #ffc24a 20,38 34,68 [corps : rayure]
E #ffc24a 44,38 56,68 [corps : rayure]
E #fff2b0 22,40 30,50 [corps : poil]
E #fff2b0 46,40 52,48 [corps : poil]
T1 #e08a2c 24,66 32,66 [corps : ombre]
T1 #e08a2c 46,66 54,66 [corps : ombre]
T1 #4a3228 38,38 38,68 [corps : ombre]
E #2b1d1a 62,46 82,66 [tête]
E #4a3228 66,48 74,54 [tête : reflet]
E #140e1c 72,52 78,58 [oeil]
E #e9e2c4 73,53 74,54 [oeil : reflet]
T1 #c2408c 80,62 86,66 84,70 [langue]
T1 #2b1d1a 70,48 74,40 78,36 [antenne]
T1 #2b1d1a 76,50 84,44 88,42 [antenne]
P #e8fdff 30,68 18,82 40,80 46,70 [aile : gauche]
P #9ff0ff 32,70 24,78 38,78 [aile : gauche, nervure]
P #e8fdff 48,68 56,84 70,78 60,68 [aile : droite]
P #9ff0ff 52,70 58,80 66,77 [aile : droite, nervure]
E #5e2678 36,50 44,58 [logement du coeur]
E #e07cff 37,51 43,57 [coeur]
E #fbe4ff 37,51 38,52 [point blanc]
"""


def pollen(k):
    """The cloud of pollen it lets fall: grains under its head, further each frame."""
    return [Em("#ffc24a", 74 + 4 * i + 3 * k, 70 + 3 * k + 2 * i, 76 + 4 * i + 3 * k, 72 + 3 * k + 2 * i, "pollen")
            for i in range(3) if 76 + 4 * i + 3 * k < 98 and 72 + 3 * k + 2 * i < 82]


class BourdonPendu(BossJardin):
    ID = "bourdon_pendu"
    W, H = 104, 88
    SHIFT = (4, 2)                         # room for its stinger behind and its wings under it
    BOX = (20, 38, 76, 86)                 # pivot [48, 86]: under its wings (it flies)
    MARKS = lis(DESSIN)
    VOL = True
    ARME = (("dard",), (16, 54))
    TETE = (("tête", "oeil", "langue", "antenne"), (64, 56))
    AILES = (("aile : gauche", "aile : droite"), (44, 68))
    PATTES = (("patte",), (48, 34))
    PIED = (40, 70)
    A, B = "pollen", "pique"
    SWING = (25, -35)
    TERNE = {"corps : rayure": "#8a4a1c", "corps : poil": "#e08a2c", "aile": "#5cc0e0", "tête": "#4a3228"}
    POUSSIERE = poussiere("#ffc24a", [(30, 84), (52, 84)]) + poussiere("#2b1d1a", [(42, 83)])

    def fx_a(self, k):
        return pollen(k)

    def fx_b(self, k):
        return [Tm(1, "#e8fdff", [(8 - k, 46 + 6 * i), (2, 46 + 6 * i)], "vent") for i in range(3)]


emit(BourdonPendu, __name__)
