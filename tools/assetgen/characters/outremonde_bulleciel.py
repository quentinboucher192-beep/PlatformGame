"""Outremonde, la Mer de nuages (1er janvier): Bulleciel (44x48, box 20x22), a bubble jellyfish, one of the twelve creatures of the sky
of its second fauna (tools/contentgen/outremonde_nuages_faune.py). A bell of pale mist, a paler shine on its dome, four lavender filaments trailing under it, two bubbles drifting beside it, a dusk-rose heart in the bell. Its rows: om_kit_nuages_vol.Volant. Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
T1 #8a84d0 15,24 14,30 16,36 14,42 [filament]
T1 #8a84d0 20,24 21,31 19,38 [filament]
T1 #8a84d0 25,24 24,32 26,40 [filament]
T1 #8a84d0 30,24 31,30 29,36 [filament]
E #b4b0ec 12,8 32,26 [cloche]
E #dcd8f8 14,9 30,20 [cloche : reflet]
E #f4f2ff 16,10 21,14 [cloche : lueur]
E #dcd8f8 35,10 39,14 [bulle]
E #dcd8f8 5,15 8,18 [bulle]
E #6e2e56 19,14 25,20 [logement du coeur]
E #f0a0c0 20,15 24,19 [coeur]
E #ffe0ec 21,16 21,16 [point blanc]
"""


class Bulleciel(Volant):
    ID = "bulleciel"
    W, H = 44, 48
    BOX = (12, 8, 32, 30)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (22, 20)
    HIGH = ("cloche", "cloche : reflet", "cloche : lueur")
    LOW = ()
    TAIL = ("filament",)
    ROOT = (22, 26)
    TAIL_A, TAIL_B = (22, 24), (22, 42)
    NOSE = (22, 14)
    SPARK = "#dcd8f8"
    BEAT = 0.4
    TILT = 0.3
    HOT = {"cloche : reflet": "#f4f2ff"}
    DULL = {"cloche": "#5e58a8", "filament": "#3a3474", "bulle": "#8a84d0"}
    DUST = ("#b4b0ec", [(16, 30), (22, 32), (28, 30)])


emit(Bulleciel, __name__)
