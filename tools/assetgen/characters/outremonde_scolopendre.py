"""Outremonde, les Sables creux (1er janvier, champion): La Scolopendre de verre (120x48, box 64x28), a giant centipede of molten
glass: a long chain of ten glass rings, each shaded in three tones of sea-green glass with a white glint, a pair of thin legs under
every ring (the near one light, the far one dark), a flat head with two long antennae and two hooked poison claws (forcipules), a
tail of two long cerci, and a heart of fulgurite set on the middle of its back. It bites, rushes on its hundred legs, rears to throw
burning shards and lashes the room with its tail. Drawn by the kit om_kit_sables (its marks are made in code: ten rings alike)."""
from om_kit_sables import *  # noqa: F401,F403

DARK, DEEP, MID, LIGHT, GLINT = VERRE[3], VERRE[4], VERRE[2], VERRE[1], VERRE[0]   # 1f6d66 123f3d 3fa596 7fcdb9 d6fffa
GROUND = 47
N = 10
XS = [27 + 6 * i for i in range(N)]                   # the rings' centres, tail (0) to neck (9)
TOPS = [36, 34, 32, 31, 30, 30, 30, 31, 31, 32]       # their tops (the belly line is y 41)
HEART_RING = 5


def _ring(i):
    x, top = XS[i], TOPS[i]
    lab = "anneau %d" % i
    return [Em(DEEP, x - 4, top, x + 3, 41, lab + " : joint"),
            Em(DARK, x - 3, top, x + 4, 41, lab + " : verre"),
            Em(MID, x - 2, top, x + 3, top + 6, lab + " : clair"),
            Em(LIGHT, x - 1, top + 1, x + 2, top + 3, lab + " : reflet"),
            Px(GLINT, (x, top + 1), lab + " : éclat"),
            Tm(1, DEEP, [(x - 2, 40), (x + 3, 40)], lab + " : ventre")]


def _legs(i):
    x = XS[i]
    lab = "patte %d" % i
    return [Tm(1, DEEP, [(x - 1, 40), (x - 3, 44), (x - 4, GROUND)], lab + " : loin"),
            Tm(1, MID, [(x + 1, 40), (x + 2, 44), (x + 2, GROUND)], lab + " : près")]


def _marks():
    m = [Tm(1, MID, [(24, 35), (17, 31), (11, 30)], "cerque : haut"), Px(GLINT, (12, 30), "cerque : haut pointe"),
         Tm(1, DARK, [(24, 38), (17, 39), (11, 42)], "cerque : bas")]
    for i in range(N):
        m += _legs(i)
    for i in range(N):
        m += _ring(i)
    x, top = XS[HEART_RING], TOPS[HEART_RING]
    m += [Tm(1, DARK, [(94, 38), (96, 43), (97, GROUND)], "patte tête : loin"),
          Tm(1, LIGHT, [(99, 29), (103, 25), (108, 23)], "antenne : haute"),
          Tm(1, MID, [(98, 30), (101, 27), (105, 27)], "antenne : basse"),
          Pm(DEEP, [(84, 39), (86, 32), (92, 30), (98, 31), (101, 35), (99, 39), (90, 41)], "tête : joint"),
          Pm(DARK, [(86, 39), (88, 32), (93, 31), (98, 32), (100, 35), (98, 39), (90, 40)], "tête : verre"),
          Pm(MID, [(88, 34), (92, 32), (97, 33), (98, 35), (92, 35)], "tête : clair"),
          Tm(1, GLINT, [(91, 33), (94, 33)], "tête : reflet"),
          Px("#08f0e2", (97, 34), "tête : oeil"),
          Tm(2, MID, [(96, 38), (101, 40), (104, 38), (104, 36)], "forcipule : haute"),
          Px(GLINT, (104, 36), "forcipule : haute pointe"),
          Tm(2, DARK, [(94, 40), (99, 43), (102, 42)], "forcipule : basse"),
          Em("#123634", x - 3, top, x + 3, top + 5, "logement du coeur"),
          Em("#08f0e2", x - 2, top + 1, x + 2, top + 4, "coeur"),
          Px("#ffffff", (x - 1, top + 1), "point blanc")]
    return m


PIVOT = (60, 48)
NECK = (86, 36)                 # where the head meets the first ring
JAW = (97, 39)                  # where the claws leave the head
RINGS = tuple("anneau %d" % i for i in range(N))
LEGS = tuple("patte %d" % i for i in range(N)) + ("patte tête",)
HEAD = ("tête", "antenne", "forcipule", "patte tête")
CLAWS = ("forcipule",)
UPPER = ("forcipule : haute", "forcipule : haute pointe")
LOWER = ("forcipule : basse",)
TAIL = ("cerque",)
HEART_M = HEART
BODY = RINGS + HEAD + TAIL + HEART_M
PALE, SPARK = GLINT, "#08f0e2"


def ring_sel(i):
    """Ring i and what rides on it (its legs; the heart on its ring)."""
    s = ("anneau %d" % i, "patte %d" % i)
    return s + (HEART_M if i == HEART_RING else ())


def front(k0):
    """Rings k0..9, the head, and the heart if it rides there."""
    s = HEAD
    for i in range(k0, N):
        s += ring_sel(i)
    return s


def back(k1):
    """The tail and rings 0..k1."""
    s = TAIL
    for i in range(0, k1 + 1):
        s += ring_sel(i)
    return s


def vague(phase, amp=2.0, lift=2):
    """The legs' wave: each pair of feet swings by a sine that runs from the head to the tail; the pairs at the top of the swing are
    lifted `lift` pixels."""
    out = []
    for i in range(N):
        s = math.sin(phase - 0.9 * i)
        dx = round(amp * s)
        dy = -lift if s > 0.5 else 0
        out.append(("patte %d" % i, where(lambda x, y: y > 43, move(dx, dy))))
    s = math.sin(phase - 0.9 * N)
    out.append(("patte tête", where(lambda x, y: y > 43, move(round(amp * s), -lift if s > 0.5 else 0))))
    return out


def houle(phase, amp=1.0):
    """A ripple of one pixel up and down the rings (the body undulates)."""
    out = []
    for i in range(N):
        dy = round(amp * math.sin(phase - 0.8 * i))
        if dy:
            out.append((("anneau %d" % i,) + (HEART_M if i == HEART_RING else ()), move(0, dy)))
    return out


def eclats(pts, col=PALE):
    """Shards of glass in flight: little slivers 3 pixels long, pointing along their way."""
    out = []
    for (x, y), a in pts:
        ux, uy = math.cos(math.radians(a)), math.sin(math.radians(a))
        out.append(Pm(col, [(x - 2 * ux, y - 2 * uy), (x + 0.6 * uy, y - 0.6 * ux), (x + 2 * ux, y + 2 * uy)], "éclat volant"))
    return out


class Scolopendre(Bete):
    ID = "scolopendre"
    REGION = "sables"
    W, H = 120, 48
    BOX = (28, 20, 92, 48)                 # x 28..92, y 20..48: pivot [60, 48]
    MARKS = _marks()
    COEUR = HEART

    def rangees(self):
        F = self.f
        claws = lambda deg: [(UPPER, turn(JAW, -deg)), (LOWER, turn(JAW, deg))]  # noqa: E731
        nod = lambda deg: [(HEAD, turn(NECK, deg))]  # noqa: E731
        idle = [F(moves=houle(TAU * i / 6) + claws(4 * (i % 3))) for i in range(6)]
        idle[2] = F(moves=houle(TAU * 2 / 6) + claws(8), coeur=1)
        walk = [F(moves=vague(TAU * i / 6) + houle(TAU * i / 6)) for i in range(6)]
        # The bite: the head rears back, the claws open wide, then it strikes forward and shuts them.
        raise_ = lambda deg: [(front(8), turn((80, 41), -deg))]  # noqa: E731
        tele = [F(moves=claws(12) + raise_(6)), F(moves=claws(22) + raise_(12), coeur=1), F(moves=claws(30) + raise_(16), coeur=2),
                F(dx=-1, moves=claws(32) + raise_(16), coeur=2)]
        snap = [Tm(1, PALE, [(106, 30), (111, 36), (109, 43)], "traînée")]
        lunge = lambda k: [(front(7), move(k, 0)), (("anneau 6",), move(k // 2, 0))]  # noqa: E731
        attack = [F(moves=claws(-6) + lunge(4) + nod(6), coeur=1, add=snap), F(moves=claws(-8) + lunge(5) + nod(8), coeur=1),
                  F(moves=lunge(3) + nod(4)), F(moves=lunge(1)), F()]
        # The rush: it flattens, its legs gather, then the hundred legs run in a blur.
        flat = [(BODY, move(0, 1)), (LEGS, scale((0, GROUND), 1, 0.75))]
        tr = [F(moves=flat + vague(0, 1, 0)), F(moves=claws(10) + flat + vague(1, 2, 0), coeur=1, add=[nuage(24, 46)]),
              F(moves=claws(16) + flat + vague(2, 3, 0), coeur=2, add=[nuage(22, 46, 4)]),
              F(dx=-1, moves=claws(16) + flat + vague(2.5, 3, 0), coeur=2, add=[nuage(20, 46, 4)])]
        streak = lambda i: [Tm(1, LIGHT, [(6 + 2 * i, 28), (16 + 2 * i, 28)], "vent"), Tm(1, LIGHT, [(4 + 2 * i, 36), (12 + 2 * i, 36)], "vent")]  # noqa: E731
        ruee = [F(moves=claws(14) + flat + vague(TAU * i / 4 + 0.4, 3, 1) + nod(4), coeur=1 if i % 2 else 0,
                  add=[nuage(18 - 2 * i, 46, 4)] + sable([(10 + 3 * i, 44), (16, 45 - i % 2)]) + streak(i)) for i in range(4)]
        # The shards: it rears its front half high, its rings glow, then it spits a fan of burning shards.
        rear = lambda deg: [(front(5), turn((56, 41), -deg))]  # noqa: E731
        glow = lambda n: [Px(PALE, (XS[i] + 1, TOPS[i] + 2), "lueur") for i in range(n)]  # noqa: E731
        hot = {tuple("anneau %d : reflet" % i for i in range(5, N)): PALE}
        te = [F(moves=rear(10)), F(moves=claws(12) + rear(20), coeur=1), F(moves=claws(24) + rear(22), coeur=2, cols=hot, add=glow(5)),
              F(dx=-1, moves=claws(28) + rear(24), coeur=2, cols=hot, add=glow(5))]
        fan = lambda r: eclats([((102 + r, 16 - r // 4), -24), ((104 + r, 22), -10), ((104 + r, 29 + r // 4), 6)])  # noqa: E731
        ecl = [F(moves=claws(-4) + rear(24), coeur=2, cols=hot, add=fan(0) + [nuage(100, 24, 2, LIGHT)]),
               F(moves=rear(20), coeur=1, add=fan(6)), F(moves=rear(12), add=fan(11)), F(moves=rear(6))]
        # The lash: the tail curls up over the back, then it cracks forward and throws a blade of glass.
        def curl(deg):
            """The tail raised ring by ring over the back (scorpion-like): each joint of rings 0..4 bends by deg / 5, the farthest first."""
            out = [(TAIL, turn((XS[0] - 3, TOPS[0] + 1), deg / 5))]
            for j in range(0, 4):
                out.append((back(j), turn((XS[j + 1] - 3, TOPS[j + 1]), deg / 5)))
            return out
        tf = [F(moves=curl(36)), F(moves=claws(8) + curl(70), coeur=1), F(moves=claws(14) + curl(100), coeur=2),
              F(dx=1, moves=claws(14) + curl(104), coeur=2)]
        whip = [Tm(2, LIGHT, [(40, 8), (28, 10), (18, 18), (13, 28)], "traînée"), Tm(1, PALE, [(40, 10), (29, 12), (20, 19), (15, 28)], "traînée")]
        fouet = [F(moves=curl(10), coeur=2, add=whip + eclats([((64, 12), 0), ((60, 18), 10)])), F(moves=curl(-15), coeur=1, add=eclats([((74, 12), 0), ((70, 18), 10)])),
                 F(moves=curl(-25)), F(moves=curl(-10)), F()]
        # Weary: low on its legs, the claws hanging.
        limp = [(BODY, move(0, 2)), (LEGS, scale((0, GROUND), 1, 0.6)), (HEAD, turn(NECK, 8))]
        recover = [F(moves=claws(-4) + limp, coeur=1), F(moves=claws(-6) + limp), F(moves=claws(-4) + limp + houle(1))]
        ring = lambda r, col=SPARK: Tm(1, col, [(XS[HEART_RING] + r * math.cos(TAU * i / 16), TOPS[HEART_RING] + 2 + r * 0.7 * math.sin(TAU * i / 16))  # noqa: E731
                                                for i in range(17)], "anneau de foudre")
        roar = [F(), F(moves=claws(20) + rear(12)), F(moves=claws(34) + rear(22), coeur=2, add=[ring(8)]),
                F(moves=claws(36) + rear(22) + vague(1, 2, 1), coeur=2, add=[ring(13)]), F(moves=claws(20) + rear(14), coeur=1, add=[ring(16, PALE)]), F()]
        dull = {"coeur": "#0a9c96"}
        hurt = [F(dx=-2, coeur="h", cols=dull, add=eclats([((40, 24), -60), ((70, 22), -100), ((88, 24), -40)])), F(dx=-1, moves=houle(2))]
        # Death: it cracks, the heart goes out, it falls slack and breaks ring by ring into shards of glass.
        cracks = [fente([(XS[i] - 1, TOPS[i] + 1), (XS[i] + 1, TOPS[i] + 5), (XS[i], 40)], col=DEEP) for i in (2, 4, 7, 9)]
        grey = {tuple("anneau %d : reflet" % i for i in range(N)): MID, "tête : oeil": DEEP, "antenne : haute": MID}
        slack = [(LEGS, scale((0, GROUND), 1, 0.4)), (BODY, move(0, 2))]
        scatter = lambda k: [(ring_sel(i) if i != HEART_RING else ("anneau %d" % i, "patte %d" % i) + HEART_M,  # noqa: E731
                              chain(scale((XS[i], 41), 1 - 0.22 * min(k, 1), 1 - 0.1 * min(k, 1)), turn((XS[i], 38), (25 if i % 2 else -30) * k),
                                    move((i - 4.5) * 1.6 * k, (i % 2) * k)))
                             for i in range(N)] + [(HEAD, chain(turn(NECK, 20 * k), move(5 * k, 1 * k))), (TAIL, move(-6 * k, 2 * k))]
        lying = lambda k: slack + scatter(k)  # noqa: E731
        chips = [eclat(LIGHT, (30, GROUND)), eclat(MID, (52, GROUND), -0.3), eclat(PALE, (70, GROUND), 0.2), eclat(DARK, (88, GROUND))]
        death = [F(dx=-2, coeur="h", cols=dull, add=cracks),
                 F(coeur=-1, cols=grey, moves=slack, add=cracks),
                 F(coeur=-1, cols=grey, moves=lying(0.5), add=cracks),
                 F(coeur=-2, cols=grey, hide=("antenne",), moves=lying(1.0), add=chips[:2]),
                 F(coeur=-2, cols=grey, hide=("antenne",), moves=lying(1.2), keep={RINGS: 0.6}, add=chips),
                 F(coeur=-2, cols=grey, hide=("antenne",), moves=lying(1.3), keep={"*": 0.4}, add=chips),
                 self.vide(chips + [eclat(MID, (40, GROUND), 0.3), eclat(LIGHT, (62, GROUND), -0.2)])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=12, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.04, 0.05, 0.06, 0.06, 0.06], events=[(0, "hit")]),
            clip("telegraph_ruee", tr, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("ruee", ruee, fps=16, loop=True),
            clip("telegraph_eclats", te, durations=[0.12, 0.14, 0.14, 0.14]),
            clip("eclats", ecl, durations=[0.06, 0.06, 0.06, 0.08], events=[(0, "fire")]),
            clip("telegraph_fouet", tf, durations=[0.14, 0.16, 0.16, 0.16]),
            clip("fouet", fouet, durations=[0.06, 0.08, 0.08, 0.08, 0.1], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Scolopendre, __name__)
