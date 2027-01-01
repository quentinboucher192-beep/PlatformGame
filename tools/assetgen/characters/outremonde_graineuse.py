"""Outremonde, les Jardins à l'envers (1er janvier): la Graineuse (36x36, box 18x18), a ripe pod as big as a barrel, planted head
down: a swollen green-brown husk with ribs, a slit down its middle where the seeds show, a dry stem at its bottom in the earth. It
bursts in a crown of seeds; its slit bites. Drawn by the kit om_kit_jardins (PetiteJardin)."""
from om_kit_jardins import *  # noqa: F401,F403

DESSIN = """
T2 #6c4c3c 18,34 18,30 [tige]
E #5aa886 9,10 27,31 [cosse]
E #9fe0b8 12,12 18,20 [cosse : reflet]
T1 #357060 12,13 11,28 [cosse : côte]
T1 #357060 24,13 25,28 [cosse : côte]
P #44302c 17,11 19,11 20,24 16,24 [fente]
E #c8a888 17,14 19,16 [graine]
E #c8a888 17,18 19,20 [graine]
E #357060 13,22 17,26 [logement du coeur]
E #e07cff 14,23 16,25 [coeur]
E #fbe4ff 14,23 14,23 [point blanc]
"""


class Graineuse(PetiteJardin):
    ID = "graineuse"
    W, H = 48, 36
    SHIFT = (6, 0)                         # room for its strikes and its death
    BOX = (15, 16, 33, 34)                  # pivot [24, 34]
    MARKS = lis(DESSIN)
    ARME = (("fente", "graine"), (18, 24))
    TETE = (("cosse : côte",), (18, 30))
    PIED = (18, 33)
    A = "fente"
    SWING = (-6, 8)
    TERNE = {"cosse": "#357060", "graine": "#6c4c3c"}
    POUSSIERE = poussiere("#6c4c3c", [(14, 33), (22, 33)])

    def fx_a(self, k):
        return etincelles("#c8a888", (18, 20), 8 + 3 * k, 6, 0.3 * k)


emit(Graineuse, __name__)
