"""Outremonde, les Galeries de poussière: Le Lampyron (36x30, box 14x12), a male glow-worm flying under the vaults: a slim beetle
seen from the side, a pale hood (the pronotum) over its small dark head with its great black eye and its toothed antennae, two wing
cases of moth brown with a fawn rim, lifted, and under them the grey membranes of its wings that beat; its ringed belly ends in the
lantern: the lavender heart of cold glow. Its grains of glow go out in a fan and whoever takes one stays frozen for a moment
(« gerbe de lueur »); it also brushes past Nova (« frôlement »). Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
P #625c6a 15,12 9,6 5,7 6,10 12,13 [aile loin]
T1 #433e4c 19,18 19,21 [patte : loin]
P #433e4c 7,17 9,14 20,14 22,17 20,19 10,19 [ventre]
P #625c6a 8,16 10,14 20,14 21,16 11,17 [ventre : haut]
T1 #2c2834 12,15 12,18 [ventre : anneau]
T1 #2c2834 15,15 15,18 [ventre : anneau]
T1 #2c2834 18,15 18,18 [ventre : anneau]
E #34345a 5,14 10,19 [logement du coeur]
E #c8d0ff 6,15 9,18 [coeur]
E #eef0ff 7,16 7,16 [point blanc]
P #86664e 8,13 12,10 20,10 22,12 20,14 11,15 [élytre]
T1 #b08e6e 12,11 19,11 [élytre : reflet]
T1 #d8c0a0 9,14 19,14 [élytre : bord]
T1 #5c4434 12,12 20,12 [élytre : strie]
E #433e4c 23,14 26,18 [tête]
E #1a1820 24,14 25,16 [oeil]
E #eef0ff 25,14 25,14 [oeil : reflet]
T1 #86664e 26,15 28,12 30,11 [antenne]
T1 #86664e 27,13 28,14 [antenne : dent]
E #c4b49a 19,9 25,14 [bouclier]
E #e6dccb 20,9 23,10 [bouclier : reflet]
P #b8b0a4 16,12 12,5 7,4 5,6 11,11 [aile]
T1 #8a8490 16,12 10,5 [aile : nervure]
T1 #625c6a 20,18 22,20 22,22 [patte]
T1 #625c6a 14,19 12,20 11,22 [patte]
"""

SHOULDER = (16, 12)
BELLY = ("ventre", "logement du coeur", "coeur", "point blanc")


class Lampyron(Bete):
    ID = "lampyron"
    REGION = "galeries"
    W, H = 36, 30
    SHIFT = (1, 4)                         # room for the raised wings
    BOX = (10, 14, 24, 26)                 # x 10..24, y 14..26: pivot [17, 26]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        wings = lambda deg: [(("aile",), turn(SHOULDER, deg)), (("aile loin",), turn(SHOULDER, deg * 0.8))]  # noqa: E731
        case = lambda deg: [(("élytre",), turn((21, 12), -deg))]  # noqa: E731
        curl = lambda deg: [(BELLY, turn((20, 15), deg))]  # noqa: E731
        beat = (0, -40, -70, -40, 0, 20)   # positive: down (clockwise for a wing lying back)
        bob = (0, -1, -1, 0, 1, 1)
        idle = [F(moves=wings(-beat[k] * 0.6 + 10), dy=bob[k], coeur=1 if k == 2 else 0) for k in range(6)]
        fly = [F(moves=wings(-beat[k] * 0.6 + 10) + case(4), dy=bob[k] // 2, tilt=-6) for k in range(6)]
        grains = lambda r, n: [Em("#eef0ff" if i % 2 else "#c8d0ff", x, y, x + 1, y + 1, "grain", bare=True)  # noqa: E731
                               for i, (x, y) in enumerate([(6 - r, 20 + r // 2), (9, 22 + r), (3 - r, 16)][:n])]
        tele = [F(moves=wings(20) + curl(-15), coeur=1), F(moves=wings(30) + curl(-30) + case(6), dy=-1, coeur=1),
                F(moves=wings(34) + curl(-45) + case(8), dy=-2, coeur=2, add=grains(0, 2)),
                F(dx=tremble(3, 4), moves=wings(34) + curl(-45) + case(8), dy=-2, coeur=2, add=grains(0, 3))]
        burst = lambda r: [Em(c, x, y, x + 1, y + 1, "grain", bare=True) for c, (x, y) in  # noqa: E731
                           zip(("#eef0ff", "#c8d0ff", "#eef0ff", "#c8d0ff"), [(25 + r, 20 + r // 2), (26 + r, 23), (22 + r // 2, 23), (27 + r, 17)])]
        attack = [F(dx=3, moves=wings(-10) + curl(20), coeur=2, add=burst(0)), F(dx=2, moves=wings(-30) + curl(10), coeur=1, add=burst(2)),
                  F(dx=1, moves=wings(0)), F(moves=wings(10))]
        hurt = [F(dx=-2, tilt=-10, coeur="h", moves=wings(40), add=miettes("#d8c0a0", [(8, 8), (22, 5)])), F(dx=-1, moves=wings(20))]
        dull = {"élytre": "#5c4434", "élytre : reflet": "#86664e", "élytre : bord": "#86664e", "bouclier": "#9c8c78", "bouclier : reflet": "#c4b49a", "patte": "#433e4c",
                "aile": "#8a8490", "aile loin": "#433e4c", "oeil": "#5a5c8c", "ventre": "#2c2834", "ventre : haut": "#433e4c"}
        flip = [("*", scale((16, 15), 1, -1))]
        death = [F(dx=-1, tilt=-10, coeur="h", moves=wings(40)), F(coeur=-1, cols=dull, tilt=-20, dy=-2, moves=wings(60)),
                 F(coeur=-2, cols=dull, dy=0, hide=("aile", "aile loin"), moves=flip), F(coeur=-2, cols=dull, dy=0, hide=("aile", "aile loin"), moves=flip, keep={"*": 0.45}),
                 self.vide(poussiere("#86664e", [(10, 25), (16, 25), (22, 25)]) + poussiere("#c4b49a", [(13, 24), (19, 25)]))]
        return [
            clip("idle", idle, fps=12),
            clip("walk", fly, fps=14),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Lampyron, __name__)
