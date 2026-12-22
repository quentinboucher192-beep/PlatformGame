"""Outremonde, les Racines suspendues: the Akène (32x48, box 12x44), a tall thin stalk under a ball of pappus.
It blows one tuft of its crest, a seed that follows the player slowly, for a long time.

    python3 tools/assetgen/characters/outremonde_akene.py [--assets DIR] [--scale 4 --out DIR] [--contact FILE.png]

Points of the frame (idle, frame 0): the heart's centre (15, 10); the tuft leaves from (22, 6) to (29, 6).
"""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
HEAD = P.far(P.bark)      # the seed disc: dark bark, so that the pappus and the heart stand out
FIL, TUFT, ROSE = P.sap_green, P.bare(P.moss), P.spore
STEP = TAU / 16
# the pappus: 16 filaments, number k towards k * 22.5 degrees (0 = front, 4 = down the stalk, 12 = up): how far
# from the head's centre each one ends (none along the stalk, its two neighbours shorter)
REST = (9, 9, 9, 7.5, 0, 7.5, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9)
FRONT = (13, 14, 15)      # the front of the top: the tuft that is blown
TOES = ((-5.5, -3.2, TAU / 3), (5.8, 3.6, 2 * TAU / 3), (0.2, 0.4, 0.0))  # tip dx, knee dx, phase: back, front, middle
HEART, FLARE = (-1, -1), (-1.5, -1.5)  # from the head's centre: the heart's, at rest and swollen
EYES, SQUINT = ((1, 1), (3, 1)), ((2, 1), (4, 1))  # the top pixel of each eye; squinting, the face turns to its prey
SEPAL = P.far(P.leaf)


def snap(q):
    """The centre of the pixel under `q`: a filament runs from pixel to pixel, at x1 and finer."""
    return (math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5)


def fan(cv, q, a, tones, wd=1.55, ln=2.3):
    """A tuft of the finer versions: five barbs opening from the end of a spoke (which points towards `a`), their
    tips on the ball's circle through `q`."""
    ca, sa = math.cos(a), math.sin(a)
    at = lambda u, v: (q[0] + ca * u - sa * v, q[1] + sa * u + ca * v)  # noqa: E731
    for j in (-2, 2, -1, 1, 0):
        v = wd * j / 2
        cv.tchain(bezier(at(-ln, 0.0), at(-0.5 * ln, 0.2 * v), at(-0.1 * ln, 0.8 * v), at(0.45 - v * v / 18, v), 5),
                  [0.16, 0.18, 0.2, 0.23, 0.27, 0.27], TUFT, flat=T[tones[abs(j) == 2]])


def along(pts, d):
    """The point of the polyline `pts` at `d` pixels from its end, and the direction towards that end."""
    for a, b in zip(pts[-2::-1], pts[:0:-1]):
        seg = math.hypot(b[0] - a[0], b[1] - a[1])
        if d <= seg or a is pts[0]:
            t = min(1.0, d / max(seg, 1e-6))
            return lerp2(b, a, t), math.atan2(b[1] - a[1], b[0] - a[0])
        d -= seg


class APose(Pose):
    DEFAULTS = dict(
        hx=0.0, hy=0.0, bow=0.0, by=0.0, pts=None,           # the head's offset, the stalk's belly, the crown's bob
        rad=0.0, wind=(0.0, 0.0), miss=(), top=0.0,  # the pappus
        arm_l=2.59, arm_r=0.40, arm_ln=7.6, node=16.0, arms=True, collar=True,
        step=None, toes=1.0, lift=2.0, fallen=0.0,           # the roots; `fallen`: lying behind the stalk
        glow=0.0, swell=0.0, dead=False, eye=1.0, disc=4.5,
        tuft=None, thread=False, bits=())


class Akene:
    ID = "akene"
    W, H = 32, 48
    BOX = (10, 4, 22, 48)

    def stalk(self, p):
        """The stalk from the crown of the roots up to the head's centre: rooted upright, bending more towards
        the top, in a slight S low down."""
        bx, by = 16.0, 42.0 + p.by
        cx, cy = 16.0 + p.hx, 11.5 + p.hy
        pts = []
        for i in range(17):
            t = i / 16
            s = 0.7 * math.sin(TAU * t / 0.52) if t < 0.52 else 0.0
            pts.append((bx + (cx - bx) * t ** 1.6 + p.bow * math.sin(PI * t) + s, by + (cy - by) * t))
        return pts

    def filament(self, cv, c, k, p):
        a = k * STEP
        ln = REST[k] + p.rad
        if p.top and 10 <= k <= 13:  # the crest stands up, whatever the ball does: a sheaf that closes upwards
            ln, a = REST[k] + p.top, a + 0.12 * (12 - k) * STEP
        if ln < 5.0:
            return
        ca, sa = math.cos(a), math.sin(a)
        at = lambda r, w: (c[0] + ca * r + p.wind[0] * w, c[1] + sa * r + p.wind[1] * w)  # noqa: E731
        w0 = 0.35 * (ln > 7.5)
        sh = 1 if ca + sa > 0.5 else 0  # the far side of the ball from the light: one tone down
        lit = p.swell or p.glow >= 0.9  # the heart's light on the roots of the pappus
        glow, gt = ROSE if lit else FIL, T[2 if p.swell and p.glow >= 0.9 else 3]
        # a dim spoke, a bright tuft: from afar the tufts close into the ring of a dandelion's clock
        if cv.R != 1:  # finer: a tapered hair and a fan of barbs, not the pixels' strokes enlarged
            cv.tcapsule(at(4.0, 0.0), at(ln - 1.8, 0.8), 0.34, 0.2, FIL, flat=T[2 + sh])
            cv.tcapsule(at(4.0, 0.0), at(6.0, w0), 0.36, 0.3, glow, flat=gt)
            fan(cv, at(ln, 1.0), a, (sh, 1 + sh))
            return
        # the ring of the pixels is the same whatever the wind: it moves whole, it never dents
        near = lambda v: math.copysign(math.floor(abs(v) + 0.5), v)  # noqa: E731  (the same on both sides)
        tip = (c[0] + near(ca * ln) + near(p.wind[0]), c[1] + near(sa * ln) + near(p.wind[1]))
        cv.tline(snap(at(4.0, 0.0)), tip, FIL, inten=T[2 + sh])
        cv.tline(snap(at(4.0, 0.0)), snap(at(6.0, w0)), glow, inten=gt)
        for s in (-1.0, 1.0):
            cv.tline(tip, snap((tip[0] - sa * s, tip[1] + ca * s)), TUFT, inten=T[(1 if k % 2 else 0) + 2 * sh])
        if 9 <= k <= 11:  # the light catches the upper left tufts only: the heart stays the brightest
            cv.tline(tip, tip, FIL, inten=T[0])

    def heart(self, cv, c, p, mask):
        """The heart of sap in the seed disc, a diamond 5 pixels across with a white cross, the lightest pixels
        of the sprite; 6 across and mostly white when it swells (every telegraph); out at death."""
        cv.part(line=False)
        kw = dict(decal=True, clip=mask)
        if p.dead:
            cv.disc(c, 2.0, ROSE, flat=T[3], **kw)
            return
        r = 3.0 if p.swell else 2.3 if p.glow >= 0.9 else 2.0
        cv.disc(c, r, ROSE, flat=T[1], **kw)
        cv.disc(c, r, ROSE, flat=T[2], within=lambda px, py: (px - c[0]) + (py - c[1]) > r - 0.5, **kw)
        cv.disc(c, 2.05 if p.swell and p.glow >= 0.9 else 1.45 if p.glow >= 0.9 or p.swell else 1.0, ROSE, flat=T[0], **kw)

    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        pts = list(p.pts or self.stalk(p))
        base = pts[0]
        c = snap(pts[-1])  # the head, centred on a pixel: a clean disc, clean filaments
        if p.toes is not None:
            for dx, kx, ph in TOES:
                gx, gy = gait(p.step, ph, 1.0, p.lift)
                tip = (16.0 + dx * p.toes + gx, 47.5 + gy)
                knee = (16.0 + kx * p.toes + 0.5 * gx, base[1] + 1.2)
                root(cv, bezier(base, knee, knee, tip, 6), 1.0, P.bark, r1=0.5)
            blob(cv, [((base[0], base[1] + 0.2), 1.6, 1.3, 0.0)], P.bark)
        for dx, dy in ((1.0, -0.45), (0.9, 0.1)) if p.fallen else ():
            tip = (base[0] + p.fallen * dx, min(47.4, base[1] + p.fallen * dy))
            root(cv, [base, lerp2(base, tip, 0.5), tip], 1.0, P.bark, r1=0.5)
        node, _ = along(pts, p.node)
        if p.arms:
            leaf(cv, (node[0] - 0.5, node[1]), p.arm_l, p.arm_ln, 1.8, P.leaf)
        for k in range(16):
            if k not in p.miss:
                self.filament(cv, c, k, p)
        cv.part()
        mask = cv.tchain(pts, [0.99] * len(pts), P.leaf, flat=T[2])  # two pixels wide: the left one lit
        cv.tchain([(x - 0.5, y) for x, y in pts], [0.5] * len(pts), P.leaf, flat=T[1], decal=True, clip=mask)
        for d in (p.node, p.node + 9.0):  # the two nodes: a dark ring
            q, a = along(pts, d)
            cv.tline((q[0] - 0.6, q[1]), (q[0] + 0.6, q[1]), P.leaf, inten=T[3], decal=True)
        if p.arms:
            leaf(cv, (node[0] + 0.5, node[1]), p.arm_r, p.arm_ln, 1.8, P.leaf)
        if p.collar:  # the ruff under the ball: two rows of sepals pointing down, the front one over the back one
            q, a = along(pts, 8.5 if len(p.miss) < 16 else 6.5)  # the bare neck is short
            L = frame(q, a + PI)
            for u0, ln, hw, offs, tone in ((0.2, 3.7, 1.0, (-1.9, 1.9), 2), (-0.6, 2.9, 1.3, (-3.2, 3.2, 0.0), 1)):
                cv.part()
                for off in offs:
                    cv.tpoly([L(u0, off * 0.8 - hw), L(u0, off * 0.8 + hw), L(u0 + ln, off * 1.25)], SEPAL, flat=T[tone])
            cv.tellipse(L(-0.9, 0.0), 0.9, 3.6, SEPAL, ang=a + PI)
        mask = cv.tdisc(c, p.disc, HEAD) if p.disc else None
        if p.disc >= 3.5:
            h = FLARE if p.swell else HEART
            self.heart(cv, (c[0] + h[0], c[1] + h[1]), p, mask)
        if p.disc >= 4.5:
            cv.part(line=False)
            dot = lambda x0, y0, x1, y1, m, t: cv.tcapsule((c[0] + x0, c[1] + y0), (c[0] + x1, c[1] + y1), 0.5, 0.5, m,  # noqa: E731,E501
                                                           flat=T[t], decal=True, clip=mask)
            for ex, ey in (EYES if p.eye >= 0.75 else SQUINT if p.eye else ()):
                if p.eye >= 0.75:
                    dot(ex, ey, ex, ey + 1, P.eye, 1)
                else:
                    dot(ex, ey + 1, ex, ey + 1, P.eye, 1)
            if not p.eye:  # shut: two dark dashes, a lit lid over the one in the shade
                dot(0, 1, 1, 1, DARK, 4)
                dot(3, 1, 4, 1, DARK, 4)
                dot(3, 0, 3.6, 0, P.bark, 1)
            if 0 < p.eye < 0.75:  # squinting: one frowning brow over both glints
                dot(SQUINT[0][0], 1, SQUINT[1][0], 1, DARK, 4)
        if p.tuft:
            tx, ty = snap(p.tuft)
            hair = (lambda q0, q1, t, w=0.5: cv.tline(q0, q1, FIL, inten=T[t])) if cv.R == 1 else (  # noqa: E731
                lambda q0, q1, t, w=0.5: cv.tcapsule(q0, q1, 0.22, w, FIL, flat=T[t]))
            if p.thread:
                hair(snap(polar(c, -0.9, 5.0)), (tx, ty), 1, 0.22)
            for k in range(8):
                hair((tx, ty), snap(polar((tx, ty), k * TAU / 8, 2.0 if k % 2 == 0 else 1.5)), k % 2)
            cv.tpx((tx - 0.5, ty - 0.5), ROSE, T[2])
        for (x, y, a, tone) in p.bits:  # seeds set free: a little parachute, its stem towards `a`
            if cv.R != 1:
                cv.tcapsule((x + 0.5, y + 0.5), polar((x + 0.5, y + 0.5), a, 2.4), 0.2, 0.3, FIL, flat=T[min(4, tone + 1)])
                fan(cv, (x + 0.5, y + 0.5), a + PI, (tone, tone), 1.4, 1.6)
                continue
            q, a = snap((x, y)), round(a / (PI / 4)) * (PI / 4)
            ca, sa = math.cos(a), math.sin(a)
            cv.tline(snap((q[0] + sa, q[1] - ca)), snap((q[0] - sa, q[1] + ca)), FIL, inten=T[tone])
            cv.tline(q, snap((q[0] + 2 * ca, q[1] + 2 * sa)), FIL, inten=T[min(4, tone + 1)])
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(APose(**kw))  # noqa: E731
        idle = [F(hx=-sway(i, 4), rad=(0, 1.0, 0, -1.4)[i], wind=(0.5 * sway(i, 4), 0.0), glow=1.0 if i == 2 else 0.0,
                  eye=blink(i, 4, 3), arm_l=2.69 - 0.1 * sway(i, 4, 0.25), arm_r=0.40 + 0.1 * sway(i, 4, 0.25))
                for i in range(4)]
        # odd frames: a root lands, the body sinks on it; the pappus trails half a beat behind the head
        walk = [F(step=TAU * i / 6, lift=3.0, hx=1.8 + 1.4 * sway(i, 6, -0.25), hy=i % 2, bow=0.6 + 0.6 * sway(i, 6),
                  by=-1.0 + i % 2, arm_l=2.59 + 0.2 * sway(i, 6), arm_r=0.40 + 0.2 * sway(i, 6),
                  wind=(-0.8 - 0.6 * sway(i, 6), 0.0), glow=0.4)
                for i in range(6)]
        cup = dict(arm_l=3.85, arm_r=-0.62)
        tele = [
            F(hy=1, glow=0.5, top=1.0, **cup),
            F(hx=-2, hy=2, rad=-2.0, glow=0.9, top=2.0, eye=0.5, **cup),
            F(hx=-2, hy=3, rad=-2.0, glow=1.0, swell=1.0, top=3.0, eye=0.5, **cup),
            F(hx=-1, hy=3, rad=-1.5, glow=1.0, swell=1.0, top=3.0, miss=FRONT, tuft=(22, 6), thread=True, eye=0.5, **cup),
            F(hx=2, hy=3, rad=-1.5, glow=1.0, swell=1.0, top=3.0, miss=FRONT, tuft=(24, 5), thread=True, eye=0.5, **cup),
        ]
        blow = dict(arm_l=3.6, arm_r=-0.15)
        attack = [
            F(hx=3, hy=2, bow=-1.0, glow=1.0, swell=1.0, top=1.5, miss=FRONT, tuft=(28, 6), wind=(-1.2, 0.0), eye=0.5, **blow),
            F(hx=4, hy=1.0, bow=-1.5, glow=0.8, miss=FRONT, wind=(-0.6, 0.0), eye=0.5, **blow),
            F(hx=-2, bow=0.6, glow=0.4, miss=FRONT, wind=(1.0, 0.0)),
            F(glow=0.0, miss=FRONT),
        ]
        hit = dict(hx=-4, hy=1.0, bow=2.2, wind=(-2.4, 0.4), eye=0.0, arm_l=2.9, arm_r=0.1)
        hurt = [flash(F(**hit)), F(**dict(hit, hx=-3, bow=1.4, wind=(-1.4, 0.2)))]
        allk = tuple(range(16))
        # the eight seeds of the burst, frame by frame: they fly out, then drift up as they fade
        fly = {"A": ((23, 7), (26, 6), (28, 5), (29, 4)), "B": ((25, 14), (28, 15), (29, 15)),
               "C": ((21, 21), (23, 23), (24, 22), (25, 17), (26, 11)), "D": ((8, 23), (5, 25), (4, 23), (5, 18), (6, 12)),
               "E": ((3, 18),), "F": ((2, 10), (2, 7)), "G": ((5, 3),),
               "H": ((14, 2), (17, 2), (19, 2), (21, 3), (23, 3), (25, 3))}

        def seeds(j):
            out = []
            for path in fly.values():
                if j < len(path):
                    x, y = path[j]
                    a = math.atan2(13 - y, 12 - x) if j == 0 else PI / 2 + (0.8 if x > 16 else -0.8) * (j == 1)
                    out.append((x, y, a, (0, 1, 1, 2, 2, 3)[j]))
            return tuple(out)
        bare = dict(miss=allk, dead=True, eye=0.0)
        death = [
            flash(F(**hit)),
            F(**dict(hit, miss=allk, bits=seeds(0), glow=0.3)),
            F(**dict(bare, hx=-4, hy=2.0, bow=2.0, bits=seeds(1), arm_l=2.4, arm_r=0.7)),
            F(**dict(bare, pts=[(16, 42), (16.4, 36.5), (13, 30.5), (9, 29), (7, 31)], arm_l=2.2, arm_r=1.0, toes=1.2,
                     bits=seeds(2))),
            F(**dict(bare, pts=[(16, 43), (15.2, 40), (11, 39.5), (8, 42)], arm_l=1.9, arm_r=1.2, toes=1.35,
                     collar=False, bits=seeds(3))),
            F(**dict(bare, pts=[(23, 46.4), (13, 46.4), (9, 44.5)], toes=None, fallen=4.5, node=8.0, arm_l=-2.5, arm_r=-0.5,
                     arm_ln=5.0, collar=False, disc=3.5, bits=seeds(4))),
            F(**dict(bare, pts=[(22, 46.9), (10, 46.9)], toes=None, fallen=2.5, node=5.0, arm_l=-2.9, arm_r=-0.2, arm_ln=4.0,
                     collar=False, disc=2.0, bits=seeds(5))),
        ]
        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=8, events=[(1, "footstep"), (3, "footstep"), (5, "footstep")]),
            clip("telegraph", tele, durations=[0.14, 0.14, 0.16, 0.18, 0.20]),
            clip("attack", attack, durations=[0.06, 0.08, 0.10, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12, loop=False),
            clip("death", death, fps=10, loop=False),
        ]


emit(Akene, __name__)
