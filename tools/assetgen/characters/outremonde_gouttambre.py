"""Outremonde, les Sables creux: the Gouttambre (36x32, box 18x20), a flying drop of amber, a fossil for a pupil.

It flies on two razor shells behind it; its crest is two blades of gypsum on its back; its heart sits in the spiral of an
ammonite, and the ray leaves from the lens in front (29, 17)."""
from outremonde_common import *  # noqa: F401,F403
import raster  # noqa: E402  the kit sets its path

P = PAL["sables"]
HEART, LENS = (22, 18), (29, 17)
SHARDS = [  # the four pieces of the death, in the frame of the resting body: outline, slide when it snaps, when it falls, turn
    ([(0, 0), (15, 0), (14, 16), (16.5, 19), (14, 32), (0, 32)], (0.0, 0.75), (-2.5, 1.0), -0.25),        # the tail
    ([(15, 0), (28, 0), (24, 14.5), (19, 13.5), (14, 16)], (-1.0, -1.5), (-1.0, -3.5), -0.15),              # the back
    ([(28, 0), (36, 0), (36, 32), (27, 32), (26, 23), (27, 18), (24, 14.5)], (0.7, 0.0), (2.5, 0.0), 0.2),  # the lens
    ([(14, 16), (19, 13.5), (24, 14.5), (27, 18), (26, 23), (27, 32), (14, 32), (16.5, 19)], (0.0, 1.5), (0.5, 2.5), 0.1)]  # the fossil


class GPose(Pose):
    DEFAULTS = dict(dx=0, dy=0, tilt=0.0, wing=1.0, rear=None, lag=0.0, up=0.0, glow=0.0, lit=0.0, lens=0.0, run=None,
                    grains=None, crack=False, dry=False, burst=False, only=None, piece=None, matter=None, slide=(0.0, 0.0), size=1.0)


class Gouttambre:
    ID = "gouttambre"
    REGION = "sables"
    W, H = 36, 32
    BOX = (9, 6, 27, 26)

    def razor(self, cv, hinge, ang, ln, w, m, bend=1.0):
        """A razor shell: a sabre narrow at the hinge, round at the tip, its lit edge, its beds of growth, one rib."""
        at = frame(hinge, ang)
        spine = lambda t: bend * (4 * t * (1 - t) - 1.2 * t * t)  # noqa: E731
        prof = [(0.0, 0.7), (0.25, 0.8 * w / 2), (0.55, w / 2), (0.8, 0.95 * w / 2), (0.94, 0.62 * w / 2), (1.0, 0.2 * w / 2)]
        cv.part()
        mask = cv.tpoly([at(ln * t, spine(t) - h) for t, h in prof] + [at(ln * t, spine(t) + h) for t, h in prof[::-1]], m, flat=T[2])
        for x0, x1, tone in ((0.36, 0.47, 3), (0.62, 0.73, 3), (0.86, 1.1, 1)):  # the beds
            cv.tpoly([at(ln * x0, -w), at(ln * x1, -w), at(ln * x1, w), at(ln * x0, w)], m, flat=T[tone], decal=True, clip=mask)
        cv.tchain([at(ln * t, spine(t) - h * 0.75) for t, h in prof[1:-1]], [0.75] * 4, m, flat=T[0], decal=True, clip=mask)
        cv.tchain([at(ln * t, spine(t) + h * 0.8) for t, h in prof[:-1]], [0.5] * 5, m, flat=T[3], decal=True, clip=mask)

    def wings(self, cv, p):
        rear = p.wing if p.rear is None else p.rear
        self.razor(cv, (12, 14), -3.05 + 0.4 * rear, 8.2, 4.0, P.far(P.salt), 0.6)
        self.razor(cv, (12, 13), -2.85 + 0.98 * p.wing, 10.2, 4.8, P.salt, 0.9)
        cv.part()
        cv.tcapsule((12, 13), (17, 16), 1.2, 1.2, P.chitin)  # the only link with the body

    def claw(self, cv, x, y, k, lag, m):
        """A hook that trails under the drop, `k` its size."""
        cv.part()
        cv.tchain([(x, y), (x - k * (0.4 + 0.5 * lag), y + 2.4 * k), (x - k * (1.6 + lag), y + 4.0 * k), (x - k * (3.0 + lag), y + 4.8 * k)],
                  [1.2, 1.0, 0.8, 0.45], m)

    def drop(self, cv, p):
        m = p.matter or (P.far(P.amber) if p.dry else P.amber)
        body = amber_drop(cv, (24.5, 17.5), 27.0, 7.5, m, bubbles=1)
        for y, x0, x1, bed, tone in ((17, 3, 14, m, 3), (19, 3, 10, m, 3), (21, 3, 15, P.sandstone, 3), (22, 3, 16, P.sandstone, 2),
                                     (23, 3, 17, P.sandstone, 3), (24, 3, 18, P.sandstone, 2)):  # the silt it closed on
            cv.tpoly([(x0, y), (x1, y), (x1, y + 1), (x0, y + 1)], bed, flat=T[tone], decal=True, clip=body)
        cv.part(line=False)
        cv.tdisc(HEART, 6.2, m, flat=T[3 if p.lit else 1], decal=True, clip=body)  # the bed of the fossil, dark under a lit coil
        n = 28
        coil = [polar(HEART, TAU * (0.5 - 1.25 * i / n), 6.9 - 3.0 * i / n) for i in range(n + 1)]
        for i in range(n):  # the ammonite, from the outside in: around the heart, never under it
            on = i < p.lit * n
            cv.tcapsule(coil[i], coil[i + 1], 0.6, 0.6, P.flare if on else P.amber, flat=T[2 if on else 4], decal=True, clip=body)
        if p.crack:  # starred: the light first, then the dark
            for k in range(5):
                a = TAU * (k + 0.55) / 5
                q = polar(HEART, a + 0.3, 5.0)
                for q0, q1 in ((polar(HEART, a, 2.5), q), (q, polar(HEART, a, 8.5))):
                    cv.tcapsule(q0, q1, 0.5, 0.5, P.amber if p.dry else P.flare, flat=T[4 if p.dry else 1], decal=True, clip=body)
        if p.glow >= 0.75:  # charged: pale, then white, in a ring of turquoise that parts it from the coil
            cv.part(line=False)
            cv.tdisc(HEART, 4.0, P.fulgur, flat=T[2])
            cv.tdisc(HEART, 3.0, P.fulgur, flat=T[0 if p.glow >= 1 else 1], decal=True)
        else:
            fulgurite(cv, HEART, 3.0, P.fulgur, pulse=p.glow, crack=p.crack and p.glow > -1, halo=False)
        lens(cv, LENS, 3.0, 3.0, P.far(P.amber) if p.lens < 0 else P.amber, pulse=max(0.0, p.lens), light=P.flare)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=(20, 18), offset=(p.dx + p.slide[0], p.dy + p.slide[1]), scale=(p.size, p.size))
        if p.only != "drop":
            self.wings(cv, p)
        if p.only is None:
            rose(cv, [(20, 12, 0.76), (27.5, 11)], p.up, 9.6, P.salt, w=4.2, flat=0.8, lie=[-PI + 0.78, -PI + 0.72],
                 stand=[-PI / 2 - 0.4, -PI / 2 - 0.2], root=0.7, belly=0.4)
            self.claw(cv, 17, 24, 1.0, p.lag, P.chitin)
            self.claw(cv, 25, 24.4, 0.75, 0.6 * p.lag, P.chitin)
        if p.only != "wings":
            self.drop(cv, p)
        if p.piece:
            cv.mat[~cv.poly_mask([cv.T(q) for q in p.piece])] = -1  # before the contour: the break gets its own
        if p.run is not None:
            trickle(cv, (10, 23), 7, p.run, P.dust, n=2)
        if p.grains is not None:
            trickle(cv, (20, 26), 5, p.grains, P.dust, n=3, thread=0)
        if p.burst:
            cv.part(line=False)
            for a, ln, w in ((-0.75, 7.0, 0.8), (0.75, 7.0, 0.8), (0.0, 7.0, 1.4)):
                cv.tcapsule(polar(LENS, a, 2.5), polar(LENS, a, ln), w, 0.4, P.flare, flat=T[0])
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(GPose(**kw))  # noqa: E731

        def fire(w, **kw):  # the drop alone wears the light of its ray
            body, drop = F(**kw), F(only="drop", **kw)
            near = raster._disc_max(np.where(drop[..., 3] > 0, 0, body[..., 3]), 2 * Canvas.SCALE) > 0
            halo = [heavy(drop, 2, P.amber)] * (w > 1) + [heavy(drop, 1, P.flare)]
            for h in halo:  # whole arcs only: no crumb between the blades nor between the hooks
                h[near] = 0
            return over(*halo, body)

        def broken(k):  # `k` 1 the drop snaps, 2 it falls, already sand
            fall = 2 * (k - 1)
            parts = [F(only="wings", dry=True, wing=0.7 - 0.3 * (k - 1), tilt=-0.15 * (k - 1), slide=(1.0 * (k - 1), fall))]
            parts += [F(only="drop", dry=True, glow=-1.0, lens=-1.0, piece=q, tilt=a * (k - 0.5), slide=(at[k - 1][0], at[k - 1][1] + fall),
                        size=1.15 - 0.15 * k, matter=P.sandstone if k == 2 else None) for q, *at, a in SHARDS]
            cv = TCanvas(self.W, self.H)
            for x, y in ((9, 3), (15, 5), (21, 4), (27, 5), (31, 3)):
                trickle(cv, (x, 32 - 3 * y + 3 * k), 2 * y - 3 * k, 0.3 * x % 1, P.dust, n=2, thread=0)
            return over(finish(cv), *parts)

        def rest():
            cv = TCanvas(self.W, self.H)
            shard(cv, (25, 28.5), -PI / 2 + 0.35, 10.0, 3.8, P.salt)
            cv.part()
            shell = cv.tdisc((17, 26), 4.5, P.amber, flat=T[0])  # the fossil alone, half in the sand
            coil = [polar((17, 26), TAU * (0.5 - 1.6 * i / 20), 4.0 - 3.6 * i / 20) for i in range(21)]
            cv.tchain(coil, [0.5] * 21, P.amber, flat=T[4], decal=True, clip=shell)
            dune(cv, (19, 31), 24, 4, P.sandstone)
            return fade(finish(cv), 0.6)
        # the beat: body, front wing, rear wing (late), hooks: it falls on 0-2, climbs on 3-5
        dance = [(0, 1.0, 1.1, -1.0), (0, 0.5, 0.8, 0.0), (2, 0.0, 0.2, 1.0), (1, 0.35, -0.1, 0.5), (0, 1.15, 0.5, 0.0), (-1, 0.8, 1.0, -0.5)]
        return [
            clip("idle", [F(run=0.0), F(dy=1, wing=0.85, run=0.25), F(glow=0.5, run=0.5), F(dy=-1, wing=0.9, lag=1.0, run=0.75)], fps=7),
            clip("move", [F(dy=y, wing=w, rear=b, lag=g, tilt=0.14, run=i / 6) for i, (y, w, b, g) in enumerate(dance)], fps=12),
            clip("telegraph", [F(up=0.2, wing=1.1, run=0.1), F(up=0.5, glow=0.5, run=0.3), F(up=0.75, glow=0.5, lit=0.6, run=0.5),
                               F(up=1.0, glow=0.75, lit=1.0, lens=0.5, run=0.7),
                               F(up=1.0, glow=1.0, lit=1.0, lens=1.0, wing=0.9, rear=1.2, dx=-1, run=0.9)],
                 durations=[0.15, 0.16, 0.16, 0.16, 0.17]),
            clip("attack", [F(dx=-2, up=1.0, glow=1.0, lit=1.0, lens=1.0, wing=0.7, burst=True),
                            fire(2, dx=-1, up=1.0, glow=1.0, lit=1.0, lens=1.0, wing=0.9, run=0.3),
                            fire(1, dx=-1, dy=1, up=0.9, glow=0.75, lit=1.0, lens=1.0, wing=0.8, run=0.6),
                            F(lens=-1.0, lag=0.5, run=0.9)], durations=[0.10, 0.27, 0.27, 0.26], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, glow=-0.5, wing=0.8, grains=0.4)], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True, wing=0.9), F(glow=-1.0, lens=-1.0, dry=True, crack=True, wing=0.7),
                           broken(1), broken(2), rest()], fps=10, loop=False),  # the heart is out from frame 2
        ]


emit(Gouttambre, __name__)
