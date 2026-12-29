"""Outremonde, la Mer de nuages (2.236): La Virebise (36x36, box 20x24), a puff of cloud on two stubby feet that holds a crescent
of wind over its head. It throws it: the crescent flies out, turns and comes back to its hand (an enemy shot « boomerang »). A rose
heart in its side. Drawn by the kit om_kit_nuages."""
from om_kit_nuages import *  # noqa: F401,F403

DESSIN = """
E #8a84d0 10,31 17,35 [pied : arrière]
E #8a84d0 9,18 27,33 [corps : ombre]
E #b4b0ec 9,14 27,29 [corps]
E #dcd8f8 9,11 18,20 [bouffée : gauche]
E #dcd8f8 15,8 25,18 [bouffée : haut]
E #dcd8f8 20,12 28,21 [bouffée : droite]
E #f4f2ff 16,9 20,12 [bouffée : reflet]
E #b4b0ec 19,31 25,35 [pied : avant]
E #6e2e56 11,21 15,25 [logement du coeur]
E #f0a0c0 12,22 14,24 [coeur]
E #ffe0ec 12,22 12,22 [point blanc]
E #1a1630 19,19 20,22 [oeil : arrière]
E #1a1630 23,19 24,22 [oeil : avant]
E #f0a0c0 25,24 25,24 [joue]
T1 #5e58a8 21,25 23,25 [bouche]
T2 #8a84d0 26,23 29,18 [bras]
P #c6cfe8 27,6 31,8 33,13 32,19 30,14 28,10 [lame]
T1 #f4f2ff 29,8 31,12 [lame : reflet]
"""

HAND = (29, 18)     # where the arm holds the crescent
FEET = (18, 35)
BODY = ("corps", "bouffée", "oeil", "joue", "bouche", "logement du coeur", "coeur", "point blanc")
BLADE = ("lame",)
ARM = ("bras",)
LILAC, WHITE, ROSE = "#dcd8f8", "#f4f2ff", "#f0a0c0"


def souffle(x, y, n=2):
    """Short strokes of wind behind a throw."""
    return [Tm(1, WHITE, [(x - 4 * i, y + 3 * i), (x - 4 * i + 3, y + 3 * i)], "souffle", bare=True) for i in range(n)]


class Virebise(Bete):
    ID = "virebise"
    REGION = "nuages"
    W, H = 36, 36
    BOX = (8, 12, 28, 36)                  # x 8..28, y 12..36: pivot [18, 36]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        bob = lambda k: [(BODY + ARM + BLADE, move(0, k))]  # noqa: E731
        swing = lambda deg: [(ARM + BLADE, turn((26, 23), deg))]  # noqa: E731
        spin = lambda deg: [(BLADE, turn((30, 12), deg))]  # noqa: E731
        idle = [F(), F(moves=bob(1)), F(moves=bob(1) + spin(10)), F(moves=spin(10)), F(moves=bob(-1)), F()]
        steps = ((-1, 1), (0, 0), (1, -1), (0, 0))
        walk = [F(moves=[("pied : arrière", move(a, -abs(a))), ("pied : avant", move(b, -abs(b)))] + bob(-abs(a)))
                for a, b in steps]
        tele = [F(moves=swing(-25), coeur=1), F(moves=swing(-50) + bob(1), coeur=1), F(moves=swing(-70) + bob(1), coeur=2),
                F(dx=tremble(3, 4), moves=swing(-75) + bob(1) + spin(30), coeur=2)]
        attack = [F(moves=swing(30), hide=BLADE, add=souffle(33, 14)), F(moves=swing(20), hide=BLADE, coeur=1), F(moves=swing(5), hide=BLADE)]
        catch = [F(moves=swing(10)), F(moves=bob(1)), F()]
        hurt = [F(dx=-2, coeur="h", add=miettes(LILAC, [(8, 12), (28, 10)])), F(dx=-1, moves=bob(1))]
        dull = {"corps": "#8a84d0", "bouffée": "#b4b0ec", "bouffée : reflet": "#dcd8f8", "lame": "#8e9cc8"}
        sink = lambda k: [(BODY + ARM + BLADE + ("pied",), chain(scale(FEET, 1.0 + 0.12 * k, 1.0 - 0.22 * k), move(0, k)))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=dull, moves=sink(1)),
                 F(coeur=-2, cols=dull, moves=sink(2), keep={("bouffée", "lame"): 0.6}),
                 F(coeur=-2, cols=dull, moves=sink(3), keep={"*": 0.4}),
                 self.vide(poussiere(LILAC, [(12, 33), (18, 32), (24, 33)]) + poussiere(WHITE, [(15, 30), (21, 31)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.16, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.1, 0.12], events=[(0, "fire")]),
            clip("recover", catch, durations=[0.14, 0.16, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Virebise, __name__)
