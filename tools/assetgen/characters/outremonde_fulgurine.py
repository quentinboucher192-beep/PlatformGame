"""Outremonde, les Sables creux (1er janvier, champion): La Fulgurine (96x88, box 44x60), a tree of glass born of the lightning that
fell in the sand: a twisted trunk of fulgurite (green glass, pale glints) standing on branching roots that serve it as feet, a crust of
molten sand at its foot, branches like frozen lightning, a fulgur heart in the middle of the trunk and sparks that crackle at the tips of
its branches. It strikes with a branch, charges itself in a crown of arcs, and shoots a ray from its top. Drawn by the kit om_kit_sables."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
T1 #1f6d66 42,78 35,80 30,84 28,87 [racine : longue gauche]
T1 #1f6d66 54,78 61,80 66,84 68,87 [racine : longue droite]
T2 #1f6d66 44,80 38,83 34,87 [racine : gauche]
T1 #3fa596 38,83 40,87 [racine : gauche fourche]
T1 #7fcdb9 43,80 38,82 [racine : gauche reflet]
T2 #1f6d66 48,82 47,87 [racine : milieu]
T2 #1f6d66 52,80 58,83 63,87 [racine : droite]
T1 #3fa596 58,83 57,87 [racine : droite fourche]
T1 #7fcdb9 53,80 58,82 [racine : droite reflet]
E #4a2418 38,72 58,84 [gangue : sable]
P #8a4a28 39,77 41,73 46,71 52,71 56,73 57,77 52,75 46,75 [gangue : croûte]
T1 #c9783c 42,74 47,72 52,72 [gangue : reflet]
E #8a4a28 49,78 52,80 [gangue : bulle]
E #8a4a28 41,79 43,81 [gangue : bulle basse]
T2 #1f6d66 45,48 38,46 40,41 33,39 35,34 29,31 [gauche : branche]
T1 #7fcdb9 44,47 38,45 39,41 [gauche : reflet]
T1 #3fa596 38,46 34,48 31,46 [gauche : brindille]
T2 #3fa596 47,41 42,38 45,33 39,30 41,27 [haute gauche : branche]
T1 #d6fffa 46,40 42,37 [haute gauche : reflet]
T2 #3fa596 52,41 57,38 54,33 60,30 58,27 [haute droite : branche]
T1 #7fcdb9 53,40 57,37 [haute droite : reflet]
T2 #1f6d66 50,38 52,33 48,30 51,25 [cime : branche]
T1 #d6fffa 50,37 51,33 [cime : reflet]
P #1f6d66 42,77 41,70 44,63 42,56 43,49 46,42 48,36 53,37 55,43 53,50 56,57 54,64 56,71 57,77 [tronc : ombre]
P #3fa596 44,75 43,70 46,63 44,56 45,49 48,42 49,38 52,39 53,43 51,50 54,57 52,64 54,71 54,75 [tronc : verre]
P #1f6d66 44,69 53,63 54,66 45,73 [tronc : spirale basse]
T1 #7fcdb9 45,68 52,63 [tronc : spirale reflet]
P #1f6d66 45,46 52,41 53,44 46,50 [tronc : spirale haute]
T1 #d6fffa 46,45 51,41 [tronc : spirale éclat]
T1 #7fcdb9 45,62 47,58 [tronc : reflet]
T1 #7fcdb9 47,75 47,72 [tronc : reflet bas]
T1 #123f3d 53,62 52,58 54,56 [tronc : torsion]
T1 #d6fffa 49,72 52,70 [tronc : éclat]
T2 #1f6d66 53,48 60,46 58,41 65,39 63,34 69,32 [frappe : branche]
T1 #7fcdb9 54,47 60,45 58,41 [frappe : reflet]
T1 #3fa596 60,46 64,48 67,46 [frappe : brindille]
E #123634 44,51 53,60 [logement du coeur]
E #08f0e2 46,53 51,58 [coeur]
E #ffffff 47,54 48,55 [point blanc]
"""

PIVOT = (48, 88)
TOP = (50, 38)                     # where the crown leaves the trunk
ELBOW = (53, 48)                   # where the striking branch leaves the trunk
BASE = (48, 76)                    # the foot of the trunk
MID = (48, 55)                     # the heart
TIPS = [(29, 31), (41, 27), (51, 25), (58, 27), (69, 32)]
CROWN = ("gauche", "haute gauche", "haute droite", "cime", "frappe")
STRIKE = ("frappe",)
TREE = ("tronc",) + CROWN + HEART
ROOTS = ("racine",)
CYAN, WHITE, GLINT, DEEP = "#08f0e2", "#ffffff", "#d6fffa", "#0a9c96"


def etincelle(x, y, big=False, col=CYAN):
    """A spark: a small cross of light with a white core (big: its arms longer, and the diagonals)."""
    x, y = round(x), round(y)
    r = 2 if big else 1
    out = [Tm(1, col, [(x - r, y), (x + r, y)], "étincelle"), Tm(1, col, [(x, y - r), (x, y + r)], "étincelle")]
    if big:
        out += [Tm(1, col, [(x - 1, y - 1), (x + 1, y + 1)], "étincelle"), Tm(1, col, [(x - 1, y + 1), (x + 1, y - 1)], "étincelle")]
    return out + [Px(WHITE, (x, y), "étincelle")]


def arc(pts, col=CYAN, core=WHITE, w=2):
    """A lightning bolt through `pts`: a bright line with its white core."""
    return [Tm(w, col, pts, "arc"), Tm(1, core, pts, "arc")]


def tips(idx, moved=None, big=()):
    """Sparks on the tips of the branches of `idx` (their rest places, moved by `moved`)."""
    ident = lambda q: q  # noqa: E731
    fs = moved if isinstance(moved, dict) else {}
    f = ident if isinstance(moved, dict) or moved is None else moved
    return [m for i in idx for m in etincelle(*fs.get(i, f)(TIPS[i]), big=i in big)]


def halo(r, n=10, col=CYAN, turn_=0.0):
    """Short bolts in a ring of radius r round the heart."""
    out = []
    for k in range(n):
        a = TAU * (k + turn_) / n
        c, s = math.cos(a), math.sin(a)
        p0 = (MID[0] + r * c, MID[1] + r * s * 0.9)
        p1 = (MID[0] + (r + 3) * c - 2 * s, MID[1] + (r + 3) * s * 0.9 + 2 * c)
        p2 = (MID[0] + (r + 6) * c, MID[1] + (r + 6) * s * 0.9)
        out.append(Tm(1, col, [p0, p1, p2], "arc"))
    return out


class Fulgurine(Bete):
    ID = "fulgurine"
    REGION = "sables"
    W, H = 96, 88
    BOX = (26, 28, 70, 88)                 # x 26..70, y 28..88: pivot [48, 88]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def rangees(self):
        F = self.f
        sway = lambda deg: [(CROWN, turn(TOP, deg))]  # noqa: E731
        swing = lambda deg: [(STRIKE, turn(ELBOW, deg))]  # noqa: E731
        up = lambda k: [(TREE, move(0, -k))]  # noqa: E731
        # idle: the sparks crackle from tip to tip, the crown sways a little.
        idle = [F(add=tips([0, 2])), F(moves=sway(1), add=tips([1, 3], turn(TOP, 1))), F(moves=sway(2), coeur=1, add=tips([2, 4], turn(TOP, 2), big=(4,))),
                F(moves=sway(1), add=tips([0, 3], turn(TOP, 1), big=(0,))), F(add=tips([1, 4])), F(moves=sway(-1), add=tips([2], turn(TOP, -1), big=(2,)))]
        # walk: the roots step on, one side then the other, the tree swaying over them.
        left = lambda k: [("racine : gauche", where(lambda x, y: y > 82, move(k, 0))), ("racine : longue gauche", where(lambda x, y: y > 80, move(k, 0))),  # noqa: E731
                          ("racine : gauche fourche", where(lambda x, y: y > 84, move(k, 0)))]
        right = lambda k: [("racine : droite", where(lambda x, y: y > 82, move(k, 0))), ("racine : longue droite", where(lambda x, y: y > 80, move(k, 0))),  # noqa: E731
                           ("racine : droite fourche", where(lambda x, y: y > 84, move(k, 0)))]
        lift = lambda sel, k: [(sel, where(lambda x, y: y > 82, move(0, -k)))]  # noqa: E731
        walk = [F(moves=left(3) + right(-2) + lift(("racine : gauche", "racine : longue gauche", "racine : gauche fourche"), 2), add=tips([4])),
                F(moves=up(1) + left(1) + right(0) + sway(2)),
                F(moves=left(-2) + right(3) + lift(("racine : droite", "racine : longue droite", "racine : droite fourche"), 2), add=tips([0])),
                F(moves=up(1) + left(0) + right(1) + sway(-1), add=tips([2])),
                F(moves=left(2) + right(-1)), F(moves=up(1) + sway(1))]
        # the discharge: the striking branch rises back, sparks gather on it; then it lashes down before it (the blow).
        back = lambda deg: turn(ELBOW, deg)  # noqa: E731
        tele = [F(moves=swing(-12), add=tips([4], back(-12))), F(moves=swing(-22) + up(1), coeur=1, add=tips([4], back(-22), big=(4,))),
                F(moves=swing(-30) + up(1), coeur=2, add=tips([4], back(-30), big=(4,)) + tips([2])),
                F(dx=-1, moves=swing(-32) + up(1), coeur=2, add=tips([4], back(-32), big=(4,)) + tips([0, 2]))]
        t1, t2 = back(30)(TIPS[4]), back(40)(TIPS[4])
        bolt = arc([t1, (t1[0] + 5, t1[1] + 5), (t1[0] + 3, t1[1] + 11), (t1[0] + 10, t1[1] + 16), (t1[0] + 8, t1[1] + 22), (t1[0] + 13, t1[1] + 27)])
        bolt2 = arc([t2, (t2[0] + 6, t2[1] + 3), (t2[0] + 5, t2[1] + 9), (t2[0] + 12, t2[1] + 12)], w=1)
        attack = [F(dx=2, moves=swing(30), coeur=1, add=bolt + etincelle(t1[0] + 13, t1[1] + 27, True)),
                  F(dx=3, moves=swing(40), coeur=2, add=bolt2 + etincelle(t2[0] + 12, t2[1] + 12, True)),
                  F(dx=2, moves=swing(30), add=etincelle(80, 64)), F(dx=1, moves=swing(10)), F()]
        # the lightning: it charges (the crown lifts, the heart full, arcs run round it), then it bursts (the blink, the ring of sparks).
        sc = scale(TOP, 1.08, 1.12)
        lifted = [(CROWN, sc)]
        tf = [F(moves=lifted, coeur=1, add=halo(12, 6)), F(moves=lifted + up(1), coeur=2, add=halo(14, 8, turn_=0.5) + tips([0, 4], sc)),
              F(moves=lifted + up(2), coeur=2, add=halo(16, 10) + tips([0, 1, 2, 3, 4], sc)),
              F(dx=-1, moves=lifted + up(2), coeur=2, add=halo(17, 10, turn_=0.5) + tips([0, 1, 2, 3, 4], sc, big=(2,)))]
        burst = lambda r, n, col=CYAN: etincelles(col, MID, r, n)  # noqa: E731
        foudre = [F(moves=lifted + up(2), coeur=2, add=halo(18, 12, WHITE) + tips(range(5), sc, big=range(5)) + arc([(51, 24), (47, 15), (53, 10), (49, 3)])),
                  F(moves=lifted + up(1), coeur=1, add=halo(22, 12) + burst(28, 12)),
                  F(moves=up(1), add=burst(32, 14, GLINT)), F()]
        # the ray: the light climbs the trunk to the top and gathers there, then a ray leaves the top toward Nova.
        crest = (51, 25)
        lean = [(TREE, turn(BASE, -4))]
        at = turn(BASE, -4)
        cx, cy = at(crest)
        glow_at = lambda r: [Em(CYAN, cx - r, cy - r, cx + r, cy + r, "lueur"), Em(WHITE, cx - r + 2, cy - r + 2, cx + r - 2, cy + r - 2, "lueur")]  # noqa: E731
        tr = [F(moves=lean, coeur=1, add=arc([at((48, 68)), at((50, 60)), at((48, 52))], w=1)),
              F(moves=lean, coeur=2, add=arc([at((50, 50)), at((49, 42)), at((51, 34))], w=1) + glow_at(2)),
              F(moves=lean, coeur=2, add=glow_at(3) + tips([1, 3], at)),
              F(dx=-1, moves=lean, coeur=2, add=glow_at(4) + tips([1, 3], at, big=(1, 3)))]
        beam = lambda n: [Tm(4, CYAN, [(cx + 2, cy), (cx + 2 + n, cy - n * 0.08)], "rayon"), Tm(2, WHITE, [(cx + 2, cy), (cx + 2 + n, cy - n * 0.08)], "rayon")]  # noqa: E731
        rayon = [F(moves=lean, coeur=2, add=beam(36) + glow_at(4)), F(moves=lean, coeur=1, add=beam(36) + glow_at(3)),
                 F(moves=lean, add=beam(20) + glow_at(2)), F(add=tips([2]))]
        # recover: the crown droops, the heart dims.
        droop = [(CROWN, turn(TOP, 0)), ("gauche", turn((45, 48), 12)), ("frappe", turn(ELBOW, 14)), ("haute gauche", turn((47, 41), 8)), ("haute droite", turn((52, 41), 10))]
        recover = [F(dy=1, moves=droop, coeur="h", cols={"coeur": DEEP}), F(dy=1, moves=droop), F(moves=droop[:3])]
        # roar: it stretches all its branches, every tip blazes, rings of light round the heart.
        sfs = {0: turn((45, 48), -12), 1: turn((47, 41), -6), 3: turn((52, 41), 8), 4: turn(ELBOW, -14)}
        spread = [("gauche", sfs[0]), ("haute gauche", sfs[1]), ("haute droite", sfs[3]), ("frappe", sfs[4])]
        ring = lambda r, col=CYAN: Tm(1, col, [(MID[0] + r * math.cos(TAU * i / 20), MID[1] + r * math.sin(TAU * i / 20)) for i in range(21)], "anneau")  # noqa: E731
        roar = [F(), F(moves=spread + up(1), add=tips(range(5), sfs)), F(moves=spread + up(2), coeur=2, add=[ring(12)] + tips(range(5), sfs, big=(0, 2, 4))),
                F(moves=spread + up(2), coeur=2, add=[ring(18)] + tips(range(5), sfs, big=range(5))), F(moves=spread + up(1), coeur=1, add=[ring(22, GLINT)] + tips([1, 3], sfs)), F()]
        # hurt: it shakes, chips of glass fly off.
        chips = [eclat(GLINT, (36, 44)), eclat("#7fcdb9", (62, 40), 0.6), eclat(GLINT, (58, 62), -0.4)]
        hurt = [F(dx=-2, coeur="h", cols={"coeur": DEEP}, add=chips), F(dx=-1)]
        # death: the glass cracks and goes dark, the tree splits down the trunk, and falls in shards.
        dark = {"tronc : verre": "#1f6d66", "tronc : reflet": "#3fa596", "tronc : éclat": "#7fcdb9", "tronc : spirale éclat": "#7fcdb9", "tronc : spirale reflet": "#3fa596",
                "cime : reflet": "#3fa596", "haute gauche : reflet": "#3fa596", "gauche : reflet": "#3fa596", "frappe : reflet": "#3fa596",
                "haute gauche : branche": "#1f6d66", "haute droite : branche": "#1f6d66", "tronc : ombre": "#123f3d"}
        cracks = [fente([(49, 38), (50, 46), (47, 52), (50, 62), (48, 74)], "#123f3d"), fente([(50, 46), (53, 44)], "#123f3d"), fente([(49, 64), (45, 67)], "#123f3d")]
        a, b = (49, 0), (49, 88)
        half = lambda k, drop=0: [Moitie(a, b, -8 - 14 * k, -1, about=(46, 80), dy=drop), Moitie(a, b, 8 + 14 * k, about=(52, 80), dy=drop)]  # noqa: E731
        shards = [eclat("#3fa596", (30, 87)), eclat("#1f6d66", (38, 87), 0.2), eclat("#7fcdb9", (60, 87), -0.2), eclat("#3fa596", (68, 87)),
                  eclat("#123f3d", (46, 87)), eclat("#8a4a28", (52, 87), 0.3, 3)]
        death = [F(dx=-2, coeur="h", cols={"coeur": DEEP}, add=cracks[:1]),
                 F(coeur=1, add=cracks + etincelles(CYAN, MID, 8, 6)),
                 F(coeur=-1, cols=dark, add=cracks),
                 F(coeur=-1, cols=dark, add=cracks, cut=half(0)),
                 F(coeur=-2, cols=dark, add=cracks, cut=half(1, 2), keep={CROWN: 0.7}),
                 F(coeur=-2, cols=dark, add=cracks, cut=half(2, 5), keep={"*": 0.5}),
                 self.vide(shards)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", tele, durations=[0.1, 0.12, 0.14, 0.14]),
            clip("attack", attack, durations=[0.05, 0.07, 0.08, 0.1, 0.1], events=[(0, "hit")]),
            clip("telegraph_foudre", tf, durations=[0.12, 0.14, 0.16, 0.17]),
            clip("foudre", foudre, durations=[0.08, 0.1, 0.1, 0.1], events=[(0, "fire")]),
            clip("telegraph_rayon", tr, durations=[0.14, 0.16, 0.18, 0.2]),
            clip("rayon", rayon, durations=[0.14, 0.14, 0.12, 0.1], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.16, 0.18, 0.2]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(Fulgurine, __name__)
