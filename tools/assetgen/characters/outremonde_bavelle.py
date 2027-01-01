"""Outremonde, les Jardins à l'envers (1er janvier): la Bavelle (40x28, box 20x10), a slug of dew: a translucent pale-blue body
with a darker back, two eye-stalks with black tips, a trail of slime behind it. Its slime sticks, its spit falls upward. Drawn by
the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T1 #9ff0ff 4,25 10,25 [bave]
P #5cc0e0 8,25 12,18 22,16 30,18 33,23 32,25 [corps]
P #9ff0ff 12,22 16,19 24,18 28,20 26,22 [corps : clair]
E #e8fdff 17,19 19,20 [corps : reflet]
T1 #2e7898 10,24 31,24 [corps : ombre]
T1 #5cc0e0 28,18 30,12 [corne]
T1 #5cc0e0 31,19 34,13 [corne]
E #140e1c 29,11 31,13 [corne : oeil]
E #140e1c 33,12 35,14 [corne : oeil]
E #2e7898 19,20 23,24 [logement du coeur]
E #e07cff 20,21 22,23 [coeur]
E #fbe4ff 20,21 20,21 [point blanc]
"""


class Bavelle(PetiteJardin):
    ID = "bavelle"
    W, H = 52, 28
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (16, 15, 36, 25)                 # pivot [26, 25]
    MARKS = lis(DESSIN)
    ARME = (("corps",), (30, 22))
    TETE = (("corne",), (29, 18))
    PIED = (20, 25)
    A = "bave"
    SWING = (-10, 12)
    TERNE = {"corps": "#2e7898", "corne": "#2e7898"}
    POUSSIERE = poussiere("#5cc0e0", [(14, 24), (24, 24)])

    def fx_a(self, k):
        return goutte(34 + k, 18 - 3 * k, "crachat")


emit(Bavelle, __name__)
