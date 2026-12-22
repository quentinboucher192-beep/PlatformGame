"""Outremonde, les Conduits: the Cymbalune (32x24, box 22x10), a flat ray whose back and belly are two brass cymbals.
It breathes by parting them; it opens them like a jaw on its white heart, then claps, and the wave leaves one opening."""
from outremonde_common import *  # noqa: F401,F403
import raster
from boss_a_common import mat

P = PAL["conduits"]
GLOW, LIP, MIST = P.bare(P.pilot), P.bare(P.iron), P.steam
TOP, LOW = (16.0, 9.0), (16.0, 15.5)   # the centres of the two discs, 2 pixels apart
R_TOP, R_LOW = (13.0, 2.9), (11.2, 2.5)
HX = 15.5                              # the heart's column
RIM = mat("cy_rim", ["#a9e4ff", "#7d86c0", "#4a5378", "#2a2f4a", "#0d0f22"], outline=P.line)  # the edge of its glass


class CyPose(Pose):
    DEFAULTS = dict(
        dx=0, dy=0, tilt=0.0,           # all of it
        top=0, low=0,                   # each disc's own shift, whole pixels: the gap is 2 - top + low
        jaw=0.0,                        # the front opens (radians, both discs)
        bend=0.0, ring=None,            # the rims bent outwards; a wave along the discs (amplitude, phase, k)
        up=0.0, sw=0.0,                 # the crest
        tail=0.0, taut=0.0,             # the whip: phase of its wave, stretched
        glow=0.0, heart=(7, 5), eye=1.0, crack=False,  # heart: its size, glass included
        wires=0.0, rim=False, slit=False, fx=None)


def warped(cv, f, draw):
    """`draw()` with the rows moved by `f(x)` pixels: a disc that bends, the same at every scale."""
    keep = cv.py
    cv.py = keep - f(cv.px).astype(np.float32)
    out = draw()
    cv.py = keep
    return out


def level(p):
    """The row of the heart and the eyes: still while the discs breathe around them."""
    return 12.5 + int((p.top + p.low) / 2)


def fins(cv, c, up, ang=0.0, sw=0.0):
    """The crest: three tongues of verdigris on the rear of the top disc centred on `c`, one over the other like slates,
    each a step above the last; only their points are light at rest, their whole edge once they stand."""
    at = frame(c, ang)
    for i, (x, y, k) in enumerate(((-8.0, -1.4, 1.0), (-5.0, -2.4, 0.95), (-2.0, -3.4, 0.78))):
        b, y0 = at(x, y + 1.6 * up)
        b, y0 = _r(b), _r(y0 - 0.5) + 0.5
        a = -PI - 0.12 + ang + (PI / 2) * up + sw * (0.6 + 0.4 * (i % 2))
        ln = k * 4.4
        t = frame((b, y0), a)
        cv.part()
        mask = cv.tpoly([t(0, -1.0), t(0.55 * ln, -0.95), t(ln, -0.45), t(ln, 0.45), t(0.55 * ln, 0.95), t(0, 1.0)], P.verdigris, flat=T[2])
        cv.tcapsule(t(lerp(0.72, 0.15, up) * ln, -0.5), t(ln, -0.3), 0.55, 0.5, P.verdigris, flat=T[1], decal=True, clip=mask)


def lerp(a, b, t):
    return a + (b - a) * t


def beaten(cv, c, rx, ry, ang, side, glow):
    """A cymbal seen a little from above (`side` -1, the top disc) or from below (1): a rounded lens, its boss, the
    grooves of the lathe parallel to its rim, one sheen, a thin lip of blued steel round its front, the heart's light on
    the edge that faces it. Returns its mask."""
    if side < 0:
        cap(cv, frame(c, ang)(0, -2.0), 3.4, 3.1, P.copper, ang=ang)  # the boss, behind: the disc's bright band stays whole
    q, a = cv.T(c), ang + cv.t_rot
    x, y = cv.px - q[0], cv.py - q[1]
    u, v = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)

    def half(w):
        return ry * np.clip(1 - (w / rx) ** 2, 0, 1) ** 0.55
    h = half(u)
    m = (np.abs(v) <= h) & (np.abs(u) < rx)
    s = v / np.maximum(h, 0.3)
    if side < 0:
        tone = np.where((np.abs(u + 6.5 + 0.9 * v) < 1.6) & (v > -1), 0, 1)     # the sheen, under the grooves
        tone = np.where((s > -0.72) & (s < -0.34) & (np.abs(u + 1.5) < 9.5), 0, tone)
        for g in (-0.17, 0.52):
            tone = np.where(np.abs(v - g * h) < 0.5 * np.clip(1.6 * h / ry, 0, 1), 2, tone)
        tone = np.where(v > h - 1.0, 3, tone)
    else:
        tone = np.where(np.abs(v - 0.05 * h) < 0.5 * np.clip(1.4 * h / ry, 0, 1), 2, 3)
        tone = np.where(v > h - 1.0, np.where((u > 1.5) & (u < 6.5), 1, 2), tone)
    cv.part()
    cv.put(m, np.array(T, np.float32)[tone], P.copper)
    if side > 0:
        cv.put(m & (v > h - 1.0) & (u > -7) & (u < -1.5), T[1], P.verdigris, decal=True)  # the patina, and where it runs
        cv.put(m & (v <= h - 1.0) & (v > 0) & (np.abs(u + 5.0) < 0.5), T[2], P.verdigris, decal=True)
    cv.put(m & (u > 0) & (np.abs(v) > half(u + 2.0)), np.where(v < 0.2, T[0], T[1]) if side < 0 else np.where(v < 0.2, T[2], T[1]), LIP, decal=True)
    if glow > -1:
        near, w = m & (-side * v > h - 1.0), 4.0 * max(0.0, glow)
        cv.put(near & (np.abs(u + 0.5) < w + 3.0), T[2], P.iron, decal=True)
        if glow > 0.5:
            cv.put(near & (np.abs(u + 0.5) < w), T[2], GLOW, decal=True)
    return m


def star(cv, q, w, h, m, tone):
    """A pearl's glass, starred."""
    for a, b in (((-0.45, -0.6), (0.05, 0.0)), ((0.05, 0.0), (-0.15, 0.7)), ((0.05, 0.0), (0.6, -0.25))):
        cv.line((q[0] + a[0] * w / 2, q[1] + a[1] * h / 2), (q[0] + b[0] * w / 2, q[1] + b[1] * h / 2), m, T[tone], decal=True)


def pearl(cv, c, w, h, glow, crack=False):
    """The heart, `gauge` for a lens this flat: `w` x `h` whole pixels, the edge of its glass included, lit on the
    top left; a round flame, never a square; a glint on the glass whenever it burns. `glow` as `gauge`'s `pulse`."""
    q = cv.T(c)
    q = _r(q[0] - w / 2) + w / 2, _r(q[1] - h / 2) + h / 2

    def lay(g, tone, m, **kw):
        return cv.ellipse(q, w / 2 + g, h / 2 + g, m, flat=T[tone], **kw)
    cv.part()
    if glow >= 1:  # white, over its glass
        lay(1, 1, P.glass)
        lay(0, 0, P.pilot, decal=True)
        return
    out = glow <= -1
    lay(0, 2 if out else 1, RIM)
    cv.ellipse(q, w / 2, h / 2, RIM, flat=T[1 if out else 0], decal=True,
               within=lambda x, y: (x - q[0]) / w + 1.4 * (y - q[1]) / h < 0.12)
    if out:
        lay(-1, 3, P.glass, decal=True)
    else:
        k = 3 if glow < 0.5 else 2 if glow < 0.75 else 1
        lay(-1, k, P.pilot, decal=True)
        if glow >= 0:
            z = 2 if glow >= 0.75 else 2.4
            cv.ellipse(q, w / 2 - z, max(0.6, h / 2 - z), P.pilot, flat=T[k - 1], decal=True)
        cv.disc((q[0] - w / 2 + 2.5, q[1] - h / 2 + 1.5), 0.6, P.pilot, flat=T[1 if glow < 0.5 else 0], decal=True)
    if crack:
        star(cv, q, w, h, RIM if out else P.pilot, 2 if out else 0)


class Cymbalune:
    ID = "cymbalune"
    REGION = "conduits"
    W, H = 32, 24
    BOX = (5, 7, 27, 17)

    # ------------------------------------------------------------------ the pieces
    def flex(self, p, side):
        """How a disc is bent, by column: `side` -1 the top one, 1 the low one."""
        amp, ph, k = p.ring or (0.0, 0.0, 1.0)

        def f(x):
            u = (x - 16.0 - p.dx) / 13.0
            return side * p.bend * np.clip(np.abs(u), 0, 1) ** 3 + amp * np.sin(k * u - ph) * np.clip(np.abs(u), 0, 1) ** 1.5
        return f

    def whip(self, cv, p):
        y = level(p)
        a = math.sin(p.tail)
        x = 1.7 - min(0, p.dx)  # the nut keeps its outline in the frame
        end = lerp2((x, y + 3.4 + a), (x, y + 0.6 + 0.6 * a), p.taut)
        mid = lerp2((3.4, y + 2.6 - 0.8 * a), (4.0, y + 0.4 - 0.5 * a), p.taut)
        pts = bezier((12.0, y), (6.0, y + 0.2), mid, end, 9)  # from inside the waist, which is drawn over it
        cv.part()
        cv.tchain(pts, [0.85 - 0.15 * i / (len(pts) - 1) for i in range(len(pts))], P.iron, flat=T[1])
        cv.tcapsule(pts[0], pts[2], 1.0, 1.0, P.iron, flat=T[2], decal=True)
        q = cv.T(end)
        cv.part()
        cv.disc((_r(q[0]), _r(q[1])), 1.0, P.copper, flat=T[1])
        cv.disc((_r(q[0]) - 0.5, _r(q[1]) - 0.5), 0.56, P.copper, flat=T[0], decal=True)

    def flesh(self, cv, p):
        """The soft body between the discs: a waist, its folds, and the head that looks out at the front."""
        yt, yb = TOP[1] + p.top + 0.5, LOW[1] + p.low - 0.5
        ym, gap = level(p), 2 - p.top + p.low
        pinch = min(4.0, 0.45 * gap)
        cv.part(line=False)  # one with the whip
        rear = bezier((6.5, yt), (7.5 + pinch, ym - 1), (8 + pinch, ym + 1), (8.0, yb), 6)
        front = bezier((25.0, yb), (25.5, ym + 1), (26.0, ym - 1), (26.5, yt), 6)
        cv.tpoly(rear + front, P.flesh, flat=T[3])
        if gap >= 5:  # the folds of the waist, stretched
            for x, s in ((9.0, 2.0), (11.0, 1.0)):
                cv.tline((x, yt + 1), (x + s, ym), P.flesh, inten=T[2], decal=True)
                cv.tline((x + s, ym), (x, yb - 1), P.flesh, inten=T[2], decal=True)
        if not gap:
            return
        hh = min(3.2, 0.5 * gap + 0.4)
        cv.part()
        head = cv.tellipse((23.8, ym), 4.2, hh, P.flesh, flat=T[3])
        cv.tellipse((23.0, ym - 0.35 * hh), 3.4, 0.7 * hh, P.flesh, flat=T[2], decal=True, clip=head)
        cv.tellipse((22.6, ym - hh + 0.6), 1.7, 0.6, P.flesh, flat=T[1], decal=True, clip=head)

    def eyes(self, cv, p):
        """Two moist slits side by side; the wide jaw opens them, the brow stays down."""
        h = 1 if 2 - p.top + p.low < 5 else 2
        x, y = cv.T((22.0, level(p)))
        x, y = _r(x), math.floor(y) + (0.5 if h == 1 else 0.0)
        cv.part(line=False)
        for ex in (x, x + 3):
            if p.eye < 0.25:
                cv.ellipse((ex, math.floor(y) + 0.5), 1.1, 0.55, DARK, flat=T[4], decal=True)
                continue
            cv.ellipse((ex, y), 1.2, 0.6 * h, P.eye, flat=T[1 if p.glow >= 0.5 else 2], decal=True,
                       within=lambda px, py: h == 1 or py - y > -0.76 + 0.35 * (px - ex))
            if h == 2:
                cv.ellipse((ex + 0.5, y + 0.5), 0.56, 0.56, DARK, flat=T[4], decal=True)

    def disc(self, cv, p, side):
        c = (TOP[0], TOP[1] + p.top) if side < 0 else (LOW[0], LOW[1] + p.low)
        (rx, ry), ang = (R_TOP, -p.jaw) if side < 0 else (R_LOW, p.jaw)
        return warped(cv, self.flex(p, side), lambda: beaten(cv, c, rx, ry, ang, side, p.glow))

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=(16, 12), offset=(p.dx, p.dy))
        yt, yb = TOP[1] + p.top, LOW[1] + p.low
        ym = level(p)
        self.whip(cv, p)
        self.flesh(cv, p)
        low = self.disc(cv, p, 1)
        lichen(cv, low, (21.0, yb + 1.0), 1.0, P.lichen)
        self.disc(cv, p, -1)
        fins(cv, (16.0, yt), p.up, -p.jaw, p.sw)
        if p.crack:
            self.split_line(cv, 16.0, yt, p.glow > -1)
        self.eyes(cv, p)
        if p.wires:
            cv.part(line=False)
            for x0, x1, x2 in ((-2, -5, -4), (2, 4, 5)):
                for s, y in ((-1, yt + 2.4), (1, yb - 2.2)):
                    h = y - ym
                    cv.tline((HX + x0, ym + 0.4 * h), (HX + x1, ym + 0.65 * h), P.bare(P.glass), inten=T[1])
                    cv.tline((HX + x1, ym + 0.65 * h), (HX + x2, y), P.bare(P.glass), inten=T[1])
        if p.slit:
            cv.part(line=False)
            cv.tellipse((16.0, ym - 0.2), 10.5, 0.9, GLOW, flat=T[1])
            cv.tellipse((16.0, ym - 0.2), 7.0, 0.7, GLOW, flat=T[0])
        elif p.heart:
            pearl(cv, (HX, ym), *p.heart, p.glow, p.crack)
        if p.rim:
            self.clap_edge(cv)
        for f in p.fx or ():
            f(cv)
        return finish(cv)

    @staticmethod
    def split_line(cv, x, y, fresh):
        """The top disc cracked: white as it breaks, then a dark slit. It parts there (`plate`)."""
        cv.part(line=False)
        for a, b in (((2.2, -2.8), (1.0, -1.0)), ((1.0, -1.0), (2.8, 0.4)), ((2.8, 0.4), (1.8, 2.4))):
            cv.tline((x + a[0], y + a[1]), (x + b[0], y + b[1]), GLOW if fresh else P.flesh, inten=T[0 if fresh else 4], decal=True)

    @staticmethod
    def clap_edge(cv):
        """The clap: a white edge round the whole silhouette, where its outline would be."""
        near = raster._disc_max((cv.mat >= 0).astype(np.int32), cv.R) > 0
        cv.part(line=False)
        cv.put(near & (cv.mat < 0), T[0], GLOW)

    def clips(self):
        F = lambda **kw: self.draw(CyPose(**kw))  # noqa: E731

        def mote(x, y, t, r=0.8):
            return lambda cv: (cv.part(line=False), cv.tdisc((x, y), r, MIST, flat=T[t]))

        def trail(t, y):  # the steam it leaves under its whip: 2 x 2 pixels, one as it goes; on the frame, not tilted
            x, last = _r(4 - 3 * t), t > 0.7
            return lambda cv: (cv.part(line=False), cv.disc((x + 0.5 * last, y + 0.5 * last), 0.56 if last else 1.0, MIST, flat=T[2]))

        # the breath: 2, 3, 4, 4, 3, 2 pixels between the discs
        air = [(0, 0), (-1, 0), (-1, 1), (-1, 1), (-1, 0), (0, 0)]
        idle = [F(top=a, low=b, tail=TAU * i / 6, glow=0.5 if i in (2, 3) else 0.0, up=0.1 if i in (2, 3) else 0.0, eye=blink(i, 6)) for i, (a, b) in enumerate(air)]
        move = [F(dx=1, tilt=0.05, ring=(1.0, TAU * i / 6, 2.6), tail=TAU * i / 6, taut=1.0, sw=0.15 * sway(i, 6),
                  glow=0.5 if i in (2, 3) else 0.0,
                  fx=[trail((i / 6 + k / 2) % 1, 16 + 3 * k) for k in (0, 1)]) for i in range(6)]
        tele = [F(top=-1, low=1, up=0.2, glow=0.25),
                F(top=-2, low=2, up=0.55, glow=0.55, heart=(9, 5), jaw=0.03),
                F(top=-3, low=3, up=1.0, glow=0.75, heart=(9, 7), jaw=0.06),
                F(top=-3, low=5, up=1.0, glow=0.75, heart=(9, 7), jaw=0.09, wires=1.0, fx=[lambda cv: steam_jet(cv, (9.0, 11.0), PI, 5.5, 0.2, MIST, w=1.4, n=4)]),
                F(top=-3, low=5, up=1.0, glow=1.0, heart=(9, 7), jaw=0.09, wires=1.0, dx=1, sw=0.1,
                  fx=[lambda cv: steam_jet(cv, (9.0, 11.0), PI, 7.0, 0.7, MIST, w=1.8, n=5)])]

        def ring_marks(k):  # the air that rings at both ends: two brackets, short and bright, then tall and fading
            def fx(cv):
                for x, s in ((1.5, 1), (30.5, -1)):
                    cv.part(line=False)
                    cv.tchain([(x + s, 8.5 - k), (x, 9.5 - k), (x, 12.5 + k), (x + s, 13.5 + k)], [0.5] * 4, MIST, flat=T[1 + k])
            return fx
        burst = P.bare(P.copper)
        attack = [F(top=1, low=-1, rim=True, slit=True, heart=None, eye=0.0),
                  F(top=1, low=-1, up=0.3, bend=1.6, slit=True, heart=None, eye=0.0,
                    fx=[lambda cv: sparks(cv, (28.5, 12.0), 0.0, 0.3, burst, n=4, r=6.0, spread=1.5),
                        lambda cv: sparks(cv, (3.5, 12.0), PI, 0.3, burst, n=4, r=6.0, spread=1.5, seed=3)]),
                  F(top=0, low=-1, ring=(1.7, 0.0, 6.0), glow=0.5, up=0.15, eye=0.0, tail=1.5, fx=[ring_marks(0)]),
                  F(top=1, low=0, ring=(1.7, PI, 6.0), glow=0.5, up=0.05, eye=0.0, tail=3.0, fx=[ring_marks(1)]),
                  F(glow=-0.5, tail=4.5, fx=[mote(3.2, 11.0, 1, 1.0), mote(1.2, 9.4, 2, 0.7)])]
        hurt = [flash(F(dx=-1, glow=0.0, eye=0.0, up=0.3)), F(dx=1, glow=-0.5, tail=2.0)]
        return [clip("idle", idle, fps=9), clip("move", move, fps=12),
                clip("telegraph", tele, durations=[0.17, 0.18, 0.19, 0.20, 0.21]),
                clip("attack", attack, durations=[0.05, 0.08, 0.20, 0.32, 0.50], events=[(0, "fire")]),
                clip("hurt", hurt, fps=12, loop=False),
                clip("death", self.death(F), fps=10, loop=False)]

    # ------------------------------------------------------------------ the death, plate by plate
    def plate(self, half, rot, x, y):
        """One half of the top disc (-1 rear, 1 front, 0 both), turned by `rot`, its centre at (x, y)."""
        cv = TCanvas(self.W, self.H, rot=rot, center=(x, y))
        beaten(cv, (x, y), R_TOP[0], R_TOP[1], 0.0, -1, -1.0)
        if half <= 0:
            fins(cv, (x, y), 0.0)
        if not half:
            self.split_line(cv, x, y, False)
        if half:
            u = (cv.px - x) * math.cos(rot) + (cv.py - y) * math.sin(rot)
            v = -(cv.px - x) * math.sin(rot) + (cv.py - y) * math.cos(rot)
            cv.erase(half * (u - 2.0 - np.where(np.abs(v) < 0.8, 0.8, -0.2)) < 0)
        return finish(cv)

    def rest(self, low, gap):
        """What stays of it without its top disc: the low one, the flesh that sinks into it, the dark glass."""
        cv = TCanvas(self.W, self.H)
        p = CyPose(low=low, top=low - gap, glow=-1.0, eye=0.0)
        yb = LOW[1] + low
        self.whip(cv, CyPose(top=low - 1, low=low - 1, tail=-PI / 2))
        cv.part()
        cv.tellipse((16.5, yb - 1.6), 8.5, 2.6, P.flesh, bias=-0.15)
        self.disc(cv, p, 1)
        pearl(cv, (HX, yb - 2.5), 7, 5, -1.0, True)
        return finish(cv)

    def death(self, F):
        def steam(age, pts):
            cv = TCanvas(self.W, self.H)
            for k, (x, y, r) in enumerate(pts):
                puff(cv, (x, y), r, MIST, age, k + 1)
            return fade(finish(cv), 0.8)
        return [flash(F(eye=0.0)), F(crack=True, eye=0.0, top=-1),
                over(F(top=-3, low=2, glow=-1.0, eye=0.0, up=0.1, crack=True), steam(0.05, [(9, 13, 2.6)])),
                over(self.rest(2, 4), self.plate(0, 0.52, 17, 8.6), steam(0.15, [(8, 9.5, 3.2), (25, 8, 2.6)])),
                over(self.rest(5, 4), self.plate(-1, 0.4, 14, 13), self.plate(1, 0.7, 18.5, 12.5), steam(0.3, [(8, 6, 3.6), (24, 5.5, 3.2), (16, 8, 2.4)])),
                fade(over(self.rest(5, 4), self.plate(-1, 0.25, 14, 17), self.plate(1, 0.8, 19, 13.5), steam(0.45, [(8, 4.5, 3.6), (24, 4.5, 3.4), (16, 6, 3.0)])), 0.4)]


def _r(v):
    return float(math.floor(v + 0.5))


emit(Cymbalune, __name__)
