"""Outremonde, la Forge noyée: the Tenaillon (40x40, box 16x28), an open pair of tongs that walks on its own handles: two uneven
jaws round a great void, a low rivet that holds the heart, its two blades of blued steel outside the long jaw."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
RIVET = (20.0, 29.0)
# the two irons, crossed at the rivet: a handle and the jaw across from it are one piece: (the handle from its foot, the jaw from the rivet,
# drafted: (x, y, width)), and the pits of each, always on the same grain of the iron (the 1st alone in x1)
LONG = [(24.5, 37.0), (24.5, 34.0)], [(20.5, 29.5, 5.4), (13.6, 24.6, 5.4), (9.4, 19.2, 5.0), (8.0, 13.4, 4.4), (9.2, 8.0, 3.8), (12.6, 4.6, 3.4), (17.4, 3.6, 3.0)]
SHORT = [(16.5, 37.0), (16.5, 34.0)], [(20.5, 29.5, 5.4), (27.4, 24.8, 5.2), (31.2, 19.6, 4.8), (31.7, 15.0, 4.2), (30.7, 12.0, 3.4), (28.3, 11.2, 3.0)]
PITS = {id(LONG): [(12.5, 22.5), (9.5, 17.5), (10.5, 7.5)], id(SHORT): [(30.5, 20.5), (26.5, 24.5), (31.5, 11.5)]}
# the crest: each blade lying, half way (it swings out round its foot, never flat) and erect
CREST = [([(6.6, 13.2), (3.6, 22.4), (9.6, 19.0)], [(7.0, 9.4), (2.8, 12.6), (8.0, 18.2)], [(9.8, 6.6), (3.5, 4.2), (6.4, 16.2)]),
         ([(9.6, 19.6), (6.6, 28.6), (13.6, 24.6)], [(8.8, 17.4), (3.4, 22.8), (13.6, 25.2)], [(8.0, 16.4), (3.0, 17.8), (13.4, 25.2)])]
GRAINS = {0: (), 1: [((24, 7), 1)], 2: [((23, 5), 1), ((26, 8), 1), ((24, 9), 1)], 3: [((22, 7), 1), ((25, 4), 1), ((27, 7), 1), ((24, 9), 1)],
          4: [((24, 6), 1), ((25, 6), 1), ((24, 7), 1), ((25, 7), 1), ((23, 7), 1), ((26, 6), 1), ((24, 5), 1), ((25, 8), 1)]}


class TPose(Pose):
    # b: rivet and jaws up; long, short: pixels each jaw's point moves right; nip: the hook bends down; feet: (x, lift) of each handle
    DEFAULTS = dict(dx=0, b=0, long=0.0, short=0.0, nip=0.0, feet=((0, 0), (0, 0)), up=0.0, glow=0.0, heat=0.0, eye=1.0,
                    grains=0, hit=None, crack=False, chips=None, cold=False)


def turned(by, reach):
    """A jaw swung round the rivet: its point, `reach` pixels above it, moves by `by` pixels to the right."""
    a = by / reach
    return lambda p: frame(RIVET, a)(p[0] - RIVET[0], p[1] - RIVET[1])


def smooth_path(pts, k=4):
    """`pts` [(x, y, width)] through a Catmull-Rom curve, `k` points a span."""
    q = np.array([pts[0], *pts, pts[-1]], float)
    out = [0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)
           for a, b, c, d in zip(q, q[1:], q[2:], q[3:]) for t in np.arange(k) / k]
    return [tuple(v) for v in out + [q[-1]]]


class Tenaillon:
    ID = "tenaillon"
    REGION = "forge"
    W, H = 40, 40
    BOX = (12, 12, 28, 40)

    def iron(self, cv, p, half, jaw, foot):
        """One whole iron, `jaw` and `foot` the maps of its two ends."""
        leg, arm = half
        far = half is SHORT
        at = lambda q: (lambda v: (v[0], v[1] - p.b))(jaw(q))  # noqa: E731
        arm = [(*at(q), q[2]) for q in arm]
        if not far:  # the hook bends down, and sinks into itself rather than leave the frame
            low = p.nip + max(0, p.b)
            arm[-2:] = [(x, y + low * k, w) for (x, y, w), k in zip(arm[-2:], (0.5, 1))]
        arm = smooth_path(arm)
        mask = casting(cv, ribbon([foot(q) for q in leg] + [q[:2] for q in arm], [3, 3] + [q[2] for q in arm]), P.iron, crown=0, side=0, pits=0,
                       shade=0 if far else -1)
        underglow(cv, mask & (cv.py > (18 if far else 24)) & (cv.py < 31), p.heat)
        for q in PITS[id(half)][:1 if cv.R == 1 else 3]:
            x, y = (math.floor(v) + 0.5 for v in cv.T(at(q)))
            cv.disc((x + 0.2, y + 0.25), 0.75, P.iron, flat=T[1], decal=True, clip=mask) if cv.R > 1 else None
            cv.disc((x, y), 0.56, P.iron, flat=T[4 if far else 3], decal=True, clip=mask)
        (ax, ay, _), (ex, ey, _) = arm[-3], arm[-1]
        bit, s = frame((ex, ey), math.atan2(ey - ay, ex - ax)), -1 if far else 1
        casting(cv, [bit(x, y * s) for x, y in ((-1.6, -1.7), (3.4, -1.7), (3.4, 3.4), (2.2, 3.4), (1.8, 2.2), (0.6, 2.2), (0.2, 3.4), (-1.6, 3.0))],
                P.iron, crown=0, side=0, pits=0, shade=0 if far else -1)  # the bit, thick, one notch in its bite
        x = leg[0][0] - 0.5
        casting(cv, ribbon([foot((x, 36)), foot((x, 40))], 4), P.scale, heat=p.heat, crown=0, side=0, pits=0,
                shade=1 if far else 0)
        if not far:
            k = int(p.up >= 0.5)  # which half of the swing
            tips = comb(cv, [[[at(q) for q in tri] for tri in blade[k:k + 2]] for blade in CREST], min(1.0, 2 * p.up - k), P.blue)
            if cv.R == 1:  # in x1 a point ends on two pixels, never on a lone one
                for i, (tip, blade) in enumerate(zip(tips, CREST)):
                    cv.tpx(lerp2(tip, at(lerp2(blade[k][0], blade[k][2], 0.5)), 0.22), P.blue, T[1 + i])
        bead(cv, at((32, 15.4) if far else (8, 12.4)), P.eye, 2, 2, open=p.eye)

    def rivet(self, cv, p, tip=1.0):
        """`tip`: 1 it stands, 0.5 it lies on its flat."""
        c = (RIVET[0], RIVET[1] - p.b)
        roller(cv, c, (6, 6 * tip), P.scale, hub=0, heat=p.heat)
        core(cv, c, (4, 4 * tip), P.acid, pulse=p.glow, crack=p.crack)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        for half, by, reach, (fx, lift) in ((SHORT, p.short, 20, p.feet[0]), (LONG, p.long, 26, p.feet[1])):
            self.iron(cv, p, half, turned(by, reach), lambda q, fx=fx, lift=lift: (q[0] + fx, q[1] - lift))
        self.rivet(cv, p)
        cv.part(line=False)
        for q, tone in GRAINS[p.grains]:
            cv.tpx(q, P.flare, T[tone])
        if p.hit is not None:  # the clash, then its sparks
            burst(cv, (23.5, 7.5), 4.6, P.flare, turn=p.hit) if p.hit >= 0 else sparks(cv, (25, 5.5), -0.2, 0.8, P.flare, n=3, r=8.0, spread=0.7)
        if p.chips is not None:
            trickle(cv, (10, 24), 12, p.chips, P.bare(P.scale), n=3, thread=0, drift=-4)
        return finish(chill(cv) if p.cold else cv)

    def fallen(self, p, short, long, rivet, steam=None):
        """The three pieces, whole: `short`, `long`: (x, angle, wide, flat): an iron turned round x, foreshortened by `wide` and `flat` as it
        lies down, its lowest point on the ground; `rivet`: (x, y, how upright)."""
        img = None
        for half, (cx, ang, wide, flat) in ((SHORT, short), (LONG, long)):
            def at(q, cx=cx, ang=ang, flat=flat, wide=wide, low=0.0):
                x, y = frame((0, 0), ang)(q[0] - RIVET[0], q[1] - RIVET[1])
                return cx + x * wide, y * flat - low
            x = half[0][0][0]
            low = max([at(q)[1] + 2 for q in half[1]] + [at((x + k, 40))[1] for k in (-2, 2)]) - 40
            cv = TCanvas(self.W, self.H)
            self.iron(cv, p, half, lambda q, at=at, low=low: at(q, low=low), lambda q, at=at, low=low: at(q, low=low))
            top = finish(chill(cv))
            img = top if img is None else over(img, top)
        cv = TCanvas(self.W, self.H, offset=(rivet[0] - RIVET[0], rivet[1] - RIVET[1]))
        self.rivet(cv, p, *rivet[2:])
        img = over(img, finish(chill(cv)))
        return img if steam is None else vapour(img, (22, 25), steam, P.steam)

    def clips(self):
        F = lambda **kw: self.draw(TPose(**kw))  # noqa: E731
        dead = dict(glow=-1.0, heat=None, eye=0.0, cold=True)
        D = TPose(**dead)
        ready = dict(b=-1, up=1.0, heat=1.0, short=3, long=-1, eye=0.5)
        clac = dict(short=-5, long=1, nip=1.5, heat=1.0, glow=1.0, eye=0.5)
        return [
            clip("idle", [F(), F(long=-1, short=1), F(glow=0.5), F(long=1, short=-1)], fps=6),
            clip("walk", [F(feet=((0, 0), (2, 0)), long=1, short=1),
                          F(feet=((0, 1), (1, 0)), long=1, short=1, b=1),
                          F(feet=((1, 1), (0, 0))),
                          F(feet=((2, 0), (0, 0)), short=-1, long=-1),
                          F(feet=((1, 0), (0, 1)), short=-1, long=-1, b=1),
                          F(feet=((0, 0), (1, 1)))], fps=10, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(b=-1, up=0.5, heat=0.3, glow=0.25), F(b=-1, up=0.75, heat=0.6, glow=0.5, short=2),
                               F(**ready, glow=0.5), F(**ready, glow=0.75, grains=3), F(**ready, glow=1.0, grains=4, dx=1)],
                 durations=[0.14] * 5),
            clip("attack", [F(**clac, up=1.0, hit=0.0),
                            F(b=-1, short=-2, up=1.0, heat=1.0, glow=0.75, eye=0.5, hit=-1),
                            F(b=-1, short=2, long=-1, up=1.0, heat=1.0, glow=0.75, eye=0.5, grains=1),
                            F(**clac, up=1.0, hit=0.125),
                            F(b=-2, short=3, long=-2, up=0.85, heat=1.0, glow=0.75, eye=0.5, grains=2),
                            F(**clac, up=0.5, hit=0.0)],
                 durations=[0.10, 0.12, 0.13, 0.10, 0.25, 0.05], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, glow=-0.5, eye=0.5, chips=0.35)], fps=12, loop=False),
            clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0), F(**dead),
                           self.fallen(D, (20, -0.25, 1, 0.95), (18, 0.22, 1, 0.95), (20, 21)),
                           self.fallen(D, (20, -0.95, 0.8, 0.7), (15, 0.95, 0.8, 0.7), (32, 33, 0.7)),
                           self.fallen(D, (19, -1.3, 0.76, 0.5), (16, 1.3, 0.76, 0.5), (32, 37.5, 0.45), steam=0.5)], fps=10, loop=False),
        ]


emit(Tenaillon, __name__)
