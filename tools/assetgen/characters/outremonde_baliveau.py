"""Outremonde, les Racines suspendues (second wave « à rôle »): the Baliveau (62x65, box 14x40), a young trunk flying three leaf pennants,
the pack's standard-bearer: it lobs a drupe over the heads of those that march in front of it. Its marks are those of its fiche
(atelier_outremonde/racines_roles/fiches/baliveau.md), drawn as they are by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #1f6b45 28,9 18,8 10,12 1,10 6,15 2,19 14,20 28,18 [fanion du haut, le plus long]
P #2f9a5c 28,19 18,20 11,24 4,23 8,28 5,32 17,31 28,28 [fanion du milieu]
P #6fd58a 28,29 20,31 12,35 15,37 12,41 21,39 28,35 [petit fanion]
T1 #143d2c 27,13 6,14 [nervure]
T1 #1f6b45 27,24 9,27 [nervure]
T1 #143d2c 5,20 14,21 27,19 [jour entre les fanions]
T1 #143d2c 7,32 17,32 27,29 [jour entre les fanions]
T3 #6e4b36 27,48 29,28 29,6 [mât]
T1 #96704c 26,46 28,28 28,7 [arête claire du mât]
P #4a3228 16,62 21,55 20,47 24,42 29,42 33,48 31,55 37,62 30,62 26,58 22,62 [souchet et ses trois racines]
P #6e4b36 22,55 21,48 24,43 27,43 23,50 24,56 [joue claire]
T2 #4a3228 30,46 36,48 40,44 [rameau qui porte la drupe]
E #e08a2c 38,37 45,44 [drupe]
E #ffc24a 39,38 42,41 [reflet de la drupe]
E #8a4a1c 23,46 31,54 [logement du coeur]
E #ffc24a 24,47 30,53 [coeur]
E #fff2b0 25,48 27,50 [point blanc]
P #b9f5a8 28,8 24,1 29,4 33,1 31,8 [crête : deux pousses]
"""

FLAGS = ("fanion du haut", "fanion du milieu", "petit fanion", "nervure", "jour entre les fanions")
MAST = ("mât", "arête claire du mât")
TOP = MAST + FLAGS + ("crête",)                      # what leans with the mast
DRUPE = ("drupe", "reflet de la drupe")
FOOT = (28.0, 48.0)                                  # where the mast leaves the stump
TIPS = along((28, 0), (1, 0), 0, 1)                  # the share of the way to a pennant's tip (x 28 its root, x 1 its tip)
BREAK = (28.5, 33.0)                                 # where it breaks, a third of the way up


def tips(dy=0.0, dx=0.0):
    """The pennants' tips moved, their roots held on the mast."""
    return along((28, 0), (1, 0), dx, dy)


def lean(px):
    """The mast leaned by `px` pixels at its top (positive: forward), round its foot."""
    return turn(FOOT, math.degrees(math.atan2(px, 42)))


def rameau(c):
    """The twig's end follows the drupe's centre `c` (at rest (42, 41), the twig's end 2 to the left and 3 below)."""
    end = (c[0] - 2, c[1] + 3)
    if c[0] >= 38:
        return where(lambda x, y: x >= 39, lambda q: end)
    elbow = (30 + (end[0] - 30) * 0.5 + 3, 46 + (end[1] - 46) * 0.5)   # pulled back to the mast: folded, its elbow against it
    return where(lambda x, y: x >= 34, lambda q: end if q[0] >= 39 else elbow)


def crest_up(k):
    """The mast's top comes down with the shoots' base when they stand (k 0..1): it never pokes out between them."""
    return (MAST, where(lambda x, y: y < 13, move(0, 5 * k)))


def drupe_at(c):
    return move(c[0] - 42, c[1] - 41)


# The death: the mast in two pieces at its break, the stump in two halves (the heart goes with the right one)
def _death_marks():
    out = []
    for m in lis(DESSIN):
        if m.label == "mât":
            out += [Tm(3, m.col, [(27, 48), (28, 34)], "mât bas"), Tm(3, m.col, [(28, 33), (29, 28), (29, 6)], "mât haut")]
        elif m.label == "arête claire du mât":
            out += [Tm(1, m.col, [(26, 46), (27, 35)], "arête basse"), Tm(1, m.col, [(27, 32), (28, 28), (28, 7)], "arête haute")]
        elif m.label.startswith("souchet"):
            out += [Pm(m.col, [(16, 62), (21, 55), (20, 47), (23, 43), (23, 60), (22, 62)], "souchet gauche"),
                    Pm(m.col, [(24, 42), (29, 42), (33, 48), (31, 55), (37, 62), (30, 62), (26, 58), (24, 60)], "souchet droit")]
        elif m.label == "joue claire":
            out.append(Pm(m.col, [(22, 55), (21, 48), (23, 44), (23, 55)], "joue claire"))
        else:
            out.append(m)
    return out


DEATH = _death_marks()
UPPER = ("mât haut", "arête haute", "crête")
LEFT = ("souchet gauche", "joue claire", "mât bas", "arête basse")
RIGHT = ("souchet droit", "logement du coeur", "coeur", "point blanc", "rameau qui porte la drupe")


class Baliveau(Bete):
    ID = "baliveau"
    W, H = 62, 65                      # the fiche's 48x64, wider and higher: its rest drawing reaches x 1, x 46 and y 1, it leans, walks, its drupe rolls
    BOX = (29, 24, 43, 64)             # the fiche's box (x 19..33, y 22..62) moved with the drawing: pivot [36, 64]
    SHIFT = (10, 2)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête": [(28, 13), (22, 1), (29, 6), (36, 1), (31, 13)]}   # 12 high, its base 5 lower on the mast, spread by 3

    def rangees(self):
        F = self.f
        idle = [F(),
                F(moves=[(FLAGS, tips(1))]),
                F(moves=[(FLAGS, tips(2)), ("fanion du milieu", move(1, 0))]),
                F(moves=[(FLAGS, tips(1))], coeur=1),
                F(moves=[(FLAGS, tips(-1)), (DRUPE, move(0, 1)), ("rameau qui porte la drupe", rameau((42, 42)))]),
                F(moves=[(FLAGS, tips(-0.5))])]
        front = lambda d: where(lambda x, y: x >= 34 and y >= 58, move(d, 0))  # noqa: E731
        back = lambda d: where(lambda x, y: x <= 19 and y >= 58, move(-d, 0))  # noqa: E731
        walk = []
        for root in (front, back):
            walk += [F(moves=[("souchet et ses trois racines", root(4))]),
                     F(dy=-1, moves=[(TOP, lean(1)), ("souchet et ses trois racines", root(1))]),
                     F(moves=[("souchet et ses trois racines", root(-1)), (FLAGS, tips(0, -3))])]
        hold = lambda c, **kw: dict(moves=[(DRUPE, drupe_at(c)), ("rameau qui porte la drupe", rameau(c))] + kw.pop("moves", []), **kw)  # noqa: E731
        taut = [(FLAGS, tips(-2))]
        tele = [F(**hold((38, 41))),
                F(**hold((32, 40), moves=[crest_up(0.5), (TOP, lean(-2))], crete=0.5, coeur=1)),
                F(**hold((28, 36), moves=[crest_up(1), (TOP, lean(-2))], crete=1, coeur=1)),
                F(**hold((28, 36), moves=[crest_up(1), (TOP, lean(-2))] + taut, crete=1, coeur=2)),
                F(dx=1, **hold((28, 36), moves=[crest_up(1), (TOP, lean(-2))] + taut, crete=1, coeur=2,           # the drupe edged with the clear tone
                               add=[Em("#fff2b0", 23, 31, 32, 40), Em("#e08a2c", 24, 32, 31, 39), Em("#ffc24a", 25, 33, 28, 36)]))]
        attack = [F(**hold((42, 34), moves=[crest_up(1), (TOP, lean(4))], crete=1, coeur=2)),
                  F(moves=[crest_up(1), (TOP, lean(3)), ("rameau qui porte la drupe", rameau((45, 34)))], hide=DRUPE, crete=1, coeur=1),
                  F(moves=[crest_up(0.5), (TOP, lean(2))], hide=DRUPE, crete=0.5, coeur=1),
                  F(hide=DRUPE)]
        hurt = [F(dx=-3, moves=[(FLAGS, scale((28.5, 20), -0.6, 1))]), F(dx=-1, coeur="h", moves=[(FLAGS, tips(0, 3))])]   # flung forward past the mast
        D = lambda **kw: F(marks=DEATH, **kw)  # noqa: E731
        out = {"drupe": "#8a4a1c", "reflet de la drupe": "#6e4b36"}                # the drupe goes out as it falls, and rolls
        drop = lambda x: (DRUPE, drupe_at((x, 59)))  # noqa: E731
        flat = chain(move(3, 62 - 41), scale((18, 62), 1, 0.3))                  # the pennants lying on the ground, 3 px off the left edge
        lying = chain(turn(BREAK, -90), move(0, 27))                             # the mast's top on the ground
        snap = (27.5, 34.0)                                                      # broken clean: the top turns round its back corner
        death = [D(coeur=1, moves=[(UPPER + FLAGS, turn(snap, -4))], add=[fente([(26, 34), (30, 33)], w=2)]),
                 D(coeur=-1, cols=out, moves=[(UPPER + FLAGS, chain(turn(snap, -30), move(-1, 1))), (FLAGS, move(3, 0)), drop(41)],
                   add=[fente([(26, 35), (29, 34)], w=2)]),
                 D(coeur=-1, cols=out, moves=[(UPPER, chain(turn(BREAK, -60), move(0, 6))), (FLAGS, chain(turn(BREAK, -45), move(-1, 14))),
                                              (LEFT, turn((22, 62), -5)), (RIGHT, turn((30, 62), 5)), drop(43)]),
                 D(coeur=-2, cols=out, moves=[(UPPER, lying), (FLAGS, chain(turn(BREAK, -15), move(3, 20), scale((18, 62), 1, 0.6))),
                                              (LEFT, chain(turn((22, 62), -8), move(-1, 0))), (RIGHT, chain(turn((30, 62), 8), move(1, 0))), drop(45)]),
                 D(coeur=-2, crete=0, cols=out, moves=[(UPPER, lying), (FLAGS, flat), (LEFT, move(-2, 0)), (RIGHT, move(2, 0)), drop(46)]),
                 D(coeur=-2, moves=[(UPPER, lying), (FLAGS, flat), (LEFT, move(-3, 0)), (RIGHT, move(3, 0))], hide=DRUPE,
                   keep={FLAGS + ("crête",): 0.5}, add=miettes("#6fd58a", [(9, 52), (19, 49), (37, 55)]) + [eclat("#8a4a1c", (46, 62), 0.4)]),
                 D(coeur=-2, moves=[(LEFT, move(-4, 0)), (RIGHT, move(4, 0))], hide=UPPER + FLAGS + DRUPE),
                 self.vide([eclat("#6e4b36", (17, 62)), eclat("#6e4b36", (27, 62), -0.3, 3), eclat("#6e4b36", (36, 62), 0.2)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14, 0.16]),
            clip("attack", attack, durations=[0.05, 0.07, 0.08, 0.1], events=[(1, "hit")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False),
        ]


emit(Baliveau, __name__)
