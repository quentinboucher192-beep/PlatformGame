"""Outremonde, les Racines suspendues (2.232, the lords of the place): Le Lucane (128x72, box 56x40), a stag beetle bigger than a cart,
armoured in walnut: a long domed back of two walnut-brown wing cases, a thorax and a low head, two great red-brown antlers forward,
three jointed legs, an amber heart set where the wing cases meet. It charges head down, takes off heavily to fall on Nova, and its
humming pushes her away. Drawn by the kit om_kit_racines2."""
from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
T2 #2b1d1a 48,62 42,66 39,72 [patte : arrière]
T2 #2b1d1a 64,64 64,68 60,72 [patte : milieu]
T2 #2b1d1a 80,62 86,66 88,72 [patte : avant]
E #4a3228 36,40 76,68 [élytre : dos]
P #6e4b36 38,52 40,46 46,42 56,40 66,41 74,46 75,52 [élytre : noyer]
P #96704c 42,46 48,43 58,42 64,43 58,45 48,46 [élytre : reflet]
T1 #2b1d1a 38,54 74,52 [élytre : jointure]
T1 #6e4b36 42,60 70,60 [élytre : bord]
E #4a3228 70,42 88,62 [corselet : plaque]
T1 #6e4b36 74,46 84,46 [corselet : reflet]
E #4a3228 82,46 96,60 [tête : crâne]
Px #96704c 88,49 [tête : reflet]
T1 #2b1d1a 92,47 95,40 99,37 [antenne : tige]
E #2b1d1a 98,35 101,38 [antenne : massue]
T3 #8a4a1c 94,51 101,45 108,40 113,42 [mandibule : haute]
T2 #8a4a1c 104,43 104,36 [mandibule : haute dent]
T1 #e08a2c 96,50 102,45 108,41 [mandibule : haute reflet]
T3 #8a4a1c 94,57 103,58 110,54 114,56 [mandibule : basse]
T2 #8a4a1c 106,57 108,62 [mandibule : basse dent]
T1 #e08a2c 96,56 103,57 [mandibule : basse reflet]
E #8a4a1c 54,47 64,57 [logement du coeur]
E #ffc24a 56,49 62,55 [coeur]
E #fff2b0 57,50 58,51 [point blanc]
"""

PIVOT = (64, 72)
MID = (59, 52)            # the heart
HINGE = (72, 44)          # where the wing cases open
JAW = (95, 54)            # where the antlers leave the head
HEART = ("logement du coeur", "coeur", "point blanc")
CASES = ("élytre",) + HEART
JAWS = ("mandibule",)
UPPER = ("mandibule : haute", "mandibule : haute dent", "mandibule : haute reflet")
LOWER = ("mandibule : basse", "mandibule : basse dent", "mandibule : basse reflet")
BODY = CASES + ("corselet", "tête", "antenne") + JAWS
LEGS = ("patte",)
DUST, GOLD, CLEAR, PALE = "#c49a6c", "#ffc24a", "#fff2b0", "#e9e2c4"


def ailes(k, buzz=0):
    """The membranous wings unfolded from under the cases, `k` of their span (0..1); `buzz` shifts their tips (the hum)."""
    tip = lambda x, y: (HINGE[0] + (x - HINGE[0]) * k, HINGE[1] + (y - HINGE[1]) * k + buzz)  # noqa: E731
    return [Pm(PALE, [HINGE, tip(40, 18), tip(26, 30), (60, 46)], "aile"), Tm(1, "#cfe8c0", [HINGE, tip(34, 22)], "aile"),
            Pm(PALE, [HINGE, tip(56, 10), tip(46, 26), (66, 44)], "aile")]


def vent(x0, n=3, col=PALE):
    return [Tm(1, col, [(x0, 42 + 8 * i), (x0 + 10, 42 + 8 * i)], "vent") for i in range(n)]


def poussiere(x, y=71, r=3):
    return Em(DUST, x - r, y - r // 2 - 1, x + r, y, "poussière")


class Lucane(Bete):
    ID = "lucane"
    W, H = 128, 72
    BOX = (36, 32, 92, 72)                 # x 36..92, y 32..72: pivot [64, 72]
    MARKS = lis(DESSIN)
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY, move(0, -k))]  # noqa: E731
        jaws = lambda deg: [(UPPER, turn(JAW, -deg)), (LOWER, turn(JAW, deg))]  # noqa: E731
        step = lambda a, b, c: [("patte : arrière", where(lambda x, y: y > 64, move(a, 0))),  # noqa: E731
                                ("patte : milieu", where(lambda x, y: y > 66, move(b, 0))), ("patte : avant", where(lambda x, y: y > 64, move(c, 0)))]
        lift = lambda name, k: [(name, where(lambda x, y: y > 64, move(0, -k)))]  # noqa: E731
        idle = [F(), F(moves=up(1)), F(moves=up(1) + jaws(4), coeur=1), F(moves=jaws(6)), F(moves=up(1) + jaws(2)), F()]
        walk = [F(moves=step(-2, 2, -2) + lift("patte : avant", 2)), F(moves=up(1) + step(-1, 1, -1)), F(moves=step(2, -2, 2) + lift("patte : milieu", 2)),
                F(moves=up(1) + step(1, -1, 1) + lift("patte : arrière", 2)), F(moves=step(-2, 2, -2)), F(moves=up(1))]
        tele = [F(moves=jaws(10)), F(moves=jaws(20) + up(1), coeur=1), F(moves=jaws(28) + up(2), coeur=2), F(dx=-1, moves=jaws(30) + up(2), coeur=2)]
        snap = [Tm(1, CLEAR, [(112, 34), (118, 46), (114, 60)], "traînée")]
        attack = [F(dx=2, moves=jaws(-6), add=snap), F(dx=3, moves=jaws(-10), coeur=1), F(dx=2, moves=jaws(-4)), F(dx=1), F()]
        low = [(BODY, turn((80, 70), 6))]
        tr = [F(moves=low), F(moves=low + step(-3, 0, 0), coeur=1, add=[poussiere(36)]), F(moves=low + step(-4, -2, 0), coeur=2, add=[poussiere(34, r=4)]),
              F(dx=-1, moves=low + step(-4, -2, 0), coeur=2, add=[poussiere(32, r=5)])]
        ruee = [F(moves=low + step(*s), coeur=1 if i % 2 else 0, add=[poussiere(30 - 2 * i, r=4)] + vent(18, 2, DUST))
                for i, s in enumerate(((-3, 3, -3), (0, 0, 0), (3, -3, 3), (0, 0, 0)))]
        open_ = lambda deg: [(CASES, turn(HINGE, -deg))]  # noqa: E731
        squat = [(LEGS, scale(PIVOT, 1.1, 0.6))]
        te = [F(moves=squat + open_(10), add=ailes(0.4)), F(dy=2, moves=squat + open_(22), coeur=1, add=ailes(0.7)),
              F(dy=3, moves=squat + open_(30), coeur=2, add=ailes(1.0)), F(dy=3, moves=squat + open_(30), coeur=2, add=ailes(1.0, -2))]
        dangle = [(LEGS, where(lambda x, y: y > 64, move(0, 3)))]
        envol = [F(dy=-4, moves=open_(30) + dangle, add=ailes(1.0, -2 * (i % 2)), coeur=1 if i < 2 else 0) for i in range(4)] + \
                [F(moves=open_(10), add=[poussiere(44, r=5), poussiere(84, r=5)]), F()]
        tv = [F(moves=open_(14), add=ailes(0.5)), F(moves=open_(26), coeur=1, add=ailes(0.9, -1)), F(moves=open_(30), coeur=2, add=ailes(1.0, 1)),
              F(moves=open_(30), coeur=2, add=ailes(1.0, -2))]
        vromb = [F(moves=open_(30), coeur=1 if i == 0 else 0, add=ailes(1.0, 2 if i % 2 else -2) + vent(100 + 4 * i)) for i in range(4)]
        limp = [(JAWS, turn(JAW, 8)), (LEGS, scale(PIVOT, 1.05, 0.8))]
        recover = [F(dy=1, moves=limp, coeur=1), F(dy=2, moves=limp), F(dy=1, moves=limp)]
        rear = [(BODY, turn((44, 70), -10))]
        ring = lambda r, col=GOLD: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 16), MID[1] + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(), F(moves=rear + jaws(16)), F(moves=rear + jaws(28), coeur=2, add=[ring(10)]), F(moves=rear + jaws(30), coeur=2, add=[ring(16)] + ailes(0.6)),
                F(moves=rear + jaws(20), coeur=1, add=[ring(18, CLEAR)]), F()]
        dull = {"coeur": "#e08a2c"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=miettes(DUST, [(40, 40), (90, 44)])), F(dx=-1)]
        black = {"élytre : noyer": "#4a3228", "élytre : reflet": "#6e4b36", "mandibule": "#4a3228"}
        flip = lambda deg, dy=0: [(BODY + LEGS, chain(turn((64, 56), deg), move(0, dy)))]  # noqa: E731
        kick = lambda k: [(LEGS, where(lambda x, y: y < 50, move(k, 0)))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=black, moves=flip(-40, -4)),
                 F(coeur=-1, cols=black, moves=flip(-120, -2)), F(coeur=-2, cols=black, moves=flip(-180, 2) + kick(2)),
                 F(coeur=-2, cols=black, moves=flip(-180, 2) + kick(-2)), F(coeur=-2, cols=black, moves=flip(-180, 2)),
                 F(coeur=-2, cols=black, moves=flip(-180, 2), keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_ruee", tr, durations=[0.18, 0.2, 0.2, 0.22]),
            clip("ruee", ruee, fps=14, loop=True),
            clip("telegraph_envol", te, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("envol", envol, durations=[0.12, 0.12, 0.12, 0.12, 0.1, 0.1]),
            clip("telegraph_vrombissement", tv, durations=[0.18, 0.2, 0.22, 0.22]),
            clip("vrombissement", vromb, fps=14, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Lucane, __name__)
