"""Outremonde, la Mer de nuages (1er janvier): Nimbule (48x44, box 24x20), a cloud sheep, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A fleece of storm cloud in tight pale curls, a black face with a pale eye and a little horn, four black legs dangling under it, a zigzag of lightning in its wool, a heart of lightning. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
T2 #232846 14,31 13,37 [patte]
T2 #232846 20,32 20,38 [patte]
T2 #232846 26,32 27,38 [patte]
T2 #232846 31,30 33,36 [patte]
E #b4b0ec 8,12 36,32 [laine]
E #dcd8f8 10,10 22,22 [laine : boucle]
E #dcd8f8 20,8 32,20 [laine : boucle]
E #dcd8f8 12,20 24,30 [laine : boucle]
E #dcd8f8 24,18 34,28 [laine : boucle]
T1 #ffe066 16,15 19,18 17,21 [zébrure]
E #232846 32,14 42,24 [tête]
E #f4f2ff 37,17 39,19 [oeil]
P #c49a6c 33,14 31,10 36,13 [corne]
E #a8742a 20,20 26,26 [logement du coeur]
E #ffe066 21,21 25,25 [coeur]
E #fffbe0 22,22 22,22 [point blanc]
"""


class Nimbule(Volant):
    ID = "nimbule"
    W, H = 48, 44
    BOX = (10, 14, 34, 34)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (22, 24)
    HIGH = ("laine : boucle",)
    LOW = ("patte",)
    TAIL = ()
    ROOT = (22, 24)
    TAIL_A, TAIL_B = (0, 0), (0, 0)
    NOSE = (40, 20)
    SPARK = "#ffe066"
    BEAT = 0.4
    TILT = 0.4
    HOT = {"zébrure": "#fffbe0", "laine : boucle": "#f4f2ff"}
    DULL = {"laine": "#5e58a8", "laine : boucle": "#8a84d0", "tête": "#1a1630"}
    DUST = ("#b4b0ec", [(16, 36), (22, 38), (28, 36)])


emit(Nimbule, __name__)
