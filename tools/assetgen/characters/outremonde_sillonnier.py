"""Outremonde, les Sables creux: the Sillonnier (48x48, box 26x34), a ploughshare on four stilts under three slabs of sandstone."""
from outremonde_common import *  # noqa: F401,F403
from raster import add, rot, sub

P = PAL["sables"]
# the four stilts, body coordinates: hip, hoof (on the ground), lengths of the thigh and the shin, side of the knee
LEGS = dict(far_back=((20.5, 25), (18, 47.4), 10.5, 12.6, -1), far_fore=((36, 23), (43.5, 47.4), 11.0, 14.5, 1),
            back=((14, 25), (11.5, 47.4), 10.8, 12.4, -1), fore=((27.5, 25), (24.5, 47.4), 10.8, 12.4, -1))
LOW = [(8.5, 20), (35, 20), (37.5, 22.5), (35.5, 25), (12, 25)]  # the three slabs, bevelled like broken shale, each one jutting past the next
MID = [(15, 15), (37, 15), (40.5, 17.5), (37.5, 20), (12.5, 20)]
TOP = [(13, 11), (28, 11), (31.5, 13), (29.5, 15), (15.5, 15)]
# the grain of the two big slabs at rest: (x0, x1, y, tone), a row each: thin beds that break off, the seams between tones out of line
GRAIN = {3: [(15, 19, 21.5, 1), (24, 31, 21.5, 2), (19, 23, 22.5, 1), (13, 16, 23.5, 3), (28, 30, 22.5, 4)],
         5: [(18, 25, 17.5, 0), (28, 32, 17.5, 1), (15, 17, 18.5, 3), (24, 28, 18.5, 1), (33, 35, 16.5, 3)]}
SHARE = [(-3.5, 0.5), (3, -1.5), (7.5, 7.2), (-3.5, 7.2)]  # the ploughshare around the middle of its neck


class SPose(Pose):
    # dx, dy: everything; bx, by, tilt: the body around its hind hips, never the hooves; legs: {name: (hoof, knee or None)};
    # neck, look: the share's joint and its angle; up: the crest; run: the sand; front: the near fore stilt over the slabs;
    # slabs: (dx, dy, angle) of each one; ripple: (x, height) of a wave of sand; blow: (up or falling, material, height); wake: the furrow behind;
    # husk: the dead heart, "hung" in what is left of its glass or "split" on the ground
    DEFAULTS = dict(dx=0, dy=0, bx=0.0, by=0.0, tilt=0.0, legs={}, neck=(32.5, 39.0), look=0.0, up=0.0, glow=0.0, run=None, front=False,
                    slabs=((0, 0, 0), (0, 0, 0), (0, 0, 0)), glass=0.0, crack=False, eye=1.0, ripple=None, blow=None, wake=None, dig=False, powder=None, husk=None)


def shaft(cv, a, b, m, lit=1, w=2.0):
    """A thin rod of chitin, exactly `w` pixels thick across at any slope, its left or upper half lit (the kit's `stilt` hatches at this size)."""
    steep = abs(b[1] - a[1]) >= abs(b[0] - a[0])

    def band(o0, o1, **kw):
        cv.tpoly([(q[0] + o, q[1]) if steep else (q[0], q[1] + o) for q, o in ((a, o0), (a, o1), (b, o1), (b, o0))], m, **kw)
    band(-w / 2, w / 2, flat=T[2])
    band(-w / 2, 0, flat=T[lit], decal=True)


def limb(cv, hip, knee, hoof, m):
    cv.part()
    shaft(cv, knee, hoof, m, lit=0)  # a clear edge all along: dark chitin on a dark cave
    shaft(cv, hip, knee, m, lit=0)
    cv.tdisc(knee, 1.3, m, flat=T[1])


def share(cv, c, ang, eye=1.0):
    """The head: a ploughshare in lying beds, its cutting edge ground bright, an amber eye."""
    at = frame(c, ang)
    cv.part()
    mask = cv.tpoly([at(*q) for q in SHARE], P.sandstone, flat=T[2])
    cv.tpoly([at(-3.5, 0.5), at(3, -1.5), at(3.4, 1.2), at(-3.5, 1.7)], P.sandstone, flat=T[0], decal=True, clip=mask)  # the lit top
    cv.tpoly([at(-3.5, 1.7), at(0.5, 1.4), at(-0.5, 4.2), at(-3.5, 4.2)], P.sandstone, flat=T[1], decal=True, clip=mask)
    cv.tpoly([at(-4, 4.2), at(7, 4.2), at(7, 5.2), at(-4, 5.2)], P.sandstone, flat=T[3], decal=True, clip=mask)  # a bed
    cv.tpoly([at(1.9, -2), at(3, -2), at(7.5, 7.5), at(6.3, 7.5)], P.sandstone, flat=T[0], decal=True, clip=mask)  # the edge, ground bright
    q = at(0.6, 2.9)
    cv.tpoly([at(-2.1, 0.9), at(1.8, 1.7), at(1.8, 2.5), at(-1.0, 2.5), at(-1.0, 3.4), at(-2.1, 3.0)], P.hole, flat=T[4], decal=True, clip=mask)  # a frown
    bead(cv, q, P.eye, 2, 1, open=eye)
    return mask


def gush(cv, up, m, h):
    """The sand the share throws up before it, in the 6 pixels left to it (the kit's `spray` closes into a block there): three pointed
    tongues with air between them, then the drops that fall back."""
    cv.part(line=False)
    for k, (x0, x1, f, w) in enumerate(((40.6, 39.4, 0.7, 1.3), (44.4, 45.4, 0.6, 1.1), (42.6, 42.8, 1.0, 1.6))):
        if up:
            cv.tpoly([(x0 - w, 48), (x1 - 0.5, 48 - f * h), (x1 + 0.5, 48 - f * h), (x0 + w, 48)], m, flat=T[(1, 1, 0)[k]])
            cv.tdisc((math.floor(x1) + (-0.5, 0.5, 1.5)[k], math.floor(48 - f * h) - 1.5), 0.56, m, flat=T[1])
        else:
            for y, rad in ((48 - 0.85 * f * h, 0.9), (48 - 0.45 * f * h, 0.56)):
                cv.tdisc((math.floor(x1 + (0.0 if rad > 0.6 else 1.0)) + (0.0 if rad > 0.6 else 0.5), math.floor(y) + (0.0 if rad > 0.6 else 0.5)), rad, m, flat=T[(1, 2, 1)[k]])


def slab(cv, pts, dx, dy, ang, seed, bias, B=lambda q: q, tilt=0.0):
    """One of the three slabs of the back, moved and turned on its own."""
    mid = (sum(q[0] for q in pts) / 5, sum(q[1] for q in pts) / 5)
    at = [B(add(add(mid, rot(sub(q, mid), ang)), (dx, dy))) for q in pts]
    turn = lambda q: B(add(add(mid, rot(sub(q, mid), ang)), (dx, dy)))  # noqa: E731
    if abs(tilt + ang) > 0.1:  # leaning, thin beds break into dashes: a lit edge, a face, a foot in the shade, one line between two slabs
        cv.tpoly([add(q, (0.0, 1.2)) for q in at], P.sandstone, flat=T[4], decal=True)
        cv.part(line=False)
        mask = cv.tpoly(at, P.sandstone, flat=T[2 + bias])
        y0, y1, x0, x1 = pts[0][1], pts[4][1], min(q[0] for q in pts), max(q[0] for q in pts)
        lane = lambda a, b, c, d, tone: cv.tpoly([turn(q) for q in ((a, c), (b, c), (b, d), (a, d))], P.sandstone, flat=T[tone], decal=True, clip=mask)  # noqa: E731
        lane(x0 - 1, x0 + 0.4 * (x1 - x0), y0 - 1, y1 + 1, 1 + bias)
        lane(x0 - 1, x1 + 1, y1 - 1.7, y1 + 1, 3)
        lane(x0 - 1, x0 + 0.62 * (x1 - x0), y0 - 1, y0 + 1.2, bias)
    else:
        # its own shadow first, on what lies under it
        cv.tpoly([add(q, (0.0, 1.0)) for q in at], P.sandstone, flat=T[4], decal=True)
        mask = strata(cv, at, P.sandstone, band=3.0, seed=seed, step=0.4, notch=1.0, ang=tilt + ang, bias=bias)
    if abs(tilt + ang) < 0.04:
        for x0, x1, y, tone in GRAIN.get(seed, ()):
            cv.tpoly([turn(q) for q in ((x0, y - 0.5), (x1, y - 0.5), (x1, y + 0.5), (x0, y + 0.5))], P.sandstone, flat=T[tone], decal=True, clip=mask)
    if seed in GRAIN:  # the broken face of the slab, in the shade
        (x1, y1), (x2, y2), (x3, y3) = pts[1:4]
        cv.tpoly([turn(q) for q in ((x2 - 2, y2), (x2 + 1, y2), (x3 + 1, y3), (x3 - 2, y3))], P.sandstone, flat=T[4], decal=True, clip=mask)
    return mask


def core(cv, c, glow, crack):
    """The heart: the kit's, and from 0.75 a ring of its own light around it, a face turned to the lamp: never a flat white disc."""
    if glow < 0.75:
        fulgurite(cv, c, 4.0, P.fulgur, pulse=glow, crack=crack, halo=False)
        return
    q = cv.T(c)
    q = math.floor(q[0] + 0.5) - 0.5, math.floor(q[1] + 0.5) - 0.5  # where `fulgurite` sets a charged heart
    cv.part(line=False)
    cv.disc(q, 5.5, P.fulgur, flat=T[2])
    cv.disc(q, 4.5, P.fulgur, flat=T[1])
    if glow >= 1.0:
        cv.disc((q[0] - 0.5, q[1] - 0.5), 4.0, P.fulgur, flat=T[0])
    else:
        cv.disc((q[0] - 1.5, q[1] - 1.5), 1.5, P.fulgur, flat=T[0])


def cinder(cv, c, split=False):
    """The heart gone out: dark glass in a dark rim, cracked right through; `split`: in two on the ground."""
    fissure = [(-0.6, -3.4), (0.9, -1.2), (-0.8, 0.8), (0.7, 3.4)]
    if not split:
        cv.part()
        cv.tdisc(c, 5.0, P.hole, flat=T[4])
        body = cv.tdisc(c, 4.0, P.fulgur, flat=T[4], decal=True)
        cv.tcapsule(add(c, (-2.0, 0.2)), add(c, (-0.9, -1.8)), 0.5, 0.5, P.glass, flat=T[3], decal=True, clip=body)
        for a, b in zip(fissure, fissure[1:]):
            cv.tline(add(c, a), add(c, b), P.fulgur, inten=T[3], decal=True) if cv.R == 1 else cv.tcapsule(add(c, a), add(c, b), 0.4, 0.4, P.fulgur, flat=T[3], decal=True)
        return
    for at, ang in ((c, -0.15), (add(c, (5.2, 0.4)), 0.5)):  # two halves, the break turned up
        g = frame(at, ang)
        cv.part()
        half = cv.tpoly([g(-3.2, -2.2), g(-1.2, -1.4), g(0.4, -2.6), g(2.8, -1.8), g(2.4, 0.4), g(0.8, 1.6), g(-1.2, 1.6), g(-2.8, 0.2)], P.solid(P.fulgur), flat=T[4])
        cv.tpoly([g(-3.2, -2.2), g(-1.2, -1.4), g(0.4, -2.6), g(2.8, -1.8), g(2.8, -0.8), g(0.4, -1.6), g(-1.2, -0.4), g(-3.2, -1.2)], P.solid(P.fulgur), flat=T[3], decal=True, clip=half)


class Sillonnier:
    ID = "sillonnier"
    REGION = "sables"
    W, H = 48, 48
    BOX = (11, 14, 37, 48)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
        c, s = math.cos(p.tilt), math.sin(p.tilt)

        def B(q):
            x, y = q[0] - 14, q[1] - 25
            return 14 + p.bx + x * c - y * s, 25 + p.by + x * s + y * c

        def stand(name):
            hip, hoof, l1, l2, side = LEGS[name]
            hip = B(hip)
            hoof, knee = p.legs.get(name, (hoof, None))
            knee = knee or ik2(hip, hoof, l1, l2, side)
            far = name.startswith("far")
            limb(cv, hip, knee, hoof, P.far(P.chitin) if far else P.chitin)
            return knee

        def blade(knee, far=False, stand=-PI / 2 - 0.12):
            rose(cv, [(knee[0] + 0.3, knee[1] + 0.3)], p.up, 10.0, P.far(P.salt) if far else P.salt, w=3.6, lie=-PI + 0.68, stand=stand, flat=0.8, root=0.7)

        if p.wake is not None:  # the furrow the share leaves behind it
            pool(cv, (26 - 0.5 * p.wake, 48), 9, 2.0, P.bare(P.far(P.far(P.sandstone))), ripples=0, taper=0.4)
        stand("far_back")
        blade(stand("far_fore"), far=True)
        for x, m in ((-1.0, P.far(P.chitin)), (1.6, P.chitin)):  # the two arms of the share
            cv.part()
            a, b = B((32.5 + x, 22)), add(p.neck, rot((x, 0.6), p.look))
            shaft(cv, a, b, m)
        if p.blow is not None:  # behind the share: it must be seen to plough
            gush(cv, *p.blow)
        if p.dig:  # a dark line all around it, over the sand
            cv.part(line=False)
            for d in ((-1, 0), (1, 0), (0, -1)):
                cv.tpoly([add(p.neck, add(rot(q, p.look), d)) for q in SHARE], P.sandstone, flat=T[4])
        share(cv, p.neck, p.look, p.eye)
        knee = stand("back")
        fore = None if p.front else stand("fore")
        blade(knee)
        heart_at = B((24, 28 + (p.glow >= 0.75)))
        if p.glass is not None:
            fat = 2.4 * (p.glow >= 0.75)  # the charge swells the belly: glass all around the heart
            bulb(cv, [B(q) for q in ((15.5, 22), (33, 22), (31.5 + fat / 3, 29 + fat / 2), (26, 33.6 + fat), (22.5, 33.6 + fat), (17.5 - fat / 3, 29.5 + fat / 2))],
                 P.glass, light=P.fulgur, k=p.glass, crack=p.crack)
        if p.husk == "hung":  # the top of the bulb, broken along a jagged edge
            cv.part()
            jag = [B(q) for q in ((15.5, 22), (33, 22), (31.8, 28), (30, 26.5), (28.5, 30), (26, 27.5), (23.5, 30.5), (21, 27.5), (19, 30.5), (17.6, 29))]
            cup = cv.tpoly(jag, P.glass, flat=T[4])
            cv.tpoly([B(q) for q in ((16, 22), (18.6, 22), (20, 30), (17.6, 30))], P.glass, flat=T[3], decal=True, clip=cup)
            cv.tpoly([B(q) for q in ((29, 24), (33, 24), (32, 28.5), (29.6, 28.5))], P.glass, flat=T[3], decal=True, clip=cup)
        if p.husk == "split":
            cinder(cv, (27.0, 46.0), split=True)
        if fore:  # over the glass, under the heart
            blade(fore, stand=-2.25)
        for pts, (dx, dy, ang), seed, bias in zip((LOW, MID, TOP), p.slabs, (3, 5, 2), (1, 0, 0)):
            slab(cv, pts, dx, dy, ang, seed, bias, B, p.tilt)
        if p.front:
            blade(stand("fore"))
        if p.husk is None:
            core(cv, heart_at, p.glow, p.crack)
        elif p.husk == "hung":
            cinder(cv, heart_at)
        if p.powder is not None:  # the glass, fallen to powder
            for k, (x, y) in enumerate(((16, 25), (20, 31), (23, 34), (27, 33), (31, 28), (29, 24))):
                cv.part(line=False)
                at = B((x, y + p.powder * (3 + k % 3)))
                cv.disc(cv.T((math.floor(at[0]) + 0.5, math.floor(at[1]) + 0.5)), 0.56, P.bare(P.glass), flat=T[k % 2])
        if p.run is not None:
            a = B((9.5, 23.5))
            trickle(cv, a, 9, p.run, P.dust, n=2, thread=0.15)
        if p.dig:  # the sand heaped where the share bites
            dune(cv, (32, 48), 18, 1.5, P.far(P.sandstone), lean=0.4, seed=2)
        if p.ripple is not None:
            dune(cv, (p.ripple[0], 48), 6.6, p.ripple[1], P.sandstone, lean=0.4, seed=3, soft=1)
        return finish(cv)

    def walk(self, i):
        legs = {}
        for name, land in (("fore", 0), ("far_back", 2), ("back", 4), ("far_fore", 6)):
            k, (x, y) = (i - land) % 8, LEGS[name][1]
            x, reach = dict(fore=(x - 1.5, 6.0), far_fore=(x - 2.5, 3.8)).get(name, (x + 1.5, 6.0))  # neither into the share nor out of the frame
            if k < 5:  # planted, it goes back as the ground does: 12 pixels in 5 frames
                hoof = x + reach * (1 - 0.4 * k), y
            else:
                hoof = x + reach * (-0.6, 0.2, 0.9)[k - 5], y - (3.5, 5.0, 2.5)[k - 5]
            hip, _, l1, l2, side = LEGS[name]
            knee = ik2(hip, hoof, l1, l2, side)
            legs[name] = (hoof, (min(max(knee[0], 9.6), 43.5), knee[1]))  # the blade of a leg stretched behind stays in the frame
        up, roll = i % 4 == 1, (0.0, 0.03, 0.03, 0.0, 0.0, -0.03, -0.03, 0.0)
        late = (0, 0, 1, 1, 0, 0, -1, -1)[i]  # the top slab follows, a frame late
        return SPose(by=-1.0 * up, tilt=roll[i], legs=legs, run=i / 8, wake=i % 4, glow=0.25 * up, neck=(32.5 + (i % 4 in (1, 2)), 39.0),
                     slabs=((0, 0, 0), (0, 0, 0), (late, 0, 0)))

    def clips(self):
        F = lambda **kw: self.draw(SPose(**kw))  # noqa: E731
        idle = [dict(), dict(by=-1.0), dict(neck=(33.5, 39)), dict(glow=0.25), dict(neck=(31.5, 39)), dict(eye=0.0)]
        rear = {k: (LEGS[k][1], None) for k in ("back", "far_back")}
        hook = dict(rear, fore=((37.5, 23), (32.5, 14.0)), far_fore=((44, 20.5), (40, 11.5)))
        high = dict(by=3.0, tilt=-0.44, legs=hook, front=True, neck=(32.5, 32.0), look=-0.35)
        tele = [dict(by=3.0, tilt=0.03, up=0.2, glow=0.25, neck=(32.5, 37.0), run=0.2),
                dict(by=3.0, tilt=-0.26, up=0.5, glow=0.4, front=True, neck=(32.5, 34.5), look=-0.2, run=0.4,
                     legs=dict(rear, fore=((37.5, 32.5), (34.5, 22.5)), far_fore=((44, 33), (42, 20)))),
                dict(high, up=0.75, glow=0.5, run=0.6),
                dict(high, up=1.0, glow=0.75, glass=0.5, run=0.8),
                dict(high, up=1.0, glow=1.0, glass=1.0, run=0.9, dx=-1)]
        down = dict(by=2.0, tilt=0.17, dig=True, legs=dict(far_fore=((38, 47.4), (42.5, 35.5)), fore=((24.5, 47.4), (20.5, 36.5))))
        blow = [dict(down, up=1.0, glow=1.0, glass=0.5, neck=(32, 42.5), tilt=0.21, blow=(True, P.flare, 14), run=0.0),
                dict(down, up=1.0, glow=0.75, glass=0.5, bx=1, neck=(32.5, 42.5), tilt=0.17, blow=(True, P.dust, 14), run=0.2),
                dict(down, up=1.0, glow=0.75, glass=0.5, bx=-1, by=2.5, neck=(31.5, 42.5), tilt=0.21, blow=(False, P.dust, 14), ripple=(42.4, 3.4), run=0.4),
                dict(down, up=1.0, glow=0.5, bx=1, neck=(32.5, 42.5), tilt=0.17, blow=(True, P.dust, 9), run=0.6),
                dict(down, up=0.5, glow=0.5, bx=-1, by=2.5, neck=(31.5, 42.5), tilt=0.21, blow=(False, P.dust, 9), ripple=(42.4, 3.4), run=0.8),
                dict(tilt=-0.08, neck=(33.5, 34.5), look=-0.35, blow=(False, P.dust, 7), run=0.9)]
        out = dict(glow=-1.0, eye=0.0, glass=None, husk="hung")
        dry = lambda img, k: flash(img, k, P.salt.ramp[2])  # noqa: E731
        splay = dict(back=((14, 47.4), (9, 39)), fore=((22, 47.4), (18, 40)), far_back=((19, 47.4), (14, 40)), far_fore=((43, 47.4), (42.5, 39)))
        death = [flash(F(eye=0.0)), F(crack=True, eye=0.0), dry(F(powder=0, run=0.2, **out), 0.2),
                 dry(F(by=8.0, powder=1.5, run=0.5, legs=splay, neck=(34, 41), **out), 0.25),
                 dry(F(by=14.0, legs=splay, neck=(37, 42), slabs=((-2, 0, 0), (3, 0, 0.05), (-4, 1, -0.05)), **dict(out, husk="split")), 0.3)]
        return [
            clip("idle", [F(**dict(dict(run=i / 6), **kw)) for i, kw in enumerate(idle)], fps=6),
            clip("walk", [self.draw(self.walk(i)) for i in range(8)], fps=9, events=[(i, "footstep") for i in (0, 2, 4, 6)]),
            clip("telegraph", [F(**kw) for kw in tele], durations=[0.13, 0.14, 0.14, 0.14, 0.15]),
            clip("attack", [F(**kw) for kw in blow], durations=[0.14, 0.17, 0.17, 0.17, 0.18, 0.18], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, glow=-0.5, eye=0.0, run=0.3)], fps=12, loop=False),
            clip("death", death + [self.rubble(k) for k in range(3)], fps=10, loop=False),
        ]

    def rubble(self, k):
        """The last frames: the slabs flat on the ground, the dune over them, the dune run out and the blade planted in it."""
        cv = TCanvas(self.W, self.H)
        if k == 0:  # the stilts fallen under them, a blade still at a knee
            for a, b in (((3.5, 41), (13, 45)), ((20, 41.5), (31, 44.5)), ((33, 41), (45, 46.5))):
                cv.part()
                shaft(cv, a, b, P.chitin, lit=0)
            shard(cv, (12, 43), -PI + 0.5, 8.0, 3.4, P.salt)
        if k < 2:
            down = ((-4, 23.5, 0.09), (4, 21.7, 0.04), (-5, 22.7, 0.08)) if k == 0 else ((-3, 24.5, 0.09), (2, 24, 0.2))
            for pts, (dx, dy, ang), seed, bias in zip((LOW, MID, TOP), down, (3, 5, 2), (1, 0, 0)):
                slab(cv, pts, dx, dy, ang, seed, bias)
        if k == 0:
            share(cv, (40, 43), 0.5, 0.0)
        shard(cv, ((21, 43), (22, 45.5), (22, 45.5))[k], -PI / 2 + (-0.5, 0.15, 0.3)[k], 9.5, 3.4, P.salt)  # the near fore knee's
        dune(cv, (24, 48), (24, 34, 30)[k], (3, 6, 3)[k], P.sandstone)
        for j, (x, y) in enumerate(((9, 41), (17, 36), (22, 33), (33, 38), (38, 41), (15, 43))):  # the last grains
            if y + 4 * k < 46 - 2 * k and k < 2:
                cv.part(line=False)
                cv.tdisc((x + 0.5, y + 4 * k + 0.5), 0.56, P.dust if j % 3 else P.brine, flat=T[1])
        img = flash(finish(cv), (0.3, 0.3, 0.35)[k], P.salt.ramp[2])
        return fade(img, 0.4) if k == 2 else img


emit(Sillonnier, __name__)
