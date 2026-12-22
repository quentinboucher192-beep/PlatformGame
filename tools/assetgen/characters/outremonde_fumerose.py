"""Outremonde, les Sables creux: the Fumerose (40x32, box 22x20), a desert rose rooted in a flagstone: it coughs up a powder that stays."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["sables"]
C = (25.0, 18.0)  # where the petals meet, at rest
GROUND = 28.0     # the top of the flagstone
PETAL = [(0, 1), (5, 2.5), (9, 0), (12, -6.5), (6.5, -5), (3.5, -3)]  # the right middle petal, around C, open
BUD = [(0, 1), (5, 1.5), (8, -3), (1, -12), (2, -8), (3, -3)]  # the same, shut


class FPose(Pose):
    DEFAULTS = dict(hx=0, hy=0, dx=0, open=0.0, up=0.0, glow=0.0, swell=0.0, bump=None, run=None, crack=False, breath=None, blast=None,
                    back=2, mid=2, lie=None, loose=(), chip=False)


class Fumerose:
    ID = "fumerose"
    REGION = "sables"
    W, H = 40, 32
    BOX = (9, 12, 31, 32)

    def slab(self, cv):
        strata(cv, [(7, GROUND), (30, GROUND), (32, 32), (5, 32)], P.sandstone, band=1.5, seed=3)
        cv.tline((8, GROUND), (22, GROUND), P.sandstone, inten=T[0], decal=True)
        cv.tcapsule((21, 30), (22, 31.5), 0.5, 0.5, P.sandstone, flat=T[4], decal=True)  # the crack its root has opened

    def stem(self, cv, pts, bump=None):
        """The stem from the slab to the flower, its lit side, the lump of powder that climbs it (`bump`: 0 its foot .. 1 its top)."""
        cv.part()
        n = len(pts)
        cv.tchain(pts, [2.0 - 0.5 * k / (n - 1) for k in range(n)], P.chitin, flat=T[2])
        cv.tchain([(x - 0.7, y - 0.7) for x, y in pts], [0.8] * n, P.chitin, flat=T[0], decal=True)
        if bump is not None:
            k = bump * (n - 1)
            a, b = pts[int(k)], pts[min(n - 1, int(k) + 1)]
            f = k - int(k)
            blob(cv, [((a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f), 3.0, 2.8, 0.0)], P.chitin)
        shard(cv, (14, GROUND), -0.5, 8.5, 3.6, P.salt)  # the leaf at its foot

    def petal(self, cv, side, open_):
        """A sandstone petal of the pair `side` (-1, 1), a narrow foot, a wide belly, a point: `open_` turns it out (+, a pixel at its
        tip) or shuts it (-4: the two points meet over the heart, a bud)."""
        k = min(1.0, max(0.0, -open_ / 4))
        out = []
        for (x, y), (bx, by) in zip(PETAL, BUD):
            a = 0.08 * max(0.0, open_) * min(1.0, math.hypot(x, y) / 5.0)
            x, y = (x * math.cos(a) - y * math.sin(a)) * (1 - 0.03 * max(0.0, open_)), x * math.sin(a) + y * math.cos(a)
            out.append((C[0] + side * (x + (bx - x) * k), C[1] + y + (by - y) * k))
        cv.part()  # a clean leaf, not `strata`: its terraces make masonry of so small a petal; the beds are laid on it, level
        shade = side > 0
        leaf_ = cv.tpoly(out, P.sandstone, flat=T[1 + shade])
        y0 = max(y for _, y in out)
        for row, tone in ((-1, 3), (-4, 3), (-7, 2 + shade)):
            a = y0 + row
            cv.tpoly([(C[0] - 14, a - 0.5), (C[0] + 14, a - 0.5), (C[0] + 14, a + 0.5), (C[0] - 14, a + 0.5)], P.sandstone,
                     flat=T[tone], decal=True, clip=leaf_)
        tip, edge = out[3], out[4]
        cv.tline(tip, edge, P.sandstone, inten=T[shade], decal=True)
        cv.tline(tip, (tip[0] + (edge[0] - tip[0]) * 0.25, tip[1] + (edge[1] - tip[1]) * 0.25), P.sandstone, inten=T[0], decal=True)

    def head(self, cv, p):
        o = p.open
        k = 1 + 0.12 * min(0.0, o)  # shut, the back petals sink behind the bud: the crest alone stands
        for side in (-1, 1)[2 - p.back:]:
            pts = [(C[0] + side * a * k, C[1] + b * k) for a, b in ((2, -1), (8, -2.5), (9.5, -9), (4, -8))]
            cv.part()
            cv.tpoly(pts, P.salt, flat=T[3])
            cv.tline(pts[2], pts[3], P.salt, inten=T[2], decal=True)
        x, y = C[0], C[1] - 6
        blades = [(x - 3.5, y - 2.5), (x + 3.5, y - 2.5), (x - 0.5, y - 3, 0.95)]
        rose(cv, blades[:2 if p.blast == 0 else 3], p.up, 8.0, P.salt, w=3.0, flat=0.85,
             lie=p.lie or (-PI + 0.25, -0.35, -PI / 2 - 0.95), stand=(-PI / 2 - 0.4, -PI / 2 + 0.4, -PI / 2))
        maw(cv, (x, y - 3), 10, 9, P.hole, open=max(0.6, 1 + 0.08 * o), narrow=0.6)
        for side in (-1, 1)[2 - p.mid:]:
            self.petal(cv, side, o)
        if p.blast is not None:  # the puff is born behind the heart and leaves forwards
            b = p.blast
            puff(cv, (x + 3 + 9 * b, y - 5 - 4 * b), 4.5 + 1.5 * b, P.solid(P.brine), age=0.5 * b, seed=5)
            if b == 0:
                cv.part(line=False)
                cv.tcapsule((x + 3.5, y - 5), (x + 5, y - 6.5), 1.0, 0.6, P.flare, flat=T[0])
        fulgurite(cv, (x - p.swell, y - p.swell), 3.0 + p.swell, P.fulgur, pulse=p.glow, crack=p.crack, halo=False)
        self.lip(cv, C, 1 + 0.03 * min(0, o))

    def lip(self, cv, c, k=1.0):
        """The petal in front, a wide blade in beds lying under the heart, its point forwards."""
        x, y = c
        q = [(x - 7 * k, y), (x - 3 * k, y - 0.3), (x + 3 * k, y - 0.3), (x + 7.5 * k, y), (x + 5.5 * k, y + 2.5), (x + 1.5, y + 5), (x - 4 * k, y + 3)]
        cv.part()
        mask = cv.tpoly(q, P.salt, flat=T[2])
        cv.tpoly([q[0], q[1], (x + 1, y - 0.3), (x + 1, y + 1.5), (x - 5 * k, y + 1.5)], P.salt, flat=T[1], decal=True, clip=mask)
        cv.tline((x - 5 * k, y + 2.5), (x + 6 * k, y + 2.5), P.salt, inten=T[3], decal=True)
        cv.tline((x + 0.5, y + 4.5), (x + 3.5, y + 4.5), P.salt, inten=T[3], decal=True)
        cv.tline((x - 1.5, y), (x + 1.5, y), P.salt, inten=T[4], decal=True)  # the shade of the heart
        cv.tline(q[0], q[1], P.salt, inten=T[0], decal=True)
        cv.tline(q[3], (x + 5 * k, y - 0.6), P.salt, inten=T[0], decal=True)

    def grains(self, cv, pts, m=None):
        cv.part(line=False)
        for q in pts:
            cv.tdisc(q, 0.5, m or P.dust, flat=T[1])

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(round(p.dx), 0))
        self.slab(cv)
        hx, hy = round(p.hx), round(p.hy)
        self.stem(cv, [(13, 28), (12 + 0.2 * hx, 24), (15 + 0.6 * hx, 20.5 + 0.5 * hy), (22 + hx, 19 + hy)], p.bump)
        cv.t_off = (round(p.dx) + hx, hy)
        self.head(cv, p)
        if p.breath is not None:  # two states on the pixel: a round little puff, then two grains apart
            if p.breath < 0.5:
                cv.part(line=False)
                cv.tcapsule((28.0, 5.0), (29.0, 5.0), 1.0, 1.0, P.brine, flat=T[2])
            else:
                self.grains(cv, [(28.5, 3.5), (31.5, 2.5)], P.brine)
        cv.t_off = (round(p.dx), 0)
        if p.run is not None:
            trickle(cv, (29.5 + hx, 20.5 + hy), 6 - hy, p.run, P.dust, n=2)
        if p.loose:  # a blow, a break: grains thrown off
            self.grains(cv, p.loose)
        if p.chip:  # the back petal that has just snapped off
            shard(cv, (10, 9), -PI + 0.9, 5, 2.8, P.salt)
        return finish(cv)

    def fallen(self, k):
        """The death drawn piece by piece: `k` 0 the stem gives way, 1 the flower hangs, 2 it lies down in its sand."""
        cv = TCanvas(self.W, self.H)
        self.slab(cv)
        self.stem(cv, [[(13, 28), (13, 23), (18, 20), (24, 20)], [(13, 28), (12.5, 23), (16, 19.5), (21.5, 20)],
                       [(13, 27), (15, 25), (18, 25), (21, 27)]][k])
        shard(cv, (9, 27), -PI + 0.3 + 0.2 * (2 - k), 5, 3, P.salt)  # the back petal that broke
        if k:
            strata(cv, [(5, 25.5), (10, 23.5), (13, 28), (8, 28)], P.sandstone, seed=2, notch=0.0)  # a petal fallen on the slab
        if k == 2:
            shard(cv, (24, 27), -0.45, 7, 3, P.salt)  # the petal in front, in two
            shard(cv, (19, 27), -PI / 2 - 0.5, 5.5, 3, P.salt)
            fulgurite(cv, (23, 25), 2.5, P.fulgur, pulse=-1, halo=False)
            dune(cv, (19, 29.5), 22, 4.0, P.sandstone, lean=0.2, seed=3)
            return finish(cv)
        trickle(cv, (29.5 - 3 * k, 23 + 2 * k), 4 - k, 0.3, P.dust, n=2)
        if k:
            self.grains(cv, [(25.5, 27.5), (28.5, 27.5), (23.5, 27.5)])
        body = finish(cv)
        cv = TCanvas(self.W, self.H, rot=(0.25, 0.9)[k], center=C, offset=((-1, 2), (-2, 3))[k])
        self.head(cv, FPose(glow=-1.0, back=1 - k, mid=2 - 2 * k, open=1, lie=(-1.1, -0.1, -0.6) if k else None))
        return over(body, finish(cv))

    def rubble(self, w, h):
        cv = TCanvas(self.W, self.H)
        shard(cv, (21, 29.5), -PI / 2 + 0.3, 9.5, 3.0, P.salt)
        self.slab(cv)
        dune(cv, (18.5, 29.5), w, h, P.sandstone, lean=0.2, seed=3)
        if h > 5:
            shard(cv, (27, 27.5), -0.3, 5.0, 2.6, P.salt)
            shard(cv, (11, 27.5), -PI + 0.35, 4.5, 2.6, P.salt)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(FPose(**kw))  # noqa: E731
        idle = [dict(), dict(hy=1, open=1), dict(hy=1, open=2, swell=0.5), dict(open=0.5), dict(open=0.25, breath=0.0),
                dict(breath=1.0)]
        tele = [dict(hx=-2, open=-2, up=0.15, glow=0.3), dict(hx=-2, hy=1, open=-3.5, up=0.3, glow=0.3, bump=0.45),
                dict(hx=-2, open=-3, up=0.55, glow=0.5, bump=0.8), dict(hx=-2, open=-3, up=1.0, glow=0.75),
                dict(hx=-1, open=-3, up=1.0, glow=1.0)]
        blow = [dict(hx=2, hy=1, open=3, glow=1.0, blast=0.0), dict(hx=0, hy=1, open=4, glow=0.75, blast=0.4),
                dict(open=2, up=0.1, glow=0.5, breath=0.3), dict(breath=1.0)]
        dry = [flash(self.fallen(k), 0.12 + 0.08 * k, P.sandstone.ramp[3]) for k in range(3)]
        return [
            clip("idle", [F(run=i / 6, **kw) for i, kw in enumerate(idle)], fps=5),
            clip("telegraph", [F(run=i / 5, **kw) for i, kw in enumerate(tele)], durations=[0.12, 0.13, 0.13, 0.13, 0.14]),
            clip("attack", [F(run=i / 4, **kw) for i, kw in enumerate(blow)], durations=[0.05, 0.06, 0.06, 0.08], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, glow=-0.5, loose=((12.5, 17.5), (33.5, 20.5), (30.5, 24.5)))], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True, back=1, hy=1, chip=True, loose=((12.5, 11.5), (9.5, 13.5)))] + dry + [self.rubble(24, 5.5), fade(self.rubble(16, 4.5), 0.4)], fps=10,
                 loop=False, events=[(1, "sfx:shell_shatter")]),
        ]


emit(Fumerose, __name__)
