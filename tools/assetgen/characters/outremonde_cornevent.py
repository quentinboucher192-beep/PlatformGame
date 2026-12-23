"""Outremonde, les Conduits: the Cornevent (48x48, box 26x28), a living bagpipe on two stilts: a stitched wind bag,
three copper drones for a crest, a chanter for a trunk. Its blast pushes and carries curls of steam."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["conduits"]
AIR = P.bare(P.iron)

# base on the bag (u: -1..1 across it), length, how it fans out around the common lean (radians, + to the back)
DRONES = ((-0.60, 11.0, 0.12), (-0.17, 17.0, 0.0), (0.30, 10.0, -0.16))
TRUNK = {  # the chanter from its root on the bag to its mouth
    "rest": [(0, 0), (3.5, 4), (6.5, 3), (7, -3)], "up": [(0, 0), (4, 3), (6.5, 0), (6.5, -7)],
    "blow": [(0, 0), (2, 0), (3.5, 0), (5, 0)], "limp": [(0, 0), (4, -0.5), (6, 2), (6, 6)],
    "lie": [(0, 0), (3, -1), (5, 0), (7.5, 0)]}


STRAPS = (-0.6, 0.31)  # where they pass on the bag, u


def rad(d):
    return d * PI / 180


class VPose(Pose):
    DEFAULTS = dict(dx=0.0, w=28.0, h=22.0, cx=23.0, foot=43.0, lean=rad(35), sway=(0, 0, 0), press=(0, 0, 0), front=(), step=None, brace=0.0,
                    glow=0.0, r=(4.5, 4.0), eye=1, trunk=("rest", "rest", 0.0), root=None, cheek=0.0, taut=False, crack=False,
                    slack=0.0, loose=None, legs=None, hiss=None, rings=(), wind=None, bubble=None, balls=(), jet=None,
                    glass=None, dim=False, wave=0.0)


class Bag:
    """The sack: a pear squared by its load, `P` its corners; `at(u, v)` a point of it; `wave`: its top lies in folds."""
    P, K = 2.3, 0.10

    def __init__(self, cv, c, rx, ry, wave=0.0):
        self.cv, self.c, self.rx, self.ry, self.wave = cv, c, rx, ry, wave

    def edge(self, v):
        return (1 - np.clip(np.abs(v), 0, 1) ** self.P) ** (1 / self.P) / (1 - self.K * v)

    def top(self, u):
        return self.at(u, -(1 - min(1.0, abs(u) * (1 + self.K)) ** self.P) ** (1 / self.P))

    def at(self, u, v):
        return (self.c[0] + u * self.rx, self.c[1] + v * self.ry)

    def draw(self, m):
        cv, q = self.cv, self.cv.T(self.c)
        cv.part()
        v = (cv.py - q[1]) / self.ry
        u = (cv.px - q[0]) / self.rx * (1 - self.K * v)
        v = np.where(v < 0, v / (1 + self.wave * np.sin(9 * u + 1.0)), v)
        r = (np.abs(u) ** self.P + np.abs(v) ** self.P) ** (1 / self.P)
        nx, ny = np.sign(u) * np.abs(u) ** (self.P - 1) / self.rx, np.sign(v) * np.abs(v) ** (self.P - 1) / self.ry
        n = np.maximum(np.hypot(nx, ny), 1e-6)
        rr = np.clip(r, 0, 1)
        light = cv.light_from_normal(nx / n * rr, ny / n * rr, np.sqrt(1 - rr * rr))
        rim = (nx / n * 0.45 + ny / n * 0.9 > 0.55) & ((1 - r) * min(self.rx, self.ry) < 1.0)  # a cold reflection below
        light = np.clip(light - 0.13, T[3], 1)
        self.mask = cv.put(r <= 1, np.where(rim, np.maximum(light, T[2]), light), m)
        return self.mask

    def strap(self, u0, m):
        """Two pixels of copper round the bag, along one of its meridians."""
        cv, q = self.cv, self.cv.T(self.c)
        v = (cv.py - q[1]) / self.ry
        d = cv.px - (q[0] + u0 * self.rx * self.edge(v))
        tone = np.where(v < -0.55, 0, np.where(v < 0.15, 1, np.where(v < 0.6, 2, 3)))
        tone = np.minimum(3, tone + (d >= 0))
        cv.part()
        band = self.mask & (d >= -1) & (d < 1)
        cv.put(band, np.array(T)[tone], m)

    def buckle(self, u0, m, v=0.05):
        """The buckle of a strap, over the light of the heart: it stays whole when the heart flares."""
        cv = self.cv
        cv.part(line=False)
        x, y = self.at(u0 * float(self.edge(v)), v)
        x, y = math.floor(cv.T((x, y))[0] + 0.5), math.floor(cv.T((x, y))[1]) + 0.5
        box = np.maximum(np.abs(cv.px - x) - 0.5, np.abs(cv.py - y))
        cv.put(self.mask & (box <= 1.5), T[0], m)
        cv.put(self.mask & (box <= 0.5), T[4], m, decal=True)

    def stitches(self, taut):
        """The seam: a furrow and crossed threads, each on its patch of shade; `taut`: it gapes, the threads white."""
        cv, m = self.cv, P.steel if taut else P.iron
        pts = [self.at(u * float(self.edge(-0.5 + 0.12 * u * u)), -0.5 + 0.12 * u * u) for u in np.linspace(-0.97, 0.3, 11)]
        for a, b in zip(pts[:-1], pts[1:]):
            cv.tline(a, b, P.flesh, T[3 if taut else 2], decal=True)
        for u in (-0.84, -0.36, 0.08):
            v = -0.5 + 0.12 * u * u
            x, y = self.at(u * float(self.edge(v)), v)
            x, y = math.floor(x) + 0.5, math.floor(y) + 0.5
            cv.tpoly([(x - 1.5, y - 1.5), (x + 1.5, y - 1.5), (x + 1.5, y + 1.5), (x - 1.5, y + 1.5)], P.flesh, flat=T[3], decal=True)
            cv.tline((x - 1, y - 1), (x + 1, y + 1), m, T[0], decal=True)
            cv.tline((x - 1, y + 1), (x + 1, y - 1), m, T[0], decal=True)

    def creases(self, k):
        """The folds of an empty bag, deeper as it goes slack."""
        for u, s in ((-0.75, 1), (-0.35, 1), (0.1, -1), (0.55, -1), (0.8, -1))[:2 + int(3 * k)]:
            a, b, c = self.at(u, 0.88 - 0.35 * abs(u)), self.at(u + 0.08 * s, 0.55), self.at(u + 0.2 * s, 0.3 - 0.3 * k)
            self.cv.tline(a, b, P.flesh, T[3], decal=True)
            self.cv.tline(b, c, P.flesh, T[3], decal=True)


def drone(cv, base, a, ln):
    """One pipe of the crest, `a` from the vertical towards the back: copper, a green ring, a horn. Returns its mouth."""
    d = (-math.sin(a), -math.cos(a))
    at = lambda s: (base[0] + d[0] * s, base[1] + d[1] * s)  # noqa: E731
    ang = math.atan2(d[1], d[0])
    pipe(cv, [at(-2), at(ln - 2)], 2.0, P.copper)
    if abs(math.sin(a + PI / 4)) < 0.4 or abs(math.cos(a)) < 0.3:  # end on to the light, `pipe` has no bright line
        n = (0.7, -0.7) if a > 0 else (-0.7, -0.7)
        cv.tline((at(0)[0] + n[0], at(0)[1] + n[1]), (at(ln - 4)[0] + n[0], at(ln - 4)[1] + n[1]), P.copper, T[1], decal=True)
    mid = max(4.0, ln * 0.45)
    flange(cv, at(mid), ang, 2.5, P.verdigris, w=1.5)
    drip(cv, at(mid - 1.5), 2.5, P.verdigris, n=1)
    b = 0.0 if abs(a) < 0.38 else math.copysign(0.61, a) if abs(a) < 1.0 else a  # the slopes whose lip is unbroken
    bell(cv, at(ln - 4), polar(at(ln - 4), -PI / 2 - b, 3.5), 2.0, 3.5, P.copper, P.hole)
    return at(ln + 1)


def slit(cv, c, wd, op):
    """An eye `wd` pixels wide. `op` 1: a crescent hanging from a heavy lid, the pupil under it; 2: wide open (it holds
    its breath); 3: screwed up, slanting down to the chanter (it blows); 0: shut."""
    q = cv.T(c)
    x = math.floor(q[0]) + (0.5 if wd % 2 else 0.0)
    y, h = _r(q[1]), wd / 2
    cv.part(line=False)
    cv.disc((x, y + 0.5 * (op == 2)), h + 0.6, P.flesh, flat=T[3])
    if not op:
        cv.capsule((x - h + 0.5, y + 0.5), (x + h - 0.5, y + 0.5), 0.5, 0.5, DARK, flat=T[4])
        return
    u, v = cv.px - x, cv.py - y
    if op == 2:
        white = (u / (h + 0.1)) ** 2 + ((v - 0.5) / 1.75) ** 2 <= 1
    else:
        white = (v >= (0 if op == 1 else 0.4 + 0.5 * u)) & ((u / (h + 0.1)) ** 2 + (v / 2.3) ** 2 <= 1)
    cv.put(white, np.where(u < 1 - h, T[0], T[1]), P.eye)
    top = 0 if op == 2 else 1
    cv.put(white & (np.abs(u - 0.5 * (wd % 2 == 0)) <= 0.5) & (v >= top) & (v <= top + 1), T[4], DARK)


def stilt(cv, hip, foot, m):
    pipe(cv, [hip, (foot[0], foot[1] - 1.5)], 1.5, m)
    cv.part()
    x, y = foot
    cv.tpoly([(x - 1.5, y - 2.5), (x + 1.5, y - 2.5), (x + 3.5, y), (x - 2.5, y)], P.rust, base=0.62)


def smoke(cv, balls):
    """Round billows, (x, y, r, tone) each: all the shades first, so that those that touch make one cloud."""
    cv.part(line=False)
    for lit in (0, 1):
        for x, y, r, tone in balls:
            x, y, r = _r(x), _r(y), max(1.0, _r(2 * r) / 2)
            cv.tdisc((x - 0.3 * lit * r, y - 0.35 * lit * r), r * (1 - 0.35 * lit), P.steam, flat=T[tone + 1 - lit], decal=lit == 1)


def ring(cv, c, rx, ry, tone):
    """A smoke ring, seen from below."""
    x, y = math.floor(c[0]) + 0.5, math.floor(c[1]) + 0.5
    cv.part(line=False)
    d = ((cv.px - x) / rx) ** 2 + ((cv.py - y) / ry) ** 2
    hole = ((cv.px - x) / (rx - 1)) ** 2 + ((cv.py - y) / max(0.6, ry - 1)) ** 2
    cv.put((d <= 1) & (hole > 1), T[tone], P.steam)


class Cornevent:
    ID = "cornevent"
    REGION = "conduits"
    W, H = 48, 48
    BOX = (11, 20, 37, 48)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        rx, ry = p.w / 2, p.h / 2
        bag = Bag(cv, (p.cx, p.foot - ry), rx, ry, p.wave)
        # the stilts
        if p.legs is None:
            for k, x in ((1, 28.5), (0, 17.5)):
                gx, gy = gait(p.step, k * PI, 1.5, 3.0)
                x += (1 if k else -1) * p.brace
                stilt(cv, (x + 0.3 * gx, p.foot - 4), (x + gx, 48 + gy), P.far(P.copper) if k else P.copper)
        else:
            for a, b in p.legs:
                stilt(cv, a, b, P.copper)
        # the crest
        self.mouths = []
        late = []
        for k, (u, ln, fan) in enumerate(DRONES):
            if p.loose is None:
                base, a = bag.top(u), p.lean + fan * (1.0 + 2.2 * p.lean) + p.sway[k]
                base = polar((base[0], base[1] + 0.5), -PI / 2 - a, 1.0 + 0.8 * a)
            else:
                base, a = p.loose[k][:2], rad(p.loose[k][2])
            if k in p.front:
                late.append((base, a, ln))
            else:
                self.mouths.append(drone(cv, base, a, ln - p.press[k] * ln / 17))
            if p.loose is None:  # its neck of leather, tied
                pipe(cv, [polar(base, -PI / 2 - a, -4), polar(base, -PI / 2 - a, 1)], (4.5, 2.6), P.flesh)
                flange(cv, polar(base, -PI / 2 - a, 1.5), -PI / 2 - a, 3.0, P.iron)
        # the bag
        mask = bag.draw(P.flesh)
        if p.h > 8:
            if p.slack:
                bag.creases(p.slack)
            if p.cheek:
                c = bag.at(0.66, 0.12)
                cv.tellipse(c, 4.5 * p.cheek, 4.0 * p.cheek, P.flesh, decal=True, clip=mask, bias=0.08)
            bag.stitches(p.taut)
            lichen(cv, mask, bag.at(-0.72, 0.62), 1.5, P.lichen, seed=2)
        for u in STRAPS:
            bag.strap(u, P.copper)
        for q in late:
            drone(cv, *q)
        # the chanter
        a, b, k = p.trunk
        o = p.root or (p.cx + 0.5 * rx + 5.5, _r(bag.c[1] + 1.0))
        pts = bezier(*[(o[0] + s[0] * (1 - k) + t[0] * k, o[1] + s[1] * (1 - k) + t[1] * k) for s, t in zip(TRUNK[a], TRUNK[b])], n=8)
        pipe(cv, pts, 2.0, P.copper)
        flange(cv, pts[0], math.atan2(pts[1][1] - pts[0][1], pts[1][0] - pts[0][0]), 3.0, P.iron, w=1.5)
        for s in (2, 4, 6):
            cv.tdisc(pts[s], 0.56, DARK, flat=T[4], decal=True)
        d = math.atan2(pts[-1][1] - pts[-2][1], pts[-1][0] - pts[-2][0])
        self.mouth = polar(pts[-1], d, 1.0)
        bell(cv, polar(pts[-1], d, -2.0), self.mouth, 2.0, 3.0, P.copper, P.hole)
        # the heart, the eyes
        c = (bag.at(-0.13, 0)[0], bag.c[1] + 1.0) if p.glass is None else p.glass
        self.heart = c
        if p.crack:
            y = [bag.at(u, v) for u, v in ((-0.5, -0.75), (-0.2, -0.4), (-0.32, -0.1), (0.1, 0.35), (0.0, 0.8))]
            for s, t in zip(y[:-1], y[1:]):
                cv.tline(s, t, P.steel, T[0], decal=True)
        gauge(cv, c, p.r, P.pilot, pulse=p.glow, crack=p.crack)
        if p.dim:  # the flame flickers in the blast: its tint alone, never its size
            cv.tdisc((math.floor(c[0]) + 0.5, math.floor(c[1]) + 0.5), 3.5, P.pilot, flat=T[1], decal=True)
        if p.h > 8:
            for u in STRAPS:
                bag.buckle(u, P.copper)
        if p.eye is not None:
            x = max(bag.at(0.6, 0)[0], math.ceil(bag.at(STRAPS[1], 0)[0] + 0.5) + 3)  # a dark pixel between the strap and it
            y = bag.at(0, -0.30)[1]
            slit(cv, (x, y), 4, p.eye)
            slit(cv, (x + 4.4, y), 3, p.eye)
        # the steam
        if p.hiss is not None:
            for k, s in ((0, -2.2), (2, -1.2)):
                steam_jet(cv, self.mouths[k], s, 5.0, p.hiss + 0.3 * k, P.steam, w=1.2, n=4)
        if p.bubble is not None:
            m = self.mouths[1]
            smoke(cv, [(m[0] + 1 - p.bubble, m[1] - 2.5 - p.bubble, 1.0, 1 + p.bubble)])
        for k, age in p.rings:
            a = p.lean + DRONES[k][2]
            m = self.mouths[k]
            if m[1] - 1 - 3 * age > 2.2:
                ring(cv, (m[0] - 3 * age * math.sin(a), m[1] - 1 - 3 * age), 2.5, 1.5, 1 if age < 2 else 2)
        if p.wind is not None:
            x, y = math.floor(self.mouth[0]) + 2.5, _r(self.mouth[1]) + 0.5
            cv.part(line=False)
            for y0, y1, late, m, tone in ((-1.5, -4, 0, AIR, T[0]), (1.5, 4, 0, AIR, T[0]), (0, 0, 3, P.steam, T[1])):
                gap = (p.wind * 6 + late) % 6  # a break in the stroke runs out with the air, a pixel a frame
                for a, b in ((0, gap - 0.7), (gap + 0.7, 6)):
                    if b - a > 1.2:
                        cv.tline((x + a, y + lerp(y0, y1, a / 6)), (x + b, y + lerp(y0, y1, b / 6)), m, tone)
        if p.jet is not None:
            steam_jet(cv, bag.top(-0.15), -PI / 2 - 0.1, 16.0, p.jet, P.steam, w=3.0, n=8)
        if p.balls:
            smoke(cv, p.balls)
        return finish(cv)

    def clips(self):
        F = lambda *base, **kw: self.draw(VPose(**dict(*base, **kw)))  # noqa: E731
        idle = [F(w=w, h=22 + 0.5 * (w - 28), lean=rad(35 - 2 * breath(i, 6)), glow=0.5 * breath(i, 6), eye=i != 4, sway=[rad(2) * sway(i - k, 6) for k in range(3)],
                  press=(0, i in (3, 4), 0), bubble={3: 0, 4: 1}.get(i))
                for i, w in enumerate((28, 29, 30, 30, 29, 28))]
        walk = [F(step=TAU * i / 6, cx=23 + (0, 1, 0, 0, -1, 0)[i], foot=43 - (0, 1, 1, 0, 1, 1)[i], glow=0.3,
                  sway=[rad(7 if k else 3) * sway(i - k, 3) for k in range(3)]) for i in range(6)]
        tele = [F(w=(30, 32, 34, 34, 36)[i], h=(22, 24, 26, 26, 28)[i], cx=(23, 22, 22, 22, 22)[i], foot=(43, 44, 45, 45, 46)[i],
                  lean=rad((25, 12, 0, 0, 0)[i]), glow=(0.25, 0.5, 0.5, 0.75, 1.0)[i], dx=(0, 0, 0, -1, 1)[i], press=(0, (0, 0, 1.5, 1.5, 1.5)[i], 0),
                  r=((4.5, 4.0), (5, 4.5), (5, 5), (4.5, 4.5), (4, 4))[i], taut=i > 2, eye=2 if i > 1 else 1, cheek=(0, 0.6, 1, 1, 1)[i],
                  trunk=("rest", "up", (0, 0.2, 0.5, 0.8, 1)[i]), hiss=i / 5 if i > 2 else None) for i in range(5)]
        blow = [F(w=w, h=h, cx=19, eye=3, foot=45, lean=rad(2), sway=[rad(4) * (-1) ** (i + k) for k in range(3)], brace=2.5,
                  press=[1.5 + 1.5 * ((i - 2 * j) % 6 < 2) for j in (1, 0, 2)],
                  glow=1.0, dim=i % 2 == 1, r=(3.5, 3.5), cheek=0.9, taut=True,
                  trunk=("blow", "blow", 0), wind=i / 6,
                  rings=[(k, (i - 2 * j) % 6) for j, k in enumerate((1, 0, 2)) if (i - 2 * j) % 6 < 4])
                for i, (w, h) in enumerate(((32, 24), (31, 23), (29, 22), (28, 21), (29, 22), (31, 23)))]
        out = dict(glow=-1, slack=1, legs=())
        flat = dict(out, eye=None, cx=24, w=27, h=6, foot=48, glass=(23, 45), r=(3, 3), front=(1,), trunk=("lie", "lie", 0), wave=0.25,
                    root=(35, 45.5), loose=((13, 45, 90), (28, 40, 84), (30, 42, -56)))

        def clouds(t):  # three clouds that rise and come apart in small balls
            return [(x + a * (1 + 0.9 * t), y - v * t + b * (1 + 0.8 * t), r * (1 - 0.4 * t), 1 + (t > 0.7))
                    for x, y, v in ((17, 24, 7), (27, 18, 10), (36, 26, 8)) for a, b, r in ((-2.5, 1, 2.2), (0.5, -0.5, 3.0), (3, 1.5, 1.8))]
        dead = [
            F(glow=0.3, crack=True, eye=0, w=29, lean=rad(20), sway=(0.1, -0.1, -0.2), trunk=("rest", "limp", 0.4),
              balls=[(11, 24, 1.5, 1), (13, 23, 1.0, 1)]),
            F(glow=-1, eye=0, w=27, h=20, foot=44, brace=2, slack=0.5, trunk=("rest", "limp", 0.8),
              loose=((14, 28, 72), (22, 25, -16), (29, 26, -60)), balls=[(10, 20, 2.0, 1), (13, 18, 1.5, 1), (31, 16, 1.5, 1), (33, 15, 1.0, 1)]),
            F(out, eye=0, w=24, h=16, foot=47.5, trunk=("limp", "limp", 0), jet=0.3, legs=(((30, 44), (33, 48)), ((14, 44), (10, 48))),
              loose=((15, 41, 84), (22, 34, -36), (29, 36, -72))),
            F(out, eye=None, w=25, h=9, foot=48, glass=(23, 44), r=(3.5, 3.5), front=(1,), trunk=("limp", "lie", 0.6), wave=0.12,
              root=(34, 43), loose=((14, 45, 89), (24, 39, 60), (29, 41, -52)), balls=clouds(0)),
            F(flat, balls=clouds(0.5)),
            fade(F(flat, balls=clouds(1.0)), 0.4)]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.16, 0.17, 0.18, 0.19, 0.20]),
            clip("attack", blow, fps=12, loop=True, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0, lean=rad(29), glow=-0.5)), F(dx=1, glow=-0.5)], fps=12, loop=False),
            clip("death", [flash(F(eye=0))] + dead, fps=9, loop=False),
        ]


def lerp(a, b, k):
    return a + (b - a) * k


def _r(v):
    return math.floor(v + 0.5)


emit(Cornevent, __name__)
