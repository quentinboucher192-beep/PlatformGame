"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): la Scarabelle (54x36, box 20x16), a jewel beetle whose
wing cases are green glass: a domed back of two glassy elytra (a pale gleam, a dark rim), a darker glass shield before them, a small
dark head with a bright eye, two short antennae, mandibles, six dark jointed legs, a fulgur heart where the shield meets the wing cases.
« Coup d'élytre »: it lifts one wing case and slaps it forward over its head (« hit »). « Roulade de bijou »: it tucks its legs and
head and becomes a ball of glass that rolls (the engine's shell: `telegraph_roulade`, then `roulade`, a loop). Drawn by the kit
om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T1 #1f1220 22,27 21,31 [patte : loin arrière]
T1 #1f1220 30,27 31,31 [patte : loin avant]
E #3b2033 16,20 32,29 [abdomen]
T1 #3b2033 20,26 17,29 15,31 [patte : arrière]
T1 #3b2033 26,27 26,31 [patte : milieu]
T1 #3b2033 33,26 35,29 37,31 [patte : avant]
T1 #3b2033 40,21 42,18 44,17 [antenne]
E #1f6d66 30,18 39,27 [bouclier]
T1 #3fa596 32,19 36,19 [bouclier : reflet]
P #3b2033 37,21 41,21 43,24 42,27 38,27 [tête]
T1 #86505c 38,22 40,22 [tête : reflet]
E #1a0d16 40,22 41,23 [oeil]
E #d6fffa 41,22 41,22 [oeil : reflet]
T1 #1f1220 42,26 44,27 [mandibule]
E #1f6d66 13,18 33,29 [élytre : ombre]
E #3fa596 13,17 32,27 [élytre : verre]
E #7fcdb9 16,17 28,22 [élytre : reflet]
T1 #d6fffa 18,18 23,17 [élytre : éclat]
T1 #123f3d 14,25 20,27 28,27 32,25 [élytre : bord]
T1 #1f6d66 18,22 24,23 29,22 [élytre : strie]
E #123634 28,19 31,22 [logement du coeur]
E #08f0e2 29,20 30,21 [coeur]
E #ffffff 29,20 29,20 [point blanc]
"""

BOULE = """
E #123f3d 17,17 33,31 [boule : ombre]
E #1f6d66 17,16 32,30 [boule : verre sombre]
E #3fa596 18,16 31,28 [boule : verre]
T1 #1f6d66 18,23 25,21 32,23 [boule : strie]
T1 #123f3d 25,16 25,30 [boule : jointure]
E #3b2033 27,25 30,28 [boule : tête]
E #7fcdb9 20,18 25,22 [boule : reflet]
T1 #d6fffa 21,18 23,18 [boule : éclat]
E #123634 20,23 23,26 [logement du coeur]
E #08f0e2 21,24 22,25 [coeur]
E #ffffff 21,24 21,24 [point blanc]
"""

PIVOT = (25, 32)
HINGE = (31, 19)              # where the wing cases are hinged
NECK = (37, 24)
BALL = (24.5, 23.5)
ELYTRA = ("élytre",)
HEAD = ("tête", "oeil", "mandibule", "antenne")
LEGS = ("patte",)
BODY = ("abdomen", "bouclier", "élytre") + HEAD + HEART
ROLLING = ("boule : strie", "boule : jointure", "boule : tête") + HEART
PALE = "#d6fffa"


class Scarabelle(Bete):
    ID = "scarabelle"
    REGION = "sables"
    W, H = 54, 36
    SHIFT = (2, 4)
    BOX = (17, 20, 37, 36)                 # x 17..37, y 20..36: pivot [27, 36] (the drawing moved by SHIFT)
    MARKS = lis(DESSIN)
    BALL_MARKS = lis(BOULE)
    COEUR = HEART

    def boule(self, i, coeur=0, dx=0, dy=0, add=()):
        """The ball of glass, turned by 45 degrees a frame (its seam, its tucked head and its heart go round; the gleam stays)."""
        return self.f(dx=dx, dy=dy, marks=self.BALL_MARKS, moves=[(ROLLING, turn(BALL, 45 * i))], coeur=coeur, add=add)

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY, move(0, -k))]  # noqa: E731
        lift = lambda deg: [(ELYTRA, turn(HINGE, deg))]  # noqa: E731
        nod = lambda deg: [(HEAD, turn(NECK, deg))]  # noqa: E731
        step = lambda a, b: [(("patte : arrière", "patte : avant", "patte : loin arrière"), where(lambda x, y: y > 29, move(a, 0))),  # noqa: E731
                             (("patte : milieu", "patte : loin avant"), where(lambda x, y: y > 29, move(b, 0)))]
        rise = lambda name: [(name, where(lambda x, y: y > 29, move(0, -1)))]  # noqa: E731
        idle = [F(), F(moves=up(1) + [(("antenne",), turn((40, 21), -8))]), F(moves=up(1), coeur=1), F(moves=lift(4)), F()]
        walk = [F(moves=step(-1, 1) + rise("patte : avant")), F(moves=up(1) + step(0, 0)), F(moves=step(1, -1) + rise("patte : milieu")),
                F(moves=up(1) + step(0, 0))]
        # the blow: the wing case lifts (the dark body shows under it), then it slaps forward over the head
        tele = [F(moves=lift(25) + nod(6), coeur=1), F(moves=lift(50) + nod(10), coeur=1), F(moves=lift(70) + nod(12), coeur=2),
                F(dx=-1, moves=lift(75) + nod(12), coeur=2)]
        trail = [Tm(1, PALE, [(36, 6), (43, 9), (47, 15)], "traînée")]
        attack = [F(dx=2, moves=lift(165) + nod(-6), coeur=2, add=trail), F(dx=2, moves=lift(120), coeur=1), F(dx=1, moves=lift(50)), F(moves=lift(10)), F()]
        # the roll: legs and head tucked in, the back rounds, then the ball
        tuck = lambda k: [(LEGS, toward((25, 24), 0.25 * k)), (HEAD, chain(turn(NECK, 20 * k), move(-k, 0)))]  # noqa: E731
        tr = [F(moves=tuck(1) + up(-1), coeur=1), F(moves=tuck(2) + up(-1), coeur=1, tilt=-6), F(moves=tuck(3) + up(-2), coeur=2, tilt=-12),
              self.boule(0, coeur=2, add=[nuage(14, 31, 3)])]
        roll = [self.boule(i, coeur=1 if i % 4 == 0 else 0, add=[nuage(14 - (i % 2), 31, 2 + i % 2)] + sable([(10 - i % 3, 29), (12, 30 - i % 2)]))
                for i in range(8)]
        hurt = [F(dx=-2, coeur="h", moves=lift(20), add=miettes(PALE, [(20, 13), (34, 14)])), F(dx=-1, moves=lift(8))]
        dull = {"élytre : verre": "#1f6d66", "élytre : reflet": "#3fa596", "élytre : éclat": "#7fcdb9", "bouclier": "#123f3d"}
        flip = lambda deg, dy=0: [(BODY + LEGS, chain(turn((25, 24), deg), move(0, dy)))]  # noqa: E731
        kicks = lambda k: [(LEGS, where(lambda x, y: y < 22, move(k, 0)))]  # noqa: E731
        cracks = [fente([(18, 20), (21, 23), (20, 26)], "#123f3d"), fente([(26, 19), (24, 22), (27, 25)], "#123f3d")]
        death = [F(dx=-2, coeur="h", cols=dull),
                 F(coeur=-1, cols=dull, moves=flip(-90, -1)),
                 F(coeur=-2, cols=dull, moves=flip(-180, 1) + kicks(2)),
                 F(coeur=-2, cols=dull, moves=flip(-180, 1) + kicks(-2)),
                 F(coeur=-2, cols=dull, moves=flip(-180, 1), keep={"*": 0.6}),
                 F(coeur=-2, cols=dull, moves=flip(-180, 1), keep={"*": 0.3}, add=[eclat("#3fa596", (17, 31)), eclat("#7fcdb9", (33, 31), 0.4)]),
                 self.vide([eclat("#3fa596", (20, 31)), eclat("#1f6d66", (30, 31), -0.3), Px(PALE, (25, 31), "éclat")])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.05, 0.06, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_roulade", tr, durations=[0.14, 0.14, 0.16, 0.16]),
            clip("roulade", roll, fps=20, loop=True, events=[(0, "footstep"), (4, "footstep")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Scarabelle, __name__)
