"""Outremonde, les Racines suspendues (2.236, les montures): the Cirrelle (58x40, box 30x16), a ray of mist that glides under the
hanging roots, over the sea of clouds: a flat pale body, a wide veil of a wing (its far one behind, darker), a long tail with a pink
tip, a small head with two feelers that rise before it dives, a pink heart under its wing. Wild, it hovers and dives on Nova; tamed
(« mount », flyer), it carries her in long glides. Its clips are those of a flying mount of the campaign (wyverne): idle, walk, run,
jump, fall, fly, telegraph, attack, hurt, death; and « move », its flight, for the wild creature (Enemy::playClip plays « move »
for a flyer). Drawn by the kit om_kit_racines2; x4: --scale 4 --out DIR."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #2f9a5c 22,21 15,12 26,9 31,20 [aile loin]
T1 #cfe8c0 15,25 9,23 4,24 2,27 [queue]
E #ff7cc0 1,26 3,28 [bout de queue]
T1 #4a3228 22,28 22,31 [patte arrière]
T1 #4a3228 30,28 30,31 [patte avant]
E #cfe8c0 13,20 37,28 [corps]
E #e9e2c4 17,24 34,28 [ventre]
E #cfe8c0 34,19 42,26 [tête]
E #2b1d1a 39,21 39,21 [oeil]
T1 #b9f5a8 38,19 43,17 [crête : antenne]
E #6e1f52 25,22 29,26 [logement du coeur]
E #ff7cc0 26,23 28,25 [coeur]
E #ffe0f2 26,23 26,23 [point blanc]
P #b9f5a8 20,21 9,15 22,10 30,20 [aile]
T1 #e9e2c4 21,20 12,15 [aile : nervure]
"""

ROOT = (25.0, 20.0)  # where its wings leave the body
WING = ("aile", "aile : nervure")
FEET = ("patte arrière", "patte avant")


def beat(d):
    """The wings turned by `d` degrees round their root (negative: up, positive: down); the far one a little behind."""
    return [(WING, turn(ROOT, d)), ("aile loin", turn(ROOT, d * 0.8))]


def tail(d):
    return [(("queue", "bout de queue"), turn((15, 25), d))]


class Cirrelle(Bete):
    ID = "cirrelle"
    W, H = 58, 40
    BOX = (15, 20, 45, 36)               # x 15..45, y 20..36: pivot [30, 36] (the drawing moved 3 px right, 4 down: its tail, its wing raised)
    SHIFT = (3, 4)
    CENTER = (26, 24)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : antenne": [(38, 19), (41, 13)]}

    def rangees(self):
        F = self.f
        tuck = [(FEET, toward((26, 26), 0.6))]
        idle = [F(moves=beat(a) + tail(t), dy=d) for a, t, d in ((0, 0, 0), (6, 4, 0), (12, 6, 1), (6, 4, 1), (0, 0, 0), (-4, -2, 0))]
        walk = [F(moves=beat(10) + tail(t) + [("patte arrière", turn((22, 28), a)), ("patte avant", turn((30, 28), -a))], dy=d)
                for a, t, d in ((14, 4, 0), (0, 0, -1), (-14, -4, 0), (0, 0, -1), (14, 4, 0), (0, 0, -1))][:4]
        run = [F(moves=beat(a) + tail(t) + tuck, dy=d, tilt=6) for a, t, d in ((-30, -6, -1), (0, 0, 0), (24, 6, 1), (0, 0, 0))]
        fly = [F(moves=beat(a) + tail(t) + tuck, dy=d) for a, t, d in ((-40, -8, -1), (-20, -4, -1), (5, 2, 0), (28, 6, 1), (14, 4, 1), (-14, -2, 0))]
        jump = [F(moves=beat(-34) + tail(-6) + tuck, tilt=-10), F(moves=beat(-10) + tail(-2) + tuck, tilt=-6)]
        fall = [F(moves=beat(-46) + tail(8) + tuck, tilt=6), F(moves=beat(-50) + tail(10) + tuck, tilt=8, dy=1)]  # its veil spread above: a glide
        tele = [F(moves=beat(-24) + tuck, crete=0.5, coeur=1, tilt=-6), F(moves=beat(-36) + tuck, crete=1, coeur=1, tilt=-8, dx=-1),
                F(moves=beat(-40) + tuck, crete=1, coeur=2, tilt=-10, dx=-1), F(moves=beat(-40) + tuck, crete=1, coeur=2, tilt=-10, dx=-2)]
        attack = [F(moves=beat(20) + tuck, crete=1, coeur=2, tilt=16, dx=2, dy=1), F(moves=beat(10) + tuck, crete=1, coeur=1, tilt=10, dx=1),
                  F(moves=beat(-10) + tuck, crete=0.5, coeur=1, tilt=4), F(moves=tuck)]
        hurt = [F(moves=beat(-30) + tail(10), dx=-2, tilt=-12, coeur="h"), F(moves=beat(-10), dx=-1)]
        dead = {("corps", "tête"): "#96704c", "aile": "#2f9a5c"}
        death = [F(coeur=1, moves=beat(-20) + tuck, tilt=-10, add=[fente([(19, 22), (22, 25), (20, 27)])]),
                 F(coeur=-1, moves=beat(30) + tuck, tilt=20, dy=2, keep={"aile loin": 0.5}),
                 F(coeur=-1, moves=beat(40) + tuck, tilt=30, dy=4, cols=dead, keep={("aile loin", "aile"): 0.5}),
                 F(coeur=-2, moves=beat(46) + tuck, tilt=40, dy=6, cols=dead, hide=("aile loin",), keep={"aile": 0.3}),
                 self.vide([eclat("#cfe8c0", (16, 31)), eclat("#b9f5a8", (26, 31), 0.4), eclat("#e9e2c4", (34, 31), -0.2)]),
                 self.vide([eclat("#cfe8c0", (22, 31), -0.3)])]
        return [
            clip("idle", idle, fps=8),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("run", run, fps=12),
            clip("jump", jump, fps=8, loop=False),
            clip("fall", fall, fps=6, loop=True),
            clip("fly", fly, fps=12),
            clip("move", fly, fps=12),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.12, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", hurt, durations=[0.08, 0.14]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Cirrelle, __name__)
