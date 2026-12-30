"""Outremonde, les Galeries de poussière: La Fileuse (32x30, box 16x16), a spider of dust hanging from its thread: a round ash-grey
abdomen with a pale chevron and a lavender heart, a darker head below it with four cold glowing eyes and two pale fangs, eight bent
legs. It hangs and drifts; it spreads its legs, then spins two curtains of silk round Nova (the engine's « cage »). It flies (the
thread goes up out of the frame). Drawn by the kit om_kit_galeries."""
from om_kit_galeries import *  # noqa: F401,F403

DESSIN = """
T1 #ddd6ca 14,0 14,8 [fil]
T1 #2c2834 10,13 5,9 3,13 [patte : loin]
T1 #2c2834 10,15 4,14 2,19 [patte : loin]
T1 #2c2834 18,13 23,9 25,13 [patte : loin]
T1 #2c2834 18,15 24,14 26,19 [patte : loin]
E #625c6a 8,6 20,16 [ventre]
E #8a8490 10,7 16,11 [ventre : clair]
T1 #b8b0a4 11,14 14,12 17,14 [ventre : chevron]
E #2c2834 12,9 15,12 [logement du coeur]
E #c8d0ff 13,10 14,11 [coeur]
E #eef0ff 13,10 13,10 [point blanc]
E #433e4c 10,15 18,21 [tête]
E #c8d0ff 11,17 12,18 [oeil]
E #c8d0ff 16,17 17,18 [oeil]
E #8e96d8 13,16 13,16 [oeil : petit]
E #8e96d8 15,16 15,16 [oeil : petit]
T1 #625c6a 10,18 5,18 3,24 [patte : près]
T1 #625c6a 10,20 6,22 5,27 [patte : près]
T1 #625c6a 18,18 23,18 25,24 [patte : près]
T1 #625c6a 18,20 22,22 23,27 [patte : près]
T1 #e6dccb 13,21 13,22 [crochet]
T1 #e6dccb 15,21 15,22 [crochet]
"""

HANG = (14, 8)
BODY = ("ventre", "logement du coeur", "coeur", "point blanc", "tête", "oeil", "crochet", "patte")
SILK, PALE, DUSTY = "#f6f2ea", "#ddd6ca", "#9c8c78"


def soie(k):
    """Silk spun down from the fangs: `k` strokes."""
    out = []
    for i in range(k):
        out.append(Tm(1, SILK, [(13 + (i % 2) * 2, 24 + 2 * i), (13 + (i % 2) * 2, 25 + 2 * i)], "soie", bare=True))
    return out


class Fileuse(Bete):
    ID = "fileuse"
    REGION = "galeries"
    W, H = 32, 30
    SHIFT = (2, 0)                         # room for the legs that spread: the drawing moved in its frame
    BOX = (8, 8, 24, 24)                   # x 8..24, y 8..24: pivot [16, 24]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        legs_near = lambda deg: [(("patte : près",), where(lambda x, y: x < 14, turn((10, 19), deg))),  # noqa: E731
                                 (("patte : près",), where(lambda x, y: x > 14, turn((18, 19), -deg)))]
        legs_far = lambda deg: [(("patte : loin",), where(lambda x, y: x < 14, turn((10, 14), deg))),  # noqa: E731
                                (("patte : loin",), where(lambda x, y: x > 14, turn((18, 14), -deg)))]
        bob = lambda dy: [(BODY, move(0, dy)), (("fil",), along((14, 0), (14, 8), 0, dy))]  # noqa: E731
        idle = [F(), F(moves=bob(1) + legs_near(6)), F(moves=bob(1) + legs_far(-6), coeur=1), F(moves=legs_near(-4)), F()]
        move_ = [F(moves=legs_near(10 * s) + legs_far(-10 * s) + bob(abs(s))) for s in (1, 0.5, -0.5, -1, -0.5, 0.5)]
        tele = [F(moves=legs_near(-12) + legs_far(-12), coeur=1), F(moves=legs_near(-22) + legs_far(-22) + bob(-1), coeur=1),
                F(moves=legs_near(-30) + legs_far(-30) + bob(-1), coeur=2), F(dx=1, moves=legs_near(-30) + legs_far(-30) + bob(-1), coeur=2)]
        attack = [F(moves=legs_near(8) + bob(1), coeur=2, add=soie(1)), F(moves=legs_near(12) + bob(1), coeur=2, add=soie(2)),
                  F(moves=legs_near(8), coeur=1, add=soie(1)), F()]
        hurt = [F(dx=-2, coeur="h", moves=legs_near(16) + legs_far(16), add=miettes(PALE, [(4, 6), (24, 4)])), F(dx=-1)]
        dull = {"ventre": "#433e4c", "ventre : clair": "#625c6a", "tête": "#2c2834", "oeil": "#5a5c8c", "patte : près": "#433e4c"}
        curl = lambda k: legs_near(28 * k) + legs_far(28 * k)  # noqa: E731
        fall = lambda k: [(BODY, move(0, 2 * k))]  # noqa: E731
        death = [F(dx=-1, coeur="h", cols=dull, moves=curl(0.3)), F(coeur=-1, cols=dull, hide="fil", moves=curl(0.6) + fall(1)),
                 F(coeur=-2, cols=dull, hide="fil", moves=curl(1.0) + fall(2), keep={"patte": 0.5}),
                 F(coeur=-2, cols=dull, hide="fil", moves=curl(1.0) + fall(3), keep={"*": 0.4}),
                 self.vide(poussiere(DUSTY, [(9, 27), (14, 28), (19, 27)]) + poussiere(PALE, [(12, 26), (17, 28)]))]
        return [
            clip("idle", idle, fps=5),
            clip("move", move_, fps=10),
            clip("telegraph", tele, durations=[0.18, 0.22, 0.24, 0.26]),
            clip("attack", attack, durations=[0.3, 0.5, 0.4, 0.4]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Fileuse, __name__)
