"""Outremonde, la Mer de nuages (1er janvier): Plumeau (44x40, box 18x16), a down bird, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A round bird all of white down, two tufts on its head, a rose-white belly, pale wings, a short amber beak, a rose heart. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #dcd8f8 22,18 16,8 6,6 10,13 18,20 [aile : haute]
P #dcd8f8 10,22 3,20 5,24 3,28 11,25 [queue]
P #f4f2ff 14,15 12,9 17,13 [corps : duvet]
P #f4f2ff 20,13 20,7 23,12 [corps : duvet]
E #f4f2ff 11,14 31,30 [corps]
E #ffe0ec 14,22 30,31 [corps : ventre]
E #1a1630 25,18 26,19 [oeil]
P #f0b43c 30,20 35,21 30,23 [bec]
P #dcd8f8 22,24 16,32 6,35 10,29 18,24 [aile : basse]
E #6e1f52 17,21 22,26 [logement du coeur]
E #ff7cc0 18,22 21,25 [coeur]
E #ffe0f2 19,23 19,23 [point blanc]
"""


class Plumeau(Volant):
    ID = "plumeau"
    W, H = 44, 40
    BOX = (12, 14, 30, 30)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (21, 22)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("queue",)
    ROOT = (20, 21)
    TAIL_A, TAIL_B = (10, 24), (3, 24)
    NOSE = (35, 21)
    SPARK = "#f4f2ff"
    BEAT = 1.0
    TILT = 0.8
    HOT = {"corps : ventre": "#fffbe0"}
    DULL = {"corps": "#b4b0ec", "aile": "#8a84d0", "queue": "#8a84d0"}
    DUST = ("#dcd8f8", [(15, 32), (21, 34), (27, 32)])


emit(Plumeau, __name__)
