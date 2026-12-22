"""Outremonde, les Racines suspendues: the Lumignon (32x40, box 14x24), a pitcher plant full of glowing sap under
a leaf hood. It never moves: its bubbles of sap rise faster and faster above it.

    python3 tools/assetgen/characters/outremonde_lumignon.py [--assets DIR] [--scale 4 --out DIR] [--contact FILE.png]

Useful points of the frame: the mouth's middle (16, 15), the bubbles leave at (18, 12), the heart (the belly's
window) is centred on (16, 28.5).
"""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
SKIN, HOOD, SAP = P.leaf, P.leaf, P.sap
CX, GROUND, TALL = 16.0, 39.0, 23.0  # the urn's axis, its base and its height (the neck's top is y 16)
# The urn's profile, from its base (t = 0) to the top of its neck (t = 1): (t, half width).
PT, PW = zip((0.0, 3.7), (0.09, 4.4), (0.16, 5.8), (0.22, 7.2), (0.28, 8.0), (0.41, 8.3), (0.55, 8.0), (0.63, 6.8),
             (0.72, 5.1), (0.8, 4.2), (1.0, 4.0))
RIBS = ((-0.86, 0.0), (-0.58, 0.0), (0.58, 0.0), (0.86, 0.0))  # four ribs: (u, slant), u = -1..1 across the urn


class LPose(Pose):
    DEFAULTS = dict(
        swell=0.0, bend=0.0, tall=1.0, wide=1.0, bump=0.0, bump_at=0.86, ribs=RIBS,  # the urn
        level=2.0, slope=0.0, bubs=(), glow=0, win=1.0, dead=0,  # the window: empty rows, tilt, bubbles, light 0..3.3
        mouth=0, lip=6.0, gape=False, dome=False,  # the mouth: glow 0..2, the lip's half width, the "O", a bubble
        hood=(-0.3, 12.0, 1.6), lidw=3.5, hinge=(0.0, 0.0), fan=0.0, loose=None,  # the hood: (angle, length, curl), its leaflets; fallen
        curl=0.0, tense=False, limp=0.0, wilt=0.0, ruffle=0.0,  # tendrils and rosette; the collar: 0 lying, 1 bristling
        fx=(), drip=0, puddle=0, heap=0)  # bubbles and drops in the air, the death


def dot(cv, x, y, m, tone, **kw):
    """One frame pixel, the one that holds (x, y); a round drop at xK."""
    return cv.disc((math.floor(x) + 0.5, math.floor(y) + 0.5), 0.48, m, flat=T[tone], **kw)


def bubble(cv, c, rx, ry, within=None):
    """A bubble of sap in the air: its ring is its outline."""
    cv.part(line=False)
    cv.ellipse(c, rx, ry, SAP, flat=T[2], within=within)
    if rx >= 2:
        cv.ellipse(c, rx - 1, ry - 1, SAP, flat=T[1], within=within)
        dot(cv, c[0] - rx * 0.45, c[1] - ry * 0.5, P.sap_green, 0)
    else:
        dot(cv, c[0], c[1], SAP, 0)


class Urn:
    """The pitcher's body: a lathe around a bending axis, lit as one volume."""

    def __init__(self, p):
        self.p, self.h, self.tt = p, TALL * p.tall, np.linspace(0, 1, 129)
        bell = lambda at, wd: np.exp(-((self.tt - at) / wd) ** 2)  # noqa: E731
        self.hw = np.interp(self.tt, PT, PW) * p.wide + p.swell * bell(0.42, 0.26) + 1.3 * p.bump * bell(p.bump_at, 0.07)
        self.sl = np.gradient(self.hw, self.tt * self.h)

    def cx(self, t):
        return CX + self.p.bend * t ** 1.6

    def at(self, t, u=0.0):
        """The frame point at height t (0 base .. 1 top) and u (-1..1) across."""
        return (self.cx(t) + u * float(np.interp(t, self.tt, self.hw)), GROUND - t * self.h)

    def lean(self):
        return math.atan(1.6 * self.p.bend / self.h)  # how much the top tilts

    def draw(self, cv):
        t = (GROUND - cv.py) / self.h
        tc = np.clip(t, 0, 1)
        w, sl, cx = np.interp(tc, self.tt, self.hw), np.interp(tc, self.tt, self.sl), self.cx(tc)
        u = (cv.px - cx) / w
        mask = (t >= 0) & (t <= 1) & (np.abs(u) <= 1)
        nz = np.sqrt(np.clip(1 - u * u, 0, 1))
        k = 1.0 / np.sqrt(u * u + sl * sl + nz * nz)
        cv.part()
        cv.put(mask, Canvas.light_from_normal(u * k, sl * k, nz * k).astype(np.float32), SKIN, -0.2)
        for u0, slant in self.p.ribs:  # one frame pixel wide, one tone darker than the skin under it
            rib = mask & (np.abs(cv.px - (cx + (u0 + slant * (tc - 0.5)) * w)) < 0.5) & (tc > 0.25) & (tc < 0.6)
            cv.inten[rib] = np.clip(cv.inten[rib] - 0.2, 0, 1)
        for ts, us in ((0.53, -0.72), (0.34, -0.72)):  # flecks, top left
            dot(cv, *self.at(ts, us), SKIN, 1, decal=True, clip=mask)
        return mask


def window(cv, c, p):
    """The heart: the belly's window on the sap. Rim, empty top, liquid, glint, bubbles."""
    rx, ry = 4.0 * p.win * p.wide, 4.5 * p.win * p.tall
    cv.part(line=False)
    if p.dead:  # out: the darkest amber
        cv.ellipse(c, rx, ry, SAP, flat=T[4], decal=True)
        cv.ellipse(c, rx - 1, ry - 1, SAP, flat=T[3], decal=True)
        if p.dead == 1:  # just burst: the last light runs out of it
            cv.ellipse((c[0] + 1, c[1] + 0.5), rx - 2, ry - 2.5, SAP, flat=T[1], decal=True)
        return
    g = p.glow
    lit = lambda px, py: (px - c[0]) + (py - c[1]) < 0  # noqa: E731  (the side of the light, top left)
    if g > 2:  # the halo on the skin: the heart swells
        cv.ellipse(c, rx + 1, ry + 1, SAP, flat=T[3], decal=True)
        if g >= 3:
            cv.ellipse(c, rx + 1, ry + 1, SAP, flat=T[2], decal=True, within=lit)
    cv.ellipse(c, rx, ry, SAP, flat=T[2], decal=True)
    if g == 1 or g >= 3:
        cv.ellipse(c, rx, ry, SAP, flat=T[1], decal=True, within=lit)
    inner = cv.ellipse(c, rx - 1, ry - 1, SAP, flat=T[3], decal=True)
    top = c[1] - (ry - 1) + p.level
    wet = lambda px, py: py >= top + p.slope * (px - c[0])  # noqa: E731
    cv.ellipse(c, rx - 1, ry - 1, SAP, flat=T[1], decal=True, within=wet)
    if g >= 2:  # it whitens from the middle
        k = 4.5 - g
        cv.ellipse(c, rx - k, ry - k, SAP, flat=T[0], decal=True, within=wet)
    else:  # the glint, larger on the frame of the pulse
        cv.ellipse((c[0] - 2 + 0.7 * g, top + (3 + g) / 2), 1.1 + 0.6 * g, 1.6 + 0.6 * g, SAP, flat=T[0], decal=True, clip=inner, within=wet)
    for bx, by in p.bubs:
        dot(cv, c[0] + bx, c[1] + by, SAP, 0 if g < 2 else 1, decal=True, clip=inner)


def mouth(cv, L, ang, p):
    """The pale lip seen from a little above, its bark underside, the dark opening and the glow of the sap in it."""
    cv.part()
    cv.ellipse((L[0], L[1] + 1.3), p.lip - 1.0, 1.6, P.bark, ang=ang, flat=T[0])
    cv.part(line=False)
    rim = cv.ellipse(L, p.lip, 2.0, P.seed, ang=ang, flat=T[1])
    cv.ellipse((L[0] - 0.8, L[1] - 0.8), p.lip - 0.3, 1.9, P.seed, ang=ang, flat=T[0], decal=True, clip=rim)
    if p.gape:  # the "O" of the spit
        c = (L[0], L[1] - 0.5)
        cv.ellipse(c, 5.1, 1.6, SAP, ang=ang, flat=T[2], decal=True)
        cv.ellipse(c, 4.1, 0.6, SKIN, ang=ang, flat=T[4], decal=True)
        return
    cv.ellipse(L, min(4.1, p.lip - 1.6), 1.2, SKIN, ang=ang, flat=T[4], decal=True)
    if p.dead == 2:  # no light left in it
        return
    low = lambda px, py: py >= L[1] + math.tan(ang) * (px - L[0])  # noqa: E731
    if p.mouth == 2:  # it shines
        cv.ellipse(L, 4.1, 1.2, SAP, ang=ang, flat=T[1], decal=True)
        cv.ellipse(L, 2.1, 1.2, SAP, ang=ang, flat=T[0], decal=True, within=low)
    else:
        cv.ellipse(L, 3.1, 1.2, SAP, ang=ang, flat=T[2 - p.mouth], decal=True, within=low)


def lid(cv, base, ang, ln, wd, curl, amber=True):
    """The hood: a broad leaf seen from the side, dark above, paler beneath where the sap lights it."""
    m, c, s = HOOD, math.cos(ang), math.sin(ang)

    def at(u, v):
        v += curl * (u / ln) ** 2 * ln * 0.3
        return (base[0] + c * u - s * v, base[1] + s * u + c * v)
    ts = [0.05] + [i / 8 for i in range(1, 8)]
    ws = [wd * math.sin(PI * t ** 0.6) ** 0.7 * (1.0 - 0.25 * t) * min(1.0, (4.5 * t) ** 0.6) for t in ts]  # round at the hinge, then a point
    top = [at(ln * t, -1.1 * w) for t, w in zip(ts, ws)]
    bot = [at(ln * t, 0.85 * w) for t, w in zip(ts, ws)]
    mid = [at(-1.3, 0)] + [at(ln * t, 0) for t in ts] + [at(ln, 0)]
    cv.part()
    cv.tpoly([mid[0]] + top + [mid[-1]] + bot[::-1], m, bevel=1.2, base=0.36)
    cv.tpoly(mid + bot[::-1], m, flat=T[2], decal=True)
    for a, b in zip(mid[:-2], mid[1:-1]):
        cv.tline(a, b, m, inten=T[4], decal=True)
    if amber:  # the sap's light on the edge near the mouth
        edge = [(t, 0.85 * float(np.interp(t, ts, ws))) for t in (0.26, 0.35, 0.44, 0.53, 0.62, 0.72)]
        cv.tpoly([at(ln * t, w - 0.1) for t, w in edge] + [at(ln * t, w - 1.3) for t, w in edge[-2:0:-1]], SAP, flat=T[2], decal=True)
    cv.tpoly([at(ln - 2.0, -0.9), at(ln + 0.4, -0.3), at(ln - 2.0, 0.7)], m, flat=T[1])  # the upturned tip
    return at(ln, 0)


def scale(cv, base, ang, ln, wd, curl=0.0, tone=2, shade=True):
    """One leaf of the plumage: two tones, light on its point, a deep gap (`shade`) between it and what it covers."""
    at = frame(base, ang)
    shape = lambda g: [at(-g, -wd * 0.8 - g), at(ln * 0.45, -wd - g), at(ln + 1.4 * g, curl), at(ln * 0.45, wd + g), at(-g, wd * 0.8 + g)]  # noqa: E731
    cv.part(line=not shade)
    if shade:
        cv.tpoly(shape(0.9), P.leaf, flat=T[4], decal=True)
    pts, (c, s) = shape(0), (math.cos(ang), math.sin(ang))
    cv.tpoly(pts, P.leaf, flat=T[tone])
    cv.tpoly(pts, P.leaf, flat=T[1], decal=True, within=lambda px, py: (px - base[0]) * c + (py - base[1]) * s >= 0.55 * ln)


def plumage(cv, U, p):
    """The two rows of three leaves on the urn: a calyx clasping its base, a collar on its shoulders that bristles."""
    if p.wilt < 0.5:
        k = 1 - 0.4 * p.wilt
        for u, ln, tone in ((-1, 7.5, 2), (1, 7.5, 3), (0, 5.0, 2)):
            scale(cv, U.at(0.02, u * 0.85), -PI / 2 + u * (0.42 + 0.5 * p.wilt), ln * k, 2.1 if u else 1.7, curl=-0.6 * u, tone=tone)
    for u, ln, tone in ((-1, 5.6, 2), (1, 5.6, 3), (0, 4.4, 2)):
        scale(cv, U.at(0.8 if u else 0.86, u * 0.7), PI / 2 - u * (0.62 + 0.8 * p.ruffle), ln, 2.1, tone=tone)


def fallen(cv, base, ang, ln, wd, curl, stub):
    """The hood once broken off, the stub of its stalk (`stub`: its vector) still on it."""
    root(cv, [base, (base[0] + 0.6 * stub[0], base[1] + 0.5 * stub[1]), (base[0] + stub[0], base[1] + stub[1])], 0.9, P.bark, r1=0.8)
    lid(cv, base, ang, ln, wd, curl, amber=False)


def rosette(cv, wilt=0.0):
    """The two long leaves on the ground, behind the urn."""
    m = P.far(P.leaf) if wilt >= 1 else P.leaf
    a, wd, curl = 0.4 * (1 - wilt), 1.9 - 0.9 * wilt, 0.6 * (1 - wilt)
    leaf(cv, (12.5, 38.6 + 0.3 * wilt), PI + a, 10.6, wd, m, curl=-curl)
    leaf(cv, (19.5, 38.6 + 0.3 * wilt), -a, 10.0, wd, m, curl=curl)


class Lumignon:
    ID = "lumignon"
    W, H = 32, 40
    BOX = (9, 16, 23, 40)  # pivot [16, 40]

    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        if p.heap:
            return self.heap(cv, p)
        U = Urn(p)
        top, lean = U.at(1.0), U.lean()
        L = (top[0], top[1] - 1.0)  # the middle of the mouth
        # the tendrils, behind everything
        for sgn, anchor, rest, taut, limp in (
                (-1, U.at(0.8, -0.9), [(5.5, 18.5), (4.5, 15.5), (6.5, 14.5)], [(6.5, 17.5), (4.5, 14.5), (3.5, 11.5)],
                 [(8.5, 25.5), (6.5, 31.5), (6.5, 36.5)]),
                (1, U.at(0.76, 0.9), [(26.5, 19.5), (27.5, 16.5), (25.5, 15.5)], [(25.5, 18.5), (27.5, 15.5), (28.5, 12.5)],
                 [(23.5, 26.5), (26.5, 31.5), (26.5, 36.5)])):
            if p.loose and sgn < 0:  # torn off with the hood
                continue
            pts = [list(q) for q in (taut if p.tense else rest)]
            c = sgn * p.curl
            if not p.tense and c > 0.4:  # it curls in by a pixel
                pts[2][0] -= sgn
                pts[2][1] += 1
            elif not p.tense and c < -0.4:  # and lets go
                pts[1][1] -= 1
                pts[2][1] -= 1
            dx = 0.75 * p.bend
            pts = [anchor] + [(x + (lx - x) * p.limp + dx, y + (ly - y) * p.limp)
                              for (x, y), (lx, ly) in zip(pts, limp)]
            pts = [(16 + (x - 16) * (1 - (1 - p.wide) * p.limp), max(y, anchor[1] + 2 * p.limp - 8 * (1 - p.limp))) for x, y in pts]
            p0, p1, p2, p3 = (np.array(q, float) for q in pts)  # one smooth curve through the four points
            pts = bezier(p0, (-5 * p0 + 18 * p1 - 9 * p2 + 2 * p3) / 6, (2 * p0 - 9 * p1 + 18 * p2 - 5 * p3) / 6, p3, 10)
            cv.part()
            for a, b in zip(pts[:-1], pts[1:]):
                cv.tline(a, b, P.leaf, inten=T[1])
        rosette(cv, p.wilt)
        # the hood's woody stalk, from behind the lip
        S0 = (top[0] - 5 * math.cos(lean), top[1] - 5 * math.sin(lean))
        Hg = (S0[0] - 2 * math.cos(lean) + 7 * math.sin(lean) + p.hinge[0],
              S0[1] - 7 * math.cos(lean) - 2 * math.sin(lean) + p.hinge[1])
        rise = S0[1] - Hg[1]
        if not p.loose:
            root(cv, bezier(S0, (S0[0] - 2.2, S0[1] - 0.3 * rise), (Hg[0] - 1.6, Hg[1] + 0.35 * rise), Hg, 6), 0.95, P.bark, r1=0.9)
        U.draw(cv)
        plumage(cv, U, p)
        if p.drip:  # the sap run down the belly to the ground
            x, y = U.at(0.3)[0], U.at(0.4565)[1]
            cv.rect(x - 1.5, y, x + 1.5, GROUND, SAP, flat=T[p.drip + 1], decal=True)
            cv.rect(x - 0.5, y, x + 0.5, GROUND, SAP, flat=T[p.drip], decal=True)
        window(cv, U.at(0.4565), p)
        mouth(cv, L, lean, p)
        cv.part()
        cv.tellipse((16, 38.7), 3.0, 1.5, P.leaf if p.wilt >= 1 else P.moss, bias=-0.1)  # the short leaf in front
        if p.puddle:
            cv.ellipse((16, 39.6), 5.0, 0.7, SAP, flat=T[1 + p.puddle])
        if p.dome:  # a bubble swelling out of the mouth
            c = (L[0], L[1] - 1.0)
            bubble(cv, c, 3.0, 3.0, within=lambda px, py: py < c[1])
        if p.loose:
            fallen(cv, *p.loose)
        else:
            a, ln, curl = p.hood
            if p.fan:  # two leaflets spring up on each side of the hood: the crest stands
                for sgn, k in ((-1, 1.0), (1, 1.1)):
                    scale(cv, Hg, -PI / 2 + lean + sgn * (0.4 + 0.62 * p.fan), 6.8 * k, 1.6, curl=-1.0 * sgn, shade=False)
            lid(cv, Hg, a + lean, ln, p.lidw, curl, amber=not p.dead and a > -2)
        for f in p.fx:
            if f[0] == "bub":
                bubble(cv, (f[1], f[2]), f[3], f[4])
            else:
                cv.part(line=False)
                dot(cv, f[1], f[2], SAP, f[3])
        return finish(cv)

    def heap(self, cv, p):
        """The end of the death: the urn in a heap on its rosette, the hood on the ground, a puddle of sap."""
        rosette(cv, p.wilt)
        end = p.heap == 2
        c, k = ((17.5, 36.2) if end else (17.0, 35.0)), (0.72 if end else 1.0)  # 12 x 7, then 12 x 10
        cv.part()
        cv.tellipse(c, 6.2, 4.6 * k, SKIN, bias=-0.1)
        cv.tellipse((c[0] - 0.8, c[1] - 2.6 * k), 4.6, 3.0 * k, SKIN, bias=-0.1)
        for x0, x1, x2 in ((-3.4, -4.6, -3.6), (-0.6, -0.2, -1.2), (2.4, 4.0, 3.4)):  # the skin creased
            q = [(c[0] + x, c[1] + y * k) for x, y in ((x0, -3.0), (x1, 0.0), (x2, 3.4))]
            for i in (0, 1):
                cv.tline(q[i], q[i + 1], SKIN, inten=T[4], decal=True)
        if end:  # the dead window, a slit
            cv.tline((c[0] + 0.5, c[1] + 0.6), (c[0] + 3.5, c[1] + 0.6), SAP, inten=T[3], decal=True)
        else:
            cv.tellipse((c[0] + 1.6, c[1] + 0.6), 2.4, 1.3, SAP, flat=T[3], decal=True)
        mouth(cv, (c[0] - 1.5, c[1] - 4.9 * k), -0.18, p)  # the lip lies on it, still open
        fallen(cv, *p.loose)
        cv.ellipse((16.5, 39.6), 9.0 if end else 5.5, 0.7, SAP, flat=T[1 + p.puddle])
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(LPose(**kw))  # noqa: E731
        rise = [(1.5, 2.5), (2.5, 1.5), (1.5, 0.5), (2.5, -0.5), (1.5, -1.5), (1.5, -2.5)]  # a bubble up the window
        nod = (0.0, -0.04, -0.09, -0.03, 0.03, 0.08)  # the hood: its tip one pixel up at frame 2, down at 5
        idle = [F(swell=0.7 * breath(i, 6), ruffle=0.15 * breath(i, 6), slope={1: -0.25, 4: 0.25}.get(i, 0.0), bubs=(rise[i], (-0.5 - i % 2, rise[(i + 3) % 6][1])),
                  hood=(-0.3 + nod[i], 12.0, 1.6), curl=sway(i, 6), mouth=int(i == 3), glow=int(i == 3)) for i in range(6)]
        up = (-0.55, 12.0, 1.6)  # the hood lifted
        # then standing: the crest, its tall blade between two leaflets, quivering
        crest = lambda da, fan, ln=10.4: dict(hood=(-1.45 + da, ln, 0.5), hinge=(0.4, 3.8), lidw=3.0, fan=fan)  # noqa: E731
        tele = [
            F(swell=0.6, ruffle=0.3, hood=up, hinge=(0.0, -0.5), glow=2, bubs=(rise[2], rise[4])),
            F(swell=1.0, ruffle=0.6, hood=(-0.95, 11.0, 1.2), hinge=(0.5, 1.5), lidw=3.1, glow=2.3, level=0.0, bubs=((-1.5, 1.5), (1.5, -1.5), (0.5, 2.5))),
            F(swell=1.2, ruffle=0.9, glow=2.6, win=1.03, level=0.0, bump=1.0, bubs=((-1.5, -2.5), (1.5, 0.5)), **crest(0.0, 0.9)),
            F(swell=1.3, ruffle=1.1, glow=3, win=1.05, level=0.0, bump=0.8, bump_at=0.97, mouth=2, lip=7.0, bubs=((0.5, -2.5),), **crest(0.09, 1.15)),
            F(swell=1.4, ruffle=1.2, glow=3.3, win=1.06, level=0.0, mouth=2, lip=7.0, dome=True, tense=True, **crest(-0.05, 1.05)),
        ]
        attack = [  # the spit throws the hood back; it recoils, then comes over the mouth again
            F(swell=-2.0, ruffle=0.6, hood=(-2.5, 7.8, -1.2), lidw=3.0, hinge=(1.4, 0.6), glow=2, mouth=2, lip=7.0, level=1.0, tense=True,
              fx=(("bub", 16.0, 8.0, 3.0, 2.5),)),
            F(swell=-1.0, hood=(-2.1, 8.0, -0.8), lidw=2.6, hinge=(1.6, 1.0), glow=1, gape=True, level=2.5,
              fx=(("bub", 15.0, 9.0, 2.0, 2.0), ("bub", 23.0, 7.0, 2.0, 2.0))),
            F(swell=1.0, hood=(-1.1, 9.0, 1.0), lidw=3.0, hinge=(0.5, 1.5), level=3.0, slope=0.2, mouth=1, curl=1.0,
              fx=(("dot", 11.5, 14.5, 1), ("dot", 20.5, 15.5, 2))),
            F(hood=(-0.42, 12.0, 1.6), level=3.0, curl=-1.0),
        ]
        hit = dict(bend=-3.0, hood=(0.22, 11.5, 1.9), level=1.0, slope=0.5)
        hurt = [flash(F(**hit)), F(bend=-1.5, hood=(0.0, 12.0, 1.8), level=1.5, slope=0.3, curl=1.0)]
        slant = ((-0.8, 0.5), (-0.4, -0.6), (0.5, 0.7), (0.85, -0.4))  # the ribs become folds
        death = [
            flash(F(**hit)),
            F(bend=-2.0, hood=(0.1, 12.0, 1.9), dead=1, tense=True,
              fx=(("dot", 20.5, 27.5, 0), ("dot", 21.5, 28.5, 1), ("dot", 22.5, 26.5, 1), ("dot", 23.5, 29.5, 1), ("dot", 24.5, 27.5, 1),
                  ("dot", 25.5, 25.5, 1), ("dot", 26.5, 28.5, 1), ("dot", 27.5, 26.5, 2), ("dot", 28.5, 30.5, 2), ("dot", 26.5, 31.5, 2),
                  ("dot", 24.5, 23.5, 2), ("dot", 28.5, 24.5, 2))),
            F(bend=-1.0, hood=(0.3, 12.0, 2.0), hinge=(0, 1), dead=2, drip=1, limp=0.6),
            F(bend=-1.0, tall=0.9, wide=0.76, ribs=slant, hood=(0.5, 11.0, 2.0), hinge=(0, 2), dead=2, drip=2, limp=0.85, wilt=0.3),
            F(bend=-2.8, tall=0.72, wide=0.74, ribs=slant, loose=((3.6, 24.5), 1.0, 9.5, 2.9, 0.9, (-0.8, -3.5)), dead=2, drip=2, limp=1.0,
              wilt=0.6, puddle=1),
            F(heap=1, puddle=1, wilt=0.8, dead=2, lip=5.4, loose=((3.6, 33.6), 0.3, 9.5, 2.9, 0.6, (-0.8, -3.2))),
            F(heap=2, puddle=2, wilt=1.0, dead=2, lip=5.0, loose=((3.6, 35.2), 0.2, 9.5, 2.5, 0.4, (-1.0, -2.6))),
        ]
        rows = [
            clip("idle", idle, fps=6),
            clip("telegraph", tele, durations=[0.12, 0.14, 0.16, 0.16, 0.18]),
            clip("attack", attack, durations=[0.06, 0.10, 0.12, 0.14], events=[(0, "fire")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=10),
        ]
        if Canvas.SCALE == 1:  # nothing may be cut by the frame (the last row is the ground)
            cut = ["%s %d" % (name, i) for name, frames, _ in rows for i, f in enumerate(frames)
                   if f[0, :, 3].any() or f[:, 0, 3].any() or f[:, -1, 3].any()]
            assert not cut, "cut by the frame's edge: " + ", ".join(cut)
        return rows


emit(Lumignon, __name__)
