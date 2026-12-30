"""Outremonde, la Cité des engrenages: the Tocsine (72x56, box 16x18), a leaning bell that swims and tells everyone.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/tocsine.md (the drawing below is its « DESSIN » as it is).
A bell leaning forwards, its mouth open askew, its bell-ringer's rope trailing behind in an S with a tassel at its end; the clapper
hangs UNDER the lip and it is the heart. Not a jellyfish (hard rim, a slanted mouth, one rope, behind), not a flower.
The bell swings round its handle; the clapper always hangs straight down from its hinge (its heart never turns: two standing
diamonds), and the rope follows the bell only near its knot.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
corde de sonneur : elle ondule en S derrière : T2 #6e5a4a 32,21 25,18 21,23 23,29 18,33 13,30
brin éclairé de la corde : T1 #8c7561 31,20 25,17 21,22
gland de la corde : P #4c2a66 13,28 14,32 7,35 5,31
anse, deux boucles de laiton : T2 #7d6236 32,22 29,16 34,14 36,19
seconde boucle, plus petite : T2 #4f3c22 35,19 38,14 41,17 39,21
robe de la cloche, penchée vers l'avant, bouche ouverte : P #7d6236 30,24 33,19 40,18 45,23 48,30 54,33 51,37 40,40 34,42 33,37 30,31
face éclairée : P #a3854b 30,24 33,19 37,18 35,27 38,39 34,42 33,37 30,31
lueur du réverbère : T1 #e8b878 30,24 30,31 33,37
lèvre de la cloche, en émail : P #b9b3a6 54,33 51,37 40,40 34,42 34,39 41,37 50,34
fêlure de la lèvre, elle remonte dans la robe : T1 #4a443f 44,38 43,33 45,29
tige du battant : T1 #8393a8 42,38 44,42
crête couchée, lame 1 : T1 #74459a 37,18 28,14
crête couchée, lame 2 : T1 #4c2a66 32,20 26,14
liseré du cœur, losange du haut : P #4a1060 44,42 46,44 44,46 42,44
cœur, losange du haut : P #ea5cff 45,41 47,43 45,45 43,43
centre du losange du haut : P #fbe6ff 45,42 46,43 45,44 44,43
liseré du cœur, losange du bas : P #4a1060 44,47 46,49 44,51 42,49
cœur, losange du bas : P #ea5cff 45,46 47,48 45,50 43,48
centre du losange du bas : P #fbe6ff 45,47 46,48 45,49 44,48
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 38,18 40,8 ; lame 2 T1 #74459a 34,19 32,7.
"""

ROPE = ("corde de sonneur", "brin éclairé de la corde")
TASSEL = ("gland de la corde",)
HANDLE = ("anse", "seconde boucle")
ROBE = ("robe de la cloche", "face éclairée", "lueur du réverbère", "lèvre de la cloche", "fêlure de la lèvre")
ROD = ("tige du battant",)
HEART = ("liseré du cœur", "cœur", "centre du losange")
PIVOT = (36, 17)                     # the bell swings round its handle
HINGE = (42, 38)                     # where the clapper hangs inside the bell
KNOT = (32, 21)                      # where the rope is tied to the bell
NODES = [(32, 21), (25, 18), (21, 23), (23, 29), (18, 33), (13, 30)]   # the bends of the rope


def cloche(a, lift=0):
    """The bell turned by `a` degrees round its handle (> 0 BACKWARDS: the mouth swings up to the front), `lift` px higher."""
    return enchaine(tourne(PIVOT, -a), monte(lift))


def corde(bell, vague=None):
    """The rope: near its knot it follows the bell, further it stays (it trails); `vague` {node index: (dx, dy)} bends it."""
    def f(q):
        w = max(0.0, 1.0 - math.hypot(q[0] - KNOT[0], q[1] - KNOT[1]) / 12.0)
        b = bell(q)
        x, y = q[0] + (b[0] - q[0]) * w, q[1] + (b[1] - q[1]) * w
        for i, nd in enumerate(NODES):
            if vague and i in vague and math.hypot(q[0] - nd[0], q[1] - nd[1]) < 1.6:
                x, y = x + vague[i][0], y + vague[i][1]
        return (x, y)
    return f


def arcs(c, radii, a0, a1, col=COEUR):
    """Arcs of 1 px round `c` (the sound in front of the mouth), from the angle a0 to a1 (degrees, y down)."""
    out = []
    for r in radii:
        n = max(4, int(r))
        pts = [(entier(c[0] + r * math.cos(math.radians(a0 + (a1 - a0) * k / n))), entier(c[1] + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))))
               for k in range(n + 1)]
        out.append(Tm(1, col, pts, "arc du son", nu=True))
    return out


def coupe(pts, x, garde):
    """The polygon `pts` cut by the column x (Sutherland-Hodgman): its part left of it (garde < 0) or right of it (garde > 0)."""
    def dedans(q):
        return (q[0] - x) * garde >= 0
    out = []
    for i, cur in enumerate(pts):
        prev = pts[i - 1]
        if dedans(cur):
            if not dedans(prev):
                t = (x - prev[0]) / (cur[0] - prev[0])
                out.append((x, prev[1] + t * (cur[1] - prev[1])))
            out.append(cur)
        elif dedans(prev):
            t = (x - prev[0]) / (cur[0] - prev[0])
            out.append((x, prev[1] + t * (cur[1] - prev[1])))
    return out


class Tocsine(Bete):
    ID = "tocsine"
    REGION = "cite"
    W, H = 72, 56
    BOX = (30, 19, 46, 37)              # pivot [38, 37]: it flies, y 37 is the bottom of its box
    DESSIN = DESSIN

    def p(self, a=0.0, lift=0, clap=(0, 0), vague=None, tassel=(0, 0), rope=None, moves=(), **kw):
        """One frame. a: the bell swung (degrees, > 0 backwards); lift: the whole bell higher; clap: the clapper (and the heart) moved
        from where it hangs; vague: the rope bent at its nodes; tassel: the tassel moved; rope: a point function replacing the rope's."""
        B = cloche(a, lift)
        h = B(HINGE)
        hang = (entier(h[0] - HINGE[0] + clap[0]), entier(h[1] - HINGE[1] + clap[1]))

        def rod(q):                      # the hinge turns with the bell, the rod's end hangs under it
            if q == HINGE:
                return (h[0], h[1])
            return (q[0] + hang[0], q[1] + hang[1])
        mv = [(ROBE + HANDLE, B), ("crête", B), (ROPE, rope or corde(B, vague)), (TASSEL, decale(*tassel)),
              (ROD, rod), (HEART, decale(*hang))] + list(moves)
        return self.f(moves=mv, **kw)

    pose = p

    def rangees(self):
        F = self.p
        B40 = cloche(40)
        k40 = B40(KNOT)
        straight = [Tm(2, BOIS[2], [(entier(k40[0]), entier(k40[1])), (13, 30)], "corde tendue"),
                    Tm(1, BOIS[3], [(entier(k40[0]) - 1, entier(k40[1]) - 1), (13, 29)], "corde tendue, brin éclairé")]
        taut = dict(a=40, clap=(-5, 2), hide=ROPE, under=straight)       # the clapper against the rear lip, the rope pulled straight
        shock = [Tm(1, CENTRE, [(49, 39), (55, 39)], "éclat au point de choc", nu=True)]
        mouth = (44, 39)
        # the death
        slack = [Tm(2, BOIS[2], [(32, 21), (29, 27), (25, 31), (23, 27), (20, 32), (19, 39)], "corde détendue"),
                 Tm(1, BOIS[3], [(31, 21), (28, 27)], "corde détendue, brin éclairé")]
        robe = {m.label: m for m in self.MARKS}
        lab = lambda s: next(k for k in robe if k.startswith(s))                       # noqa: E731
        R, FACE, LIP = robe[lab("robe de la cloche")], robe[lab("face éclairée")], robe[lab("lèvre de la cloche")]
        cut = 43.5                                                                     # the crack, taken as a column
        left = [Pm(R.col, coupe(R.pts, cut, -1), "moitié arrière de la cloche"), Pm(FACE.col, FACE.pts, "moitié arrière, face éclairée"),
                lueur([(30, 24), (30, 31), (33, 37)]), Pm(LIP.col, coupe(LIP.pts, cut, -1), "moitié arrière, lèvre")]
        right = [Pm(R.col, coupe(R.pts, cut, 1), "moitié avant de la cloche"), Pm(LIP.col, coupe(LIP.pts, cut, 1), "moitié avant, lèvre")]
        halves = piece_a_plat(left, (34, 42), -25, (30, 53)) + piece_a_plat(right, (51, 37), 35, (56, 53))
        heap = [Tm(2, BOIS[2], [(6, 52), (9, 48), (13, 52), (16, 49), (19, 52)], "corde en tas"),
                Tm(1, BOIS[3], [(9, 47), (12, 50)], "corde en tas, brin éclairé")]
        fall = enchaine(tourne(PIVOT, 25), decale(-2, 14))                             # the bell dropped on its lip (25 degrees: the lip flat)
        lefty = enchaine(tourne((34, 42), -25), decale(-4, 11))                         # how the rear half lies (the comb goes with it)
        rod_down = [Tm(1, ACIER[3], [(53, 53), (56, 52)], "battant tombé")]
        split = Xm([(44, 39), (43, 33), (45, 29), (44, 21), (45, 21), (46, 29), (44, 33), (45, 39)], "fente de la cloche")
        dead = dict(coeur="eteint")
        return [
            clip("idle", [F(), F(clap=(2, 0), coeur="tic"), F(), F(clap=(-2, 0), coeur="tac")], fps=6),
            clip("move", [F(vague={1: (0, -2)}), F(lift=1, vague={2: (-2, 0), 3: (1, 1)}), F(vague={4: (-1, 2), 5: (0, -2)}, tassel=(0, -3)),
                          F(), F(lift=-1, vague={1: (0, 2)}), F(lift=-1, vague={1: (0, 2)})], fps=10),
            clip("telegraph", [F(a=20, clap=(-2, 0), crete="mi"), F(a=20, clap=(-2, 0), crete="mi", coeur="gonfle"),
                               F(crete="mi", coeur="gonfle", **taut), F(crete=1, coeur="frappe", dx=1, **taut)],
                 durations=[0.10, 0.30, 0.10, 0.30]),
            clip("attack", [F(a=-5, clap=(5, -2), crete=1, coeur="frappe", add=shock), F(a=-5, clap=(5, -2), crete=1, coeur="chaud",
                                                                                        under=arcs(mouth, (8, 13), 10, 80)),
                            F(clap=(-3, 0), crete=1, coeur="gonfle"), F(crete="mi")],
                 durations=[0.06, 0.10, 0.12, 0.12], events=[(0, "fire")]),
            clip("hurt", self.hurt_type(ecaille=(50, 36)), durations=[0.08, 0.14]),
            clip("death", [
                blanchi(F()),
                F(clap=(0, 2)),                                                                      # the clapper comes loose
                F(clap=(0, 2), **dead),                                                              # OUT: not a sound
                F(clap=(0, 2), hide=ROPE, under=slack, tassel=(7, 9), add=ressort_spiral((35, 13), 8, label="ressort par l'anse"), **dead),
                F(hide=ROPE + ROD, under=slack, tassel=(7, 9), moves=[(ROBE + HANDLE + ("crête", "fente de la cloche"), fall), (HEART, decale(13, 2))],
                  marques=self.MARKS[:self.MARKS.index(robe[lab("fêlure de la lèvre")]) + 1] + [split] + self.MARKS[self.MARKS.index(robe[lab("fêlure de la lèvre")]) + 1:],
                  add=rod_down + ressort_spiral((33, 27), 4, label="ressort qui retombe"), **dead),
                F(hide=ROPE + TASSEL + ROBE + HANDLE + ROD, moves=[("crête", lefty), (HEART, decale(0, 2))],
                  under=heap + piece_a_plat(self.MARKS[2:3], (13, 28), 60, (22, 49), "gland à terre"),
                  add=halves + brin_mou((37, 52), 5, 1) + ecailles([(4, 53), (25, 53)]), **dead)],
                 durations=[0.10, 0.10, 0.18, 0.10, 0.10, 0.12]),
        ]


emit(Tocsine, __name__)
