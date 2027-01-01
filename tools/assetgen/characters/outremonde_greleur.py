"""Outremonde, la Mer de nuages (1er janvier): Le Grêleur (100x80, box 60x46), the hail cloud, one of the six lords of the sky. A
big heap of dark violet cloud, paler bumps on its top and a near-black underside, an angry face on its right (two pale eyes
under black brows, a square mouth), two fists of ice hanging under it on short arms of cloud (icicles on the near one), a few
hailstones dropping under its belly, a heart of lightning in its middle. Its rows: om_kit_nuages_vol.Volant (its fists rise and
fall round its middle, the hail bobs, it barely tips). Drawn by the kit om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
T2 #5e58a8 32,50 30,59 [bras : gauche]
E #b4b0ec 23,58 38,70 [poing : gauche]
E #dcd8f8 26,59 32,63 [poing : gauche, reflet]
E #3a3474 22,42 80,57 [nuage : dessous]
E #5e58a8 13,22 87,52 [nuage : fond]
E #8a84d0 19,13 52,40 [nuage : bosse]
E #8a84d0 44,9 80,38 [nuage : bosse]
E #b4b0ec 26,15 45,29 [nuage : crête]
E #b4b0ec 52,11 71,25 [nuage : crête]
E #f4f2ff 58,28 64,34 [oeil : blanc]
E #f4f2ff 68,28 74,34 [oeil : blanc]
E #1a1630 61,30 63,33 [oeil]
E #1a1630 71,30 73,33 [oeil]
T2 #232846 56,26 65,29 [sourcil]
T2 #232846 67,29 76,26 [sourcil]
P #232846 62,40 73,40 71,44 64,44 [bouche]
E #a8742a 41,37 51,47 [logement du coeur]
E #ffe066 42,38 50,46 [coeur]
E #fffbe0 44,40 45,41 [point blanc]
E #dcd8f8 43,60 47,64 [grêle]
E #c6cfe8 51,64 55,68 [grêle]
E #dcd8f8 46,69 49,72 [grêle]
T2 #8a84d0 68,52 70,61 [bras : droit]
E #dcd8f8 62,60 79,73 [poing : droit]
E #f4f2ff 65,61 72,65 [poing : droit, reflet]
P #f4f2ff 64,61 61,55 67,60 [poing : droit, glaçon]
P #f4f2ff 76,62 79,56 78,63 [poing : droit, glaçon]
"""


class Greleur(Volant):
    ID = "greleur"
    W, H = 100, 80
    BOX = (20, 14, 80, 60)                 # x 20..80, y 14..60: pivot [50, 60]; its fists hang below
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (50, 40)
    HIGH = ("poing : gauche", "bras : gauche")
    LOW = ("poing : droit", "bras : droit")
    TAIL = ("grêle",)
    ROOT = (50, 48)
    TAIL_A, TAIL_B = (50, 58), (50, 72)
    NOSE = (76, 42)
    SPARK = "#dcd8f8"
    BEAT = 0.8
    TILT = 0.4
    HOT = {"poing": "#f4f2ff", "oeil : blanc": "#ffe066"}
    DULL = {"nuage": "#3a3474", "nuage : crête": "#5e58a8", "poing": "#8a84d0", "bras": "#5e58a8", "grêle": "#8a84d0"}
    DUST = ("#8a84d0", [(40, 66), (50, 68), (60, 66)])


emit(Greleur, __name__)
