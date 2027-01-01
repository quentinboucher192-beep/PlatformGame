"""Outremonde, les Lacs du dessous (2.248): the Alevine (28x18, box 12x8), a pale blind fry of the underground lakes. Heading
right: a small translucent body of water-grey flesh through which its dark spine and a few ribs show, a paler big head with a
milky vestigial eye, a forked tail, small glassy fins and a tiny cyan heart under the spine. Enraged (« rage ») it reddens and
flares its fins; it dives at Nova (« Plongeon »). Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
P #87a0a9 10,10 6,6 4,7 7,10 4,13 6,14 [queue]
T1 #e6fbff 9,10 6,7 [queue : rayon]
T1 #e6fbff 9,10 6,13 [queue : rayon]
P #87a0a9 12,8 14,5 17,8 [dorsale]
P #87a0a9 12,12 13,14 15,12 [anale]
P #87a0a9 8,9 12,7 18,7 22,8 23,10 22,12 17,13 12,13 8,11 [corps]
E #627f8c 11,10 18,13 [corps : ventre]
T1 #e6fbff 12,7 20,7 [corps : reflet]
T1 #3b5766 9,9 19,9 [arête]
E #3b5766 12,10 12,11 [arête : côte]
E #3b5766 14,10 14,11 [arête : côte]
T1 #627f8c 18,8 17,10 18,12 [tête : ouïe]
T1 #e6fbff 19,8 21,8 [tête : reflet]
E #a39fab 20,9 20,9 [tête : oeil]
T1 #574c5b 22,11 23,11 [tête : bouche]
P #87a0a9 19,11 16,14 19,12 [pectorale]
E #1c5a7e 15,10 16,11 [logement du coeur]
E #7fe8ff 15,11 15,11 [coeur]
"""

TAIL = ("queue",)
FINS = ("dorsale", "anale", "pectorale")
ROOT = (10, 10)
RED = {"corps": "#ff9a8c", "corps : ventre": "#b04a5c", "corps : reflet": "#ffe6df", "tête : reflet": "#ffe6df", "queue": "#b04a5c",
       "dorsale": "#b04a5c", "anale": "#b04a5c", "pectorale": "#b04a5c", "arête": "#6b1f2a"}


class Alevine(Bete):
    ID = "alevine"
    REGION = "lacs"
    W, H = 28, 18
    SHIFT = (1, 0)
    BOX = (9, 6, 21, 14)                   # x 9..21, y 6..14: pivot [15, 14] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", None)
    CENTER = (15, 10)

    def rangees(self):
        F = self.f
        beat = lambda d: [(TAIL, turn(ROOT, d))]  # noqa: E731
        flare = lambda k: [("dorsale", scale((15, 8), 1.0, k)), ("anale", scale((15, 12), 1.0, k)), ("pectorale", turn((19, 11), -10 * (k - 1)))]  # noqa: E731
        idle = [F(moves=beat(d), dy=dy) for d, dy in ((0, 0), (12, 0), (0, 1), (-12, 1))]
        mv = [F(moves=beat(d), tilt=3) for d in (-16, 0, 16, 0)]
        rage = [F(moves=beat(18) + flare(1.5), cols=RED, coeur=2), F(moves=beat(-18) + flare(1.6), cols=RED, coeur=2, dy=-1),
                F(moves=beat(0) + flare(1.4), cols=RED, coeur=1, dx=1)]
        tele = [F(moves=beat(10) + flare(1.2), coeur=1, tilt=-6), F(moves=beat(-10) + flare(1.4), coeur=1, tilt=-12, dx=-1),
                F(moves=beat(20) + flare(1.5), coeur=2, tilt=-16, dx=-1), F(moves=beat(22) + flare(1.5), coeur=2, tilt=-16, dx=-2)]
        attack = [F(moves=beat(-20) + flare(0.6), coeur=2, tilt=24, dx=2, dy=1), F(moves=beat(10) + flare(0.7), coeur=1, tilt=18, dx=1, dy=1),
                  F(moves=beat(-6), tilt=6, dx=1)]
        hurt = [F(moves=beat(25), dx=-2, coeur="h", tilt=-14), F(moves=beat(-8), dx=-1)]
        dull = {"corps": "#627f8c", "tête : reflet": "#87a0a9", "arête": "#203543"}
        up = [("*", scale((15, 10), 1.0, -1.0))]   # belly up
        rest = gouttes("#87a0a9", [(10, 15), (18, 15)]) + [eclat("#3b5766", (15, 16))]
        death = [F(moves=beat(30), coeur="h", dx=-1, tilt=-12),
                 F(moves=beat(10) + flare(0.6), coeur=-1, cols=dull, tilt=30, dy=2),
                 F(moves=up + flare(0.6), coeur=-2, cols=dull, dy=2),
                 F(moves=up + flare(0.6), coeur=-2, cols=dull, dy=3, keep={"*": 0.5}),
                 self.vide(rest), self.vide(rest[2:])]
        return [
            clip("idle", idle, fps=8),
            clip("move", mv, fps=14),
            clip("rage", rage, fps=16, loop=True),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.12, 0.16, 0.24]),
        ]


emit(Alevine, __name__)
