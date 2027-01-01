"""Outremonde, les Galeries de poussière: Le Lépisme (50x16, box 20x8), a silverfish of old papers: a long flat body like a drop
drawn out, wide at the head and thin at the tail, all of silver scales (pale above, grey beneath) cut by the rings of its segments,
a round head with a black eye, two long antennae swept forward and three fine tail threads behind, six short legs; the lavender heart
shines through its back. Quick as lightning, it slips from one corner of shadow to another (the engine's « teleport »), lunges
(« coup d'argent ») and throws a fan of its scales (« écailles »). Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #433e4c 24,14 26,15 [patte : loin]
T1 #433e4c 19,14 20,15 [patte : loin]
T1 #433e4c 14,14 13,15 [patte : loin]
T1 #b8b0a4 8,12 4,10 1,9 [queue]
T1 #b8b0a4 8,13 3,13 [queue]
T1 #b8b0a4 8,13 4,15 [queue]
P #625c6a 30,9 31,13 28,14 22,14 15,14 9,13 7,12 12,9 19,8 26,8 [corps]
P #8a8490 29,9 24,8 18,8 12,9 8,12 13,11 20,11 29,11 [corps : dos]
T1 #ddd6ca 11,10 17,9 [corps : reflet]
T1 #f6f2ea 18,9 24,9 [corps : reflet]
T1 #625c6a 13,11 13,13 [corps : anneau]
T1 #625c6a 16,10 16,13 [corps : anneau]
T1 #625c6a 22,10 22,13 [corps : anneau]
T1 #625c6a 25,10 25,13 [corps : anneau]
E #34345a 18,9 21,12 [logement du coeur]
E #c8d0ff 19,10 20,11 [coeur]
E #eef0ff 19,10 19,10 [point blanc]
E #625c6a 27,9 32,14 [tête]
E #8a8490 27,9 31,11 [tête : dos]
E #1a1820 29,10 30,11 [oeil]
E #eef0ff 30,10 30,10 [oeil : reflet]
T1 #b8b0a4 32,10 36,8 40,7 [antenne]
T1 #ddd6ca 31,9 34,6 38,4 [antenne]
T1 #8a8490 25,14 27,15 [patte]
T1 #8a8490 20,14 21,15 [patte]
T1 #8a8490 15,14 14,15 [patte]
"""

UPPER = ("corps", "queue", "tête", "oeil", "antenne", "logement du coeur", "coeur", "point blanc")
TAIL = (8, 12)
HEAD = (31, 11)


class Lepisme(Bete):
    ID = "lepisme"
    REGION = "galeries"
    W, H = 50, 16
    SHIFT = (4, 0)                         # room for the tail threads and the antennae thrown forward
    BOX = (15, 8, 35, 16)                  # x 15..35, y 8..16: pivot [25, 16]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        ant = lambda deg: [(("antenne",), turn((31, 10), deg))]  # noqa: E731
        tail = lambda deg: [(("queue",), turn(TAIL, deg))]  # noqa: E731
        legs = lambda k: [(("patte",), move(k, 0)), (("patte : loin",), move(-k, 0))]  # noqa: E731
        coil = lambda k: [(UPPER, scale((8, 14), 1 - 0.12 * k, 1 + 0.1 * k))]  # noqa: E731
        idle = [F(), F(moves=ant(-4)), F(moves=ant(-6) + tail(4), coeur=1), F(moves=ant(-3) + tail(2)), F(moves=ant(3)), F()]
        walk = [F(moves=legs(s) + ant(a) + tail(t), dy=b) for s, a, t, b in
                ((1, 8, -4, 0), (0, 10, 0, 0), (-1, 8, 4, 0), (0, 6, 0, 0), (1, 8, -4, 0), (-1, 10, 4, 0))]
        tele = [F(moves=coil(0.3) + ant(10), coeur=1), F(moves=coil(0.6) + ant(16) + tail(-8), coeur=1),
                F(moves=coil(1) + ant(20) + tail(-12), coeur=2, add=miettes("#f6f2ea", [(18, 7), (24, 7)])),
                F(dx=tremble(3, 4), moves=coil(1) + ant(20) + tail(-12), coeur=2, add=miettes("#f6f2ea", [(16, 7), (22, 6), (27, 8)]))]
        ecailles = lambda r: [Em(c, x, y, x + 1, y, "écaille") for c, (x, y) in zip(("#f6f2ea", "#ddd6ca", "#f6f2ea"), ((33 + r, 6 - r // 2), (34 + r, 10), (33 + r, 13 + r // 3)))]  # noqa: E731
        attack = [F(dx=2, moves=[(UPPER, scale((8, 14), 1.03, 0.95))] + ant(-4) + tail(8), coeur=2, add=ecailles(0)),
                  F(dx=3, moves=ant(-4) + tail(6), coeur=1, add=ecailles(3)), F(dx=1, moves=tail(2)), F()]
        hurt = [F(dx=-2, coeur="h", moves=ant(12) + tail(-8), add=miettes("#ddd6ca", [(12, 6), (18, 5)])), F(dx=-1)]
        dull = {"corps": "#433e4c", "corps : dos": "#625c6a", "corps : reflet": "#8a8490", "tête": "#433e4c", "tête : dos": "#625c6a",
                "antenne": "#625c6a", "queue": "#625c6a", "oeil": "#5a5c8c"}
        flip = [("*", scale((20, 12), 1, -1))]
        death = [F(dx=-1, coeur="h", moves=ant(14) + tail(-10)), F(coeur=-1, cols=dull, tilt=-12, moves=ant(20) + tail(-14)),
                 F(coeur=-2, cols=dull, moves=flip + [("*", move(0, 2))]), F(coeur=-2, cols=dull, moves=flip + [("*", move(0, 2))], keep={"*": 0.45}),
                 self.vide(poussiere("#8a8490", [(12, 15), (19, 15), (26, 15)]) + poussiere("#f6f2ea", [(16, 14), (23, 15)]))]
        # it slips into a corner of shadow: it flattens, its scales scatter, nothing is left; then the same backwards
        out = [F(moves=coil(0.5) + ant(12) + tail(-6), coeur=1),
               F(moves=coil(1) + ant(18) + tail(-10), coeur=2, keep={"*": 0.7}, add=miettes("#f6f2ea", [(14, 7), (22, 6)])),
               F(moves=coil(1) + ant(20), coeur=2, keep={"*": 0.4}, add=miettes("#ddd6ca", [(11, 6), (19, 5), (27, 7)])),
               F(moves=coil(1), keep={"*": 0.3}, add=miettes("#f6f2ea", [(9, 5), (17, 4), (25, 5), (31, 7)])),
               self.vide(poussiere("#8a8490", [(14, 15), (24, 15)]))]
        arrive = [self.vide(poussiere("#8a8490", [(16, 15), (26, 15)])),
                  F(moves=coil(1), keep={"*": 0.3}, add=miettes("#f6f2ea", [(12, 5), (20, 4), (28, 6)])),
                  F(moves=coil(1) + ant(16), coeur=2, keep={"*": 0.45}, add=miettes("#ddd6ca", [(15, 6), (23, 6)])),
                  F(moves=coil(0.6) + ant(10) + tail(-4), coeur=1, keep={"*": 0.75}),
                  F(moves=ant(4)), F()]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=14, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.1, 0.12]),
            clip("attack", attack, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("teleport_out", out, durations=[0.06, 0.07, 0.07, 0.08, 0.12], loop=False),
            clip("teleport_in", arrive, durations=[0.08, 0.07, 0.07, 0.07, 0.08, 0.1], loop=False),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Lepisme, __name__)
