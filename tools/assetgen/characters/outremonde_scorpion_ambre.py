"""Outremonde, les Sables creux (1er janvier, champion): Le Scorpion d'ambre (120x72, box 64x44), a giant scorpion cut in amber: a
segmented back of honey amber with an insect caught in it, a low head, two great pincers forward (the far one darker), eight jointed
legs, and a long segmented tail raised over the back, its sting hanging before it. A venom heart in the middle of the back. It snaps
its pincers, lashes its sting forward, raises its pincers to the sky to close the amber cage, and charges pincers open. Drawn by the
kit om_kit_sables. The tail is built in code (`queue`), segment by segment, from the angles of its joints: every frame bends it."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T2 #4a2418 48,56 43,49 39,62 37,71 [patte loin : 1]
T2 #4a2418 56,56 53,49 52,62 52,71 [patte loin : 2]
T2 #4a2418 63,56 67,49 71,62 73,71 [patte loin : 3]
T2 #4a2418 70,56 77,49 83,61 86,71 [patte loin : 4]
T3 #5a2208 76,51 81,47 85,46 [pince loin : bras]
E #5a2208 83,39 96,49 [pince loin : main]
E #a34a0e 84,40 94,46 [pince loin : reflet]
T1 #e08a1e 86,41 91,41 [pince loin : lueur]
P #5a2208 94,46 101,47 106,44 105,47 100,50 93,50 [pince loin : doigt fixe]
P #a34a0e 94,42 100,39 105,40 107,42 100,42 94,45 [pince loin : doigt mobile]
E #5a2208 33,42 79,61 [dos : ombre]
E #a34a0e 34,42 78,59 [dos : carapace]
P #e08a1e 35,51 37,46 46,43 58,42 70,43 77,47 77,53 70,51 58,50 46,50 38,53 [dos : ambre]
P #f7b548 39,47 46,44 58,43 68,44 73,46 64,46 52,46 44,47 [dos : miel]
T1 #fff0c0 46,44 55,43 [dos : reflet]
T1 #fff0c0 64,44 69,45 [dos : reflet avant]
T1 #5a2208 44,44 43,51 44,58 [dos : anneau 1]
T1 #f7b548 45,44 45,49 [dos : arête 1]
T1 #5a2208 52,43 51,51 52,59 [dos : anneau 2]
T1 #f7b548 53,43 53,48 [dos : arête 2]
T1 #5a2208 66,43 66,51 66,59 [dos : anneau 3]
T1 #f7b548 67,43 67,48 [dos : arête 3]
T1 #5a2208 38,56 50,59 64,60 76,57 [dos : bord]
E #a34a0e 35,49 50,58 [fossile : gangue]
E #f7b548 36,50 49,57 [fossile : fenêtre]
P #fff0c0 39,52 41,50 45,50 43,53 [fossile : aile]
T2 #5a2208 38,54 46,53 [fossile : corps]
E #5a2208 46,52 48,54 [fossile : tête]
T1 #a34a0e 39,55 38,56 [fossile : patte]
T1 #a34a0e 43,55 44,56 [fossile : patte avant]
E #5a2208 69,45 87,61 [tête : ombre]
E #a34a0e 70,45 86,59 [tête : carapace]
P #e08a1e 71,50 73,47 80,46 85,49 85,53 80,51 73,52 [tête : ambre]
T1 #fff0c0 74,47 79,47 [tête : reflet]
T1 #5a2208 70,46 69,52 70,58 [tête : jointure]
T1 #1a0d16 79,49 80,49 [tête : oeil]
T1 #1a0d16 82,50 83,50 [tête : oeil avant]
T1 #5a2208 84,57 87,59 [tête : chélicère]
T2 #5a2208 46,58 39,50 34,61 30,71 [patte : 1]
T2 #5a2208 53,59 48,51 45,62 42,71 [patte : 2]
T2 #5a2208 61,59 65,51 67,62 69,71 [patte : 3]
T2 #5a2208 68,58 75,50 79,61 83,71 [patte : 4]
T1 #e08a1e 45,57 40,51 [patte : reflet 1]
T1 #e08a1e 52,58 48,52 [patte : reflet 2]
T1 #e08a1e 62,58 65,52 [patte : reflet 3]
T1 #e08a1e 69,57 75,51 [patte : reflet 4]
T1 #a34a0e 34,62 33,65 [patte : griffe 1]
T3 #a34a0e 78,57 84,57 88,55 [pince : bras]
T1 #e08a1e 79,56 84,56 [pince : bras reflet]
E #5a2208 85,48 100,62 [pince : main]
E #a34a0e 86,49 99,60 [pince : main brune]
E #e08a1e 87,50 97,56 [pince : main ambre]
E #f7b548 88,50 94,53 [pince : main miel]
T1 #fff0c0 89,51 92,51 [pince : main reflet]
P #a34a0e 98,57 105,58 111,55 110,58 104,62 97,61 [pince : doigt fixe]
T1 #e08a1e 99,58 105,58 [pince : doigt fixe reflet]
P #e08a1e 97,51 104,48 110,49 112,52 106,52 98,55 [pince : doigt mobile]
T1 #fff0c0 99,51 104,49 [pince : doigt reflet]
E #142a10 54,46 63,54 [logement du coeur]
E #9cff5a 56,48 61,52 [coeur]
E #e8ffd0 57,49 58,50 [point blanc]
"""

PIVOT = (60, 72)
BASE = (37, 50)                                   # where the tail leaves the back
REST = [-120, -100, -80, -55, -25, 10]            # the angles of its six segments at rest (screen degrees, 0 = right, -90 = up)
LENS = [8, 8, 7, 7, 6, 6]
WIDTHS = [6, 6, 5, 5, 4, 4]
NEAR_JOINT, FAR_JOINT = (97, 54), (94, 44)        # where the movable fingers hinge
NEAR_SHOULDER, FAR_SHOULDER = (78, 57), (76, 51)  # where the pincers leave the head
NEAR = ("pince",)
FAR = ("pince loin",)
NEAR_FINGER = ("pince : doigt mobile", "pince : doigt reflet")
FAR_FINGER = ("pince loin : doigt mobile",)
LEGS = ("patte", "patte loin")
BODY = ("dos", "fossile", "tête") + HEART
DUST, PALE, GOLD, GREEN = "#d98f4c", "#fff0c0", "#f7b548", "#9cff5a"


def joints(bend=0.0, sway=0.0, base=BASE):
    """The joints of the tail: each segment's angle is its rest angle, + sway (the whole), + bend weighted toward the tip."""
    pts = [base]
    for i, (a, n) in enumerate(zip(REST, LENS)):
        a = math.radians(a + sway + bend * (i + 1) / len(REST))
        x, y = pts[-1]
        pts.append((x + n * math.cos(a), y + n * math.sin(a)))
    return pts


def queue(bend=0.0, sway=0.0, sting=0.0, base=BASE):
    """The marks of the tail: six amber segments (dark rim, amber, light), dark rings at the joints, the bulb and its sting."""
    pts = joints(bend, sway, base)
    out = []
    for i in range(len(REST)):
        p, q = pts[i], pts[i + 1]
        w = WIDTHS[i]
        out.append(Tm(w, "#a34a0e", [p, q], "queue : anneau"))
    for i in range(len(REST)):
        p, q = pts[i], pts[i + 1]
        w = WIDTHS[i]
        dx, dy = q[0] - p[0], q[1] - p[1]
        ll = math.hypot(dx, dy) or 1.0
        nx, ny = dy / ll, -dx / ll                  # the normal on the upper side of a segment pointing right
        if ny > 0:
            nx, ny = -nx, -ny
        out.append(Tm(max(1, w - 3), "#e08a1e", [p, q], "queue : ambre"))
        o = (w - 2) / 2.0
        out.append(Tm(1, GOLD if i % 2 else PALE, [(p[0] + nx * o + dx * 0.2, p[1] + ny * o + dy * 0.2), (p[0] + nx * o + dx * 0.7, p[1] + ny * o + dy * 0.7)], "queue : reflet"))
        if i:
            h = w / 2.0
            out.append(Tm(1, "#5a2208", [(p[0] - nx * h, p[1] - ny * h), (p[0] + nx * h, p[1] + ny * h)], "queue : jointure"))
    tip = pts[-1]
    a_end = math.atan2(pts[-1][1] - pts[-2][1], pts[-1][0] - pts[-2][0])
    c = (tip[0] + 3 * math.cos(a_end), tip[1] + 3 * math.sin(a_end))
    out.append(Em("#a34a0e", c[0] - 4, c[1] - 3.5, c[0] + 4, c[1] + 3.5, "queue : bulbe"))
    out.append(Em("#e08a1e", c[0] - 3, c[1] - 3, c[0] + 2, c[1] + 1, "queue : bulbe ambre"))
    out.append(Em(PALE, c[0] - 2, c[1] - 2, c[0] - 1, c[1] - 1, "queue : bulbe reflet"))
    a = a_end + math.radians(70 + sting)              # the sting hangs forward and down from the bulb
    base1 = (c[0] + 3 * math.cos(a - 1.2), c[1] + 3 * math.sin(a - 1.2))
    base2 = (c[0] + 3 * math.cos(a + 1.2), c[1] + 3 * math.sin(a + 1.2))
    point = (c[0] + 9 * math.cos(a), c[1] + 9 * math.sin(a))
    out.append(Pm("#5a2208", [base1, point, base2], "dard"))
    out.append(Tm(1, "#a34a0e", [(c[0] + 3 * math.cos(a), c[1] + 3 * math.sin(a)), (c[0] + 7 * math.cos(a), c[1] + 7 * math.sin(a))], "dard : reflet"))
    return out, point


def tail_tip(**q):
    return queue(**q)[1]


BODY_MARKS = lis(DESSIN)


class ScorpionAmbre(Bete):
    ID = "scorpion_ambre"
    REGION = "sables"
    W, H = 120, 72
    BOX = (28, 28, 92, 72)                 # x 28..92, y 28..72: pivot [60, 72]
    MARKS = queue()[0] + BODY_MARKS
    COEUR = HEART

    def g(self, q=None, **kw):
        """One frame, its tail bent by q (queue's arguments)."""
        return self.f(marks=queue(**(q or {}))[0] + BODY_MARKS, **kw)

    def rangees(self):
        G = self.g
        up = lambda k: [(BODY + NEAR + FAR, move(0, -k))]  # noqa: E731
        claws = lambda deg, far=None: [(NEAR_FINGER, turn(NEAR_JOINT, -deg)), (FAR_FINGER, turn(FAR_JOINT, -(deg if far is None else far)))]  # noqa: E731
        step = lambda a, b: [(("patte : 1", "patte : 3", "patte loin : 2", "patte loin : 4"), where(lambda x, y: y > 64, move(a, 0))),  # noqa: E731
                             (("patte : 2", "patte : 4", "patte loin : 1", "patte loin : 3"), where(lambda x, y: y > 64, move(b, 0)))]
        lift = lambda names, k: [(names, where(lambda x, y: y > 64, move(0, -k)))]  # noqa: E731
        odd, even = ("patte : 1", "patte : 3", "patte loin : 2", "patte loin : 4"), ("patte : 2", "patte : 4", "patte loin : 1", "patte loin : 3")
        # idle: the tail sways over the back, the pincers breathe.
        idle = [G(), G(q=dict(sway=3, bend=4)), G(q=dict(sway=6, bend=8, sting=-6), moves=claws(6), coeur=1), G(q=dict(sway=4, bend=5), moves=claws(8)),
                G(q=dict(sway=0, bend=-3), moves=claws(3)), G(q=dict(sway=-3, bend=-5, sting=4))]
        # walk: the legs by fours, the body rocking.
        walk = [G(q=dict(sway=2, bend=0), moves=step(-3, 2) + lift(odd, 2)), G(q=dict(sway=1, bend=2), moves=up(1) + step(-1, 1)),
                G(q=dict(sway=0, bend=4), moves=step(2, -3) + lift(even, 2)), G(q=dict(sway=-1, bend=2), moves=up(1) + step(1, -1)),
                G(q=dict(sway=1, bend=0), moves=step(-2, 1)), G(q=dict(sway=2, bend=-2), moves=up(1))]
        # the pincers: they open wide and draw back, then snap shut forward (the blow).
        draw = lambda k: [(NEAR, turn(NEAR_SHOULDER, -k)), (FAR, turn(FAR_SHOULDER, -k))]  # noqa: E731
        tele = [G(moves=draw(4) + claws(14)), G(moves=draw(8) + claws(26) + up(1), coeur=1), G(moves=draw(10) + claws(34) + up(1), coeur=2),
                G(dx=-1, moves=draw(12) + claws(36) + up(1), coeur=2)]
        snap = [Tm(1, PALE, [(108, 45), (113, 52), (110, 60)], "traînée"), Tm(1, GOLD, [(104, 37), (109, 41)], "traînée")]
        attack = [G(dx=2, moves=draw(-6) + claws(-6), add=snap), G(dx=3, moves=draw(-8) + claws(-8), coeur=1, add=miettes(PALE, [(110, 54), (111, 50)])),
                  G(dx=2, moves=draw(-4)), G(dx=1), G()]
        # the sting: the tail draws back (tense), then lashes forward over the head and fires the amber dart.
        td = [G(q=dict(sway=-8, bend=-10)), G(q=dict(sway=-14, bend=-18, sting=-10), coeur=1), G(q=dict(sway=-18, bend=-24, sting=-15), coeur=2, moves=up(1)),
              G(dx=-1, q=dict(sway=-19, bend=-26, sting=-15), coeur=2, moves=up(1))]
        fq = dict(sway=50, bend=-40, sting=-60)
        px, py = tail_tip(**fq)
        whip = [Tm(1, PALE, [(px - 14, py - 14), (px - 6, py - 10), (px, py)], "traînée")]
        dard = [G(q=dict(sway=24, bend=-16, sting=-30), dx=1), G(q=fq, dx=2, coeur=1, add=whip + [Em(GOLD, px + 1, py - 1, px + 4, py + 1, "éclair"), Px(PALE, (px + 2, py), "éclair")]),
                G(q=dict(sway=34, bend=-28, sting=-45), dx=1), G(q=dict(sway=10, bend=-6, sting=-15))]
        # the cage: it rears and raises both pincers to the sky, sparks of amber rising; then it brings them down (the cage falls).
        rear = [(BODY + NEAR + FAR + ("patte : 4", "patte loin : 4"), turn((40, 70), -6))]
        raise_ = lambda k: [(NEAR, turn(NEAR_SHOULDER, -k)), (FAR, turn(FAR_SHOULDER, -k))]  # noqa: E731
        rise = lambda ys: [Em(GOLD, x - 1, y - 1, x + 1, y, "étincelle") for x, y in ys]  # noqa: E731
        tc = [G(q=dict(sway=-4), moves=rear + raise_(20) + claws(10)), G(q=dict(sway=-6), moves=rear + raise_(45) + claws(20), coeur=1),
              G(q=dict(sway=-8), moves=rear + raise_(70) + claws(30), coeur=2, add=rise([(86, 14), (96, 18)])),
              G(dx=-1, q=dict(sway=-8), moves=rear + raise_(75) + claws(34), coeur=2, add=rise([(84, 10), (98, 14), (90, 6)]))]
        ring = lambda r, col=GOLD: Tm(1, col, [(59 + r * math.cos(TAU * i / 20), 50 + r * 0.6 * math.sin(TAU * i / 20)) for i in range(21)], "anneau")  # noqa: E731
        cage = [G(q=dict(sway=-6), moves=rear + raise_(75) + claws(-4), coeur=2, add=rise([(88, 4), (100, 8), (80, 8)]) + [ring(30, PALE)]),
                G(q=dict(sway=-3), moves=raise_(40) + claws(-4), coeur=1, add=[ring(34)]), G(moves=raise_(10)), G()]
        # the charge: it crouches, pincers wide; then it rushes, legs flying, dust behind.
        low = [(BODY + NEAR + FAR, move(0, 2)), (LEGS, scale(PIVOT, 1.05, 0.8))]
        wide = draw(-4) + claws(30)
        tch = [G(q=dict(sway=-4, bend=-6), moves=low + wide), G(q=dict(sway=-6, bend=-10), moves=low + wide + step(-2, -2), coeur=1, add=[nuage(34, 71)]),
               G(q=dict(sway=-8, bend=-12), moves=low + wide + step(-3, -3), coeur=2, add=[nuage(32, 71, 4)]),
               G(dx=-1, q=dict(sway=-8, bend=-12), moves=low + wide + step(-3, -3), coeur=2, add=[nuage(30, 71, 5)])]
        gust = lambda i: [Tm(1, DUST, [(8 + 2 * i, 50 + 6 * k), (18 + 2 * i, 50 + 6 * k)], "vent") for k in range(2)]  # noqa: E731
        charge = [G(q=dict(sway=-8 + 2 * (i % 2), bend=-12), moves=low + wide + step(*s), coeur=1 if i % 2 else 0,
                    add=[nuage(28 - 2 * i, 71, 4)] + gust(i) + sable([(22, 66 - i), (30, 64), (16, 68)]))
                  for i, s in enumerate(((-3, 3), (0, 0), (3, -3), (0, 0)))]
        # recover, roar, hurt.
        limp = [(LEGS, scale(PIVOT, 1.05, 0.85)), (NEAR + FAR, turn(NEAR_SHOULDER, 8))]
        recover = [G(dy=1, q=dict(sway=4, bend=10), moves=limp, coeur=1), G(dy=2, q=dict(sway=6, bend=14), moves=limp), G(dy=1, q=dict(sway=3, bend=6), moves=limp)]
        roar = [G(), G(q=dict(sway=-6, bend=-8), moves=rear + raise_(20) + claws(20)), G(q=dict(sway=-10, bend=-14), moves=rear + raise_(30) + claws(34), coeur=2, add=[ring(14, GREEN)]),
                G(q=dict(sway=-10, bend=-16), moves=rear + raise_(32) + claws(36), coeur=2, add=[ring(22, GREEN)]),
                G(q=dict(sway=-6, bend=-8), moves=rear + raise_(20) + claws(20), coeur=1, add=[ring(26, "#e8ffd0")]), G()]
        dull = {"coeur": "#4fa82a"}
        hurt = [G(dx=-2, q=dict(sway=-6, bend=-10), coeur="h", cols=dull, add=[eclat(GOLD, (48, 40)), eclat(PALE, (74, 42), 0.5)]), G(dx=-1, q=dict(sway=-2))]
        # death: it freezes (the amber goes dull), cracks spread over it, the heart goes out, and it flakes away.
        dead = {"dos : ambre": "#a34a0e", "dos : miel": "#e08a1e", "dos : reflet": "#f7b548", "dos : reflet avant": "#e08a1e", "queue : ambre": "#a34a0e",
                "queue : reflet": "#e08a1e", "queue : bulbe ambre": "#a34a0e", "tête : ambre": "#a34a0e", "pince : main ambre": "#a34a0e",
                "pince : doigt mobile": "#a34a0e", "pince : doigt reflet": "#e08a1e", "pince : main reflet": "#e08a1e", "pince : main miel": "#e08a1e", "tête : reflet": "#e08a1e", "fossile : fenêtre": "#e08a1e", "fossile : aile": "#f7b548"}
        cracks = [fente([(36, 49), (44, 53), (50, 47), (58, 55), (66, 49), (74, 54), (82, 51)], "#5a2208"), fente([(50, 47), (52, 43)], "#5a2208"),
                  fente([(66, 49), (68, 58)], "#5a2208"), fente([(88, 52), (92, 56), (96, 54)], "#5a2208")]
        frozen = dict(sway=2, bend=4)
        sink = [(LEGS, scale(PIVOT, 1.08, 0.7)), (BODY + NEAR + FAR, move(0, 3))]
        chips = [eclat(GOLD, (40, 71)), eclat("#e08a1e", (56, 71), 0.2), eclat("#a34a0e", (72, 71), -0.2), eclat(PALE, (88, 71)), eclat("#e08a1e", (100, 71), 0.3)]
        death = [G(dx=-2, q=dict(sway=-6, bend=-10), coeur="h", cols=dull),
                 G(q=frozen, coeur=1, add=cracks[:1]),
                 G(q=frozen, coeur=-1, cols=dead, add=cracks),
                 G(q=frozen, coeur=-1, cols=dead, moves=sink, add=cracks),
                 G(q=frozen, coeur=-2, cols=dead, moves=sink, add=cracks, keep={("queue", "dard"): 0.6}),
                 G(q=frozen, coeur=-2, cols=dead, moves=sink, add=cracks + chips[:3], keep={"*": 0.5}),
                 self.vide(chips)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.04, 0.06, 0.08, 0.1, 0.1], events=[(1, "hit")]),
            clip("telegraph_dard", td, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("dard", dard, durations=[0.05, 0.08, 0.1, 0.12], events=[(1, "fire")]),
            clip("telegraph_cage", tc, durations=[0.16, 0.18, 0.18, 0.2]),
            clip("cage", cage, durations=[0.08, 0.1, 0.12, 0.12], events=[(0, "fire")]),
            clip("telegraph_charge", tch, durations=[0.14, 0.14, 0.15, 0.15]),
            clip("charge", charge, fps=14, loop=True),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(ScorpionAmbre, __name__)
