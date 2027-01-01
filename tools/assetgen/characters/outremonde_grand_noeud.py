"""Outremonde, le Cœur de l'Outremonde (a champion): Le Grand Nœud (112x96, box 52x50), a ball of eight thick braids wound tight
on a core of the stone of flesh (two crossing sets of four, the flesh-pink showing at the seams between them); the orchid heart
sits in a chamber between two braids; three loose ends of braid hang out of the knot (two lie on the ground like feet, one
hangs in front), and the frayed ends of its threads make its crest. It squeezes, rolls over itself, lashes with its braid ends and
pulls everything toward it (its braids tighten). Drawn by the kits om_kit_coeur and om_kit_coeur_sol."""
from om_kit_coeur_sol import *  # noqa: F401,F403

C = (56, 70)        # the centre of the ball
R = 22              # its radius


def _unit(v):
    n = math.sqrt(sum(a * a for a in v)) or 1.0
    return tuple(a / n for a in v)


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def meridien(axis, lon, r=R, c=C):
    """The visible half of a great circle through the poles of `axis` (x right, y down, z toward us) at longitude `lon`
    (degrees): its points on the screen, from one rim to the other."""
    a = _unit(axis)
    e1 = _unit(_cross(a, (0.0, 0.0, 1.0)))
    e2 = _cross(a, e1)
    w = tuple(math.cos(math.radians(lon)) * p + math.sin(math.radians(lon)) * q for p, q in zip(e1, e2))
    pts = []
    for i in range(73):
        t = TAU * i / 72
        p = tuple(math.cos(t) * u + math.sin(t) * v for u, v in zip(a, w))
        pts.append(p)
    start = next(i for i in range(72) if pts[i][2] < 0 <= pts[(i + 1) % 72][2])
    out = []
    for j in range(1, 38):
        p = pts[(start + j) % 72]
        if p[2] < -0.02:
            break
        out.append((c[0] + r * 0.97 * p[0], c[1] + r * 0.97 * p[1]))
    return [(round(x), round(y)) for x, y in out]


def parallele(axis, h, r=R, c=C):
    """The visible run of the circle of the sphere at the height `h` (-1..1) along `axis` (a band wound round the ball)."""
    a = _unit(axis)
    e1 = _unit(_cross(a, (0.0, 0.0, 1.0)))
    e2 = _cross(a, e1)
    k = math.sqrt(max(0.0, 1.0 - h * h))
    pts = [tuple(h * u + k * (math.cos(TAU * i / 96) * p + math.sin(TAU * i / 96) * q) for u, p, q in zip(a, e1, e2)) for i in range(96)]
    vis = [p[2] >= 0.0 for p in pts]
    if all(vis):
        run = pts + pts[:1]
    else:
        start = next(i for i in range(96) if not vis[i] and vis[(i + 1) % 96])
        run = []
        for j in range(1, 97):
            p = pts[(start + j) % 96]
            if p[2] < 0.0:
                break
            run.append(p)
    return [(round(c[0] + r * 0.96 * p[0]), round(c[1] + r * 0.96 * p[1])) for p in run]


AXES = ((-0.25, -1.0, 0.42), (1.0, -0.2, 0.32))
BRAIDS = [(AXES[0], h) for h in (-0.64, -0.22, 0.2, 0.62)] + [(AXES[1], h) for h in (-0.64, -0.22, 0.2, 0.62)]


def tresses(twist=0.0, phase=0.0):
    """The eight braids wound round the ball: two crossing sets of four parallel bands, the first set under; each braid of its
    own thread, with the next one of the order."""
    out = []
    for k, (axis, h) in enumerate(BRAIDS):
        pts = parallele(axis, h)
        if twist:
            pts = [tuple(map(round, turn(C, twist * (1 if k < 4 else -1))(q))) for q in pts]
        if len(pts) < 4:
            continue
        names = (ORDER[k], ORDER[k], ORDER[(k + 1) % 8])
        out += corde(pts[1:-1], 6, names, "tresse%d" % (k + 1), period=4.5, phase=phase * (1 if k % 2 else -1))
    return out


def coutures():
    """The seams between the braids, where the flesh shows: arcs of a third set, under the braids."""
    out = []
    for lon in (-70, -20, 30, 80):
        pts = meridien((0.05, 0.2, 1.0), lon)
        out += [Tm(2, FLESH[2], pts[2:-2], "boule : couture")]
    return out


def boule():
    return masse(C[0] - R, C[1] - R, C[0] + R, C[1] + R, STONE, "boule")


# the three loose ends of braid: (name, colours, poses) — each pose a polyline from its root in the knot
ENDS = {
    "bout avant": (("corail", "soleil", "violet"), {
        "repos": [(74, 64), (82, 67), (86, 74), (85, 81), (81, 84)],
        "levé": [(74, 62), (81, 53), (80, 44), (73, 40), (66, 41)],
        "fouet": [(76, 64), (84, 62), (92, 60), (98, 60), (102, 62)],
        "prise": [(76, 66), (88, 64), (98, 66), (102, 73), (96, 78)],
        "serré": [(74, 66), (79, 72), (78, 79), (72, 84), (66, 86)]}),
    "bout arrière": (("bleu", "turquoise", "vert"), {
        "repos": [(40, 82), (33, 87), (26, 92), (19, 93), (14, 91)],
        "levé": [(40, 80), (32, 78), (25, 72), (22, 64), (24, 58)],
        "fouet": [(42, 56), (50, 45), (62, 40), (76, 40), (88, 44)],
        "prise": [(40, 82), (34, 86), (28, 90), (22, 91), (17, 89)],
        "serré": [(40, 82), (37, 88), (42, 92), (50, 93), (56, 92)]}),
    "bout du pied": (("blanc", "or", "bleu"), {
        "repos": [(66, 88), (72, 92), (80, 93), (88, 93), (93, 90)],
        "levé": [(66, 88), (74, 91), (84, 90), (92, 86), (96, 80)],
        "fouet": [(70, 86), (81, 84), (91, 80), (99, 77), (104, 75)],
        "prise": [(66, 88), (74, 92), (84, 92), (92, 90), (98, 86)],
        "serré": [(66, 88), (70, 92), (66, 94), (60, 94), (55, 93)]}),
}


def bout(name, a="repos", t=1.0):
    """The loose end `name`: its rest pose at t 0, the pose `a` at t 1."""
    cols, poses = ENDS[name]
    pts = mix(poses["repos"], poses[a], t)
    out = corde([(round(x), round(y)) for x, y in pts], 5, cols, name, period=4.5)
    tip = pts[-1]
    out += effilochures([(round(tip[0]), round(tip[1]))] * 2, 0.4, lie=0, up=-40, ln=5, colours=cols[:2], label=name + " effilochure")
    return out


CREST = [(48, 50), (52, 49), (56, 48), (60, 48), (64, 49), (68, 51)]


def corps(twist=0.0, phase=0.0, ends=None, crete=0.0, sway=0.0):
    """The whole knot: the back end, the ball, its seams, its braids, the heart between two of them, the crest, the front ends.
    `ends`: {name: (pose, t)} (the rest pose for the others)."""
    ends = ends or {}
    pose = lambda n: bout(n, *ends.get(n, ("repos", 1.0)))  # noqa: E731
    out = pose("bout arrière")
    out += boule() + coutures() + tresses(twist, phase)
    out += chambre((60, 75), 4)
    out += effilochures(CREST, crete, lie=200, up=270, ln=8, sway=sway)
    out += pose("bout du pied") + pose("bout avant")
    return out


BODY = ("boule", "tresse1", "tresse2", "tresse3", "tresse4", "tresse5", "tresse6", "tresse7", "tresse8", "chair",
        "logement du coeur", "coeur", "point blanc", "effilochure")
ROLL = BODY + ("bout avant", "bout arrière", "bout du pied", "bout avant effilochure", "bout arrière effilochure", "bout du pied effilochure")


class GrandNoeud(Bete):
    ID = "grand_noeud"
    REGION = "coeur"
    W, H = 112, 96
    BOX = (30, 46, 82, 96)                 # x 30..82, y 46..96: pivot [56, 96]
    MARKS = corps()
    COEUR = HEART_LABELS

    def rangees(self):
        F = self.f

        def fr(twist=0.0, phase=0.0, ends=None, crete=0.0, sway=0.0, s=1.0, sy=None, roll=0.0, add=(), **kw):
            moves = list(kw.pop("moves", []))
            if s != 1.0 or sy is not None:
                moves.append((BODY, scale((56, 93), s, s if sy is None else sy)))
            if roll:
                moves.append((ROLL, turn(C, roll)))
            return F(marks=corps(twist, phase, ends, crete, sway), moves=moves, add=list(add), **kw)

        idle = [fr(phase=0.08 * i, s=battement(i), coeur=1 if i == 1 else 0, sway=3 * math.sin(TAU * i / 6)) for i in range(6)]
        walk = [fr(roll=6 * math.sin(TAU * i / 6), phase=0.15 * i, dy=-1 if i % 3 == 1 else 0,
                   ends={"bout arrière": ("prise", 0.5 + 0.5 * math.sin(TAU * i / 6)), "bout du pied": ("prise", 0.5 - 0.5 * math.sin(TAU * i / 6))})
                for i in range(6)]
        # Serrage (melee): the front end rises, then lashes and closes round what is in front
        tele = [fr(crete=0.4, coeur=1, ends={"bout avant": ("levé", 0.4)}), fr(crete=0.8, coeur=1, ends={"bout avant": ("levé", 0.8)}, s=1.02),
                fr(crete=1, coeur=2, ends={"bout avant": ("levé", 1.0)}, s=1.04), fr(crete=1, coeur=2, ends={"bout avant": ("levé", 1.0)}, s=1.04, dx=tremble(3, 4))]
        attack = [fr(crete=1, coeur=2, dx=2, ends={"bout avant": ("prise", 1.0)}, add=trainee([(88, 46), (100, 56), (104, 66)])),
                  fr(crete=0.8, coeur=1, dx=2, ends={"bout avant": ("prise", 1.0)}, twist=4),
                  fr(crete=0.5, coeur=1, dx=1, ends={"bout avant": ("prise", 0.5)}, twist=2), fr(crete=0.2)]
        # Roulade: it draws its ends in and turns over itself
        troule = [fr(crete=0.3, coeur=1, ends={n: ("serré", 0.5) for n in ENDS}, roll=-8),
                  fr(crete=0.6, coeur=1, ends={n: ("serré", 1.0) for n in ENDS}, roll=-16, s=0.98),
                  fr(crete=1, coeur=2, ends={n: ("serré", 1.0) for n in ENDS}, roll=-22, s=0.96, sy=0.94),
                  fr(crete=1, coeur=2, ends={n: ("serré", 1.0) for n in ENDS}, roll=-22, s=0.96, sy=0.94, dx=tremble(3, 4))]
        dust = lambda i: [Em(STONE[3], 22 - 3 * i, 90 - i, 30 - 2 * i, 95, "poussière"), Em(STONE[2], 14 - 2 * i, 92, 20 - 2 * i, 95, "poussière")]  # noqa: E731
        roule = [fr(crete=0.6, coeur=2 if i % 2 == 0 else 1, ends={n: ("serré", 1.0) for n in ENDS}, roll=60 * i, dy=-1 if i % 2 else 0,
                    add=dust(i % 3) + trainee([(30, 56 + 4 * (i % 3)), (20, 57 + 4 * (i % 3))]) + trainee([(28, 74), (16, 74)]))
                 for i in range(6)]
        # Fouets: all three ends rise behind, then lash forward in a fan
        tfouet = [fr(crete=0.5, coeur=1, ends={n: ("levé", 0.5) for n in ENDS}), fr(crete=0.9, coeur=1, ends={n: ("levé", 0.9) for n in ENDS}),
                  fr(crete=1, coeur=2, ends={n: ("levé", 1.0) for n in ENDS}, roll=-4),
                  fr(crete=1, coeur=2, ends={n: ("levé", 1.0) for n in ENDS}, roll=-4, dx=tremble(3, 4))]
        whip = [trainee([(84, 38), (98, 46), (106, 56)]), trainee([(70, 34), (90, 36)]), trainee([(96, 88), (106, 80)])]
        fouet = [fr(crete=1, coeur=2, roll=4, ends={n: ("fouet", 1.0) for n in ENDS}, add=[m for t in whip for m in t]),
                 fr(crete=1, coeur=1, dx=1, roll=3, ends={n: ("fouet", 0.8) for n in ENDS}),
                 fr(crete=0.6, coeur=1, ends={n: ("fouet", 0.4) for n in ENDS}), fr(crete=0.3)]
        # Serre (the noose, the dull beat): the ends reach out, then the braids tighten and pull everything in
        tserre = [fr(crete=0.5, coeur=1, ends={n: ("prise", 0.6) for n in ENDS}, twist=3),
                  fr(crete=0.9, coeur=1, ends={n: ("prise", 1.0) for n in ENDS}, twist=6, s=1.03),
                  fr(crete=1, coeur=2, ends={n: ("prise", 1.0) for n in ENDS}, twist=9, s=1.05),
                  fr(crete=1, coeur=2, ends={n: ("prise", 1.0) for n in ENDS}, twist=9, s=1.05, dx=tremble(3, 4))]
        serre = [fr(crete=1, coeur=2, ends={n: ("serré", 0.4 + 0.2 * i) for n in ENDS}, twist=9 - 6 * i, s=0.96 - 0.01 * i, sy=0.93,
                    phase=0.2 * i, add=aspiration(C, i, 40) + (anneau(C, 34 + 6 * i, 28 + 5 * i, a0=190, a1=350) if i < 2 else []))
                 for i in range(4)]
        recover = [fr(coeur=1, s=1.02, sy=0.97, ends={n: ("prise", 0.3) for n in ENDS}), fr(s=1.01, sy=0.99), fr()]
        roar = [fr(), fr(crete=0.6, ends={n: ("levé", 0.5) for n in ENDS}, s=1.03),
                fr(crete=1, coeur=2, ends={n: ("levé", 1.0) for n in ENDS}, s=1.07, add=anneau(C, 32, 28, a0=180, a1=360)),
                fr(crete=1, coeur=2, ends={n: ("levé", 1.0) for n in ENDS}, s=1.07, dx=1, add=anneau(C, 38, 33, a0=180, a1=360)),
                fr(crete=0.6, coeur=1, ends={n: ("levé", 0.5) for n in ENDS}, s=1.03), fr()]
        hurt = [fr(dx=-2, coeur="h", s=0.96, roll=-5, add=eclats(STONE[1], [(40, 50), (74, 52)])), fr(dx=-1, roll=-2)]
        dull = {("boule",): STONE[3], "chair": FLESH[3]}
        loose = lambda k: [(tuple("tresse%d" % (j + 1) for j in range(8)), chain(move(0, 3 * k), scale((56, 93), 1 + 0.05 * k, 1.0))),  # noqa: E731
                           (("effilochure",), move(0, 2 * k))]
        half = lambda k: [Moitie((58, 40), (54, 96), -8 * k, -1, about=(50, 94), dy=k),  # noqa: E731
                          Moitie((58, 40), (54, 96), 8 * k, about=(62, 94), dy=k)]
        flat = {n: ("serré", 1.0) for n in ENDS}
        death = [fr(dx=-2, coeur="h", add=[fente([(57, 50), (58, 70), (55, 92)], CREUX)]),
                 fr(coeur=-1, cols=dull, moves=loose(1), ends=flat, add=[fente([(57, 50), (58, 70), (55, 92)], CREUX)]),
                 fr(coeur=-2, cols=dull, moves=loose(2), ends=flat, cut=half(1)),
                 fr(coeur=-2, cols=dull, moves=loose(3), ends=flat, cut=half(2)),
                 fr(coeur=-2, cols=dull, moves=loose(4), ends=flat, cut=half(3), keep={"*": 0.5}),
                 self.vide(poussiere(STONE[2], [(36, 95), (50, 95), (64, 95), (78, 95)])
                           + [Tm(1, THREADS[n], [(22 + 9 * i, 94 - (i % 2)), (28 + 9 * i, 94 - ((i + 1) % 2))], "fil") for i, n in enumerate(ORDER)])]
        return [
            clip("idle", idle, durations=[0.3, 0.1, 0.14, 0.1, 0.3, 0.35]),
            clip("walk", walk, fps=7),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.12], events=[(0, "hit")]),
            clip("telegraph_roule", troule, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("roule", roule, fps=14, loop=True, events=[(0, "hit")]),
            clip("telegraph_fouet", tfouet, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("fouet", fouet, durations=[0.06, 0.08, 0.1, 0.12], events=[(0, "fire")]),
            clip("telegraph_serre", tserre, durations=[0.14, 0.16, 0.16, 0.17]),
            clip("serre", serre, fps=10, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.2, 0.24, 0.26]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.2, 0.3], loop=False),
        ]


emit(GrandNoeud, __name__)
