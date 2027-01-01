"""Outremonde, les Sables creux (1er janvier, la deuxième vague de créatures): L'Entonnelle (60x20, box 24x10), a small funnel of
living sand set in the ground: a low mound of sandstone, its mouth a bowl of rings of sand that turn down toward a dark bottom, a
fulgurite heart glowing at the bottom, two curved chitin mandibles on the rim. It does not move: it draws Nova in (its aura),
swells its bottom and spits geysers of sand (« fire »), or snaps its mandibles on what comes too close (« hit »): both in the one
clip `attack`. Drawn by the kit om_kit_sables (the streaks of its turning rings are made in code)."""
from om_kit_sables import *  # noqa: F401,F403

DESSIN = """
P #8a4a28 16,19 20,14 24,12 35,12 39,14 43,19 [butte : ombre]
P #c9783c 17,18 21,14 25,13 34,13 38,14 42,18 [butte]
T1 #d98f4c 18,17 21,15 24,14 [butte : reflet]
T1 #8a4a28 23,18 27,17 [butte : ride]
T1 #8a4a28 33,17 37,18 [butte : ride]
E #eaa85e 19,10 40,16 [anneau : bord]
E #c9783c 21,10 38,15 [anneau : haut]
E #8a4a28 23,11 36,15 [anneau : milieu]
E #4a2418 25,12 34,15 [anneau : bas]
E #1f1220 27,12 32,15 [fond]
E #123634 28,12 31,15 [logement du coeur]
E #08f0e2 29,13 30,14 [coeur]
E #ffffff 29,13 29,13 [point blanc]
T2 #5e3347 20,15 19,12 [mandibule : gauche]
T1 #5e3347 19,12 20,9 23,9 24,10 [mandibule : gauche pointe]
E #b57a78 19,11 19,11 [mandibule : gauche reflet]
T2 #5e3347 39,15 40,12 [mandibule : droite]
T1 #5e3347 40,12 39,9 36,9 35,10 [mandibule : droite pointe]
E #b57a78 40,11 40,11 [mandibule : droite reflet]
"""

CX, CY = 29.5, 13.0                        # the centre of the bowl
RINGS = [(8.8, 2.3, "#d98f4c"), (6.8, 1.8, "#c9783c"), (5.0, 1.4, "#8a4a28")]   # radii of the streaked rings, their streak
LEFT, RIGHT = (21, 14), (38, 14)           # the roots of the two mandibles
BOWL = ("anneau", "fond") + HEART
MANDIBLES = ("mandibule",)


def stries(phase, n=2):
    """The streaks of sand on the rings, turned by `phase` degrees (the rings spin, the inner ones faster)."""
    out = []
    for k, (rx, ry, col) in enumerate(RINGS):
        for j in range(n):
            a0 = math.radians(phase * (1 + 0.5 * k) + 360.0 * j / n + 40 * k)
            pts = [(CX + rx * math.cos(a0 + d), CY + ry * math.sin(a0 + d)) for d in (0.0, 0.45)]
            out.append(Tm(1, col, pts, "strie"))
    return out


def bite(d):
    """The two mandibles closed by `d` degrees (over the bowl)."""
    side = lambda n: tuple("mandibule : %s%s" % (n, t) for t in ("", " pointe", " reflet"))  # noqa: E731
    return [(side("gauche"), turn(LEFT, d)), (side("droite"), turn(RIGHT, -d))]


def gonfle(k):
    """The bottom swells (k 0..1): the inner rings and the bottom come up and widen."""
    return [(("anneau : bas", "fond"), chain(scale((CX, 15), 1 + 0.2 * k, 1 + 0.3 * k), move(0, -round(k))))]


def geyser(h, w=1):
    """The column of sand spat from the bottom, `h` pixels high."""
    top = 13 - h
    return [Tm(w + 1, "#d98f4c", [(29.5, 14), (29.5, top)], "geyser"), Tm(1, "#eaa85e", [(29.5, 13), (29.5, top + 1)], "geyser"),
            Em("#eaa85e", 27, top - 2, 32, top, "geyser : gerbe")]


class Entonnelle(Bete):
    ID = "entonnelle"
    REGION = "sables"
    W, H = 60, 20
    BOX = (18, 10, 42, 20)                 # x 18..42, y 10..20: pivot [30, 20]
    MARKS = lis(DESSIN)
    COEUR = HEART

    def f(self, dx=0, dy=0, tilt=0.0, center=None, cut=None, st=None, **kw):
        """One frame; `st` the phase of the streaks, drawn over the rings but under the bottom and the heart."""
        if st is not None:
            i = next(k for k, m in enumerate(self.MARKS) if m.label == "fond")
            kw["marks"] = self.MARKS[:i] + stries(st) + self.MARKS[i:]
        return Bete.f(self, dx, dy, tilt, center, cut, **kw)

    def rangees(self):
        F = self.f
        idle = [F(st=30 * i, coeur=1 if i == 2 else 0) for i in range(6)]
        walk = [F(st=15 * i) for i in range(6)]
        tele = [F(st=40, moves=gonfle(0.3), coeur=1), F(st=90, moves=gonfle(0.6) + bite(-10), coeur=1),
                F(st=150, moves=gonfle(0.9) + bite(-18), coeur=1),
                F(dx=tremble(3, 4), st=200, moves=gonfle(1.0) + bite(-22), coeur=2)]
        attack = [F(moves=bite(38), coeur=1, st=230, add=sable([(24, 10), (35, 10)])),          # the snap (hit)
                  F(moves=gonfle(0.4) + bite(20), coeur=2, st=250, add=geyser(6)),              # the geyser leaves (fire)
                  F(moves=gonfle(0.2), coeur=1, st=270, add=geyser(9, 0)[2:] + sable([(27, 6), (32, 5)])),
                  F(st=290, add=sable([(25, 3), (34, 2)])), F(st=300)]
        dull = {"coeur": "#0a9c96"}
        hurt = [F(dx=-2, coeur="h", cols=dull, moves=bite(-14), st=0, add=sable([(17, 8), (42, 7)])), F(dx=-1, st=10), F(st=20)]
        flat = lambda k: [("*", scale((30, 19.5), 1.0 + 0.04 * k, 1.0 - 0.22 * k))]  # noqa: E731
        grey = {"coeur": "#0a9c96", "anneau : bord": "#d98f4c", "mandibule": "#3b2033"}
        death = [F(dx=-1, coeur="h", cols=dull, moves=bite(-20), st=0),
                 F(coeur=-1, cols=grey, moves=flat(1) + bite(30)),
                 F(coeur=-2, cols=grey, moves=flat(2) + bite(50), keep={MANDIBLES: 0.6}, add=sable([(16, 18), (44, 18)])),
                 F(coeur=-2, cols=grey, moves=flat(3), hide=MANDIBLES, keep={"*": 0.6}, add=sable([(14, 19), (46, 19)])),
                 self.vide([eclat("#8a4a28", (24, 19)), eclat("#c9783c", (34, 19), 0.3), eclat("#5e3347", (30, 19), -0.4)] + sable([(20, 19), (40, 19)]))]
        return [
            clip("idle", idle, fps=8),
            clip("walk", walk, fps=5),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.16]),
            clip("attack", attack, durations=[0.05, 0.08, 0.1, 0.1, 0.12], events=[(0, "hit"), (1, "fire")]),
            clip("hurt", hurt, durations=[0.08, 0.1, 0.1]),
            clip("death", death, durations=[0.1, 0.12, 0.14, 0.16, 0.3]),
        ]


emit(Entonnelle, __name__)
