"""Outremonde, les Lacs du dessous (2.248): La Torpille noire (112x60, box 60x24), the black electric ray of the dead waters.
Seen from the side and a little above, heading right: a wide disc of black flesh, its pale spotted underside showing below the
rim, two kidney-shaped electric organs glowing on its wings (a honeycomb of yellow white), a thick tail with two small dorsal
fins, a caudal fin and a spine, a cyan heart (« abysse ») in the middle of its back. Blind: two milky pits where its eyes were.
It arches to discharge (« Décharge »), folds its wings to rush, throws a spread of sparks and a ring of lightning.
Drawn by the kit om_kit_lacs."""
from om_kit_lacs import *  # noqa: F401,F403

DESSIN = """
P #292826 36,31 24,33 14,35 7,36 7,38 14,39 24,38 36,37 [queue]
T1 #4b4742 32,32 22,34 12,36 [queue : reflet]
P #292826 26,33 23,28 20,33 [queue : dorsale]
P #292826 18,35 15,31 13,35 [queue : dorsale]
P #292826 9,36 3,30 5,37 3,43 9,38 [queue : caudale]
P #a49d8f 22,37 15,40 21,38 [queue : épine]
P #2f2836 40,40 32,45 46,43 [pelvienne]
"""
CX, CY, RX, RY = 63, 33, 32, 14


def demi(col, top, label, dy=0, rx=RX, ry=RY, cx=CX):
    """One half of the disc (the far wing above the body line, the near wing below), as a polygon on the ellipse."""
    a0 = 180 if top else 0
    pts = [(cx + rx * math.cos(math.radians(a0 + 6 * i)) * (1.0 + 0.06 * math.cos(math.radians(a0 + 6 * i))),
            CY + dy + ry * math.sin(math.radians(a0 + 6 * i))) for i in range(31)]
    return Pm(col, pts, label)


DISQUE = [
    demi("#857984", False, "aile : basse, ventre", 3, RX - 1),
    demi("#a89ca0", False, "aile : basse, ventre clair", 2, RX - 3, RY - 1),
    Em("#857984", 46, 46, 47, 47, "aile : basse, tache"), Em("#857984", 62, 48, 63, 49, "aile : basse, tache"),
    Em("#857984", 78, 46, 79, 47, "aile : basse, tache"),
    demi("#2f2836", True, "aile : haute"),
    demi("#38364a", True, "aile : haute, lumière", 2, RX - 8, RY - 5, CX - 2),
    Tm(1, "#574c5b", [(44, 23), (54, 20), (68, 19), (82, 21), (90, 25)], "aile : haute, liseré"),
    demi("#2f2836", False, "aile : basse"),
    demi("#292826", False, "aile : basse, ombre", -1, RX - 4, RY - 1, CX + 1),
    demi("#2f2836", False, "aile : basse, dessus", -3, RX - 6, RY - 4, CX),
    Em("#4a3a10", 63, 21, 79, 27, "organe : loin"), Em("#9a7a1e", 64, 22, 78, 26, "organe : loin, cellules"),
    Px("#e8c83a", (67, 23), "organe : loin, alvéole"), Px("#e8c83a", (71, 25), "organe : loin, alvéole"),
    Px("#e8c83a", (75, 23), "organe : loin, alvéole"),
    Em("#4a3a10", 60, 38, 80, 45, "organe : près"), Em("#9a7a1e", 61, 39, 79, 44, "organe : près, cellules"),
    Px("#e8c83a", (64, 41), "organe : près, alvéole"), Px("#e8c83a", (68, 43), "organe : près, alvéole"),
    Px("#e8c83a", (72, 40), "organe : près, alvéole"), Px("#e8c83a", (76, 42), "organe : près, alvéole"),
    Em("#4b4742", 34, 29, 93, 37, "dos"), Em("#574c5b", 40, 29, 90, 33, "dos : lumière"),
    Tm(1, "#857984", [(54, 29), (72, 29), (86, 30)], "dos : liseré"),
    Em("#969085", 86, 31, 87, 32, "fossette"), Em("#969085", 82, 30, 83, 30, "fossette"),
    Em("#1c5a7e", 47, 30, 55, 36, "logement du coeur"), Em("#7fe8ff", 48, 31, 54, 35, "coeur"),
    Em("#e6fbff", 50, 32, 51, 33, "point blanc")]

ORGANS = ("organe : loin", "organe : près")


def _tone(c0, c1, c2):
    """The electric organs at one charge: their rim, their honeycomb, its cells."""
    d = {}
    for o in ORGANS:
        d.update({o: c0, o + ", cellules": c1, o + ", alvéole": c2})
    return d


REST = _tone("#4a3a10", "#9a7a1e", "#e8c83a")
HOT = _tone("#9a7a1e", "#e8c83a", "#fff27a")
WHITE = _tone("#e8c83a", "#fff27a", "#fffde8")
DEAD = _tone("#292826", "#4a3a10", "#9a7a1e")
MARKS = lis(DESSIN) + DISQUE
HIGH = tuple(dict.fromkeys(m.label for m in MARKS if m.label.startswith(("aile : haute", "organe : loin"))))
LOW = tuple(dict.fromkeys(m.label for m in MARKS if m.label.startswith(("aile : basse", "organe : près"))))
BODY = tuple(dict.fromkeys(m.label for m in MARKS if not m.label.startswith("queue")))
TAIL = ("queue",)
ROOT = (CX, CY)          # where the wings leave the body
MID = (CX, CY)
S1, S2, S0 = "#fffde8", "#fff27a", "#e8c83a"


def arc_(c, ang, r0, r1, col=S2, zig=2, ky=0.6):
    """A crackling arc of lightning leaving the body at angle `ang` (degrees) from r0 to r1, zigzagged."""
    a = math.radians(ang)
    pts = []
    for i in range(5):
        r = r0 + (r1 - r0) * i / 4
        o = zig * (1 if i % 2 else -1) * (i > 0)
        pts.append((c[0] + r * math.cos(a) - o * math.sin(a), c[1] + r * ky * math.sin(a) + o * math.cos(a)))
    return Tm(1, col, pts, "arc")


def couronne(rx, ry, col=S2, n=20, zig=1.5, c=MID):
    """A ring of lightning round the body (the « onde »)."""
    pts = [(c[0] + (rx + zig * (i % 2)) * math.cos(TAU * i / n), c[1] + (ry + zig * (i % 2)) * math.sin(TAU * i / n)) for i in range(n + 1)]
    return Tm(1, col, pts, "onde")


class TorpilleNoire(Bete):
    ID = "torpille_noire"
    REGION = "lacs"
    W, H = 136, 66
    SHIFT = (8, 3)
    BOX = (38, 25, 98, 49)                 # x 38..98, y 25..49: pivot [68, 49] (the drawing moved by SHIFT)
    MARKS = MARKS
    COEUR = ("logement du coeur", "coeur", "point blanc")

    def rangees(self):
        F = self.f
        flap = lambda hi, lo=None: [(HIGH, scale(ROOT, 1.0, hi)), (LOW, scale(ROOT, 1.0, hi if lo is None else lo))]  # noqa: E731
        whip = lambda d: [(TAIL, along((36, 34), (3, 37), 0, d, 1.5))]  # noqa: E731
        arch = lambda k: flap(1.0 + 0.1 * k, 1.0 - 0.1 * k) + [(TAIL, along((36, 34), (3, 37), 0, -2 * k, 1.2))]  # noqa: E731
        fold = lambda k: flap(1.0 - 0.6 * k) + [(BODY, scale(ROOT, 1.0 + 0.06 * k, 1.0 - 0.15 * k))]  # noqa: E731
        swell = lambda k: [(BODY, scale(ROOT, 1.0 + 0.03 * k, 1.0 + 0.06 * k))]  # noqa: E731
        R = dict(cols=REST)
        idle = [F(moves=flap(h) + whip(w), dy=dy, **R) for h, w, dy in
                ((1.0, 0, 0), (0.9, 2, 1), (0.8, 3, 1), (0.9, 1, 0), (1.05, -2, 0), (1.1, -3, -1))]
        mv = [F(moves=flap(h) + whip(w), dy=dy, tilt=3, **R) for h, w, dy in
              ((1.0, -2, 0), (0.8, 2, 1), (0.65, 4, 1), (0.85, 0, 0), (1.1, -4, -1), (1.15, -2, -1))]
        tele = [F(moves=arch(1), coeur=1, cols=HOT), F(moves=arch(2), coeur=1, cols=HOT),
                F(moves=arch(3), coeur=2, cols=WHITE, add=etincelles(S2, MID, 22, 5)),
                F(moves=arch(3), coeur=2, cols=WHITE, dx=1, add=etincelles(S1, MID, 20, 6, 0.5))]
        burst = lambda r0, r1, col, t=0: [arc_(MID, a + t, r0, r1, col) for a in range(0, 360, 45)]  # noqa: E731
        attack = [F(moves=flap(1.2, 1.1), coeur=2, cols=WHITE, add=burst(30, 46, S1) + burst(32, 42, S2, 22)),
                  F(moves=flap(1.15), coeur=2, cols=WHITE, add=burst(32, 50, S2, 10)),
                  F(coeur=1, cols=HOT, add=burst(38, 48, S0, 30))]
        tr = [F(moves=fold(k) + whip(-k), tilt=4 * k, coeur=n, cols=HOT if n == 1 else WHITE, dx=-round(2 * k))
              for k, n in ((0.3, 1), (0.6, 1), (0.9, 2), (1.0, 2))]
        streak = lambda x: [Tm(1, "#3b5766", [(x, 29), (x - 12, 29)], "sillage"), Tm(1, "#3b5766", [(x + 2, 38), (x - 10, 38)], "sillage"),  # noqa: E731
                            Tm(1, "#87a0a9", [(x + 4, 33), (x - 8, 33)], "sillage")]
        ruee = [F(moves=fold(1.0), dx=4, coeur=2, cols=WHITE, add=streak(20)),
                F(moves=fold(1.0) + whip(1), dx=6, coeur=2, cols=HOT, add=streak(22)),
                F(moves=fold(0.8) + whip(-1), dx=4, coeur=1, cols=HOT, add=streak(20)[:1])]
        gather = lambda r, col: etincelles(col, (64, 44), r, 5) + etincelles(col, (64, 21), r - 2, 4, 0.5)  # noqa: E731
        ta = [F(coeur=1, cols=HOT, add=gather(10, S0)), F(coeur=1, cols=HOT, moves=arch(1), add=gather(8, S2)),
              F(coeur=2, cols=WHITE, moves=arch(2), add=gather(6, S1)), F(coeur=2, cols=WHITE, moves=arch(2), dx=1, add=gather(5, S1))]
        fan = lambda r, col: [arc_((94, 34), a, r, r + 8, col, 1, 0.9) for a in (-44, -22, 0, 22, 44)]  # noqa: E731
        arcs = [F(moves=flap(1.15, 0.9), coeur=2, cols=WHITE, add=fan(3, S1)), F(coeur=1, cols=HOT, add=fan(12, S2)),
                F(coeur=1, cols=HOT, add=fan(21, S0))]
        to = [F(moves=swell(1), coeur=1, cols=HOT), F(moves=swell(2), coeur=1, cols=HOT, add=[couronne(36, 17, S0)]),
              F(moves=swell(3) + arch(1), coeur=2, cols=WHITE, add=[couronne(34, 16, S2)]),
              F(moves=swell(3) + arch(2), coeur=2, cols=WHITE, dx=1, add=[couronne(33, 15, S1)])]
        onde = [F(moves=flap(1.15), coeur=2, cols=WHITE, add=[couronne(40, 19, S1), couronne(36, 17, S2, zig=1)]),
                F(coeur=2, cols=WHITE, add=[couronne(46, 23, S2)]),
                F(coeur=1, cols=HOT, add=[couronne(47, 25, S2, 24), couronne(38, 18, S0)]),
                F(coeur=1, cols=HOT, add=[couronne(48, 27, S0, 24, 1)]), F(**R)]
        recover = [F(cols=DEAD, dy=1, moves=flap(0.8) + whip(2)), F(cols=DEAD, dy=2, moves=flap(0.75) + whip(3)), F(dy=1, moves=whip(1), **R)]
        roar = [F(moves=arch(1), coeur=1, cols=HOT), F(moves=arch(3), coeur=2, cols=WHITE, add=burst(30, 40, S2)),
                F(moves=arch(3) + swell(2), coeur=2, cols=WHITE, add=burst(30, 48, S1, 22) + [couronne(42, 20, S2)]),
                F(moves=arch(2) + swell(2), coeur=2, cols=WHITE, dx=1, add=burst(32, 46, S2, 10)),
                F(moves=arch(1), coeur=1, cols=HOT, add=burst(38, 46, S0, 30)), F(**R)]
        hurt = [F(dx=-3, coeur="h", tilt=-5, cols=HOT, moves=flap(1.2)), F(dx=-1, moves=whip(2), **R)]
        pile = (gouttes("#2f2836", [(42, 58), (54, 60), (70, 59), (82, 58)]) + gouttes("#a89ca0", [(62, 58)])
                + [eclat("#4b4742", (50, 61), 0, 3), eclat("#9a7a1e", (64, 61), 0.2), eclat("#2f2836", (76, 61), -0.2, 3)])
        death = [F(dx=-2, coeur="h", tilt=-6, cols=WHITE, add=burst(30, 38, S0)),
                 F(coeur=-1, cols=DEAD, tilt=8, dy=2, moves=flap(0.7) + whip(3)),
                 F(coeur=-1, cols=DEAD, tilt=14, dy=4, moves=flap(0.5) + whip(4)),
                 F(coeur=-2, cols=DEAD, tilt=20, dy=6, moves=flap(0.4) + whip(5), keep={"*": 0.6}),
                 F(coeur=-2, cols=DEAD, tilt=24, dy=8, moves=flap(0.4) + whip(5), keep={"*": 0.3}, add=pile[:3]),
                 self.vide(pile), self.vide(pile[5:])]
        return [
            clip("idle", idle, fps=6),
            clip("move", mv, fps=8),
            clip("telegraph", tele, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("attack", attack, durations=[0.06, 0.07, 0.07], events=[(0, "hit")]),
            clip("telegraph_ruee", tr, durations=[0.14, 0.15, 0.16, 0.18]),
            clip("ruee", ruee, durations=[0.1, 0.12, 0.13], events=[(0, "hit")]),
            clip("telegraph_arcs", ta, durations=[0.12, 0.13, 0.14, 0.16]),
            clip("arcs", arcs, durations=[0.07, 0.08, 0.1], events=[(0, "fire")]),
            clip("telegraph_onde", to, durations=[0.16, 0.18, 0.18, 0.2]),
            clip("onde", onde, durations=[0.16, 0.2, 0.22, 0.22, 0.2], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.22, 0.24]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.14, 0.2, 0.3]),
        ]


emit(TorpilleNoire, __name__)
