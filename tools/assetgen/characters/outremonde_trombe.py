"""Outremonde, les Sables creux (champion): La Trombe (88x96, box 48x64), a whirlwind of sand that has taken a soul: a funnel of
banded sandstone, wide at its mouth and drawn to a point below, light bands at the top and dark ones at the tip, grains and
pebbles carried round it, two ember eyes high on its front (toward Nova) and a fulgurite heart in its middle, the « eye of the
wind ». It turns by its bands: each frame moves the streaks of every band a little further round, and the grains with them.
It leans and dives at Nova (cinglée), widens and whirls faster round its bright heart (oeil), and dies by falling apart into a
heap of sand. Drawn by the kit om_kit_sables; its marks are made in code (the bands depend on the turn of the frame)."""
from om_kit_sables import *  # noqa: F401,F403

PIVOT = (44, 86)
TOP, TIP = 26, 86                    # the mouth's centre line, the tip
Y = [26, 33, 40, 47, 54, 61, 68, 75, 82]                       # the bands' edges, top to tip
BAND = ["#eaa85e", "#d98f4c", "#d98f4c", "#c9783c", "#c9783c", "#8a4a28", "#8a4a28", "#4a2418"]
LIGHTER = {"#f3e7da": "#f3e7da", "#eaa85e": "#f3e7da", "#d98f4c": "#eaa85e", "#c9783c": "#d98f4c", "#8a4a28": "#c9783c", "#4a2418": "#8a4a28"}
DARKER = {"#eaa85e": "#d98f4c", "#d98f4c": "#c9783c", "#c9783c": "#8a4a28", "#8a4a28": "#4a2418", "#4a2418": "#1f1220"}
EMBER, EMBER_HOT, EMBER_WHITE = "#ff8a3a", "#ffb347", "#fff8e0"
PALE, DUST = "#f3e7da", "#d98f4c"
BANDS = tuple("bande %d" % j for j in range(len(BAND))) + ("bouche",)


def _decal(m):
    m.decal = True
    return m


class Forme:
    """The funnel of one frame: `wide` its width (1 at rest), `lean` how far its mouth goes toward Nova (pixels), `swing` how far
    its tip swings (pixels), `drop` a fall of the bands (death: pixels per band, the lower ones first)."""

    def __init__(self, wide=1.0, lean=0.0, swing=0.0):
        self.wide, self.lean, self.swing = wide, lean, swing

    def hw(self, y):
        t = max(0.0, (TIP - y) / float(TIP - TOP))
        return (2.5 + 20.5 * t ** 0.8) * (1 + (self.wide - 1) * (0.4 + 0.6 * t))

    def cx(self, y):
        t = (y - TOP) / float(TIP - TOP)
        return 44 + self.lean * (1 - t) + self.swing * t * t

    def e(self, y):
        return 0.2 * self.hw(y)

    def at(self, y, a, k=1.0):
        """The point of the ring at height y seen at the angle a (radians; 0 its right side, pi/2 its front, pi its left)."""
        return (self.cx(y) + k * self.hw(y) * math.cos(a), y + k * self.e(y) * math.sin(a))

    def arc(self, y, a0, a1, n=8, k=1.0):
        return [self.at(y, a0 + (a1 - a0) * i / float(n), k) for i in range(n + 1)]


def corps(ph, wide=1.0, lean=0.0, swing=0.0, eyes=0, calm=False):
    """The marks of the Trombe turned to the phase `ph` (radians). `eyes`: 0 embers, 1 burning, 2 white hot."""
    fo = Forme(wide, lean, swing)
    out = []
    # the bands, top to tip: each the front half of a ring of sand
    for j, col in enumerate(BAND):
        ya, yb = Y[j], Y[j + 1]
        wob = 1.6 * math.sin(ph * 2 + j * 1.3)          # each band a little off the others: the sand is not one piece
        top = [(x + wob, y) for x, y in fo.arc(ya, math.pi, 0.0, 10)]
        bot = [(x + wob, y) for x, y in fo.arc(yb, 0.0, math.pi, 10)]
        # the wisps torn off its ends: one flung out on the right, one dragged back on the left, longer or shorter with the turn
        lr = 2 + 2.2 * math.sin(ph * 3 + j * 2.1)
        ll = 2.5 + 2.5 * math.sin(ph * 3 + j * 2.1 + 2.4)
        xr, xl = top[-1][0], top[0][0]
        right = [(xr, ya + 1), (xr + 1 + lr, ya + 2 + lr * 0.4), (bot[0][0] + 0.5, yb - 1)] if lr > 1 else []
        left = [(bot[-1][0] - 0.5, yb - 1), (xl - 1 - ll, ya + 0.5 - ll * 0.3), (xl, ya + 1)] if ll > 1 else []
        out.append(Pm(col, top + right + bot + left, "bande %d" % j))
    # the tail: a thin twist of dark sand under the last band, that swings with the turn
    qx = fo.cx(Y[-1])
    out.append(Tm(3, "#4a2418", [(qx + 0.5, Y[-1] - 1), (qx + 1.5 * math.sin(ph * 3), Y[-1] + 2), (qx + 2.5 * math.sin(ph * 3 + 1), TIP - 1.5)], "queue"))
    for j, col in enumerate(BAND):   # the shading of each band: its right side in shadow, a lit rim on its left, its seam
        ya, yb = Y[j], Y[j + 1]
        wob = 1.6 * math.sin(ph * 2 + j * 1.3)
        sh = lambda y, a0, a1: [(x + wob, yy) for x, yy in fo.arc(y, a0, a1, 6)]  # noqa: E731
        out.append(_decal(Pm(DARKER[col], sh(ya, 0.95, -0.6) + sh(yb + 1, -0.6, 0.95), "bande %d : ombre" % j)))
        out.append(_decal(Tm(1, LIGHTER[col], sh(ya + 1.2, 2.85, 1.95), "bande %d : reflet" % j)))
        out.append(_decal(Tm(1, DARKER[DARKER[col]] if j < 5 else "#1f1220", sh(yb - 0.3, -0.3, 3.4), "bande %d : jointure" % j)))
        # the streaks carried round: three per band, each band a little ahead of the one below (the spiral of the wind)
        sp = 1.0 - 0.06 * j
        for k in range(3):
            a = (ph * sp + TAU * k / 3 + j * 0.9) % TAU
            if not 0.25 < a < math.pi - 0.55:
                continue
            ym = (ya + yb) / 2.0 + (0.5 if k % 2 else -0.5)
            c = LIGHTER[LIGHTER[col]] if k == 0 and j < 4 else LIGHTER[col] if k != 1 else DARKER[col]
            out.append(_decal(Tm(1, c, [(x + wob, y + 0.25 * i) for i, (x, y) in enumerate(fo.arc(ym, a, a + 0.75, 5))], "bande %d : traînée" % j)))
    # the mouth: its rim of pale sand, the dark inside of the funnel, a streak turning in it
    x0, x1 = fo.cx(TOP) - fo.hw(TOP), fo.cx(TOP) + fo.hw(TOP)
    e = fo.e(TOP)
    out.append(Em("#eaa85e", x0, TOP - e, x1, TOP + e, "bouche"))
    out.append(Em("#8a4a28", x0 + 3, TOP - e + 1.5, x1 - 3, TOP + e - 0.5, "bouche : creux"))
    out.append(Em("#4a2418", x0 + 8, TOP - e + 2.5, x1 - 8, TOP + e - 1, "bouche : fond"))
    for k in range(2):
        a = ph * 1.3 + math.pi * k
        pts = [(fo.cx(TOP) + (fo.hw(TOP) - 5) * math.cos(a + 0.15 * i), TOP + (e - 1.6) * math.sin(a + 0.15 * i)) for i in range(6)]
        out.append(_decal(Tm(1, "#c9783c", pts, "bouche : traînée")))
    out.append(_decal(Tm(1, PALE, fo.arc(TOP - 0.2, 3.5, 4.6, 5), "bouche : reflet")))
    # the eyes of ember, high on its front, toward Nova (the far one smaller, further right)
    glow, hot = (EMBER, EMBER_HOT, EMBER_HOT)[eyes], (EMBER_HOT, EMBER_WHITE, EMBER_WHITE)[eyes]
    for n, (ox, oy, w) in enumerate(((1, 37, 7), (12, 36, 6))):
        ex = fo.cx(oy) + ox + 1.6 * math.sin(ph * 2 + 1.3)
        out.append(Pm(EYE, [(ex, oy - 2 + 2 * n), (ex + w, oy - 2 * n), (ex + w - 1, oy + 2), (ex + 1, oy + 2)], "oeil %d" % n))
        out.append(Em(glow, ex + 1, oy, ex + w - 1, oy + 1, "oeil %d : braise" % n))
        out.append(Em(hot, ex + 2 + n, oy, ex + w - 2 - (1 - n), oy, "oeil %d : feu" % n))
        out.append(Px(EMBER_WHITE, (ex + w - 2, oy), "oeil %d : éclat" % n))
    # the eye of the wind: a calm ring round the heart, spiral arms into it, the heart of fulgurite
    hx, hy = fo.cx(56) + 3, 56
    if not calm:
        for k in range(2):
            a0 = ph * 1.6 + math.pi * k
            pts = [(hx + 0.5 + (9 - 1.0 * i) * math.cos(a0 + 0.45 * i), hy + 0.5 + (6.5 - 0.7 * i) * math.sin(a0 + 0.45 * i)) for i in range(7)]
            out.append(_decal(Tm(1, "#4a2418", pts, "spirale")))
    out.append(Em("#123634", hx - 5, hy - 4, hx + 5, hy + 4, "logement du coeur"))
    out.append(Em("#08f0e2", hx - 3, hy - 2, hx + 3, hy + 2, "coeur"))
    out.append(Em("#ffffff", hx - 2, hy - 1, hx - 1, hy, "point blanc"))
    return out


def grains(ph, speed=1.0, r=1.0, lift=0.0, sel=()):
    """The grains and pebbles carried round it, (behind, in front): three rings (high, middle, low)."""
    fo = Forme()
    back, front = [], []
    for ring, (y, n, rad, off) in enumerate(((30, 5, 30, 0.0), (52, 4, 24, 0.8), (72, 3, 16, 1.9))):
        if sel and ring not in sel:
            continue
        for k in range(n):
            a = (ph * speed * (1.2 - 0.15 * ring) + TAU * k / n + off) % TAU
            x = 44 + rad * r * math.cos(a)
            yy = y - lift + 0.22 * rad * r * math.sin(a)
            if math.sin(a) > 0 and abs(x - 47) < 9 and abs(yy - 56) < 7:
                continue                      # a grain never crosses the heart
            big = (k + ring) % 3 == 0
            col = ("#8a4a28", "#9a8796", "#c9783c")[(k + ring) % 3]
            m = Em(col, x - 1, yy - 1, x + 1, yy, "caillou") if big else Em("#d98f4c" if k % 2 else "#eaa85e", x, yy, x + 1, yy, "sable")
            (front if math.sin(a) > 0 else back).append(m)
    return back, front


class Trombe(Bete):
    ID = "trombe"
    REGION = "sables"
    W, H = 88, 96
    BOX = (20, 22, 68, 86)                 # x 20..68, y 22..86: pivot [44, 86]
    MARKS = corps(0.0)
    COEUR = HEART

    def tour(self, ph, speed=1.0, r=1.0, wide=1.0, lean=0.0, swing=0.0, eyes=0, calm=False, add=(), under=(), **kw):
        back, front = grains(ph, speed, r)
        return self.f(marks=corps(ph, wide, lean, swing, eyes, calm), under=back + list(under), add=front + list(add), **kw)

    def rangees(self):
        T = self.tour
        step = TAU / 3 / 6                  # six frames turn the streaks by a third of a turn: the loop closes
        idle = [T(i * step, swing=1.5 * math.sin(TAU * i / 6), dy=round(math.sin(TAU * i / 6)), coeur=1 if i == 3 else 0) for i in range(6)]
        trail = lambda x0, n=3: [Tm(1, PALE, [(x0 - 10 - 3 * i, 34 + 12 * i), (x0 - 2 * i, 36 + 12 * i)], "vent") for i in range(n)]  # noqa: E731
        move_ = [T(i * step * 1.5, lean=3, swing=-4 - math.sin(TAU * i / 6), tilt=6, center=(44, 56), coeur=0,
                   add=sable([(18 - i, 80 + i % 2), (14 - i, 74)])) for i in range(6)]
        # the lash: it leans back (the wind winds up), then dives at Nova leaning forward
        tc = [T(i * step * 2, lean=-2 - 1.5 * i, swing=2 + i, tilt=-3 - 1.5 * i, center=(44, 56), coeur=(0, 1, 2, 2)[i], eyes=(0, 1, 1, 2)[i], dx=(0, 0, 1, 0)[i])
              for i in range(4)]
        cing = [T(0.4 + i * step * 3, lean=5, swing=-8, tilt=(14, 16, 12, 5)[i], center=(44, 56), dx=(1, 3, 3, 1)[i], coeur=(1, 1, 0, 0)[i], eyes=(2, 1, 1, 0)[i],
                  add=trail(30 - 2 * i, 3 - (i > 1))) for i in range(4)]
        # the eye of the wind: it widens, its heart shines, the sand whirls faster
        to = [T(i * step * 3, wide=1.0 + 0.06 * (i + 1), speed=1.5, r=1.0 + 0.05 * i, coeur=(1, 1, 2, 2)[i], eyes=(0, 1, 1, 2)[i], dx=(i == 3))
              for i in range(4)]
        ring = lambda rr, col="#08f0e2": Tm(1, col, [(47 + rr * math.cos(TAU * i / 18), 56.5 + 0.8 * rr * math.sin(TAU * i / 18)) for i in range(19)], "anneau")  # noqa: E731
        oeil = [T(0.3 + i * step * 4, wide=1.25, speed=2.0, r=1.15, coeur=2 if i < 3 else 1, eyes=2 if i < 2 else 1,
                  add=[ring(14 + 4 * i, "#08f0e2" if i % 2 == 0 else "#ffffff")] if i < 3 else []) for i in range(4)]
        recover = [T(i * step * 0.6, wide=0.96, swing=3, dy=1 + (i == 1), coeur=1 if i == 0 else 0, calm=i > 0) for i in range(3)]
        roar = [T(0.0), T(step * 2, wide=1.08, eyes=1, coeur=1), T(step * 4, wide=1.16, speed=1.6, r=1.1, eyes=2, coeur=2, add=[ring(16, "#ffb347")]),
                T(step * 6, wide=1.2, speed=1.8, r=1.2, eyes=2, coeur=2, add=[ring(22, "#ffe08a")]),
                T(step * 8, wide=1.1, eyes=1, coeur=1, add=[ring(26, "#fff8e0")]), T(step * 10)]
        dull = {"coeur": "#0a9c96"}
        hurt = [T(0.2, dx=-2, coeur="h", cols=dull, swing=3, add=sable([(22, 30), (66, 40), (24, 60), (62, 66)])), T(0.4, dx=-1, swing=1)]
        # the death: it stops turning, its bands loosen and fall, the sand comes down in a heap
        fo = Forme()

        def heap(k):
            w = 6 + 16 * k
            g = 90
            return [Pm("#c9783c", [(44 - w, g), (44 - w * 0.5, g - 5 * k - 1), (44 + w * 0.3, g - 6 * k - 1), (44 + w, g)], "tas"),
                    _decal(Tm(1, "#eaa85e", [(44 - w * 0.6, g - 5 * k + 0.5), (44 + w * 0.2, g - 6 * k)], "tas : reflet")),
                    _decal(Pm("#8a4a28", [(44 + w * 0.3, g - 6 * k), (44 + w, g), (44 + w * 0.2, g)], "tas : ombre")),
                    _decal(Tm(1, "#4a2418", [(44 - w, g), (44 + w, g)], "tas : pied"))]

        def loose(k):
            """The funnel let go: every piece falls toward the ground by the share k of its height, squashed and spread."""
            sink = lambda q: (44 + (q[0] - 44) * (1 + 0.7 * k), q[1] + (89 - q[1]) * k)  # noqa: E731
            return [("*", sink)]

        def falling(k):
            return sable([(26 + 6 * i + (i % 2) * 3, 40 + 44 * k + 7 * (i % 3)) for i in range(7)], "#d98f4c")

        still = corps(0.0, calm=True)
        death = [T(0.0, dx=-2, coeur="h", cols=dull, calm=True),
                 self.f(marks=still, coeur=-1, moves=loose(0.12), keep={"*": 0.8}, add=falling(0.0)),
                 self.f(marks=still, coeur=-1, moves=loose(0.35), keep={"*": 0.55}, hide=("queue",), add=falling(0.3) + heap(0.3)),
                 self.f(marks=still, coeur=-2, moves=loose(0.65), keep={"*": 0.3}, hide=("queue", "bande 7", "bande 6"), add=heap(0.6) + falling(0.6)),
                 self.vide(heap(0.85) + sable([(24, 86), (62, 87), (34, 82), (54, 80)])),
                 self.vide(heap(1.0)),
                 self.f(marks=heap(1.0), keep={"*": 0.5})]
        return [
            clip("idle", idle, fps=10),
            clip("move", move_, fps=12),
            clip("telegraph_cinglee", tc, durations=[0.12, 0.14, 0.14, 0.15]),
            clip("cinglee", cing, durations=[0.04, 0.05, 0.06, 0.05], events=[(0, "hit")]),
            clip("telegraph_oeil", to, durations=[0.15, 0.17, 0.17, 0.185]),
            clip("oeil", oeil, fps=14, events=[(0, "fire")]),
            clip("recover", recover, durations=[0.18, 0.2, 0.22]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, durations=[0.1, 0.12, 0.12, 0.14, 0.16, 0.2, 0.3]),
        ]


emit(Trombe, __name__)
