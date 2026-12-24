"""Outremonde, les Racines suspendues (second wave « à rôle »): the Ombelle (52x46, box 10x22), a flower without a stem that floats
just above the ground: a small pink flame on top, five straight rays opening to the ground, a pearl at the end of each. Born of a
source (the Couvain d'ombre), the engine darkens it and makes it translucent: it is drawn LIGHT, #96704c at the darkest. Its marks are
those of its fiche (atelier_outremonde/racines_roles/fiches/ombelle.md), drawn as they are by the kit om_kit_racines2."""
import math

from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T1 #96704c 24,16 3,33 [rayon 1]
T1 #96704c 24,16 13,38 [rayon 2]
T1 #c49a6c 24,16 24,39 [rayon 3]
T1 #96704c 24,16 35,38 [rayon 4]
T1 #96704c 24,16 44,33 [rayon 5]
E #ffe0f2 1,31 6,36 [ombellule 1]
E #ffe0f2 10,36 15,41 [ombellule 2]
E #ffe0f2 21,37 26,42 [ombellule 3]
E #ffe0f2 32,36 37,41 [ombellule 4]
E #ffe0f2 41,31 46,36 [ombellule 5]
T2 #6fd58a 12,21 18,18 24,21 30,18 36,21 [voile tendu entre les rayons]
P #6fd58a 20,18 19,11 24,8 29,11 28,18 [collerette]
E #ff7cc0 20,9 28,17 [coeur]
E #eafff4 22,10 26,14 [blanc du coeur]
P #b9f5a8 21,10 19,3 23,6 24,1 26,6 29,3 27,10 [crête : trois bractées]
"""

HUB = (24.0, 16.0)
ENDS = {1: (3, 33), 2: (13, 38), 3: (24, 39), 4: (35, 38), 5: (44, 33)}
RAYS = tuple("rayon %d" % i for i in ENDS)
PEARLS = tuple("ombellule %d" % i for i in ENDS)
VEIL, CREST = "voile tendu entre les rayons", "crête"


def ray(i, dx=0.0, dy=0.0):
    """The ray i's end and its pearl moved, its root held at the hub."""
    return [("rayon %d" % i, where(lambda x, y: y > 20, move(dx, dy))), ("ombellule %d" % i, move(dx, dy))]


def spread(k, raise_=(), up=3.0, trail=0.0):
    """The outer rays opened by `k` pixels (the inner two by half), those of `raise_` lifted by `up`, all trailed back by `trail`."""
    out = []
    for i, side in ((1, -1), (2, -0.5), (3, 0), (4, 0.5), (5, 1)):
        out += ray(i, side * k - trail, -up if i in raise_ else 0)
    out.append((VEIL, where(lambda x, y: abs(x - 24) > 8, lambda q: (q[0] + (k * 0.4 if q[0] > 24 else -k * 0.4) - trail * 0.3, q[1]))))
    return out


class Ombelle(Bete):
    ID = "ombelle"
    W, H = 58, 46                      # the fiche's 48x44 widened: its rays open by 2 px and trail by 5 px when it moves
    BOX = (24, 22, 34, 44)             # the fiche's box (x 19..29, y 20..42) moved with the drawing: pivot [29, 44]
    SHIFT = (5, 2)
    MARKS = lis(DESSIN)
    COEUR = (None, "coeur", "blanc du coeur")

    def rangees(self):
        F = self.f
        lean_right = (CREST, turn((24, 10), 10))
        idle = [F(), F(moves=spread(1)), F(moves=spread(2), coeur=1), F(moves=spread(2) + [lean_right], coeur=1), F(moves=spread(1)), F(moves=spread(0.5))]
        lying = (CREST, chain(turn((22, 10), -55), move(0, 1)))   # its base held on the collar
        fwd = dict(tilt=3, center=(24, 40))
        move_ = [F(moves=spread(0, trail=3), **fwd), F(moves=spread(0, (1, 4), trail=3), **fwd), F(moves=spread(0, (2, 5), trail=4.5), **fwd),
                 F(moves=spread(0, (3,), trail=4), coeur=1, **fwd), F(moves=spread(0, (1, 4), trail=3) + [lying], **fwd),
                 F(moves=spread(0, (2, 5), trail=4), **fwd)]
        flat = sum((ray(i, dx, dy) for i, dx, dy in ((1, -3, -5), (2, -1, -10), (3, 0, -11), (4, 1, -10), (5, 3, -5))), [])
        flat.append((VEIL, move(0, -1)))
        closed = sum((ray(i, dx, 0) for i, dx in ((1, 5), (2, 3), (4, -3), (5, -5))), [])
        hurt = [F(moves=flat), F(moves=closed, coeur="h")]
        def loose(up, out=2.0):
            """The pearls come off their rays: `out` pixels further along each ray, then `up` pixels up; the rays shrink."""
            moves = [(RAYS, where(lambda x, y: y > 20, toward(HUB, 0.18)))]
            for i, (x, y) in ENDS.items():
                d = math.hypot(x - HUB[0], y - HUB[1])
                moves.append(("ombellule %d" % i, move(out * (x - HUB[0]) / d, out * (y - HUB[1]) / d - up)))
            return moves
        halves = []
        for i, (x, y) in ENDS.items():                      # each ray broken in two: its root still on the hub, its outer half fallen
            col = "#c49a6c" if i == 3 else "#96704c"
            a = (HUB[0] + 0.42 * (x - HUB[0]), HUB[1] + 0.42 * (y - HUB[1]))
            b = (HUB[0] + 0.55 * (x - HUB[0]), HUB[1] + 0.55 * (y - HUB[1]) + 3)
            c = (HUB[0] + 0.85 * (x - HUB[0]), HUB[1] + 0.85 * (y - HUB[1]) + 3)
            halves += [Tm(1, col, [HUB, a], "rayon brisé"), Tm(1, col, [b, c], "rayon brisé")]
        small = [Em("#ffe0f2", round(x) - 1, round(y) - 9, round(x) + 1, round(y) - 7, "perle") for x, y in ENDS.values()]
        death = [F(coeur=2),
                 F(coeur=-1, moves=loose(1)),
                 F(coeur=-1, moves=loose(4)),
                 F(coeur=-2, hide=RAYS, moves=[(PEARLS, move(0, -6))], under=halves),
                 F(coeur=-2, hide=RAYS + PEARLS, under=halves, add=small),
                 F(coeur=-2, hide=RAYS + PEARLS + (VEIL, CREST), moves=[("*", move(0, 10))]),   # the collar alone sinks
                 self.vide([Pm("#ffe0f2", [(x, y), (x + 2, y - 2), (x + 3, y), (x + 1, y + 1)], "pétale") for x, y in ((12, 30), (23, 36), (34, 31))]),
                 self.vide([Pm("#ff7cc0", [(23, 40), (25, 38), (26, 40), (24, 41)], "pétale")])]
        return [
            clip("idle", idle, fps=6),
            clip("move", move_, fps=12),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False),
        ]


emit(Ombelle, __name__)
