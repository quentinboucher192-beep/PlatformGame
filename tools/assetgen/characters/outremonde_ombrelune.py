"""Outremonde, la Mer de nuages (1er janvier): Ombrelune (48x42, box 20x16), a night moth, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). Seen from the side: a furry night-violet body, great wings of night each with a pale moon spot, a lavender head with two feathered antennae, a dusk-rose heart. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #3a3474 24,20 18,8 6,6 8,13 18,20 [aile : haute]
E #dcd8f8 10,9 14,13 [aile : haute, lune]
E #5e58a8 10,18 20,24 [corps : abdomen]
E #5e58a8 14,17 32,25 [corps]
E #8a84d0 28,15 35,22 [tête]
T1 #b4b0ec 33,16 38,10 [antenne]
T1 #b4b0ec 34,17 40,13 [antenne]
E #f4f2ff 31,17 33,19 [oeil]
P #5e58a8 24,22 16,32 6,36 8,28 18,22 [aile : basse]
E #f4f2ff 10,29 14,33 [aile : basse, lune]
E #6e2e56 20,18 25,23 [logement du coeur]
E #f0a0c0 21,19 24,22 [coeur]
E #ffe0ec 22,20 22,20 [point blanc]
"""


class Ombrelune(Volant):
    ID = "ombrelune"
    W, H = 48, 42
    BOX = (12, 14, 32, 30)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (22, 22)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ()
    ROOT = (22, 21)
    TAIL_A, TAIL_B = (0, 0), (0, 0)
    NOSE = (38, 18)
    SPARK = "#b4b0ec"
    BEAT = 1.0
    TILT = 0.8
    HOT = {"aile : haute, lune": "#ffe0ec", "aile : basse, lune": "#ffe0ec"}
    DULL = {"corps": "#3a3474", "aile": "#1a1630", "tête": "#3a3474"}
    DUST = ("#5e58a8", [(16, 34), (22, 36), (28, 34)])


emit(Ombrelune, __name__)
