"""Outremonde, la Mer de nuages (1er janvier): Comételle (48x36, box 20x14), a comet swallow, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A dark-blue swallow with a rose throat, a black beak, scythe wings, and for a tail the streaming fire of a comet, a heart of lightning. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #384068 24,16 18,7 8,5 14,11 20,17 [aile : haute]
P #ffc24a 12,18 2,14 4,19 2,24 [queue : comète]
P #e08a2c 12,18 5,16 7,19 5,22 [queue : feu]
E #384068 12,15 30,21 [corps]
E #f0a0c0 16,18 29,22 [corps : gorge]
E #232846 26,13 34,20 [tête]
P #1a1630 33,16 38,17 33,18 [bec]
E #f4f2ff 30,15 31,16 [oeil]
P #384068 24,19 18,27 8,31 14,25 20,20 [aile : basse]
E #a8742a 18,16 23,21 [logement du coeur]
E #ffe066 19,17 22,20 [coeur]
E #fffbe0 20,18 20,18 [point blanc]
"""


class Cometelle(Volant):
    ID = "cometelle"
    W, H = 48, 38
    SHIFT = (3, 1)
    BOX = (15, 11, 35, 25)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (22, 18)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("queue : comète", "queue : feu")
    ROOT = (22, 18)
    TAIL_A, TAIL_B = (12, 18), (2, 19)
    NOSE = (38, 17)
    SPARK = "#ffc24a"
    BEAT = 1.0
    TILT = 1.0
    HOT = {"queue : comète": "#fff2b0", "queue : feu": "#ffc24a"}
    DULL = {"corps": "#232846", "aile": "#1a1630", "queue": "#8a4a1c"}
    DUST = ("#5c6898", [(17, 30), (22, 32), (27, 30)])


emit(Cometelle, __name__)
