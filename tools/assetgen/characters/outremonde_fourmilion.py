"""Outremonde, les Sables creux (1er janvier, champion): Le Fourmilion (112x64, box 60x36), an antlion larva as big as a boat at the
bottom of its funnel: a squat, lumpy grey-brown body of ringed segments bristling with pale hairs, a small thorax, a flat head
with two huge curved, toothed mandibles thrust forward (their tips amber), six short legs, an amber heart on the hump of its back,
and round it the low rim of sand it sits in. It snaps its mandibles, digs its funnel (the sand swirls round it), throws sand with
its head and leaps out of its hole. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T2 #1f1220 52,56 48,60 46,63 [patte : arrière loin]
T2 #1f1220 62,57 62,61 60,63 [patte : milieu loin]
T2 #1f1220 70,56 76,60 78,63 [patte : avant loin]
E #3b2033 23,34 63,63 [abdomen : ventre]
E #5d4a5e 24,34 62,60 [abdomen : flanc]
E #9a8796 28,35 58,51 [abdomen : dos]
E #b8a5a8 33,37 49,43 [abdomen : lumière]
T1 #3b2033 35,36 33,48 35,59 [abdomen : anneau]
T1 #3b2033 45,34 44,48 45,60 [abdomen : anneau]
T1 #3b2033 55,37 55,48 56,58 [abdomen : anneau]
E #86505c 28,47 32,52 [abdomen : tache]
E #86505c 38,50 42,55 [abdomen : tache]
E #86505c 48,49 52,54 [abdomen : tache]
E #b8a5a8 28,40 31,42 [abdomen : bosse]
E #b8a5a8 38,37 41,39 [abdomen : bosse]
E #b8a5a8 50,38 53,40 [abdomen : bosse]
E #5d4a5e 56,40 74,60 [thorax : flanc]
E #9a8796 58,41 72,50 [thorax : dos]
T1 #b8a5a8 61,43 68,42 [thorax : lumière]
T1 #3b2033 65,41 64,50 66,59 [thorax : anneau]
T1 #d3c2c0 28,38 25,34 [poil]
T1 #d3c2c0 37,35 36,31 [poil]
T1 #d3c2c0 47,34 48,30 [poil]
T1 #d3c2c0 57,37 60,33 [poil]
T1 #d3c2c0 66,40 68,37 [poil]
T1 #d3c2c0 24,48 20,47 [poil]
T1 #d3c2c0 25,55 21,57 [poil]
T4 #7f3527 84,51 88,54 [mâchoire basse : base]
T3 #7f3527 84,51 91,56 98,57 103,56 [mâchoire basse : corne]
T1 #b3543a 87,53 91,55 98,56 [mâchoire basse : reflet]
T1 #f2b594 92,55 93,53 [mâchoire basse : dent]
T1 #f2b594 97,56 98,54 [mâchoire basse : dent]
T2 #e08a1e 102,56 105,55 107,52 [mâchoire basse : pointe]
T1 #f7b548 104,55 106,52 [mâchoire basse : lumière]
P #86505c 68,44 76,41 84,42 88,46 87,51 78,54 69,53 [tête : crâne]
P #b57a78 70,44 76,42 83,43 86,46 80,47 71,47 [tête : dos]
T1 #d3c2c0 73,43 81,43 [tête : reflet]
T1 #5e3347 71,51 85,49 [tête : mâchoire]
E #5e3347 77,40 81,44 [tête : oeil]
E #1a0d16 78,41 80,43 [tête : oeil noir]
T4 #7f3527 84,45 88,42 [mâchoire haute : base]
T3 #7f3527 84,45 91,40 98,39 103,40 [mâchoire haute : corne]
T1 #d98062 87,42 91,40 98,39 [mâchoire haute : reflet]
T1 #f2b594 92,41 93,43 [mâchoire haute : dent]
T1 #f2b594 97,40 98,42 [mâchoire haute : dent]
T2 #e08a1e 102,40 105,41 107,44 [mâchoire haute : pointe]
T1 #f7b548 104,41 106,44 [mâchoire haute : lumière]
T2 #3b2033 58,57 54,60 52,63 [patte : arrière]
T2 #3b2033 66,58 68,61 66,63 [patte : milieu]
T2 #3b2033 74,55 80,59 82,63 [patte : avant]
T1 #86505c 58,57 55,59 [patte : reflet]
T1 #86505c 74,55 78,57 [patte : reflet]
E #5a2208 40,37 48,44 [logement du coeur]
E #f7b548 41,38 47,43 [coeur]
E #fff0c0 42,39 43,40 [point blanc]
P #8a4a28 16,63 24,62 88,62 97,63 [rebord : pied]
P #c9783c 20,63 27,61 85,61 93,63 [rebord : sable]
T1 #eaa85e 30,61 82,61 [rebord : crête]
"""

PIVOT = (56, 64)
JAW_U, JAW_L = (84, 45), (84, 51)      # where the mandibles leave the head
NECK = (72, 50)
UPPER, LOWER = ("mâchoire haute",), ("mâchoire basse",)
JAWS = UPPER + LOWER
HEAD = ("tête",) + JAWS
BODY = ("abdomen", "thorax", "poil") + HEAD + HEART
LEGS = ("patte",)
RIM = ("rebord",)
DUST, SAND, PALE, GOLD, CLEAR = "#d98f4c", "#c9783c", "#eaa85e", "#f7b548", "#fff0c0"


class Fourmilion(Bete):
    ID = "fourmilion"
    REGION = "sables"
    W, H = 112, 64
    BOX = (26, 28, 86, 64)                 # x 26..86, y 28..64: pivot [56, 64]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        up = lambda k: [(BODY, move(0, -k))]  # noqa: E731
        jaws = lambda deg: [(UPPER, turn(JAW_U, -deg)), (LOWER, turn(JAW_L, deg))]  # noqa: E731
        nod = lambda deg: [(HEAD, turn(NECK, deg))]  # noqa: E731
        step = lambda a, b, c: [("patte : arrière", where(lambda x, y: y > 59, move(a, 0))),  # noqa: E731
                                ("patte : milieu", where(lambda x, y: y > 60, move(b, 0))),
                                ("patte : avant", where(lambda x, y: y > 58, move(c, 0)))]
        lift = lambda name, k: [(name, where(lambda x, y: y > 59, move(0, -k)))]  # noqa: E731
        idle = [F(), F(moves=up(1)), F(moves=jaws(5) + up(1), coeur=1), F(moves=jaws(8)), F(moves=jaws(3) + up(1)), F()]
        walk = [F(moves=jaws(2) + step(-2, 2, -2) + lift("patte : avant", 2), add=sable([(18 - i, 60), (22, 58 - i % 2)])) if i % 2 == 0 else
                F(moves=up(1) + step(2, -2, 2) + lift("patte : milieu", 2), add=sable([(20, 59)])) for i in range(6)]
        # The snap: it draws back, the mandibles wide, then throws its head and shuts them (their tips cross).
        back = lambda k: [(BODY, move(-k, 0))]  # noqa: E731
        tele = [F(moves=jaws(12)), F(moves=jaws(22) + back(1), coeur=1), F(moves=jaws(30) + back(1) + up(1), coeur=2),
                F(dx=-1, moves=jaws(32) + back(2) + up(1), coeur=2)]
        trail = [Tm(1, CLEAR, [(103, 36), (106, 48), (103, 60)], "traînée")]
        attack = [F(dx=1, moves=jaws(8), add=trail), F(dx=2, moves=jaws(-12), coeur=1), F(dx=2, moves=jaws(-10)), F(dx=1, moves=jaws(-4)), F()]
        # The funnel: it sinks into its sand, the rim widens and the sand turns round it.
        sink = lambda k: [(BODY + LEGS, move(0, k))]  # noqa: E731
        wide = lambda k: [(RIM, scale(PIVOT, k, 1.0 + (k - 1) * 0.8))]  # noqa: E731
        throw = lambda n: sable([(30 + 7 * i, 34 - (i * 5 + n * 3) % 9) for i in range(5)])  # noqa: E731
        te = [F(moves=sink(1) + nod(8)), F(moves=sink(2) + nod(12) + wide(1.08), coeur=1, add=throw(0)),
              F(moves=sink(4) + nod(14) + wide(1.16), coeur=2, add=throw(1)), F(dx=-1, moves=sink(5) + nod(14) + wide(1.2), coeur=2, add=throw(2))]

        def swirl(ph, front):
            out = []
            for k in range(7):
                a = ph + TAU * k / 7
                if (math.sin(a) > 0) != front:
                    continue
                pts = [(round(56 + 46 * math.cos(a + d)), round(57 + 6 * math.sin(a + d))) for d in (0.0, 0.18, 0.36)]
                out.append(Tm(2 if front else 1, PALE if front else DUST, pts, "tourbillon"))
            return out
        entonnoir = [F(moves=jaws(6 * (i % 2)) + sink(5) + wide(1.24) + nod(14 + (4 if i % 2 else -4)), coeur=1 if i == 0 else 0,
                       under=swirl(i * TAU / 28, False), add=swirl(i * TAU / 28, True) + throw(i)) for i in range(4)]
        # The throw: it scoops sand on its head, then flings it up and forward.
        heap = lambda deg: [Em(SAND, *[round(v) for v in turn(NECK, deg)((80, 39))], *[round(v) for v in turn(NECK, deg)((93, 43))], "motte")]  # noqa: E731
        tj = [F(moves=nod(12)), F(moves=nod(20) + sink(1), coeur=1, add=sable([(92, 58), (98, 60)])),
              F(moves=nod(24) + sink(1), coeur=2, add=heap(24)), F(dx=-1, moves=nod(26) + sink(2), coeur=2, add=heap(26))]
        clods = lambda pts: [m for x, y in pts for m in (Em(SAND, x - 2, y - 1, x + 2, y + 2, "motte"), Em(PALE, x - 1, y - 1, x, y - 1, "motte"))]  # noqa: E731
        jet = [F(moves=jaws(10) + nod(-22), coeur=1, add=clods([(88, 30), (96, 26)]) + sable([(84, 24), (92, 20)])),
               F(moves=jaws(6) + nod(-16), add=clods([(98, 20), (106, 18)]) + sable([(100, 14)])), F(moves=nod(-6)), F()]
        # The leap: it gathers itself, the mandibles open, then leaps out of its hole and comes down hard.
        crouch = [(LEGS, scale(PIVOT, 1.1, 0.6)), (BODY, move(0, 3))]
        tb = [F(moves=jaws(10) + crouch), F(moves=jaws(20) + crouch, coeur=1, add=[nuage(24, 62)]), F(moves=jaws(28) + crouch + back(1), coeur=2, add=[nuage(22, 62, 4)]),
              F(dx=-1, moves=jaws(30) + crouch + back(1), coeur=2, add=[nuage(20, 62, 5)])]
        air = lambda dy, deg: [(BODY + LEGS, chain(turn((56, 50), deg), move(0, -dy)))]  # noqa: E731
        dangle = [(LEGS, where(lambda x, y: y > 58, move(-2, 2)))]
        bond = [F(moves=jaws(22) + dangle + air(8, -5), coeur=1, add=[nuage(40, 62, 5), nuage(72, 62, 5)] + sable([(30, 58), (84, 57)])),
                F(moves=jaws(22) + dangle + air(16, -3), hide=RIM, add=[nuage(56, 62, 6)]),
                F(moves=jaws(20) + air(6, 6), hide=RIM),
                F(moves=jaws(-10) + crouch, coeur=1, hide=RIM, add=[nuage(24, 62, 6), nuage(90, 62, 6)] + sable([(18, 56), (26, 52), (88, 52), (96, 56)])),
                F(moves=jaws(-4), add=[nuage(20, 62, 4), nuage(94, 62, 4)]), F()]
        limp = [(HEAD, turn(NECK, 10)), (LEGS, scale(PIVOT, 1.05, 0.8))]
        recover = [F(dy=1, moves=limp, coeur=1), F(dy=2, moves=jaws(-4) + limp), F(dy=1, moves=limp)]
        rear = [(BODY + LEGS, turn((26, 62), -8))]
        ring = lambda r, col=GOLD: Tm(1, col, [(44 + r * math.cos(TAU * i / 16), 40 + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(), F(moves=jaws(16) + rear), F(moves=jaws(30) + rear, coeur=2, add=[ring(10)]), F(moves=jaws(34) + rear, coeur=2, add=[ring(16)]),
                F(moves=jaws(22) + rear, coeur=1, add=[ring(19, CLEAR)]), F()]
        dull = {"coeur": "#e08a1e"}
        hurt = [F(dx=-2, coeur="h", cols=dull, moves=jaws(14), add=sable([(30, 30), (52, 28), (90, 34)])), F(dx=-1, moves=jaws(6))]
        # Death: it rolls over on its back, the legs kicking in the air, goes dark and crumbles into its sand.
        dark = {"abdomen : dos": "#5d4a5e", "abdomen : lumière": "#9a8796", "thorax : dos": "#5d4a5e", "mâchoire haute : pointe": "#a34a0e",
                "mâchoire basse : pointe": "#a34a0e", "mâchoire haute : lumière": "#e08a1e", "mâchoire basse : lumière": "#e08a1e"}
        flip = lambda deg, dy=0: [(BODY + LEGS, chain(turn((56, 50), deg), move(0, dy)))]  # noqa: E731
        kicks = lambda k: [(LEGS, where(lambda x, y: y < 44, move(k, 0)))]  # noqa: E731
        death = [F(dx=-2, coeur="h", cols=dull, moves=jaws(20)), F(coeur=-1, cols=dark, moves=jaws(24) + flip(-40, -6)),
                 F(coeur=-1, cols=dark, moves=jaws(20) + flip(-120, -8)), F(coeur=-2, cols=dark, moves=jaws(10) + flip(-180, -7) + kicks(2)),
                 F(coeur=-2, cols=dark, moves=jaws(10) + flip(-180, -7) + kicks(-2)), F(coeur=-2, cols=dark, moves=jaws(10) + flip(-180, -6),
                                                                                 keep={BODY + LEGS: 0.6}),
                 F(coeur=-2, cols=dark, moves=jaws(10) + flip(-180, -5), keep={BODY + LEGS: 0.3}, add=sable([(36, 58), (50, 57), (66, 58), (80, 57)]))]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_entonnoir", te, durations=[0.14, 0.15, 0.16, 0.18]),
            clip("entonnoir", entonnoir, fps=12, loop=True, events=[(0, "fire")]),
            clip("telegraph_jet", tj, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("jet", jet, durations=[0.06, 0.08, 0.08, 0.1], events=[(0, "fire")]),
            clip("telegraph_bond", tb, durations=[0.14, 0.15, 0.16, 0.18]),
            clip("bond", bond, durations=[0.12, 0.2, 0.14, 0.08, 0.1, 0.1], events=[(3, "hit")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Fourmilion, __name__)
