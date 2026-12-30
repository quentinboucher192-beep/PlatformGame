"""Outremonde, la Cité des engrenages: the Sarabande (64x52, box 30x24), a cast-iron swing that goes, comes back, then stops.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/sarabande.md (the drawing below is its « DESSIN » as it is).
A curved steel cradle that rocks on its belly (rear horn high, front horn low with its enamel shoe), a brass beam that joins them
askew and sticks out behind (the comb sits at its rear end), and under it a heavy brass ingot hung from two short straps, with
daylight all round: the ingot carries the heart and TELLS the side she will leave for (it swings back before she goes).
The rocker turns round the point of its belly that touches the ground; the ingot never turns with it (it hangs): it only slides.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
berceau, une lame d'acier cintrée : corne arrière haute, ventre au sol, corne avant basse : T4 #384353 11,27 11,38 16,46 24,50 35,50 43,46 48,39 49,33
arête du berceau : T1 #8393a8 12,29 13,39 18,46 25,49 35,49 42,45
lueur du réverbère : T1 #e8b878 9,27 9,38 14,46
bout de la corne avant, un sabot d'émail : P #9d978c 45,36 45,29 53,28 52,37
bord clair de l'émail : T1 #cbc6ba 46,29 52,28
fêlure de l'émail : T1 #4a443f 49,30 48,34
traverse, une barre de laiton qui dépasse derrière : T2 #a3854b 5,24 48,29
bord clair de la traverse : T1 #c4a868 6,23 46,28
sangle arrière : T1 #8c7561 23,26 23,31
sangle avant : T1 #8c7561 37,28 37,32
masse suspendue, un lingot de laiton plus large en bas : P #7d6236 21,30 38,31 41,43 18,44
face éclairée de la masse : P #a3854b 21,30 27,30 25,44 18,44
dessus de la masse : T1 #c4a868 21,30 38,31
crête couchée, lame 1 : T2 #74459a 17,22 7,19
crête couchée, lame 2 : T1 #4c2a66 20,23 13,17
liseré du cœur, losange du haut : P #4a1060 29,33 31,35 29,37 27,35
cœur, losange du haut : P #ea5cff 30,32 32,34 30,36 28,34
centre du losange du haut : P #fbe6ff 30,33 31,34 30,35 29,34
liseré du cœur, losange du bas : P #4a1060 29,39 31,41 29,43 27,41
cœur, losange du bas : P #ea5cff 30,38 32,40 30,42 28,40
centre du losange du bas : P #fbe6ff 30,39 31,40 30,41 29,40
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T2 #a071c4 19,22 15,11 ; lame 2 T1 #74459a 23,23 23,13.
"""

CRADLE = ("berceau", "arête du berceau", "lueur du réverbère")
HORN = ("bout de la corne avant", "bord clair de l'émail", "fêlure de l'émail")
BEAM = ("traverse", "bord clair de la traverse")
STRAPS = ("sangle arrière", "sangle avant")
MASS = ("masse suspendue", "face éclairée de la masse", "dessus de la masse")
HEART = ("liseré du cœur", "cœur", "centre du losange")
REAR_FOOT, FRONT_FOOT = (22, 51), (37, 51)   # where the belly touches the ground when she rocks back / forwards
HEART_C = (30, 37)                           # the middle of the double heart
STRAP_TOP = 29.5                             # the strap points above this row hang on the beam, the others hold the ingot


def rocker(a, foot=None):
    """The rocker turned by `a` degrees: above 0 BACKWARDS (the front horn rises), below 0 forwards; it rolls on its belly."""
    return tourne(foot or (REAR_FOOT if a >= 0 else FRONT_FOOT), -a)


class Sarabande(Bete):
    ID = "sarabande"
    REGION = "cite"
    W, H = 64, 52
    BOX = (15, 28, 45, 52)              # pivot [30, 52]
    DESSIN = DESSIN

    def p(self, a=0.0, m=0, mu=0, pend=0.0, pend_c=(30, 31), foot=None, strap=None, rock=None, mass=None, beam=None,
          dim=False, beam_back=False, moves=(), cols=None, **kw):
        """One frame. a: the rocker tilted (degrees, > 0 backwards: front horn up); m: the ingot moved forwards (< 0: back), mu: down
        (< 0: up); pend: the ingot hanging askew (degrees, round `pend_c`); strap: a point function for the strap ends that hold the
        ingot (default: they follow it); rock / mass / beam: point functions that replace the rocker's, the ingot's, the beam's;
        dim: the heart one tone out (its centres in the body colour); beam_back: the beam drawn first, behind everything (fallen)."""
        R = rock or rocker(a, foot)
        M = mass or enchaine(tourne(pend_c, pend), decale(m, mu))
        hc = M(HEART_C)                                    # the heart slides with the ingot, never turns (two standing diamonds)
        H = decale(entier(hc[0] - HEART_C[0]), entier(hc[1] - HEART_C[1]))
        B = beam or R
        S = strap or M

        def strap_f(q):
            return B(q) if q[1] < STRAP_TOP else S(q)
        marks = list(self.MARKS)
        if a or beam or rock:
            # moved, the beam's light edge is laid 1 px above the beam itself (both rounded alike: never a gap between them)
            at = next(i for i, mk in enumerate(marks) if mk.label.startswith(BEAM[1]))
            marks[at] = marks[at].copy(pts=[(5, 23), (48, 28)])
            edge = lambda q: (B((q[0], q[1] + 1))[0], B((q[0], q[1] + 1))[1] - 1)  # noqa: E731
        else:
            edge = B
        mv = [(CRADLE + HORN, R), (BEAM[0], B), (BEAM[1], edge), ("crête", B), (STRAPS, strap_f), (MASS, M), (HEART, H)] + list(moves)
        if dim:
            cols = dict(cols or {}, **{"centre du losange": COEUR})
        if beam_back:
            back = [mk for mk in marks if picks(BEAM, 0, mk)]
            marks = back + [mk for mk in marks if mk not in back]
        return self.f(moves=mv, cols=cols, marques=marks, **kw)

    pose = p

    def rangees(self):
        F = self.p
        steel = ACIER[4]

        def traits(n):                   # three steel lines of `n` px behind her, at ground level
            return [Tm(1, steel, [(13 - n + 1, y), (13, y)], "trait de vitesse", nu=True) for y in (47, 49, 51)]

        flash = [Tm(1, CENTRE, [(29, 51), (37, 51)], "éclat sous le ventre", nu=True)]          # 9 px
        spark = [Tm(1, CENTRE, [(22, 51), (24, 51)], "étincelle sous le ventre", nu=True)]      # 3 px
        # rocked back, the beam's rear end would leave the frame: the pose is brought back right by as much (dx)
        back1 = dict(a=8, m=-4, dx=1)
        back2 = dict(a=14, m=-7, mu=-1, dx=3)
        back3 = dict(a=18, m=-8, mu=-1, dx=5)

        def tr(d):                       # the same pose, shivered by 1 px
            return dict(d, dx=d["dx"] + 1)
        fwd = dict(a=-12, m=5)
        # the death: the front strap snaps, the ingot drops into the cradle and tips it 20 degrees forwards
        tip = rocker(-20)
        fallen = enchaine(decale(2, 3), tip)                                   # the ingot at the bottom of the cradle, tipped with it
        hang1 = tourne((23, 31), 14)                                         # the ingot hanging from its rear strap alone
        snap = Tm(1, BOIS[3], [(37, 28), (38, 30)], "sangle cassée", nu=True)
        lie = enchaine(tourne((5, 24), -6.6), decale(-3, 26))                  # the beam fallen flat on the ground, behind it all
        flat = echelle((30, 51), 1.0, 0.6)                                     # the cradle fallen on its flank: seen edge on
        dead = dict(coeur="eteint")
        return [
            clip("idle", [F(), F(coeur="tic", m=1), F(), F(coeur="tac", m=-1)], fps=5),
            clip("walk", [F(a=-5, m=-2), F(a=-5, m=-2, dx=3), F(a=5, m=2, dx=3), F(a=5, m=2)], fps=8,
                 events=[(0, "footstep"), (2, "footstep")]),
            clip("telegraph_va", [F(crete="mi", **back1), F(crete="mi", coeur="gonfle", **back1),
                                  F(crete=1, coeur="gonfle", **back2), F(crete=1, coeur="frappe", **tr(back2))],
                 durations=crans(2, 0.08, 0.32), events=[(0, "sfx:lever"), (2, "sfx:lever")]),
            clip("telegraph_vient", [F(crete=1, **back2), F(crete=1, coeur="chaud", **back2),
                                     F(crete=1, coeur="chaud", **back3), F(crete=1, coeur="frappe", **tr(back3))],
                 durations=crans(2, 0.05, 0.15), events=[(0, "sfx:lever")]),
            clip("attack", [F(crete=1, coeur="frappe", add=flash, **fwd), F(crete=1, coeur="frappe", add=traits(6), **fwd),
                            F(crete=1, coeur="chaud", add=traits(4), **fwd), F(crete=1, coeur="chaud", a=-6, m=5),
                            F(crete=1, coeur="gonfle", a=-6, m=5, add=traits(3)), F(crete=1, m=4)],
                 durations=[0.06, 0.10, 0.14, 0.06, 0.10, 0.14], events=[(0, "fire")]),
            clip("recover", [F(a=6, m=5, crete=1, add=spark), F(a=6, m=5, crete=1),
                             F(m=2, pend=12, pend_c=(23, 31)), F(dim=True)],
                 durations=[0.08, 0.12, 0.40, 0.80]),
            clip("hurt", self.hurt_type(ecaille=(50, 37)), durations=[0.08, 0.14]),
            clip("death", [
                blanchi(F()),
                F(strap=lambda q: (q[0] + 1, q[1])),                                                    # the straps quiver
                F(m=-3, mu=-1, **dead),                                                                 # stopped at the end of its swing: OUT
                F(mass=hang1, hide="sangle avant", add=[snap] + ressort_spiral((37, 26), 10, label="ressort qui jaillit"), **dead),
                F(rock=tip, mass=fallen, hide=STRAPS, add=brin_mou((25, 40), 4, 0, col=BOIS[3], label="sangle molle") + ressort_spiral((37, 26), 6, label="ressort qui retombe"), **dead),
                F(rock=tip, mass=fallen, beam=enchaine(tip, decale(-6, 4)), hide=STRAPS,
                  add=brin_mou((25, 40), 4, 1, col=BOIS[3], label="sangle molle") + ressort_spiral((31, 22), 3, label="ressort qui retombe"), **dead),
                F(rock=flat, mass=decale(11, 7), beam=lie, beam_back=True, hide=STRAPS,
                  add=brin_mou((34, 37), 5, 0, col=BOIS[3], label="sangle molle") + brin_mou((20, 47), 4, 1) + ecailles([(55, 51), (59, 51)]), **dead)],
                 durations=[0.10, 0.10, 0.20, 0.10, 0.10, 0.10, 0.12]),
        ]


emit(Sarabande, __name__)
