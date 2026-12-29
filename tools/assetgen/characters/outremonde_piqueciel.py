"""Outremonde, la Mer de nuages (2.236): Le Piqueciel (42x36, box 20x18), a swift of storm cloud: a grey-blue body with a white belly,
two long swept wings, a forked tail, a short golden beak. It hangs in the air over Nova, folds its wings and dives straight at her,
then climbs back over her and dives again. A lightning heart on its back. It flies. Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
P #384068 19,12 15,4 11,0 18,4 24,11 [aile : arrière]
P #5c6898 11,15 4,13 1,10 6,16 2,21 9,18 12,18 [queue]
E #8e9cc8 9,11 28,21 [corps]
E #f4f2ff 13,16 26,21 [ventre]
E #8e9cc8 23,9 32,18 [tête]
P #f0b43c 31,12 37,14 31,16 [bec]
E #ffe066 27,11 29,13 [oeil]
E #1a1630 28,12 28,12 [oeil : pupille]
E #384068 13,11 18,16 [logement du coeur]
E #ffe066 14,12 17,15 [coeur]
E #fffbe0 14,12 14,12 [point blanc]
P #c6cfe8 18,14 11,6 3,2 13,5 24,13 [aile : avant]
T1 #f4f2ff 20,12 12,5 [aile : reflet]
"""

SHOULDER = (21, 14)    # where the wings meet the body
MID = (20, 16)
WINGS = ("aile",)
NEAR = ("aile : avant", "aile : reflet")
FAR = ("aile : arrière",)
WHITE, PALE, GOLD = "#f4f2ff", "#c6cfe8", "#ffe066"


def stries(pts):
    """The air torn along the dive: short white strokes behind it."""
    return [Tm(1, WHITE, [a, b], "strie", bare=True) for a, b in pts]


class Piqueciel(Bete):
    ID = "piqueciel"
    REGION = "nuages"
    W, H = 42, 36
    SHIFT = (2, 4)                         # the drawing moved in its frame: the wings and the tail keep their outline
    BOX = (12, 12, 32, 30)                 # x 12..32, y 12..30: pivot [22, 30]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CENTER = MID

    def rangees(self):
        F = self.f
        flap = lambda near, far: [(NEAR, turn(SHOULDER, near)), (FAR, turn(SHOULDER, far))]  # noqa: E731
        fold = lambda k: [(WINGS, toward(SHOULDER, k))]  # noqa: E731
        beats = ((0, 0, 0), (-25, -15, 1), (-55, -35, 1), (-80, -50, 0), (-40, -25, -1), (-10, -5, 0))
        move = [F(dy=dy, moves=flap(n, f)) for n, f, dy in beats]
        idle = [F(dy=dy, moves=flap(n * 0.7, f * 0.7)) for n, f, dy in beats]
        tele = [F(moves=fold(0.3), coeur=1, tilt=10), F(moves=fold(0.5), coeur=1, tilt=20, dy=-1),
                F(moves=fold(0.65), coeur=2, tilt=30, dy=-2), F(dx=tremble(3, 4), moves=fold(0.7), coeur=2, tilt=35, dy=-2)]
        dive = dict(tilt=55, moves=fold(0.75))
        attack = [F(coeur=2, add=stries([((6, 4), (10, 8)), ((12, 2), (16, 6))]), **dive),
                  F(coeur=1, add=stries([((4, 6), (8, 10)), ((10, 1), (14, 5)), ((16, 0), (19, 3))]), **dive),
                  F(coeur=1, add=stries([((6, 4), (10, 8)), ((12, 2), (16, 6))]), **dive)]
        recover = [F(tilt=-15, moves=flap(-60, -40)), F(tilt=-10, dy=-1, moves=flap(-80, -50)), F(tilt=-5, dy=-1, moves=flap(-30, -20))]
        hurt = [F(dx=-2, coeur="h", moves=flap(-70, -45), add=miettes(PALE, [(8, 6), (32, 20)])), F(dx=-1, moves=flap(-20, -10))]
        dull = {"corps": "#5c6898", "tête": "#5c6898", "aile : avant": "#8e9cc8", "ventre": "#c6cfe8", "oeil": "#a8742a"}
        limp = [(WINGS, turn(SHOULDER, -60))]
        death = [F(dx=-2, coeur="h", cols=dull, moves=flap(-80, -50)), F(coeur=-1, cols=dull, tilt=40, moves=limp),
                 F(coeur=-2, cols=dull, tilt=90, dy=3, moves=limp), F(coeur=-2, cols=dull, tilt=120, dy=5, moves=limp, keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, tilt=140, dy=6, moves=limp, keep={"*": 0.3}),
                 self.vide(poussiere(PALE, [(14, 28), (22, 29), (27, 27)]) + poussiere(WHITE, [(18, 26)]))]
        return [
            clip("idle", idle, fps=10),
            clip("move", move, fps=12),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.16]),
            clip("attack", attack, fps=14, loop=True),
            clip("recover", recover, durations=[0.12, 0.14, 0.16]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Piqueciel, __name__)
