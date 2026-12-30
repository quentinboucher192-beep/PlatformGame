"""Outremonde, les Galeries de poussière: La Leurrette (26x22, box 12x12), a glowworm afloat in the dark: three ash-grey rings, a dark
head with one pale eye and two antennae, two small wings of old silk, and at its tail a big pale lantern where its lavender heart
shines. When Nova comes near there are three of them (the engine's « mirror »: two doubles); it spits a grain of cold light. It
flies. Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
P #b8b0a4 12,8 10,3 13,4 15,7 [aile : loin]
E #8e96d8 2,8 9,15 [lanterne]
E #5a5c8c 3,9 8,14 [logement du coeur]
E #c8d0ff 4,10 7,13 [coeur]
E #eef0ff 4,10 5,11 [point blanc]
E #625c6a 8,9 12,14 [anneau]
E #8a8490 11,8 15,13 [anneau : milieu]
E #625c6a 14,7 18,12 [anneau]
E #433e4c 17,6 21,11 [tête]
E #eef0ff 19,8 19,8 [oeil]
T1 #433e4c 19,6 21,3 [antenne]
T1 #433e4c 18,6 18,3 [antenne]
P #ddd6ca 14,8 13,3 17,4 17,7 [aile : près]
T1 #2c2834 10,14 10,16 [patte]
T1 #2c2834 13,13 13,15 [patte]
T1 #2c2834 16,12 16,14 [patte]
"""

BODY = ("anneau", "tête", "oeil", "antenne", "patte", "aile")
TAIL = ("lanterne", "logement du coeur", "coeur", "point blanc")
GLOW, PALE, DUSTY = "#c8d0ff", "#eef0ff", "#9c8c78"


def grain(k):
    """The grain of cold light leaving its mouth, `k` 0 .. 2 pixels out."""
    x = 19 + k
    return [Em("#8e96d8", x, 8, x + 2, 10, "grain"), Em(PALE, x + 1, 9, x + 1, 9, "grain")]


class Leurrette(Bete):
    ID = "leurrette"
    REGION = "galeries"
    W, H = 26, 22
    SHIFT = (1, 2)
    BOX = (6, 7, 18, 19)                   # x 6..18, y 7..19: pivot [12, 19]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        wing = lambda deg: [(("aile",), turn((14, 8), deg))]  # noqa: E731
        sway = lambda dy: [(TAIL, move(0, dy)), (("anneau : milieu",), move(0, dy * 0.5))]  # noqa: E731
        idle = [F(moves=wing(0)), F(dy=-1, moves=wing(-20) + sway(1)), F(dy=-1, moves=wing(-30) + sway(1), coeur=1), F(moves=wing(-10)), F(dy=1)]
        move_ = [F(moves=wing(-35 * (i % 2)) + sway((-1, 0, 1, 0)[i % 4]), dy=(0, -1, 0, 1)[i % 4]) for i in range(6)]
        curl = lambda k: [(TAIL, turn((10, 11), -25 * k))]  # noqa: E731
        tele = [F(moves=curl(0.3) + wing(-20), coeur=1), F(moves=curl(0.6) + wing(-35), coeur=1), F(moves=curl(1.0) + wing(-35), coeur=2),
                F(dx=tremble(3, 4), moves=curl(1.0) + wing(-35), coeur=2)]
        attack = [F(moves=curl(0.5), coeur=2, add=grain(0)), F(moves=curl(0.2), coeur=1, add=grain(1)), F(), F()]
        hurt = [F(dx=-2, coeur="h", moves=wing(20), add=miettes(PALE, [(4, 4), (8, 2)])), F(dx=-1)]
        dull = {"lanterne": "#5a5c8c", "anneau": "#433e4c", "anneau : milieu": "#625c6a", "oeil": "#5a5c8c"}
        fall = lambda k: [("*", chain(move(0, 2 * k), turn((12, 12), 15 * k)))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=fall(1)), F(coeur=-2, cols=dull, moves=fall(2), keep={"aile": 0.4}),
                 F(coeur=-2, cols=dull, moves=fall(3), keep={"*": 0.4}),
                 self.vide(poussiere(DUSTY, [(6, 19), (12, 20), (17, 19)]) + poussiere("#8e96d8", [(9, 18)]))]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=12),
            clip("telegraph", tele, durations=[0.16, 0.2, 0.22, 0.22]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Leurrette, __name__)
