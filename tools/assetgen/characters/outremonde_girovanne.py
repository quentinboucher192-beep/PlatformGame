"""Outremonde, les Conduits: the Girovanne (32x32, box 16x16), a living valve wheel: a rim of copper on six curved arms
of flesh, a slit-eyed pilot flame in its hub. The wheel turns; the hub, its eye, its rust and its lichen stay upright (the
figure has to close on itself every 60 degrees, so nothing that turns may differ from one arm to the next)."""
from outremonde_common import *  # noqa: F401,F403
from outremonde_common import _dot, _px  # noqa: E402

P = PAL["conduits"]
C = (16.0, 16.0)
DEG = PI / 180
SIX = [k * PI / 3 - PI / 2 for k in range(6)]


class GPose(Pose):
    DEFAULTS = dict(dx=0.0, dy=0.0, turn=0.0, lean=0.0, b=0.0, up=0.0, fat=0.0, sweep=0.0, glow=0.0, r=3.0, hub=4.5,
                    pupil=1.0, lit=False, ring=False, pale=False, crack=False, wisp=None, air=None, smear=False, broken=False, hx=0, spark=None)


def at(a, r, lean=0.0):
    """The point of the wheel at the angle `a`, `r` from its centre; `lean` flattens it (a wheel seen from below)."""
    return (C[0] + r * math.cos(a), C[1] + r * (1 - lean) * math.sin(a))


def grip(cv, a, r=12.0, lean=0.0):
    """One of the six knobs of a rim of radius `r`, always the same 4 pixels across."""
    x, y = cv.T(at(a, r - 1.0, lean))
    k = cv.R
    cv.part()
    cv.disc((_px(x * k) / k, _px(y * k) / k), 2.0, P.copper, bias=0.1)


def fin_(cv, a, up, r=12.0, lean=0.0, sway=0.0):
    """The crest, one fin per knob: folded back along the rim (drawn over it), or standing out like a flame (behind)."""
    base = at(a - 0.1 * (1 - up), r - 1.2 + 0.7 * up, lean)
    ang = a - 1.72 + (1.6 + sway) * up
    ln, w = 3.9 + 0.5 * up, 1.0 + 0.7 * up
    f = frame(base, ang)
    cv.part()
    cv.tpoly([f(0, -w), f(ln * 0.5, -w * 0.9), f(ln, -0.2), f(ln, 0.4), f(ln * 0.45, w), f(0, w)], P.verdigris, flat=T[2])
    cv.tpoly([f(ln * 0.45, -w * 0.5), f(ln, -0.6), f(ln, 0.6), f(ln * 0.45, w * 0.3)], P.verdigris, flat=T[1], decal=True)


def arm(cv, a, p, r0=4.0, r1=10.0, off=(0.0, 0.0)):
    """A curved arm of flesh, from the hub (where it leads) to the knob at the angle `a`: one light tone all along, a shade
    under it, its sucker in the middle. `off`: a piece of it that has come away."""
    bend = 0.45 + p.sweep + 0.12 * p.b
    q = []
    for j in range(6):
        r = r0 + (r1 - r0) * j / 5
        x, y = at(a + bend * max(0.0, (10.0 - r) / 6.0) ** 1.5, r, p.lean)
        q.append((x + off[0] + p.hx * (10 - r) / 6, y + off[1]))
    w = 1.1 + 0.35 * p.fat
    cv.part()
    cv.tchain([(x + 0.3, y + 0.5) for x, y in q], [w] * 6, P.flesh, flat=T[2])
    cv.tchain(q, [w * 0.9] * 6, P.flesh, flat=T[1])
    if r1 - r0 > 4:
        _dot(cv, cv.T(q[3]), 0.5, P.flesh, 0, decal=True)


def hub(cv, p):
    """The hub, upright: five rivets, a touch of rust, the lichen, and the heart, which is the eye."""
    c = (C[0] + p.hx, C[1])
    cv.part()
    if p.lit:  # the flare floods the whole hub
        cv.tdisc(c, p.hub, P.pilot, flat=T[3])
    else:
        plate = cv.tdisc(c, p.hub, P.iron, flat=T[3])
        stain(cv, plate, (c[0] + 3.2, c[1] + 3.2), 1.3, P.rust, seed=3)
        lichen(cv, plate, (c[0] - 3.4, c[1] + 2.8), 1.0, P.lichen, seed=2)
    if p.ring:  # the light spills one pixel over the glass
        cv.tdisc(c, p.r + 1, P.pilot, flat=T[3])
    gauge(cv, c, p.r, P.pilot, pulse=p.glow, level=0.45 if p.crack else None, halo=False)
    if p.pale:  # the flare's other beat: the same disc, a paler white
        cv.tdisc(c, p.r + 1, P.pilot, flat=T[1], decal=True)
    if p.crack:  # a forked crack across the glass, the flame sinking behind it
        for q in ((-1.5, -1.5), (1.5, -0.5), (-0.5, 1.5)):
            cv.tline((c[0] - 0.5, c[1] - 0.5), (c[0] + q[0], c[1] + q[1]), P.pilot, T[1], decal=True)
    if p.glow < 1:  # drowned in the full flare
        for k in range(5):
            x, y = cv.T(at(-PI / 2 + TAU * k / 5, p.hub - 0.6))
            _dot(cv, (x + p.hx, y), 0.5, P.steel if p.lit else P.copper, 0, decal=True)
    if p.pupil > 0:
        cv.tellipse((c[0] + 0.5, c[1] - 0.5), 0.56, 1.5 * p.pupil, DARK, flat=T[4], decal=True)


class Girovanne:
    ID = "girovanne"
    REGION = "conduits"
    W, H = 32, 32
    BOX = (8, 8, 24, 24)

    def canvas(self, p, **kw):
        return TCanvas(self.W, self.H, offset=(p.dx, p.dy), **kw)

    def draw(self, p):
        cv = self.canvas(p)
        spin = [a + p.turn * DEG for a in SIX]
        if p.air is not None:  # the air it leaves behind
            m = P.bare(P.iron)
            for k, (x, y) in enumerate(((3.5, 6.5), (3.5, 25.5))):
                s = (p.air + 3 * k) % 6
                cv.part(line=False)
                cv.tline((x - 0.5 * s + 1, y), (x - 0.5 * s + 3, y), m, inten=T[0 if s < 3 else 1])
        R = 12 - 0.8 * max(0.0, p.up)  # it holds its breath: the rim tightens as the crest rises
        if p.up > 0.4:
            for a in spin:
                fin_(cv, a, p.up, R, p.lean, 0.15 * p.b)
        for k, a in enumerate(spin):
            if p.broken and k == 2:  # the arm that gives way: a stump on the hub, the rest thrown out (below)
                arm(cv, a, p, r1=6.6)
            else:
                arm(cv, a, p)
        if p.wisp is not None:  # a thread of steam under the hub, carried along by the gap between two arms
            n = 1.5 if 0 < p.wisp < 5 else 0.8
            cv.part(line=False)
            cv.tchain([at((73 + p.turn) * DEG + 0.45 * (7 - r) / 6, r) for r in (7.2 - n, 7.2, 7.2 + n)], [0.55, 0.6, 0.5],
                      P.steam, flat=T[2])
        rim = wheel(cv, C, R * (1 - p.lean), 3.0, P.copper, squash=1 / (1 - p.lean))
        if p.smear:  # the copper drawn out by the speed, behind each knob
            for a in spin:
                cv.tchain(arc(C, R - 1.3, a - 0.75, a - 0.1, 8), [0.2 + 0.1 * j for j in range(9)], P.copper, flat=T[1],
                          decal=True, clip=rim)
        if p.up <= 0.4:
            for a in spin:
                fin_(cv, a, p.up, R, p.lean)
        for a in spin:
            grip(cv, a, R, p.lean)
        hub(cv, p)
        if p.spark is not None:
            sparks(cv, at(30 * DEG, 8), 0.7, p.spark, P.bare(P.copper), n=5, r=7.0, seed=4)
        img = finish(cv)
        if p.spark is not None:  # the broken end, thrown clear of the rim, with an outline of its own
            x, y = at(42 * DEG, 12.2 + 4 * p.spark)
            f = frame((x, y + 1.5 * p.spark ** 2), 2.4 + 1.6 * p.spark)
            bit = self.canvas(p)
            for v, m, k in ((0.5, 0.9, 2), (0.0, 0.8, 1)):
                bit.tchain([f(-2.0, 0.5 + v), f(0, v - 0.5), f(2.0, 0.5 + v)], [m, m, 0.8 * m], P.flesh, flat=T[k])
            img = over(img, finish(bit))
        if p.smear:  # and its trail, half seen: a comma drawn out of the rim behind each knob
            tr = self.canvas(p)
            for a in spin:
                tr.part(line=False)
                tr.tchain(arc(C, R + 0.6, a - 0.6, a - 0.05, 8), [0.5 + 0.12 * j for j in range(9)], P.bare(P.copper), flat=T[1])
            tr = fade(finish(tr), 0.65)
            tr[(img[..., 3] > 0) & (img[..., :3] != P.line[:3]).any(-1)] = 0  # over the outline alone, not the fins
            img = over(img, tr)
        return img

    def ruin(self, k):
        """The end of the death: the rim in three arcs, each turning and falling on its own; k = 0, 1, 2."""
        parts = []
        cv = self.canvas(GPose(dy=(0, 3, 6)[k]))
        p = GPose(glow=-1.0, pupil=0.0, sweep=0.3 + 0.3 * k)
        for a in SIX[1::2] if k else SIX:
            arm(cv, a + 0.2 * k, p, r1=(8.0, 7.5, 7.0)[k])
        hub(cv, p)
        core = finish(cv)
        #        the middle of the arc, its shift and its turn at each step
        for mid, moves in ((-150, ((-2, -2, -4), (-3, 2, -26), (-3, 7, -50))), (-30, ((2, -2, 4), (1, 3, -14), (-3, 8, -34))),
                           (90, ((0, 2.5, 0), (0, 3, 9), (1, 2.5, -11)))):
            dx, dy, rot = moves[k]
            a = mid * DEG
            g = TCanvas(self.W, self.H, rot=rot * DEG, center=at(a, 9), offset=(dx, dy))
            ks = (a - PI / 6, a + PI / 6)
            wheel(g, C, 12, 3.0, P.copper, a0=a - 50 * DEG, a1=a + 50 * DEG)
            for q in ks:
                fin_(g, q, 0.0)
                grip(g, q)
            parts.append(finish(g))
        st = TCanvas(self.W, self.H)
        for j, (x, y) in enumerate(((6, 21), (26, 21), (16, 7))):
            side = -1 if j == 0 else 1
            for u, v, w in (((0, 0, 2.5), (2, 1, 1.5), (-1, -2, 1.5)), ((0, 0, 2.0), (3, 1, 1.5), (-1, -3, 1.0)),
                            ((0, 1, 1.0), (3, -1, 1.0), (-2, -1.5, 0.5)))[k]:
                q = st.T((x + side * u, y - 2.0 * k + v))
                _dot(st, q, w, P.steam, 2)
                if w >= 1.5:
                    _dot(st, (q[0] - 0.5, q[1] - 0.5), w - 0.5, P.steam, 1)
        parts.insert(3 if k == 2 else 0, core)  # at the end it lies on the heap
        return over(*parts, fade(finish(st), 0.85))

    def clips(self):
        F = lambda **kw: self.draw(GPose(**kw))  # noqa: E731
        bob = (0, 1, 1, 0, -1, -1)
        tele = [dict(),
                dict(up=0.5, glow=0.5, fat=0.3),
                dict(up=1.0, glow=0.75, fat=0.7, hub=5.0, ring=True),
                dict(up=1.0, glow=0.75, fat=1.0, turn=-10, r=4.0, hub=5.0, lit=True),
                dict(up=1.0, glow=1.0, fat=1.0, turn=-10, r=4.0, hub=6.0, pupil=0, lit=True, b=1.0)]
        return [
            clip("idle", [F(turn=10 * i, dy=bob[i], b=breath(i, 6), glow=0.5 * breath(i, 6), wisp=i) for i in range(6)],
                 fps=10),
            clip("move", [F(turn=10 * i, lean=1 / 12, dx=1, hx=1, b=breath(i, 6), glow=0.5 * breath(i, 6), up=0.15, air=i)
                          for i in range(6)], fps=15),
            clip("telegraph", [F(**kw) for kw in tele], durations=[0.14, 0.15, 0.16, 0.17, 0.18]),
            clip("attack", [F(turn=20 * i, up=1.0, sweep=0.25, fat=0.4, hub=6.0, r=4.0, glow=1.0, pale=i % 2 == 1,
                              pupil=0, lit=True, smear=True) for i in range(6)], fps=20, loop=True),
            clip("hurt", [flash(F(dx=-1, turn=-6, up=0.5)), F(dx=1, glow=-0.5, up=0.2)], fps=12, loop=False),
            clip("death", [flash(F(glow=0.5, up=0.5)), F(glow=-0.5, crack=True, broken=True, pupil=0, turn=4, spark=0.6),
                           F(glow=-1.0, broken=True, pupil=0, turn=6, sweep=0.2, spark=0.9)] + [self.ruin(0), self.ruin(1), fade(self.ruin(2), 0.4)],
                 fps=10, loop=False),
        ]


emit(Girovanne, __name__)
