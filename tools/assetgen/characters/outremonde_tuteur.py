"""Outremonde, les Racines suspendues (second wave « à rôle »): the Tuteur (70x62, box 20x46), a bean-pole tripod tied at the top, a
low crossbar, a drop of green light hanging under the binding: the stake of the Volubiles, which nothing hurts while it stands. Its marks
are those of its fiche (atelier_outremonde/racines_roles/fiches/tuteur.md), drawn as they are by the kit om_kit_racines2."""
import math

from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T3 #4a3228 20,58 20,2 [perche du fond]
T4 #6e4b36 5,58 20,18 27,3 [perche gauche]
T4 #96704c 35,58 20,18 13,3 [perche droite]
T1 #c49a6c 34,55 21,21 [arête claire]
T2 #2b1d1a 9,50 31,50 [traverse basse]
P #c49a6c 14,15 26,14 27,20 14,21 [ligature de corde]
T1 #96704c 14,17 27,16 [tour de lien]
T1 #96704c 14,20 27,18 [tour de lien]
T1 #7cf0a8 20,21 20,29 [fil du coeur]
E #1f6b45 14,28 26,41 [bulbe du coeur]
E #2fb98a 15,29 25,40 [coeur]
E #7cf0a8 17,31 23,38 [coeur clair]
E #eafff4 18,32 20,35 [point blanc]
P #2f9a5c 18,16 9,13 3,17 10,18 17,20 [crête : foliole gauche au lien]
P #6fd58a 22,16 31,12 38,15 30,18 23,19 [crête : foliole droite au lien]
"""

POLES = ("perche du fond", "perche gauche", "perche droite", "arête claire", "traverse basse")
TIE = ("ligature de corde", "tour de lien")
THREAD = "fil du coeur"
DROP = ("bulbe du coeur", "coeur", "coeur clair", "point blanc")
LEAVES = ("crête : foliole gauche au lien", "crête : foliole droite au lien")
GROUND = 58
ROPE, WOOD = "#c49a6c", "#96704c"


def hang(dy=0.0, dx=0.0):
    """The drop lower by `dy` (it hangs) or swung by `dx`, its thread following from the binding."""
    return [(DROP, move(dx, dy)), (THREAD, where(lambda x, y: y > 25, move(dx, dy)))]


def perche(col, w, foot, ang, length, label):
    """A pole from its foot at `ang` degrees from the vertical (positive: its top to the right), `length` pixels long."""
    a = math.radians(ang)
    return Tm(w, col, [foot, (foot[0] + length * math.sin(a), foot[1] - length * math.cos(a))], label)


def poles(back, left, right, cross=None):
    """The three poles (each (foot, angle)), and the crossbar between two points if it still holds."""
    out = [perche("#4a3228", 3, back[0], back[1], 54, "perche du fond"),
           perche("#6e4b36", 4, left[0], left[1], 56, "perche gauche"),
           perche(WOOD, 4, right[0], right[1], 56, "perche droite")]
    if cross:
        out.append(Tm(2, "#2b1d1a", list(cross), "traverse basse"))
    return out


def brins(pts):
    """The three strands of the snapped binding, each from its point, 4 pixels long and slanting."""
    return [Tm(1, ROPE, [(x, y), (x + 4, y - 2 * s)], "brin de corde") for (x, y), s in zip(pts, (1, -1, 1))]


def feuilles(y, col="#143d2c"):
    """The two leaves of the binding fallen on the ground, faded."""
    return [Pm(col, [(4, y), (9, y - 3), (13, y)], "foliole fanée"), Pm(col, [(28, y), (33, y - 3), (38, y)], "foliole fanée")]


class Tuteur(Bete):
    ID = "tuteur"
    W, H = 70, 62                      # the fiche's 40x60 widened: its three poles lie on the ground when it dies, 60 pixels long
    BOX = (25, 14, 45, 60)             # the fiche's box (x 10..30, y 12..58) moved with the drawing: pivot [35, 60]
    SHIFT = (15, 2)
    MARKS = lis(DESSIN)
    COEUR = ("bulbe du coeur", "coeur clair", "point blanc")   # its dark ring (« coeur », #2fb98a) stays: n2 covers it

    def rangees(self):
        F = self.f
        lv = lambda d: [(LEAVES, move(0, d))]  # noqa: E731
        idle = [F(), F(moves=hang(1)), F(moves=hang(2), coeur=1), F(moves=hang(2) + lv(1), coeur=1), F(moves=hang(1), coeur=1),
                F(), F(moves=lv(-1)), F()]
        hurt = [F(tilt=3, center=(20, GROUND), moves=hang(0, -4)), F(moves=hang(0, 2), coeur=1)]
        # death: the binding snaps, the drop falls and goes out, the poles open, fall to 45 degrees and lie crossed on the ground
        stand = dict(hide=TIE + (THREAD,))
        out = {"coeur": "#1f6b45"}   # its dark ring goes out with it
        out2 = {("coeur", "bulbe du coeur"): "#143d2c"}   # one dark bulb at last
        fly = brins([(10, 13), (20, 10), (29, 15)])
        droop = [(LEAVES[0], chain(turn((17, 18), -40), move(-1, 3))), (LEAVES[1], chain(turn((23, 17), 40), move(1, 3)))]
        on_ground = brins([(2, 57), (24, 57), (40, 57)])
        death = [F(add=fly, moves=droop, **stand),
                 F(cols=out, coeur=-1, add=brins([(8, 30), (21, 28), (31, 32)]), moves=hang(6) + [(LEAVES[0], chain(turn((17, 18), -70), move(-2, 26))), (LEAVES[1], chain(turn((23, 17), 70), move(2, 26)))], **stand),
                 F(cols=out, coeur=-1, hide=POLES + TIE + (THREAD,) + LEAVES, moves=hang(12),
                   under=poles(((20, 58), 0), ((5, 58), 2), ((35, 58), -21.8), ((9, 50), (31, 50))), add=on_ground + feuilles(57)),
                 F(cols=out2, coeur=-2, hide=POLES + TIE + (THREAD,) + LEAVES, moves=hang(16),
                   under=poles(((20, 58), 0), ((5, 58), 2), ((35, 58), -2)), add=on_ground + feuilles(57)),
                 F(cols=out2, coeur=-2, hide=POLES + TIE + (THREAD,) + LEAVES, moves=hang(16),
                   under=poles(((20, 58), 20), ((-2, 58), 45), ((42, 58), -45)), add=on_ground + feuilles(57)),
                 self.vide([perche("#4a3228", 3, (-4, 57), 87, 52, "perche du fond"), perche("#6e4b36", 4, (-7, 57), 85, 55, "perche gauche"),
                            perche(WOOD, 4, (47, 57), -86, 55, "perche droite"), Em("#143d2c", 14, 50, 25, 57, "coeur éteint")]
                           + on_ground + feuilles(57)),
                 self.vide([perche("#6e4b36", 4, (-7, 57), 85, 55, "perche gauche"), perche(WOOD, 4, (47, 57), -86, 55, "perche droite")]
                           + on_ground),
                 self.vide([perche("#4a3228", 3, (-4, 57), 87, 52, "perche du fond")])]
        return [
            clip("idle", idle, fps=6),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=10),
        ]


emit(Tuteur, __name__)
