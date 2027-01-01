"""Outremonde, la Mer de nuages (1er janvier): L'Embrasée (110x80, box 62x34), the crane of the sunset, one of the six lords of the
sky. Seen from the side in flight, heading right: an ember-orange body with a golden belly, a long neck stretched forward, a
golden head with a crimson cap and a long amber beak, two great wings of embers (the far one raised, the near one swept down)
with dusk-purple tips, long dark legs trailing behind, a rose heart in its breast. Its rows: om_kit_nuages_vol.Volant (the beat
of its wings, its legs swinging). Drawn by the kit om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 40,50 14,54 [pattes]
T1 #4a3228 40,52 16,58 [pattes]
P #8a4a1c 56,44 50,28 38,18 22,12 17,16 30,24 42,34 48,44 [aile : haute]
P #6e2e56 27,14 17,16 24,21 31,18 [aile : haute, bout]
P #6e2e56 38,44 26,42 30,49 [plumes]
E #e08a2c 36,40 70,52 [corps]
E #ffc24a 42,46 68,53 [corps : ventre]
T3 #e08a2c 66,44 78,36 86,34 [cou]
T1 #ffc24a 68,47 79,40 86,38 [cou : gorge]
E #ffc24a 84,30 94,38 [tête]
E #c2408c 86,29 91,32 [tête : calotte]
E #1a1630 89,32 90,33 [oeil]
P #f0b43c 93,33 106,35 93,37 [bec]
P #e08a2c 58,50 48,60 34,68 20,73 17,69 30,62 44,54 50,50 [aile : basse]
P #ffc24a 56,51 47,58 36,64 46,55 [aile : basse, reflet]
P #6e2e56 25,71 17,69 25,65 31,66 [aile : basse, bout]
E #6e1f52 50,43 58,50 [logement du coeur]
E #ff7cc0 51,44 57,49 [coeur]
E #ffe0f2 53,45 53,45 [point blanc]
"""


class Embrasee(Volant):
    ID = "embrasee"
    W, H = 110, 80
    BOX = (30, 28, 92, 62)                 # x 30..92, y 28..62: pivot [61, 62]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (61, 46)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("pattes",)
    ROOT = (56, 48)
    TAIL_A, TAIL_B = (40, 51), (14, 55)
    NOSE = (106, 34)
    SPARK = "#ffc24a"
    TILT = 0.6
    HOT = {"aile : basse, reflet": "#fff2b0", "corps : ventre": "#fff2b0", "cou : gorge": "#fff2b0"}
    DULL = {"corps": "#8a4a1c", "corps : ventre": "#a8742a", "aile": "#6e2e56", "cou": "#8a4a1c", "tête": "#a8742a",
            "bec": "#5c3e1e"}
    DUST = ("#a8742a", [(50, 70), (60, 72), (70, 70)])


emit(Embrasee, __name__)
