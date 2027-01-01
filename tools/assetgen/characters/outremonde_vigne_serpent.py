"""Outremonde, les Jardins à l'envers (1er janvier, a lord of the place): La Vigne-Serpent (124x60, box 64x32), a vine that crawls
like a snake: a body of twisted green canes in coils along the ground, vine leaves along its back, tendrils that curl, a head made
of a bunch of dark grapes with two amber eyes and a forked tendril for a tongue. Its roots run under the floor, its canes cage Nova,
it bites and lunges. Drawn by the kit om_kit_jardins (BossJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T4 #357060 8,50 20,44 34,50 48,44 62,50 76,44 88,46 [corps]
T2 #5aa886 10,48 20,42 34,48 48,42 62,48 76,42 86,44 [corps : reflet]
T1 #1e3f3c 10,53 20,47 34,53 48,47 62,53 76,47 [corps : ombre]
T1 #6c4c3c 20,48 22,56 [racine]
T1 #6c4c3c 48,48 46,56 [racine]
T1 #6c4c3c 76,48 78,56 [racine]
P #5aa886 18,42 14,34 20,30 26,36 24,42 [feuille]
P #9fe0b8 19,39 18,34 22,34 [feuille : clair]
P #5aa886 44,40 42,30 50,28 54,34 50,40 [feuille]
P #9fe0b8 46,37 46,32 50,31 [feuille : clair]
P #5aa886 70,40 68,32 74,28 80,34 76,40 [feuille]
T1 #2f9a5c 30,44 32,38 28,36 30,34 [vrille]
T1 #2f9a5c 60,44 62,38 58,36 60,34 [vrille]
T1 #357060 88,46 96,36 [cou]
E #5e2678 92,28 104,40 [tête : grappe]
E #a848c8 100,30 110,42 [tête : grappe]
E #5e2678 96,36 106,46 [tête : grappe]
E #a848c8 104,38 112,46 [tête : grappe]
E #e07cff 101,31 103,33 [tête : reflet]
E #e07cff 105,39 107,41 [tête : reflet]
P #5aa886 94,28 100,20 104,26 [tête : feuille]
E #ffc24a 104,32 107,35 [oeil]
E #140e1c 105,33 106,34 [oeil : pupille]
T1 #2f9a5c 112,44 118,44 120,41 [langue]
T1 #2f9a5c 118,44 120,47 [langue]
E #321244 52,42 60,50 [logement du coeur]
E #e07cff 53,43 59,49 [coeur]
E #fbe4ff 53,43 54,44 [point blanc]
"""


def sarments(k):
    """The canes it sends out of the ground: green spikes rising before it."""
    return [Tm(2, "#357060", [(96 + 6 * i, 58), (97 + 6 * i, 58 - 4 - 4 * k)], "sarment") for i in range(3) if 97 + 6 * i < 128]


class VigneSerpent(BossJardin):
    ID = "vigne_serpent"
    W, H = 134, 60
    SHIFT = (2, 0)
    BOX = (32, 26, 96, 58)                 # pivot [64, 58]: along its coils
    MARKS = lis(DESSIN)
    ARME = (("cou", "tête", "oeil", "langue"), (88, 46))
    TETE = (("feuille", "vrille"), (48, 44))
    PATTES = (("racine",), (48, 50))
    PIED = (50, 54)
    A, B = "elan", "racine"
    SWING = (-25, 25)
    TERNE = {"corps": "#1e3f3c", "feuille": "#357060", "tête": "#321244"}
    POUSSIERE = poussiere("#357060", [(30, 56), (70, 56)]) + poussiere("#a848c8", [(100, 56)])

    def fx_a(self, k):
        return miettes("#9fe0b8", [(6 - k, 50), (10 - 2 * k, 46), (4, 54)])

    def fx_b(self, k):
        return sarments(k)


emit(VigneSerpent, __name__)
