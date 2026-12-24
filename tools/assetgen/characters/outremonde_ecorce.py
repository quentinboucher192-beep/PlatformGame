"""Outremonde, les Racines suspendues (second wave « à rôle »): L'Écorcé (166x106, box 56x60), the room boss « Le champion »: a pale
trunk leaning with all its weight against a palisade door of bark it carries in front; in its BACK, a ball of amber sunk in a dark wound,
the only place to strike; three short leaves along the spine. One band of wax across the door (with two drips) says « bullets, Waves and
blasts slide on it; only the charged Shot pierces it ». Its marks are those of its fiche (atelier_outremonde/racines_roles/fiches/
ecorce.md), drawn as they are by the kit om_kit_racines2."""
import math

from om_kit_racines2 import *  # noqa: F401,F403

DESSIN = """
P #2b1d1a 34,100 38,86 46,76 62,80 58,92 64,100 [racine arrière]
P #2b1d1a 12,100 22,92 40,84 48,90 34,96 28,100 [racine traînante]
P #2b1d1a 62,100 63,88 74,84 79,92 84,100 [pied avant]
P #e9e2c4 40,92 42,72 46,52 55,34 65,22 77,17 86,23 84,36 77,52 75,74 78,92 58,95 [fût courbé, bois d'aubier nu]
T2 #c49a6c 49,88 50,70 55,50 67,30 [fibre arrière]
T2 #cfe8c0 64,90 64,70 68,50 78,28 [fibre avant]
E #2b1d1a 38,48 62,74 [plaie du dos]
E #8a4a1c 40,50 60,72 [logement du coeur]
E #e08a2c 41,51 59,71 [coeur]
E #ffc24a 43,53 57,68 [coeur clair]
E #fff2b0 45,55 50,60 [point blanc]
T6 #4a3228 72,38 80,44 88,58 [branche-bras haute]
T6 #4a3228 72,76 80,84 88,82 [branche-bras basse]
P #4a3228 84,50 87,38 92,45 97,34 103,44 109,37 111,52 112,71 111,89 109,100 88,100 86,83 85,65 [grande porte d'écorce]
P #6e4b36 85,51 88,42 93,48 97,38 99,50 99,72 99,99 89,99 87,83 86,65 [face éclairée]
T2 #2b1d1a 93,47 93,98 [joint de planche]
T2 #2b1d1a 103,46 103,98 [joint de planche]
T2 #e9e2c4 87,73 111,72 [bande de cire]
T2 #e9e2c4 97,74 97,82 [coulure de cire]
T2 #e9e2c4 107,73 107,79 [coulure de cire]
P #1f6b45 56,42 50,37 42,37 44,43 52,47 [crête : feuille couchée 1]
P #2f9a5c 64,30 57,25 47,25 51,32 59,36 [crête : feuille couchée 2]
P #6fd58a 76,20 69,9 59,5 61,13 67,24 [crête : feuille couchée 3]
P #b9f5a8 72,17 67,10 61,7 65,14 [éclat de la crête]
"""

MARKS = lis(DESSIN)
ROOTS = ("racine arrière", "racine traînante")
FOOT = "pied avant"
HEART = ("plaie du dos", "logement du coeur", "coeur", "coeur clair", "point blanc")
CREST = ("crête", "éclat de la crête")
FIBRES = ("fibre arrière", "fibre avant")
TRUNK = ("fût courbé",) + FIBRES + HEART + CREST
ARMS = ("branche-bras haute", "branche-bras basse")
DOOR = ("grande porte d'écorce", "face éclairée", "joint de planche", "bande de cire", "coulure de cire")
JOINTS = "joint de planche"
DOOR_FOOT, TRUNK_FOOT = (109.0, 100.0), (60.0, 100.0)
GOLD, PALE, PINK, AMBER = "#ffc24a", "#fff2b0", "#ff7cc0", "#e08a2c"
LEAF_BASES = {"crête : feuille couchée 1": (54, 45), "crête : feuille couchée 2": (62, 34), "crête : feuille couchée 3": (71, 23)}


def _erect():
    """The three leaves raised by 40 degrees round their base and 8 pixels longer, fanned; the top one stops at y 1."""
    out = {}
    for m in MARKS:
        if m.label in LEAF_BASES:
            b = LEAF_BASES[m.label]
            tip = min(m.pts, key=lambda q: q[1] - q[0] * 0.01)
            d = math.hypot(tip[0] - b[0], tip[1] - b[1])
            k = (d + 8) / d
            f = chain(scale(b, k), turn(b, 40))
            pts = [f(q) for q in m.pts]
            top = min(q[1] for q in pts)
            if top < 1:                                  # the fan's top at y 1, never above
                pts = [(x, b[1] + (y - b[1]) * (b[1] - 1) / (b[1] - top)) for x, y in pts]
            out[m.label] = pts
    leaf3 = out["crête : feuille couchée 3"]
    m3 = next(m for m in MARKS if m.label == "crête : feuille couchée 3")
    glint = next(m for m in MARKS if m.label == "éclat de la crête")
    # the glint keeps its place inside the third leaf: each of its points as the mix of the leaf's points it was closest to
    out["éclat de la crête"] = [leaf3[min(range(len(m3.pts)), key=lambda i: (m3.pts[i][0] - q[0]) ** 2 + (m3.pts[i][1] - q[1]) ** 2)]
                                for q in glint.pts]
    out["éclat de la crête"] = [mix([a], [b], 0.65)[0] for a, b in zip(out["éclat de la crête"], [LEAF_BASES["crête : feuille couchée 3"]] * 4)]
    return out


def body(ft=None, fd=None, trunk=True, door=True):
    """The moves of the trunk (point function `ft`) and of the door (`fd`), the two arms following: their roots with the trunk, their
    hands with the door, their elbows half way."""
    ft = ft or (lambda q: q)
    fd = fd or (lambda q: q)

    def arm(q):
        if q[0] <= 74:
            return ft(q)
        if q[0] >= 86:
            return fd(q)
        a, b = ft(q), fd(q)
        return ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    out = [(ARMS, arm)]
    if trunk:
        out.append((TRUNK, ft))
    if door:
        out.append((DOOR, fd))
    return out


def veins(col):
    """Veins of light from the heart down to the roots."""
    return [Tm(1, col, [(46, 72), (44, 84), (36, 92), (24, 97)], "veine"), Tm(1, col, [(52, 73), (52, 84), (48, 94)], "veine"),
            Tm(1, col, [(58, 72), (64, 84), (70, 94)], "veine")]


def lying_door():
    """The door fallen flat in front, its three points to the right."""
    return [Pm("#4a3228", [(88, 100), (90, 88), (150, 87), (158, 89), (152, 92), (160, 94), (153, 97), (156, 100)], "porte à plat"),
            Pm("#6e4b36", [(90, 99), (91, 94), (151, 94), (151, 99)], "porte à plat"),
            Tm(2, "#2b1d1a", [(92, 92), (148, 91)], "porte à plat"), Tm(2, "#e9e2c4", [(124, 88), (124, 99)], "porte à plat")]


def blade(x0, w, col="#e9e2c4", label="lame"):
    """A blade of the split trunk lying on the ground."""
    return Pm(col, [(x0, 100), (x0 + 3, 95), (x0 + w, 94), (x0 + w + 2, 100)], label)


class Ecorce(Bete):
    ID = "ecorce"
    W, H = 166, 106                    # the fiche's 144x104 widened: its door leans 15 degrees when it charges and falls flat in front
    BOX = (48, 44, 104, 104)           # the fiche's box (x 46..102, y 40..100) moved with the drawing: pivot [76, 104]
    SHIFT = (2, 4)
    MARKS = MARKS
    COEUR = ("logement du coeur", "coeur clair", "point blanc")   # its ring (« coeur », #e08a2c) stays; n2 covers it
    CRETE = _erect()

    def rangees(self):
        F = self.f
        up = lambda px: body(move(0, -px), door=False)  # noqa: E731
        idle = [F(), F(moves=up(1), coeur=1), F(moves=up(2)), F(moves=[(CREST, move(0, 1))], coeur=1), F(moves=up(1)), F(),
                F(moves=body(fd=move(0, -1), trunk=False)), F()]
        D = lambda dx, dy=0.0: move(dx, dy)  # noqa: E731
        walk = [F(moves=body(fd=D(-1, -2), trunk=False)),
                F(moves=body(fd=D(3), trunk=False)),
                F(moves=body(fd=D(3), trunk=False) + [(FOOT, move(4, 0))]),
                F(moves=body(D(2), D(1)) + [(FOOT, move(2, 0))]),
                F(moves=body(fd=D(-1, -2), trunk=False)),
                F(moves=body(fd=D(3), trunk=False)),
                F(moves=body(fd=D(3), trunk=False) + [(ROOTS, move(6, 0))]),
                F(moves=body(D(2), D(1)) + [(ROOTS, move(2, 0))])]
        lean8 = turn(DOOR_FOOT, 8)
        tb = [F(moves=body(D(-4), door=True)),
              F(moves=body(D(-8)), coeur=1),
              F(moves=body(D(-8)) + [("racine arrière", scale((50, 100), 0.92, 1))], coeur=1, crete=0.5),
              F(moves=body(D(-8)) + [("racine arrière", scale((50, 100), 0.92, 1))], coeur=2, crete=1, cols={JOINTS: GOLD}),
              F(moves=body(D(-8), lean8) + [("racine arrière", scale((50, 100), 0.92, 1))], coeur=2, crete=1, cols={JOINTS: GOLD}),
              F(dx=1, moves=body(D(-8), lean8) + [("racine arrière", scale((50, 100), 0.92, 1))], coeur=2, crete=1, cols={JOINTS: GOLD})]
        charge = turn((74, 100), 15)
        chips = lambda h: [Pm("#96704c", [(118, 99 - h), (120, 97 - h), (122, 99 - h)], "copeau"),  # noqa: E731
                           Pm("#96704c", [(124, 96 - h), (126, 94 - h), (127, 97 - h)], "copeau")]
        drag = [(ROOTS, move(-8, 0))]
        alt = [(ROOTS, move(-4, 0)), (FOOT, move(-3, 0))]
        belier = [F(moves=body(charge, charge) + drag, coeur=1, crete=1),
                  F(moves=body(charge, charge) + drag, coeur=1, crete=1, add=chips(0)),
                  F(moves=body(charge, charge) + alt, coeur=1, crete=1),
                  F(dy=-1, moves=body(charge, charge) + drag, coeur=1, crete=1),
                  F(moves=body(charge, charge) + drag, coeur=1, crete=1, add=chips(4)),
                  F(moves=body(charge, charge) + alt, coeur=1, crete=1)]
        lift = lambda h: body(fd=D(-3, -h), trunk=False)  # noqa: E731
        tc = [F(moves=lift(0), coeur=1), F(moves=lift(6), coeur=1), F(moves=lift(14), coeur=1, crete=0.5), F(moves=lift(18), coeur=2, crete=1),
              F(moves=lift(18), coeur=2, crete=1, cols={JOINTS: GOLD}), F(dx=1, moves=lift(18), coeur=2, crete=1, cols={JOINTS: GOLD})]
        splinters = [eclat("#96704c", (84, 100), 0.3, 3), eclat("#6e4b36", (114, 100), -0.4, 3)]
        claque = [F(moves=lift(9), coeur=2, crete=1),
                  F(moves=body(fd=scale((100, 100), 1, 0.955), trunk=False), coeur=2, crete=1, add=splinters),
                  F(moves=body(D(4)), coeur=1, crete=0.6),
                  F(crete=0.3)]
        basket = [(CREST, scale((62, 36), 1, 0.85))]
        drupe = lambda x, y: Em(AMBER, x, y, x + 4, y + 4, "drupe")  # noqa: E731
        bent = (CREST, turn((62, 40), -15))
        tbo = [F(moves=basket, crete=0.3),
               F(moves=basket, crete=0.3, coeur=1, add=[drupe(42, 46), drupe(48, 42), drupe(54, 40)]),
               F(moves=basket, crete=0.3, coeur=1, add=[drupe(48, 28), drupe(55, 22), drupe(62, 16)]),
               F(moves=basket + [bent], crete=0.3, coeur=2, cols={JOINTS: GOLD}, add=[drupe(44, 30), drupe(50, 23), drupe(57, 18)]),
               F(dx=1, moves=basket + [bent], crete=0.3, coeur=2, cols={JOINTS: GOLD}, add=[drupe(44, 30), drupe(50, 23), drupe(57, 18)])]
        whip = lambda deg: [(CREST, turn((66, 40), deg))]  # noqa: E731
        bourriche = [F(moves=whip(55), coeur=2, add=[drupe(92, 32), drupe(97, 30), drupe(94, 36)]), F(moves=whip(85), coeur=1),
                     F(moves=whip(30)), F()]
        planted = [(ROOTS, scale((40, 100), 0.9, 1))]
        sunk = [(ROOTS, chain(scale((40, 100), 0.9, 1), scale((40, 100), 1, 0.85)))]
        low = body(D(0, 4), door=False)
        tr = [F(moves=planted), F(moves=sunk, coeur=1), F(moves=sunk + low, coeur=1, crete=0.5), F(moves=sunk + low, coeur=2, crete=0.5, add=veins(GOLD)),
              F(moves=sunk + low, coeur=2, crete=1, add=veins(PALE), cols={JOINTS: GOLD}), F(dx=1, moves=sunk + low, coeur=2, crete=1, add=veins(PALE), cols={JOINTS: GOLD})]
        earth = [Pm("#6e4b36", [(18, 99), (21, 95), (24, 99)], "terre"), Pm("#6e4b36", [(30, 98), (33, 94), (36, 98)], "terre"),
                 Pm("#6e4b36", [(50, 99), (52, 96), (55, 99)], "terre")]
        racines = [F(moves=body(D(0, -3), door=False), coeur=2, crete=1), F(moves=body(D(0, -3), door=False), coeur=1, crete=1, add=earth),
                   F(moves=body(D(0, -2), door=False), coeur=1, crete=0.5), F()]
        leanto = lambda deg: body(turn(TRUNK_FOOT, deg), door=False)  # noqa: E731
        drops = [Em(GOLD, 33, 60, 35, 62, "goutte d'ambre"), Em(GOLD, 31, 67, 33, 69, "goutte d'ambre"), Em(GOLD, 34, 74, 36, 76, "goutte d'ambre")]
        recover = [F(moves=leanto(13), coeur=2), F(moves=leanto(13), coeur=1), F(moves=leanto(13), coeur=2, add=drops),   # the window: bowed on its door
                   F(moves=leanto(13), coeur=1), F(moves=leanto(6)), F()]
        pink = {FIBRES: PINK}
        spread = [(ROOTS, move(-6, 0)), (FOOT, move(4, 0))]
        roar = [F(moves=body(fd=D(2), trunk=False)),
                F(moves=body(turn(TRUNK_FOOT, -6), D(2)), coeur=1),
                F(moves=body(turn(TRUNK_FOOT, -6), D(2)), coeur=1, crete=1),
                F(moves=body(turn(TRUNK_FOOT, -6), D(2)), coeur=2, crete=1, cols={FIBRES: GOLD}),
                F(moves=body(turn(TRUNK_FOOT, -6), D(2)), coeur=2, crete=1, cols=pink),
                F(moves=body(turn(TRUNK_FOOT, -6), D(2)) + spread, coeur=2, crete=1, cols=pink),
                F(dx=1, moves=body(turn(TRUNK_FOOT, -6), D(2)) + spread, coeur=2, crete=1, cols=pink),
                F(cols=pink)]
        hurt = [F(moves=body(D(2), door=False), add=[Pm(PALE, [(36, 58), (33, 61), (36, 64)], "éclat")]), F()]
        # death: the back cracks, the arms let go, the door leans and falls flat, the trunk kneels, splits in three blades, lies down
        out1, out2 = {"coeur": "#8a4a1c"}, {"coeur": "#4a3228"}
        limp = [Tm(6, "#4a3228", [(72, 38), (77, 50), (79, 62)], "bras lâché"), Tm(6, "#4a3228", [(72, 76), (76, 86), (77, 96)], "bras lâché")]
        crack = fente([(56, 30), (50, 42), (46, 50)], w=2)
        kneel = (TRUNK, chain(turn(TRUNK_FOOT, 6), scale(TRUNK_FOOT, 1, 0.85)))
        axis = ((52, 100), (70, 18))                     # the trunk's grain: the two cracks that make three blades run along it
        l1 = ((axis[0][0] - 6, 100), (axis[1][0] - 6, 18))
        l2 = ((axis[0][0] + 7, 100), (axis[1][0] + 7, 18))
        rest_of = F(coeur=-2, cols=out2, hide=TRUNK + ARMS + DOOR, add=lying_door())
        trunk_only = dict(coeur=-2, cols=out2, hide=ROOTS + (FOOT,) + ARMS + DOOR, moves=[kneel])
        blades = [F(cut=Moitie(*l1, -10, 1, about=(44, 98), dx=-3), **trunk_only),
                  F(cut=Moitie(*l1, 0, -1, also=[(l2[0], l2[1], 1)]), **trunk_only),
                  F(cut=Moitie(*l2, 9, -1, about=(62, 98), dx=3), **trunk_only)]
        leaves = [Pm("#1f6b45", [(30, 100), (36, 97), (42, 100)], "feuille tombée"), Pm("#2f9a5c", [(66, 100), (72, 97), (78, 100)], "feuille tombée"),
                  Pm("#6fd58a", [(150, 86), (155, 83), (160, 86)], "feuille tombée")]
        death = [F(coeur=2, add=[crack]),
                 F(coeur=-1, cols=out1, hide=ARMS, add=[crack] + limp, moves=[(DOOR, turn(DOOR_FOOT, 2))]),
                 F(coeur=-1, cols=out1, hide=ARMS, add=[crack] + limp, moves=[(DOOR, turn(DOOR_FOOT, 14))]),
                 F(coeur=-2, cols=out2, hide=ARMS + DOOR, add=[crack] + limp + lying_door()),
                 F(coeur=-2, cols=out2, hide=ARMS + DOOR, add=[crack] + limp + lying_door(), moves=[kneel]),
                 over(rest_of, *blades),
                 self.vide([m for m in MARKS if m.label in ROOTS] + lying_door() + [blade(14, 30), blade(46, 34, "#cfe8c0"), blade(36, 24, "#c49a6c")] + leaves),
                 self.vide(lying_door() + [blade(20, 30), blade(52, 30, "#cfe8c0")])]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(1, "footstep"), (5, "footstep")]),
            clip("telegraph_belier", tb, durations=[0.13, 0.14, 0.14, 0.14, 0.15, 0.15]),
            clip("belier", belier, fps=12, loop=True),
            clip("telegraph_claque", tc, durations=[0.14, 0.15, 0.15, 0.15, 0.15, 0.16]),
            clip("claque", claque, durations=[0.05, 0.08, 0.08, 0.09], events=[(1, "hit")]),
            clip("telegraph_bourriche", tbo, durations=[0.15, 0.16, 0.16, 0.16, 0.17]),
            clip("bourriche", bourriche, durations=[0.05, 0.07, 0.06, 0.07], events=[(0, "hit")]),
            clip("telegraph_racines", tr, durations=[0.15, 0.16, 0.16, 0.16, 0.16, 0.16]),
            clip("racines", racines, durations=[0.06, 0.08, 0.08, 0.08], events=[(0, "hit")]),
            clip("recover", recover, durations=[0.2, 0.25, 0.3, 0.3, 0.3, 0.25]),
            clip("roar", roar, durations=[0.16, 0.18, 0.2, 0.2, 0.22, 0.22, 0.22, 0.2]),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.1, 0.11, 0.11, 0.12, 0.12, 0.12, 0.12]),
        ]


emit(Ecorce, __name__)
