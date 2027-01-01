"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): la Vitrelle (36x34, box 14x16), a small spirit of
glass born of a fulgurite: a jagged shard of green glass lit on its left and veined with lightning, two little fins of glass on
its back, one bright eye near its tip, a glass-of-lightning heart low in the shard, a splinter floating under it. It flies, leaps
from one glint to the next (the engine's teleport) and shoots a ray from its eye that pins Nova down (« Rayon vitreux »: the
engine draws the beam; the sheet shows its spark at the eye, « fire »). It breaks into splinters when it dies. Drawn by the kit
om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
P #1f6d66 14,17 9,18 7,21 9,22 14,20 [ailette : loin]
T1 #3fa596 13,18 9,20 [ailette : loin fil]
P #3fa596 18,6 23,13 22,21 18,28 14,21 13,13 [éclat]
P #7fcdb9 18,7 18,27 15,21 14,13 [éclat : clair]
P #1f6d66 22,18 18,28 18,21 [éclat : ombre]
T1 #d6fffa 17,9 15,14 [éclat : reflet]
T1 #08f0e2 21,15 19,18 21,20 19,23 [éclat : veine]
P #7fcdb9 14,11 10,6 7,6 7,9 12,15 [ailette : près]
T1 #d6fffa 13,11 9,7 [ailette : fil]
P #3fa596 17,29 20,29 18,32 [éclat bas]
E #123634 18,11 22,15 [oeil : orbite]
E #d6fffa 19,12 21,14 [oeil]
E #1a0d16 21,12 21,13 [oeil : pupille]
E #123634 15,18 18,21 [logement du coeur]
E #08f0e2 16,19 17,20 [coeur]
E #ffffff 16,19 16,19 [point blanc]
"""

FINS = ("ailette",)
ROOT = (16, 16)
SHARD = ("éclat", "oeil") + HEART + ("ailette",)
EYE_C = (19, 13)
GLASS, PALE, BOLT, WHITE = "#3fa596", "#d6fffa", "#08f0e2", "#ffffff"


def glint(x, y, col=PALE):
    """A glint of 2x2 pixels (lone pixels do not survive the x4)."""
    return Em(col, x, y, x + 1, y + 1, "scintille")


class Vitrelle(Bete):
    ID = "vitrelle"
    REGION = "sables"
    W, H = 36, 34
    BOX = (11, 11, 25, 27)                 # x 11..25, y 11..27: pivot [18, 27]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CENTER = (18, 18)

    def rangees(self):
        F = self.f
        fin = lambda d: [(("ailette : près", "ailette : fil"), turn((14, 12), d)), (("ailette : loin", "ailette : loin fil"), turn((14, 18), -0.7 * d))]  # noqa: E731
        bob = lambda k: [("éclat bas", move(0, k))]  # noqa: E731
        lit = {"éclat : reflet": WHITE, "éclat : clair": PALE}
        idle = [F(moves=fin(0)), F(dy=-1, moves=fin(-14) + bob(-1), add=[glint(23, 9)]), F(dy=-1, moves=fin(-22) + bob(-1), cols=lit, coeur=1),
                F(moves=fin(-10), add=[glint(12, 24)]), F(dy=1, moves=fin(6) + bob(1)), F(dy=1, moves=fin(10) + bob(1), add=[glint(24, 20)])]
        fly = [F(tilt=12, moves=fin(a) + bob(b), dy=d) for a, b, d in ((0, 0, 0), (-20, 0, -1), (-28, -1, -1), (-12, -1, 0), (8, 1, 1), (4, 1, 0))]
        # The ray: it leans back, its eye fills with lightning; a spark at the eye as the beam leaves it.
        charge = lambda r: Em(BOLT, EYE_C[0] - r, EYE_C[1] - r, EYE_C[0] + r, EYE_C[1] + r, "charge")  # noqa: E731
        hot = {"oeil": BOLT, "oeil : pupille": WHITE}
        tele = [F(tilt=-6, moves=fin(-14), coeur=1, cols={"oeil": BOLT}),
                F(tilt=-10, moves=fin(-14), coeur=1, cols=hot, add=[etincelles(PALE, EYE_C, 5, 4)]),
                F(tilt=-12, moves=fin(-18), coeur=2, cols=dict(hot, **lit), add=[etincelles(BOLT, EYE_C, 4, 4, 0.5)]),
                F(tilt=-12, dx=tremble(3, 4), moves=fin(-18), coeur=2, cols=dict(hot, **lit), add=[etincelles(WHITE, EYE_C, 3, 4)])]
        beam = lambda n: [Tm(3, BOLT, [(21, 13), (20 + n, 13)], "rayon"), Tm(1, WHITE, [(21, 13), (20 + n, 13)], "rayon : coeur")]  # noqa: E731
        attack = [F(dx=-1, moves=fin(10), coeur=2, cols=hot, add=[charge(2)] + beam(11)),
                  F(dx=-1, moves=fin(6), coeur=2, cols=hot, add=beam(11)),
                  F(moves=fin(0), coeur=1, cols={"oeil": BOLT}, add=beam(6)), F(moves=fin(-6))]
        hurt = [F(dx=-2, tilt=-14, coeur="h", moves=fin(20), add=[fente([(17, 9), (19, 15), (17, 19)], "#123634"), glint(9, 22)]),
                F(dx=-1, tilt=-6, moves=fin(8)), F()]
        dull = {"éclat": "#1f6d66", "éclat : clair": GLASS, "éclat : veine": "#0a9c96", "oeil": "#1f6d66", "ailette : près": GLASS}
        crack = [fente([(18, 8), (19, 13), (17, 18), (19, 23), (18, 27)], "#123634")]
        half = lambda deg, dx, dy: [Moitie((18, 0), (18, 34), -deg, 1, about=(18, 20), dx=-dx, dy=dy),  # noqa: E731
                                    Moitie((18, 0), (18, 34), deg, -1, about=(18, 20), dx=dx, dy=dy)]
        death = [F(dx=-2, coeur="h", cols={"oeil": WHITE}, add=crack + [etincelles(PALE, (18, 18), 9, 5)]),
                 F(coeur=-1, cols=dull, cut=half(10, 1, 1), add=crack),
                 F(coeur=-2, cols=dull, cut=half(25, 3, 3), hide=("éclat bas",), keep={"*": 0.7}, add=[etincelles(PALE, (18, 18), 11, 6, 0.5)]),
                 F(coeur=-2, cols=dull, cut=half(30, 5, 6), hide=("éclat bas", "ailette"), keep={"*": 0.4}),
                 self.vide([eclat(GLASS, (13, 32)), eclat("#1f6d66", (22, 32), 0.4), glint(17, 31)]),
                 self.vide([eclat("#1f6d66", (14, 32), -0.3), glint(21, 31, GLASS)])]
        return [
            clip("idle", idle, fps=8),
            clip("move", fly, fps=10),
            clip("telegraph", tele, durations=[0.14, 0.14, 0.16, 0.16]),
            clip("attack", attack, durations=[0.08, 0.14, 0.14, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, durations=[0.1, 0.12, 0.1]),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(Vitrelle, __name__)
