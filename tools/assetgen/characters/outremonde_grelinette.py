"""Outremonde, la Mer de nuages (1er janvier): Grêlinette (40x44, box 16x18), a hail fairy, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A tiny figure of ice: a pale head crowned with frost spikes, a gown that ends in a point, two pairs of frosted wings behind, a mint heart. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #dcd8f8 19,20 10,8 6,12 14,20 [aile : haute]
P #c6cfe8 19,22 8,26 6,30 15,24 [aile : basse]
E #f4f2ff 17,24 25,36 [corps]
P #c6cfe8 16,33 21,40 26,33 [corps : robe]
P #dcd8f8 18,15 17,9 21,13 [tête : givre]
P #dcd8f8 22,13 24,7 25,14 [tête : givre]
E #f4f2ff 17,14 27,24 [tête]
E #1a1630 24,18 25,19 [oeil]
E #1f6b45 19,27 24,32 [logement du coeur]
E #7cf0a8 20,28 23,31 [coeur]
E #eafff4 21,29 21,29 [point blanc]
"""


class Grelinette(Volant):
    ID = "grelinette"
    W, H = 40, 44
    BOX = (13, 18, 29, 36)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (21, 26)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ()
    ROOT = (19, 22)
    TAIL_A, TAIL_B = (0, 0), (0, 0)
    NOSE = (27, 20)
    SPARK = "#dcd8f8"
    BEAT = 1.0
    TILT = 0.6
    HOT = {"tête : givre": "#fffbe0", "aile": "#f4f2ff"}
    DULL = {"corps": "#8a84d0", "tête": "#8a84d0", "aile": "#5e58a8"}
    DUST = ("#c6cfe8", [(16, 40), (21, 41), (26, 40)])


emit(Grelinette, __name__)
