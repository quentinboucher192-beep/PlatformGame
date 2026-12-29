"""Outremonde, la Mer de nuages: La Crèvenue (40x32, box 18x16), a round bird of hail: a pale lavender body speckled with hail
stones, a short storm-grey wing, a fan of three stiff tail feathers, a long beak of ice, a dawn heart on its breast. It flies;
it pecks the cloud under Nova with three marks, and the cloud bursts where they are (the engine's « glyph »). Drawn by the kit
om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
P #5c6898 12,16 5,11 4,14 [queue : haut]
P #8e9cc8 12,18 3,17 4,20 [queue : milieu]
P #5c6898 12,20 4,23 6,25 [queue : bas]
E #b4b0ec 9,12 27,27 [corps]
E #f4f2ff 16,17 27,27 [poitrail]
E #dcd8f8 21,9 31,19 [tête]
P #c6cfe8 30,13 37,16 30,17 [bec]
T1 #f4f2ff 31,14 34,15 [bec : reflet]
E #1a1630 26,12 27,14 [oeil]
E #fffbe0 26,12 26,12 [oeil : éclat]
E #f4f2ff 12,16 13,17 [grêle : 1]
E #f4f2ff 15,22 16,23 [grêle : 2]
E #f4f2ff 11,21 12,22 [grêle : 3]
E #6e2e56 20,19 24,23 [logement du coeur]
E #f0a0c0 21,20 23,22 [coeur]
E #ffe0ec 21,20 21,20 [point blanc]
P #5c6898 20,16 11,14 8,18 13,21 20,20 [aile]
T1 #8e9cc8 18,17 12,16 [aile : plume]
E #8a84d0 17,26 19,29 [patte : 1]
E #8a84d0 21,26 23,29 [patte : 2]
"""

SHOULDER = (19, 17)
MID = (19, 20)
WING = ("aile",)
BEAK = ("bec",)
HEAD = ("tête", "bec", "oeil")
PALE, WHITE, CLEAR = "#dcd8f8", "#f4f2ff", "#fffbe0"


def marques(pts):
    """The three hail marks it pecks (the engine draws the runes themselves on the cloud)."""
    return [Em(CLEAR, x, y, x + 1, y + 1, "marque") for x, y in pts]


class Crevenue(Bete):
    ID = "crevenue"
    REGION = "nuages"
    W, H = 40, 32
    BOX = (10, 12, 28, 28)                 # x 10..28, y 12..28: pivot [19, 28]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        flap = lambda d: [(WING, turn(SHOULDER, d))]  # noqa: E731
        nod = lambda d: [(HEAD, turn((24, 18), d))]  # noqa: E731
        feet = [("patte", move(-1, -1))]
        idle = [F(moves=flap(0)), F(moves=flap(20), dy=-1), F(moves=flap(40), dy=-1), F(moves=flap(20)), F(moves=flap(-10), dy=1),
                F(moves=flap(-20) + nod(4), dy=1)]
        fly = [F(moves=flap(d) + feet, dy=y, tilt=6) for d, y in ((0, 0), (30, -1), (55, -1), (25, 0), (-15, 1), (-30, 1))]
        glow = {"bec": CLEAR}
        tele = [F(tilt=-10, moves=nod(-10) + flap(30), coeur=1), F(tilt=-16, moves=nod(-18) + flap(50), coeur=1, cols=glow),
                F(tilt=-20, moves=nod(-22) + flap(60), coeur=2, cols=glow),
                F(dx=tremble(3, 4), tilt=-20, moves=nod(-22) + flap(60), coeur=2, cols=glow)]
        attack = [F(tilt=30, moves=nod(20) + flap(-30), coeur=2, cols=glow, add=marques([(31, 29), (35, 29)])),
                  F(tilt=34, moves=nod(24) + flap(-40), coeur=1, add=marques([(27, 30), (31, 29), (35, 29)])),
                  F(tilt=16, moves=nod(10) + flap(-10), coeur=1)]
        recover = [F(tilt=-6, moves=flap(40), dy=-1), F(tilt=-3, moves=flap(20)), F(moves=flap(0))]
        hurt = [F(dx=-2, coeur="h", moves=flap(60) + nod(-10), add=miettes(PALE, [(6, 8), (34, 22)])), F(dx=-1, moves=flap(20))]
        dull = {"corps": "#8a84d0", "poitrail": "#b4b0ec", "tête": "#b4b0ec", "bec": "#8e9cc8", "aile": "#384068", "grêle": "#b4b0ec"}
        death = [F(dx=-2, coeur="h", cols=dull, moves=flap(50)), F(coeur=-1, cols=dull, tilt=40, moves=flap(-50)),
                 F(coeur=-2, cols=dull, tilt=90, dy=3, moves=flap(-60)), F(coeur=-2, cols=dull, tilt=120, dy=4, moves=flap(-60), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=140, dy=5, moves=flap(-60), keep={"*": 0.3}),
                 self.vide(poussiere(PALE, [(13, 26), (19, 27), (25, 26)]) + poussiere(WHITE, [(17, 25)]))]
        return [
            clip("idle", idle, fps=10),
            clip("move", fly, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.16, 0.2, 0.22]),
            clip("attack", attack, durations=[0.12, 0.14, 0.18]),
            clip("recover", recover, durations=[0.14, 0.16, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Crevenue, __name__)
