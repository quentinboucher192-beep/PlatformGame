"""Outremonde, la Mer de nuages (1er janvier): Orageon (48x42, box 22x16), a little storm cloud, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A small heap of dark storm cloud with two paler bumps, a frowning eye on its right, a bolt of lightning hanging under it, a heart of lightning. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
E #384068 10,16 38,30 [nuage]
E #5c6898 12,10 26,24 [bosse]
E #5c6898 22,8 36,22 [bosse]
E #8e9cc8 15,11 23,17 [bosse : reflet]
E #8e9cc8 25,9 32,15 [bosse : reflet]
E #f4f2ff 27,18 30,21 [oeil : blanc]
E #1a1630 28,19 29,20 [oeil]
T1 #232846 26,16 31,17 [sourcil]
T2 #ffe066 22,30 19,34 23,34 20,38 [éclair]
E #a8742a 15,19 21,25 [logement du coeur]
E #ffe066 16,20 20,24 [coeur]
E #fffbe0 17,21 17,21 [point blanc]
"""


class Orageon(Volant):
    ID = "orageon"
    W, H = 48, 42
    BOX = (13, 14, 35, 30)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (24, 22)
    HIGH = ("bosse", "bosse : reflet")
    LOW = ()
    TAIL = ("éclair",)
    ROOT = (24, 20)
    TAIL_A, TAIL_B = (22, 30), (20, 38)
    NOSE = (30, 24)
    SPARK = "#ffe066"
    BEAT = 0.5
    TILT = 0.3
    HOT = {"éclair": "#fffbe0", "oeil : blanc": "#ffe066"}
    DULL = {"nuage": "#232846", "bosse": "#384068", "éclair": "#a8742a"}
    DUST = ("#5c6898", [(18, 32), (24, 34), (30, 32)])


emit(Orageon, __name__)
