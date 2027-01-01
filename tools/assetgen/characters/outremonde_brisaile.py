"""Outremonde, la Mer de nuages (1er janvier): Brisaile (48x40, box 22x16), a squall gull, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). Seen from the side, heading right: a white body with a pale belly, grey wings (the far one raised), a short grey tail, a yellow beak, a heart of lightning. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #8e9cc8 24,20 18,10 8,6 14,12 20,20 [aile : haute]
P #c6cfe8 14,22 8,19 9,25 [queue]
E #f4f2ff 13,18 33,26 [corps]
E #dcd8f8 16,22 32,27 [corps : ventre]
E #f4f2ff 29,15 37,22 [tête]
P #f0b43c 36,18 42,19 36,21 [bec]
E #1a1630 33,17 34,18 [oeil]
P #8e9cc8 25,23 18,31 8,35 14,30 20,24 [aile : basse]
T1 #384068 8,35 13,33 [aile : basse, bout]
E #a8742a 21,20 26,25 [logement du coeur]
E #ffe066 22,21 25,24 [coeur]
E #fffbe0 23,22 23,22 [point blanc]
"""


class Brisaile(Volant):
    ID = "brisaile"
    W, H = 48, 40
    BOX = (13, 12, 35, 28)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (24, 22)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("queue",)
    ROOT = (23, 22)
    TAIL_A, TAIL_B = (14, 22), (8, 22)
    NOSE = (42, 19)
    SPARK = "#f4f2ff"
    BEAT = 1.0
    TILT = 1.0
    HOT = {"corps : ventre": "#fffbe0"}
    DULL = {"corps": "#8e9cc8", "aile": "#5c6898", "tête": "#8e9cc8"}
    DUST = ("#8e9cc8", [(18, 34), (24, 36), (30, 34)])


emit(Brisaile, __name__)
