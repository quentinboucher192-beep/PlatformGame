"""Outremonde, la Cité des engrenages: the Pavane (56x72, box 20x30), a paver's rammer that strikes the ground every four beats.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/pavane.md (the drawing below is its « DESSIN » as it is).
A T: a heavy wide steel shoe, a tall thin brass shaft that rises in it by notches, a steel cross-bar with two UNEQUAL arms from which
two wooden handles of different lengths hang (two curved handles near the shaft made a teapot; two equal arms would make a scale).
No head: the double heart sits halfway up, in the dark brass nut; the comb of three blades lies under the cross-bar and stands above it.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
fût, une hampe haute et mince : P #7d6236 23,62 24,28 30,28 32,62
face éclairée du fût : P #a3854b 23,62 24,28 26,28 26,62
lueur du réverbère : T1 #e8b878 23,60 24,30
noix qui porte le cœur, à mi-hauteur du fût : P #4f3c22 21,58 21,44 25,41 32,41 35,45 34,58
dessus de la noix : T1 #a3854b 21,44 25,41 32,41
traverse d'acier, deux bras inégaux, elle penche vers l'avant : T4 #5d6b80 9,27 40,30
arête de la traverse : T1 #a9b6c6 9,25 40,28
poignée arrière, longue, en bois sombre : P #6e5a4a 5,26 10,26 11,38 7,39
poignée avant, courte : P #6e5a4a 39,29 44,30 44,37 40,37
sabot, un bloc d'acier plus large en bas : P #384353 14,71 15,63 20,60 35,60 39,63 40,71
dessus du sabot : P #5d6b80 15,64 20,60 35,60 39,64
semelle d'émail : T1 #b9b3a6 15,71 39,71
fêlure de la semelle : T1 #4a443f 30,71 32,69
crête couchée, lame 1 : T2 #74459a 30,32 38,35
crête couchée, lame 2 : T1 #4c2a66 30,35 37,39
crête couchée, lame 3 : T1 #4c2a66 31,38 36,42
liseré du cœur, losange du haut : P #4a1060 27,44 29,47 27,50 25,47
cœur, losange du haut : P #ea5cff 28,43 30,46 28,49 26,46
centre du losange du haut : P #fbe6ff 28,45 29,46 28,47 27,46
liseré du cœur, losange du bas : P #4a1060 27,53 29,56 27,59 25,56
cœur, losange du bas : P #ea5cff 28,52 30,55 28,58 26,55
centre du losange du bas : P #fbe6ff 28,54 29,55 28,56 27,55
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 30,27 34,15 ; lame 2 T1 #74459a 27,26 27,15 ; lame 3 T1 #74459a 23,25 19,17.
"""

SOL = 71                                  # the lowest row of the drawing (the ground is y 72)
FUT = ("fût", "face éclairée du fût", "lueur du réverbère")
NOIX = ("noix", "dessus de la noix")
TRAV = ("traverse d'acier", "arête de la traverse")
ARR, AVA = "poignée arrière", "poignée avant"
SABOT = ("sabot", "dessus du sabot", "semelle d'émail", "fêlure de la semelle")
HEART = ("liseré du cœur", "cœur", "centre du losange")
HAUT = FUT + NOIX + TRAV + (ARR, AVA, "crête") + HEART        # all that rises with the shaft (not the shoe)
TETE_T = TRAV + (ARR, AVA, "crête")                           # the cross-bar, its handles and its comb
CROIX = (27.0, 29.0)                      # where the cross-bar sits on the shaft
ACC_AR, ACC_AV = (8.0, 26.0), (41.0, 30.0)  # where each handle hangs from the cross-bar


def balance(dx, y0):
    """A handle swinging: its points below the row `y0` moved by `dx`."""
    return lambda q: (q[0] + dx, q[1]) if q[1] > y0 else q


def a_terre(marks, deg, c, label, left=None, right=None, bas=SOL):
    """A piece fallen on the ground: turned by `deg` round `c`, then moved so that its lowest row is `bas` and its leftmost column `left`
    (or its rightmost `right`). New marks, labelled `label` (a hide must not take them)."""
    turned = piece_a_plat(marks, c, deg, c, label)
    xs = [q[0] for m in turned for q in m.pts]
    ys = [q[1] + (m.w - 1 if m.kind == "T" else 0) for m in turned for q in m.pts]
    dx = (left - min(xs)) if left is not None else (right - max(xs)) if right is not None else 0
    return [m.copy(pts=[(x + dx, y + bas - max(ys)) for x, y in m.pts]) for m in turned]


def eclat_sol(troue=False, label="éclat du choc"):
    """The flash #fbe6ff of the blow: 24 px along the ground under the sole, two sparks thrown out on each side; `troue`: broken up."""
    if troue:
        return [Tm(1, CENTRE, [(x, SOL), (x + 2, SOL)], label, nu=True) for x in (16, 22, 28, 34)] + \
            [Px(CENTRE, [(9, SOL - 3), (46, SOL - 3)], label, nu=True)]
    return [Tm(1, CENTRE, [(16, SOL), (39, SOL)], label, nu=True),
            Tm(1, CENTRE, [(10, SOL - 1), (12, SOL)], label, nu=True), Tm(1, CENTRE, [(43, SOL), (45, SOL - 1)], label, nu=True)]


class Pavane(Bete):
    ID = "pavane"
    REGION = "cite"
    W, H = 56, 72
    BOX = (17, 42, 37, 72)                # pivot [27, 72]
    DESSIN = DESSIN

    def rangees(self):
        F = self.f
        # the shaft (and all it carries) n px higher in the shoe: the foot of the shaft stays in the shoe (y 60 and below)
        up = lambda n: [(FUT, ou(lambda x, y: y < 60, monte(n))), (HAUT[len(FUT):], monte(n))]  # noqa: E731
        lift_front = [(SABOT, selon_x(14, 40, 0, 0, 0, -2)), (HAUT, monte(1))]
        lift_back = [(SABOT, selon_x(14, 40, 0, 0, -2, 0)), (HAUT, monte(1))]
        tilt = lambda deg: [(TETE_T, tourne(CROIX, deg))]  # noqa: E731
        flat_h = [(ARR, tourne(ACC_AR, -90)), (AVA, tourne(ACC_AV, 90))]       # the handles level, folded in under the bar
        squash = [(SABOT, echelle((27, SOL), 28.0 / 26.0, 9.0 / 11.0))]           # the shoe crushed 2 px, 1 px wider each side
        dead = dict(coeur="eteint")
        shaft = [m for m in self.MARKS if m.label.startswith(FUT + NOIX)]
        bar = [m for m in self.MARKS if m.label.startswith(TRAV + (ARR, AVA))]
        bar_ground = a_terre([m for m in bar if m.label.startswith(TRAV)], 0, CROIX, "traverse à terre", right=50) + \
            a_terre([m for m in bar if m.label.startswith(AVA)], -90, (41, 30), "poignée à terre", left=44)
        shaft_ground = a_terre(shaft, -90, (27, 62), "hampe à terre", left=2)
        nut_slit = [Pm(LAITON[0], [(24, 42), (33, 42), (32, 44), (25, 44)], "noix ouverte")]
        fall_back = [(FUT + NOIX + HEART, tourne((27, 62), -38))]
        return [
            clip("idle", [F(), F(coeur="tic", moves=[(ARR, balance(1, 30))]), F(), F(coeur="tac", moves=[(AVA, balance(1, 32))])], fps=5),
            clip("walk", [F(dx=-1, moves=lift_front), F(dx=1, moves=lift_front + tilt(-3)), F(dx=1),
                          F(dx=-1, moves=lift_back), F(dx=1, moves=lift_back + tilt(3)), F(dx=1)], fps=10,
                 events=[(2, "footstep"), (5, "footstep")]),
            clip("telegraph", [F(moves=up(5), crete="mi"), F(moves=up(5), crete="mi", coeur="gonfle"),
                               F(moves=flat_h + up(10), crete="mi", coeur="gonfle"),
                               F(moves=flat_h + up(10), crete=1, coeur="frappe", dx=1)],
                 durations=crans(2, 0.08, 0.32), events=[(0, "sfx:story_tick"), (2, "sfx:story_tick")]),
            clip("attack", [F(moves=up(-2) + squash, crete=1, coeur="frappe", add=eclat_sol()),
                            F(moves=up(-2) + squash, crete=1, coeur="chaud",
                              add=eclat_sol(True) + [Px(EMAIL[4], [(11, SOL - 9), (44, SOL - 10)], "éclats d'émail qui sautent")]),
                            F(crete=1, coeur="gonfle"), F(crete="mi")],
                 durations=[0.05, 0.10, 0.12, 0.13], events=[(0, "fire")]),
            clip("hurt", self.hurt_type(ecaille=(42, 66)), durations=[0.08, 0.14]),
            clip("death", [blanchi(F()), F(moves=[(HAUT, decale(1, 0))]), F(moves=[(HAUT, decale(1, 0))], **dead),
                           F(add=nut_slit + ressort_spiral((28, 41), 12, label="ressort de la noix"), **dead),          # the nut opens
                           F(moves=[(TETE_T, enchaine(tourne(CROIX, 8), decale(5, 1)))],                                 # the bar slides
                             add=nut_slit + ressort_spiral((28, 41), 8, label="ressort de la noix"), **dead),
                           F(hide=TETE_T, moves=fall_back, under=bar_ground, **dead),                                    # the shaft lies down
                           F(hide=FUT + NOIX + TETE_T + (HEART,), under=shaft_ground + bar_ground,
                             add=brin_mou((27, 59), 5, 1) + ecailles([(3, SOL), (42, SOL), (47, SOL)]), **dead)],
                 durations=[0.10, 0.10, 0.20, 0.10, 0.10, 0.10, 0.12]),
        ]


emit(Pavane, __name__)
