"""Outremonde, les Racines suspendues: the Marcotte (48x32, box 26x18), an arched root that walks like an inchworm,
plunges its head into the ground and makes shoots burst under the player. A low arch under a sail of leaves, a drop
of sap hanging from its top."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
R = 3.0        # the arch is six pixels thick
FOOT = 29.0    # the centre of a foot on the ground (the frame's last row is the ground)
CREST = (0.26, 0.40, 0.53, 0.66)   # where the four dorsal leaves stand along the arch (fractions of its length)
VEIL = [0.15 + 0.082 * k for k in range(9)]  # the plumage: short leaves lying back along the arch, like tiles


def _i(v):
    return int(v + 0.5)


class MPose(Pose):
    DEFAULTS = dict(cx=23.0, spread=24.0, top=10.0, lr=0.0, lf=0.0,       # the arch: feet, top row, lifted feet
                    hup=0.0, hfw=0.0, eye=1.0, wide=False, wk=0.0,         # the head, its eye, its whiskers
                    cr=0.0, lean=0.0, fl=(0, 0, 0, 0),                      # the crest: raised, pushed, each leaf
                    loop=False, hole=0,                                      # the neck looped into the ground, the hole
                    sw=0.0, glow=0, pearl=None, ground=0, crumbs=(),        # the drop, the pearl of sap, the earth
                    tail=0.0, stain=0, broken=0, loose=())


def spine(p0, c0, c1, p3, n=48):
    """The arch's centre line and `at(f)`: the point at the fraction `f` of its length and the unit tangent there."""
    pts = bezier(p0, c0, c1, p3, n + 1)
    acc = [0.0]
    for a, b in zip(pts[:-1], pts[1:]):
        acc.append(acc[-1] + math.dist(a, b))

    def at(f):
        s = max(0.0, min(1.0, f)) * acc[-1]
        i = max(0, min(n - 1, int(np.searchsorted(acc, s)) - 1))
        a, b = pts[i], pts[i + 1]
        ln = (acc[i + 1] - acc[i]) or 1.0
        return lerp2(a, b, (s - acc[i]) / ln), ((b[0] - a[0]) / ln, (b[1] - a[1]) / ln)
    return pts, at


def dot(cv, x, y, m, tone):
    """One pixel (the same dot, round, at xK)."""
    cv.disc((math.floor(x) + 0.5, math.floor(y) + 0.5), 0.56, m, flat=T[tone])


def rings(cv, at, fracs, r=R):
    """The creases of the bark: from the outer edge to just past the middle."""
    for f in fracs:
        (x, y), (tx, ty) = at(f)
        cv.tline((x - ty * 0.8, y + tx * 0.8), (x + ty * r, y - tx * r), P.bark, inten=T[3], decal=True)


def blade(cv, base, ang, ln, wd, m, curl=1.0, shade=False):
    """A leaf from `base` towards `ang`, its centre line bent back by `curl` pixels at the tip: deep at the base, pale
    at the tip, its lit side lighter, the bands following the curve; a midrib (on a leaf too small for it: only at xK)."""
    L = frame(base, ang)
    c, s = math.cos(ang), math.sin(ang)
    side = -1.0 if 0.62 * s - 0.78 * c < 0 else 1.0  # which side of the midrib the light falls on

    def bend(t):
        return -curl * t * t

    def half(t):
        return wd * (0.45 * (1 - t) ** 3 + math.sin(PI * t ** 0.8) ** 0.85)
    ts = [k / 10 for k in range(10)]
    pts = ([L(t * ln, bend(t) - half(t)) for t in ts] + [L(ln, bend(1.0))]
           + [L(t * ln, bend(t) + half(t)) for t in reversed(ts)])
    t = np.clip(((cv.px - base[0]) * c + (cv.py - base[1]) * s) / ln, 0, 1)
    v = (-(cv.px - base[0]) * s + (cv.py - base[1]) * c - bend(t)) / wd
    tone = 3.35 - 2.5 * (t - 0.10 * v * v) - 0.75 * np.clip(v * side, -1, 1)
    cv.part()
    if shade:  # its shadow on the leaves under its tip
        leaves = np.isin(cv.mat, [cv._mid(P.leaf), cv._mid(P.moss)])
        cv.poly([(x + 0.9 * c, y + 0.9 * s + 0.3) for x, y in pts], P.leaf, flat=T[4], decal=True, clip=leaves)
    mask = cv.poly(pts, m, flat=np.array(T, np.float32)[np.clip(np.floor(tone + 0.5), 0, 4).astype(int)])
    if cv.R > 1 or wd > 2.2:
        mid = [L(t * ln, bend(t)) for t in (0.08, 0.3, 0.52, 0.74)]
        for a, b in zip(mid[:-1], mid[1:]):
            if cv.R > 1:
                cv.capsule(a, b, 0.32, 0.22, P.leaf, flat=T[3], decal=True, clip=mask)
            else:
                cv.line(a, b, P.leaf, inten=T[3], decal=True)
    return L(ln, bend(1.0))


def rootlet(cv, p0, p1, p2, m, tone, fork=None):
    """A rootlet one pixel thick, from inside the wood at `p0`, curving by `p1` down to `p2`; `fork`: a second tip."""
    cv.part(line=False)
    pts = [((1 - t) ** 2 * p0[0] + 2 * t * (1 - t) * p1[0] + t * t * p2[0],
            (1 - t) ** 2 * p0[1] + 2 * t * (1 - t) * p1[1] + t * t * p2[1]) for t in (0, 0.25, 0.5, 0.75, 1)]
    for a, b in list(zip(pts[:-1], pts[1:])) + ([(pts[2], fork)] if fork else []):
        a, b = [(min(45.5, max(1.5, x)), min(31.4, y)) for x, y in (a, b)]
        cv.tline(a, b, m, inten=T[tone])


def head(cv, x, y, r=4.0):
    """The knob of pale wood (its lightest tone is far below the heart's)."""
    cv.part()
    cv.tellipse((x, y), r, r, P.bark, bias=0.05)


def shut(cv, x, y):
    """The closed eye: a lowered lid, one dark stroke."""
    cv.part(line=False)
    for x0, y0, x1, y1 in ((-1, 0, 0, 1), (0, 1, 1, 1), (1, 1, 2, 0)):
        cv.tline((x + x0, y + y0 - 0.5), (x + x1, y + y1 - 0.5), P.bark, inten=T[4])


def drop(cv, c, glow):
    """The heart: a drop of sap about `c`, pixel-true. glow -1 dull, 0 at rest, 1 the pulse, 2 swollen (a telegraph from
    here on), 3 its middle white, 4 ablaze, 5 at its peak: bigger, whiter, its halo wider, every time."""
    r, edge, body, core, halo = {-1: (2.0, 3, 2, 0.0, 0.0), 0: (2.0, 2, 1, 0.75, 0.0), 1: (2.0, 1, 1, 1.0, 0.0),
                                 2: (2.5, 2, 1, 1.1, 0.0), 3: (2.5, 1, 1, 1.5, 0.8), 4: (2.5, 1, 1, 1.5, 1.6),
                                 5: (3.0, 1, 1, 2.2, 2.0)}[glow]
    o = 0.5 if r == 2.5 else 0.0  # an odd drop is centred on a pixel, an even one on a corner
    cx, cy = math.floor(c[0] + 0.5) + o, math.floor(c[1] + 0.5) + o
    h = r + (1.6 if r < 3 else 2.0)  # the height of the tip above the centre
    k = r / (h + 0.8)  # the two sides are tangent to the disc
    tx, ty = r * math.sqrt(1 - k * k), r * k
    tip = [(cx - 0.55, cy - h), (cx + 0.55, cy - h), (cx + tx, cy - ty), (cx, cy), (cx - tx, cy - ty)]
    cv.part(line=False)
    if halo:
        cv.disc((cx, cy - 0.5), r + halo, P.sap, flat=T[3])
        if halo > 1:
            cv.disc((cx, cy - 0.5), r + halo / 2, P.sap, flat=T[2])
            for dx, dy in (((-5, -2), (5, -1), (-4, 4), (4, 4)) if glow == 4 else
                           ((-7, 1), (6, -3), (-5, 6), (5, 6), (0, 7))):  # the sparks fly out
                dot(cv, cx + dx, cy + dy, P.sap, 1)
    mask = cv.disc((cx, cy), r, P.sap, flat=T[edge]) | cv.poly(tip, P.sap, flat=T[edge])
    if edge != body:
        cv.disc((cx - 0.75, cy - 0.75), r, P.sap, flat=T[body], clip=mask)
        cv.poly(tip, P.sap, flat=T[body], clip=mask)
    if core:
        up = 1.0 if r == 2.0 else 0.0
        cv.disc((cx, cy - up), core, P.sap, flat=T[0], clip=mask)


class Marcotte:
    ID = "marcotte"
    W, H = 48, 32
    BOX = (11, 14, 37, 32)   # pivot [24, 32]

    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        if p.broken:
            self.pieces(cv, p)
            return finish(cv)
        xr, xf = p.cx - p.spread / 2, p.cx + p.spread / 2
        yr, yf, ya = FOOT - p.lr, FOOT - p.lf, p.top + R
        yc = (8 * ya - yr - yf) / 6  # the control height that puts the top of the arch at `ya`
        pts, at = spine((xr, yr), (xr, yc), (xf, yc), (xf, yf))

        def sail(row):  # the back row: four dorsal leaves; the front row: the plumage, like tiles
            fracs, m = ((CREST, P.leaf), (VEIL, P.moss))[row]
            if row and (p.loop or p.hup > 3):  # the neck covers the last one
                fracs = fracs[:-1]
            for k, f in enumerate(fracs):
                (x, y), (tx, ty) = at(f)
                mid = 1.0 - abs(2 * k / (len(fracs) - 1) - 1.0)  # 0 at both ends, 1 in the middle
                fl = 0.14 * p.fl[k % 4]
                if row == 0:
                    an = math.atan2(-tx, ty)  # the outward normal
                    a = -PI / 2 + (0.5 + 0.35 * max(0.0, p.cr)) * (an + PI / 2) - (0.30 - 0.40 * p.cr + p.lean + fl)
                    blade(cv, (x + ty, y - tx), a, (7.8 + 2.4 * mid) * (1.0 + 0.04 * p.cr), 2.5, m,
                          curl=1.8 - 0.9 * max(0.0, p.cr))
                else:
                    out = max(0.25, 0.62 + 0.40 * p.cr - 0.5 * p.lean - 0.7 * fl)  # how far from the bark it stands
                    a = math.atan2(-ty, -tx) + out
                    blade(cv, (x + 1.2 * ty, y - 1.2 * tx), a, 5.6 + 0.8 * mid, 1.9, m, curl=1.0 - 0.5 * max(0.0, p.cr),
                          shade=p.cr > -0.5)
        sail(0)

        # the arch of bark
        cv.part()
        n = len(pts) - 1
        arch = cv.tchain(pts[::4], [R] * (n // 4 + 1), P.bark, bias=-0.13)
        for x, y, lift in ((xr, yr, p.lr), (xf, yf, p.lf)):
            if lift < 0.5:  # a planted foot is flat on the ground
                arch |= cv.tcapsule((x, y), (x, 34.0), R, R, P.bark, bias=-0.13)
                arch |= cv.tcapsule((x, 31.2), (x, 34.0), R + 0.7, R + 0.7, P.bark, bias=-0.2)  # it spreads
        rings(cv, at, [k / 9 for k in range(1, 9)])
        for f, d in ((0.16, 1.2), (0.47, -1.0), (0.78, 1.0)):  # three pale knots
            (x, y), (tx, ty) = at(f)
            cv.disc((math.floor(x + ty * d) + 0.5, math.floor(y - tx * d) + 0.5), 0.56, P.bark, flat=T[0], decal=True)
        for (y0, x1, y1, x2, y2), k in zip(((1.5, -6, 1.5, -9, 2.4), (-0.7, -5.5, -1.2, -7.5, 0.4),
                                            (-2.7, -4.5, -3.8, -5.5, -2.5)),
                                           (0.2, 0.6, 0.7)):
            t = k * p.tail  # the tail: three rootlets behind the back foot
            rootlet(cv, (xr - 2.2, yr + y0), (xr + x1, yr + y1 - 0.4 * t), (xr + x2, yr + y2 - t), P.bark, 1)
        sail(1)
        # the neck and the head, a knob of wood
        hx, hy = math.floor(xf + 2 + p.hfw + 0.5), math.floor(24 - p.hup + 0.5)
        buried = hy >= 29
        (sx, sy), _ = at(0.80 if p.loop else 0.88)
        if p.hole and not buried:
            self.earth(cv, hx, p.hole)
        cv.part()
        neck = bezier((sx, sy), (sx + 5.0, sy - 5.0), (hx + 0.5, sy - 5.0), (hx, hy), 13)
        if p.loop:  # it arches forward, then plunges
            cv.tchain(neck, [2.4 - 0.05 * k for k in range(13)], P.bark, bias=-0.04)
        else:
            cv.tchain([(sx, sy), ((sx + hx) / 2, (sy + hy) / 2), (hx, hy)], [2.4, 2.4, 2.6], P.bark, bias=-0.06)
        cv.part(line=False)
        if buried:  # a cap of head at ground level, in the hole it dug; the sap runs down the neck to it
            cv.part()
            cv.tellipse((hx, 32.0), 3.4, 3.4, P.bark, bias=-0.02)
            if p.pearl is not None:
                i = _i(p.pearl * 12)
                for k in (2, 1):
                    dot(cv, neck[i - k][0] - 0.5, neck[i - k][1] - 0.5, P.sap, 2)
                cv.disc((math.floor(neck[i][0] + 0.5), math.floor(neck[i][1] + 0.5)), 1.0, P.sap, flat=T[1], decal=True)
            self.earth(cv, hx, 3)
        else:
            head(cv, hx, hy)
            cv.part(line=False)
            if p.wide:  # a round eye in a wide knothole, the pupil in the middle: startled
                cv.disc((hx + 0.5, hy - 0.5), 2.6, P.bark, flat=T[4])
                eye(cv, (hx + 0.5, hy - 0.5), 1.5, P.eye, look=(0.0, 0.0))
            elif p.eye <= 0.0:
                shut(cv, hx + 1, hy - 1)
            else:
                if p.eye >= 1.0:  # the eye sits in a knothole; a lid of wood closes it
                    cv.disc((hx + 1, hy - 1), 1.6, P.bark, flat=T[4])
                eye(cv, (hx + 1, hy - 1), 1.0, P.eye, open=p.eye, look=(1.0, 1.0), lid=P.bark)
            if p.loop:  # plunging: the longest rootlet of the chin is swept back
                rootlet(cv, (hx - 2.5, hy - 1.5), (hx - 4.0, hy - 1.8), (hx - 5.5, hy - 3.0), P.bark, 0)
            else:  # a beard of three rootlets hangs from the chin, unequal, the longest forked
                w = p.wk
                rootlet(cv, (hx + 1.5, hy + 2.0), (hx + 5.0, hy + 2.0 - 0.5 * w), (hx + 5.2, hy + 7.4 - 0.6 * w), P.bark, 0,
                        fork=(hx + 6.8, hy + 4.6 - w))
                rootlet(cv, (hx + 0.5, hy + 2.5), (hx + 2.8, hy + 3.5), (hx + 2.2 + 0.5 * w, hy + 6.2), P.bark, 0)
                rootlet(cv, (hx - 1.5, hy + 2.5), (hx - 0.3, hy + 4.0), (hx - 0.8 + 0.5 * w, hy + 5.2), P.bark, 1)

        # the heart: a drop of sap hanging from the top of the arch
        (ax, ay), _ = at(0.5)
        if p.glow > -2:
            dx, dy = ax - 1 + p.sw, ay + R + (5 if p.glow < 4 else 6)
            cv.part(line=False)
            cv.tline((ax - 0.5, ay + R + 0.5), (dx + 0.5, dy - 3.5), P.sap, inten=T[3])
            cv.disc((math.floor(ax - 0.5) + 0.5, math.floor(ay + R - 0.5) + 0.5), 0.56, P.sap,
                    flat=T[3 if p.glow < 2 else 2], decal=True)  # where the sap seeps from the bark
            drop(cv, (dx, dy), p.glow)
        self.ground(cv, p)
        return finish(cv)

    @staticmethod
    def earth(cv, x, size):
        """The earth thrown up around the hole at `x`: a low ragged rim, darker and flatter than the bark; `size` 3
        around the buried head, 2 the open hole it leaves, 1 what falls back."""
        w = (0, 3.4, 4.8, 5.6)[size]
        h = (0, 1.3, 2.7, 2.7)[size]
        rim = [(-1.0, 0.0), (-0.86, 0.6), (-0.66, 0.65), (-0.5, 1.0), (-0.4, 0.8), (-0.26, 0.3), (0.26, 0.3), (0.38, 0.8),
               (0.56, 1.1), (0.74, 0.62), (0.88, 0.6), (1.0, 0.0)]
        cv.part()
        cv.poly([(x + u * (w + 0.4), 32.4 - v * (h + 0.7)) for u, v in rim], P.bark, flat=T[4])
        cv.poly([(x + u * w, 32.4 - v * h) for u, v in rim], P.bark, flat=T[3])
        for u, v in ((-0.55, 0.75), (0.5, 0.9), (-0.8, 0.2))[:size]:  # the clods on the rim catch the light
            dot(cv, x + u * w, 32.0 - v * h, P.bark, 1)

    def ground(self, cv, p):
        """What lies on the ground or flies off it: the spilt sap, the glowing line, the crumbs of earth."""
        cv.part(line=False)
        if p.stain == 1:  # the drop has just burst: a low dome, two droplets
            cv.ellipse((22.0, 32.0), 3.2, 2.2, P.sap, flat=T[3])
            dot(cv, 20, 30, P.sap, 2)
            for x, y in ((17, 29), (26, 28)):
                dot(cv, x, y, P.sap, 3)
        elif p.stain:  # ... then a flat puddle
            cv.ellipse((22.0, 32.0), 3.6, 1.15, P.sap, flat=T[4])
            cv.ellipse((21.8, 32.0), 2.4, 0.9, P.sap, flat=T[3])
        if p.ground:  # the light under the earth: a line, then the burst
            x = p.ground[0]
            cv.capsule((x - 4.0, 31.5), (x + 4.0, 31.5), 0.5, 0.5, P.sap, flat=T[2])
            cv.capsule((x - 2.0, 31.5), (x + 2.0, 31.5), 0.5, 0.5, P.sap, flat=T[1])
            if p.ground[1] > 1:
                cv.capsule((x - 5.5, 31.5), (x + 5.0, 31.5), 0.5, 0.5, P.sap, flat=T[1])
                cv.capsule((x - 3.0, 31.5), (x + 3.0, 31.5), 0.5, 0.5, P.sap, flat=T[0])
                for dx, y in ((-4, 28), (4, 27), (-3, 25), (3, 24)):
                    dot(cv, x + dx, y, P.sap, 1)
        cv.part()
        for x, y, tone, w, h in p.crumbs:  # the clods, two pixels wide or high
            cv.capsule((x + 0.5, y + h / 2), (x + w - 0.5, y + h / 2), h / 2 + 0.08, h / 2 + 0.08, P.bark, flat=T[tone])
        for x, y, tone in p.loose:
            dot(cv, x, y, P.leaf, tone)

    @staticmethod
    def split(cv, c, r, side):
        """The pale wood of a broken end, splintered towards `side`."""
        x, y = c
        cv.part(line=False)
        cv.poly([(x - side, y - r), (x + 2.0 * side, y - r), (x + 0.6 * side, y - 0.2 * r), (x + 2.6 * side, y + 0.3 * r),
                 (x + 0.4 * side, y + r), (x - side, y + r)], P.root, flat=T[1])
        cv.poly([(x - side, y), (x + 1.6 * side, y + 0.3 * r), (x + 0.4 * side, y + r), (x - side, y + r)], P.root,
                flat=T[2])

    def pieces(self, cv, p):
        """The death: the arch broken in the middle (1), then two logs on the ground (2), then what is left (3)."""
        if p.broken == 1:
            for x, y, a, ln in ((9.0, 24.0, -2.7, 7.0), (13.0, 21.5, -2.1, 7.5), (35.5, 23.0, -0.9, 7.0)):
                blade(cv, (x, y), a, ln, 2.4, P.leaf, curl=1.4)  # the last leaves hang on
            for pts in ([(9.0, FOOT), (9.5, 25.0), (12.5, 22.0), (17.5, 25.0)],
                        [(37.0, FOOT), (37.0, 25.5), (34.5, 23.0), (30.0, 26.5)]):
                cv.part()
                cv.tchain(pts, [R, R, R, 2.5], P.bark, bias=-0.13)
                cv.tcapsule(pts[0], (pts[0][0], 34.0), R, R, P.bark, bias=-0.13)
            for a, b in (((13.5, 20.0), (11.5, 24.5)), ((34.0, 21.5), (35.5, 26.0)), ((7.0, 27.5), (11.5, 27.5))):
                cv.tline(a, b, P.bark, inten=T[3], decal=True)
            self.split(cv, (18.6, 25.6), 2.3, 1)
            self.split(cv, (28.8, 27.2), 2.3, -1)
            for x, y, a in ((14.5, 21.0, 2.7), (11.0, 22.5, 2.4), (32.5, 23.0, 0.8)):
                blade(cv, (x, y), a, 5.0, 1.8, P.moss)
            head(cv, 40.0, 27.5)
            shut(cv, 41, 26.5)
        else:
            r = 2.5 if p.broken == 2 else 1.6
            y = 32.0 - r
            (a0, a1), (b0, b1) = (((7.0, 17.0), (28.0, 37.0)), ((8.5, 15.5), (30.5, 37.5)))[p.broken - 2]
            for x0, x1 in ((a0, a1), (b0, b1)):
                cv.part()
                cv.tcapsule((x0, y), (x1, y), r, r, P.bark, bias=-0.1)
                for x in (x0 + 2.5, x1 - 3.5):
                    cv.tline((x, y - r), (x, y + r), P.bark, inten=T[3], decal=True)
            self.split(cv, (a1 + 0.5, y), r - 0.4, 1)
            self.split(cv, (b0 - 0.5, y), r - 0.4, -1)
            if p.broken == 2:
                head(cv, 39.5, 29.0, 3.0)
                shut(cv, 40, 28.5)
                for x, yy, a in ((14.0, 28.5, -2.8), (31.0, 28.5, -0.4), (22.0, 30.5, -0.2)):
                    blade(cv, (x, yy), a, 5.5, 1.7, P.leaf, curl=0.8)  # the leaves fall on the logs
            else:
                blade(cv, (20.5, 30.6), -0.15, 6.5, 1.6, P.leaf, curl=0.8)  # one leaf is left
        self.ground(cv, p)

    def clips(self):
        F = lambda **kw: self.draw(MPose(**kw))  # noqa: E731
        idle = [dict(), dict(top=9, sw=-1, fl=(1, 0, -1, 0), wk=1, tail=-1), dict(top=9, glow=1, hup=1, fl=(0, -1, 0, 1)),
                dict(sw=1, fl=(-1, 0, 1, 0), wk=-1, tail=1)]
        walk = [dict(sw=0.0),
                dict(spread=20, top=7.5, lean=0.35, sw=-1, tail=2, fl=(1, 1, 0, 0)),              # the back foot slides in
                dict(spread=16, top=7, lean=0.4, cr=-0.2, sw=-1, hup=1, tail=1),                  # ... and plants: high
                dict(spread=20, top=8.5, lf=2, hup=2, hfw=1, lean=0.1, sw=0, wk=-1),              # the front foot lifts
                dict(spread=26, top=11, lean=-0.3, sw=1, wk=1, tail=-1, fl=(0, 0, 1, 1)),         # ... and plants: long
                dict(spread=25, top=10.5, lean=-0.1, sw=1, glow=1, tail=-1)]
        # clods of earth: x, y, tone, width, height; always clear of the head and the neck
        dig = [(36, 27, 1, 2, 1), (45, 25, 0, 1, 1), (35, 23, 0, 1, 1), (45, 28, 1, 1, 1)]
        spray = [(41, 26, 0, 2, 2), (45, 26, 1, 1, 2), (42, 8, 0, 2, 2), (45, 11, 1, 1, 2), (38, 7, 1, 2, 1)]
        dive = dict(loop=True, hup=-9, tail=1)
        tele = [dict(hup=8, hfw=2, wide=True, cr=0.35, glow=1, top=9.5, wk=-1),
                dict(loop=True, hup=-2, hfw=4, eye=0.5, cr=0.55, glow=2, top=9, lean=-0.2, cx=22, spread=23),
                dict(dive, hfw=6, cr=0.7, glow=3, top=9, cx=22, spread=22, crumbs=dig),
                dict(dive, hfw=7, cr=1.0, glow=4, top=8, cx=22, spread=20, pearl=0.52, tail=2,
                     crumbs=[(35, 28, 1, 1, 1), (45, 27, 1, 1, 1)]),
                dict(dive, hfw=8, cr=1.35, glow=5, top=8, cx=22, spread=18.5, sw=1, pearl=0.86, ground=(41, 1), tail=3,
                     fl=(1, 0, 0, -1))]
        attack = [dict(dive, hup=-8, hfw=7, cr=0.5, lean=0.4, glow=4, top=7.5, lr=2, lf=2, spread=20, cx=22,
                       ground=(41, 2), tail=3),
                  dict(hup=6, hfw=2, cr=0.5, lean=-0.6, glow=2, top=9.5, crumbs=spray, wide=True, wk=1.5, hole=2),
                  dict(hup=6, hfw=1, eye=0.5, cr=0.2, lean=0.3, glow=1, top=10.5, wk=-1, hole=1,
                       crumbs=[(43, 28, 0, 2, 1), (45, 25, 1, 1, 1)]),
                  dict(hup=1, lean=-0.1, fl=(0, 1, 0, 0))]
        hurt = dict(top=14, spread=26, cr=-1.0, lean=0.5, eye=0.0, glow=-1, hup=-1, wk=1, tail=2)
        stain = dict(stain=2, glow=-2)
        death = [flash(F(**hurt)),
                 F(**dict(hurt, top=15, cr=-1.2, stain=1, glow=-2)),
                 F(**dict(hurt, top=18, spread=27, cx=23.5, cr=-1.5, hup=-2, **stain)),
                 F(broken=1, loose=[(16, 17, 1), (31, 18, 2)], **stain),
                 F(broken=2, loose=[(12, 23, 1), (25, 25, 2), (34, 22, 1)], **stain),
                 F(broken=3, **stain)]
        return [
            clip("idle", [F(**d) for d in idle], fps=5),
            clip("walk", [F(**d) for d in walk], fps=8, events=[(2, "footstep"), (4, "footstep")]),
            clip("telegraph", [F(**d) for d in tele], durations=[0.14, 0.14, 0.16, 0.18, 0.20]),
            clip("attack", [F(**d) for d in attack], durations=[0.06, 0.08, 0.10, 0.14], events=[(0, "fire")]),
            clip("hurt", [flash(F(cx=22, **hurt)), F(**dict(hurt, top=13, cr=-0.7, lean=0.3))], fps=12),
            clip("death", death, fps=10),
        ]


emit(Marcotte, __name__)
