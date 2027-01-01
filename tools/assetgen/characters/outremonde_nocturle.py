"""Outremonde, la Mer de nuages (1er janvier): La Nocturle (96x84, box 46x44), the owl of the eclipse, one of the six lords of the
sky. Seen from the side, its round face turned to us: a body of night violet with a paler speckled breast, a great head with
two ear tufts, a pale face disk, two moon-white eyes half eaten by black (the eclipse), a small amber beak, amber talons, two
wings of night (the far one raised, the near one swept down), a short tail, a dusk-rose heart in its breast. Its rows:
om_kit_nuages_vol.Volant (the beat of its wings). Drawn by the kit om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #3a3474 48,40 40,22 26,12 16,14 26,24 22,30 36,40 [aile : haute]
P #5e58a8 46,40 38,26 28,20 36,32 [aile : haute, reflet]
P #3a3474 32,58 18,65 20,70 34,63 [queue]
P #f0b43c 46,69 43,77 49,74 [serres]
P #f0b43c 57,69 56,78 60,73 [serres]
E #5e58a8 30,34 68,71 [corps]
E #8a84d0 40,48 64,70 [corps : poitrail]
E #5e58a8 44,62 46,64 [corps : moucheture]
E #5e58a8 60,62 62,64 [corps : moucheture]
E #5e58a8 50,66 52,68 [corps : moucheture]
P #3a3474 48,23 45,11 55,20 [tête : aigrette]
P #3a3474 70,20 77,11 75,25 [tête : aigrette]
E #5e58a8 44,19 77,48 [tête]
E #b4b0ec 50,23 74,46 [tête : disque]
E #f4f2ff 52,27 61,36 [oeil : lune]
E #f4f2ff 63,27 72,36 [oeil : lune]
E #1a1630 55,29 59,35 [oeil]
E #1a1630 66,29 70,35 [oeil]
P #f0b43c 61,37 65,37 63,43 [bec]
P #5e58a8 50,48 40,60 26,72 16,74 28,64 24,62 38,52 [aile : basse]
P #8a84d0 48,50 40,58 30,66 40,54 [aile : basse, reflet]
E #6e2e56 51,52 61,61 [logement du coeur]
E #f0a0c0 52,53 60,60 [coeur]
E #ffe0ec 54,54 55,55 [point blanc]
"""


class Nocturle(Volant):
    ID = "nocturle"
    W, H = 96, 84
    BOX = (28, 32, 74, 76)                 # x 28..74, y 32..76: pivot [51, 76]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (51, 52)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("queue",)
    ROOT = (46, 48)
    TAIL_A, TAIL_B = (32, 62), (18, 68)
    NOSE = (66, 40)
    SPARK = "#b4b0ec"
    TILT = 0.6
    HOT = {"oeil : lune": "#ffe0ec", "tête : disque": "#dcd8f8"}
    DULL = {"corps": "#3a3474", "corps : poitrail": "#5e58a8", "aile": "#1a1630", "tête": "#3a3474", "tête : disque": "#5e58a8",
            "oeil : lune": "#8a84d0"}
    DUST = ("#5e58a8", [(42, 78), (51, 80), (60, 78)])


emit(Nocturle, __name__)
