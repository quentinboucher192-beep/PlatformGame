"""Outremonde, la Cité des engrenages: the Quadrille (60x48, box 20x24), an entrance turnstile that throws its studs two by two.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/quadrille.md (the drawing below is its « DESSIN » as it is).
A turnstile set askew: an eight-sided brass hub, four STRAIGHT steel bars ended by a square enamel pad, a low tripod. At rest the cross
is turned 20 degrees and is NEVER straight (it would be a gravestone); when it fires, it straightens but stays UNEQUAL: the pair that
throws is out, the other pair in. It does not move (no walking clip).
The four bars are moved one by one: each turns round the middle of the hub and slides along itself (its root stays in the hub).
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
pied, un trépied bas : patte arrière : P #384353 23,42 13,47 18,47 26,44
patte avant : P #384353 29,42 38,47 33,47 26,44
fût court : P #4f3c22 22,46 23,36 29,36 30,46
lueur du réverbère : T1 #e8b878 22,44 23,38
bras 1, une barre d'acier droite : T3 #5d6b80 25,31 20,18
bout du bras 1, un tampon d'émail carré : P #9d978c 17,14 21,12 24,17 20,19
bras 2, une barre d'acier droite : T3 #8393a8 29,33 46,27
bout du bras 2, un tampon d'émail carré : P #b9b3a6 45,24 49,22 52,27 48,29
bras 3, une barre d'acier droite : T3 #5d6b80 23,35 10,40
bout du bras 3, un tampon d'émail carré : P #9d978c 5,38 9,36 12,41 8,43
bras 4, court, il passe devant le fût : T3 #5d6b80 27,37 30,43
bout du bras 4 : P #726d66 28,42 32,41 34,45 30,46
moyeu de laiton, à huit pans : P #7d6236 19,30 23,27 30,27 33,31 33,37 29,41 23,41 19,37
dessus du moyeu : T1 #c4a868 20,30 23,27 30,27
fêlure du bout avant : T1 #4a443f 47,26 50,28
crête couchée, lame 1 : T1 #74459a 20,37 13,40
crête couchée, lame 2 : T1 #4c2a66 20,39 15,44
liseré du cœur, losange du haut : P #4a1060 25,30 27,32 25,34 23,32
cœur, losange du haut : P #ea5cff 26,29 28,31 26,33 24,31
centre du losange du haut : P #fbe6ff 26,30 27,31 26,32 25,31
liseré du cœur, losange du bas : P #4a1060 25,36 27,38 25,40 23,38
cœur, losange du bas : P #ea5cff 26,35 28,37 26,39 24,37
centre du losange du bas : P #fbe6ff 26,36 27,37 26,38 25,37
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 19,36 8,36 ; lame 2 T1 #74459a 20,39 10,44.
"""

C = (26, 34)                                   # the middle of the hub: the bars turn round it
SOL = 47                                       # the last row of the ground
ARMS = {1: ("bras 1", "bout du bras 1"), 2: ("bras 2", "bout du bras 2", "fêlure du bout avant"),
        3: ("bras 3", "bout du bras 3"), 4: ("bras 4", "bout du bras 4")}
ENDS = {1: (20, 18), 2: (46, 27), 3: (10, 40), 4: (30, 43)}      # the tip of each bar
HUB = ("moyeu de laiton", "dessus du moyeu")
HEART = ("liseré du cœur", "cœur", "centre du losange")


def longueur(k):
    return math.hypot(ENDS[k][0] - C[0], ENDS[k][1] - C[1])


def bras(k, rot=0.0, e=0.0):
    """The bar k (and its pad) turned by `rot` degrees round the hub (clockwise), then slid `e` px along itself (< 0: into the hub);
    its root, inside the hub, stays."""
    t = tourne(C, rot)
    ux, uy = (ENDS[k][0] - C[0]) / longueur(k), (ENDS[k][1] - C[1]) / longueur(k)
    a = math.radians(rot)
    ux, uy = ux * math.cos(a) - uy * math.sin(a), ux * math.sin(a) + uy * math.cos(a)

    def f(q):
        r = t(q)
        if math.hypot(q[0] - C[0], q[1] - C[1]) > 5.5:
            return (r[0] + e * ux, r[1] + e * uy)
        return r
    return f


class Quadrille(Bete):
    ID = "quadrille"
    REGION = "cite"
    W, H = 60, 48
    BOX = (16, 24, 36, 48)              # pivot [26, 48]
    DESSIN = DESSIN

    def __init__(self):
        super().__init__()
        self.by = {m.label: m for m in self.MARKS}

    def marks_of(self, sel):
        return [m for m in self.MARKS if picks(sel, 0, m)]

    def p(self, rot=0.0, e=None, arm=None, hub=None, moves=(), **kw):
        """One frame. rot: the cross turned (degrees); e: {k: slide} of each bar; arm: {k: point function} replacing a bar's move;
        hub: a point function of the hub (its heart slides with its middle, its comb turns with it)."""
        e = e or {}
        mv = []
        for k, sel in ARMS.items():
            f = (arm or {}).get(k) or bras(k, rot, e.get(k, 0.0))
            mv.append((sel, f))
        if hub:
            c = hub(C)
            mv += [(HUB + ("crête",), hub), (HEART, decale(entier(c[0] - C[0]), entier(c[1] - C[1])))]
        return self.f(moves=mv + list(moves), **kw)

    pose = p

    def couche(self, k, deg, x0):
        """The bar k fallen flat on the ground: turned by `deg` round its root, its leftmost point carried to the column x0, its lowest
        on the ground row."""
        sel = ARMS[k]
        root = self.marks_of(sel[0])[0].pts[0]
        t = tourne(root, deg)
        pts = []
        for m in self.marks_of(sel):
            for q in m.pts:
                r = t(q)
                pts.append((r[0] - (m.w // 2 if m.kind == "T" else 0), r[1] + (m.w // 2 if m.kind == "T" else 0)))
        dx, dy = x0 - min(q[0] for q in pts), SOL - max(q[1] for q in pts)
        return enchaine(t, decale(entier(dx), entier(dy)))

    def eclats(self, rot, e, ks, label="éclat du tampon"):
        """A 3-px flash #fbe6ff just beyond the outer face of the pads of the bars `ks` (the pair that throws)."""
        out = []
        for k in ks:
            f = bras(k, rot, e.get(k, 0.0))
            pts = [f(q) for q in self.marks_of(ARMS[k][1])[0].pts]
            tip = f(ENDS[k])
            ux, uy = tip[0] - C[0], tip[1] - C[1]
            if abs(ux) >= abs(uy):           # a bar lying: the flash stands at the end
                x = (max(q[0] for q in pts) + 2) if ux > 0 else (min(q[0] for q in pts) - 2)
                y = entier(tip[1])
                out.append(Tm(1, CENTRE, [(entier(x), y - 1), (entier(x), y + 1)], label, nu=True))
            else:                            # a bar standing: the flash lies across its end
                y = (max(q[1] for q in pts) + 2) if uy > 0 else (min(q[1] for q in pts) - 2)
                x = entier(tip[0])
                out.append(Tm(1, CENTRE, [(x - 1, entier(y)), (x + 1, entier(y))], label, nu=True))
        return out

    def rangees(self):
        F = self.p
        half = {1: -4, 2: -4, 3: -4, 4: -1}
        tight = {k: -(longueur(k) - 9) for k in (1, 2, 3)}
        tight[4] = -1                                                    # the short bar is already against the hub
        # « the lying pair is out 5 px more than the other; the other is in by 6 px »: the lying pair at -6 + 5
        lying = {1: -6, 2: -1, 3: -1, 4: -1}
        # a quarter turn later: the same pair, now standing, is out; the one going down stops at the ground
        standing = {1: -6, 2: -(longueur(2) - 9), 3: -1, 4: -1}
        r0, r1 = 20, 110
        flash0 = self.eclats(r0, lying, (2, 3))
        flash1 = [f for f in self.eclats(r1, standing, (3,))]
        # the death
        shake = dict(rot=2)
        jump = enchaine(bras(1), tourne((20, 18), -25), decale(-3, -3))  # the bar 1 springs off
        ground = {1: self.couche(1, -69, 14), 2: self.couche(2, 19, 32), 3: self.couche(3, 21, 2)}
        lean = tourne((26, 41), 25)                                       # the hub leans 25 degrees
        lid = list(self.MARKS)
        at = lid.index(self.marks_of("dessus du moyeu")[0]) + 1
        lid.insert(at, Xm([(19, 31), (23, 28), (25, 29), (24, 34), (19, 36)], "moyeu ouvert"))
        dead = dict(coeur="eteint")
        return [
            clip("idle", [F(), F(coeur="tic"), F(), F(coeur="tac")], fps=5),
            clip("telegraph", [F(e=half, crete="mi"), F(e=half, crete="mi", coeur="gonfle"),
                               F(e=tight, crete="mi", coeur="gonfle"), F(e=tight, crete=1, coeur="frappe", dx=1)],
                 durations=crans(2, 0.08, 0.32), events=[(0, "sfx:story_tick"), (2, "sfx:story_tick")]),
            clip("attack", [F(rot=r0, e=lying, crete=1, coeur="frappe", add=flash0), F(rot=r0, e=lying, crete=1, coeur="chaud"),
                            F(rot=r0, e=lying, crete=1, coeur="chaud"),
                            F(rot=r1, e=standing, crete=1, coeur="frappe", add=flash1), F(rot=r1, e=standing, crete=1, coeur="chaud"),
                            F(rot=r1, e=standing, crete=1, coeur="chaud")],
                 durations=[0.08, 0.32, 0.40, 0.08, 0.32, 0.40], loop=True, events=[(0, "sfx:story_tick"), (3, "sfx:story_tick")]),
            clip("hurt", self.hurt_type(ecaille=(50, 25)), durations=[0.08, 0.14]),
            clip("death", [
                blanchi(F()),
                F(**shake),                                                                     # the bars shiver 2 degrees
                F(**shake, **dead),                                                             # OUT: nothing moves
                F(arm={1: jump}, add=ressort_spiral((24, 28), 9, label="ressort à la place du bras"), **dead),
                F(arm=ground, add=ressort_spiral((24, 28), 5, label="ressort qui retombe"), **dead),
                F(arm=ground, hub=lean, moves=[(ARMS[4], lean)], add=ressort_spiral((24, 28), 3, label="ressort qui retombe"), **dead),
                F(arm=ground, hub=lean, marques=lid, moves=[(ARMS[4], lean), ("moyeu ouvert", lean)],
                  add=brin_mou((27, 30), 5, 1) + ecailles([(10, 43), (40, 43), (47, 43)]), **dead)],
                 durations=[0.10, 0.10, 0.20, 0.10, 0.10, 0.10, 0.12]),
        ]


emit(Quadrille, __name__)
