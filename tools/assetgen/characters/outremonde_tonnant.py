"""Outremonde, la Mer de nuages (1er janvier): Le Tonnant (110x84, box 58x40), the winged storm bull, one of the six lords of the
sky. Seen from the side, heading right: a massive black-blue body with a storm-grey belly, zigzags of lightning down its flank,
a heavy head with a pale muzzle and a yellow eye, two bone horns curving forward, its legs tucked under it, a thin tail with a
tuft, two great wings of storm cloud (the far one raised, the near one swept down), a heart of lightning in its shoulder. Its
rows: om_kit_nuages_vol.Volant (the beat of its wings, its tail swinging). Drawn by the kit om_kit_nuages."""
from om_kit_nuages_vol import *  # noqa: F401,F403

DESSIN = """
P #8e9cc8 52,40 46,22 34,12 20,12 30,22 26,26 40,36 [aile : haute]
P #5c6898 50,40 44,26 34,18 40,30 [aile : haute, reflet]
T1 #232846 30,46 18,52 14,58 [queue]
E #384068 10,55 17,62 [queue : touffe]
P #1a1630 40,58 35,69 42,69 47,60 [pattes]
P #1a1630 62,58 59,69 66,69 69,60 [pattes]
E #232846 28,36 78,62 [corps]
E #384068 34,50 74,63 [corps : ventre]
T1 #ffe066 38,42 45,47 42,52 50,57 [zébrure]
T1 #ffe066 64,40 68,46 66,50 [zébrure]
E #232846 72,34 94,54 [tête]
E #5c6898 86,44 99,55 [tête : mufle]
E #1a1630 94,48 95,49 [naseau]
P #c49a6c 77,37 73,31 76,25 80,30 81,37 [corne : haute]
P #e9e2c4 83,36 85,29 91,24 96,24 90,29 88,37 [corne : avant]
E #ffe066 81,40 84,42 [oeil]
P #c6cfe8 56,50 46,64 32,74 22,76 34,66 30,64 44,54 [aile : basse]
P #8e9cc8 54,52 46,62 36,70 46,56 [aile : basse, reflet]
E #a8742a 51,42 61,51 [logement du coeur]
E #ffe066 52,43 60,50 [coeur]
E #fffbe0 54,44 55,45 [point blanc]
"""


class Tonnant(Volant):
    ID = "tonnant"
    W, H = 110, 84
    BOX = (32, 22, 90, 62)                 # x 32..90, y 22..62: pivot [61, 62]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = (61, 48)
    HIGH = ("aile : haute",)
    LOW = ("aile : basse",)
    TAIL = ("queue",)
    ROOT = (52, 48)
    TAIL_A, TAIL_B = (30, 46), (12, 58)
    NOSE = (99, 48)
    SPARK = "#ffe066"
    BEAT = 0.9
    TILT = 0.7
    HOT = {"zébrure": "#fffbe0", "oeil": "#fffbe0", "corne": "#fffbe0"}
    DULL = {"corps": "#1a1630", "corps : ventre": "#232846", "aile": "#384068", "tête": "#1a1630", "zébrure": "#a8742a",
            "corne": "#96704c"}
    DUST = ("#5c6898", [(50, 70), (60, 72), (70, 70)])


emit(Tonnant, __name__)
