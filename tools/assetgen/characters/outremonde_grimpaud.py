"""Outremonde, les Racines suspendues (2.236, les montures): the Grimpaud (54x44, box 36x18), a big toad of bark that climbs the
hanging roots: a wide low body with warts, a saddle of moss, heavy thighs, toes with mint suckers, a frill on its head that rises
before it strikes, a mint heart on its flank, a pink tongue that lashes. Wild, it crawls and spits sap; tamed (« mount », climber),
Nova rides it up the walls. Its clips are those of a climbing mount of the campaign (drake_grimpeur): idle, walk, run, jump, fall,
climb (the toad upright, its belly against the wall in front of it), telegraph, attack, hurt, death. Drawn by the kit
om_kit_racines2; x4: --scale 4 --out DIR."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
E #4a3228 10,31 20,40 [cuisse loin]
T2 #4a3228 39,37 41,42 [patte avant loin]
E #6e4b36 9,26 41,38 [corps]
E #96704c 14,33 38,38 [ventre]
P #2f9a5c 14,29 20,26 30,26 36,29 29,31 19,31 [mousse : selle]
T1 #6fd58a 20,27 29,27 [mousse : reflet]
E #c49a6c 16,32 17,33 [verrue 1]
E #c49a6c 24,33 25,34 [verrue 2]
E #c49a6c 12,35 13,36 [verrue 3]
P #4a3228 34,28 32,24 37,26 [crête : collerette]
E #96704c 32,26 47,37 [tête]
T1 #2b1d1a 38,33 47,32 [bouche]
E #c49a6c 36,23 41,28 [bosse de l'oeil]
E #2b1d1a 39,24 39,25 [oeil]
E #6e4b36 6,29 19,39 [cuisse]
T2 #6e4b36 13,41 23,42 [pied]
E #7cf0a8 22,41 24,42 [ventouse arrière]
T2 #6e4b36 35,36 37,42 [patte avant]
E #7cf0a8 36,42 38,42 [ventouse avant]
E #1f6b45 25,31 29,35 [logement du coeur]
E #7cf0a8 26,32 28,34 [coeur]
E #eafff4 26,32 26,32 [point blanc]
"""

HEAD = ("crête : collerette", "tête", "bouche", "bosse de l'oeil", "oeil")
NECK = (34.0, 33.0)
BACK = ("cuisse", "pied", "ventouse arrière")
BACK_FAR = ("cuisse loin",)
FRONT = ("patte avant", "ventouse avant")
FRONT_FAR = ("patte avant loin",)
HIP, HIP_FAR, SHOULDER, SHOULDER_FAR = (14, 34), (15, 36), (35, 36), (39, 37)


def legs(back, front):
    """Its legs swung (degrees, positive clockwise): the near ones by these, the far ones the other way."""
    return [(BACK, turn(HIP, back)), (BACK_FAR, turn(HIP_FAR, -back)), (FRONT, turn(SHOULDER, front)), (FRONT_FAR, turn(SHOULDER_FAR, -front))]


def stretch(k):
    """A leap: the thighs and the feet thrown back (k 0 .. 1)."""
    return [(BACK, chain(turn(HIP, 30 * k), move(-3 * k, 1 * k))), (BACK_FAR, turn(HIP_FAR, 24 * k)), (FRONT + FRONT_FAR, turn(SHOULDER, -35 * k))]


def tongue(n):
    """Its tongue lashed out `n` pixels from its mouth (a mark laid on top)."""
    return [Tm(2, "#ff7cc0", [(46, 33), (46 + n, 33)], "langue"), Em("#ffe0f2", 45 + n, 32, 47 + n, 34, "bout de langue")]


class Grimpaud(Bete):
    ID = "grimpaud"
    W, H = 54, 44
    BOX = (8, 26, 44, 44)                # x 8..44, y 26..44: pivot [26, 44]
    CENTER = (26, 36)
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")
    CRETE = {"crête : collerette": [(34, 28), (31, 20), (38, 24)]}

    def rangees(self):
        F = self.f
        # On a wall: upright, its head up, its belly against the wall in front of it (the box's right edge): turned a quarter
        # anticlockwise round (26, 26), its tail at the ground line.
        wall = dict(tilt=-90, center=(26, 26))
        idle = [F(), F(dy=1, moves=[(HEAD, move(0, 1))]), F(coeur=1), F(moves=[("bosse de l'oeil", move(0, -1)), ("oeil", move(0, -1))]),
                F(), F(dy=1)]
        walk = [F(moves=legs(a, -a), dy=d) for a, d in ((12, 0), (6, 0), (0, 1), (-12, 0), (-6, 0), (0, 1))]
        run = [F(moves=stretch(k), dy=d, tilt=t) for k, d, t in ((0.0, 0, 0), (0.6, -2, -8), (1.0, -4, -10), (0.6, -3, 4), (0.2, -1, 8), (0.0, 0, 0))]
        jump = [F(moves=stretch(0.8), tilt=-14), F(moves=stretch(1.0), tilt=-10, dy=-1)]
        fall = [F(moves=legs(-20, -30), tilt=10), F(moves=legs(-24, -34), tilt=12, dy=1)]
        climb = [F(moves=legs(a, -a), dx=0, dy=d, **wall) for a, d in ((20, 0), (10, -1), (0, -1), (-20, 0), (-10, -1), (0, -1))]
        tele = [F(moves=[(HEAD, turn(NECK, -6))], crete=0.5, coeur=1), F(moves=[(HEAD, turn(NECK, -10))], crete=1, coeur=1, dx=-1),
                F(moves=[(HEAD, turn(NECK, -12))], crete=1, coeur=2, dx=-1), F(moves=[(HEAD, turn(NECK, -12))], crete=1, coeur=2, dx=-2)]
        attack = [F(crete=1, coeur=2, dx=1, add=tongue(3)), F(crete=1, coeur=1, dx=1, add=tongue(6)), F(crete=0.5, coeur=1, add=tongue(2)), F()]
        hurt = [F(moves=[(HEAD, turn(NECK, -14))], dx=-2, coeur="h", dy=-1), F(dx=-1)]
        dead = {("corps", "cuisse"): "#4a3228", "tête": "#6e4b36", "mousse : selle": "#1f6b45"}
        death = [F(coeur=1, moves=[(HEAD, turn(NECK, -10))], add=[fente([(18, 30), (21, 34), (19, 38)])]),
                 F(coeur=-1, moves=legs(30, 30) + [(HEAD, turn(NECK, 10))], dy=1),
                 F(coeur=-1, moves=legs(40, 40) + [(HEAD, turn(NECK, 18))], dy=2, cols=dead),
                 F(coeur=-2, moves=legs(46, 46) + [(HEAD, turn(NECK, 22))], dy=3, cols=dead, keep={("mousse : selle", "mousse : reflet"): 0.5}),
                 self.vide([eclat("#6e4b36", (14, 43)), eclat("#2f9a5c", (24, 43), 0.3), eclat("#c49a6c", (34, 43), -0.2)]),
                 self.vide([eclat("#6e4b36", (20, 43), -0.3), eclat("#2f9a5c", (30, 43))])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (3, "footstep")]),
            clip("run", run, fps=14, events=[(0, "footstep")]),
            clip("jump", jump, fps=8, loop=False),
            clip("fall", fall, fps=6, loop=True),
            clip("climb", climb, fps=10),
            clip("telegraph", tele, durations=[0.08, 0.1, 0.12, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.14]),
            clip("death", death, fps=9, loop=False),
        ]


emit(Grimpaud, __name__)
