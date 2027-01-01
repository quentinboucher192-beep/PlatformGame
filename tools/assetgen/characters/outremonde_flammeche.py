"""Outremonde, la Mer de nuages (1er janvier): Flammèche (44x36, box 18x14), an ember swift, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A small swift of embers, heading right: an orange body with a golden belly, a dark head, an ember eye, scythe wings, a forked tail burning yellow at its tips, a rose heart. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #8a4a1c 22,17 16,8 6,5 14,12 20,18 [aile : haute]
P #e08a2c 12,19 4,15 8,19 4,23 [queue]
P #ffc24a 8,19 2,16 5,20 2,24 [queue : flamme]
E #e08a2c 12,16 30,22 [corps]
E #ffc24a 15,19 29,23 [corps : ventre]
E #8a4a1c 26,14 34,21 [tête]
P #4a3228 33,17 38,18 33,19 [bec]
E #fff2b0 30,16 31,17 [oeil]
P #e08a2c 22,20 16,27 6,31 14,26 19,21 [aile : basse]
E #6e1f52 19,17 24,22 [logement du coeur]
E #ff7cc0 20,18 23,21 [coeur]
E #ffe0f2 21,19 21,19 [point blanc]
"""


class Flammeche(Volant):
    ID = "flammeche"
    W, H = 44, 38
    SHIFT = (3, 1)
    BOX = (15, 11, 33, 25)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (21, 19)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("queue", "queue : flamme")
    ROOT = (21, 19)
    TAIL_A, TAIL_B = (12, 19), (2, 20)
    NOSE = (38, 18)
    SPARK = "#ffc24a"
    BEAT = 1.0
    TILT = 1.0
    HOT = {"queue : flamme": "#fff2b0", "corps : ventre": "#fff2b0"}
    DULL = {"corps": "#8a4a1c", "aile": "#4a3228", "queue": "#4a3228", "tête": "#4a3228"}
    DUST = ("#a8742a", [(16, 30), (21, 32), (26, 30)])


emit(Flammeche, __name__)
