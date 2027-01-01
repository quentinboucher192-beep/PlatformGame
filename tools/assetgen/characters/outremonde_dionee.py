"""Outremonde, les Jardins à l'envers (1er janvier, a lord of the place): La Dionée (100x88, box 60x56), a Venus flytrap as big
as a door: a rosette of green leaves on the ground, a thick stalk, two great lobes of its trap, green outside and red inside,
fringed with long pale cilia like teeth, nectar glistening on their rims. Its jaw snaps, its nectar draws Nova in, its acid seeds
burn. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
P #357060 20,84 28,72 40,78 [rosette]
P #357060 80,84 72,72 60,78 [rosette]
P #5aa886 30,86 42,70 50,80 58,70 70,86 [rosette : avant]
P #9fe0b8 40,82 46,74 50,80 [rosette : clair]
T4 #357060 50,80 50,56 [tige]
T1 #9fe0b8 48,78 48,58 [tige : reflet]
P #5aa886 28,52 36,36 56,30 72,38 74,52 [lobe : haut]
P #c2408c 34,52 40,42 56,36 68,42 70,52 [lobe : haut, dedans]
T1 #e8fdff 28,52 24,44 [lobe : haut, cil]
T1 #e8fdff 36,52 34,44 [lobe : haut, cil]
T1 #e8fdff 46,52 46,44 [lobe : haut, cil]
T1 #e8fdff 56,52 58,44 [lobe : haut, cil]
T1 #e8fdff 66,52 68,44 [lobe : haut, cil]
T1 #e8fdff 74,52 80,46 [lobe : haut, cil]
T1 #9fe0b8 36,40 54,32 [lobe : haut, reflet]
P #5aa886 28,56 74,56 70,70 56,74 36,72 [lobe : bas]
P #c2408c 34,56 68,56 64,64 54,68 40,66 [lobe : bas, dedans]
T1 #e8fdff 30,56 26,62 [lobe : bas, cil]
T1 #e8fdff 40,56 40,62 [lobe : bas, cil]
T1 #e8fdff 52,56 52,62 [lobe : bas, cil]
T1 #e8fdff 62,56 64,62 [lobe : bas, cil]
T1 #e8fdff 72,56 76,62 [lobe : bas, cil]
E #9ff0ff 44,50 46,52 [nectar]
E #9ff0ff 58,58 60,60 [nectar]
E #4c1a38 46,60 54,68 [logement du coeur]
E #e07cff 47,61 53,67 [coeur]
E #fbe4ff 47,61 48,62 [point blanc]
"""


def graines(k):
    """The acid seeds it spits: green drops flying up out of its jaw."""
    return [Em("#7cf0a8", 60 + 6 * i + 4 * k, 40 - 6 * k - 2 * i, 63 + 6 * i + 4 * k, 43 - 6 * k - 2 * i, "graine")
            for i in range(3) if 63 + 6 * i + 4 * k < 96 and 40 - 6 * k - 2 * i > 2]


class Dionee(BossJardin):
    ID = "dionee"
    W, H = 100, 88
    SHIFT = (0, 0)
    BOX = (20, 30, 80, 86)                 # pivot [50, 86]: its rosette
    MARKS = lis(DESSIN)
    ARME = (("lobe : haut", "lobe : haut, dedans", "lobe : haut, cil", "lobe : haut, reflet", "nectar"), (30, 54))
    TETE = (("lobe",), (50, 56))
    PATTES = (("rosette",), (50, 82))
    PIED = (50, 84)
    A, B = "graines", "nectar"
    SWING = (-30, 14)
    TERNE = {"lobe": "#357060", "rosette": "#1e3f3c", "tige": "#1e3f3c"}
    POUSSIERE = poussiere("#357060", [(36, 84), (62, 84)]) + poussiere("#c2408c", [(50, 83)])

    def fx_a(self, k):
        return graines(k)

    def fx_b(self, k):
        return etincelles("#9ff0ff", (50, 56), 12 + 8 * k, 8, 0.2 * k)


emit(Dionee, __name__)
