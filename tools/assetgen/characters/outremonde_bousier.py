"""Outremonde, les Sables creux (1er janvier, champion 1): Le Bousier d'ocre (112x64, box 52x44), a scarab of red ochre that rolls
a ball of banded sandstone bigger than itself: a domed back of two wing cases, a broad toothed head with one curved horn, six
jointed legs, an amber heart set where the wing cases meet. The ball stands before it (toward Nova): it throws it, rolls with it,
takes it back. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T2 #1f1220 22,52 16,58 12,63 [patte : arrière]
T2 #1f1220 34,55 32,60 30,63 [patte : milieu]
T2 #3b2033 44,54 48,59 46,63 [patte : avant]
E #c9783c 58,28 96,63 [boule]
E #d98f4c 62,31 90,52 [boule : reflet]
E #eaa85e 68,34 80,42 [boule : lumière]
T1 #8a4a28 60,40 70,38 84,39 95,43 [boule : strate haute]
T1 #8a4a28 59,50 72,49 86,51 96,54 [boule : strate basse]
T1 #a34a0e 62,58 76,59 90,58 [boule : strate du pied]
E #3b2033 12,26 52,58 [élytre : dos]
P #86505c 15,40 18,32 26,28 38,27 48,31 50,38 44,36 32,33 22,35 [élytre : ocre]
P #b57a78 22,32 30,29 40,29 46,32 36,32 28,33 [élytre : reflet]
T1 #1f1220 14,43 50,42 [élytre : jointure]
T1 #5e3347 18,52 46,51 [élytre : bord]
E #3b2033 44,30 62,50 [corselet : plaque]
T1 #86505c 48,34 58,34 [corselet : reflet]
P #3b2033 56,34 66,33 70,38 68,46 58,48 [tête : crâne]
T1 #86505c 58,36 66,36 [tête : reflet]
T1 #1f1220 66,44 70,46 [tête : dent]
T3 #5e3347 62,35 64,28 66,22 70,19 [corne : tige]
T1 #b57a78 63,31 65,25 68,21 [corne : reflet]
E #5a2208 26,36 38,46 [logement du coeur]
E #f7b548 28,38 36,44 [coeur]
E #fff0c0 29,39 30,40 [point blanc]
"""

PIVOT = (56, 64)
BALL = (77, 45)                # the ball's centre
HINGE = (44, 30)               # where the wing cases open
NECK = (60, 40)                # where the head meets the thorax
BALLS = ("boule",)
STRATA = ("boule : strate haute", "boule : strate basse", "boule : strate du pied", "boule : lumière")
BODY = ("élytre", "corselet", "tête", "corne") + HEART
HEAD = ("tête", "corne")
LEGS = ("patte",)
DUST, PALE = "#d98f4c", "#f3e7da"


class Bousier(Bete):
    ID = "bousier"
    REGION = "sables"
    W, H = 112, 64
    BOX = (30, 20, 82, 64)                 # x 30..82, y 20..64: pivot [56, 64]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY, move(0, -k))]  # noqa: E731
        roll = lambda deg: [(STRATA, turn(BALL, deg))]  # noqa: E731
        nod = lambda deg: [(HEAD, turn(NECK, deg))]  # noqa: E731
        step = lambda a, b, c: [("patte : arrière", where(lambda x, y: y > 56, move(a, 0))),  # noqa: E731
                                ("patte : milieu", where(lambda x, y: y > 58, move(b, 0))),
                                ("patte : avant", where(lambda x, y: y > 57, move(c, 0)))]
        lift = lambda name, k: [(name, where(lambda x, y: y > 56, move(0, -k)))]  # noqa: E731
        idle = [F(), F(moves=up(1)), F(moves=up(1) + nod(-4), coeur=1), F(moves=nod(-6)), F(moves=up(1) + nod(-2)), F()]
        walk = [F(moves=step(-2, 2, -2) + lift("patte : avant", 2) + roll(30 * i)) if i % 2 == 0 else
                F(moves=up(1) + step(2, -2, 2) + lift("patte : milieu", 2) + roll(30 * i)) for i in range(6)]
        # The horn: it lowers its head, then tosses it up (a blow that lifts).
        tele = [F(moves=nod(8)), F(moves=nod(14) + up(1), coeur=1), F(moves=nod(20) + up(1), coeur=2), F(dx=-1, moves=nod(22) + up(1), coeur=2)]
        trail = [Tm(1, PALE, [(70, 14), (76, 20), (78, 30)], "traînée")]
        attack = [F(dx=2, moves=nod(-18), add=trail), F(dx=3, moves=nod(-24), coeur=1), F(dx=2, moves=nod(-12)), F(dx=1), F()]
        # The ball: it curls up behind it, pushes, and the whole rolls (the shell of the engine).
        crouch = [(LEGS, scale(PIVOT, 1.1, 0.7)), (BODY, move(0, 2))]
        tb = [F(moves=crouch + roll(-20), add=[nuage(20, 62)]), F(moves=crouch + roll(-40), coeur=1, add=[nuage(18, 62, 4)]),
              F(moves=crouch + roll(-60), coeur=2, add=[nuage(16, 62, 5)]), F(dx=-1, moves=crouch + roll(-70), coeur=2, add=[nuage(14, 62, 5)])]
        boule = [F(moves=crouch + roll(45 * i) + [(BODY + LEGS, turn((60, 58), 8 * (i % 2)))], coeur=1 if i % 2 else 0,
                   add=[nuage(12 - 2 * i, 62, 4)] + sable([(8, 58 - i), (14, 60), (20, 57 + i)])) for i in range(4)]
        # The pellets: it kicks sand off the ball with its hind legs.
        kick = lambda k: [("patte : arrière", where(lambda x, y: y > 50, move(-k, -k)))]  # noqa: E731
        tj = [F(moves=up(1) + kick(1)), F(moves=up(2) + kick(2), coeur=1), F(moves=up(2) + kick(3), coeur=2), F(dx=-1, moves=up(2) + kick(3), coeur=2)]
        jet = [F(moves=kick(-2) + roll(20), coeur=1, add=sable([(90, 26), (96, 24), (100, 30)])), F(moves=roll(40), add=sable([(98, 20), (104, 24)])),
               F(moves=roll(50)), F()]
        limp = [(HEAD, turn(NECK, 10)), (LEGS, scale(PIVOT, 1.05, 0.8))]
        recover = [F(dy=1, moves=limp, coeur=1), F(dy=2, moves=limp), F(dy=1, moves=limp)]
        rear = [(BODY + LEGS, turn((20, 62), -8))]
        ring = lambda r, col="#f7b548": Tm(1, col, [(31 + r * math.cos(TAU * i / 16), 41 + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(), F(moves=rear + nod(-10)), F(moves=rear + nod(-20), coeur=2, add=[ring(10)]), F(moves=rear + nod(-22), coeur=2, add=[ring(16)]),
                F(moves=rear + nod(-12), coeur=1, add=[ring(18, "#fff0c0")]), F()]
        dull = {"coeur": "#e08a1e"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=sable([(30, 24), (50, 26), (84, 26)])), F(dx=-1)]
        black = {"élytre : ocre": "#3b2033", "élytre : reflet": "#5e3347", "corne": "#3b2033", "boule : reflet": "#c9783c"}
        flip = lambda deg, dy=0: [(BODY + LEGS, chain(turn((40, 46), deg), move(0, dy)))]  # noqa: E731
        kicks = lambda k: [(LEGS, where(lambda x, y: y < 40, move(k, 0)))]  # noqa: E731
        crumble = lambda k: {("boule", "boule : reflet", "boule : lumière") + STRATA: k}  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull), F(coeur=-1, cols=black, moves=flip(-40, -4)),
                 F(coeur=-1, cols=black, moves=flip(-120, -4), keep=crumble(0.8)), F(coeur=-2, cols=black, moves=flip(-180, -3) + kicks(2), keep=crumble(0.6)),
                 F(coeur=-2, cols=black, moves=flip(-180, -3) + kicks(-2), keep=crumble(0.4)), F(coeur=-2, cols=black, moves=flip(-180, -3), keep=crumble(0.2)),
                 F(coeur=-2, cols=black, moves=flip(-180, -3), hide=BALLS, keep={"*": 0.5}, add=sable([(70, 62), (78, 63), (86, 62)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_boule", tb, durations=[0.16, 0.18, 0.2, 0.22]),
            clip("boule", boule, fps=14, loop=True),
            clip("telegraph_jet", tj, durations=[0.14, 0.16, 0.18, 0.18]),
            clip("jet", jet, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Bousier, __name__)
