"""Outremonde, les Sables creux (1er janvier, champion): Le Charognard des dunes (112x72, box 60x40), a great vulture of bleached bone
and dry ochre feathers hovering over the dunes: two wings spread, each a leading edge of white bone with a band of pale coverts, then
brown secondaries and five dark ochre primaries splayed like fingers (the far wing behind, in darker tones); a body of sandstone
feathers, a fan tail, a ruff of salt-white down round a bare clay-pink neck, a skull of bleached bone with a hooked beak, two legs
with black talons hanging, and an amber heart on its breast. It rakes with its talons, folds its wings and dives, and raises the
desert with one great beat. Drawn by the kit om_kit_sables (its wings are made in code: two alike)."""
from om_kit_sables import *  # noqa: F401,F403

BONE, BONE_L, BONE_D, BONE_DD, BONE_X = SEL[1], SEL[0], SEL[3], SEL[4], SEL[2]   # d3c2c0 f3e7da 9a8796 5d4a5e b8a5a8
SKIN, SKIN_L, SKIN_D = ARGILE[1], ARGILE[0], ARGILE[2]                          # d98062 f2b594 b3543a
FEATH = GRES                                                                     # eaa85e d98f4c c9783c 8a4a28 4a2418
CLAW = CHITINE[4]

NEAR_S = (50, 44)          # the near wing's shoulder
FAR_S = (60, 41)           # the far wing's shoulder (the far wing spreads up and forward, behind the head)
NEAR_T = (17, 19)          # its tip at rest (the wings raised back)
FAR_T = (92, 15)


def _wing(S, T, tones, lab, width=12.0):
    """One wing from the shoulder S to the tip T: `tones` (bone, coverts, secondaries, primaries, tips)."""
    bone, cov, sec, prim, tip = tones
    L = math.hypot(T[0] - S[0], T[1] - S[1])
    ux, uy = (T[0] - S[0]) / L, (T[1] - S[1]) / L
    nx, ny = -uy, ux                          # the trailing side (down and back for a wing raised back)
    if ny < 0:
        nx, ny = -nx, -ny
    at = lambda t, w=0.0: (S[0] + ux * L * t + nx * w, S[1] + uy * L * t + ny * w)  # noqa: E731
    m = []
    # the secondaries: a row of long feathers along the arm, their ends ragged
    trail = [at(0.02, width * 0.9), at(0.14, width * 1.05), at(0.26, width * 1.0), at(0.38, width * 1.1), at(0.5, width * 0.95), at(0.6, width * 0.8)]
    m.append(Pm(sec, [at(0, 0), at(0.62, 0)] + trail[::-1], lab + " : rémiges"))
    for k in (0.2, 0.42):
        m.append(Tm(1, tip, [at(k, width * 0.45), at(k + 0.03, width * 0.95)], lab + " : rémige"))
    # the primaries: five fingers splayed from the wrist to the tip
    for j in range(5):
        a = j / 4.0                           # 0 toward the tip, 1 toward the trailing side
        base = at(0.56 + 0.04 * (1 - a), width * 0.3 * a)
        end = at(1.08 - 0.18 * a, width * (0.1 + 1.05 * a))
        mid = ((base[0] + end[0]) / 2, (base[1] + end[1]) / 2)
        m.append(Tm(2, prim, [base, mid, end], lab + " : primaire"))
        m.append(Tm(1, tip, [((mid[0] + end[0] * 2) / 3, (mid[1] + end[1] * 2) / 3), end], lab + " : primaire"))
    # the coverts: a pale band along the leading edge
    m.append(Pm(cov, [at(0, 0), at(0.6, 0), at(0.58, width * 0.28), at(0.3, width * 0.4), at(0.04, width * 0.45)], lab + " : couvertures"))
    m.append(Tm(1, sec, [at(0.06, width * 0.42), at(0.3, width * 0.38), at(0.55, width * 0.25)], lab + " : couvertures ombre"))
    # the bone: the leading edge
    m.append(Tm(2, bone, [at(0, 0), at(0.32, -1), at(0.6, 0)], lab + " : os"))
    return m


NEAR_TONES = (BONE, FEATH[0], FEATH[2], FEATH[3], FEATH[4])
FAR_TONES = (BONE_D, FEATH[2], FEATH[3], FEATH[4], CHITINE[3])

DESSIN = """
T2 #5d4a5e 60,58 63,64 62,67 [patte : loin]
T1 #1f1220 62,67 60,70 [serre : loin]
T1 #1f1220 62,67 65,70 [serre : loin avant]
P #8a4a28 38,50 22,48 18,53 22,58 28,62 40,58 [queue]
T1 #4a2418 36,52 24,52 [queue : plume]
T1 #4a2418 36,55 22,56 [queue : plume basse]
T1 #c9783c 34,50 24,50 [queue : reflet]
E #4a2418 33,43 68,61 [corps : ombre]
E #8a4a28 35,43 67,58 [corps : plumes]
E #c9783c 40,44 64,52 [corps : clair]
E #d98f4c 45,45 58,48 [corps : reflet]
T1 #4a2418 44,56 60,57 [corps : ventre]
T2 #9a8796 53,58 55,64 54,67 [patte : près]
T1 #1f1220 54,67 51,70 [serre : près]
T1 #1f1220 54,67 56,71 [serre : près avant]
T1 #1f1220 54,67 58,69 [serre : près avant haute]
P #9a8796 58,36 66,34 72,38 72,46 66,49 58,46 [collerette : ombre]
P #d3c2c0 59,37 66,35 71,39 70,45 65,47 59,44 [collerette]
T1 #f3e7da 61,38 66,37 69,40 [collerette : reflet]
T1 #9a8796 62,43 67,44 [collerette : plume]
T3 #b3543a 68,40 72,34 75,30 [cou]
T1 #f2b594 69,38 72,33 [cou : reflet]
E #b8a5a8 72,23 83,31 [crâne]
E #d3c2c0 73,23 82,29 [crâne : os]
E #f3e7da 75,23 79,25 [crâne : reflet]
T1 #9a8796 76,26 80,26 [crâne : arcade]
E #1a0d16 79,27 79,27 [crâne : oeil]
P #d98062 73,28 77,29 76,32 72,31 [crâne : peau]
P #9a8796 81,29 87,30 86,32 81,31 [bec : bas]
P #b8a5a8 80,24 86,25 89,27 90,30 88,32 87,29 81,29 [bec : haut]
T1 #f3e7da 81,25 86,26 [bec : reflet]
P #5d4a5e 88,27 90,29 89,32 88,32 [bec : crochet]
E #5a2208 59,48 66,55 [logement du coeur]
E #f7b548 60,49 65,54 [coeur]
E #fff0c0 61,50 61,50 [point blanc]
"""


def _marks():
    rest = lis(DESSIN)
    i = next(k for k, m in enumerate(rest) if m.label == "patte : près")    # the far wing behind all, the near wing over the body
    return _wing(FAR_S, FAR_T, FAR_TONES, "aile loin", 13.0) + rest[:i] + _wing(NEAR_S, NEAR_T, NEAR_TONES, "aile près", 15.0) + rest[i:]


PIVOT = (56, 72)
BODYC = (54, 50)
NECKB = (68, 40)             # the foot of the neck
BEAK = (81, 29)              # where the beak opens
HIP = (56, 58)
NEAR = ("aile près",)
FAR = ("aile loin",)
WINGS = NEAR + FAR
HEADS = ("cou", "crâne", "bec")
BEAKLOW = ("bec : bas",)
LEGS = ("patte", "serre")
BODY = ("queue", "corps", "collerette") + HEADS + LEGS + HEART
PALE, DUST, GOLD = BONE_L, FEATH[1], "#f7b548"


def bat(deg, far=None):
    """The two wings turned round their shoulders: positive up (over the back), negative down."""
    far = -deg * 0.85 if far is None else -far
    return [(NEAR, turn(NEAR_S, deg)), (FAR, turn(FAR_S, far))]


def fold(k):
    """The wings folded against the body by k (0 spread, 1 tucked): shortened toward the shoulder and laid back along the flank."""
    return [(NEAR, chain(toward(NEAR_S, 0.45 * k), turn(NEAR_S, -26 * k))), (FAR, chain(toward(FAR_S, 0.7 * k), turn(FAR_S, -70 * k)))]


def plume(c, ang, col=FEATH[2]):
    """A loose feather, 6 pixels long, along `ang` degrees."""
    a = math.radians(ang)
    ux, uy = math.cos(a), math.sin(a)
    x, y = c
    return [Pm(col, [(x - 3 * ux, y - 3 * uy), (x - uy, y + ux), (x + 3 * ux, y + 3 * uy), (x + 0.6 * uy, y - 0.6 * ux)], "plume"),
            Tm(1, BONE_L, [(x - 3 * ux, y - 3 * uy), (x + 2 * ux, y + 2 * uy)], "plume : rachis")]


class Charognard(Bete):
    ID = "charognard"
    REGION = "sables"
    W, H = 112, 72
    BOX = (26, 32, 86, 72)                 # x 26..86, y 32..72: pivot [56, 72]
    MARKS = _marks()
    COEUR = HEART

    def rangees(self):
        F = self.f
        beak = lambda deg: [(BEAKLOW, turn(BEAK, deg))]  # noqa: E731
        nod = lambda deg: [(HEADS, turn(NECKB, deg))]  # noqa: E731
        claws = lambda deg: [(LEGS, turn(HIP, deg))]  # noqa: E731
        # Hovering: one full beat in six frames, the body rising on the downstroke.
        beats = [(18, 0), (6, 0), (-22, -1), (-46, -2), (-24, -1), (2, 0)]
        idle = [F(dy=dy, moves=bat(a) + claws(-dy * 3), coeur=1 if i == 3 else 0) for i, (a, dy) in enumerate(beats)]
        move_ = [F(dy=dy, tilt=8, center=BODYC, moves=bat(a) + claws(-20)) for a, dy in beats]
        # The talons: it rears back, brings its legs forward with the talons open, then rakes.
        tele = [F(tilt=-6, center=BODYC, moves=bat(12) + claws(-30)), F(tilt=-10, center=BODYC, moves=bat(14, 2) + claws(-50) + beak(14), coeur=1),
                F(tilt=-12, center=BODYC, moves=bat(16, 2) + claws(-70) + beak(20), coeur=2),
                F(tilt=-12, center=BODYC, dx=-1, moves=bat(16, 2) + claws(-72) + beak(20), coeur=2)]
        rake = [Tm(1, PALE, [(74, 46), (82, 56), (80, 68)], "traînée"), Tm(1, PALE, [(70, 50), (76, 60), (72, 70)], "traînée")]
        attack = [F(dx=3, tilt=10, center=BODYC, moves=bat(-34) + claws(-100) + beak(10), coeur=1, add=rake),
                  F(dx=4, tilt=8, center=BODYC, moves=bat(-50) + claws(-60), coeur=1), F(dx=2, tilt=4, center=BODYC, moves=bat(-24) + claws(-20)),
                  F(dx=1, moves=bat(0)), F()]
        # The dive: it folds its wings, points its beak down, and drops like a stone.
        tp = [F(moves=fold(0.3) + nod(10)), F(tilt=12, center=BODYC, moves=fold(0.6) + nod(16), coeur=1),
              F(tilt=22, center=BODYC, moves=fold(0.9) + nod(20) + claws(20), coeur=2),
              F(tilt=24, center=BODYC, dy=-1, moves=fold(1.0) + nod(20) + claws(24), coeur=2)]
        lines = lambda i: [Tm(1, PALE, [(22 + 2 * i, 14 + 2 * i), (32 + 2 * i, 24 + 2 * i)], "vent"),  # noqa: E731
                           Tm(1, PALE, [(30 + i, 8 + i), (38 + i, 16 + i)], "vent"), Tm(1, DUST, [(16 + i, 26), (24 + i, 34)], "vent")]
        pique = [F(tilt=40, center=BODYC, moves=fold(1.0) + nod(14) + claws(30), coeur=1 if i % 2 else 2, add=lines(i % 2)) for i in range(4)]
        # The gust: wings raised high and wide, then one great downstroke that lifts the sand.
        wide = lambda k: [(WINGS, scale(BODYC, 1 + 0.08 * k))]  # noqa: E731
        tr = [F(moves=bat(16) + claws(-10)), F(dy=3, moves=bat(22) + wide(1) + claws(-14), coeur=1), F(dy=4, moves=bat(24) + wide(1) + claws(-18), coeur=2),
              F(dy=4, dx=-1, moves=bat(25) + wide(1) + claws(-18), coeur=2, add=sable([(40, 70), (70, 70)]))]
        gust = lambda i: [nuage(34 - 4 * i, 69, 4), nuage(56, 69, 5), nuage(80 + 4 * i, 69, 4)] + sable([(24 - 2 * i, 62 - 2 * i), (88 + 2 * i, 60 - 2 * i), (94 + 2 * i, 66 - i)])  # noqa: E731
        rafale = [F(dy=-3, moves=bat(-62) + wide(1) + claws(10), coeur=2, add=gust(0)), F(dy=-3, moves=bat(-58) + claws(10), coeur=1, add=gust(1)),
                  F(dy=-2, moves=bat(-30), add=gust(2)[1:]), F(moves=bat(0))]
        # Weary: wings hanging half-open, head low.
        limp = bat(-34, -26) + nod(18)
        recover = [F(dy=2, moves=limp + beak(10), coeur=1), F(dy=3, moves=limp + beak(14)), F(dy=2, moves=limp + beak(8))]
        ring = lambda r, col=GOLD: Tm(1, col, [(62.5 + r * math.cos(TAU * i / 16), 51.5 + r * math.sin(TAU * i / 16)) for i in range(17)], "anneau")  # noqa: E731
        roar = [F(), F(moves=bat(20) + beak(20) + nod(-12)), F(moves=bat(24) + beak(32) + nod(-20), coeur=2, add=[ring(9)]),
                F(moves=bat(26) + beak(34) + nod(-22), coeur=2, add=[ring(14)]), F(moves=bat(14) + beak(20) + nod(-12), coeur=1, add=[ring(17, "#fff0c0")]), F()]
        dull = {"coeur": "#e08a1e"}
        hurt = [F(dx=-2, dy=-1, moves=bat(20) + beak(16), coeur="h", cols=dull, add=plume((40, 30), -30) + plume((76, 20), 40)), F(dx=-1, moves=bat(6))]
        # Death: the heart goes out, it tumbles from the sky and crashes, its feathers scattered.
        grey = {"crâne : oeil": BONE_DD, "cou": SKIN_D}
        slack = lambda: bat(30, 36) + beak(24) + nod(30)  # noqa: E731
        drop = lambda deg, dy: dict(tilt=deg, center=BODYC, dy=dy)  # noqa: E731
        strewn = plume((30, 60), -20) + plume((46, 66), 10, FEATH[3]) + plume((78, 64), -40) + plume((92, 69), 0, FEATH[3])
        ground = [(BODY + WINGS, move(0, 6)), (WINGS, scale(BODYC, 1, 0.45)), (HEADS, turn(NECKB, 60))]
        death = [F(dx=-2, coeur="h", cols=dull, moves=bat(24) + beak(20), add=plume((40, 30), -30)),
                 F(coeur=-1, cols=grey, moves=slack(), add=plume((30, 24), 30) + plume((84, 18), -60), **drop(20, 2)),
                 F(coeur=-1, cols=grey, moves=slack(), add=plume((26, 30), 60) + plume((90, 26), -20), **drop(60, 6)),
                 F(coeur=-2, cols=grey, moves=ground + claws(40), add=strewn[:4], **drop(-8, 6)),
                 F(coeur=-2, cols=grey, moves=ground + claws(60), add=strewn, **drop(-12, 8)),
                 F(coeur=-2, cols=grey, moves=ground + claws(60), add=strewn, keep={WINGS: 0.6}, **drop(-12, 8)),
                 F(coeur=-2, cols=grey, moves=ground + claws(60), add=strewn, keep={"*": 0.45}, **drop(-12, 8))]
        return [
            clip("idle", idle, fps=10),
            clip("move", move_, fps=12),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.05, 0.06, 0.08, 0.08, 0.1], events=[(0, "hit")]),
            clip("telegraph_pique", tp, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("pique", pique, fps=16, loop=True),
            clip("telegraph_rafale", tr, durations=[0.15, 0.17, 0.18, 0.18]),
            clip("rafale", rafale, durations=[0.08, 0.1, 0.12, 0.14], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Charognard, __name__)
