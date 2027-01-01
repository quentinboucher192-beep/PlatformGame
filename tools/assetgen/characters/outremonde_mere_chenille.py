"""Outremonde, les Jardins à l'envers (1er janvier, a lord of the place): La Mère-Chenille (128x72, box 72x36), a green caterpillar
as long as a boat hanging from its thread of silk: eight fat segments, each with an orchid spot ringed with black and a tuft of
pale hairs, short dark legs under it, a horn at its tail, a round head with simple eyes and two mandibles, its silk thread rising
from its back to the ceiling. It drops on Nova, spits silk that sticks and shakes the garden as it writhes. Drawn by the kit
om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #e8fdff 64,0 64,40 [fil]
T1 #1e3f3c 24,64 24,70 [patte]
T1 #1e3f3c 36,64 36,70 [patte]
T1 #1e3f3c 48,64 48,70 [patte]
T1 #1e3f3c 60,64 60,70 [patte]
T1 #1e3f3c 72,64 72,70 [patte]
T1 #1e3f3c 84,64 84,70 [patte]
T2 #8e3460 12,46 6,36 [corne]
E #357060 10,44 28,66 [corps : 1]
E #357060 20,42 40,66 [corps : 2]
E #357060 32,40 52,66 [corps : 3]
E #357060 44,38 64,66 [corps : 4]
E #357060 56,38 76,66 [corps : 5]
E #357060 68,38 88,66 [corps : 6]
E #357060 80,40 98,66 [corps : 7]
E #5aa886 14,46 24,54 [corps : reflet]
E #5aa886 26,44 36,52 [corps : reflet]
E #5aa886 38,42 48,50 [corps : reflet]
E #5aa886 62,42 72,50 [corps : reflet]
E #5aa886 74,42 84,50 [corps : reflet]
E #140e1c 28,48 34,54 [tache]
E #e07cff 29,49 33,53 [tache : orchidée]
E #140e1c 72,46 78,52 [tache]
E #e07cff 73,47 77,51 [tache : orchidée]
T1 #d8fbe6 22,42 20,36 [poil]
T1 #d8fbe6 46,38 46,32 [poil]
T1 #d8fbe6 82,38 84,32 [poil]
T1 #1e3f3c 12,62 96,62 [corps : ventre]
E #9fe0b8 92,42 112,64 [tête]
E #d8fbe6 96,44 104,50 [tête : reflet]
E #140e1c 104,48 106,50 [oeil]
E #140e1c 108,50 110,52 [oeil]
T2 #6c4c3c 110,58 116,62 [mandibule]
T2 #6c4c3c 106,62 110,66 [mandibule]
E #321244 52,46 60,54 [logement du coeur]
E #e07cff 53,47 59,53 [coeur]
E #fbe4ff 53,47 54,48 [point blanc]
"""


def soie(k):
    """The silk it spits: pale threads leaving its mouth."""
    return [Tm(1, "#e8fdff", [(114 + 2 * k, 58 - 4 * i), (118 + 3 * k, 56 - 6 * i)], "soie crachée") for i in range(3)
            if 118 + 3 * k < 128 and 56 - 6 * i > 2]


class MereChenille(BossJardin):
    ID = "mere_chenille"
    W, H = 136, 72
    SHIFT = (4, 0)
    BOX = (30, 36, 102, 70)                # pivot [66, 70]: its legs
    MARKS = lis(DESSIN)
    ARME = (("tête", "oeil", "mandibule"), (94, 54))
    TETE = (("poil", "corne"), (54, 50))
    PATTES = (("patte",), (54, 64))
    PIED = (54, 68)
    A, B = "soie", "chute"
    SWING = (-20, 20)
    TERNE = {"corps": "#1e3f3c", "tête": "#357060", "tache : orchidée": "#5e2678"}
    POUSSIERE = poussiere("#357060", [(36, 68), (76, 68)]) + poussiere("#9fe0b8", [(100, 68)])

    def fx_a(self, k):
        return soie(k)

    def fx_b(self, k):
        return miettes("#9fe0b8", [(20 - 2 * k, 70), (54, 71), (90 + 2 * k, 70)])


emit(MereChenille, __name__)
