"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): the Lézardune (60x24, box 24x12, its drawing moved 2 pixels right), a dune lizard the
colour of sandstone, quick as lightning: a low body with brown spots, a long whip of a tail, four splayed legs, a flat head with a
dark eye and a frill of clay folded on its neck, an amber heart on its flank. It lashes with its tail (« hit ») and spits a
burning gob (« fire », another frame of the same clip); hurt down to half, it flies into a rage (its clip « rage »): it swells, its
scales go red as clay, its frill opens wide. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T1 #4a2418 35,20 36,22 37,23 [patte : avant loin]
T1 #4a2418 27,20 27,22 26,23 [patte : arrière loin]
T3 #d98f4c 24,18 19,19 [queue]
T2 #d98f4c 19,19 13,20 [queue : milieu]
T1 #d98f4c 13,20 8,20 4,19 2,18 [queue : bout]
T1 #c9783c 18,20 13,21 7,21 [queue : ombre]
E #8a4a28 16,19 17,19 [queue : bande]
E #8a4a28 10,20 10,20 [queue : bande]
E #c9783c 22,16 38,22 [corps : ventre]
E #d98f4c 22,15 38,21 [corps]
E #eaa85e 24,15 35,17 [corps : dos]
T1 #eaa85e 26,21 34,21 [corps : gorge]
E #8a4a28 25,16 26,17 [tache]
E #8a4a28 33,17 34,18 [tache]
E #8a4a28 36,18 36,18 [tache]
E #8a4a28 28,20 28,20 [tache]
P #d98f4c 36,17 39,15 43,15 46,17 46,18 43,19 37,20 [tête]
T1 #eaa85e 39,16 43,16 [tête : reflet]
P #c9783c 38,19 43,19 46,18 45,20 39,20 [mâchoire]
E #1a0d16 41,16 42,17 [oeil]
E #f3e7da 41,16 41,16 [oeil : reflet]
P #d98062 37,15 35,16 35,19 37,20 38,17 [crête : collerette]
T1 #b3543a 36,16 36,19 [crête : collerette pli]
T2 #8a4a28 35,19 37,21 [patte : avant]
T1 #8a4a28 37,21 39,23 [patte : avant]
T1 #4a2418 39,23 41,23 [patte : avant doigts]
T2 #8a4a28 26,19 24,21 [patte : arrière]
T1 #8a4a28 24,21 23,23 [patte : arrière]
T1 #4a2418 23,23 20,23 [patte : arrière doigts]
E #5a2208 29,17 32,20 [logement du coeur]
E #f7b548 30,18 31,19 [coeur]
E #fff0c0 30,18 30,18 [point blanc]
"""

TAIL = ("queue",)
HEAD = ("tête", "mâchoire", "oeil")
NECK = (37, 18)
JAW = (39, 19)
HIP = (24, 18)
BODY = ("corps", "tache") + HEART
FRILL = {"crête : collerette": [(37, 15), (33, 10), (31, 16), (34, 21), (38, 18)],
         "crête : collerette pli": [(34, 12), (33, 19)]}
RED = {"corps : gorge": "#f2b594", "queue : ombre": "#b3543a", "corps": "#d98062", "corps : dos": "#f2b594", "corps : ventre": "#b3543a", "queue": "#d98062", "tête": "#d98062",
       "tête : reflet": "#f2b594", "mâchoire": "#b3543a", "tache": "#7f3527", "crête : collerette": "#b3543a",
       "crête : collerette pli": "#7f3527", "patte": "#7f3527"}


def swish(deg):
    """The tail swung round the hip (positive: it lifts and comes over)."""
    return [(TAIL, turn(HIP, deg))]


def whip(deg):
    """The tail bent along its length: its tip goes furthest."""
    return [(TAIL, where(lambda x, y: x < 20, turn((20, 19), deg))), (TAIL, turn(HIP, deg * 0.5))]


def gait(a):
    """The legs: the near pair and the far pair step against each other."""
    return [("patte : avant", where(lambda x, y: y > 21, move(a, 0))), ("patte : avant doigts", move(a, 0)),
            ("patte : arrière", where(lambda x, y: y > 21, move(-a, 0))), ("patte : arrière doigts", move(-a, 0)),
            ("patte : avant loin", where(lambda x, y: y > 21, move(-a, 0))), ("patte : arrière loin", where(lambda x, y: y > 21, move(a, 0)))]


def gob(x, y, r=1):
    """The burning gob of spit."""
    return [Em("#ffb347", x - r, y - r, x + r + 1, y + r, "crachat"), Em("#fff8e0", x, y - r, x, y - r, "crachat")]


class Lezardune(Bete):
    ID = "lezardune"
    REGION = "sables"
    W, H = 60, 24
    SHIFT = (2, 0)                         # the drawing moved 2 pixels right (its tail tip reaches the left edge when hurt)
    BOX = (20, 12, 44, 24)                 # x 20..44, y 12..24: pivot [32, 24]
    MARKS = lis(DESSIN)
    COEUR = HEART
    CRETE = FRILL

    def rangees(self):
        F = self.f
        nod = lambda d: [(HEAD + ("tête : reflet", "oeil : reflet"), turn(NECK, d))]  # noqa: E731
        gape = lambda d: [("mâchoire", turn(JAW, d))]  # noqa: E731
        up = lambda k: [(BODY + HEAD + ("corps : dos", "corps : ventre", "corps : gorge", "tête : reflet", "oeil : reflet", "crête"), move(0, -k))]  # noqa: E731
        idle = [F(), F(moves=swish(-3) + nod(-3)), F(moves=swish(-5) + nod(-5), coeur=1), F(moves=swish(-3)), F(moves=nod(2)), F()]
        walk = [F(moves=gait((2, 1, -1, -2, -1, 1)[i]) + whip((6, 3, -3, -6, -3, 3)[i]) + (up(1) if i % 3 == 1 else []))
                for i in range(6)]
        tele = [F(moves=whip(12) + nod(-4), coeur=1, crete=0.3), F(moves=whip(24) + nod(-6) + gape(8), coeur=1, crete=0.6),
                F(moves=whip(34) + nod(-8) + gape(14), coeur=2, crete=1.0),
                F(dx=tremble(3, 4), moves=whip(38) + nod(-8) + gape(16), coeur=2, crete=1.0)]
        attack = [F(dx=2, moves=whip(-2) + nod(4), coeur=2, crete=0.8, add=[nuage(8, 23, 2), nuage(15, 23, 2)]),   # the lash (hit)
                  F(dx=1, moves=nod(-6) + gape(24), coeur=1, crete=0.8, add=sable([(5, 21), (12, 20)])),
                  F(moves=nod(-8) + gape(30), coeur=1, crete=0.6, add=gob(49, 16)),                      # the spit (fire)
                  F(moves=nod(-3) + gape(10), crete=0.3, add=gob(54, 15, 0)), F()]
        rage = [F(cols=RED, crete=1, coeur=2, moves=up(1) + swish(8) + gape(10) + [(BODY, scale((30, 19), 1.1, 1.15))]),
                F(cols=RED, crete=1, coeur=1, moves=up(1) + swish(14) + gape(16) + gait(1) + [(BODY, scale((30, 19), 1.12, 1.2))]),
                F(dx=1, cols=RED, crete=1, coeur=2, moves=up(1) + swish(6) + gape(8) + gait(-1) + [(BODY, scale((30, 19), 1.1, 1.15))]),
                F(cols=RED, crete=1, coeur=1, moves=swish(10) + gape(14) + [(BODY, scale((30, 19), 1.08, 1.1))])]
        hurt = [F(dx=-2, coeur="h", cols={"coeur": "#e08a1e"}, moves=nod(-10) + swish(15) + gape(10)), F(dx=-1, moves=nod(-4)), F()]
        flip = lambda sy, dy=0: [("*", chain(scale((30, 19), 1.0, sy), move(0, dy)))]  # noqa: E731
        kicks = lambda k: [("patte", where(lambda x, y: y < 17, move(k, 0)))]  # noqa: E731
        dead = {"coeur": "#a34a0e", "corps : dos": "#c9783c", "oeil : reflet": "#1a0d16"}
        death = [F(dx=-2, coeur="h", cols={"coeur": "#e08a1e"}, moves=nod(-14) + swish(20) + gape(16)),
                 F(coeur=-1, cols=dead, moves=flip(0.5, 2) + gape(20)),
                 F(coeur=-2, cols=dead, moves=flip(-1.0, 1) + kicks(1) + gape(20)),
                 F(coeur=-2, cols=dead, moves=flip(-1.0, 1) + kicks(-1) + gape(20), keep={"*": 0.75}),
                 F(coeur=-2, cols=dead, moves=flip(-0.9, 1.5) + gape(20), keep={"*": 0.4}),
                 self.vide([eclat("#c9783c", (24, 23)), eclat("#8a4a28", (34, 23), 0.4), eclat("#d98062", (29, 23), -0.3)] + sable([(18, 23), (40, 23)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=14, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.12, 0.12]),
            clip("attack", attack, durations=[0.05, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit"), (2, "fire")]),
            clip("rage", rage, fps=16, loop=True),
            clip("hurt", hurt, durations=[0.08, 0.1, 0.1]),
            clip("death", death, durations=[0.08, 0.1, 0.12, 0.12, 0.16, 0.3]),
        ]


emit(Lezardune, __name__)
