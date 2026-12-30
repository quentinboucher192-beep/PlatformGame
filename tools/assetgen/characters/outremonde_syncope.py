"""Outremonde, la Cité des engrenages: the Syncope (56x56, box 14x18), a striking fly that aims at you on the tick, beside you on the tock.

Its fiche: tools/assetgen/characters/atelier_outremonde/cite/fiches/syncope.md (the drawing below is its « DESSIN » as it is).
The little fan that rules the silence between two strokes of a clock: a thin upright shaft ending in a hook bent to one side, a brass
nut that carries the heart, two UNEQUAL paddles at the end of two thin tails (the big enamel one high behind, the small steel one low in
front) and a split bell hung under it all. Upright, askew, never symmetrical. Its announcement is the only way to tell its two strokes
apart: on the tick ONE paddle stands straight up (an « I »), on the tock BOTH spread flat (a « T »); the shape must say which.
"""
from om_kit_cite import *  # noqa: F401,F403

DESSIN = """
arbre vertical, une tige d'acier mince : T1 #5d6b80 29,11 29,43
crochet du haut, plié d'un seul côté : T1 #8393a8 29,11 33,9 35,12
queue de la grande palette : T1 #8393a8 26,24 17,19
palette du haut, grande, un carré long d'émail au bout de sa queue : P #9d978c 18,23 15,13 6,10 7,22
bord clair de l'émail : T1 #cbc6ba 15,14 7,11
lueur du réverbère : T1 #e8b878 6,11 7,21
fêlure de l'émail : T1 #4a443f 11,12 13,16 11,20
coin rongé : EFFACE P 5,17 8,17 8,19 5,20
queue de la petite palette : T1 #8393a8 33,29 41,33
palette du bas, petite, en acier, au bout de l'autre queue : P #5d6b80 40,30 47,32 46,39 39,37
arête de la petite palette : T1 #a9b6c6 40,30 47,32
noix de laiton, elle porte le cœur : P #4f3c22 25,21 32,20 35,24 34,35 26,36 23,32
dessus de la noix : T1 #a3854b 25,21 32,20
grelot, la coque, fendue dessous : P #7d6236 26,38 32,38 36,42 36,47 32,50 26,50 22,47 22,42
face éclairée du grelot : P #a3854b 26,38 29,38 26,44 24,48 22,47 22,42
fente du grelot : EFFACE P 28,44 30,44 30,51 28,51
bille du grelot, éteinte : px #74459a 29,49 29,50 30,49 30,50
crête couchée, lame 1 : T1 #74459a 25,32 18,33
crête couchée, lame 2 : T1 #4c2a66 25,34 19,37
liseré du cœur, losange du haut : P #4a1060 28,24 30,26 28,28 26,26
cœur, losange du haut : P #ea5cff 29,23 31,25 29,27 27,25
centre du losange du haut : P #fbe6ff 29,24 30,25 29,26 28,25
liseré du cœur, losange du bas : P #4a1060 28,30 30,32 28,34 26,32
cœur, losange du bas : P #ea5cff 29,29 31,31 29,33 27,31
centre du losange du bas : P #fbe6ff 29,30 30,31 29,32 28,31
CRÊTE DRESSÉE (pose d'annonce) : lame 1 T1 #a071c4 25,30 12,29 ; lame 2 T1 #74459a 25,33 14,36.
"""

AXE = 29                                     # the column of the shaft: the paddles turn round it
SHAFT, HOOK = ("arbre vertical",), ("crochet du haut",)
BIG = ("queue de la grande palette", "palette du haut", "bord clair de l'émail", "lueur du réverbère", "fêlure de l'émail", "coin rongé")
SMALL = ("queue de la petite palette", "palette du bas", "arête de la petite palette")
NUT = ("noix de laiton", "dessus de la noix")
BELL = ("grelot", "face éclairée du grelot", "fente du grelot", "bille du grelot")
BIG_ROOT = (26, 24)                          # where the big tail leaves the nut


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


def autour(c):
    """The paddles turned round the shaft, seen from the side: every x brought to the shaft by the factor c (cos of the turn; < 0:
    gone to the other side)."""
    return lambda q: (AXE + (q[0] - AXE) * c, q[1])


def tic(up):
    """The big paddle standing straight up above the shaft: its tail turned upright round its root, the whole lifted `up` px."""
    return enchaine(tourne(BIG_ROOT, 61), decale(3, 5 - up))


def a_plat(cy, e, side):
    """A paddle laid flat (seen edge on, a thin bar) at the row cy, moved `e` px outwards (side -1: left, +1: right)."""
    mid = 16.5 if side < 0 else 33.5
    return lambda q: (q[0] + side * e, cy + (q[1] - mid) * 0.3)


class Syncope(Bete):
    ID = "syncope"
    REGION = "cite"
    W, H = 56, 56
    BOX = (22, 23, 36, 41)              # pivot [29, 41]: it flies, y 41 is the bottom of its box
    DESSIN = DESSIN

    def p(self, big=None, small=None, turn=None, bell=None, hook=None, slit=0, moves=(), hide=(), **kw):
        """One frame. big / small: point functions of the two paddles (their tails with them); turn: both paddles turned round the
        shaft (see `autour`; below 0 the big one passes in front of the nut, its light of the lamp then out of view); bell: a point
        function of the bell; hook: of the hook; slit: the slit of the bell opened by that many px."""
        mv = []
        hide = tuple(hide) if isinstance(hide, (tuple, list)) else (hide,) if hide else ()
        marks = None
        if turn is not None:
            big = enchaine(big, autour(turn)) if big else autour(turn)
            small = enchaine(small, autour(turn)) if small else autour(turn)
            if turn < 0:
                hide += ("lueur du réverbère",)
                bigs = [m for m in self.MARKS if picks(BIG, 0, m)]
                rest = [m for m in self.MARKS if m not in bigs]
                at = next(i for i, m in enumerate(rest) if m.label.startswith("dessus de la noix")) + 1
                marks = rest[:at] + bigs + rest[at:]
        if big:
            mv.append((BIG, big))
        if small:
            mv.append((SMALL, small))
        if bell:
            mv.append((BELL, bell))
        if hook:
            mv.append((HOOK, hook))
        if slit:
            mv.append(("fente du grelot", lambda q: (q[0] - slit + 3 if q[0] < AXE else q[0], q[1])))
        return self.f(moves=mv + list(moves), hide=hide, marques=marks, **kw)

    pose = p

    def rangees(self):
        F = self.p
        shiv = dict(dx=1)
        tac = lambda e: dict(big=a_plat(20, e, -1), small=a_plat(20, e, 1))        # noqa: E731
        tuck = decale(-5, -1)                                                       # the small paddle tucked against the nut

        def up(k):                       # the « I »: the big paddle up, the small one tucked in; the lamp's light on its new left edge
            edge = [tic(k)(q) for q in ((7.6, 22.0), (14.5, 22.6))]    # 1 px inside its edge (7,22)-(18,23), the left one once raised
            return dict(big=tic(k), small=tuck, hide=(SMALL[0], "lueur du réverbère"),
                        add=[lueur([(entier(x), entier(y)) for x, y in edge], label="lueur sur la palette levée")])
        flash = [Tm(1, CENTRE, [(26, 52), (32, 52)], "éclat du grelot", nu=True)]
        holed = [Tm(1, CENTRE, [(26, 52), (27, 52)], "éclat du grelot", nu=True), Tm(1, CENTRE, [(31, 52), (32, 52)], "éclat du grelot, bout", nu=True)]
        down = decale(0, 3)              # the bell slams down (3 px: 5 would push its outline out of the frame)
        # the death: the bell split in two halves on the ground
        coque = next(m for m in self.MARKS if m.label.startswith("grelot"))
        face = next(m for m in self.MARKS if m.label.startswith("face éclairée du grelot"))
        left = [Pm(coque.col, coupe(coque.pts, AXE - 0.5, -1), "moitié de grelot"), Pm(face.col, face.pts, "moitié de grelot, face")]
        right = [Pm(coque.col, coupe(coque.pts, AXE + 0.5, 1), "autre moitié de grelot")]
        halves = (piece_a_plat(left, (26, 50), -20, (24, 53)) + piece_a_plat(right, (32, 50), 25, (35, 53)) +
                  [Px(VIOLET[1], [(30, 53), (31, 53)], "bille éteinte")])
        dead = dict(coeur="eteint")
        hop = enchaine(tourne((33, 10), 35), decale(4, -4))                        # the hook jumps off
        return [
            clip("idle", [F(), F(coeur="tic", big=monte(1)), F(), F(coeur="tac", small=monte(1))], fps=6),
            clip("move", [F(turn=0.4), F(turn=0.4), F(turn=-1.0), F(turn=-0.45), F(turn=-0.45), F()], fps=10),
            clip("telegraph_tic", [F(crete="mi", **up(0)), F(crete="mi", coeur="gonfle", **up(0)),
                                   F(crete=1, coeur="gonfle", **up(3)), F(crete=1, coeur="frappe", **dict(up(3), **shiv))],
                 durations=crans(2, 0.04, 0.16), events=[(0, "sfx:story_tick")]),
            clip("telegraph_tac", [F(crete="mi", **tac(0)), F(crete="mi", coeur="gonfle", **tac(0)),
                                   F(crete=1, coeur="gonfle", **tac(2)), F(crete=1, coeur="frappe", dx=1, **tac(2))],
                 durations=crans(2, 0.04, 0.16), events=[(0, "sfx:story_tock")]),
            clip("attack", [F(bell=down, slit=4, crete="mi", coeur="frappe", add=flash), F(bell=down, slit=4, crete="mi", coeur="chaud", add=holed),
                            F(turn=0.4, coeur="gonfle"), F(bell=monte(1))],
                 durations=[0.05, 0.10, 0.10, 0.15], events=[(0, "fire")]),
            clip("recover", [F(tilt=8, center=(29, 30), hook=decale(1, 0)), F(tilt=-8, center=(29, 30)),
                             F(tilt=8, center=(29, 30), hook=decale(1, 0), coeur="tic"), F(tilt=-8, center=(29, 30), coeur="tac")],
                 fps=10, loop=True),
            clip("hurt", self.hurt_type(ecaille=(10, 21)), durations=[0.08, 0.14]),
            clip("death", [
                blanchi(F()),
                F(tilt=2, center=(29, 41)),                                                          # the shaft shivers 2 degrees
                F(tilt=2, center=(29, 41), **dead),                                                  # OUT: it hangs in the air, still
                F(hook=hop, add=ressort_spiral((30, 17), 14, label="ressort qui se déroule"), **dead),
                F(hide=HOOK, bell=decale(0, 4), add=ressort_spiral((30, 17), 7, label="ressort qui retombe"), **dead),
                F(hide=HOOK + BELL, add=halves + brin_mou((29, 12), 5, 1), **dict(tac(0), **dead))],
                 durations=[0.10, 0.10, 0.18, 0.10, 0.10, 0.12]),
        ]


emit(Syncope, __name__)
