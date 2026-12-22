"""Outremonde, les Conduits: Le Ver des conduits (160x112, box 120x44), the guardian of the region.

A looper worm lying across the room, an arch: a sucker on the ground, five drums of swallowed pipe and the glass drum of
the heart joined by six thick rings, soft flesh between them, five vents for a crest, a bell of a head and its auger.
Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile « rig »): corps, cœur, tête, queue, cheminées, anneaux; what is
drawn without a tag, on the canvas of the effects (steam, sparks, dust, water), is never a part."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["conduits"]
CUP = (17.0, 103.0)      # the sucker's wrist
HEAD = (124.0, 96.8)
#            x      y     arch  towards the head (0: goes with the tail, 1: with the head)
JOINTS = ((25.0, 97.0, 0.22, 0.10), (38.5, 87.5, 0.55, 0.25), (52.0, 78.5, 0.88, 0.40), (65.5, 73.0, 1.00, 0.52),
          (96.0, 75.0, 0.95, 0.62), (107.0, 82.5, 0.62, 0.80), (117.0, 91.0, 0.22, 0.95))
RADII = (11.5, 13.0, 14.0, 13.5, 13.8, 12.6)      # the drums S2 to S7 (S5, the fourth: the glass)
RINGS = (13.8, 15.6, 17.0, 17.4, 17.4, 16.0)
GLASS = 15.3                                      # half the length between the two rings of the heart
VENTS = ((0, 10.5), (1, 14.0), (2, 14.5), (3, 17.5), (4, 11.0))  # the drum each stands on, its length out of it
# The worm fallen to pieces: each drum's centre, its angle; each ring's; the vents'.
DOWN = ((35.0, 100.6, -0.22), (52.0, 99.2, 0.10), (68.0, 98.6, -0.10), (86.0, 98.7, 0.05), (103.0, 98.6, 0.22), (116.0, 99.8, -0.12))
LOOSE = ((27.0, 101.0, -0.45), (44.0, 97.5, 0.30), (62.0, 108.6, 1.62), (72.5, 97.0, -0.16), (97.0, 96.5, 0.26), (111.0, 108.8, 1.50))
FLOOR = 110.8                                     # nothing of the worm goes lower: under it, the frame cuts


class VPose(Pose):
    DEFAULTS = dict(
        dx=0.0, dy=0.0,                              # the whole worm (whole pixels)
        arch=0.0, tx=0.0, th=0.0, ta=0.0, cup=0.0,   # the arch raised; the sucker: slid, lifted, turned, opened
        hx=0.0, hy=0.0, ha=0.0,                      # the head: slid, lowered, tilted
        wave=(0,) * 7, fat=(0,) * 7,                 # each joint lowered; each drum swollen, S1 to S7
        up=0.0, vent=0.0, kick=0.0, lay=0.0, sway=0.0,  # the vents: erect, their mouths widened, recoiled, blown back
        glow=0.0, fw=None, fh=None, lean=0.0, crack=False,  # the heart and its flame
        turn=0.0, ret=0.0, mouth=0.0, jaw=0.0, cheek=0.0, throat=0,  # the auger wound, drawn in; the mouth round it, its light
        eye=0.85, look=(0.7, 0.4), frown=0.5,
        spin=0.0, twist=0.0, wring=0.0, hot=False,              # the rings' bolts turned, the drums wrung, the bolts white
        burst=0.0, down=0.0, gap=0.0, roll=0.0,      # the death: rings off, all fallen, drums shorter, the auger dropped
        ghost=1.0,                                   # the opacity of the body
        air=(), fx=())                               # the effects, functions of (canvas, places): steam seen through; the rest


def unit(a, b):
    d = math.hypot(b[0] - a[0], b[1] - a[1])
    return (b[0] - a[0]) / d, (b[1] - a[1]) / d


def rest(c, a, r, h):
    """The centre of a cylinder (half width `r`, half length `h`, axis `a`) raised, if need be, until it lies on the ground."""
    return c[0], min(c[1], FLOOR - r * abs(math.cos(a)) - h * abs(math.sin(a)))


def shutter(cv, hinge, base, swing, ln, w, m, taper):
    """A mandible: it opens by `swing` from `base`, but stops on the ground, and is shorter where even that is too low."""
    def low(a, d):  # its lowest corner
        return max(frame(hinge, a)(u, v)[1] for u, v in ((0, w / 2), (d, w / 2 * taper), (d, -w / 2 * taper)))
    while swing > 0 and low(base + swing, ln) > FLOOR:
        swing -= 0.02
    while ln > 9.0 and low(base + swing, ln) > FLOOR:
        ln -= 0.25
    flap(cv, hinge, base + swing, ln, w, m, taper)


def drum_pipe(cv, a, b, r, m, k, wring=0.0):  # wring: in thirds of a turn
    """A sleeve of the worm: a barrel, its weld, its three rivets that slide round it as it is wrung."""
    mask = pipe(cv, [lerp2(a, b, i / 4) for i in range(5)], [r - 0.9, r - 0.1, r + 0.3, r - 0.1, r - 0.9], m)
    (ux, uy), ln = unit(a, b), math.hypot(b[0] - a[0], b[1] - a[1])
    for j in range(3):
        v = ((j - 0.94 + wring) * 2 / 3 + 1) % 2 - 1
        q = polar(lerp2(a, b, 0.5 + 0.08 * (-1) ** k), math.atan2(uy, ux) + PI / 2, v * r)
        rivets(cv, [q], 1, m, r=1.0)
    return mask



# ------------------------------------------------------------------ effects: each returns a function of (canvas, places)
def plume(cv, q, a, ln, t, w, seed):
    """A column of steam from `q` towards `a`: billows that swell, bend upwards and thin out (a loop of period 1 in `t`)."""
    for u, k in sorted((((t + k / 5) % 1.0, k) for k in range(5)), reverse=True):
        x, y = polar(q, a, 1.0 + ln * u)
        puff(cv, (max(1.6 * w + 2.0, x + 0.9 * w * u * math.sin(5 * u + seed + k)), y - 0.25 * ln * u * u), w * (0.55 + 0.75 * u), P.steam, max(0.0, 1.6 * (u - 0.5)), seed=seed + k)


def whistle(t, ln=8.0, w=1.8, only=None):
    """Steam out of the vents."""
    return lambda cv, g: [plume(cv, q, a, ln, (t + 0.37 * n) % 1.0, w, n + 1) for n, (q, a) in enumerate(g["vents"]) if only is None or n in only]


def leak(t, ks, ln=11.0, w=2.0, top=False):
    """Steam out of the joints `ks`, a ring that whistles: under the arch, where nothing hides it, or on its back (`top`)."""
    def f(cv, g):
        for k in ks:
            a = g["drums"][min(k, 5)][1] + (-PI / 2 if top else PI / 2) + 0.25 * (-1) ** k
            plume(cv, polar(g["joints"][k], a, RINGS[k] + 1.0), a, ln, (t + 0.3 * k) % 1.0, w, k + 3)
    return f


def dust(pts):
    """Puffs: (x, y, radius, age)."""
    return lambda cv, g: [puff(cv, (max(x, 1.55 * r + 2.0), y), r, P.steam, age, seed=k + 2) for k, (x, y, r, age) in enumerate(pts)]


def water(t, r=9.0, only=(3,), n=9, wide=0.95):
    """The condensate thrown out of the vents: fat drops on their arcs, `t` their flight."""
    def f(cv, g):
        cv.part(line=False)
        for k in only:
            q, a = g["vents"][k]
            for j in range(n):
                b = a + wide * (2 * j / (n - 1) - 1)
                d = r * t * (0.6 + 0.5 * ((j * 4) % n) / n)
                x, y = q[0] + math.cos(b) * d, q[1] + math.sin(b) * d + 7.0 * t * t
                tail = (x - 2.6 * math.cos(b), y - 2.6 * math.sin(b) - 3.0 * t)
                cv.tcapsule(tail, (x, y), 0.4, 1.35 - 0.5 * t, P.bare(P.glass), flat=T[1])
                cv.tdisc((x - 0.3, y - 0.3), 0.6, P.bare(P.glass), flat=T[0])
    return f


def beads(size):
    """Water that gathers on the lips of the vents."""
    def f(cv, g):
        cv.part(line=False)
        for n, (q, a) in enumerate(g["vents"]):
            for u in (-3.6, 0.4, 3.4)[n % 2:]:
                x, y = polar(q, a + PI / 2, u)
                cv.tcapsule((x, y), (x, y + size), 0.6, 0.6 + 0.25 * size, P.bare(P.verdigris), flat=T[1])
    return f


def chips(t, seed=1, n=6, r=9.0, a=-2.2, at=None, wide=0.7):
    """Hot metal thrown in thin streaks from the ground under the auger (or `at`, or its "tip"), `t` its flight: a bright head, a copper tail."""
    def f(cv, g):
        x0, y0 = (g["tip"][0] - 1.0, g["tip"][1] - 1.0) if at == "tip" else at or (g["tip"][0] - 1.0, 109.0)
        for k, z in enumerate(np.random.default_rng(seed).random(n)):
            b = a + wide * (2 * (k + 0.5) / n - 1)
            path = [(x0 + math.cos(b) * d, y0 + math.sin(b) * d + 0.4 * d * d / r) for d in (r * max(0.15, t - e) * (0.6 + 0.6 * z) for e in (0.0, 0.08, 0.3))]
            if path[0][1] > 109.0 or not 2 < path[0][0] < 157:  # fallen, or gone
                continue
            cv.part(line=False)
            cv.tcapsule(path[2], path[0], 0.35, 0.5, P.bare(P.copper), flat=T[1])
            cv.tcapsule(path[1], path[0], 0.5, 0.6, P.bare(P.copper), flat=T[0])
    return f


def spit(n):
    """A hot chip out of the vent `n`."""
    def f(cv, g):
        q, a = g["vents"][n]
        cv.part(line=False)
        for d, m in ((4.5, P.bare(P.copper)), (7.5, P.steam)):  # white hot, then copper
            cv.tdisc(polar(q, a, d), 0.8, m, flat=T[0])
    return f


def wisps(age, pts=((24, 84), (47, 78), (72, 72), (94, 75), (112, 72), (140, 84))):
    """The last steam of the dead worm, rising."""
    return lambda cv, g: [puff(cv, (x + 2 * math.sin(k + 3 * age), y + 16 - 26 * age), 6.0 - (k % 2), P.steam, age, seed=k + 5)
                          for k, (x, y) in enumerate(pts)]


class VerConduits:
    ID = "ver_conduits"
    REGION = "conduits"
    W, H = 160, 112
    BOX = (20, 68, 140, 112)

    # ------------------------------------------------------------------ the skeleton
    def bones(self, p):
        js = []
        for k, (x, y, w, s) in enumerate(JOINTS):
            js.append((x + p.tx * (1 - s) + p.hx * s, y - p.arch * w - p.th * (1 - s) ** 2 + p.hy * s ** 3 + p.wave[k]))
        a, b = js[3], js[4]  # the glass is stiff
        c, (ux, uy) = lerp2(a, b, 0.5), unit(a, b)
        js[3], js[4] = [(c[0] + s * GLASS * ux, c[1] + s * GLASS * uy) for s in (-1, 1)]
        drums = [(lerp2(a, b, 0.5), math.atan2(b[1] - a[1], b[0] - a[0]), math.hypot(b[0] - a[0], b[1] - a[1]) / 2)
                 for a, b in zip(js[:-1], js[1:])]
        if p.down:
            drums = [(lerp2(c, d[:2], p.down), a + (d[2] - a) * p.down, h) for (c, a, h), d in zip(drums, DOWN)]
            drums = [(rest(c, a, r + 0.3, h), a, h) for (c, a, h), r in zip(drums, RADII)]
            js = [polar(drums[0][0], drums[0][1], -drums[0][2])] + [lerp2(d[0], e[0], 0.5) for d, e in zip(drums[:-1], drums[1:])] + \
                [polar(drums[5][0], drums[5][1], drums[5][2])]
        return js, drums

    # ------------------------------------------------------------------ the pieces
    def vents(self, cv, p, drums):
        tips = []
        cv.tag = "cheminées"
        for n, (k, ln) in enumerate(VENTS):
            c, a, _ = drums[k]
            r = RADII[k] + 0.5 * p.fat[k + 1]
            stand = a - PI / 2 + 0.10 * (n - 2) * p.up
            ang = stand - (0.87 + p.lay) * (1 - p.up) + p.sway * (0.5 + 0.25 * (n % 2))
            base = polar(c, a - PI / 2, r - 3.5)
            ln += 3.5 - p.kick
            neck, end = polar(base, ang, ln - 4.5), polar(base, ang, ln)
            m = P.verdigris if k % 2 else P.copper
            pipe(cv, [base, neck], 3.0, m)
            bell(cv, neck, end, 3.0, 4.6 + p.vent, m, P.hole, lip=P.copper, depth=0.42)
            tips.append((end, ang))
        return tips

    def flesh(self, cv, js, drums, p):
        """The worm itself, soft and creased, bulging under each of its sleeves."""
        cv.tag = "corps"
        cv.part()
        cv.tchain([lerp2(js[0], CUP, 0.3)] + js, [8.0] + [r - 2.0 for r in (11, 13.2, 14.4, 14.8, 14.8, 13.6, 12)], P.flesh, flat=T[3])
        for k, (c, a, h) in enumerate(drums):
            r = RADII[k] + p.fat[k + 1]
            ry = 7.0 + 0.6 * p.fat[k + 1] - 2.5 * p.down  # fallen, it lies flat
            q = polar(c, a + PI / 2, r - 2.4 - 2.2 * p.down)
            cv.part()
            mask = cv.tellipse(q, h + 1.0, ry, P.flesh, ang=a, bias=0.26)
            for u in (-0.45, 0.1, 0.6):
                cv.tcapsule(polar(q, a, u * h), polar(polar(q, a, (u + 0.12) * h), a + PI / 2, ry), 0.5, 0.5, P.flesh, flat=T[3], decal=True, clip=mask)

    def tail(self, cv, js, p):
        cv.tag = "queue"
        w = (CUP[0] + p.tx, CUP[1] - p.th)
        a = PI / 2 + p.ta
        mid = polar(w, a, -1.0)
        r = 9.8 + 0.6 * p.fat[0]
        pts = [js[0], lerp2(js[0], mid, 0.4), lerp2(js[0], mid, 0.75), mid]
        pipe(cv, pts, [r + 0.6, r + 0.6, r, r - 0.8], P.copper)
        rivets(cv, [(pts[1][0] - 3.5, pts[1][1] - 0.5)], 1, P.copper, r=1.0)
        for u, rr in ((0.6, 9.0), (2.8, 8.4)):  # a gaiter of leather, soft
            flange(cv, polar(w, a, u), a, rr, P.hide, w=2.2)
        foot = polar(w, a, 8.6)
        if p.cup > 0:
            bell(cv, polar(w, a, 4.0), foot, 7.6, 11.0 + p.cup, P.copper, P.hole, depth=0.14 + 0.16 * p.cup, flare=1.6)
        else:
            pipe(cv, [polar(w, a, u) for u in (4.0, 5.6, 7.2, 9.0)], [7.4, 8.4, 10.0, 11.4], P.copper)
            flange(cv, polar(w, a, 8.0), a, 11.8, P.rust, w=1.9)

    def sleeve(self, cv, k, drum, p):
        c, a, h = drum
        h = h - 2.0 + (1.6 if p.burst or p.down else 0.0) - p.gap
        if p.twist:
            c = polar(c, a + PI / 2, p.twist * (-1) ** k)
        m = {0: P.iron, 4: P.verdigris}.get(k, P.copper)
        cv.tag = "corps"
        q0, q1 = polar(c, a, -h), polar(c, a, h)
        mask = drum_pipe(cv, q0, q1, RADII[k] + p.fat[k + 1], m, k, p.wring * (-1) ** k)
        if p.gap:  # empty, now
            r, end = RADII[k] - 0.6, polar(q1, a, -0.6)
            cv.part()
            cv.tellipse(end, 3.4, r, m, ang=a, flat=T[1])
            cv.tellipse(end, 2.3, r - 1.4, P.hole, ang=a, flat=T[2])
            cv.tellipse(polar(end, a, 0.6), 1.3, r - 4.0, P.hole, ang=a, flat=T[3])
        if k == 1:
            stain(cv, mask, polar(c, a + 1.2, 9.0), 4.0, P.rust, seed=4)
            lichen(cv, mask, polar(c, a - 0.9, 5.5), 2.6, P.lichen, P.copper, seed=2)
        if k == 0:
            lichen(cv, mask, polar(c, a + 1.9, 6.5), 3.0, P.lichen, P.copper, seed=5)
        if k == 5:
            lichen(cv, mask, polar(c, a + 1.5, 7.0), 2.6, P.lichen, seed=3)
            stain(cv, mask, polar(c, a - 0.4, 6.0), 3.0, P.rust, seed=9)

    def ring(self, cv, k, js, drums, p):
        cv.tag = "anneaux"
        a, c = (drums[k][1] + (drums[k - 1][1] if k else drums[0][1] - 0.2)) / 2, js[k]
        if p.burst:
            c = polar(c, a - PI / 2, p.burst)
            a += 0.05 * p.burst * (-1) ** k
        if p.down:
            c, a = lerp2(c, LOOSE[k][:2], p.down), a + (LOOSE[k][2] - a) * p.down
            c = rest(c, a, RINGS[k], 2.5)
        r = RINGS[k] + 0.4 * (p.fat[k] + p.fat[k + 1])
        if k not in (3, 4) and not p.burst:  # its patina, run down the sleeve on each side
            side = 1 if k in (0, 5) else -1
            q = polar(polar(c, a, 4.0 * side), a + PI / 2, -0.15 * side * r)
            drip(cv, q, 7.0, P.verdigris, n=2, w=1.5, seed=k + 3)
            drip(cv, q, 5.0, P.verdigris, n=1, w=1.0, tone=1)
        flange(cv, c, a, r, P.iron, w=5.0, bolts=4, turn=p.spin)
        if p.hot:
            for j in range(4):
                v = -math.cos(PI * ((j + 0.5 + p.spin * 4) / 4 % 1.0))
                rivets(cv, [polar(c, a + PI / 2, v * (r - 0.9))], 1, P.steel, r=1.0)

    def heart(self, cv, drums, p):
        cv.tag = "cœur"
        c, a, h = drums[3]
        h -= 2.4
        r = RADII[3] + 0.6 * p.fat[4]
        mask = drum(cv, polar(c, a, -h), polar(c, a, h), r, P.pilot, pulse=p.glow, w=p.fw, h=p.fh, lean=p.lean, crack=p.crack)
        if p.glow >= 1:
            self.blaze(cv, mask, c, a, h, r, p.lean)

    def blaze(self, cv, mask, c, a, h, r, lean):
        """The glass about to give way: a white flame that fills it, paler and paler light round it, never a flat white pane."""
        (x, y), k = cv.T(c), cv._r(1.0)
        ca, sa = math.cos(a + cv.t_rot), math.sin(a + cv.t_rot)
        u, v = ((cv.px - x) * ca + (cv.py - y) * sa) / k, ((cv.py - y) * ca - (cv.px - x) * sa) / k

        def box(d, q):  # inside the pane drawn in by `d`, its corners rounded by `q`
            return np.hypot(np.maximum(np.abs(u) - h + d + q, 0), np.maximum(np.abs(v) - r + d + q, 0)) <= q
        cv.part(line=False)
        cv.put(mask, T[2], P.pilot)
        cv.put(mask & box(1.0, 5.0), T[1], P.glass)
        cv.put(mask & box(3.0, 6.0), T[1], P.pilot)
        flame(cv, (c[0], c[1] + r - 2.0), 19.0, 2 * r - 2.5, P.pilot, 1.0, lean, clip=mask)
        cv.part(line=False)
        bars = mask & (np.abs(np.abs(u) - 0.72 * h) <= 1)  # the cage, eaten by the light half way up
        cv.put(bars & (np.abs(v) > 0.35 * r), T[0], P.iron)
        cv.put(bars & (np.abs(v) > 0.75 * r), T[1], P.iron)
        slant = np.abs(u + 0.26 * h + 0.45 * (v + 0.55 * r)) < 1.5
        cv.put(mask & slant & (np.abs(v + 0.6 * r) < 0.27 * r), T[0], P.pilot)

    def head(self, cv, js, p):
        """The bell: the auger in its mouth, a visor over two portholes, two shutters for a jaw."""
        cv.tag = "tête"
        c = (HEAD[0] + p.hx, HEAD[1] + p.hy)
        a = p.ha
        at = frame(c, a)
        ck = p.cheek
        shutter(cv, at(8.0, 9.0), a, 0.42 + 0.95 * p.jaw, 10.0, 5.0, P.far(P.rust), 0.5)  # the far shutter
        pipe(cv, [js[6], at(-8.0, 0.0)], (11.8, 12.4), P.flesh)
        # the skull
        cv.part()
        for (u, v, rx, ry) in ((-2.0, 0.0, 12.6 + ck, 13.8 + ck), (4.0, 1.0, 11.0 + ck, 12.2 + ck)):
            cv.tellipse(at(u, v), rx, ry, P.iron, ang=a, bias=-0.06)
        cv.part()
        cv.tellipse(at(-1.0, 9.0), 10.6 + ck, 4.8 + ck, P.far(P.iron), ang=a + 0.06)  # its chin
        rivets(cv, [at(-8.5, 8.0), at(2.0, 10.4)], 3, P.iron, r=0.5)
        for u, v, r in ((7.0, -1.4, 2.5), (-2.5, -1.4, 3.0)):
            q = at(u, v)
            cv.part()
            cv.tdisc(q, r + 1.2, P.iron, flat=T[3])
            eye(cv, q, r, P.eye, open=p.eye, look=p.look, lid=P.iron, frown=p.frown)
        # the visor
        top, low = (at(-13.0, -7.0), at(-8.0, -11.2), at(1.0, -10.6), at(12.5, -4.0)), (at(12.0, -1.4), at(1.0, -5.4), at(-7.0, -6.8), at(-12.8, -4.0))
        cv.part()
        cv.tpoly(list(top + low), P.copper, flat=T[2])
        cv.tpoly(list(top) + [at(12.2, -2.8), at(1.0, -8.4), at(-7.5, -9.2), at(-12.9, -5.6)], P.copper, flat=T[1], decal=True)
        for q0, q1 in zip(top[1:3], top[2:]):
            cv.tline((q0[0], q0[1] + 0.6), (q1[0], q1[1] + 0.6), P.copper, T[0], decal=True)
        # the horn of its mouth, the auger that bores out of it (or is drawn in)
        r = 9.6 + ck + 0.35 * p.mouth
        mouth = at(14.6, 1.2)
        _, inside = bell(cv, at(10.0, 1.2), mouth, 8.8 + ck, r, P.copper, P.hole, depth=0.24 + 0.05 * p.mouth, rim=1.4)
        if p.throat:
            cv.put(inside, T[2] if p.throat < 2 else T[1], P.pilot if p.throat < 2 else P.glass, decal=True)
            cv.tellipse(mouth, r * (0.24 + 0.05 * p.mouth) - 2.4, r - 3.4, P.pilot, ang=a, flat=T[p.throat < 2], decal=True, clip=inside)
        ln = 15.5 - p.ret
        base, lie = (at(14.6, 1.2), a) if not p.roll else (lerp2(at(14.6, 1.2), (140.0, 102.6), p.roll), a + (0.14 - a) * p.roll)
        tip = polar(base, lie, ln)
        if not p.throat:
            auger(cv, base, lie, ln, 8.2 * (ln / 15.5) ** 0.85, P.steel, turn=p.turn, threads=3 * ln / 15.5, tip=2.0, back=P.iron)
        shutter(cv, at(2.0, 11.0), a, 0.02 + 0.85 * p.jaw, 13.0, 5.0, P.rust, 0.55)  # the near shutter
        return tip, mouth

    # ------------------------------------------------------------------ one frame
    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
        js, drums = self.bones(p)
        tips = self.vents(cv, p, drums)
        self.flesh(cv, js, drums, p)
        self.tail(cv, js, p)
        for k in (0, 1, 2, 4, 5):
            self.sleeve(cv, k, drums[k], p)
        for k in range(6):
            self.ring(cv, k, js, drums, p)
        self.heart(cv, drums, p)
        tip, mouth = self.head(cv, js, p)
        img = fade(heavy(finish(cv, 2)), p.ghost)
        places = dict(vents=tips, tip=tip, mouth=mouth, joints=js, drums=drums)
        for calls, k in ((p.air, 0.8), (p.fx, 1.0)):
            if calls:
                st = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
                for f in calls:
                    f(st, places)
                img = over(img, fade(finish(st), k))
        return img

    # ------------------------------------------------------------------ the clips
    def clips(self):
        F = lambda **kw: self.draw(VPose(**kw))  # noqa: E731

        def seq(*frames, **base):  # the frames of a clip: each what it changes in `base`
            return [F(**{**base, **f}) for f in frames]

        def bump(at, amp=1.0, wide=0.8):  # a swelling at the drum `at` (0: S1 .. 6: S7)
            return tuple(amp * max(0.0, 1 - abs(k - at) / (1 + wide)) for k in range(7))
        idle = [F(fat=bump(i, 1.9, 0.7), wave=tuple(-v for v in bump(i, 1.4, 0.7)), fw=12 + (i in (1, 2, 3)), fh=(14, 15, 16, 15, 14, 13, 13, 14)[i],
                  glow=0.25 if i in (1, 2, 3) else 0.0, arch=(0, .5, 1.2, 1.6, 1.6, 1, .4, 0)[i], sway=0.15 * sway(i, 8), lean=1.2 * sway(i, 8, 0.25),
                  hy=(0, 0, -.4, -1, -1.6, -2, -1.4, -.4)[i], ha=(0, .01, .02, .0, -.03, -.06, -.05, -.02)[i], jaw=(0, 0, 0, .05, .15, .3, .2, .05)[i],
                  eye=0.0 if i == 6 else 0.85, look=(0.7, 0.4) if i < 4 else (0.9, 0.1),
                  air=[whistle((i - 3) / 5, 10.0, 2.0, (3,))] if 3 <= i <= 5 else ()) for i in range(8)]
        walk = [F(tx=(-2, 0, 4, 7.5, 7, 4, 1, -1)[i], hx=(3, 1, -1.5, -4, -5, -3, 0, 2.5)[i], arch=(0, 3, 7, 10, 9.5, 7, 3.5, 1)[i],
                  th=(0, 2.5, 3, 1, 0, 0, 0, 0)[i], ta=(0, .14, .1, 0, 0, 0, 0, 0)[i], hy=(0, 0, 0, 0, -2.5, -4, -3, -.5)[i],
                  ha=(.02, 0, .02, .05, -.04, -.12, -.06, 0)[i], fat=bump(i * 7 / 8, 1.6), sway=0.16 * sway(i, 8), lean=-2.0 * sway(i, 8),
                  jaw=0.2 * (i in (5, 6)), up=0.1 * (i in (3, 4)),
                  air=[dust(((8, 107, 3.6, 0.2), (33, 107, 3.4, 0.3)))] if i == 4 else [dust(((8, 105, 3.6, 0.6), (35, 105, 3.4, 0.65)))] if i == 5 else
                  [dust(((112, 107, 3.4, 0.25), (143, 107, 3.4, 0.25)))] if i == 0 else [dust(((110, 105, 3.4, 0.6), (146, 105, 3.4, 0.6)))] if i == 1 else ())
                for i in range(8)]
        tr = lambda i, n=6: tremble(i, n, last=1)  # noqa: E731
        # the condensate climbs from the head to the vents, and spurts
        tele = seq(
            dict(arch=-2, up=0.15, hy=0.5),
            dict(arch=-1.5, up=0.5, glow=0.3, fat=bump(6, 1.6), ha=0.04),
            dict(arch=0, up=0.9, glow=0.5, fw=16, fh=16, fat=bump(6, 2.4), ha=0.06),
            dict(arch=1, up=1, glow=0.75, fw=18, fh=19, fat=bump(5, 2.8), air=[leak(0.2, (4, 5))]),
            dict(arch=1.5, up=1, glow=0.75, fw=20, fh=20, vent=0.6, fat=bump(4, 2.6), fx=[beads(1.0)], air=[leak(0.6, (2, 3))]),
            dict(arch=2, up=1, glow=1.0, vent=1.0, fat=bump(3, 2.4, 1.6), dx=tr(5), fx=[beads(2.2)], air=[leak(0.9, (1, 2, 5))]),
            eye=0.72, frown=0.7)
        atk = seq(
            dict(arch=-4, up=1, glow=1.0, vent=1.4, kick=2, jaw=0.4, air=[whistle(0.0, 9, 3.4, (3,))], fx=[water(0.5, 20), water(0.45, 12, (0, 1, 2, 4), 5, 0.7)]),
            dict(arch=-5, up=1, glow=0.75, vent=1.0, kick=4, jaw=0.5, air=[whistle(0.15, 13, 3.6, (3,)), whistle(0.2, 8, 2.2, (0, 1, 2, 4))], fx=[water(0.85, 24), water(0.8, 15, (0, 1, 2, 4), 5, 0.8)]),
            dict(arch=1, up=0.95, glow=0.75, vent=0.4, kick=1, air=[whistle(0.35, 13, 2.8, (3,)), whistle(0.4, 9, 2.0, (0, 1, 2, 4))], fx=[water(1.2, 23, n=7)]),
            dict(arch=3, up=0.8, glow=0.5, fw=15, fh=16, air=[whistle(0.6, 11, 2.2)]),
            dict(arch=1.5, up=0.45, glow=0.25, fw=13, fh=15, air=[whistle(0.8, 9, 1.8, (1, 2, 3))]),
            dict(arch=0, up=0.12))
        # the auger: it gathers itself, digs, is thrown forward at full length
        tta = seq(
            dict(hx=-1, hy=1, ha=0.10, up=0.2),
            dict(hx=-5, tx=-1.5, hy=1, ha=0.08, arch=2, up=0.55, glow=0.3, lean=1),
            dict(hx=-9, tx=-2.5, hy=0.6, ha=0.05, arch=6, up=0.95, glow=0.5, fw=16, fh=17),
            dict(hx=-9.5, tx=-2.5, hy=0.6, ha=0.05, arch=6.5, up=1, glow=0.75, fw=18, fh=19, turn=0.2, jaw=0.4, air=[leak(0.2, (1, 4))]),
            dict(hx=-10, tx=-2.5, hy=0.6, ha=0.05, arch=7, up=1, glow=0.75, fw=20, fh=20, turn=0.5, jaw=0.6, fx=[chips(0.6, 2, 4, 20, -1.3, None, 0.8)], air=[leak(0.6, (1, 3, 5))]),
            dict(hx=-10, tx=-2.5, hy=0.6, ha=0.05, arch=7, up=1, glow=1.0, turn=0.85, jaw=0.7, dx=tr(5), fx=[chips(0.9, 5, 5, 22, -1.4, None, 0.8)],
                 air=[leak(0.9, (1, 2, 3, 5))]), eye=0.7, frown=0.8, look=(1.0, 0.2))
        tar = [F(arch=-12, hx=2.5, tx=-1.0, hy=0.0, ha=0.03 * (-1) ** i, turn=i / 3, jaw=0.45 + 0.15 * (i % 2), up=0.0, lay=0.24, sway=0.10 * sway(i, 6), lean=-6.0 - (i % 2),
                 glow=0.75 if i > 1 else 0.5, fw=17, fh=16, wave=tuple(0.9 * math.sin(TAU * (i / 6 + k / 5)) - (2.6, 1.6, 0.6, 0, 0, 0, 0)[k] for k in range(7)), spin=i / 12, eye=0.7, frown=0.8, look=(1.0, 0.2),
                 fx=[chips(0.42 + 0.22 * (i % 3), 3, 5, 40, -2.15, "tip", 0.6), chips(0.42 + 0.22 * ((i + 1) % 3), 7, 3, 16, -2.3, None, 0.8)],
                 air=[dust([(9 + 26 * j - 3 * ((j + i / 6) % 1), 108 - 7 * ((j + i / 6) % 1), 3.8, (j + i / 6) % 1) for j in (0, 0.4, 0.75)]), leak(i / 6, (1, 3, 5), 9, 2.0, True)])
               for i in range(6)]
        # the main purged: the auger drawn in, the head follows its jet upwards
        tpu = seq(
            dict(jaw=0.45, up=0.2, hy=-0.5),
            dict(jaw=0.75, ret=5, mouth=1.5, up=0.55, glow=0.3, hy=-1, ha=0.04),
            dict(jaw=1, ret=9.5, mouth=4, up=0.95, glow=0.5, fw=16, fh=17, hy=-2.8, ha=0.08),
            dict(jaw=1, ret=10, mouth=4.5, cheek=1.5, up=1, glow=0.75, fw=18, fh=19, fat=bump(5, 2.0, 1.2), hy=-3.6, ha=0.10, air=[leak(0.2, (2, 5))]),
            dict(jaw=1.1, ret=10.5, mouth=4.8, cheek=2, throat=1, up=1, glow=0.75, fw=20, fh=20, fat=bump(5.4, 2.6, 1.2), hy=-4, ha=0.12, air=[leak(0.6, (1, 2, 5))]),
            dict(jaw=1.2, ret=11, mouth=5, cheek=2, throat=2, up=1, glow=1.0, fat=bump(5.6, 2.6, 1.4), hy=-4, ha=0.12, dx=tr(5), air=[leak(0.9, (1, 2, 4, 5))]),
            eye=0.72, frown=0.7, look=(1.0, 0.5))

        def collar(t):  # the steam that rolls back round the mouth
            def f(cv, g):
                x, y = g["mouth"]
                for k, a in enumerate((-2.1, -1.35, 1.35, 2.1)):
                    d = 9.5 + 4.0 * ((t + 0.5 * (k % 2)) % 1.0)
                    puff(cv, polar((x - 1.0, y), a, d), 4.6, P.steam, 0.55 * ((t + 0.5 * (k % 2)) % 1.0), seed=k + 4)
            return f
        pur = [F(jaw=1.2 - 0.05 * i, ret=11, mouth=5 - 0.3 * i, cheek=1.6 - 0.25 * i, throat=2 if i < 5 else 1, up=(1, 1, 1, .95, .85, .7)[i],
                 hx=1 + 0.2 * i, hy=(-4, -5, -6.5, -8, -9.2, -10)[i], ha=(.16, .08, .0, -.08, -.14, -.18)[i], arch=(0, -.5, -1, -1, -1.5, -1.5)[i],
                 glow=(1.0, 1.0, 0.75, 0.75, 0.5, 0.5)[i], fat=tuple(-1.2 if k < i + 1 else 1.0 for k in range(7)), eye=0.7, frown=0.8, look=(1.0, 0.5 - 0.2 * i),
                 dx=-1 if i == 0 else 0, air=[collar(i * 0.35)] + ([leak(i / 6, (1, 2, 5)[:1 + i // 2])] if i < 4 else [])) for i in range(6)]
        # the floor's valves: the tail raised, slammed down
        tso = seq(
            dict(th=2, ta=0.06, tx=0.5, up=0.2),
            dict(th=6, ta=0.20, tx=2, cup=0.6, up=0.55, glow=0.3),
            dict(th=12, ta=0.36, tx=3.5, cup=1.2, up=0.95, glow=0.5, fw=16, fh=17),
            dict(th=16, ta=0.50, tx=5, cup=1.8, up=1, glow=0.75, fw=18, fh=19, air=[leak(0.2, (2, 5))]),
            dict(th=16.5, ta=0.54, tx=5.5, cup=2.6, up=1, glow=0.75, fw=20, fh=20, air=[leak(0.6, (2, 4, 5))]),
            dict(th=16.5, ta=0.54, tx=5.5, cup=2.6, up=1, glow=1.0, dx=tr(5), air=[leak(0.9, (1, 2, 4, 5))]), eye=0.72, frown=0.7, look=(0.7, 0.6))
        slam = lambda t: dust([(x + s * (12 + 9 * t) - 7 * (s < 0) * t, 106 - 7 * t - 3 * j, 6.4 - 1.6 * j, min(0.95, t + 0.1 * j)) for x, s in ((18, -1), (18, 1), (24, 1)) for j in (0, 1)])  # noqa: E731
        sou = seq(
            dict(fat=(2.5, 0, 0, 0, 0, 0, 0), ta=-0.02, up=1, glow=1.0, arch=-2, air=[slam(0.05)], fx=[chips(0.7, 4, 6, 20, -0.6, (34, 109))]),
            dict(fat=(1.2, 1, 0, 0, 0, 0, 0), wave=(-3, -3, 0, 0, 0, 0, 0), up=0.9, glow=0.75, air=[slam(0.22)]),
            dict(wave=(-1, -2.5, -3.5, -2, 0, 0, 0), fat=bump(2, 1.2), up=0.75, glow=0.5, fw=15, fh=16, air=[slam(0.42)]),
            dict(wave=(0, 0, -1, -3, -3.5, -2, 0), fat=bump(4, 1.2), up=0.5, glow=0.25, fw=13, fh=15, air=[slam(0.62)]),
            dict(wave=(0, 0, 0, 0, -1, -2.5, -2), fat=bump(6, 1.2), up=0.25, hy=-2, ha=-0.05, jaw=0.3, air=[slam(0.8)]),
            dict(up=0.08))
        # the great twist: it coils up, its rings turn
        tvr = seq(
            dict(tx=3, hx=-3, arch=4, up=0.2, ha=0.04),
            dict(tx=6, hx=-7, arch=8, up=0.6, glow=0.3, ha=0.08),
            dict(tx=8.5, hx=-10, arch=12, up=0.95, glow=0.5, fw=16, fh=17, ha=0.10),
            dict(tx=8.5, hx=-10, arch=12, up=1, glow=0.75, fw=18, fh=19, ha=0.10, spin=1 / 24, wring=0.12, air=[leak(0.2, (1, 5))]),
            dict(tx=9, hx=-10.5, arch=12.5, up=1, glow=0.75, fw=20, fh=20, ha=0.10, spin=1 / 10, wring=0.3, air=[leak(0.6, (1, 2, 5))]),
            dict(tx=9, hx=-10.5, arch=12.5, up=1, glow=1.0, ha=0.10, spin=1 / 6, wring=0.5, hot=True, dx=tr(5), air=[leak(0.9, (1, 5))]),
            eye=0.72, frown=0.7)
        vri = [F(tx=8.5, hx=-10, arch=12 + 0.7 * sway(i, 6), up=1, glow=0.75 if i > 1 else 1.0, fw=20, fh=20, lean=2.5 * sway(i, 6), ha=0.08 + 0.05 * sway(i, 6), spin=i / 12, wring=i / 6,
                 twist=1.4 * sway(i, 6, 0.1), hot=i % 2 == 0, sway=0.10 * sway(i, 6, 0.3), vent=0.4, turn=i / 6, jaw=0.4, eye=0.7, frown=0.8, fx=[spit(i % 5), spit((i + 3) % 5)],
                 air=[leak(i / 6, (1, 2, 5), 12.0, 2.2)]) for i in range(6)]
        # the countercurrent: it fills, then blows through its five vents
        full = lambda n, amp: tuple(amp * (1 if 1 <= k <= n else 0.3) for k in range(7))  # noqa: E731
        tsf = seq(
            dict(hy=-4, ha=-0.10, jaw=0.3, up=0.2),
            dict(hy=-4.5, ha=-0.12, jaw=0.5, up=0.55, glow=0.3, fat=full(2, 3.0)),
            dict(hy=-5, ha=-0.12, jaw=0.6, up=0.95, glow=0.5, fw=16, fh=17, fat=full(4, 3.4), arch=1),
            dict(hy=-5, ha=-0.14, jaw=0.7, up=1, glow=0.75, fw=18, fh=19, fat=full(5, 3.8), arch=2, air=[leak(0.2, (1, 5))]),
            dict(hy=-5, ha=-0.14, jaw=0.7, up=1, vent=2, glow=0.75, fw=20, fh=20, fat=full(5, 3.8), arch=2, air=[whistle(0.5, 7, 1.6)]),
            dict(hy=-5, ha=-0.14, jaw=0.8, up=1, vent=2, glow=1.0, fat=full(5, 3.8), arch=2, dx=tr(5), air=[whistle(0.9, 9, 1.9)]), eye=0.72, frown=0.7)
        sfl = [F(hy=-4 - 0.6 * sway(i, 6), ha=-0.12, jaw=0.95 + 0.1 * (i % 2), hx=1, up=1, vent=2, kick=0.8 * (i % 2), glow=0.75 if i > 1 else 1.0, fw=20, fh=20, eye=0.7, frown=0.8,
                 fat=tuple(1.0 + 1.2 * math.cos(TAU * (i / 6 - k / 7)) for k in range(7)), arch=1 + sway(i, 6, 0.25), sway=0.06 * sway(i, 6),
                 air=[whistle(i / 6, 20.0, 4.0), leak(i / 6, (1, 5))]) for i in range(6)]
        roar = seq(
            dict(hx=-3, hy=1, ha=0.10, arch=-3, up=0.3, eye=0.5),
            dict(hx=-5, hy=1.2, ha=0.14, arch=-5, up=0.6, glow=0.5, eye=0.5),
            dict(hy=-9, ha=-0.22, arch=3, jaw=1.0, up=1, glow=0.75, turn=0.3, vent=1, fw=18, fh=19, air=[whistle(0.1, 11, 2.4)]),
            dict(hy=-14, ha=-0.36, arch=4, jaw=1.3, up=1, glow=1.0, turn=0.6, vent=1.6, air=[whistle(0.35, 17, 3.4), leak(0.2, (1, 2, 4, 5))]),
            dict(hy=-13.5, ha=-0.33, arch=4, jaw=1.2, up=1, glow=1.0, turn=0.9, vent=1.6, dx=-1, air=[whistle(0.6, 18, 3.6), leak(0.5, (1, 2, 4, 5))]),
            dict(hy=-14, ha=-0.36, arch=4, jaw=1.3, up=1, glow=1.0, turn=1.2, vent=1.6, air=[whistle(0.85, 17, 3.4), leak(0.8, (1, 2, 4, 5))]),
            dict(hy=-7, ha=-0.16, arch=2, jaw=0.6, up=0.7, glow=0.5, turn=1.35, fw=15, fh=16, air=[whistle(0.95, 11, 2.2)]),
            dict(hy=-2, ha=-0.03, jaw=0.2, up=0.25, glow=0.25), eye=0.7, frown=0.8, look=(0.9, -0.2))
        hurt = [flash(F(dx=-1, glow=-0.5, fw=10, fh=8, eye=0.0, up=0.25, arch=-1.5, hy=-1), 0.5), F(fw=10, fh=8, eye=0.5, up=0.1, arch=-0.5)]
        dead = dict(glow=-1.0, eye=0.0)
        fall = dict(dead, burst=5, down=1.0, up=-0.45, hy=-2.0, ha=0.20, hx=1)
        death = [
            flash(F(hy=-6, ha=-0.16, jaw=0.8, up=0.8, glow=0.5, eye=0.5)),
            F(hy=-4, ha=-0.10, jaw=0.6, up=0.5, glow=0.25, crack=True, eye=0.5, air=[leak(0.4, (1, 4))]),
            F(**dead, crack=True, arch=-2, up=0.15, hy=-1, ha=0.02, jaw=0.4, air=[leak(0.8, (1, 2, 4, 5), 12, 2.6)]),
            F(**dead, crack=True, burst=7, arch=-4, up=0.0, jaw=0.5, ha=0.08, fx=[lambda cv, g: [sparks(cv, polar(q, -PI / 2, 19), -PI / 2, 0.5, P.bare(P.copper), n=3, r=8, seed=k + 1)
                                                                                      for k, q in enumerate(g["joints"][:6])]], air=[leak(0.15, (1, 2, 4, 5), 12, 2.4, True)]),
            F(**dead, crack=True, burst=5, arch=-14, down=0.45, up=-0.2, jaw=0.4, ha=0.12, hy=-1.0, air=[leak(0.45, (1, 2, 4, 5), 12, 2.4, True), dust(((8, 108, 4, 0.2), (150, 108, 4, 0.25)))]),
            F(**fall, crack=True, jaw=0.2, air=[wisps(0.45), dust(((5, 107, 4, 0.5), (76, 106, 4, 0.2), (152, 107, 4, 0.5)))]),
            F(**{**fall, "hx": -4.5, "ha": 0.26}, crack=True, jaw=0.2, gap=2.6, roll=1.0, air=[wisps(0.62), dust(((44, 104, 4, 0.4), (108, 104, 4, 0.4)))]),
            F(**{**fall, "hx": -4.5, "ha": 0.26}, crack=True, jaw=0.2, gap=2.6, roll=1.0, ghost=0.45, air=[wisps(0.78)])]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=9, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.10, 0.11, 0.12, 0.13, 0.14, 0.15]),
            clip("attack", atk, durations=[0.04, 0.05, 0.07, 0.09, 0.11, 0.12], events=[(0, "fire")]),
            clip("telegraph_tariere", tta, durations=[0.11, 0.12, 0.13, 0.14, 0.15, 0.15]),
            clip("tariere", tar, fps=18, loop=True),
            clip("telegraph_purge", tpu, durations=[0.12, 0.13, 0.14, 0.15, 0.15, 0.16]),
            clip("purge", pur, durations=[0.08, 0.16, 0.17, 0.17, 0.16, 0.16], events=[(0, "fire")]),
            clip("telegraph_soupapes", tso, durations=[0.12, 0.13, 0.14, 0.15, 0.15, 0.16]),
            clip("soupapes", sou, durations=[0.04, 0.05, 0.07, 0.09, 0.11, 0.12], events=[(0, "hit")]),
            clip("telegraph_vrille", tvr, durations=[0.13, 0.14, 0.15, 0.15, 0.16, 0.17]),
            clip("vrille", vri, fps=15, loop=True),
            clip("telegraph_souffle", tsf, durations=[0.13, 0.14, 0.15, 0.15, 0.16, 0.17]),
            clip("souffle", sfl, fps=12, loop=True),
            clip("roar", roar, fps=9),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=10)]


emit(VerConduits, __name__)
