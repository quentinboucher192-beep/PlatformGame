"""Outremonde, la Forge noyée: Le Fondeur (176x128, box 72x84), the guardian of the region.

A water carrier, huge and thin, bent under a yoke of cast iron that has grown into its shoulders: the shadow is a crooked
balance on an old back. At each end of the yoke a crucible on its chain, the front one high (its chain wound round the wrist), the rear one
low; a long coat of mill scale, a mask of mill scale in a drop, point DOWN, no mouth, a single ridge of glass; a hump, and under the hump the
heart in a cage of slag glass; on the yoke the crest of FOUR blades of blued steel. Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile
« rig »): corps, cœur, tête, joug (rings and crest), manteau, bras, creusets, chaînes; what is an effect has no tag.
"""
from contextlib import contextmanager

from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
HIP, NECK = (88, 100), (88, 30)         # what the bust, then the yoke, turn round
REAR, FRONT = (35.5, 68), (141, 43)     # the mouths of the crucibles at rest
HOOKS = (35, 33), (141, 26)             # where their chains leave the yoke
HEART = (95, 79)
CREST = [([(86, 24), (68, 14), (76, 25)], [(76, 26), (74, 6), (86, 24)]),        # the four blades, lying then erect
         ([(76, 26), (58, 17), (66, 27)], [(66, 27), (60, 8), (76, 26)]),
         ([(98, 23), (80, 10), (88, 24)], [(88, 24), (91, 3), (98, 23)]),
         ([(66, 27), (50, 20), (57, 26)], [(57, 26), (47, 10), (66, 27)])]


def turned(p, c, a, d=(0, 0)):
    s, t = math.sin(a), math.cos(a)
    x, y = p[0] - c[0], p[1] - c[1]
    return c[0] + x * t - y * s + d[0], c[1] + x * s + y * t + d[1]


@contextmanager
def held(cv, c, a, d=(0, 0)):
    """What is drawn inside turns by `a` round `c`, then moves by `d`: pits and edges turn with their piece."""
    old = cv.t_rot, cv.t_c, cv.t_off
    q = cv.T((c[0] + d[0], c[1] + d[1]))
    cv.t_rot, cv.t_c, cv.t_off = old[0] + a, c, (q[0] - c[0], q[1] - c[1])
    yield
    cv.t_rot, cv.t_c, cv.t_off = old


class FPose(Pose):
    DEFAULTS = dict(
        dx=0, b=0, k=0, ux=0, lean=0.0,         # all of it; the bust: breath (up, the crucibles stay), knees bent (down), aside, tilt
        ya=0.0, yl=0,                           # the yoke: its tilt, lifted
        hx=0, hy=0, ha=0.0, eye=1.0,            # the head
        r=(0, 0), ra=0.0, f=(0, 0), fa=0.0,     # the crucibles: moved from where their hooks leave them, tilted more than their chain
        rp=None, fp=None, hooks=None,           # or (x, y, tilt) of their mouths; other hooks than the yoke's
        fill=(0, 0), rfront=False,              # their melt; the rear one before the body
        rh=None, fh=None, coil=True,            # the hands: None on the yoke / on the lip, "pot" on the rear lip, "yoke", else a point; the chain at the wrist
        up=0.0, crest=0.0, glow=0.0, heat=0.0, op=0.0, crack=False, cold=False, lit=False,
        feet=((0, 0), (0, 0)), hem=0,           # (rear, front): moved, lifted; the coat's hem aside
        back=None, fx=None, stack=None,          # drawn behind the front crucible, over everything; the two small crucibles
        halves=None, fallen=False)              # the yoke in two: ((x, y) of the break, tilt) of each half; on its knees


class Fondeur:
    ID = "fondeur"
    REGION = "forge"
    W, H = 176, 128
    BOX = (52, 44, 124, 128)

    # ------------------------------------------------------------ the rig
    def rig(self, p):
        up = lambda q: turned(q, HIP, p.lean, (p.ux, p.k - p.b))  # noqa: E731
        yo = lambda q: up(turned(q, NECK, p.ya, (0, -p.yl)))  # noqa: E731
        hooks = p.hooks or [yo(h) for h in HOOKS]
        pots = []
        for hook, h, c, by, a, there in zip(HOOKS, hooks, (REAR, FRONT), (p.r, p.f), (p.ra, p.fa), (p.rp, p.fp)):
            if there is None:
                x, y = c[0] + round(h[0] - hook[0]) + by[0], c[1] + round(h[1] - hook[1] + p.b) + by[1]
                there = x, y, 0.8 * math.atan2(h[0] - x, max(1.0, y - 7 - h[1])) + a
            pots.append(there)
        return up, yo, hooks, pots

    # ------------------------------------------------------------ the pieces
    def pot(self, cv, hook, c, w, h, fill, heat, seed, front=False, stack=None):
        """A crucible at `c` = (x, y, tilt) of its mouth, its handle, its chain up to `hook` (None: broken)."""
        c, tilt = c[:2], c[2]
        at = frame(c, tilt)
        top = at(0, -7)
        cv.tag = "chaînes"
        if hook and math.hypot(top[0] - hook[0], top[1] - hook[1]) > 3:
            chain(cv, [hook, top], P.iron, w=5)
        cv.tag = "creusets"
        bail(cv, at(1 - w / 2, 0), at(w / 2 - 1, 0), 7, P.iron)
        if stack:
            stack(cv, at)
        mask, _, _ = crucible(cv, c, w, h, P.iron, ang=tilt, spout=2 if front else 0, fill=fill, heat=heat, seed=seed)
        for x, ln in ((-0.27, 0.42), (-0.12, 0.2)) if front else ((0.2, 0.3), (0.32, 0.16)):  # frozen runs of glass from the lip
            q = at(x * w, 2)
            e = at(x * w * 0.92, 2 + ln * h)
            cv.part(line=False)
            cv.tcapsule(q, e, 1.0, 0.8, P.slag, flat=T[2], decal=True, clip=mask)
            cv.tcapsule((q[0] - 0.5, q[1]), (e[0] - 0.5, e[1]), 0.5, 0.5, P.slag, flat=T[1], decal=True, clip=mask)

    def arm(self, cv, sh, hand, l1, l2, bend, shade):
        k = max(1.0, (math.hypot(hand[0] - sh[0], hand[1] - sh[1]) + 0.5) / (l1 + l2))
        elbow = ik2(sh, hand, l1 * k, l2 * k, bend)
        cv.tag = "bras"
        bar(cv, [sh, elbow], [6, 4.5], P.iron, shade=shade, edge=1 if shade > 0 else None)
        bar(cv, [elbow, hand], [4.5, 3.6], P.iron, shade=shade, edge=1 if shade > 0 else None)
        roller(cv, elbow, 3.2, P.iron, hub=0.5)
        return elbow

    def fist(self, cv, q, a=0.0):
        cv.tag = "bras"
        at = frame(q, a)
        casting(cv, [at(-3, -2.5), at(3, -2.5), at(3.5, 1), at(2, 3), at(-2, 3), at(-3.5, 1)], P.iron, pits=0, crown=0, side=0)
        cv.part(line=False)
        for x in (-1, 1.2):
            cv.tcapsule(at(x, -1), at(x, 2), 0.45, 0.45, P.iron, flat=T[3], decal=True)

    def bust(self, cv, p):
        """The hump of cast iron: its vertebrae, its plates, its ribs."""
        cv.tag = "corps"
        for x, y, r in ((64, 63, 3.4), (62.5, 54, 3.8), (63.5, 44.5, 4)):
            casting(cv, [((x, y), r, r, 0)], P.iron, pits=0, crown=0, side=0, shade=1, edge=0)
        body = casting(cv, [(70, 76), (63, 62), (62, 49), (66, 38), (74, 32), (84, 32.5), (97, 39.5), (108, 47), (112, 59), (108, 76)], P.iron, pits=0.6, side=0.28, seed=2)
        cv.part(line=False)
        for y0, y1, y2 in ((47, 61, 62.5), (56, 67.5, 69)):  # the ribs, lit under
            for d, t in ((0, 4), (1.2, 1)):
                cv.tchain([(70 - (y0 - 47) * 0.4, y0 + d), (78, y1 + d), (100, y2 + d)], [0.55] * 3, P.iron, flat=T[t], decal=True, clip=body)
        casting(cv, [(67.5, 39), (74, 32.5), (84, 33), (97, 39.5), (108, 47.5), (110, 54), (103, 56), (91, 49), (78, 44.5)], P.iron, pits=0.7, crown=0.35, side=0.2, seed=6)
        rivets(cv, [(77, 41), (90, 45), (102, 52)], 4, P.iron, r=0.8, tone=0)

    def roots(self, cv, p, neck=True):
        """The neck, then the iron of its back grown up the yoke in three uneven roots: their feet hold to the hump, their tips to the beam."""
        cv.tag = "corps"
        if neck:
            casting(cv, ribbon([(91, 46), (101, 45 + p.hy * 0.3), (109 + p.hx, 46 + p.hy)], [12, 9, 8]), P.iron, pits=0, crown=0, side=0)
        tip = (lambda x, y: (x, y + 4)) if p.halves or p.cold and p.up else lambda x, y: turned((x, y), NECK, p.ya, (0, -p.yl))
        for a, b, (x, y), w in (((90, 42), (97, 45), (99, 29.5), 4), ((79, 40), (88, 42), (87, 28.5), 5), ((67, 43), (77, 41), (70, 29), 6)):
            t, u = tip(x - w / 2, y), tip(x + w / 2, y - 0.5)
            casting(cv, [a, lerp2(a, t, 0.55), t, u, lerp2(b, u, 0.6), b], P.iron, pits=0, crown=0, side=0.3)

    def beam(self, cv, p, half=None):
        cv.tag = "joug"
        pts, w = [(22, 35.5), (40, 26.5), (64, 30.5), (88, 28.5), (112, 26), (138, 22), (153, 31.5)], [7, 9, 9, 9, 8.5, 8, 7]
        if half is None:
            yoke(cv, pts, P.iron, w=w)
        else:  # broken clean between its two rings, the fresh iron bright
            part = slice(3, None) if half else slice(None, 4)
            yoke(cv, pts[part], P.iron, w=w[part], bands=((0.49,), (0.53,))[half])
            cv.part(line=False)
            cv.tcapsule((88, 24.5), (88, 32.5), 1.0, 1.0, P.iron, flat=T[0], decal=True)
        for x, y in ((40, 26.5), (138, 22))[slice(None) if half is None else slice(half, half + 1)]:  # the bolts of the two hooks
            roller(cv, (x, y), 2.5, P.iron, hub=0)

    def crest(self, cv, p, only=(0, 1, 2, 3)):
        cv.tag = "joug"
        lean = math.tan(p.crest)
        blades = [[[(x - (lean * (26 - y) if n == 1 else 0), y) for n, (x, y) in enumerate(t)] for t in b] for b in (CREST[n] for n in only)]
        roof = 3 + max(0, p.yl - p.k + p.b)
        for b in blades:
            f, t = lerp2(b[1][0], b[1][2], 0.5), b[1][1]
            if t[1] < roof:
                b[1][1] = lerp2(f, t, (f[1] - roof) / (f[1] - t[1]))
        comb(cv, blades, p.up, P.blue)

    def mask(self, cv, p, ang=0.0, c=(113, 51)):
        """The drop of mill scale, point down, turned to the right: its rear cheek narrow and dark, its ridge of glass, its slit."""
        cv.tag = "tête"
        at = frame(c, ang)
        cheek, edge = [(1, 13.5), (-4, 8), (-8.4, 1.5), (-9.4, -6), (-5.4, -12)], [(2.5, -14), (3.5, -4), (3, 4), (2, 14)]
        front = edge + [(7, 7), (10.4, 0.5), (11.4, -6), (9, -11)]
        whole = casting(cv, [at(*q) for q in edge[:1] + front[:3:-1] + edge[-1:] + cheek], P.scale, crown=0, side=0, pits=0.5, seed=3, shade=1, edge=1)
        cv.part(line=False)
        face = cv.tpoly([at(*q) for q in front], P.scale, flat=T[1], decal=True, clip=whole)
        for a, b in zip(edge[:-1], edge[1:]):  # the ridge between its two halves
            cv.tcapsule(at(*a), at(*b), 0.5, 0.5, P.scale, flat=T[0], decal=True, clip=whole)
        for a, b in (((2.5, -13.6), (8.8, -10.5)), ((8.8, -10.5), (10.9, -6))):
            cv.tcapsule(at(*a), at(*b), 0.6, 0.6, P.slag, flat=T[0], decal=True, clip=whole)
        cv.tcapsule(at(0.5, -2.8), at(9.6, -2), 1.7, 1.7, P.hole, flat=T[4], decal=True, clip=whole)
        if p.eye > 0.25:
            for x in (4.5, 8):
                q = cv.T(at(x, -2.3))
                cv.ellipse((round(q[0]), math.floor(q[1]) + 0.5), 1.0, 0.56, P.eye, flat=T[1], decal=True, clip=whole)
        if p.lit:  # the melt lights its chin
            cv.part(line=False)
            cv.tpoly([at(*q) for q in ((2, 14.5), (10, 1), (7.2, 3), (2.4, 11), (-3, 6), (-7, 1.5))], P.flare, flat=T[1], decal=True, clip=whole)

    def heart(self, cv, p, c=HEART):
        cv.tag = "cœur"
        ring = cage(cv, c, 12, P.slag, open=p.op, lit=p.glow)
        cv.part(line=False)
        cv.tchain(arc(c, 11.2, -0.35, 1.9), [0.8] * 13, P.slag, flat=T[4], decal=True, clip=ring)
        for a in (-0.45, 0.75, 2.2, 3.1):  # the bent bars of the cage
            cv.tcapsule(polar(c, a, 7), polar(c, a + 0.3, 11.5), 0.7, 0.7, P.slag, flat=T[3], decal=True, clip=ring)
        core(cv, c, 7, P.acid, pulse=p.glow, crack=p.crack, halo=True)
        cv.tag = "corps"  # a rib of iron bites it
        x, y = c
        casting(cv, [(x - 9, y - 12), (x - 3, y - 14.5), (x + 4, y - 14.5), (x + 10, y - 11.5), (x + 7, y - 9), (x + 2, y - 10.8), (x - 2, y - 10.8), (x - 6, y - 9)], P.iron, pits=0, crown=0, side=0)

    def coat(self, cv, p, up):
        a, b = up((69, 71)), up((108, 71))
        cv.tag = "manteau"
        y = (a[1] + b[1]) / 2
        whole = mantle(cv, a, b, (127.4 if p.fallen else 119.5) - y, P.scale, flare=1.5 + 0.012 * p.k, rows=3 if p.fallen else 4, teeth=6, sway=-6 + p.hem, seed=4)
        underglow(cv, whole, p.heat)

    def foot(self, cv, p, c, by, far):
        x, y = c + by[0], 128 - by[1]
        cv.tag = "corps"
        bar(cv, [(c - 1 + by[0] * 0.5 + p.ux + p.hem * 0.5, 114), (x - 1, y - 5)], 6, P.iron, shade=1)
        casting(cv, [(x - 8, y - 5.5), (x + 5, y - 5.5), (x + 10, y - 0.01), (x - 10, y - 0.01)], P.iron, heat=p.heat, pits=0, side=0, shade=1 if far else 0)

    def wound(self, cv, a, b):
        """The slack of the front chain, wound three times round the wrist, one link loose."""
        cv.tag = "chaînes"
        t = math.atan2(b[1] - a[1], b[0] - a[0])
        for n in range(3):
            at = frame(lerp2(a, b, 0.2 + 0.17 * n), t)
            cv.part()
            cv.tcapsule(at(0.8, -3), at(-0.8, 3), 1.2, 1.2, P.iron, flat=T[1])
            cv.part(line=False)
            cv.tcapsule(at(0.8, -3), at(0.2, -1), 0.5, 0.5, P.iron, flat=T[0], decal=True)
        q = lerp2(a, b, 0.54)
        chain(cv, [(q[0] + 2, q[1] + 2), (q[0] + 2, q[1] + 8)], P.iron, w=4)

    # ------------------------------------------------------------ one frame
    def body(self, cv, p):
        up, yo, hooks, (rc, fc) = self.rig(p)
        bust = lambda: held(cv, HIP, p.lean, (p.ux, p.k - p.b))  # noqa: E731
        rear = lambda: self.pot(cv, hooks[0], rc, 26, 28, p.fill[0], p.heat, 3)  # noqa: E731
        if p.fallen:  # the rear half lies behind the crucible
            self.half(cv, p, 0, *p.halves[0])
        if not p.rfront:
            rear()
        if not p.fallen:
            self.foot(cv, p, 72, p.feet[0], True)
            self.foot(cv, p, 105, p.feet[1], False)
        self.coat(cv, p, up)
        with bust():
            self.bust(cv, p)
        hands = {None: yo((49, 34)), "pot": frame(rc[:2], rc[2])(12, 3), "yoke": yo((128, 28))}
        rh, fh = hands.get(p.rh, p.rh), hands["yoke"] if p.fh == "yoke" else p.fh or frame(fc[:2], fc[2])(-11.5, 3)
        far = not p.stack or p.stack[0] != "rear"
        if far:
            self.arm(cv, up((71, 52)), rh, 16, 22, 1, 1)
        if p.halves:
            with bust():
                self.roots(cv, p)
            for n in (1,) if p.fallen else (0, 1):
                self.half(cv, p, n, *p.halves[n])
        else:
            with bust(), held(cv, NECK, p.ya, (0, -p.yl)):
                self.beam(cv, p)
                self.crest(cv, p)
        with bust():
            if not p.halves:
                self.roots(cv, p)
        if not far:  # the rear hand passes before the hump
            self.arm(cv, up((71, 52)), rh, 16, 22, 1, 0)
            p.stack[1](cv, frame(rh))
        self.fist(cv, rh, p.ya if p.rh is None else 0.0)
        elbow = self.arm(cv, up((104, 59)), fh, *((24, 27) if p.fh == "yoke" else (20, 23)), -1, -1)
        with bust():
            cv.tag = "corps"
            c = 113 + p.hx, 51 + p.hy
            cv.part(line=False)  # the shadow of the mask on the shoulder
            cv.tpoly([(c[0] + x, c[1] + y) for x, y in ((-3, -11), (-11, -5), (-10.5, 4), (-6, 11), (0, 16.5), (4, 12))], P.iron, flat=T[4], decal=True)
            self.mask(cv, p, p.ha, c)
            self.heart(cv, p)
        self.hc = up(HEART)
        self.ways = [[up(q) for q in w] for w in ([HEART, (84, 70), (78, 63), (71, 52)], [HEART, (103, 68), (106, 61)])]
        self.ways[0] += [ik2(self.ways[0][-1], rh, 16, 22, 1), rh]
        self.ways[1] += [elbow, fh]
        if p.back:
            cv.tag = None
            p.back(cv)
        self.pot(cv, hooks[1], fc, 24, 21, p.fill[1], p.heat, 5, True, p.stack[1] if far and p.stack else None)
        if p.coil:
            self.wound(cv, fh, elbow)
        self.fist(cv, fh, p.ya if p.fh == "yoke" else 0.3)
        if p.rfront:
            rear()
        cv.tag = None

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        self.body(cv, p)
        if p.fx:
            p.fx(cv)
        return finish(chill(cv) if p.cold else cv, 2)

    # ------------------------------------------------------------ the effects (no part of the body, but the heart's own light)
    def drop(self, cv, q, r=1.6, ang=PI / 2):
        droplet(cv, q, r, P.slag, ang=ang, tail=1.6)

    def tears(self, n, high):
        """Tears of slag thrown UP from the two lips."""
        def fx(cv):
            for x, y in ((31, 50), (161, 33), (42, 45), (163, 24), (36, 38), (158, 17))[:n]:
                self.drop(cv, (x, y - high), 2.2, -PI / 2)
        return fx

    def clash(self, n):
        """The star of the clash `n` (1, 2, 3), each one bigger and turned further; hollow after it (-n)."""
        def fx(cv):
            c, k, turn = (98, 43 + abs(n)), abs(n) - 1, 0.055 * (abs(n) - 1)
            if n < 0:
                burst(cv, c, 11 + 1.5 * k, P.flare, turn=turn, hollow=0.5, tone=1)
            else:
                burst(cv, c, 12.5 + 2 * k, P.flare, turn=turn, tone=1)
                burst(cv, c, 8 + 1.5 * k, P.flare, turn=turn + 1 / 8, hollow=0.01)
                burst(cv, c, 8.5 + 1.5 * k, P.flare, turn=turn, hollow=0.01)
        return fx

    def halo(self, d, tone):
        def fx(cv):
            cv.tag = "cœur"
            for o in (1, 0):  # thicker where it spits
                wheel(cv, (self.hc[0] + o, self.hc[1] + o), d / 2, 2, P.flare, tone=tone)
            cv.tag = None  # what it spits is not the weak point
            for a, r0, ln in ((0.1, 13, 8), (0.55, 14, 13), (1.1, 13, 7)) if d == 22 else ((0.3, 16, 6), (0.8, 16, 9)) if d == 26 else ():
                cv.part(line=False)
                cv.tcapsule(polar(self.hc, a, r0 - 1), polar(self.hc, a, r0 + ln), 1.7, 0.6, P.flare, flat=T[tone])
        return fx

    def threads(self, t):
        """The heart runs to both crucibles, along the ribs and the arms: threads of acid green, 1 pixel."""
        def fx(cv):
            cv.tag = "cœur"
            for way in self.ways:
                ls = [math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(way[:-1], way[1:])]
                left, way = t * sum(ls), list(way)
                cv.part(line=False)
                for a, b, n in zip(way[:-1], way[1:], ls):
                    if left > 0:
                        cv.tcapsule(a, lerp2(a, b, min(1.0, left / n)), 0.5, 0.5, P.acid, flat=T[2], decal=True, clip=np.hypot(cv.px - cv.T(self.hc)[0], cv.py - cv.T(self.hc)[1]) > 9)
                    left -= n
            cv.tag = None
        return fx

    def small_pots(self, where, hot):
        """The two small crucibles of the shot: in the rear hand one on the other, or side by side in the front crucible."""
        def lay(cv, at):
            cv.tag = "creusets"
            for x, y, a in ((0, -11, 0.0), (0, -20, 0.0)) if where == "rear" else ((6, -10, 0.14), (-5, -9, -0.14)):
                crucible(cv, at(x, y), 12, 9, P.iron, ang=a, foot=0.55, fill=1 if hot else 0.5, heat=0.0, pits=0, shade=-1, edge=0)
        return where, lay

    def melt(self, cv, q, r):
        droplet(cv, q, r, P.solid(P.flare), ang=1.2, stretch=1.1, low=P.ember)

    def gush(self, broken):
        """The melt: a jet from the beak, then its drops."""
        def fx(cv):
            if broken:
                for x, y, r in ((153, 58, 2.2), (159, 72, 2.8), (163, 87, 2.4)):
                    self.melt(cv, (x, y), r)
            else:
                pour(cv, (143, 46), (160, 74), 6, 0.1, P.flare)
                self.melt(cv, (162, 80), 2.6)
        return fx

    def flakes(self, t):
        def fx(cv):
            for n, (x, y) in enumerate(((55, 82), (49, 88), (52, 98))):
                cv.part(line=False)
                cv.tpoly([(x - 1.6, y + t * 14), (x, y - 1.6 + t * 14), (x + 1.8, y + t * 14), (x + 0.2 - n * 0.5, y + 1.6 + t * 14)], P.scale, flat=T[1])
        return fx

    def steam(self, t):
        def fx(cv):
            for x, y in ((35, 60), (143, 36)):
                steam_jet(cv, (x, y), -PI / 2, 20, t, P.steam, w=4.5, n=9, seed=x, core=False)
        return fx

    def speed(self, cv):
        cv.part(line=False)
        for x, y, n in ((116, 101.5, 6), (112, 108.5, 7), (117, 115.5, 5)):
            cv.tline((x, y), (x + n, y), P.bare(P.blue), T[0])

    def sweep(self, tone):
        def back(cv):
            cv.part(line=False)
            cv.tchain(bezier((108, 120), (128, 127), (156, 126), (171, 114), 14), [0.6 + 1.3 * math.sin(PI * (0.15 + 0.6 * i / 14)) for i in range(15)],
                      P.flare, flat=T[tone])
        return back

    def plate(self, t):
        """One plate of the coat falls."""
        return lambda cv: scute(cv, (58 - 5 * t, 96 + 28 * t), 8, 6, P.scale, ang=0.3 + 1.2 * t)

    # ------------------------------------------------------------ the clips
    def clips(self):
        S = lambda base, rows: [self.draw(FPose(**{**base, **row})) for row in rows]  # noqa: E731
        F = lambda **kw: self.draw(FPose(**kw))  # noqa: E731
        G, U = (0.25, 0.25, 0.5, 0.5, 0.75, 1.0), (0.2, 0.5, 0.75, 1.0, 1.0, 1.0)
        tele = lambda rows, **kw: S({}, [{**dict(up=U[i], glow=G[i], heat=windup(i, 6), dx=tremble(i, 6, 1)), **kw, **row}  # noqa: E731
                                         for i, row in enumerate(rows)])
        idle = S({}, [
            dict(), dict(b=1, glow=0.5, up=0.06), dict(b=1, glow=0.25, up=0.1, r=(0, -1), f=(0, -1)),
            dict(b=1, r=(-1, 0), f=(1, 0), up=0.1, hem=-1), dict(up=0.06, hem=-1, fx=lambda cv: self.drop(cv, (155, 47))),
            dict(b=-1, hem=-1), dict(r=(1, 0), f=(-1, 0), eye=0.0), dict(r=(0, 1), f=(0, 1), hem=1, up=0.03)])
        near = [(6, 0), (3, 0), (0, 0), (-3, 0), (-6, 0), (-4, 2), (0, 3), (4, 1)]
        walk = S({}, [dict(feet=(near[(i + 4) % 8], near[i]), **row) for i, row in enumerate((
            dict(ya=0.05, ux=1, hem=-2), dict(b=1, r=(-3, 0), f=(-2, 0), hem=-3, ya=0.02), dict(r=(-2, 0), f=(-1, 0), hem=-1, up=0.06),
            dict(), dict(ya=-0.05, ux=1, hem=2), dict(b=1, r=(3, 0), f=(2, 0), hem=3, up=0.1, ya=-0.02), dict(r=(2, 0), f=(1, 0), hem=1), dict()))])
        wound_up = dict(fp=(124, 77, 0.24), fh=(127, 50), ya=-0.245, ux=-2, lean=-0.04)
        t_swing = tele([
            dict(f=(0, 3)), dict(f=(0, 16), fh=(128, 58), ya=-0.05), dict(fp=(133, 77, 0.1), fh=(130, 52), ya=-0.14, ux=-1), wound_up, wound_up, wound_up],
            coil=False, k=2)
        low = dict(coil=False, k=2, feet=((-2, 0), (4, 0)), up=1.0, heat=1.0)
        thrown = dict(ya=0.16, lean=0.06, ux=4, fp=(160, 98, -0.35), fh=(136, 64), hem=-4)
        swing = S(low, [
            dict(thrown, lean=0.05, ux=3, fp=(151, 101, -0.12), fh=(133, 66), glow=1, hem=-2, back=self.speed),
            dict(thrown, glow=1, back=self.sweep(0)), dict(thrown, glow=0.75, back=self.sweep(1)),
            dict(ya=0.1, lean=0.04, ux=3, fp=(152, 90, -0.15), fh=(136, 60), glow=0.5, up=0.85, heat=0.5, hem=-2),
            dict(ya=0.04, ux=1, k=1, fp=(144, 73, 0.05), fh=(139, 56), glow=0.25, up=0.7, heat=0.2, hem=2, feet=((0, 0), (2, 0))),
            dict(up=0.5, k=0, coil=True, glow=0.25, heat=0.0, hem=1, feet=((0, 0), (0, 0)))])
        back = dict(fp=(138, 38, -0.3), lean=-0.03, ux=-2, hx=-1, fill=(0, 0.5))
        t_waves = tele([dict(k=1), dict(f=(0, -4)), dict(fp=(139, 39, -0.26), lean=-0.02, ux=-1, hx=-1), back, dict(back, lit=True), dict(back, lit=True)])
        tip = dict(fp=(133, 37, PI / 4), fill=(0, 1), ux=-2, hx=-7, hy=1, ya=0.03, heat=1.0, lit=True)
        waves = S(dict(heat=0.6), [
            dict(tip, up=1.0, glow=1.0, fx=self.gush(False)), dict(tip, up=0.7, glow=0.5, fp=(135, 38, 0.62), hx=-6, fx=self.gush(True)),
            dict(fp=(139, 41, 0.26), fill=(0, 1), up=0.5, glow=0.25, hx=-2, ux=-1), dict(fp=(140, 40, -0.17), fill=(0, 1), up=0.75, glow=0.75, ux=-1, k=1),
            dict(fp=(138, 38, -0.26), fill=(0, 1), up=1.0, glow=1.0, heat=1.0, ux=-2, lean=-0.02, lit=True), dict(tip, up=1.0, glow=1.0, fx=self.gush(False))])
        wide = dict(r=(-6, -4), ra=0.25, f=(6, 5), fa=-0.1, yl=2)
        t_sparks = tele([
            dict(r=(-3, 0), f=(3, 0)), dict(r=(-6, -1), f=(6, 2), ra=0.1, fa=-0.05, hy=1), dict(wide, r=(-6, -2), f=(6, 4), ra=0.15, fa=-0.08, hy=3),
            dict(wide, hy=6), dict(wide, hy=8), dict(wide, hy=8)], rh="pot")
        hit = lambda n, **kw: dict(rfront=True, coil=False, fh="yoke", rp=(70, 37 + n, -1.35), fp=(119.5, 38.5 + n, 1.35), hx=-2, hy=11, k=n, fx=self.clash(n), **kw)  # noqa: E731
        apart = lambda n, a, **kw: {**dict(rfront=True, coil=False, fh="yoke", rp=(56, 41, -1.0 + a), fp=(138, 38, 0.8 + a), yl=2, b=1, hx=-4, hy=12,  # noqa: E731
                                           glow=0.75, up=0.85, fx=self.clash(-n)), **kw}
        clashes = S(dict(up=1.0, glow=1.0, heat=1.0), [
            hit(1, ya=0.03, hem=-1), apart(1, 0.0, hem=1), hit(2, ya=-0.03, hem=1), apart(2, 0.1, hem=-2), hit(3, ya=0.05, hem=-2),
            apart(3, -0.1, glow=0.25, up=0.5, heat=0.3, hy=6, b=0, hem=2, fx=None)])
        lifted = dict(yl=5, r=(-4, -3), ra=0.3, f=(4, 3), fa=-0.14, crest=0.26)
        t_drip = tele([
            dict(k=3), dict(yl=4, k=1, crest=0.1), dict(lifted, r=(-2, -2), f=(2, 1), ra=0.15, fa=-0.08), dict(lifted, hy=-3), dict(lifted, hy=-6),
            dict(lifted, hy=-6)], coil=False, fh="yoke")
        shaken, up_again = dict(yl=2, k=1, r=(-4, 2), f=(4, 5)), dict(ra=0.12, fa=-0.06)
        drip = S(dict(lifted, hy=-5, up=1.0, glow=0.5, heat=0.7, coil=False, fh="yoke"), [
            dict(shaken, glow=1.0, heat=1.0, fx=self.tears(6, 0)), dict(up_again, fx=self.tears(6, 9)), dict(shaken, fx=self.tears(4, 0)),
            dict(up_again, fx=self.tears(4, 9), up=0.9), dict(yl=3, r=(-3, 1), f=(3, 4), ra=0.2, fa=-0.12, up=0.8, glow=0.25, hy=-3, fx=self.tears(2, 2)),
            dict(yl=0, r=(0, 0), f=(0, 0), ra=0.0, fa=0.0, up=0.5, glow=0.0, heat=0.3, hy=0, crest=0.0, fh=None, coil=True)])
        bare = dict(hy=-5, hx=-1, r=(-4, 0), f=(4, 4), ra=0.08, fa=-0.02, rh="pot")
        t_beam = tele([
            dict(hy=-3, hx=-4), dict(bare, hx=-4, hy=-4), dict(bare, op=2), dict(bare, op=2, ux=-1), dict(bare, op=2, ux=-1, fx=self.threads(0.6)),
            dict(bare, op=2, ux=-1, fx=self.threads(1.0))])
        beam = S(dict(bare, op=2, ux=-3, lean=-0.02, up=1.0, glow=1.0, heat=1.0, hem=-2, feet=((-2, 0), (0, 0))), [
            dict(fx=self.halo(22, 0), r=(-3, 0), f=(5, 4)), dict(fx=self.halo(26, 1), r=(-6, 0), f=(3, 4), hem=-4), dict(fx=self.halo(22, 0), hem=-3),
            dict(fx=self.halo(26, 1), up=0.9, hem=-4), dict(fx=self.halo(14, 1), glow=0.75, up=0.75, ux=-2, op=1),
            dict(op=0, up=0.5, glow=0.25, ux=-1, heat=0.3, rh=None, r=(-1, 0), f=(1, 0), hem=0, hy=-2)])
        stacked = self.small_pots("rear", False)
        laid = dict(stack=self.small_pots("front", True), f=(0, 1))
        t_pots = tele([
            dict(rh=(37, 67), k=2, r=(0, -2)), dict(rh=(55, 66), k=1, stack=stacked), dict(rh=(99, 48), stack=stacked, b=1, hy=3),
            dict(stack=self.small_pots("front", False), f=(0, 2), rh=(62, 48)), laid, laid])
        shout = dict(k=-1, up=1.0, glow=1.0, heat=1.0, hy=-5, hx=1, ha=-0.12, r=(-3, -1), f=(3, 3), fa=0.04, rh="pot")
        roar = S({}, [
            dict(k=4, hy=3, glow=0.25, up=0.2), dict(k=4, hy=4, up=0.4, glow=0.5, heat=0.4, dx=-1, fx=lambda cv: burst(cv, (53, 32), 7, P.flare)),
            shout, dict(shout, dx=-1, fx=self.steam(0.15)), dict(shout, dx=1, fx=self.steam(0.45)),
            dict(shout, glow=0.75, fx=lambda cv: (self.steam(0.75)(cv), self.plate(0.35)(cv))),
            dict(up=0.5, glow=0.5, heat=0.4, hy=-2, fx=self.plate(0.95)), dict()])
        cold = dict(cold=True, glow=-1.0, eye=0.0, heat=None)
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph_balancier", t_swing, durations=[0.14] * 5 + [0.15]),
            clip("balancier", swing, durations=[0.04] * 5 + [0.05], events=[(0, "fire")]),
            clip("telegraph_vagues", t_waves, durations=[0.13] * 5 + [0.15]),
            clip("vagues", waves, durations=[0.10, 0.20, 0.20, 0.15, 0.15, 0.05], events=[(0, "fire")]),
            clip("telegraph_eclats", t_sparks, durations=[0.12] * 5 + [0.15]),
            clip("secousse", clashes, durations=[0.10, 0.20, 0.10, 0.20, 0.10, 0.05], events=[(0, "fire")]),
            clip("telegraph_egouttee", t_drip, durations=[0.14] * 5 + [0.15]),
            clip("egouttee", drip, durations=[0.38] * 5 + [0.35], events=[(0, "fire")]),
            clip("telegraph_trait", t_beam, durations=[0.17] * 5 + [0.15]),
            clip("trait", beam, durations=[0.10] * 6, events=[(0, "fire")]),
            clip("telegraph_creusets", t_pots, durations=[0.17] * 5 + [0.15]),
            clip("roar", roar, fps=5, loop=False, events=[(2, "sfx:boss_roar")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, glow=-0.5, eye=0.5, r=(-1, 0), f=(-1, 0), fx=self.flakes(0.4))], fps=12, loop=False),
            clip("death", [flash(F(eye=0.0)), F(crack=True, eye=0.0, k=1), F(k=3, hy=2, **cold)] + [self.fall(n) for n in range(5)],
                 durations=[0.11] * 7 + [0.13]),
        ]

    # ------------------------------------------------------------ the death: broken clean, everything falls to the ground and stays
    def half(self, cv, p, n, q, a):
        """Half `n` (0 rear, 1 front) of the yoke, its break at `q`, turned by `a`, its blades with it."""
        with held(cv, (88, 28.5), a, (q[0] - 88, q[1] - 28.5)):
            self.beam(cv, p, n)
            self.crest(cv, p, (2,) if n else (0, 1, 3))

    def fall(self, n):
        p = dict(cold=True, glow=-1.0, eye=0.0, heat=None, coil=False)
        if n == 0:  # the yoke splits, the chains still hold
            return self.draw(FPose(**p, k=3, hy=3, halves=(((85, 33), -0.14), ((91, 32), 0.14)), hooks=((34, 43), (143, 35)), rp=(35, 78, 0.0), fp=(142, 52, 0.0), rh=(47, 44)))
        if n == 1:  # the chains let go: the crucibles stand on the ground
            return self.draw(FPose(**p, k=8, hy=6, hx=-1, hem=2, halves=(((82, 40), -0.36), ((94, 39), 0.38)), hooks=(None, None), rp=(36, 99, 0.0), fp=(145, 106, 0.0),
                                   rh=(56, 90), fh=(124, 94)))
        if n == 2:  # on its knees, its coat spread
            return self.draw(FPose(**p, k=26, hy=8, hx=-1, ha=0.15, fallen=True, halves=(((78, 72), -0.62), ((99, 68), 0.62)), hooks=(None, None), rp=(36, 99, 0.0),
                                   fp=(147, 106, 0.0), rh=(55, 123), fh=(124, 123)))
        q = FPose(**p, up=1.0)
        last = n == 4
        cv = TCanvas(self.W, self.H)
        with held(cv, HIP, -0.3 if last else -0.12, (-7, 41) if last else (-5, 34)):
            self.bust(cv, q)
            self.roots(cv, q, False)
        self.half(cv, FPose(up=0.2), 0, (88, 120) if last else (90, 109), 0.0 if last else -0.08)
        cv.tag = "manteau"
        mantle(cv, (66, 106) if last else (68, 103), (110, 107) if last else (110, 103), 21 if last else 24.5, P.far(P.scale), flare=1.4, rows=2, teeth=7, seed=4)
        self.pot(cv, None, (36, 99, 0.0), 26, 28, 0, None, 3)
        self.pot(cv, None, (147, 106, 0.0), 24, 21, 0, None, 5, True)
        self.half(cv, q, 1, (80, 86) if last else (84, 75), 0.22 if last else 0.32)
        self.heart(cv, q, (104, 115) if last else (102, 108))
        c, a = ((78, 113.5), 0.8) if last else ((77, 104), 0.55)
        cv.tag = "tête"
        cv.part()
        cv.tellipse(frame(c, a)(1, -1), 11.4, 14.2, P.hole, ang=a, flat=T[4])  # its shadow parts it from the coat
        self.mask(cv, q, a, c)
        cv.tag = "corps"
        for x, y, a in ((83, 128, 0.0), (120, 128, 0.0), (125, 123.5, 0.1)):  # ingots, then plates of the coat
            at = frame((x, y - (0 if last else 5)), a)
            casting(cv, [at(-3, -4.5), at(3, -4.5), at(4.5, -0.01), at(-4.5, -0.01)], P.iron, pits=0, side=0)
        cv.tag = "manteau"
        for x, a in ((54, 0.1), (114, -0.1)):
            scute(cv, (x, 126 if last else 120), 7, 4, P.scale, ang=a)
        cv.tag = None
        img = finish(chill(cv), 2)
        return vapour(img, (66, 78) if last else (70, 68), 0.6 if last else 0.1, P.steam, h=13, w=4)


emit(Fondeur, __name__)
