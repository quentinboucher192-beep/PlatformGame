"""Outremonde, les Conduits: the Grenaillon (32x16, box 20x12), a long woodlouse of iron that spits a steel ball."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["conduits"]
PLATES = (P.iron, P.copper, P.iron, P.copper, P.iron, P.iron)  # from the tail to the neck
AT = (3, 6, 10, 13, 17, 20)  # the rear edge of each plate: whole pixels, so that a tooth keeps its shape
RISE = (0.0, 0.0, 0.2, 0.5, 0.6, 1.0)  # how much of `rear` each plate takes: the body bends, it does not tilt


class GPose(Pose):
    # dx: the body, gap: plates apart (+) or packed (-), lift: pixels per plate, rear: the front raised, out: the head,
    # up: the crest (None: fallen), glow: the heart, bump: the plate the ball is under, gape: the mouth, ball: seen in it,
    # sag: the body down, back: turned over, curl: the legs folded
    DEFAULTS = dict(dx=0, gap=0.0, lift=(0,) * 6, rear=0, out=0, up=0.0, glow=0.0, eye=1.0, step=None, bump=None,
                    gape=0.0, ball=False, crack=False, muzzle=False, smoke=None, chips=None, sag=0,
                    back=False, curl=0.0)


class Grenaillon:
    ID = "grenaillon"
    REGION = "conduits"
    W, H = 32, 16
    BOX = (6, 4, 26, 16)

    def body(self, p):
        """The beast on its canvas, steam and flashes left out; `back`: turned over, its legs in the air."""
        cv = TCanvas(self.W, self.H, center=(15, 10.5), scale=(1, -1 if p.back else 1))
        xs = [round(x + p.dx + k * p.gap) for k, x in enumerate(AT)]
        ups = [round(p.rear * r) + l - p.sag for r, l in zip(RISE, p.lift)]
        self.legs(cv, p, xs)
        cv.part()
        cv.tellipse(((xs[0] + xs[5] + 5) / 2, 10.6 - 0.3 * p.rear), (xs[5] - xs[0]) / 2 + 2, 2.8, P.hide,
                    ang=-0.07 * p.rear, bias=-0.1)
        y = 9 - round(p.rear) + p.sag
        self.x = x = xs[5] + 6 + p.out
        self.y = y
        cv.part()
        cv.tellipse((xs[5] + 3 + 0.5 * p.out, y - 0.3), 2.6, 3.3, P.far(P.flesh))  # the soft neck, darker than the scales
        tops = [5.0 - u + (k in (0, 5)) for k, u in enumerate(ups)]
        if p.up is not None:  # a raised plate shortens its needle: the outline never goes over row 1
            crest(cv, [(q + 0.8, t + 1, min(1.0, (t - 1) / 4)) for q, t in zip(xs, tops)],
                  p.up, 4.0, P.verdigris, tip=P.lichen, flat=0.5, lie=-PI / 2 - 0.35)
        for k, (q, t, u, m) in enumerate(zip(xs, tops, ups, PLATES)):
            low = 12.0 - u + max(0, p.lift[k])  # a plate that breathes grows: its lower edge stays, the belly too
            mask = self.plate(cv, (q, t), 4 if k == 5 or p.gap > 0.5 else 5, low - t, m)
            if m is P.copper:
                stain(cv, mask, (q + 1.5, low), 1.3, P.verdigris, seed=3)
            if k == 0:
                stain(cv, mask, (q + 1.5, low - 0.5), 1.4, P.rust, seed=2, bias=0.15)
            if k == 4:
                for a, b, c in ((q + 2, low - 1, 1.0), (q + 1.5, low - 2.5, 0.56)):  # never blinks
                    cv.tdisc((a, b), c, P.lichen, flat=T[1], decal=True, clip=mask)
            if p.bump == k:
                cv.tellipse((q + 2.0, t + 3), 2.5, 2.5, m, bias=0.1, decal=True)
        # two sizes only, 6 and 7 pixels high, their lower lip on the same row
        # over the last plate: a head drawn in keeps its ring
        my, mr = (y - 0.5, 3.5) if p.gape else (y, 3.0)
        _, mouth = bell(cv, (x - 4, my), (x, my), 2.3, mr, P.copper, P.hole, depth=0.65)
        if p.ball:
            cv.tdisc((x + 0.5, my), 1.5, P.steel, flat=T[1], clip=mouth)
            cv.tdisc((x - 0.5, my - 1), 0.6, P.steel, flat=T[0], clip=mouth)
        eye(cv, (xs[5] + 3 + min(0, p.out), y - 2), 1.0, P.eye, open=p.eye, look=(0.6, 0.0), lid=P.flesh)
        self.heart(cv, (xs[3] + 0.5, 9.5 - ups[2]), p)
        return cv

    def heart(self, cv, c, p):
        """The gauge swells with its charge: 5 pixels, 6 when it pales, 7 when it is white, still ringed with blue."""
        gauge(cv, c, 3.0 if p.glow == 0.75 else 2.5, P.pilot, pulse=p.glow, crack=p.crack, halo=False)
        if p.glow >= 1:
            cv.tdisc(c, 3.5, P.pilot, flat=T[2])
            cv.tdisc(c, 2.5, P.pilot, flat=T[0])

    def plate(self, cv, c, w, h, m):
        """One scale of the back: its raised rear corner a tooth on the silhouette, its front sliding under the next."""
        (x, y) = c
        cv.part()
        mask = cv.tpoly([(x, y), (x + 1.5, y), (x + w - 1, y + 2.6), (x + w, y + 3.6), (x + w, y + h - 1),
                         (x + w - 1, y + h), (x + 1, y + h), (x, y + h - 1.5)], m, flat=T[2])
        cv.tpoly([(x + w - 2, y), (x + w, y), (x + w, y + h), (x + w - 2, y + h)], m, flat=T[3], decal=True, clip=mask)
        cv.tpoly([(x, y), (x + 1.5, y), (x + w - 1, y + 2.6), (x + w - 1, y + 4), (x + 1, y + 2), (x, y + 3)], m,
                 flat=T[1], decal=True, clip=mask)  # the light, on the slope only
        cv.tpoly([(x, y), (x + 1.2, y), (x + 1.2, y + 1), (x + 1, y + 2), (x, y + 2)], m, flat=T[0], decal=True, clip=mask)
        low = sorted(cv.T(q)[1] for q in ((x, y), (x, y + h)))
        cv.put(mask & (cv.py > low[1] - 0.28 * (low[1] - low[0])), T[3], m, decal=True)
        return mask

    def legs(self, cv, p, xs):
        """Seven thin legs, a wave from the back to the front; the first three follow a front that rears."""
        cv.part()
        for k in range(7):
            x = xs[0] + 3 + (xs[5] - xs[0]) * k / 6
            dx, dy = gait(p.step, -TAU * k / 3.5, 1.0, 1.2)
            up = round(p.rear * max(0, k - 3) / 3)
            foot = (x + dx + (k - 3) / 2 * (1 - 2 * p.curl) + 0.5 * up, 15.5 + dy - up - 1.5 * p.curl)
            cv.tline((x, 12.5 - 0.5 * up), foot, P.steel, T[1 + k % 2])

    def draw(self, p):
        cv = self.body(p)
        x, y = self.x, self.y
        if p.muzzle:  # the shot: a white star at the mouth
            cv.part(line=False)
            c = (x + 1.5, y - 0.5)
            cv.tpoly([polar(c, TAU * j / 8, 1.5 if j % 2 else 4.0 if j % 4 else 2.4) for j in range(8)], P.steam, flat=T[1])
            cv.tdisc(c, 1.6, P.steam, flat=T[0])
        if p.smoke is not None:
            puff(cv, (x + 1.5, y - 0.5 - 6 * p.smoke), 3.2, P.steam, age=p.smoke, seed=5)
        if p.chips is not None:
            sparks(cv, (x - 0.5, y - 4), -PI / 2 - 0.2, p.chips, P.bare(P.copper), n=5, r=10.0, spread=1.9)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(GPose(**kw))  # noqa: E731
        even, odd = (0, 1, 0, 1, 0, 1), (1, 0, 1, 0, 1, 0)
        at = lambda k: tuple(int(j == k) for j in range(6))  # noqa: E731
        return [
            clip("idle", [F(), F(lift=even), F(glow=0.5), F(lift=odd, eye=0.0)], fps=6),
            clip("walk", [F(step=TAU * i / 6, lift=tuple(int((k - i) % 6 < 2) for k in range(6))) for i in range(6)],
                 fps=11, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(out=-2, up=0.1, glow=0.2, eye=0.5),
                               F(out=-2, up=0.5, glow=0.3, eye=0.5, bump=1, lift=at(1)),
                               F(out=-2, up=1.0, glow=0.5, eye=0.5, bump=3, lift=at(3)),
                               F(out=-1, up=1.0, glow=0.75, eye=0.5, bump=5),
                               F(out=-1, up=1.0, glow=1.0, eye=0.5, gape=1.0, ball=True)],
                 durations=[0.13, 0.13, 0.14, 0.15, 0.15]),
            clip("attack", [F(out=2, up=1.0, glow=1.0, gape=1.0, muzzle=True),
                            F(dx=-1, gap=-0.4, out=-1, up=0.6, glow=0.5, eye=0.0, smoke=0.15),
                            F(out=-1, gap=-0.2, up=0.4, glow=0.3, eye=0.5, smoke=0.35), F(smoke=0.55)],
                 durations=[0.05, 0.07, 0.09, 0.12], events=[(0, "fire")]),
            clip("telegraph_ruade", [F(rear=1, up=0.3, glow=0.3, eye=0.5), F(dx=-1, rear=1, up=1.0, glow=0.5, eye=0.5),
                                     F(dx=-1, rear=2, up=1.0, glow=0.75, eye=0.5),
                                     F(dx=-2, gap=0.3, rear=2, up=1.0, glow=1.0, eye=0.5)],
                 durations=[0.09, 0.1, 0.1, 0.11]),
            clip("ruade", [F(dx=2, up=0.8, glow=1.0, out=1, chips=0.24),
                           F(dx=3, gap=-0.5, up=0.4, glow=0.5, eye=0.0, chips=0.33),
                           F(dx=-1, up=0.2, glow=0.3, eye=0.5), F()],
                 durations=[0.04, 0.06, 0.1, 0.12], events=[(0, "hit")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0, glow=-0.5)), F(dx=1, eye=0.5, glow=-0.5)], fps=12, loop=False),
            clip("death", [flash(F(eye=0.0, up=0.4)), F(crack=True, eye=0.0, up=-0.4),
                           F(glow=-1.0, eye=0.0, up=-0.4, sag=1)] + [self.wreck(k) for k in range(3)], fps=10, loop=False),
        ]

    def wreck(self, k):
        """The end: on its back, its legs in the air; then curled, its balls rolling out; then loose plates."""
        if k < 2:
            cv = self.body(GPose(back=True, up=None, glow=-1.0, eye=0.0, curl=float(k), gap=0.6 * k, out=-2 * k,
                                 lift=(0, -k, 0, -k, 0, -k)))
        else:
            cv = TCanvas(self.W, self.H)
            for x, y, a, m in ((2, 10, -0.5, 0), (7, 9, 0.9, 1), (12, 10, -0.2, 2), (18, 9, 1.2, 3), (23, 10, 0.3, 4)):
                cv.t_c, cv.t_rot = (x + 2.5, y + 2.5), a
                self.plate(cv, (x, y), 5, 5, P.steel if PLATES[m] is P.iron else P.copper)
            cv.t_rot = 0.0
        balls = TCanvas(self.W, self.H)
        for x0, v in ((28.5, 0.5), (23.5, 0.5), (4.5, -1)) if k else ():
            balls.part()
            balls.tdisc((x0 + v * k, 14.5), 1.5, P.steel)
        img = over(finish(cv), finish(balls))
        st = TCanvas(self.W, self.H)
        for j, (x, y) in list(enumerate(((14, 9), (8, 9), (22, 9))))[:1 + k]:
            age = 0.3 * k + 0.1 * (j % 2)
            puff(st, (x, y - 3 - 4.5 * age), 2.4, P.steam, age=age, seed=j)
        return over(fade(flash(img, 0.2), 0.4) if k == 2 else img, finish(st))


emit(Grenaillon, __name__)
