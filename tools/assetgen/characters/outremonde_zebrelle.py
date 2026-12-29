"""Outremonde, la Mer de nuages: La Zébrelle (40x32, box 18x16), a swallow of storm: a dusk-indigo body with a pale throat, two
long pointed wings, a forked tail of two yellow zigzags, a streak of lightning over the brow, a lightning heart in its side. It
flies; it cries a column into the sky (its mark) and the lightning falls down it a moment later (the engine's « sunbeam »).
Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
P #232846 19,17 13,9 8,5 15,9 23,15 [aile : arrière]
P #3a3474 13,20 8,20 13,24 [queue : base]
T1 #ffe066 11,21 7,19 5,22 2,20 [queue : haut]
T1 #f0b43c 11,23 7,24 5,27 2,26 [queue : bas]
E #3a3474 10,16 27,24 [corps]
E #ffe0ec 18,20 27,24 [gorge]
E #3a3474 23,13 31,20 [tête]
T1 #ffe066 24,14 26,16 28,14 [éclair : front]
P #f0b43c 31,15 35,16 31,18 [bec]
E #fffbe0 27,15 28,16 [oeil]
E #1a1630 28,16 28,16 [oeil : pupille]
E #232846 13,17 18,22 [logement du coeur]
E #ffe066 14,18 17,21 [coeur]
E #fffbe0 14,18 14,18 [point blanc]
P #5e58a8 19,19 12,11 4,6 14,10 25,17 [aile : avant]
T1 #b4b0ec 20,18 13,11 [aile : reflet]
"""

SHOULDER = (20, 17)
MID = (20, 20)
WINGS = ("aile",)
NEAR = ("aile : avant", "aile : reflet")
FAR = ("aile : arrière",)
TAIL = ("queue",)
BEAK = ("bec",)
CLEAR, GOLD, PALE = "#fffbe0", "#ffe066", "#dcd8f8"


def cri(k):
    """Its cry: two short strokes before its beak, farther and farther."""
    return [Tm(1, CLEAR, [(35 + k, 12 + k), (36 + k, 11 + k)], "cri", bare=True),
            Tm(1, CLEAR, [(35 + k, 19 - k), (36 + k, 20 - k)], "cri", bare=True)]


def zigzag(x, y):
    """The bolt it calls, over its head (the engine draws the column itself)."""
    return [Tm(1, CLEAR, [(x, y), (x + 2, y + 3), (x, y + 4), (x + 2, y + 7)], "foudre", bare=True)]


class Zebrelle(Bete):
    ID = "zebrelle"
    REGION = "nuages"
    W, H = 40, 32
    SHIFT = (3, 0)                         # the drawing moved in its frame: the tail keeps its outline
    BOX = (14, 12, 32, 28)                 # x 14..32, y 12..28: pivot [23, 28]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        flap = lambda near, far: [(NEAR, turn(SHOULDER, near)), (FAR, turn(SHOULDER, far))]  # noqa: E731
        swish = lambda d: [(TAIL, turn((13, 22), d))]  # noqa: E731
        beats = ((0, 0, 0, 0), (-25, -15, 1, 4), (-55, -35, 1, 8), (-80, -50, 0, 4), (-40, -25, -1, 0), (-10, -5, 0, -4))
        fly = [F(dy=dy, moves=flap(n, f) + swish(t)) for n, f, dy, t in beats]
        idle = [F(dy=dy, moves=flap(n * 0.6, f * 0.6) + swish(t * 0.5)) for n, f, dy, t in beats]
        gape = [(("bec",), where(lambda x, y: y < 16.5, move(0, -1)))]
        glow = {"éclair": CLEAR}
        tele = [F(tilt=-8, moves=flap(12, 8), coeur=1), F(tilt=-12, moves=flap(25, 18) + gape, coeur=1, cols=glow, add=cri(-1)),
                F(tilt=-15, moves=flap(32, 24) + gape, coeur=2, cols=glow, add=cri(0)),
                F(dx=tremble(3, 4), tilt=-15, moves=flap(35, 26) + gape, coeur=2, cols=glow, add=cri(0))]
        attack = [F(tilt=-16, moves=flap(38, 28) + gape, coeur=2, cols=glow, add=zigzag(20, 1) + cri(0)),
                  F(tilt=-10, moves=flap(10, 6), coeur=1, cols=glow, add=zigzag(18, 2)),
                  F(tilt=-5, moves=flap(-30, -20), coeur=1)]
        recover = [F(moves=flap(-20, -10), dy=1), F(moves=flap(-50, -30)), F(moves=flap(-10, -5), dy=-1)]
        hurt = [F(dx=-2, coeur="h", moves=flap(-70, -45), add=miettes(PALE, [(8, 8), (33, 22)])), F(dx=-1, moves=flap(-20, -10))]
        dull = {"corps": "#232846", "tête": "#232846", "aile : avant": "#3a3474", "gorge": "#b8608a", "queue": "#a8742a",
                "éclair": "#a8742a", "oeil": "#a8742a"}
        limp = [(WINGS, turn(SHOULDER, -60))]
        death = [F(dx=-2, coeur="h", cols=dull, moves=flap(-80, -50)), F(coeur=-1, cols=dull, tilt=40, moves=limp),
                 F(coeur=-2, cols=dull, tilt=90, dy=3, moves=limp), F(coeur=-2, cols=dull, tilt=120, dy=4, moves=limp, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=140, dy=5, moves=limp, keep={"*": 0.3}),
                 self.vide(poussiere(PALE, [(14, 26), (21, 27), (26, 25)]) + poussiere(GOLD, [(18, 24)]))]
        return [
            clip("idle", idle, fps=10),
            clip("move", fly, fps=12),
            clip("telegraph", tele, durations=[0.14, 0.18, 0.2, 0.28]),
            clip("attack", attack, durations=[0.14, 0.14, 0.2]),
            clip("recover", recover, durations=[0.14, 0.16, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Zebrelle, __name__)
