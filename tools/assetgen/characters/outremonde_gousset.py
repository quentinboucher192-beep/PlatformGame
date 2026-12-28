"""Outremonde, les Racines suspendues (2.227, la quatrième vague): the Gousset (34x26, box 16x12), a pea pod lying on three
root legs, its seam across, two peas showing, a curled tendril at its end, an amber heart in its middle. It throws a pod
that bursts into three peas where it lands (« Gousse éclatée »); further from the Seuil, into five. Drawn by the kit
om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #4a3228 11,21 10,25 [patte 1]
T1 #4a3228 16,22 16,25 [patte 2]
T1 #4a3228 21,21 22,25 [patte 3]
E #6fd58a 6,14 26,22 [cosse]
E #2f9a5c 8,18 24,22 [ventre]
T1 #1f6b45 8,18 24,18 [couture]
E #b9f5a8 9,15 12,17 [pois 1]
E #b9f5a8 20,15 23,17 [pois 2]
P #2f9a5c 25,15 27,10 29,12 26,16 [crête : vrille]
E #8a4a1c 14,15 18,19 [logement du coeur]
E #ffc24a 15,16 17,18 [coeur]
E #fff2b0 15,16 15,16 [point blanc]
"""

POD = ("cosse", "ventre", "couture", "pois 1", "pois 2", "crête : vrille", "logement du coeur", "coeur", "point blanc")
FOOT = (16.0, 25.0)
SEAM = ((0, 18), (32, 18))  # the line it splits along: its upper half (side 1) and its lower half


def sw(k):
    """The pod squashed by the share k (negative: stretched), on its legs."""
    return [(POD, scale(FOOT, 1 + k, 1 - k))]


class Gousset(Bete):
    ID = "gousset"
    W, H = 34, 26
    BOX = (9, 14, 25, 26)              # x 9..25, y 14..26: pivot [17, 26]
    SHIFT = (1, 0)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : vrille": [(25, 15), (26, 7), (28, 8), (26, 16)]}

    def rangees(self):
        F = self.f
        legs = lambda a: [("patte 1", move(a, 0)), ("patte 3", move(-a, 0))]  # noqa: E731
        idle = [F(), F(moves=sw(0.03)), F(coeur=1), F(moves=sw(0.02))]
        walk = [F(moves=legs(-1)), F(dy=-1), F(moves=legs(1)), F(dy=-1)]
        dark = {"couture": "#143d2c"}
        tele = [F(moves=sw(0.06)), F(moves=sw(0.1), coeur=1, crete=0.5), F(moves=sw(0.14), coeur=2, crete=1),
                F(dx=-1, moves=sw(0.14), coeur=2, crete=1, cols=dark)]
        attack = [F(moves=sw(-0.08), coeur=2, crete=1, cols=dark, hide=("pois 1",)),
                  F(moves=sw(-0.03), coeur=1, crete=1, hide=("pois 1",)), F(coeur=1, crete=0.5), F()]
        hurt = [F(dx=-2, tilt=-10, coeur="h"), F(dx=-1, moves=sw(0.05)), F()]
        death = [F(coeur=1, add=[fente([(8, 18), (16, 17), (24, 18)])]),
                 F(coeur=-1, cut=[Moitie(*SEAM, -10, 1, about=(6, 18)), Moitie(*SEAM, 0, -1)]),
                 F(coeur=-2, cols={("cosse", "ventre"): "#1f6b45"},
                   cut=[Moitie(*SEAM, -24, 1, about=(6, 18), dy=1), Moitie(*SEAM, 0, -1, dy=1)]),
                 self.vide([eclat("#6fd58a", (10, 25)), eclat("#2f9a5c", (20, 25), 0.4), Px("#b9f5a8", (15, 25), "pois")]),
                 self.vide([eclat("#2f9a5c", (14, 25), -0.3)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Gousset, __name__)
