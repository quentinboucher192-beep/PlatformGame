"""Outremonde, les Jardins à l'envers (1er janvier, a champion): Le Hérisson de ronces (100x72, box 52x40), a hedgehog whose
quills are brambles: a dome of thorny canes (wine-red thorns on green stems) over a body of brown fur, a long pale snout with a
black nose, two small black eyes, four short paws. It curls into a ball of thorns and bounces off the walls, raises a crown of
thorns and charges, snout low. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #44302c 30,60 28,68 [patte : arrière]
T2 #44302c 40,62 40,68 [patte : arrière 2]
T2 #44302c 58,62 58,68 [patte : avant]
T2 #44302c 66,60 68,68 [patte : avant 2]
E #6c4c3c 22,40 74,66 [corps]
E #9a7458 46,48 70,64 [corps : ventre]
P #357060 16,52 20,30 34,20 52,16 66,22 74,36 74,48 60,42 40,40 24,48 [ronces]
P #5aa886 24,40 30,28 44,22 58,22 66,30 60,34 46,30 34,34 [ronces : clair]
T1 #1e3f3c 22,46 36,36 52,32 68,38 [ronces : ombre]
P #8e3460 18,34 12,28 20,30 [épine]
P #8e3460 26,24 22,16 30,22 [épine]
P #8e3460 38,18 36,8 42,16 [épine]
P #8e3460 52,16 54,6 56,16 [épine]
P #8e3460 64,20 70,12 68,22 [épine]
P #8e3460 72,32 80,28 74,36 [épine]
P #8e3460 30,36 26,30 34,34 [épine : dos]
P #8e3460 46,28 46,22 50,28 [épine : dos]
P #8e3460 60,30 64,24 64,32 [épine : dos]
E #d8608e 36,22 40,26 [baie]
E #d8608e 58,26 62,30 [baie]
P #c8a888 68,46 84,52 88,56 80,60 68,58 [museau]
T1 #e9e2c4 72,50 84,54 [museau : reflet]
E #140e1c 86,53 90,57 [nez]
E #140e1c 72,46 75,49 [oeil]
E #e9e2c4 73,46 73,46 [oeil : reflet]
E #5e2678 44,50 52,58 [logement du coeur]
E #e07cff 45,51 51,57 [coeur]
E #fbe4ff 45,51 46,52 [point blanc]
"""


def piquants(k):
    """The thorns it throws off, in a fan over its back."""
    out = []
    for i, (dx, dy) in enumerate(((-1, -1), (0, -1), (1, -1))):
        x, y = 46 + dx * (10 + 6 * k), 10 + dy * (4 * k) + abs(dx) * 4
        out.append(Pm("#8e3460", [(x, y), (x + 2, y - 3), (x + 3, y + 1)], "piquant"))
    return out


class HerissonRonces(BossJardin):
    ID = "herisson_ronces"
    W, H = 100, 76
    SHIFT = (2, 6)                         # room above for its thorns
    BOX = (24, 34, 76, 74)                 # pivot [50, 74]: its paws
    MARKS = lis(DESSIN)
    ARME = (("museau", "nez", "oeil"), (68, 50))
    TETE = (("ronces", "épine", "baie"), (46, 48))
    PATTES = (("patte",), (48, 60))
    PIED = (48, 68)
    A, B = "piquants", "boule"
    SWING = (-15, 20)
    TERNE = {"ronces": "#1e3f3c", "épine": "#4c1a38", "corps": "#44302c", "baie": "#8e3460"}
    POUSSIERE = poussiere("#357060", [(34, 68), (58, 68)]) + poussiere("#8e3460", [(46, 67)])

    def fx_a(self, k):
        return piquants(k)

    def fx_b(self, k):
        return miettes("#5aa886", [(18 - 2 * k, 66), (24 - 3 * k, 64), (14 - k, 62)])


emit(HerissonRonces, __name__)
