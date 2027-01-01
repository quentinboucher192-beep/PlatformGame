"""Outremonde, la Mer de nuages (1er janvier): Volétine (40x52, box 18x22), a paper kite, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A diamond of paper on two crossed spars, cream above and dusk-pink below, a rose heart painted in its middle like an eye, a tail of string with two bows. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
T1 #6e4b36 20,34 18,40 22,45 19,50 [queue]
P #c2408c 17,41 14,38 15,43 [queue : noeud]
P #c2408c 21,46 24,43 24,48 [queue : noeud]
P #e9e2c4 20,8 31,20 9,20 [papier : haut]
P #f0a0c0 9,20 31,20 20,34 [papier : bas]
T1 #6e4b36 20,9 20,33 [baguette]
T1 #6e4b36 10,20 30,20 [baguette]
E #6e1f52 17,17 23,23 [logement du coeur]
E #ff7cc0 18,18 22,22 [coeur]
E #ffe0f2 19,19 19,19 [point blanc]
"""


class Voletine(Volant):
    ID = "voletine"
    W, H = 40, 52
    BOX = (11, 10, 29, 32)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (20, 20)
    HIGH = ("papier : haut",)
    LOW = ("papier : bas",)
    TAIL = ("queue", "queue : noeud")
    ROOT = (20, 20)
    TAIL_A, TAIL_B = (20, 34), (20, 50)
    NOSE = (20, 34)
    SPARK = "#ffe0ec"
    BEAT = 0.3
    TILT = 0.8
    HOT = {"papier : bas": "#ffe0ec"}
    DULL = {"papier": "#b8608a", "baguette": "#4a3228", "queue": "#4a3228"}
    DUST = ("#e9e2c4", [(15, 44), (20, 46), (25, 44)])


emit(Voletine, __name__)
