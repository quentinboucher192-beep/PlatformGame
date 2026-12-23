"""Outremonde, la Forge noyée: the Gueusard (64x52, box 32x34), a pig of cast iron under its lifting ring, on one foot by a folded chain."""
from contextlib import contextmanager

from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
HIP, SOLE = (34, 36), (32, 51)  # where the tendon holds the block (it topples round it); the middle of the foot's sole
DEG = PI / 180


class GPose(Pose):
    # bx, by, ang: the block (by > 0: lower), degrees; fx, fy: the foot; ring: pixels its lifting ring leans; up: the crest;
    # heat: the light from below; glow: the heart; dust: a blow on the ground (its age); flick, speed: the frames of the blow
    DEFAULTS = dict(dx=0, bx=0, by=0, ang=0.0, fx=0, fy=0, ring=0, up=0.0, sway=0.0, heat=0.0, glow=0.0, eye=1.0, crack=False, cold=False,
                    dust=None, wide=2.0, flick=False, speed=False, chips=False, comb=None)


@contextmanager
def moved(cv, c, off, ang=0.0):
    """Inside it, everything is drawn turned by `ang` round `c`, and `c` carried by `off`, over the canvas's own transform."""
    was = cv.t_rot, cv.t_c, cv.t_off
    q = cv.T((c[0] + off[0], c[1] + off[1]))
    cv.t_rot, cv.t_c, cv.t_off = was[0] + ang, c, (q[0] - c[0], q[1] - c[1])
    yield
    cv.t_rot, cv.t_c, cv.t_off = was


class Gueusard:
    ID = "gueusard"
    REGION = "forge"
    W, H = 64, 52
    BOX = (16, 18, 48, 52)
    CREST = [([(17, 18), (11, 25), (19, 25)], [(17, 18), (13, 5), (24, 18)]),
             ([(18, 25), (13, 32), (20, 31)], [(17, 21), (8, 13), (19, 30)])]
    CRACK = [(31, 14), (30, 20), (28, 23.5), (27.2, 27), (28, 30.5), (30, 34), (29, 39)]  # it goes round the heart
    FALLEN = [([(17, 17), (16, 11), (22, 17)],) * 2, ([(21, 17), (21, 12), (26, 17)],) * 2]  # the crest of the half that lies on its back

    PLATES = [([(18, 26), (22, 25.5), (24, 28), (23, 31), (24, 34), (19, 34)], 1),  # the scales of the rolling mill: they bite the edges
              ([(41, 36), (40.5, 33), (42, 32), (42.5, 29.5), (47, 28), (45, 36)], 2)]

    def ring(self, cv, p):
        q = cv.T((32 + p.ring, 11.5))
        was = cv.t_rot, cv.t_off
        cv.t_rot, cv.t_off = 0.0, (0.0, 0.0)  # never turned and always on the same half pixel: THE VOID keeps its shape
        wheel(cv, (round(q[0]), math.floor(q[1]) + 0.5), 6, 2.5, P.iron)
        cv.t_rot, cv.t_off = was

    def lug(self, cv):
        """The boss the ring goes through, cast with the block."""
        casting(cv, [(27, 19), (37, 19), (35, 15), (29, 15)], P.iron, crown=0, pits=0)

    def plate(self, cv, pts, tone, body):
        """A flake of mill scale: its upper lip lit, its lower one in the shade."""
        at = lambda d: cv.poly_mask([cv.T((x, y + d)) for x, y in pts])  # noqa: E731
        full = at(0) & body
        for mask, t in ((full, 3 + (tone > 1)), (full & at(-1), tone - 1), (full & at(-1) & at(1), tone)):
            cv.put(mask, T[t], P.scale, decal=True)

    def tendon(self, cv, p):
        a, b = (HIP[0] + p.bx, HIP[1] + p.by), (32 + p.fx, 47 + p.fy)
        h, mid = b[1] - a[1], (a[0] + b[0] - 3) / 2
        low = h <= 8  # folded: its elbows stick out further, and thinner, so that daylight still shows between the block and the foot
        s = 10.5 - 0.5 * (h - 11) + 2 * low
        k0, k1 = (mid - s, a[1] + 0.33 * h), (mid + s, a[1] + (0.92 if low else 0.72) * h)
        w = 1.2 if low else 1.7
        for q0, q1, tone in ((a, k0, 2), (k1, b, 2), (k0, k1, 2)):  # three straight strokes, the long one in front: a Z drawn at once would bite itself
            cv.part()
            links = cv.tcapsule(q0, q1, w, w, P.scale, flat=T[tone])
        n, ln = 5, math.dist(k0, k1)
        ux, uy = (k1[0] - k0[0]) / ln, (k1[1] - k0[1]) / ln
        for i in range(n):  # its links: a joint of shade across, a gleam on the shoulder of each
            c = lerp2(k0, k1, (i + 0.5) / n)
            cv.tline((c[0] - 1, c[1] + 0.5 - w), (c[0] + 0.5, c[1] + 0.5 - w), P.scale, T[0], decal=True)
            if i:
                c = lerp2(k0, k1, i / n)
                cv.tcapsule((c[0] + 3 * uy, c[1] - 3 * ux), (c[0] - 3 * uy, c[1] + 3 * ux), 0.5, 0.5, P.scale, flat=T[4], decal=True, clip=links)
        for k in (k0, k1):  # the pins of its two elbows
            cv.part()
            cv.tdisc(k, 1.5 if low else 2, P.iron, flat=T[1])
            cv.tdisc((k[0] + 0.5, k[1] + 0.5), 0.8, P.iron, flat=T[3], decal=True)

    def foot(self, cv, p):
        with moved(cv, SOLE, (p.fx, p.fy)):
            casting(cv, [(22, 46), (42, 46), (45, 51), (19, 51)], P.iron, heat=p.heat, pits=0)

    def block(self, cv, p, broken=False):
        self.lug(cv)
        body = casting(cv, [(17, 17), (47, 17), (43, 36), (21, 36)], P.iron, seed=1)
        for y, tone in ((21.5, 3), (22.5, 1)):  # the joint of the mould, under its lip
            cv.tline((18, y), (46, y), P.iron, T[tone], decal=True)
        for pts, tone in self.PLATES:
            self.plate(cv, pts, tone, body)
        if p.heat is not None:  # by hand, not `underglow`: at 20 degrees that one climbs the flank in dots
            for y, tone in ((34.5, 2 if p.heat >= 0.6 else 3), (35.5, 0 if p.heat >= 0.4 else 2)):
                cv.tcapsule((20, y), (44, y), 0.5, 0.5, P.ember, flat=T[tone], decal=True, clip=body)
        comb(cv, p.comb or self.CREST, p.up, P.blue, sway=p.sway)
        cv.tdisc((33.5, 27.5), 7, P.iron, flat=T[1], decal=True, clip=body)  # the hollow of the heart, its lower lip lit
        cv.tdisc((33, 27), 6.5, P.iron, flat=T[4], decal=True, clip=body)
        core(cv, (33, 27), 5, P.acid, pulse=p.glow, crack=p.crack)
        bead(cv, (42, 25), P.eye, 2, 2, open=p.eye)
        if broken:  # the bare grain of the iron on both lips of the crack
            for side in (-1, 1):
                for a, b in zip(self.CRACK[:-1], self.CRACK[1:]):
                    cv.tline((a[0] + side, a[1]), (b[0] + side, b[1]), P.iron, T[0], decal=True)

    def body(self, cv, p):
        up = lambda: moved(cv, HIP, (p.bx, p.by), p.ang * DEG)  # noqa: E731
        with up():
            self.ring(cv, p)
        self.tendon(cv, p)
        self.foot(cv, p)
        with up():
            self.block(cv, p)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        self.body(cv, p)
        if p.flick:
            burst(cv, (18, 48), 4, P.flare, turn=0.125)
        if p.speed:
            for x, y in ((6, 24.5), (4, 30.5), (8, 36.5)):
                cv.part(line=False)
                cv.tline((x, y), (x + 5, y), P.bare(P.blue), T[0])
        if p.dust is not None:
            for x, k, s in ((17 - p.wide, 0.8, 1), (48.5 + p.wide, 1.0, 2)):  # it falls forward: the front one is the biggest
                puff(cv, (x + p.fx, 50 - 0.3 * p.wide), k * p.wide, P.steam, age=p.dust, seed=s)
        if p.chips:  # three flakes of mill scale off its flank
            for x, y, w, h in ((14, 32, 2, 2), (10, 36, 2, 1), (14, 39, 2, 2)):
                cv.part(line=False)
                cv.tpoly([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], P.bare(P.scale), flat=T[1])
        return finish(chill(cv) if p.cold else cv)

    def lay(self, rear, front, ring, p):
        """The end: the foot and its chain, the two halves of the block and its ring, each turned by degrees and laid: (from, to, angle)."""
        D = lambda *pieces: lambda cv: ([f(cv, p) for f in pieces], chill(cv))  # noqa: E731
        cut = lambda x, part: (self.CRACK + [(x, 60), (x, -10), (33, -10)], part[0], part[1], part[2] * DEG)  # noqa: E731
        img = shatter(self.W, self.H, D(lambda cv, p: self.block(cv, p, True)), [cut(-10, rear), cut(80, front)])
        base = shatter(self.W, self.H, D(self.tendon, self.foot), [(None, SOLE, SOLE, 0.0)])
        return over(base, img, shatter(self.W, self.H, D(self.ring), [(None, (32, 11.5), ring, 0.0)]))

    def clips(self):
        F = lambda **kw: self.draw(GPose(**kw))  # noqa: E731
        dead = dict(cold=True, eye=0.0, glow=-1.0, heat=None)
        fallen = self.lay(((17, 17), (8, 51), -78.1), ((47, 17), (62, 51), 78.1), (32, 36.5),
                          GPose(by=8, comb=self.FALLEN, **dead))
        return [
            clip("idle", [F(), F(by=1, sway=-1), F(glow=0.5), F(by=-1, sway=1)], fps=6),
            clip("walk", [F(by=3), F(by=-1, fy=-2, up=0.1), F(by=-2, fy=-2, ring=-1, up=0.2), F(by=-1, up=0.1), F(by=3, dust=0.2), F()],
                 fps=10, events=[(4, "footstep")]),
            clip("telegraph", [F(by=2, up=0.5, glow=0.25, heat=0.4), F(by=5, up=0.75, glow=0.5, heat=0.5),
                               F(by=3, ang=8, up=1.0, glow=0.75, heat=0.75, ring=1), F(by=3, ang=12, up=1.0, glow=0.75, heat=1.0, ring=2),
                               F(by=3, ang=12, up=1.0, glow=1.0, heat=1.0, ring=2, dx=1)], durations=[0.15] * 5),
            clip("attack", [F(bx=5, by=0, ang=15, up=1.0, glow=1.0, heat=1.0, ring=1, flick=True),
                            F(bx=6, by=-3, ang=14, up=0.8, sway=-1, glow=0.75, heat=1.0, speed=True),
                            F(bx=7, by=-1, ang=19, fx=-4, up=0.78, sway=-2, glow=0.75, heat=1.0, ring=-2),
                            F(bx=7, by=2, ang=22, fx=-2, up=0.76, sway=-1, glow=0.5, heat=1.0),
                            F(bx=8, by=6, ang=19, up=0.74, sway=1, glow=0.5, heat=0.5, ring=2, dust=0.0, wide=5.5),
                            F(bx=5, by=3, ang=7, up=0.5, glow=0.0, heat=0.0, ring=1, dust=0.5, wide=6.0)],
                 durations=[0.07] * 5 + [0.10], events=[(0, "fire"), (4, "sfx:golem_slam")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, chips=True)], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True), F(by=3, **dead), F(by=6, ring=1, **dead),
                           self.lay(((21, 36), (19, 43), -25), ((43, 36), (45, 43), 22), (28, 19.5), GPose(by=6, **dead)),
                           fallen, vapour(fallen, (34.5, 34), 0.5, P.steam)], fps=8, loop=False),
        ]


emit(Gueusard, __name__)
