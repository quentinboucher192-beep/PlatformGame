"""Outremonde, les Racines suspendues (second wave « à rôle »): the Cupule (58x54, box 12x20), a scaled cup girt with a band of wax that
carries a big golden kernel, on a green coiled spring instead of legs: it does not strike, it runs away with its treasure. Its marks are
those of its fiche (atelier_outremonde/racines_roles/fiches/cupule.md), drawn as they are by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #2f9a5c 16,25 23,28 8,31 23,35 8,38 24,42 [ressort de vrille : trois spires à jour]
T1 #6fd58a 22,28 9,31 [spire claire]
T1 #6fd58a 22,35 9,38 [spire claire]
E #e08a2c 9,2 23,17 [noyau : son trésor et son coeur]
E #ffc24a 10,3 21,15 [noyau clair]
E #fff2b0 12,5 15,8 [point blanc]
P #4a3228 5,11 8,14 24,14 27,11 25,20 20,26 12,26 7,20 [cupule]
P #6e4b36 7,15 14,15 14,25 10,23 8,19 [joue claire]
T1 #e9e2c4 7,15 25,15 [bande de cire]
T1 #96704c 8,19 10,17 12,19 [écailles]
T1 #96704c 13,19 15,17 17,19 [écailles]
T1 #96704c 18,19 20,17 22,19 [écailles]
P #2f9a5c 6,13 1,5 6,7 5,1 10,9 [crête : deux folioles couchées vers l'arrière]
"""

SPRING = ("ressort de vrille", "spire claire")
KERNEL = ("noyau", "noyau clair", "point blanc")
CUP = ("cupule", "joue claire", "bande de cire", "écailles", "crête") + KERNEL
TOP, GROUND = 25.0, 42.0          # the spring's two ends


def spring(h, top=None, trail=0.0):
    """The spring `h` pixels high (17 at rest), held at its foot on the ground (top=None) or under the cup (top: its top's y);
    `trail`: its foot left behind by so many pixels (in the air)."""
    k = h / (GROUND - TOP)
    f = scale((16, GROUND), 1, k) if top is None else chain(scale((16, TOP), 1, k), move(0, top - TOP))
    return (SPRING, chain(f, along((16, TOP), (16, GROUND), -trail, 0)) if trail else f)


def cup(dy):
    return (CUP, move(0, dy))


class Cupule(Bete):
    ID = "cupule"
    W, H = 58, 54                      # the fiche's 32x44, wider and higher: it leans by 20 degrees, leaps 8 pixels high, breaks open
    BOX = (24, 32, 36, 52)             # the fiche's box (x 10..22, y 22..42) moved with the drawing: pivot [30, 52]
    SHIFT = (14, 10)
    MARKS = lis(DESSIN)
    COEUR = ("noyau : son trésor et son coeur", "noyau clair", "point blanc")
    CRETE = {"crête": [(6, 13), (3, 0), (7, 5), (10, -1), (10, 9)]}            # its two leaflets stand up, 9 to 14 high, when it runs

    def rangees(self):
        F = self.f
        rest = lambda d: [cup(d), spring(17 - d)]  # noqa: E731
        idle = [F(), F(moves=rest(-1)), F(moves=rest(-2) + [("noyau", move(0, -1)), ("noyau clair", move(0, -1)), ("point blanc", move(0, -1))]),
                F(moves=rest(-1)), F(moves=[("point blanc", move(1, 0))]), F(moves=rest(1))]
        air = lambda dy, **kw: F(dy=dy, moves=[spring(8, TOP)], **kw)  # noqa: E731
        walk = [F(moves=rest(4)), F(moves=rest(-3) + [("crête", turn((7, 12), -30))]), air(-6), air(-6, tilt=10, center=(16, 20)), F(moves=rest(2))]
        run = [F(moves=[cup(11), spring(6)], crete=1, coeur=1),
               F(tilt=17, center=(16, 42), dy=-3, moves=rest(-1), crete=1, coeur=1),
               F(dy=-6, moves=[spring(13, TOP, 5), (KERNEL, move(0, -2))], crete=1, coeur=1),
               F(dy=-6, moves=[spring(13, TOP)], crete=1, coeur=1, add=[Em("#ffc24a", 2, 28, 3, 29), Em("#ffc24a", 5, 33, 6, 34)]),
               F(dy=-3, moves=[spring(20, TOP)], crete=1, coeur=1),
               F(moves=rest(3), crete=1, coeur=1)]
        hurt = [F(moves=[(CUP, turn((16, 24), -22)), (KERNEL, move(0, -3))]), F(crete=1, coeur=1)]
        mid = ((16, 0), (16, 48))
        upper = ((0, 27), (40, 27), 1)                                       # the cup (above y 27) and the spring (below)
        halves = lambda deg, dy=0, dx=0, spring_k=1.0: [  # noqa: E731
            Moitie(*mid, -deg, -1, about=(12, 26), dx=-dx, dy=dy, also=[upper]),
            Moitie(*mid, deg, 1, about=(20, 26), dx=dx, dy=dy, also=[upper]),
            Moitie((0, 27), (40, 27), 0, -1)]
        faded = {"crête": "#143d2c"}                                         # its leaflets wither as it breaks
        rolled = (KERNEL, move(9, 25))                                       # the kernel rolled out onto the ground, in front
        death = [F(add=[fente([(16, 15), (16, 25)])]),
                 F(moves=[rolled], add=[fente([(16, 15), (16, 25)])]),
                 F(hide=KERNEL, add=[fente([(16, 15), (16, 25)])] + etincelles("#fff2b0", (25.5, 34.5), 7) + [Px("#fff2b0", (25, 34))]),
                 F(hide=KERNEL, cut=halves(14, 1, 1), cols=faded),
                 F(hide=KERNEL, cut=halves(30, 5, 2), moves=[spring(10)], cols=faded),
                 F(hide=KERNEL, cut=halves(40, 8, 1), moves=[spring(8)], cols=faded),
                 self.vide([Pm("#96704c", [(9, 42), (11, 40), (13, 42)], "écaille"), Pm("#96704c", [(20, 42), (22, 40), (24, 42)], "écaille"),
                            Tm(1, "#2f9a5c", [(14, 42), (16, 39), (19, 40), (18, 42)], "boucle de vrille"),
                            Pm("#143d2c", [(4, 42), (6, 40), (8, 42)], "miette de foliole")]),
                 self.vide([Pm("#96704c", [(14, 42), (17, 39), (20, 42)], "écaille")])]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (4, "footstep")]),
            clip("run", run, fps=12, events=[(0, "footstep"), (5, "footstep")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False),
        ]


emit(Cupule, __name__)
