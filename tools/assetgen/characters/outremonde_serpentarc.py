"""Outremonde, la Mer de nuages (1er janvier): Le Serpentarc (120x60, box 84x28), the rainbow serpent, one of the six lords of the
sky. Seen from the side, swimming right through the air: a long body in a wave, banded in the colours of the rainbow (rose,
amber, yellow, green, mint, lavender, again and again), a forked fin for a tail, a violet head with a long snout, a yellow eye,
pale barbels and a crest of three rainbow plumes, a dusk-rose heart in its neck. Its rows: om_kit_nuages_vol.Volant (its waves
deepen and flatten round its middle, its fin beats). Drawn by the kit om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #8a84d0 17,32 4,25 8,34 4,42 17,37 [queue]
P #5e58a8 15,33 8,29 10,34 8,39 15,36 [queue : reflet]
"""

TETE = """
P #ff7cc0 88,25 83,14 92,22 [crête]
P #ffe066 92,23 92,11 96,22 [crête]
P #7cf0a8 96,24 101,14 99,25 [crête]
E #5e58a8 85,24 104,38 [tête]
P #5e58a8 100,27 113,31 100,36 [tête : museau]
E #8a84d0 90,32 108,37 [tête : gorge]
E #ffe066 96,27 98,29 [oeil]
E #1a1630 97,28 97,28 [oeil : pupille]
T1 #ffe0f2 104,35 110,41 [barbe]
T1 #ffe0f2 100,36 103,43 [barbe]
E #6e2e56 79,29 87,37 [logement du coeur]
E #f0a0c0 80,30 86,36 [coeur]
E #ffe0ec 82,31 82,31 [point blanc]
"""

BANDES = ["#ff7cc0", "#ffc24a", "#ffe066", "#6fd58a", "#7cf0a8", "#8a84d0"]


def anneaux():
    """The body: 14 rings of 12 pixels along a wave (9 pixels deep, 44 pixels long), tail to neck, each a band of the rainbow
    with a pale belly under it; the rings above the middle line beat with HIGH, those below with LOW."""
    out = []
    for i, x in enumerate(range(18, 86, 5)):
        cy = 34 - 9 * math.sin(TAU * (x - 18) / 44.0)
        y = round(cy)
        lab = "anneau : haut" if cy < 33.5 else "anneau : bas" if cy > 34.5 else "anneau : milieu"
        out.append(Em(BANDES[i % len(BANDES)], x - 6, y - 6, x + 6, y + 6, lab))
        out.append(Em("#fff2b0", x - 4, y + 3, x + 4, y + 6, lab + ", ventre"))
    return out


class Serpentarc(Volant):
    ID = "serpentarc"
    W, H = 120, 60
    BOX = (20, 20, 104, 48)                # x 20..104, y 20..48: pivot [62, 48]
    MARKS = lis(DESSIN) + anneaux() + lis(TETE)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (62, 34)
    HIGH = ("anneau : haut",)
    LOW = ("anneau : bas",)
    TAIL = ("queue",)
    ROOT = (60, 34)
    TAIL_A, TAIL_B = (17, 34), (4, 34)
    NOSE = (113, 31)
    SPARK = "#ffe066"
    TILT = 0.5
    HOT = {"crête": "#fffbe0", "oeil": "#fffbe0"}
    DULL = {"anneau": "#5e58a8", "tête": "#3a3474", "crête": "#6e2e56", "queue": "#3a3474"}
    DUST = ("#8a84d0", [(50, 50), (62, 52), (74, 50)])

    def beat(self, k):
        """Its waves deepen (k > 1) or flatten (k < 1): the rings above the middle line move up or down whole, those below
        the other way (squashed round the middle, the rings would lose their round shape)."""
        d = (1.0 - k) * 7.0
        return [(self.sel(self.HIGH), move(0, d)), (self.sel(self.LOW), move(0, -d))]


emit(Serpentarc, __name__)
