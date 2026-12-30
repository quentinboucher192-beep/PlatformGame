"""Outremonde, la Cité des engrenages: the Octrave (120x108, box 22x22), a live toll barrier that drops its striped pole.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/octrave.md (the drawing below is its « DESSIN » as it is).
A narrow brass bollard on one low slab, an open steel cage behind it as a counterweight, and a long tapering pole of enamel with two
steel bands, raised 25 degrees at rest, five wooden slats hanging from it like a curtain (the slats and the low angle keep it from
reading as a gun). The pole turns round its brass eye (37,84); the slats always hang plumb from where they are fixed (or lie folded
against the pole at 80 degrees); in the blow the pole drops as one block, flat, and the slats become a curtain down to the ground.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
contrepoids, une cage d'acier ouverte : quatre barreaux : T2 #5d6b80 6,94 17,90 20,100 9,104 6,94
barreau du milieu : T2 #384353 12,92 14,102
lueur du réverbère sur la cage : T1 #e8b878 5,95 8,104
petit bras : T2 #5d6b80 18,93 36,84
socle, une seule dalle basse : P #4f3c22 21,107 22,103 44,103 45,107
nez de la dalle : T1 #a3854b 22,103 44,103
borne qui porte le cœur, penchée d'1 px vers l'arrière : P #7d6236 24,103 23,89 27,87 33,88 35,103
face éclairée : P #a3854b 24,103 23,89 26,88 28,103
chape du pivot, une tige mince : T2 #384353 32,89 37,84
barre au repos : une perche d'émail de 5 px qui s'effile, levée de 25 degrés : P #9d978c 34,82 37,86 99,57 98,54
bord clair de la barre : T1 #cbc6ba 39,80 96,54
bande d'acier 1 : P #384353 49,75 57,71 59,75 51,79
bande d'acier 2 : P #384353 70,66 78,62 80,66 72,70
lamelle pendante 1 : T2 #8c7561 50,79 50,92
lamelle pendante 2 : T2 #6e5a4a 60,75 60,88
lamelle pendante 3 : T2 #8c7561 70,70 70,82
lamelle pendante 4, cassée plus court : T2 #6e5a4a 80,65 80,72
lamelle pendante 5 : T2 #8c7561 90,61 90,71
fêlure de l'émail : T1 #4a443f 86,62 89,59 92,59
pivot, un œil de laiton : E #c4a868 34,81 40,87
trou du pivot : px #0d0b12 37,84
crête couchée, lame 1 : T2 #74459a 26,87 16,84
crête couchée, lame 2 : T1 #4c2a66 23,90 15,88
liseré du cœur, losange du haut : P #4a1060 28,90 30,93 28,96 26,93
cœur, losange du haut : P #ea5cff 29,89 31,92 29,95 27,92
centre du losange du haut : P #fbe6ff 29,91 30,92 29,93 28,92
liseré du cœur, losange du bas : P #4a1060 28,97 30,100 28,103 26,100
cœur, losange du bas : P #ea5cff 29,96 31,99 29,102 27,99
centre du losange du bas : P #fbe6ff 29,98 30,99 29,100 28,99
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 27,87 23,75 ; lame 2 T1 #74459a 24,88 15,77.
"""

SOL = 107                                 # the lowest row of the drawing (the ground is y 108)
PIVOT = (37.0, 84.0)                      # the brass eye the pole turns round
REPOS = 25.0                              # the pole's angle at rest, in degrees above the horizontal
BAR = ("barre au repos", "bord clair de la barre", "bande d'acier", "fêlure de l'émail")
CAGE = ("contrepoids", "barreau du milieu", "lueur du réverbère sur la cage")
EYE = ("pivot, un œil", "trou du pivot")
LAMES = ["lamelle pendante %d" % k for k in range(1, 6)]
# where each slat is fixed on the pole's underside, its length, its colour (the fiche's)
FIX = [((50, 79), 13, BOIS[3]), ((60, 75), 13, BOIS[2]), ((70, 70), 12, BOIS[3]), ((80, 65), 7, BOIS[2]), ((90, 61), 10, BOIS[3])]
BORNE = ("borne qui porte", "face éclairée", "chape du pivot", "pivot, un œil", "trou du pivot", "crête", "cœur", "liseré du cœur",
         "centre du losange")


def angle_de(a):
    """The point function that turns the pole from its rest (25 degrees) to `a` degrees above the horizontal."""
    return tourne(PIVOT, REPOS - a)


def cage_dy(a):
    """How far the counterweight goes when the pole is lower than at rest: up, 10 px for the pole flat (in proportion between)."""
    return -entier((REPOS - a) / REPOS * 10.0) if a < REPOS else 0


def pole(a, swing=0, rabat=False, cage=None, tremble=0):
    """The moves of a frame whose pole stands at `a` degrees: the pole turned round its eye, each slat fixed where the pole carries it
    and hanging plumb (`swing`: its foot moved by that many px; `rabat`: folded against the pole), the counterweight and its small arm
    sunk or raised; `tremble`: the tip of the pole 1 px higher (death)."""
    rot = angle_de(a)
    if tremble:
        rot = enchaine(rot, selon_x(40, 99, 0, 0, 0, -tremble))
    mv = [(BAR, rot)]
    ux, uy = math.cos(math.radians(a)), -math.sin(math.radians(a))
    for name, ((fx, fy), ln, _) in zip(LAMES, FIX):
        top = rot((fx, fy))
        if rabat:   # laid along the pole, towards the eye, 2 px off its underside
            foot = (top[0] - ux * ln + 2 * -uy, top[1] - uy * ln + 2 * ux)
        else:
            foot = (top[0] + swing, top[1] + ln)
        mv.append((name, (lambda t, f, y0: (lambda q: t if q[1] <= y0 else f))(top, foot, fy)))
    dy = cage_dy(a) if cage is None else cage
    if dy:
        mv += [(CAGE, decale(0, dy)), ("petit bras", selon_x(18, 36, 0, 0, dy, 0))]
    return mv


def poussiere(x, label="poussière"):
    """A puff of dust #b9b3a6, 5 px wide, at the foot of the curtain."""
    return [Pm(EMAIL[3], [(x, SOL), (x + 4, SOL), (x + 3, SOL - 1), (x + 1, SOL - 1)], label)]


def eclat_sol(x, troue=False, label="éclat"):
    """A flash #fbe6ff of 5 px on the ground; `troue`: its middle gone (the frame after)."""
    if troue:
        return [Px(CENTRE, [(x, SOL - 1), (x + 4, SOL - 1), (x + 1, SOL - 2), (x + 3, SOL - 2)], label, nu=True)]
    return [Tm(1, CENTRE, [(x, SOL - 1), (x + 4, SOL - 1)], label, nu=True), Px(CENTRE, (x + 2, SOL - 2), label, nu=True)]


# the blow: the pole flat, its top at y 87, from x 37 to x 115, the curtain of five slats 9 px wide down to the ground
PERCHE_A_PLAT = [
    Pm(EMAIL[2], [(37, 87), (115, 88), (115, 90), (37, 91)], "perche à plat"),
    Tm(1, EMAIL[4], [(39, 87), (113, 88)], "perche à plat, bord clair"),
    Pm(ACIER[1], [(50, 86), (55, 86), (55, 91), (50, 91)], "perche à plat, bande 1"),
    Pm(ACIER[1], [(80, 86), (85, 86), (85, 91), (80, 91)], "perche à plat, bande 2"),
    felure([(100, 90), (103, 88), (107, 88)], "perche à plat, fêlure"),
] + [Pm(BOIS[3] if k % 2 == 0 else BOIS[2], [(x0, 92), (x0 + 8, 92), (x0 + 8, SOL), (x0, SOL)], "rideau, lamelle %d" % (k + 1))
     for k, x0 in enumerate((41, 56, 71, 86, 101))]

# the pole broken at its second band (death): the part held by the eye, and the end with three slats
INNER = [Pm(EMAIL[2], [(34, 82), (37, 86), (70, 71), (68, 67)], "perche, morceau tenu"),
         Tm(1, EMAIL[4], [(39, 80), (66, 68)], "perche, morceau tenu, bord clair"),
         Pm(ACIER[1], [(49, 75), (57, 71), (59, 75), (51, 79)], "perche, morceau tenu, bande")]
OUTER = [Pm(EMAIL[2], [(72, 66), (74, 70), (99, 57), (98, 54)], "bout de perche"),
         Tm(1, EMAIL[4], [(73, 65), (96, 54)], "bout de perche, bord clair"),
         Pm(ACIER[1], [(72, 66), (78, 62), (80, 66), (74, 70)], "bout de perche, bande cassée"),
         felure([(86, 62), (89, 59), (92, 59)], "bout de perche, fêlure")]


def lamelles_de(fixes, f, swing=0, label="lamelle"):
    """Slats (index, ...) fixed under a pole piece moved by the point function `f`, hanging plumb."""
    out = []
    for k in fixes:
        (fx, fy), ln, col = FIX[k]
        tx, ty = f((fx, fy))
        out.append(Tm(2, col, [(tx, ty), (tx + swing, ty + ln)], "%s %d" % (label, k + 1)))
    return out


def a_terre(marks, deg, c, label, left=None, right=None, bas=SOL - 1):
    """A piece fallen on the ground: its marks turned by `deg` round `c`, then moved so that their lowest row is `bas` and their leftmost
    column `left` (or their rightmost `right`). New marks, labelled `label` (never the labels of the standing piece: a hide would take
    them too)."""
    turned = piece_a_plat(marks, c, deg, c, label)
    xs = [q[0] for m in turned for q in m.pts]
    ys = [q[1] + (m.w - 1 if m.kind == "T" else 0) for m in turned for q in m.pts]
    dx = (left - min(xs)) if left is not None else (right - max(xs)) if right is not None else 0
    return [m.copy(pts=[(x + dx, y + bas - max(ys)) for x, y in m.pts]) for m in turned]


class Octrave(Bete):
    ID = "octrave"
    REGION = "cite"
    W, H = 120, 108
    BOX = (22, 86, 44, 108)               # pivot [33, 108]
    DESSIN = DESSIN

    def avec(self, pieces, sans=()):
        """The fiche's marks with `pieces` drawn in place of the pole and its slats (before the eye, the comb and the heart); the
        marks picked by `sans` left out."""
        out = []
        for i, m in enumerate(self.MARKS):
            if m.label.startswith("barre au repos"):
                out += list(pieces)
            if picks(BAR + tuple(LAMES), i, m) or (sans and picks(sans, i, m)):
                continue
            out.append(m)
        return out

    def rangees(self):
        F = self.f
        P = pole
        hide_pole = BAR + tuple(LAMES)
        drop = [(EYE, decale(0, 4)), ("chape du pivot", lambda q: (q[0], q[1] + 4 * (q[0] > 34)))]   # the eye drops with the pole
        flat = dict(crete=1)
        up10 = [(CAGE, decale(0, -10)), ("petit bras", selon_x(18, 36, 0, 0, -10, 0))]
        dead = dict(coeur="eteint")
        brk = (71.0, 68.0)                                                             # where the pole breaks
        sag = tourne(brk, 6)
        fall = enchaine(tourne(brk, 50), decale(8, 22))
        moved = lambda marks, f: [m.copy(pts=[f(q) for q in m.pts]) for m in marks]  # noqa: E731
        held = INNER + lamelles_de((0, 1), lambda q: q)
        outer_ground = a_terre(OUTER, 25, (73, 70), "bout de perche à terre", right=113, bas=104)
        laths_ground = [Tm(2, FIX[2][2], [(84, 106), (95, 106)], "lamelle à terre 3"),
                        Tm(2, FIX[3][2], [(99, 106), (105, 106)], "lamelle à terre 4"),
                        Tm(2, FIX[4][2], [(115, 104), (116, 96)], "lamelle à terre 5")]
        cage = [m for m in self.MARKS if m.label.startswith(CAGE)]
        cage_flat = a_terre(cage, -28, (9, 105), "cage tombée", left=3)
        inner_ground = a_terre(INNER, 25, (37, 86), "perche à terre", left=47, bas=105)
        lean = [(BORNE, lambda q: (q[0] + 3 * max(0.0, 103 - q[1]) / 20.0, q[1]))]
        nocage = tuple(CAGE) + ("petit bras",)
        return [
            clip("idle", [F(), F(coeur="tic", moves=P(REPOS, swing=1)), F(), F(coeur="tac", moves=P(REPOS, cage=1))], fps=4),
            clip("walk", [F(dx=-1, moves=[("socle", decale(3, 0)), ("nez de la dalle", decale(3, 0))] + P(REPOS, swing=-2)),
                          F(dx=2, moves=P(REPOS + 1, swing=-1)), F(dx=2, moves=P(REPOS + 1, swing=-1)),
                          F(dx=2, moves=P(REPOS, swing=1))], fps=8, events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph", [F(moves=P(45, cage=1), crete="mi"), F(moves=P(45, cage=1), crete="mi", coeur="gonfle"),
                               F(moves=P(63, cage=2), crete="mi", coeur="gonfle"), F(moves=P(63, cage=2), crete=1, coeur="chaud"),
                               F(moves=P(80, rabat=True, cage=2), crete=1, coeur="chaud"),
                               F(moves=P(80, rabat=True, cage=2), crete=1, coeur="frappe", dx=1)],
                 durations=crans(3, 0.10, 0.30), events=[(0, "sfx:lever"), (2, "sfx:lever"), (4, "sfx:lever")]),
            clip("attack", [F(moves=drop + up10, coeur="frappe", marques=self.avec(PERCHE_A_PLAT), add=eclat_sol(50) + eclat_sol(65) + eclat_sol(95), **flat),
                            F(moves=drop + up10, coeur="frappe", marques=self.avec(PERCHE_A_PLAT), add=eclat_sol(50, True) + eclat_sol(65, True) +
                              eclat_sol(95, True) + poussiere(35) + poussiere(110), **flat),
                            F(moves=drop + up10, coeur="chaud", marques=self.avec(PERCHE_A_PLAT), add=poussiere(35) + poussiere(110), **flat),
                            F(moves=drop + up10, coeur="chaud", dx=1, marques=self.avec(PERCHE_A_PLAT), **flat)],
                 durations=[0.04, 0.10, 0.20, 0.26], events=[(0, "fire")]),
            clip("recover", [F(moves=P(8), crete=1), F(moves=P(14), crete=1), F(moves=P(20), crete="mi"), F(moves=P(REPOS))],
                 durations=[0.20, 0.20, 0.20, 0.20]),
            clip("hurt", self.hurt_type(ecaille=(62, 73)), durations=[0.08, 0.14]),
            clip("death", [blanchi(F()), F(moves=P(REPOS, tremble=1)), F(moves=P(REPOS, tremble=1), **dead),
                           F(marques=self.avec(held + moved(OUTER, sag) + lamelles_de((2, 3, 4), sag)),     # broken at band 2
                             add=ressort_spiral((70, 67), 10, label="ressort de la cassure"), **dead),
                           F(marques=self.avec(held + moved(OUTER, fall) + lamelles_de((2, 3, 4), fall)),   # the end falls in front
                             add=ressort_spiral((70, 67), 5, label="ressort de la cassure"), **dead),
                           F(marques=self.avec(held + outer_ground + laths_ground, sans=nocage), under=cage_flat,
                             add=brin_mou((70, 67), 4, 0), **dead),                                           # the cage falls behind
                           F(marques=self.avec(inner_ground + outer_ground + laths_ground, sans=nocage), under=cage_flat, moves=lean,
                             add=brin_mou((38, 83), 5, 1) + ecailles([(49, 107), (62, 107), (110, 107), (17, 107)]), **dead)],
                 durations=[0.10, 0.10, 0.20, 0.10, 0.10, 0.10, 0.12]),
        ]


emit(Octrave, __name__)
