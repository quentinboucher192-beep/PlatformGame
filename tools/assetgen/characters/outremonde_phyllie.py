"""Outremonde, les Racines suspendues: the Phyllie (32x24, box 14x10), a leaf insect with two pink wings in a V.
It flies in place, folds into a dart, dives at 35 degrees, then lies stunned for a moment."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
C = (16.0, 15.5)      # the middle of the body: what it tilts and stretches about
RAD = PI / 180.0

# The body: a leaf in profile, the stalk at the left, the head at the right; flat back, round belly.
BODY = [(7.0, 15.5), (9.0, 14.0), (11.0, 12.6), (13.5, 12.0), (20.0, 12.0), (22.5, 12.6), (24.2, 13.6), (25.0, 14.6),
        (23.5, 16.0), (21.0, 17.4), (18.0, 18.4), (14.5, 18.7), (12.0, 18.6), (9.5, 17.2)]
SCALES = ((9.5, 0), (12.5, 0), (18.5, 1))   # the leaves over the back: where each one's tip lies, its tone
NEAR, FAR = (14.5, 12.5), (15.5, 12.5)   # where the wings hold on the back
HEART, EYE = (16.0, 15.0), (21.0, 14.0)
# The beat, (angle in degrees, length) of the near and far wings: up in a V, half, level, down, then back up
# (shorter and narrower: the wing gives way on the upstroke).
BEAT = [((-118, 11.8), (-66, 11.0), 2.4), ((-139, 9.8), (-43, 9.0), 2.4), ((-172, 9.4), (-12, 9.4), 2.2),
        ((152, 9.4), (50, 12.0), 1.9), ((-178, 8.6), (-8, 8.8), 1.8), ((-146, 9.2), (-37, 8.6), 2.1)]
FAN = (1.0, 1.0, 1.0, 0.35, 1.0, 1.0)    # how far the leaves of a wing spread over the beat
FOLD = ((176, 10.5), (167, 10.5), 1.5)   # the wings laid along the back: the dart
OPEN = ((200, 10.5), (136, 11.5), 1.9)   # the dart's wings let go for a blink: a fletching


class PPose(Pose):
    DEFAULTS = dict(dx=0, dy=0, tilt=0.0, sx=1.0, sy=1.0, beat=BEAT[0], fan=1.0, bend=0.0, crest=0.0, ant=0.0, laid=False,
                    nose=0.0, legs=1.0, sw=0.0, tail=0.0, stub=0.0, glow=0.0, halo=False, eye=1.0, dead=False,
                    wings=True, trails=(), dots=(), petals=())


def wing(cv, base, ang, ln, wd, lead, tone, fan=1.0, bend=0.0):
    """A wing of three leaves in layers, from `base` towards `ang` degrees: a long blade in front, a shorter one a
    tone deeper fanned out behind it, a covert at the root. `lead` (+1 / -1) is the side of the front edge, `tone`
    the blade's (1 the near wing, 2 the far one), `bend` crumples the tips (pixels)."""
    m = P.shroom if tone == 1 else P.solid(P.spore)  # the far wing, already deep: no contour of the body on it

    def lame(da, ln, wd, t, edge=None, vein=None, rib=0.0):
        at0 = frame(base, (ang - lead * da * fan) * RAD)

        def at(u, v):
            return at0(u, v + bend * max(0.0, u / ln - 0.5) * 2.0)
        prof = [(0.0, 0.5), (0.2, 0.55 * wd), (0.42, 0.9 * wd), (0.64, wd), (0.84, 0.82 * wd), (0.96, 0.45 * wd)]
        cv.tpoly([at(ln * u, w) for u, w in prof] + [at(ln, 0.0)] + [at(ln * u, -w) for u, w in prof[::-1]],
                 m, flat=T[t])
        if vein is not None:
            cv.tline(at(1.0, 0.0), at(ln * 0.8, 0.0), m, inten=T[vein], decal=True)
            if cv.R != 1:  # finer: the side veins the frame's pixels cannot hold
                for u in (0.3, 0.45, 0.6, 0.75):
                    for s in (-1, 1):
                        cv.tcapsule(at(ln * u, 0.0), at(ln * (u + 0.13), s * wd * 0.72), 0.16, 0.1, m,
                                    flat=T[vein], decal=True)
        if edge is not None:  # the light on the outer half of the front edge
            cv.tline(at(ln * 0.55, lead * (wd - 0.6)), at(ln * 0.93, lead * max(0.2, 0.5 * wd - 0.5)), m,
                     inten=T[edge], decal=True)
    cv.part()
    lame(25, ln * 0.78, wd * 0.8, tone + 1)
    lame(0, ln, wd * 0.92, tone, edge=tone - 1, vein=tone + 1)
    lame(16, ln * 0.52, wd * 0.8, tone + 1)
    lame(14, ln * 0.42, wd * 0.5, tone)


def petal(cv, x, y, ang, ln, wd, near):
    """A wing's blade fallen off, about its middle."""
    wing(cv, polar((x, y), ang * RAD, -ln / 2.0), ang, ln, wd, 1 if near else -1, 1 if near else 2, fan=0.3)


class Phyllie:
    ID = "phyllie"           # sprites/enemies/phyllie.png, animations/phyllie.json
    W, H = 32, 24            # the frame
    BOX = (9, 10, 23, 20)    # the collision box: pivot = [16, 20]

    def heart(self, cv, p):
        """The heart: at rest two white pixels, four on the beat; 1 it swells, 2 it is 4x4 white in a pink ring."""
        if p.glow > 1.0:
            q = [math.floor(v + 0.5) for v in cv.T(HEART)]
            cv.part(line=False)
            cv.disc(q, 2.9, P.spore, flat=T[1], decal=True)
            cv.disc(q, 2.0, P.spore, flat=T[0], decal=True)
            return
        heart(cv, HEART, 1.0, P.spore, pulse=p.glow, halo=p.halo)
        if p.glow == 0.0:
            q = [math.floor(v + 0.5) for v in cv.T(HEART)]
            cv.disc((q[0] + 0.5, q[1] - 0.5), 0.56, P.spore, flat=T[0], decal=True)

    def body(self, cv, p, m):
        """One leaf in three frank bands (back, flank, belly), its midrib, the scales of leaf over the back."""
        cv.part()
        body = [(x + p.nose * (k == 7), y) for k, (x, y) in enumerate(BODY)]  # the head's point, drawn out in the dive
        whole = cv.tpoly(body, m, flat=T[2])
        cv.tpoly([(6, 16.9), (12, 17.3), (20, 16.6), (26, 14.4), (26, 21), (6, 21)], m, flat=T[3], decal=True, clip=whole)
        cv.tpoly([(6, 10), (27, 10), (27, 13.6), (22, 13.4), (6, 13.6)], m, flat=T[1], decal=True, clip=whole)
        cv.tline((8.5, 15.5), (22.5, 15.5), m, inten=T[3 if p.laid else 4], decal=True)
        for x, tone in SCALES if not p.laid else ():  # the pale tip, turned towards the tail, and its shadow on the leaf before
            cv.tline((x - 1.0, 14.5), (x, 13.5), m, inten=T[3], decal=True)
            cv.tline((x, 14.5), (x + 1.0, 13.5), m, inten=T[tone], decal=True)

    def draw(self, p):       # one frame, facing right
        cv = TCanvas(self.W, self.H, center=C)
        leaf_m = P.bark if p.dead else P.leaf
        near, far, wd = p.beat
        for q in p.petals:  # the wings come off: loose petals, in frame pixels
            petal(cv, *q)
        cv.t_rot, cv.t_off, cv.t_s = p.tilt, (p.dx, p.dy), (p.sx, p.sy)
        cv.part(line=False)
        for (x0, x1, y, tone) in p.trails:  # the dashes of the run-up, the trails of the dive (body's axes)
            cv.tline((x0, y), (x1, y), P.spore, inten=T[tone])
        if p.wings:
            wing(cv, FAR, far[0], far[1], wd, -1, 2, p.fan, p.bend)
        # the stalk: a twig of bark that curls up behind (`stub`: drawn in, in the dive)
        t = p.tail
        cv.part()
        tail = [(7.5, 15.5), (5.5, 14.5 + 0.3 * t), (3.5 + t, 13.5 + 0.8 * t), (2.5 + 2 * t, 11.5 + 2.6 * t)]
        tail = [lerp2(q, tail[0], p.stub) for q in tail]
        for a, b, tone in zip(tail[:-1], tail[1:], (2, 2, 1)):
            cv.tline(a, b, P.bark, inten=T[tone])
        self.body(cv, p, leaf_m)
        # three hooked legs under the belly (tucked: stubs)
        cv.part(line=False)
        for k, (x, y) in enumerate(((12.5, 18.0), (16.5, 18.0), (20.5, 17.0))):
            if p.legs > 0.5:
                foot = cv.T((x + p.sw * (0.6 if k else 1.0), 20.5))
                foot = (foot[0], min(foot[1], 20.5)) if p.sy > 0 else foot  # the three end on one row
                cv.line(cv.T((x, y)), foot, leaf_m, inten=T[3])
                cv.line(foot, (foot[0] - 1.0, foot[1]), leaf_m, inten=T[3])
            elif p.legs > 0.0:
                cv.tline((x, y), (x, y + 2.6) if p.sy < 0 else (x - 1.0, y + 1.6), leaf_m, inten=T[3])
        # the crest: two feelers (crest +1: raised and longer, below 0: drooping; laid: two barbs swept back)
        up, lean = max(0.0, p.crest), max(0.0, -p.crest)
        for k in range(2):
            if p.laid:
                root = (22.5 - 4.0 * k, 12.0)
                a = (-128 + 9 * p.ant) * RAD
                ln = 5.5
            else:
                root = (22.5, 12.5)
                a = ((-45, -22)[k] - 30 * up + (50, 72)[k] * lean + (8 if k else -8) * p.ant) * RAD
                ln = (5.7, 5.4)[k] * (1.0 + 0.2 * up)
            mid = polar(root, a + (0.0 if p.laid else 0.25 - 0.5 * lean), ln * 0.5)
            tip = polar(root, a, ln)
            cv.part()
            cv.tline(root, mid, leaf_m, inten=T[2 if p.dead else 1])
            cv.tline(mid, tip, leaf_m, inten=T[2 if p.dead else 1])
            cv.tline(tip, tip, leaf_m, inten=T[1 if p.dead else 0])
        self.heart(cv, p)
        if p.eye == "slit" or p.eye < 0.25:  # narrowed to a line of light: it aims; shut: a dark lash
            m, tone = (P.eye, 1) if p.eye == "slit" else (leaf_m, 4)
            cv.tline((20.5, 14.5), (21.5, 14.5), m, inten=T[tone], decal=True)
        else:
            eye(cv, EYE, 1.0, P.eye, open=p.eye, look=(1.0, 0.0))
        cv.part()
        if not p.dead:
            cv.tellipse((15.0, 12.6), 1.5, 1.0, P.bark, flat=T[1])  # the knuckle of bark the wings grow from
        if p.wings:
            wing(cv, NEAR, near[0], near[1], wd, 1, 1, p.fan, p.bend)
        cv.part(line=False)
        for x, y, tone in p.dots:  # dizziness: sparks in a ring over the head
            cv.disc((x + 0.5, y + 0.5), 0.56, P.spore, flat=T[tone])
        return finish(cv)

    def husk(self, petals):  # the end: a dead leaf lying flat on the last rows of the frame
        cv = TCanvas(self.W, self.H)
        for q in petals:
            petal(cv, *q)
        cv.part()
        cv.tpoly([(8, 22.4), (12, 21), (20, 21), (23, 20), (25.2, 20), (24.6, 21.4), (22, 23), (19, 24), (11, 24)],
                 P.bark, flat=T[2])
        cv.tline((12.5, 21.5), (19.5, 21.5), P.bark, inten=T[1], decal=True)
        cv.tline((21.5, 21.5), (24.5, 20.5), P.bark, inten=T[1], decal=True)
        cv.tline((9.5, 22.5), (21.5, 22.5), P.bark, inten=T[3], decal=True)  # the midrib, up to the raised tip
        cv.tline((7.5, 22.5), (8.5, 22.5), P.bark, inten=T[2])
        cv.tline((15.5, 22.5), (16.5, 22.5), P.spore, inten=T[3], decal=True)
        return finish(cv)

    def clips(self):         # the rows of the sheet, in order
        F = lambda **kw: self.draw(PPose(**kw))  # noqa: E731
        bob = [0, 0, 0, -1, -1, -1]     # the body rises after the downstroke, sinks under the raised wings
        dart = dict(tilt=0.6, beat=FOLD, fan=0.25, legs=0.0, tail=0.6)
        dive = dict(dart, dx=4, dy=1, sx=1.1, sy=0.72, nose=1.5, laid=True, glow=2.0, eye="slit", tail=1.0, stub=0.4)
        thin = dict(dive, tilt=0.56, sx=1.16, sy=0.66)
        hurt = dict(dx=-2, tilt=-0.28, tail=1.0, legs=0.0, eye=0.0, glow=-0.5, fan=0.5, bend=2.5,
                    beat=((-54, 9.5), (-22, 10.0), 1.8))
        down = dict(tail=0.8, legs=0.0, eye=0.0, glow=-1.0, wings=False)
        rows = [
            clip("idle", [F(beat=BEAT[i], dy=bob[i], ant=sway(i, 3), sw=(0, -1, -2, -2, 0, 1)[i],
                            glow=0.5 * (i == 0), tail=0.15 * (i in (3, 4)), fan=FAN[i])
                          for i in range(6)], fps=12),
            clip("move", [F(beat=BEAT[i], dy=bob[i], tilt=0.17, legs=0.0, ant=sway(i, 3), crest=-0.05,
                            glow=0.5 * (i == 0), tail=0.3, fan=FAN[i])
                          for i in range(6)], fps=15),
            clip("telegraph", [
                F(beat=((-92, 11.5), (-84, 11.5), 2.3), fan=0.4, crest=1.0, glow=0.5, halo=True, sw=-1.0),
                F(dx=1, dy=-1, crest=1.0, glow=1.0, **dart),
                F(**dict(dive, dx=2, dy=0)),
                F(trails=((0.0, 1.5, 12.5, 0), (3.0, 6.5, 19.0, 0)), ant=1.0, **dict(dive, dx=1, dy=-1)),  # the run-up
            ], durations=[0.10, 0.12, 0.14, 0.16]),
            clip("attack", [
                F(trails=((-1.5, 1.0, 12.5, 1), (4.0, 7.5, 19.0, 1)), **dive),
                F(trails=((-2.0, 1.0, 12.5, 0), (2.5, 7.5, 19.5, 0)), ant=1.0, **thin),
                F(trails=((-1.5, 0.0, 12.5, 1), (1.0, 4.5, 22.0, 1)), **dict(dive, beat=OPEN, fan=0.5, stub=1.0)),
                F(trails=((-2.0, 0.0, 12.5, 0), (1.5, 6.5, 19.5, 0)), ant=-0.7, **dict(thin, tilt=0.63)),
            ], fps=14, loop=True),
            clip("recover", [
                F(dy=-3, sy=-1.0, tilt=-0.5, eye=0.0, ant=3.0, crest=0.3, legs=0.5, tail=0.5, glow=-0.5,
                  fan=0.5, beat=((-165, 9.0), (38, 12.5), 2.2)),
                F(dy=2, tilt=0.3, eye=0.5, legs=0.0, ant=-1.5, tail=0.4, glow=-0.5, dots=((22, 8, 0), (25, 10, 1), (28, 8, 0)),
                  beat=((-152, 8.0), (-30, 7.0), 2.0)),
                F(dy=1, tilt=0.2, eye=0.5, beat=((-150, 9.0), (-14, 9.0), 2.1), crest=-1.0, tail=0.2, glow=-0.5),
            ], durations=[0.12, 0.14, 0.20]),
            clip("hurt", [flash(F(**hurt)),
                          F(**dict(hurt, dx=-1, tilt=-0.14, bend=1.5, beat=((-68, 9.0), (-34, 9.0), 2.0)))], fps=12),
            clip("death", [
                flash(F(**hurt)),
                F(tilt=-0.14, petals=((10.0, 6.0, -122, 10.0, 2.4, True), (21.0, 6.0, -58, 10.0, 2.4, False)), **down),
                F(tilt=-0.05, dead=True, crest=-0.8,
                  petals=((6.5, 7.5, -160, 9.0, 2.2, True), (25.5, 6.0, -20, 9.0, 2.2, False)), **down),
                F(dx=-1, dy=2, tilt=-0.26, dead=True, crest=-0.8,
                  petals=((6.5, 9.5, 165, 8.0, 2.0, True), (26.5, 6.5, 15, 8.0, 2.0, False)), **down),
                F(dx=1, dy=4, tilt=0.2, dead=True, crest=-0.8,
                  petals=((5.5, 9.0, -165, 7.5, 1.8, True), (26.5, 12.0, -14, 7.5, 1.8, False)), **down),
                self.husk(((3.0, 22.8, 180, 4.0, 1.2, True), (29.0, 22.8, 0, 4.0, 1.2, False))),
            ], fps=10),
        ]
        if Canvas.SCALE == 1:  # self-check: nothing but the outline may touch the frame's edge (else it is cut)
            for name, frames, _ in rows:
                for i, f in enumerate(frames):
                    ink = (f[..., 3] > 0) & (f[..., :3] != np.array(OUTLINE[:3])).any(-1)
                    floor = name == "death" and i == len(frames) - 1  # it lies on the last rows of the frame
                    edge = ink[0].any() or ink[:, 0].any() or ink[:, -1].any() or (ink[-1].any() and not floor)
                    assert not edge, "phyllie: %s frame %d is cut by the frame's edge" % (name, i)
        return rows


emit(Phyllie, __name__)
