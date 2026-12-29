"""Outremonde, la Mer de nuages (2.236): Le Tonnebond (52x40, box 28x22), a squat toad of storm cloud: a dark grey-blue body puffed
with cloud, a pale belly, two great golden eyes on top, a zigzag of lightning along its back, a lightning heart in its throat. It
crouches, leaps high and lands with a thunderclap: the wave runs through the whole room, and whoever stands on the ground there is
hurt and paralysed. Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
E #384068 8,28 21,39 [patte : arrière]
E #5c6898 9,18 38,39 [corps]
E #8e9cc8 12,17 21,24 [bouffée : arrière]
E #8e9cc8 20,15 29,22 [bouffée : milieu]
P #ffe066 13,20 16,13 19,18 22,11 25,17 28,12 29,19 [crête]
E #c6cfe8 18,27 37,39 [ventre]
E #5c6898 28,16 43,33 [tête]
E #384068 30,12 37,19 [oeil : orbite]
E #ffe066 31,13 36,18 [oeil]
E #1a1630 33,14 35,17 [oeil : pupille]
T1 #232846 35,28 42,27 [bouche]
P #384068 32,34 38,34 43,39 30,39 [patte : avant]
E #384068 36,29 41,34 [logement du coeur]
E #ffe066 37,30 40,33 [coeur]
E #fffbe0 37,30 37,30 [point blanc]
"""

FEET = (24, 39)
EYE = ("oeil",)
CREST = ("crête",)
BODY = ("corps", "bouffée", "crête", "ventre", "tête", "oeil", "bouche", "logement du coeur", "coeur", "point blanc")
LEGS = ("patte",)
PALE, GOLD, CLEAR = "#c6cfe8", "#ffe066", "#fffbe0"


def eclair(x, y, s=1):
    """A small fork of lightning by the feet at the landing."""
    return Tm(1, CLEAR, [(x, y), (x + 2 * s, y - 3), (x + 1 * s, y - 4), (x + 3 * s, y - 7)], "éclair", bare=True)


def onde(x, n=3, y=38):
    """The wave leaving along the ground on one side."""
    return [Tm(1, GOLD, [(x + 3 * i, y - i % 2), (x + 3 * i + 2, y - i % 2)], "onde", bare=True) for i in range(n)]


class Tonnebond(Bete):
    ID = "tonnebond"
    REGION = "nuages"
    W, H = 52, 40
    SHIFT = (2, 0)                         # room on both sides for its squash at the leap and the landing
    BOX = (12, 18, 40, 40)                 # x 12..40, y 18..40: pivot [26, 40]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        squash = lambda sx, sy: [(BODY + LEGS, scale(FEET, sx, sy))]  # noqa: E731
        throat = lambda k: [("logement du coeur", scale((38, 31), 1.0 + 0.1 * k, 1.0 + 0.1 * k))]  # noqa: E731
        blink = [(("oeil : pupille",), scale((34, 15), 1.0, 0.3))]
        idle = [F(), F(moves=squash(1.02, 0.98) + throat(1)), F(moves=squash(1.04, 0.96) + throat(2), coeur=1), F(moves=squash(1.02, 0.98) + throat(1)),
                F(moves=blink), F()]
        hop = [F(moves=squash(1.1, 0.85)), F(dy=-3, moves=squash(0.92, 1.1) + [("patte", move(0, 1))]), F(dy=-4, moves=squash(0.95, 1.06)),
               F(dy=-1), F(moves=squash(1.08, 0.9))]
        glow = {"crête": CLEAR}
        tele = [F(moves=squash(1.08, 0.88), coeur=1), F(moves=squash(1.14, 0.8), coeur=1, cols=glow),
                F(moves=squash(1.14, 0.76), coeur=2, cols=glow), F(dx=tremble(3, 4), moves=squash(1.15, 0.74), coeur=2, cols=glow)]
        stretch = squash(0.86, 1.18) + [("patte", where(lambda x, y: y > 34, move(0, 3)))]
        attack = [F(coeur=2, cols=glow, moves=stretch), F(coeur=1, cols=glow, moves=stretch, dy=-1), F(coeur=1, moves=stretch)]
        land = [F(moves=squash(1.16, 0.7), coeur=2, cols=glow, add=[eclair(8, 38), eclair(38, 38, -1)] + onde(0) + onde(40)),
                F(moves=squash(1.12, 0.84), coeur=1, add=onde(-1, 2) + onde(43, 2)), F(moves=squash(1.04, 0.96))]
        hurt = [F(dx=-2, coeur="h", add=miettes(PALE, [(10, 16), (40, 14)])), F(dx=-1, moves=squash(1.04, 0.96))]
        dull = {"corps": "#384068", "tête": "#384068", "bouffée": "#5c6898", "crête": "#a8742a", "oeil": "#a8742a", "ventre": "#8e9cc8"}
        flat = lambda k: [(BODY + LEGS, scale(FEET, 1.0 + 0.08 * k, 1.0 - 0.16 * k))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=flat(1)), F(coeur=-2, cols=dull, moves=flat(2)),
                 F(coeur=-2, cols=dull, moves=flat(3), keep={("bouffée", "crête"): 0.5}), F(coeur=-2, cols=dull, moves=flat(4), keep={"*": 0.4}),
                 self.vide(poussiere(PALE, [(14, 38), (24, 37), (34, 38)]) + poussiere(GOLD, [(19, 36), (29, 37)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", hop, fps=10, events=[(0, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("attack", attack, fps=10, loop=True),
            clip("recover", land, durations=[0.12, 0.16, 0.22], events=[(0, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Tonnebond, __name__)
