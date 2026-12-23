"""Outremonde, les Sables creux: the Crissel (32x40, box 14x28), a harp of salt on three stilts: its notes float at head height."""
from outremonde_common import *  # noqa: F401,F403
import raster

P = PAL["sables"]
SHIN = raster.Mat([P.chitin.ramp[k] for k in (0, 0, 1, 2, 3)], outline=P.line)  # the near stilts, a tone lighter: they must show on the dark rooms
FRAME = raster.Mat([P.far(P.salt).ramp[k] for k in (0, 1, 2, 2, 3)], outline=P.line)  # the salt of the frame, a tone under its blades, its beds soft
WHITE = raster.Mat(P.flare.ramp[:1] * 5, outline=P.line, emissive=True)  # the strings white hot, all three
FEET = ((7.0, 39.4), (25.0, 39.4), (16.0, 39.4))  # back, front, middle


class CPose(Pose):
    DEFAULTS = dict(dx=0.0, bx=0, by=0, lean=0, step=((0, 0),) * 3, pluck=(0, 0, 0), wire=None, wave=None, up=0.0, glow=0.0,
                    big=False, crack=False, snapped=(), gape=0, eye=1.0, run=None, grain=None, ring=False, spark=None, bits=None)


class Crissel:
    ID = "crissel"
    REGION = "sables"
    W, H = 32, 40
    BOX = (9, 12, 23, 40)

    def draw(self, p):  # bx, by: the body over its planted feet, lean: the top of the harp, wave: a shiver that climbs the frame
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))

        def at(x, y):
            return x + p.bx + p.lean * max(0.0, 24 - y) / 20.0, y + p.by
        for k, (hip, knee, m, r) in enumerate((((12.5, 28), -2.4, P.chitin, 1.0), ((19.5, 28), 2.4, SHIN, 1.0),
                                               ((16, 29), 0.0, SHIN, 1.0))):
            foot = FEET[k][0] + p.step[k][0], FEET[k][1] + p.step[k][1]
            stilt(cv, (hip[0] + p.bx, hip[1] + p.by), foot, m, r=r, knee=knee + 0.5 * p.by * (knee > 0) - 0.5 * p.by * (knee < 0) - 0.5 * p.step[k][1] * (knee == 0), at=0.45)
        self.blades(cv, at, p.up, p.dx, p.wave)
        pts = [(12, 24), (8.4, 18.5), (7.8, 11), (11, 6.2), (17.5, 4.5), (26, 5.5)]
        if p.wave is not None:
            pts = [(x - self.push(i, p.wave), y) for i, (x, y) in enumerate(pts)]
        strings = [(at(x, t), (at(x, t)[0], at(x, 23)[1])) for x, t in ((13.5, 6), (18.5, 5), (23.5, 5))]  # upright, even when the frame leans
        self.wires(cv, [(k, *q) for k, q in enumerate(strings) if k not in p.snapped], p.pluck, p.wire or P.salt)
        harp(cv, [at(*q) for q in pts], [strings[k] for k in p.snapped], FRAME, r=1.55, wire=P.salt, snapped=range(3))
        for a, b in zip(pts[2:-1], pts[3:]):  # the lit ridge of the frame
            cv.tline(at(a[0] - 0.4, a[1] - 0.9), at(b[0] - 0.4, b[1] - 0.9), P.salt, inten=T[1], decal=True)
        for a, b in zip(pts[:3], pts[1:4]):  # the dark seam where the blades are rooted
            cv.tline(at(a[0] - 1.0, a[1]), at(b[0] - 1.0, b[1]), P.salt, inten=T[4], decal=True)
        if p.wave is not None:  # the shiver: a gleam that climbs with it
            x, y = lerp2(pts[int(p.wave)], pts[int(p.wave) + 1], p.wave % 1)
            cv.tcapsule(at(x + 0.6, y - 1), at(x + 0.4, y + 1), 0.6, 0.6, P.salt, flat=T[0], decal=True)
        self.bowl(cv, at, p)
        if p.run is not None:
            trickle(cv, (10.5 + p.bx, 28.5 + p.by), 10 - p.by, p.run, P.dust, n=2, thread=0.15)
        self.salt(cv, at, p)
        return finish(cv)

    def wires(self, cv, strings, pluck, m):  # each drawn twice, a pixel apart: where a bent one steps aside, its two ends touch by a side
        for k, a, b in strings:
            cv.part(line=False)
            path = [(a[0] + 4 * pluck[k] * t * (1 - t), a[1] + (b[1] - a[1]) * t) for t in (j / 8 for j in range(9))]
            for p0, p1 in zip(path[:-1], path[1:]):
                for d in (0, 1) if pluck[k] else (0,):
                    cv.tline((p0[0], p0[1] + d), (p1[0], p1[1] + d), m, inten=T[k % 2])

    def push(self, i, wave):  # how far the shiver throws the frame back at its point `i`
        return 0.0 if wave is None else 2.0 * math.exp(-(i - wave) ** 2)

    def blades(self, cv, at, up, dx, wave=None):  # lying on the frame's back, flat out at 0.5, erect at 1; their points stay in the frame
        for x, y, fan, i in ((8.4, 19.5, -0.12, 0.8), (7.8, 14, -0.02, 1.6), (9.2, 9.3, 0.1, 2.4)):  # erect, they open like a fan
            d = self.push(i, wave)
            lift = up + 0.15 * d
            q, a = at(x - d, y), PI * (-1.2 + (0.48 + fan) * lift)
            ln = min(7.5 + 1.5 * up, (q[0] + dx - 3.0 + 0.7 * up) / abs(math.cos(a)), (q[1] - 2.3) / max(0.1, -math.sin(a)))
            shard(cv, q, a, ln, 3.0, P.salt, belly=0.5)

    def slab(self, cv, x, y, k, ang=0.0):  # the bowl's three beds, `k` from the rim down: whole, they fit; dead, they slide apart
        x0, x1, x2, x3, h = ((-8, 7.5, 7.3, -7.8, 3), (-7.3, 7.3, 6.3, -6.3, 4), (-6, 6, 4, -4, 3))[k]
        turn = lambda u, v: (x + u * math.cos(ang) - v * math.sin(ang), y + u * math.sin(ang) + v * math.cos(ang))  # noqa: E731
        mask = cv.tpoly([turn(x0, 0), turn(x1, 0), turn(x2, h), turn(x3, h)], P.sandstone, flat=T[2])
        cv.tline(turn(x0 + 0.5, 0.5), turn(x1 - 0.5, 0.5), P.sandstone, inten=T[0 if k == 0 else 1], decal=True)
        cv.tline(turn(x3 + 0.5, h - 0.5), turn(x2 - 0.5, h - 0.5), P.sandstone, inten=T[3], decal=True)
        return mask

    def beak(self, cv, x, y, gape=0):  # two mandibles, the dark between them: the notes come out of it
        cv.part()
        g = 1.4 * gape
        cv.tpoly([(x, y - 2), (x + 3, y - 1 - g), (x + 3, y + 1.5 + g), (x, y + 3)], P.hole, flat=T[4])
        cv.tpoly([(x - 0.5, y + 1), (x + 1, y + 1.4), (x + 3.2, y + 1.2 + g), (x + 2.2, y + 3 + 0.8 * g), (x - 0.5, y + 4)], P.amber, flat=T[3])
        cv.tpoly([(x - 0.5, y - 4.2), (x + 1.5, y - 4 - 0.5 * g), (x + 3.8, y - 2.2 - g), (x + 4.6, y + 0.8 - g), (x + 2.8, y - 0.2 - g), (x + 1, y + 0.2 - 0.6 * g), (x - 0.5, y + 1)], P.amber, flat=T[1])
        cv.tline((x + 0.5, y - 3.5), (x + 2.5, y - 2.9 - 0.8 * g), P.amber, inten=T[0], decal=True)
        cv.tline((x + 0.5, y - 0.5), (x + 2.5, y - 0.6 - 0.8 * g), P.amber, inten=T[2], decal=True)

    def bowl(self, cv, at, p):
        x, y = at(16, 24)
        self.beak(cv, x + 7.5, y - 1, p.gape)
        cv.part()
        for k, dy in ((2, 4), (1, 0), (0, -3)):
            shell = self.slab(cv, x, y + dy, k)
            if k == 1:
                cleft(cv, shell, (x + 0.5 * p.big, y + 2 + 0.5 * p.big), 3.4, 3.2, P.hole, seed=3, rays=0)
        cv.tline((x + 7.5, y - 2.5), (x + 7.5, y - 0.5), P.sandstone, inten=T[4], decal=True)  # where the beak is set
        cv.tpoly([(x + 4, y - 1), (x + 8, y - 1), (x + 8, y + 2), (x + 4, y + 2)], P.sandstone, flat=T[4], decal=True)  # the eye's socket
        bead(cv, (x + 6, y + 1), P.eye, 2, 2, open=p.eye)
        self.core(cv, x, y + 2, p)

    def core(self, cv, x, y, p):
        fulgurite(cv, (x + 0.5, y + 0.5) if p.big else (x, y), 3.5 if p.big else 3.0, P.fulgur, pulse=p.glow, halo=False)
        if p.crack:  # one dark crack, from top to bottom, over an even light
            cv.tdisc((x, y), 2.2, P.fulgur, flat=T[2], decal=True)
            crack = [(x + 0.5, y - 3), (x - 1, y - 0.5), (x + 1, y + 0.5), (x - 0.5, y + 3)]
            for a, b in zip(crack[:-1], crack[1:]):
                cv.tcapsule(a, b, 0.6, 0.6, P.fulgur, flat=T[4], decal=True)

    def salt(self, cv, at, p):
        x, y = at(27.5, 20.5)
        cv.part(line=False)
        if p.ring:
            cv.tdisc((x, y), 2.5, P.solid(P.brine), flat=T[0])
            cv.tdisc((x, y), 1.6, P.hole, flat=T[4], decal=True)
        if p.spark:
            for dx, dy in ((0, 1), (1, 0)):
                cv.tcapsule((x - 2.5 * dx, y - 3 * dy), (x + 2.5 * dx, y + 3 * dy), 0.5, 0.5, P.flare, flat=T[0])
            cv.tdisc((x, y), 1.5, P.flare, flat=T[0])
        for q in ([p.grain] if p.grain else []):
            cv.tdisc(q, 0.56, P.flare, flat=T[0])
        for q in p.bits or ():
            cv.tdisc(q, 0.56, P.dust, flat=T[0])

    def clips(self):
        F = lambda **kw: self.draw(CPose(**kw))  # noqa: E731
        idle = [dict(), dict(pluck=(-1, 0, 0)), dict(pluck=(0, 1, 0), glow=0.5, by=1), dict(pluck=(0, 0, 1), glow=0.5, by=1),
                dict(wave=2.5), dict(wave=4, grain=(4.5, 27.5))]
        # the feet, frame by frame: (back, front, middle); a planted one slides back, a lifted one comes forward
        steps = [((1, 0), (2, 0), (0, 0)), ((0, 0), (1, 0), (-1, 0)), ((-1, 0), (0, 0), (0, -3)),
                 ((-2, 0), (-1, 0), (2, 0)), ((-1, -3), (-2, 0), (1, 0)), ((2, 0), (0, -2), (0, 0))]
        dead = dict(eye=0.0, glow=-1.0, snapped=(0, 1, 2), up=0.2)

        def dry(img, k):  # the colours turn to sand, the dead heart stays dark
            out = flash(img, k, P.sandstone.ramp[2])
            dark = (img[..., :3] == np.array(P.fulgur.ramp[4][:3], np.uint8)).all(-1)
            out[dark] = img[dark]
            return out
        return [
            clip("idle", [F(run=i / 6, **kw) for i, kw in enumerate(idle)], fps=7),
            clip("walk", [F(step=s, bx=(0, 1, 1, 0, 0, 0)[i], by=(0, 0, 0, 1, 0, 0)[i], lean=(0, 0, -1, 0, 1, 0)[i], run=i / 6)
                          for i, s in enumerate(steps)], fps=9, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(by=2, up=0.2, run=0.1),
                               F(by=2, up=0.5, glow=0.5, big=True, run=0.3),
                               F(by=2, up=0.8, glow=0.5, big=True, pluck=(-1.4, -1.4, -1.4), run=0.5),
                               F(by=2, up=1.0, glow=0.75, big=True, pluck=(-1.4, -1.4, -1.4), run=0.7),
                               F(by=2, up=1.0, glow=1.0, big=True, pluck=(-1.4, -1.4, -1.4), wire=WHITE, ring=True, gape=1, run=0.9)],
                 durations=[0.14, 0.15, 0.15, 0.15, 0.16]),
            clip("attack", [F(lean=1, up=1.0, glow=1.0, big=True, pluck=(1.4, 1, 1), spark=True, gape=1, run=0.1),
                            F(by=1, up=1.0, glow=0.5, big=True, pluck=(-1, -1, 1), run=0.3),
                            F(lean=1, up=1.0, glow=1.0, big=True, pluck=(1, 1.4, 1), spark=True, gape=1, run=0.5),
                            F(by=1, up=0.8, glow=0.5, big=True, pluck=(-1, 1, 1), run=0.7),
                            F(lean=1, up=0.5, glow=1.0, big=True, pluck=(1, 1, 1.4), spark=True, gape=1, run=0.9),
                            F(run=0.1)],
                 durations=[0.12, 0.18, 0.15, 0.18, 0.15, 0.17], events=[(0, "fire"), (2, "fire"), (4, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, eye=0.5, glow=-0.5, bits=((3.5, 26.5), (12.5, 33.5), (20.5, 35.5)))],
                 fps=12, loop=False),
            clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0, snapped=(2,), up=0.2), dry(F(by=1, **dead), 0.2),
                           dry(self.broken(0), 0.3), dry(self.broken(1), 0.4), dry(self.heap(20, 6, 1.0), 0.45), fade(dry(self.heap(18, 3, 0.0), 0.45), 0.4)],
                 fps=10, loop=False),
        ]

    def broken(self, t):  # t 0: the frame in three arcs; 1: the stilts apart, the beds of the bowl on the ground
        cv = TCanvas(self.W, self.H)
        d = 6 * t
        for hip, foot, knee, m in (((12, 31 + d), (5 - t, 39.4), -2, P.chitin), ((20, 31 + d), (26 + t, 39.4), 2, SHIN),
                                   ((16, 32 + d), (16 + 4 * t, 39.4), 1, SHIN)):
            stilt(cv, hip, foot, m, r=1.0, knee=knee, at=0.45)
        arcs = (((11, 25), (7.5, 20.5), (7, 15.5)), ((6.5, 11), (9, 7.5), (13, 6)), ((18, 6.5), (22, 7.5), (26, 10.5)))
        for k, a in enumerate(arcs):
            c, turn, (mx, my) = a[1], (-0.5, -0.9, 1.0)[k] * t, ((0, 11), (1, 15), (1.5, 15))[k]
            q = [polar(c, math.atan2(y - c[1], x - c[0]) + turn, math.hypot(x - c[0], y - c[1])) for x, y in a]
            q = [(x + mx * t, y + my * t) for x, y in q]
            if k < 2:  # its blade is still on it
                shard(cv, q[1], -PI * 1.12 + turn, 5.5, 3.0, P.salt, belly=0.5)
            harp(cv, q, [], FRAME, r=1.5)
        cv.part(line=False)
        for x, y, a in ((13, 11, 0.2), (22.5, 13, -0.2), (17.5, 12, 0.2))[2 * t:]:  # the ends of the strings, falling
            cv.tline((x, y + 7 * t), (x + 4 * math.sin(a), y + 7 * t + 4), P.salt, inten=T[1])
        x, y = 16, 25 + d
        self.beak(cv, x + 8.5, y - 1.5 + 1.5 * t)
        cv.part()
        for k, dx, dy, a in ((2, 1.5 + t, 5.5 - t, 0.0), (1, -1.5 - 1.5 * t, 1, 0.0), (0, 1.5, -3.5 + 0.5 * t, 0.1 * t)):
            cv.part()
            self.slab(cv, x + dx, y + dy, k, a)
            if k == 1:
                self.core(cv, x + dx, y + 3, CPose(glow=-1.0))
        cv.part(line=False)
        for q in ((9, 24), (22, 26), (9.5, 30), (21, 30), (24, 33)):  # the sand between the beds
            cv.tdisc((q[0] + 0.5, q[1] + 0.5 + d), 0.56, P.dust, flat=T[1])
        return finish(cv)

    def heap(self, w, h, grains):
        cv = TCanvas(self.W, self.H)
        shard(cv, (16, 37), -PI / 2 + 0.25, 9.0, 3.2, P.salt)
        if grains:
            harp(cv, [(6.5, 38), (7.5, 34.5), (10.5, 33)], [], FRAME, r=1.4)
            fulgurite(cv, (12, 36), 2.0, P.fulgur, pulse=-1.0, halo=False)
        dune(cv, (16, 40), w, h, P.sandstone, seed=2)
        if grains:
            cv.part()
            self.slab(cv, 23, 35, 2, 0.35)
            for x, y in ((12.5, 29.5), (22.5, 30.5), (26.5, 33.5)):
                cv.tdisc((x, y), 0.56, P.dust, flat=T[1])
        return finish(cv)


emit(Crissel, __name__)
