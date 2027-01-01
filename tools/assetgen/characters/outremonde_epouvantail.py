"""Outremonde, les Jardins à l'envers (1er janvier, a lord of the place): L'Épouvantail pendu (96x96, box 44x72), a scarecrow of
straw and sacking hung upside down from the crossbar of its stake: its boots tied up at the top, its patched trousers and coat,
straw bursting from its cuffs and collar, its sack head low with a stitched grin and two button eyes, its hat fallen under it, a
rake in one hand, a straw crow on its stake. It goes from stake to stake without touching the ground, lets its straw crows fly and
strikes with its rake. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #6c4c3c 28,6 68,6 [piquet : barre]
T2 #6c4c3c 48,0 48,8 [piquet]
T1 #c49a6c 40,6 40,12 [corde]
T1 #c49a6c 56,6 56,12 [corde]
P #44302c 36,10 44,10 44,20 36,20 [botte : gauche]
P #44302c 52,10 60,10 60,20 52,20 [botte : droite]
P #6c4c3c 36,20 60,20 58,42 38,42 [pantalon]
P #8e3460 42,26 48,26 48,32 42,32 [pantalon : pièce]
T1 #9a7458 46,22 46,40 [pantalon : couture]
P #357060 32,40 64,40 66,62 30,62 [manteau]
T1 #5aa886 34,42 32,60 [manteau : reflet]
T1 #1e3f3c 62,42 64,60 [manteau : ombre]
P #c49a6c 30,60 24,66 32,64 [paille]
P #c49a6c 66,60 72,66 64,64 [paille]
P #357060 32,44 20,56 18,66 24,66 30,54 [bras : gauche]
P #357060 64,44 76,56 78,66 72,66 66,54 [bras : droit]
P #ffc24a 18,66 16,72 22,70 [paille : main gauche]
P #ffc24a 76,66 80,72 74,70 [paille : main droite]
T2 #96704c 78,68 84,40 [râteau : manche]
T2 #96704c 80,40 90,40 [râteau : dents]
T1 #96704c 82,40 82,36 [râteau : dents]
T1 #96704c 86,40 86,36 [râteau : dents]
T1 #96704c 90,40 90,36 [râteau : dents]
P #ffc24a 38,62 58,62 56,66 40,66 [paille : col]
E #c8a888 36,64 60,84 [tête]
T1 #9a7458 38,66 58,66 [tête : couture]
E #140e1c 41,70 44,73 [tête : bouton gauche]
E #140e1c 52,70 55,73 [tête : bouton droit]
T1 #44302c 42,78 54,78 [tête : sourire]
T1 #44302c 44,76 44,80 [tête : point]
T1 #44302c 48,76 48,80 [tête : point]
T1 #44302c 52,76 52,80 [tête : point]
P #c49a6c 32,86 64,86 60,90 36,90 [chapeau : bord]
P #9a7458 40,84 56,84 54,88 42,88 [chapeau]
T1 #d8608e 40,86 56,86 [chapeau : ruban]
E #2b1d1a 64,0 70,6 [corbeau]
P #2b1d1a 70,2 74,4 70,4 [corbeau : bec]
E #5e2678 44,46 52,54 [logement du coeur]
E #e07cff 45,47 51,53 [coeur]
E #fbe4ff 45,47 46,48 [point blanc]
"""


def corbeaux(k):
    """The straw crows it lets fly: black birds leaving its coat."""
    out = []
    for i in range(2):
        x, y = 70 + 8 * k + 6 * i, 30 - 6 * k + 8 * i
        if x + 6 < 98 and y > 6:
            out += [Em("#2b1d1a", x, y, x + 5, y + 3, "corbeau volant"), Pm("#c49a6c", [(x, y + 1), (x - 3, y - 2), (x + 2, y)], "corbeau volant : aile")]
    return out


class Epouvantail(BossJardin):
    ID = "epouvantail"
    W, H = 106, 96
    SHIFT = (3, 4)
    BOX = (29, 26, 73, 94)                 # pivot [51, 94]: the brim of its fallen hat
    MARKS = lis(DESSIN)
    ARME = (("râteau", "bras : droit", "paille : main droite"), (66, 46))
    TETE = (("tête", "chapeau"), (48, 64))
    PATTES = (("bras : gauche", "paille : main gauche"), (32, 46))
    PIED = (48, 90)
    A, B = "corbeaux", "piquet"
    SWING = (30, -40)
    TERNE = {"manteau": "#1e3f3c", "pantalon": "#44302c", "tête": "#9a7458", "paille": "#96704c"}
    POUSSIERE = poussiere("#ffc24a", [(36, 92), (60, 92)]) + poussiere("#c49a6c", [(48, 91)])

    def fx_a(self, k):
        return corbeaux(k)

    def fx_b(self, k):
        return miettes("#ffc24a", [(30 - 3 * k, 70 + 2 * k), (66 + 3 * k, 72), (24 - 2 * k, 60)])


emit(Epouvantail, __name__)
