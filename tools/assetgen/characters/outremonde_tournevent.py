"""Outremonde, la Mer de nuages (1er janvier): Tournevent (40x44, box 18x24), a little whirlwind, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A funnel of storm-grey and pale air, wide at its top and thin at its point, mint streaks of wind round it, two chips of wood caught in it, a mint heart in its eye. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
E #8e9cc8 8,6 32,14 [trombe : haut]
E #c6cfe8 10,12 30,19 [trombe]
E #8e9cc8 12,17 28,24 [trombe]
E #c6cfe8 14,22 26,29 [trombe]
E #8e9cc8 16,27 24,33 [trombe]
E #c6cfe8 18,31 22,37 [trombe : pointe]
T1 #7cf0a8 9,10 18,12 [vent]
T1 #eafff4 24,20 29,19 [vent]
T1 #7cf0a8 14,28 19,29 [vent]
E #96704c 32,20 34,22 [débris]
E #96704c 6,26 8,28 [débris]
E #1f6b45 17,13 23,19 [logement du coeur]
E #7cf0a8 18,14 22,18 [coeur]
E #eafff4 19,15 19,15 [point blanc]
"""


class Tournevent(Volant):
    ID = "tournevent"
    W, H = 40, 44
    BOX = (11, 12, 29, 36)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (20, 22)
    HIGH = ("trombe : haut", "vent")
    LOW = ("trombe : pointe",)
    TAIL = ("débris",)
    ROOT = (20, 20)
    TAIL_A, TAIL_B = (6, 24), (34, 24)
    NOSE = (20, 16)
    SPARK = "#7cf0a8"
    BEAT = 0.5
    TILT = 0.3
    HOT = {"vent": "#eafff4"}
    DULL = {"trombe": "#5c6898", "vent": "#2fb98a"}
    DUST = ("#8e9cc8", [(15, 36), (20, 38), (25, 36)])


emit(Tournevent, __name__)
