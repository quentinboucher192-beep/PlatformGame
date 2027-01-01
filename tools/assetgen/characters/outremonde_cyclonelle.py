"""Outremonde, la Mer de nuages (1er janvier): La Cyclonelle (100x72, box 56x30), the swift of the tornadoes, one of the six lords
of the sky. Seen from the side, heading right: a long storm-grey body, a short head with a black hooked beak, two scythe wings
(the far one raised behind, the near one swept down), a deep forked tail, mint streaks of wind along its wings and round it, a
mint heart in its breast. Its rows: om_kit_nuages_vol.Volant (the beat of its scythes). Drawn by the kit om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #232846 32,44 14,35 20,44 [queue : haute]
P #232846 32,46 14,55 20,46 [queue : basse]
P #384068 50,40 40,24 24,14 14,12 30,22 44,38 [aile : haute]
P #5c6898 48,39 38,26 26,18 38,30 [aile : haute, reflet]
T1 #7cf0a8 24,12 36,11 46,14 [vent : haut]
E #5c6898 30,38 72,50 [corps]
E #c6cfe8 38,45 70,51 [corps : ventre]
E #384068 62,37 77,47 [tête]
P #232846 75,41 84,43 75,45 [bec]
E #f4f2ff 68,39 72,43 [oeil : blanc]
E #1a1630 70,40 71,42 [oeil]
P #5c6898 52,46 40,56 22,62 12,62 28,56 44,48 [aile : basse]
P #8e9cc8 50,47 40,54 28,59 42,50 [aile : basse, reflet]
T1 #7cf0a8 46,49 34,57 20,62 [aile : basse, vent]
T1 #eafff4 30,66 44,67 56,64 [vent : bas]
E #1f6b45 48,41 56,47 [logement du coeur]
E #7cf0a8 49,42 55,46 [coeur]
E #eafff4 51,43 51,43 [point blanc]
"""


class Cyclonelle(Volant):
    ID = "cyclonelle"
    W, H = 100, 72
    BOX = (24, 28, 80, 58)                 # x 24..80, y 28..58: pivot [52, 58]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (52, 44)
    HIGH = ("aile : haute", "vent : haut")
    LOW = ("aile : basse", "vent : bas")
    TAIL = ("queue",)
    ROOT = (50, 44)
    TAIL_A, TAIL_B = (32, 45), (14, 45)
    NOSE = (84, 43)
    SPARK = "#7cf0a8"
    HOT = {"aile : basse, vent": "#eafff4", "vent": "#eafff4"}
    DULL = {"corps": "#384068", "corps : ventre": "#5c6898", "aile": "#232846", "tête": "#232846", "vent": "#2fb98a",
            "queue": "#1a1630"}
    DUST = ("#8e9cc8", [(44, 62), (54, 64), (64, 62)])


emit(Cyclonelle, __name__)
