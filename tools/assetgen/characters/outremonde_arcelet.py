"""Outremonde, la Mer de nuages (1er janvier): Arcelet (52x32, box 26x12), a little rainbow eel, one of the twelve creatures of the
sky of its second fauna (tools/contentgen/outremonde_nuages_faune.py). The small cousin of Le Serpentarc: a short body in a wave,
banded in the colours of the rainbow, a lavender forked fin, a violet head with a yellow eye and one rose plume, a dusk-rose
heart in its neck. Its rows: om_kit_nuages_vol.Volant (its waves deepen and flatten, its fin beats). Drawn by the kit
om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #8a84d0 11,15 4,11 6,16 4,21 11,17 [queue]
"""

TETE = """
P #ff7cc0 36,12 35,6 39,11 [crête]
E #5e58a8 34,10 44,19 [tête]
P #5e58a8 42,12 49,15 42,17 [tête : museau]
E #ffe066 40,12 41,13 [oeil]
E #6e2e56 30,12 36,18 [logement du coeur]
E #f0a0c0 31,13 35,17 [coeur]
E #ffe0ec 32,14 32,14 [point blanc]
"""

BANDES = ["#ff7cc0", "#ffc24a", "#ffe066", "#6fd58a", "#7cf0a8", "#8a84d0"]


def anneaux():
    """Seven rings of 8 pixels along a wave (3 pixels deep, 24 long), tail to neck; above the middle line they beat with HIGH,
    below with LOW."""
    out = []
    for i, x in enumerate(range(12, 38, 4)):
        cy = 15 - 3 * math.sin(TAU * (x - 12) / 24.0)
        y = round(cy)
        lab = "anneau : haut" if cy < 14.5 else "anneau : bas" if cy > 15.5 else "anneau : milieu"
        out.append(Em(BANDES[i % len(BANDES)], x - 4, y - 4, x + 4, y + 4, lab))
    return out


class Arcelet(Volant):
    ID = "arcelet"
    W, H = 52, 32
    BOX = (13, 10, 39, 22)                 # x 13..39, y 10..22: pivot [26, 22]
    MARKS = lis(DESSIN) + anneaux() + lis(TETE)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (26, 15)
    HIGH = ("anneau : haut",)
    LOW = ("anneau : bas",)
    TAIL = ("queue",)
    ROOT = (26, 15)
    TAIL_A, TAIL_B = (11, 15), (4, 15)
    NOSE = (49, 15)
    SPARK = "#ffe066"
    TILT = 0.5
    HOT = {"crête": "#fffbe0", "oeil": "#fffbe0"}
    DULL = {"anneau": "#5e58a8", "tête": "#3a3474", "crête": "#6e2e56", "queue": "#3a3474"}
    DUST = ("#8a84d0", [(20, 24), (26, 26), (32, 24)])

    def beat(self, k):
        d = (1.0 - k) * 3.0
        return [(self.sel(self.HIGH), move(0, d)), (self.sel(self.LOW), move(0, -d))]


emit(Arcelet, __name__)
