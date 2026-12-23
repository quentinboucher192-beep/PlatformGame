"""Outremonde, les Sables creux: the Bechon (28x24, box 16x21), a small living trowel that dives and swats its shovelful."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["sables"]
REST = -0.38  # the shovel's angle at rest: its cutting edge raised to the front


class BPose(Pose):
    # bx, by: the body over its paws; lean, bow: its shoulders, pixels to the front and down; head: the shovel's angle from
    # its rest; hx, hy: its heel; near, far: the paws (dx, dy); up: the crest; run: the sand that falls (0..1); grain: one
    # that rolls on the shovel; blow: the sheaf of sand (its age, its height); kick: the sand behind it; glint: the flash of the edge; heart: False: none; swell: the heart one pixel bigger, in its rim
    DEFAULTS = dict(dx=0, dy=0, tilt=0.0, bx=0, by=0, lean=0, bow=0, head=0.0, hx=0, hy=0, near=(0, 0), far=(0, 0), up=0.0,
                    glow=0.0, eye=1.0, run=None, grain=None, blow=None, kick=None, glint=False, crack=False, heart=True, swell=False)


def paw(cv, x, y, m, w, wrist, arm, cuts=(0.34, 0.66), tone=4):
    """A digging paw: a fan of gypsum `w` wide on the row `y`, notched on its last two rows between the fingers, at the end of a short arm."""
    k = (x + 0.36 * w, y - 4.0)
    cv.part()
    cv.tcapsule(wrist, k, 1.7, 1.3, arm)
    cv.part()
    fan = cv.tpoly([(k[0] - 1.5, k[1] - 0.6), (k[0] + 1.8, k[1] - 0.6), (x + w - 0.8, y - 2.2), (x + w, y), (x, y), (x, y - 1.6)], m, flat=T[1])
    cv.tpoly([(x, y - 1), (x + w, y - 1), (x + w, y), (x, y)], m, flat=T[2], decal=True, clip=fan)
    for u in cuts:
        q = math.floor(x + u * w) + 0.5
        cv.tline((q, y - 1.5), (q, y - 0.5), m, T[tone], decal=True)


def trowel(cv, heel, a, m):
    """The head: a wedge of sandstone, narrow at the nape, two sharp corners at its cutting edge; its beds run along it and turn
    with it (kit: the beds of `shovel` fall between pixels once it is tilted). Returns its frame of reference."""
    at = frame(heel, a)
    cv.part()
    mask = cv.tpoly([at(-0.5, -2.2), at(3.5, -4.4), at(9.2, -5.6), at(11.6, -1.0), at(9.4, 5.0), at(4.0, 3.8), at(-0.5, 2.4)], m, flat=T[2])
    for v0, v1, tone in ((-9, -2.9, 1), (1.4, 9, 3)):
        cv.tpoly([at(-3, v0), at(13, v0), at(13, v1), at(-3, v1)], m, flat=T[tone], decal=True, clip=mask)
    for (u0, u1), v in (((4.8, 9.4), -1.9), ((1.5, 8.6), 1.9)):
        cv.tline(at(u0, v), at(u1, v), m, T[3 if v < 0 else 4], decal=True)
    cv.tpoly([at(9.0, -5.8), at(12.2, -1.0), at(9.2, 5.2), at(8.2, 5.2), at(10.4, -1.0), at(8.0, -5.8)], m, flat=T[0], decal=True, clip=mask)
    return at


def sheaf(cv, c, h, t, m, wide):
    """The shovelful thrown up at the corner of the trowel, `h` high: four thin tongues (kit: those of `spray` melt into one block
    at 9 pixels), `wide` times their spread, which leave the ground as `t` goes 0 .. 1, a grain over each."""
    cv.part(line=False)
    for dx, f in ((2.4, 0.45), (-1.7, 0.7), (1.3, 0.75), (-0.3, 1.0)):
        def at(u):  # straight up, then out
            return c[0] + dx * wide * (0.35 + 0.65 * u ** 2), c[1] - h * f * u
        cv.tchain([at(0.85 * t), at(0.5 + 0.45 * t), at(1.0)], [1.1 - 0.7 * t, 0.8 - 0.2 * t, 0.3 + 0.3 * t], m, flat=T[0 if dx < 0 else 2])
        cv.tdisc((at(1.0)[0], at(1.0)[1] - (1 + f) * (1.2 - t)), 0.56, m, flat=T[1 + (t > 0.5)])


def fall(cv, cx, half):
    """The sand thrown up by a dive as it comes down, on both sides of a mound `half` wide: a tongue at its foot, three grains at uneven heights."""
    cv.part(line=False)
    for side in (-1, 1):
        cv.tchain([(cx + side * (half - 1), 23.5), (cx + side * (half + 1), 22.0)], [0.9, 0.4], P.dust, flat=T[1])
        for dx, y, tone in ((1.5, 20.5, 0), (2.5, 17.5, 1), (4.5, 19.5, 2)):
            cv.tdisc((cx + side * (half + dx), y - (side > 0)), 0.56, P.dust, flat=T[tone])


class Bechon:
    ID = "bechon"
    REGION = "sables"
    W, H = 28, 24
    BOX = (6, 3, 22, 24)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=(12, 20), offset=(p.dx, p.dy))
        x, y = p.bx, p.by
        s, t = x + p.lean, y + p.bow
        paw(cv, 4 + p.far[0], 24 + p.far[1], P.far(P.salt), 7, (9 + x, 18 + y), P.far(P.chitin), (0.5,), 3)
        rose(cv, [(8.5 + x - p.up, 12.6 + y - 1.5 * p.up, 0.84), (11 + s - 0.6 * p.up, 9.2 + t)], p.up, 9.0, P.salt, w=3.6, flat=0.95, lie=-PI + 0.36, stand=[-2.2, -1.7])
        strata(cv, [((10.5 + x, 16 + y), 5.0, 5.2, 0.0), ((11.5 + s, 11.0 + t), 4.6, 4.6, 0.0)], P.chitin, band=3.0, seed=3, step=0.3, notch=0.0)
        if p.heart:
            fulgurite(cv, (11 + x - 0.5 * p.swell, 14 + y - 0.5 * p.swell), 3.0 + 0.5 * p.swell, P.fulgur, pulse=p.glow, crack=p.crack, halo=False)
        if p.blow is not None:  # behind the trowel, which keeps its outline
            sheaf(cv, (23.8, 23), p.blow[1], p.blow[0], P.flare if p.glint else P.dust, 1.0)
        if p.kick is not None:
            sheaf(cv, (5, 23.5), 4.0, p.kick, P.dust, 0.7)
        near, low = (13.5 + p.near[0], 24 + p.near[1], P.salt, 9, (13 + x, 18 + y), P.chitin), p.head > 0.6
        if low:  # the trowel comes down before the paw
            paw(cv, *near)
        at = trowel(cv, (13 + s + p.hx, 9.4 + t + p.hy), REST + p.head, P.sandstone)
        if low:  # its outline, where it lies on the paw and on the sheaf
            cv.part(line=False)
            cv.tline(at(4.5, 4.4), at(9.4, 5.5), P.sandstone, T[4], decal=True)
            for a, b in (((3.5, -4.9), (9.4, -6.1)), ((9.4, -6.1), (12.1, -1.0))) if p.blow else ():
                cv.tline(at(*a), at(*b), P.chitin, T[4], decal=True)
        ex, ey = cv.T(at(3.3, -0.2))
        ex, ey = math.floor(ex) + 0.5, math.floor(ey + 0.5)
        cv.part(line=False)
        for q in ((-1, 0.5), (0, -1.5)) if p.eye else ():  # the brow that sets the amber off the sandstone
            cv.capsule((ex - 1, ey - 0.5), (ex + q[0], ey + q[1]), 0.56, 0.56, P.hole, flat=T[3], decal=True)
        bead(cv, at(3.3, -0.2), P.eye, 1, 2, open=p.eye)
        if p.glint:
            cv.tline(at(11.0, -2), at(10.5, 2), P.flare, T[0])
        if p.grain is not None:
            cv.part(line=False)
            gx, gy = at(2 + 9 * p.grain, 0)
            cv.tdisc((math.floor(gx) + 0.5, math.floor(gy) + 0.5), 0.56, P.dust, flat=T[0])
        if not low:
            paw(cv, *near)
        if p.run is not None:
            trickle(cv, at(6.0, 5.2), 7, p.run, P.dust, n=2, thread=0.2)
        return finish(cv)

    def dome(self, w, h, cx=14, spark=False, blades=0.0, blade=None, kick=False, slide=0):
        """The mound under which it digs: two blades of the crest, or the edge of the shovel, come out of it."""
        cv = TCanvas(self.W, self.H, offset=(slide, 0))
        if blades:
            rose(cv, [(11.5, 23, 0.9), (15, 22)], 1.0, blades, P.salt, w=3.0, stand=-1.75)
        if blade is not None:
            at = trowel(cv, (10.5, blade + 11), -0.95, P.sandstone)
            for a, b in (((9.0, -5.2), (11.0, -1.0)), ((11.0, -1.0), (9.1, 4.6))):
                cv.tline(at(*a), at(*b), P.sandstone, T[0], decal=True)
            cv.tline((9.5, 20.5), (18.5, 20.5), P.sandstone, T[4], decal=True)
        if kick:
            fall(cv, 14, min(w / 2, 8))
        dune(cv, (cx, 24), w, h, P.sandstone, lean=0.1)
        if spark:
            fulgurite(cv, (cx, 23), 1.0, P.fulgur, halo=False)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(BPose(**kw))  # noqa: E731
        idle = [F(run=0.0), F(by=-1, hy=1, swell=True, run=0.25), F(hy=1, run=0.5), F(grain=0.5, run=0.75, eye=0.5, up=0.2)]
        walk = [F(near=(2, 0), far=(-1, 0), lean=1, hy=1, run=0.0),
                F(near=(1, 0), bx=1, lean=0, far=(0, -1), run=0.17),
                F(near=(-1, 0), bx=1, by=-1, hy=1, far=(2, -2), run=0.33),
                F(near=(-1, -1), far=(3, 0), lean=-1, bx=1, run=0.5, kick=0.2),
                F(near=(0, -2), far=(1, 0), by=1, lean=-1, run=0.67, kick=0.7),
                F(near=(2, -2), far=(0, 0), run=0.83)]
        tele = [F(by=1, up=0.5, glow=0.3, eye=0.5),
                F(by=1, up=0.75, glow=0.5, head=-0.35, hx=0, hy=2),
                F(by=1, up=1.0, glow=0.75, head=-0.5, hx=2, hy=3),
                F(by=1, bx=-1, up=1.0, glow=1.0, head=-0.6, hx=3, hy=3)]
        down = dict(bx=0, lean=1, bow=2, head=1.6, hx=1, hy=2, near=(-3, 0))
        attack = [F(up=1.0, glow=1.0, blow=(0.0, 7), **down),
                  F(up=0.8, glow=0.75, blow=(0.1, 10), glint=True, **down),
                  F(up=0.6, glow=0.5, blow=(0.35, 13), **{**down, "hy": 3}),
                  F(up=0.6, glow=0.3, blow=(0.6, 11), **{**down, "hy": 3})]
        recover = [F(up=0.6, blow=(0.8, 7), **{**down, "hy": 3}),
                   F(up=0.5, **{**down, "by": -1, "hx": 0, "hy": 3, "eye": 0.5}),
                   F(up=0.5, head=0.7, hy=1, lean=1, bow=1, run=0.2, grain=0.8),
                   F(run=0.6)]
        dive = F(tilt=0.35, head=1.1, lean=1, bow=1, hy=2, up=0.3, eye=0.5, near=(-3, 0))
        out = [burrow(dive, 0.1, P.sandstone, w=12, h=2, kick=0.0), burrow(dive, 0.36, P.sandstone, w=16, h=4, kick=0.7),
               self.dome(12, 4, blades=7.0, kick=True), self.dome(14, 3, spark=True)]
        rise = F(head=-0.95 - REST, hy=3, by=1, up=0.4, heart=False)
        back = [self.dome(14, 3, spark=True, slide=1), self.dome(14, 3, blade=12, kick=True),
                over(self.dome(20, 5, cx=12, kick=True), burrow(rise, 0.3, P.sandstone, w=14, h=2, ground=22, kick=0.0), self.dome(20, 5, cx=12)), F(dy=-1, hy=1, up=0.2, run=0.4)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=12, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", tele, durations=[0.10, 0.11, 0.12, 0.12]),
            clip("attack", attack, durations=[0.03, 0.04, 0.04, 0.04], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.10, 0.12, 0.13, 0.15], loop=False),
            clip("teleport_out", out, fps=12.5, loop=False),
            clip("teleport_in", back, fps=13.3, loop=False),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, eye=0.5, glow=-0.5, run=0.4)], fps=12, loop=False),
            clip("death", self.death(), fps=10, loop=False),
        ]

    def death(self):
        F = lambda **kw: self.draw(BPose(**kw))  # noqa: E731
        fallen = dict(by=1, hy=2, head=0.25, up=0.1, eye=0.0)
        cv = TCanvas(self.W, self.H)
        fulgurite(cv, (11, 15), 3.0, P.fulgur, pulse=-1.0, halo=False)
        dead = over(flash(F(heart=False, **fallen), 0.4, (0x86, 0x50, 0x5c)), finish(cv))
        cv = TCanvas(self.W, self.H)
        for x, y in ((5, 15), (21, 13)):  # it starts to run out of the cuts
            trickle(cv, (x + 0.5, y), 23 - y, 0.3, P.dust, n=3, thread=0.2)
        dune(cv, (13, 24), 18, 2, P.sandstone)
        runs = finish(cv)
        cv = TCanvas(self.W, self.H)
        trowel(cv, (4, 18.7), 0.0, P.sandstone)
        dry = lambda img, k=0.25: flash(img, k, (0x86, 0x50, 0x5c))  # noqa: E731
        pour = lambda t, slip=3.0: crumble(dead, t, P.sandstone, heap=(16, 5), slip=slip)  # noqa: E731
        return [flash(F()), F(crack=True, eye=0.0, hy=1), dead, over(pour(0.28, 2.0), dry(runs)),
                dry(over(finish(cv), pour(0.67))), dry(pour(1.0), 0.1)]


emit(Bechon, __name__)
