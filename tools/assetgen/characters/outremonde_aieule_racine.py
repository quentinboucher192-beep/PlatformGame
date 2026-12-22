"""Outremonde, les Racines suspendues: L'Aïeule-Racine (128x112, box 58x66), the guardian of the region.

A vaulted trunk under a cloak of leaves: from the front, a cage of ribs around her heart of sap and a face of pale
wood; on her back, three rows of leaves and two lobes folded like wings; a crest of five blades and bare antlers.
Hit parts (`cv.tag`, tools/assetgen/hitparts.py, profile « rig »): cœur, tête, corps, bras, racines, feuilles; what
is drawn without a tag (dust, clods, torn leaves, light on the ground, bubbles) is an effect, never a part."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
PELVIS = (66.0, 92.0)
FEET = ((30.0, 110.4), (44.0, 109.6), (60.0, 110.6), (78.0, 109.6), (96.0, 110.4))
CREST = ((74, 33, 63, 13), (77, 31, 71, 6), (81, 30, 82, 3), (85, 31, 93, 6), (88, 33, 101, 13))


class MPose(Pose):
    DEFAULTS = dict(
        bx=0.0, by=0.0, lean=0.0, br=0.0, sq=1.0,          # the trunk: offset, tilt, breath (px at the shoulders), squash
        hx=0.0, hy=0.0, ha=0.0, eye=1.0, wide=0.0, mouth=0.0, buds=1.0, face=0.0,  # the head
        feet=FEET, knot=0.0, trail=0.0,                    # the ends of the roots; knot: gathered under her; trail: the rootlets'
        lb=(26.0, 29.0), lf=(46.0, 17.0), lo=0.0, seeds=0,  # the lobes: their tips, opened (0..1), their seeds
        cb=0.0, cl=0.80, cs=1.2, csway=0.0, cw=0.0, wilt=0.0,  # the crest: back, length, spread, sway, white tips
        rows=0.0, hem=0.0, hemx=0.0, flut=0.0,             # the cloak: raised, its hem raised, dragged, fluttering
        af=(101.0, 87.0), aa=1.55, am="claw", ab=(30.0, 93.0), ba=1.65, bm="claw", eb=None, bo=0,  # the arms; bo: the back one raised out of the cloak
        hd=8.0, hw=3.0, lv=0, rib=0.0, cage=1.0, lit=0.0, drip=0,  # the heart and its cage
        pearls=(), veins=0.0, crack=0.0, back=None, front=None)


# ------------------------------------------------------------------ pieces
def blade(cv, base, ang, ln, wd, k, curl=0.0, tip=0, m=None, vein=True, top=None, fat=0.72):
    """A big leaf in frank tones: the half towards the light in tone `k`, the other one deeper, a clear edge, a
    dark midrib and its side veins, the last quarter in tone `tip`; `top`: the lit half's upper third. `fat`: where
    it is widest (0.72 near the base, 1.3 towards the tip)."""
    m = m or P.leaf
    c, s = math.cos(ang), math.sin(ang)

    def at(u, v):
        v += curl * u * u * ln * 0.3
        return base[0] + c * u * ln - s * v, base[1] + s * u * ln + c * v

    def width(u):
        return wd * math.sin(PI * min(1.0, u) ** fat) ** 0.85
    us = [i / 9 for i in range(1, 9)]
    up, mid, lo = [at(u, -width(u)) for u in us], [at(u, 0) for u in us], [at(u, width(u)) for u in us]
    a, z = at(0, 0), at(1, 0)
    q = ang + cv.t_rot  # which half looks at the light (top left)?
    side = -1
    if math.sin(q) * -0.62 + -math.cos(q) * -0.78 < 0:
        up, lo, side = lo, up, 1
    cv.part()
    cv.tpoly([a] + up + [z] + lo[::-1], m, flat=T[3 if k == 3 else min(4, k + 1)])
    cv.tpoly([a] + up + [z] + mid[::-1], m, flat=T[k])
    if top is not None:
        cv.tpoly(up[4:] + [z] + mid[4:][::-1], m, flat=T[top])
    for p0, p1 in zip(up[1:6], up[2:7]):
        cv.tline(p0, p1, m, inten=T[max(0, k - 1)], decal=True)
    if tip is not None:
        cv.tpoly(up[6:] + [z] + lo[6:][::-1], m, flat=T[tip])
    if vein:
        cv.tline(at(0.06, 0), at(0.74, 0), m, inten=T[4], decal=True)
        if wd > 5.5:
            for u in (0.24, 0.46):
                cv.tline(at(u, 0), at(u + 0.15, side * 0.62 * width(u)), m, inten=T[min(4, k + 1)], decal=True)
    return z


def rect(cv, q, w, h, m, tone, tag=None):
    """A frank little rectangle around the point `q` of the canvas, on whole pixels; rounded at xK."""
    x, y = math.floor(q[0] - w / 2.0 + 0.5), math.floor(q[1] - h / 2.0 + 0.5)
    if cv.R == 1:
        return cv.rect(x, y, x + w, y + h, m, flat=T[tone])
    return cv.ellipse((x + w / 2.0, y + h / 2.0), w * 0.55, h * 0.55, m, flat=T[tone])


def limb(cv, pts, r0, r1, m, bias=-0.12, groove=True, **kw):
    """A thick root along `pts`: rounded, a dark groove along it and rings of bark."""
    n = len(pts) - 1
    cv.part()
    cv.tchain(pts, [r1 + (r0 - r1) * (1 - i / n) ** 0.9 for i in range(n + 1)], m, bias=bias, **kw)
    if groove:
        for i in range(n):
            a, b = pts[i], pts[i + 1]
            if i % 4 == 2:
                r = (r1 + (r0 - r1) * (1 - i / n)) * 0.7
                d = math.atan2(b[1] - a[1], b[0] - a[0]) + PI / 2
                cv.tline(polar(a, d, r), polar(a, d, -r * 0.5), m, inten=T[4], decal=True)
            if i % 4 != 3:
                cv.tline((a[0] + 0.8, a[1] + 0.6), (b[0] + 0.8, b[1] + 0.6), m, inten=T[3], decal=True)


def fingers(cv, w, ang, n, ln, spread, m, r=1.25, curl=0.0):
    """Root fingers from the wrist `w`, fanned around `ang`, their ends pale."""
    for k in range(n):
        a = ang + spread * (k / max(1, n - 1) - 0.5)
        j = polar(w, a, ln * 0.55)
        e = polar(j, a + curl * (1 if curl else 0), ln * 0.45)
        cv.part()
        cv.tcapsule(w, j, r * 1.25, r, m, bias=-0.05)
        cv.tcapsule(j, e, r, r * 0.75, m, bias=-0.05)
        cv.tcapsule(polar(e, a + curl, -1.4), e, r * 0.8, r * 0.7, P.root, flat=T[0])


def glow_ground(cv, x0, x1, t):
    """The line of the ground glowing with sap."""
    cv.part(line=False)
    cv.tcapsule((x0, 110.6), (x1, 110.6), 1.1, 1.1, P.sap, flat=T[2])
    cv.tcapsule((x0 + 2, 110.6), (x1 - 2, 110.6), 0.7, 0.7, P.sap, flat=T[0 if t else 1])


def motes(cv, pts, m, tone):
    """Clods, splinters: (x, y, size), whole pixels."""
    cv.part(line=False)
    for x, y, d in pts:
        rect(cv, (x, y), d, d, m, tone)


def scraps(cv, pts):
    """Torn leaves in the air: (x, y, angle)."""
    for i, (x, y, a) in enumerate(pts):
        cv.part()
        c, s = math.cos(a) * 2.6, math.sin(a) * 2.6
        cv.tpoly([(x - c, y - s), (x - s * 0.55, y + c * 0.55), (x + c, y + s), (x + s * 0.55, y - c * 0.55)],
                 P.leaf, flat=T[1 + i % 2])


def bubble(cv, q, r):
    """A bubble of sap: its ring is its outline."""
    cv.part(line=False)
    cv.disc(q, r, P.sap, flat=T[2])
    cv.disc(q, r - 1, P.sap, flat=T[1])
    rect(cv, (q[0] - r * 0.35, q[1] - r * 0.35), 1, 1, P.sap_green, 0)


def cracks(cv, segs):
    cv.part(line=False)
    for x0, y0, x1, y1 in segs:
        cv.tcapsule((x0, y0), (x1, y1), 0.6, 0.5, P.bark, flat=T[3])


def ring(cv, c, r, a0, a1, m, tone, dash=0):
    """An arc of light one pixel wide."""
    cv.part(line=False)
    n = max(4, int(r * abs(a1 - a0) / 3))
    q = [polar(c, a0 + (a1 - a0) * i / n, r) for i in range(n + 1)]
    for i in range(n):
        if not dash or i % dash:
            cv.tline(q[i], q[i + 1], m, inten=T[tone])


def surge(cv, c, r, w):
    """A wave of sap leaving the heart: torn arcs of unequal reach, open where the head is, sparks between them."""
    cv.part(line=False)
    for i, (a, da, dr) in enumerate(((-2.75, 0.50, 1.5), (2.95, 0.36, -1.5), (2.12, 0.46, 2.0), (1.05, 0.30, -1.0), (0.42, 0.44, 1.0),
                                     (-0.32, 0.26, -1.5))):
        q = [polar(c, a + da * (j / 6 - 0.5), r + dr + 0.5 * math.sin(j * 1.1 + i)) for j in range(7)]
        cv.tchain(q, [w * (0.45 + 0.55 * math.sin(PI * (j + 0.5) / 7)) for j in range(7)], P.sap, flat=T[1])
        cv.tchain(q[2:5], [0.55] * 3, P.sap, flat=T[0])
        rect(cv, polar(c, a + 0.62 * da + 0.12, r + dr + 2.5), 2 if i % 2 else 1, 1, P.sap, 0)


def sprout(cv, q, up, lit):
    """A Radicelle being born: a bulb with two ears of leaf."""
    cv.part()
    cv.tellipse(q, 4.2, 3.7, P.root)
    for d in (-1, 1):
        leaf(cv, (q[0] + d * 1.2, q[1] - 2.6), -PI / 2 + d * (1.15 - 0.75 * up), 4.5 + 2.0 * up, 1.7, P.leaf, vein=False)
    if lit:
        cv.part(line=False)
        rect(cv, (q[0], q[1] + 0.5), 2, 2, P.sap, 0)


# ------------------------------------------------------------------ the creature
class AieuleRacine:
    ID = "aieule_racine"
    W, H = 128, 112
    BOX = (35, 46, 93, 112)

    # -------------------------------------------------------------- the transforms of the canvas
    def world(self, cv):
        cv.t_rot, cv.t_c, cv.t_off, cv.t_s = 0.0, (0.0, 0.0), (0.0, 0.0), (1.0, 1.0)

    def upper(self, cv, p):
        cv.t_rot, cv.t_c, cv.t_off = p.lean, PELVIS, (p.bx, p.by)
        cv.t_s = (2.0 - p.sq if p.sq < 1 else 1.0, p.sq * (1.0 + p.br / 46.0))

    def head_frame(self, cv, p):
        self.upper(cv, p)
        neck = (80.0, 45.0)
        q = cv.T(neck)
        cv.t_rot, cv.t_c, cv.t_s = p.lean + p.ha, neck, (1.0, 1.0)
        cv.t_off = (q[0] - neck[0] + p.hx, q[1] - neck[1] + p.hy)

    # -------------------------------------------------------------- the parts
    def roots(self, cv, p, which, m):
        cv.tag = "racines"
        self.upper(cv, p)
        tops = [cv.T(q) for q in ((50, 87), (58, 90), (66, 90), (74, 90), (81, 87))]
        hips = [cv.T(q) for q in ((44, 98), (54, 99), (63, 100), (76, 99), (85, 98))]
        self.world(cv)
        for i in which:
            (x0, y0), (hx, hy), (x1, y1) = tops[i], hips[i], p.feet[i]
            k1 = (x1 + (hx - x1) * 0.62, min(hy + 5, y1 - 2.5))
            pts = bezier((x0, y0), (hx, min(hy, y1 - 6)), k1, (x1, y1), 9)
            if p.knot:  # trailing under her
                t, e = (x0, y0), (x1, y1)
                pts = wave([lerp2(t, e, j / 8) for j in range(9)], 2.0 + (i % 2), p.knot * TAU + i * 1.9)
            r0 = 5.2 if i in (0, 2, 4) else 4.6
            limb(cv, pts, r0, 0.8 if p.knot else 1.9, m)
            if not p.knot:  # the toes, flat on the ground
                d = -1 if i < 2 else 1
                for dx in (d * 6.0, d * -3.5):
                    cv.tcapsule((x1, y1), (x1 + dx, min(110.8, y1 + 0.6)), 1.5, 0.6, m, bias=-0.1)
            if i in (1, 3):
                cv.part(line=False)
                for t in (4, 5):
                    q = pts[t]
                    cv.tcapsule((q[0] - 2, q[1] - 2.0), (q[0] + 1.0, q[1] - 2.6), 1.1, 0.9, P.leaf, flat=T[3 if t == 4 else 2],
                                decal=True)
            if p.veins:
                cv.part(line=False)
                n = max(1, int(round(p.veins * (len(pts) - 1))))
                vein(cv, [(a + 0.8, b + 0.6) for a, b in pts[1:n + 1]], P.sap, 2 if p.veins < 1.5 else 1)

    def rootlets(self, cv, p):
        """The thin roots hanging between the thick ones."""
        cv.tag = "racines"
        self.upper(cv, p)
        tops = [cv.T(q) for q in ((48, 90), (55, 92), (70, 93), (79, 91))]
        self.world(cv)
        for i, (x, y) in enumerate(tops):
            a, b = p.feet[i], p.feet[i + 1]
            u = (0.35, 0.6, 0.45, 0.6)[i]
            e = (a[0] + (b[0] - a[0]) * u + p.trail, 110.4 if not p.knot else min(a[1], b[1]))
            cv.part()
            cv.tchain(bezier((x, y), (x + (e[0] - x) * 0.1, y + (e[1] - y) * 0.6), (e[0] + (x - e[0]) * 0.3, y + (e[1] - y) * 0.8),
                             e, 7), [2.2, 2.0, 1.7, 1.5, 1.3, 1.1, 0.8], P.bark, bias=-0.06)

    def trunk(self, cv, p):
        self.upper(cv, p)
        cv.tag = "corps"
        cv.part()
        ys = [43, 47, 57, 64, 71, 78, 85, 92, 96]
        xl = [60, 52, 44, 42.5, 42, 43, 45, 47.5, 51]
        xr = [82, 85, 87.5, 88, 88, 87, 85.5, 84, 80]
        cv.tpoly(list(zip(xl, ys)) + list(zip(xr, ys))[::-1], P.bark, flat=T[4])
        cuts = [0.0, 0.17, 0.34, 0.5, 0.64, 0.79, 0.91, 1.0]
        for k in (0, 6, 1, 5, 2, 4, 3):
            a, b = cuts[k], cuts[k + 1]
            w = [0.9 * math.sin(i * 1.7 + k * 2.3) for i in range(len(ys))]
            L = [(x0 + (x1 - x0) * a + v * (k > 0), y) for x0, x1, y, v in zip(xl, xr, ys, w)]
            R = [(x0 + (x1 - x0) * b + 0.9 * math.sin(i * 1.7 + (k + 1) * 2.3) * (k < 6), y)
                 for i, (x0, x1, y) in enumerate(zip(xl, xr, ys))]
            cv.part(line=1)
            cv.tpoly(L + R[::-1], P.bark, bevel=1.5, base=0.55 - 0.035 * max(0, k - 2))
        for x0, y0, x1, y1 in ((58, 86, 62, 85), (66, 90, 71, 91), (77, 83, 82, 82), (82, 62, 87, 61), (83, 74, 87, 75),
                               (74, 51, 79, 50), (60, 52, 65, 53)):
            cv.tline((x0, y0), (x1, y1), P.bark, inten=T[4], decal=True)
        for q in ((84, 55), (61, 82), (80, 88)):
            cv.part(line=False)
            rect(cv, cv.T(q), 2, 2, P.bark, 0)

    def heart(self, cv, p):
        """The cavity, the drop of sap, the ribs in front (dark where the light is behind them)."""
        self.upper(cv, p)
        cv.tag = "cœur"
        c = (72.0, 68.0)
        g = p.cage
        cv.part()
        cv.tellipse(c, 10.6 * g, 11.6, P.bark, flat=T[1])  # the lip of the cavity
        cv.tellipse((c[0] + 0.7, c[1] + 0.8), 10.2 * g, 11.0, P.bark, flat=T[3])
        cv.part(line=False)
        q = cv.T(c)
        r = p.hd / 2.0
        q = (math.floor(q[0] + 0.5), math.floor(q[1] + 0.5))
        wall = cv.tellipse(c, 9.0 * g, 10.0, P.bark, flat=T[4])
        if p.lit > 0.6:
            cv.tellipse(c, 8.4 * g, 9.4, P.sap, flat=T[4], clip=wall)
        if p.lv > -2:
            cv.disc(q, r + 1.6 + 1.6 * p.lit, P.sap, flat=T[3], clip=wall)
        tones = {-2: (3, 3, 3), -1: (2, 2, 2), 0: (2, 1, 0), 1: (1, 1, 0), 2: (1, 0, 0)}[p.lv]
        if p.lv == -2:
            cv.disc(q, r, P.sap, flat=T[3], clip=wall)
        else:
            cv.disc(q, r, P.sap, flat=T[tones[0]], clip=wall)
            cv.poly([(q[0] - 2, q[1] - r + 1), (q[0], q[1] - r - 2.2), (q[0] + 2, q[1] - r + 1)], P.sap,
                    flat=T[tones[0]], clip=wall)  # the point of the drop
            cv.disc(q, r - 1, P.sap, flat=T[tones[1]], clip=wall)
            cv.disc((q[0] - (0.7 if p.hw < 5 else 0), q[1] - (0.7 if p.hw < 5 else 0)), p.hw / 2.0, P.sap, flat=T[tones[2]], clip=wall)
        light = cv.mat == cv._mid(P.sap)
        for x, bow, o in ((62.8, 2.4, 0.3), (80.4, -2.4, -0.3), (66.6, 2.2, 1.0), (76.8, -2.2, -1.0)):  # the ribs
            x = c[0] + (x - c[0]) * g - p.rib * (1 if o > 0 else -1) * abs(o)
            pts = [(x + bow * (1 - math.sin(PI * i / 6)) * 1.4, c[1] - 10.5 + 21 * i / 6) for i in range(7)]
            cv.part(line=False)
            before = cv.mat.copy()
            cv.tchain([(a + 0.5, b) for a, b in pts], [1.15] * 7, P.bark, flat=T[1])
            cv.tchain([(a - 0.1, b) for a, b in pts], [0.62] * 7, P.bark, flat=T[0])
            if p.lv > -2:  # in front of the light, the rib is a dark bar edged with sap
                rim = (cv.mat != before) | (cv.pid == cv.cur)
                cv.put(rim & light, T[4], P.bark)
        for i, y in enumerate((80, 84, 88, 92, 95)[:0 if p.lv < -1 else 3 + 2 * (p.lit > 0.6)]):  # drops running under the cage
            cv.part(line=False)
            y += (p.drip + i) % 4
            cv.tag = "corps"
            rect(cv, cv.T(((70, 71, 69, 73, 68)[i], y)), 1, 2 if i == 1 else 1, P.sap, 1)

    def cloak(self, cv, p):
        cv.tag = "feuilles"
        self.upper(cv, p)
        cv.part()
        cv.tpoly([(58, 44), (50, 41), (42, 45), (35, 54), (30, 68), (29, 82), (38, 88), (50, 87), (58, 82), (60, 66)], P.leaf,
                 flat=T[4])
        w, lift, hem = p.flut, p.rows, p.hem
        # the hem, then the middle row, then (raised) the back arm, then the shoulders, each over the last
        for k, (x, y, a, ln) in enumerate(((34, 68, 2.34, 22), (41, 71, 2.06, 25), (57, 69, 1.62, 24), (49, 72, 1.82, 25))):
            blade(cv, (x, y), a + 0.7 * lift + hem * (1.0 if k < 2 else 0.6) + 0.1 * w * (1 if k % 2 else -1) + 0.05 * p.hemx, ln, 6.4,
                  2, curl=0.25, tip=0, top=1)
        for k, (x, y, a, ln) in enumerate(((36, 55, 2.42, 23), (57, 55, 1.72, 21), (46, 56, 2.02, 24))):
            blade(cv, (x, y), a + lift + 0.05 * w * (k - 1) + 0.03 * p.hemx, ln, 7.0, 2, curl=0.25, tip=1)
        if p.bo:
            self.arm(cv, p, True)
            cv.tag = "feuilles"
            self.upper(cv, p)
        for k, (x, y, a, ln) in enumerate(((41, 45, 2.52, 20), (61, 45, 1.80, 17), (51, 44, 2.12, 22), (71, 42, 2.62, 19))):
            blade(cv, (x, y), a + 1.1 * lift, ln, 6.8, 3, curl=0.25, tip=2)

    def lobe(self, cv, p, base, tip, far):
        cv.tag = "feuilles"
        self.upper(cv, p)
        ang = math.atan2(tip[1] - base[1], tip[0] - base[0])
        ln = math.hypot(tip[0] - base[0], tip[1] - base[1])
        n = 4 if far else 2 if p.lo > 0.2 else 3
        step = 0.36 + 0.14 * p.lo if far else 0.42 - 0.20 * p.lo
        for i in reversed(range(n)):
            a = ang - step * i + 0.1 * (1 - p.lo)
            room = (cv.T(base)[0] - 5.0) / max(0.2, -math.cos(a + cv.t_rot))  # never past the frame's edge
            wide = p.lo > 0.75
            z = blade(cv, base, a, min(room, ln * (1 - (0.17 - 0.09 * p.lo) * i)), 5.6 + 0.4 * p.lo,
                      (1 if wide else 2) + (far and not wide), curl=-0.3, tip=0 if wide else 1 + far, fat=1.15)
            if p.seeds and i < p.seeds:
                cv.part(line=False)
                q = cv.T(lerp2(base, z, 0.74))
                rect(cv, (q[0] + 2, q[1]), 2, 1, P.spore, 1)
                rect(cv, q, 2, 2, P.bark, 2)
        if p.lo > 0.5:  # the dark coverts over the pale feathers
            for i in reversed(range(n)):
                blade(cv, base, ang - step * (i + 0.45), min(ln * 0.6, 27.0), 4.8, 3, curl=-0.2, tip=2, fat=1.1)

    def crest(self, cv, p):
        cv.tag = "feuilles"
        self.head_frame(cv, p)
        for i in (0, 4, 1, 3, 2):
            x0, y0, x1, y1 = CREST[i]
            a = math.atan2(y1 - y0, x1 - x0)
            a = -PI / 2 + (a + PI / 2) * p.cs - p.cb + 0.05 * p.csway
            ln = math.hypot(x1 - x0, y1 - y0) * p.cl
            curl = -0.18 * (i - 2) / 2 - 0.12 * p.csway
            k = 2
            if p.wilt:
                a = -PI / 2 + (a + PI / 2) * (1 + p.wilt) + (0.9 * p.wilt if i > 2 else -0.9 * p.wilt)
                curl, k = curl + (1.6 * p.wilt if i > 2 else -1.6 * p.wilt), 3
            z = blade(cv, (x0, y0), a, ln, 3.1, k, curl=curl, tip=1 if p.wilt else 0, top=None if p.wilt else 1, fat=0.9)
            if p.cw:
                cv.part(line=False)
                q = cv.T(lerp2(z, (x0, y0), 0.08))
                cv.disc(q, 1.3, P.sap_green, flat=T[0])

    def antlers(self, cv, p, far):
        cv.tag = "tête"
        self.head_frame(cv, p)
        m = P.bark
        ways = [((91, 35), (97, 32), (101, 28), (105, 20)), ((100, 29), (104, 29), (109, 28))] if far else \
            [((73, 36), (67, 32), (63, 28), (59, 20)), ((64, 29), (60, 29), (55, 29))]
        for pts in ways:
            cv.part()
            cv.tchain(pts, [1.5, 1.2, 1.0, 0.8][:len(pts)], m, bias=0.06)
        cv.part(line=False)
        for pts in ways:
            q = cv.T(pts[-1])
            rect(cv, q, 3, 3, P.solid(P.sap_green), 0 if p.buds > 1.5 else 1 if p.buds > 0 else 2)
            if p.buds > 0:
                rect(cv, (q[0] - 0.6, q[1] - 0.6), 1, 1, P.sap_green, 0)

    def head(self, cv, p):
        self.head_frame(cv, p)
        cv.tag = "tête"
        cv.part()  # the hood of bark the mask is set in
        cv.tpoly([(67, 42), (68, 35), (72, 30.5), (79, 28.5), (88, 29), (93, 32), (94, 36), (88, 47), (80, 51), (71, 49)], P.bark,
                 bevel=2.0, base=0.5)
        for a, b, c, r in (((75, 46), (73, 52), (75, 57), 1.6), ((90, 45), (91, 50), (90, 54), 1.2), ((79, 48), (78, 54), (80, 60), 1.8),
                           ((86, 48), (87, 54), (85, 58), 1.6), ((83, 49), (82, 56), (83, 62), 1.8)):
            cv.part(line=1)  # the beard of rootlets
            cv.tchain([a, b, c], [r, r * 0.8, 0.5], P.bark, bias=0.05)
        cv.part()  # the mask: a slab of pale wood, long, forward
        cv.tpoly([(73, 35), (77, 30.5), (84, 29.5), (91, 32), (95, 36), (95, 41), (92.5, 46.5), (87.5, 51), (82, 50), (76.5, 45),
                  (73.5, 40)], P.root, flat=T[1])
        sk = cv.pid == cv.cur
        cv.tpoly([(73, 35), (77, 30.5), (84, 29.5), (91, 32), (93, 36), (89, 43), (83, 46), (81, 48), (76.5, 45), (73.5, 40)], P.root, flat=T[0])
        cv.tpoly([(95, 40), (92.5, 46.5), (87.5, 51), (82, 50), (86, 48), (91, 44)], P.root, flat=T[2])
        for x0, y0, x1, y1, t in ((75, 37, 77, 43, 1), (77, 42, 81, 47, 1), (81, 31, 89, 32, 1), (83, 48, 88, 49, 3)):
            cv.tline((x0, y0), (x1, y1), P.root, inten=T[t], decal=True)  # the grain of the wood
        cv.part(line=False)  # the sockets, slanted
        cv.tpoly([(79, 36), (84, 36), (89.4, 38.6), (88.4, 42), (84, 43), (80.4, 41)], P.bark, flat=T[4], clip=sk)
        cv.tpoly([(91.4, 38.6), (95.5, 36.4), (95.5, 41.6), (92, 42)], P.bark, flat=T[4], clip=sk)
        for x, w in ((84.4, 5), (93.4, 2)):
            q = cv.T((x, 39.7))
            if p.eye <= 0.1:
                rect(cv, (q[0], q[1] + 1), w, 1, P.bark, 2)
                continue
            h = 3 if p.eye > 0.6 or p.wide else 2
            rect(cv, (q[0], q[1] + 0.5 * (h < 3)), w, h, P.eye, 2)
            rect(cv, (q[0] - (w > 2) * 0.5, q[1] - (h > 2) * 0.5), w - (w > 2), 2 if h > 2 else 1, P.eye, 1)
            rect(cv, (q[0] + (1.0 if w > 2 else 0.6), q[1] + p.face), 1, min(h, 2 + (p.wide > 0)), DARK, 4)
        cv.part()  # the brow, a ridge of bark
        cv.tpoly([(75, 34.5), (79, 33.2), (84, 34.6), (89.6, 37.6), (95, 34), (97.4, 35), (94, 38.4), (90, 40),
                  (85, 37.6), (80, 36), (77, 37)], P.bark, bevel=1.3, base=0.6)
        cv.part(line=False)
        if p.mouth:  # a maw, sap at the back
            cv.tellipse((88, 46.5), 4.2, 0.8 + 2.6 * p.mouth, P.bark, flat=T[4])
            cv.tellipse((88, 47.3), 2.0, 1.5 * p.mouth, P.sap, flat=T[1])
        else:
            for a, b in (((83.5, 45.5), (86, 47)), ((86, 47), (88.5, 45.5)), ((88.5, 45.5), (91, 46.5))):
                cv.tline(a, b, P.root, inten=T[4], decal=True)

    def arm(self, cv, p, far):
        cv.tag = "bras"
        self.upper(cv, p)
        sh = cv.T(((42, 57) if p.bo else (42, 74)) if far else (87, 53))
        self.world(cv)
        w, a, mode = (p.ab, p.ba, p.bm) if far else (p.af, p.aa, p.am)
        m = P.far(P.bark) if far else P.bark
        fist = mode == "fist"
        l1, l2 = (13.0, 13.0) if far else (23.0, 17.0)
        d = math.hypot(w[0] - sh[0], w[1] - sh[1])
        k = max(1.0, d / (l1 + l2 - 0.6))
        bend = p.eb if p.eb and not far else (-1.0 if far else 1.0 if w[1] > sh[1] + 2 else -1.0)
        el = ik2(sh, w, l1 * k, l2 * k, bend)
        self.elbow, self.wrist = el, w
        r = 2.6 if far else 3.6
        up = [lerp2(sh, el, t) for t in (0, 0.35, 0.7, 1.0)]
        lo = [lerp2(el, w, t) for t in (0, 0.5, 1.0)]
        limb(cv, up, r, r * 0.8, m, bias=-0.08)
        limb(cv, lo, r * 0.85, r * 0.72, m, bias=-0.02)
        if not far:  # a tuft of leaves on the shoulder, a twig at the elbow
            t = math.atan2(el[1] - sh[1], el[0] - sh[0])
            for da, ln in ((0.75, 11), (-0.35, 13), (0.2, 14)):
                blade(cv, polar(sh, t + PI, 4.0), t + da, ln, 3.4, 2, tip=1)
            cv.part()
            cv.tchain([el, polar(el, t - 0.5, 5.0), polar(el, t - 0.8, 8.5)], [1.6, 1.1, 0.6], m)
        cv.part(line=1)
        cv.tdisc(el, r * 1.02, m, bias=-0.16)
        cv.tdisc((el[0] - 0.5, el[1] - 0.5), 1.0, m, flat=T[3], decal=True)
        if fist:
            c = polar(w, a, 5.0)
            cv.part()
            cv.tdisc(c, 7.4, m, bias=0.02)
            for j in (-0.9, 0.0, 0.9):  # the folded fingers
                cv.part(line=1)
                cv.tcapsule(polar(c, a + j, 2.0), polar(c, a + j * 0.8, 6.0), 2.3, 2.0, m, bias=0.02)
            for j in (-0.9, 0.0, 0.9):
                cv.tcapsule(polar(c, a + j * 0.75, 6.0), polar(c, a + j * 0.75, 6.8), 0.9, 0.8, P.root, flat=T[0])
            if p.crack:
                cv.part(line=False)
                for q0, q1 in (((-3, -3), (0, 0)), ((0, 0), (3, -1)), ((0, 0), (-1, 4))):
                    cv.tline((c[0] + q0[0], c[1] + q0[1]), (c[0] + q1[0], c[1] + q1[1]), P.sap, inten=T[1], decal=True)
            self.fist = c
        elif mode == "palm":  # flat on the ground, or open in the air
            fingers(cv, w, a, 4, 11.0, 0.7, m, r=1.2)
            cv.part(line=1)
            cv.tellipse(polar(w, a, 1.5), 4.4, 2.8, m, ang=a)
        elif mode == "flat":  # laid on the ground, seen edge on
            x = w[0]
            for kn, tip in (((12.0, 103.8), (16.5, 110.2)), ((8.6, 104.4), (11.0, 110.4)), ((5.0, 105.2), (5.6, 110.4))):
                q, e = (x + kn[0], kn[1]), (x + tip[0], tip[1])
                cv.part()
                cv.tcapsule((x + 3, 105.4), q, 1.9, 1.6, m, bias=0.02)
                cv.tcapsule(q, e, 1.5, 0.9, m, bias=-0.02)
                cv.tcapsule(lerp2(q, e, 0.78), e, 0.9, 0.8, P.root, flat=T[0])
            cv.part(line=1)
            cv.tellipse((x + 3.0, 105.0), 5.0, 3.6, m, ang=0.1, bias=0.02)
            cv.part(line=1)
            cv.tdisc(w, 2.7, m, bias=-0.2)
        else:
            fingers(cv, w, a, 3, 8.5 if far else 11.0, 1.15 if mode == "open" else 0.75, m, r=1.0 if far else 1.3,
                    curl=0.25 if mode == "claw" else 0.0)
            cv.part(line=1)
            cv.tdisc(w, r * 0.86, m, bias=-0.1)
        if p.pearls and not far:
            cv.part(line=False)
            for t in p.pearls:  # a pearl of sap going down the arm: 0 the shoulder, 1 the wrist
                q = lerp2(sh, el, t / 0.55) if t < 0.55 else lerp2(el, w, (t - 0.55) / 0.45)
                q = (math.floor(q[0]) + 0.5, math.floor(q[1]) + 0.5)
                cv.disc(q, 2.5, P.sap, flat=T[2])
                cv.disc(q, 1.5, P.sap, flat=T[0])

    # -------------------------------------------------------------- one frame
    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        if p.back:
            cv.tag = None
            p.back(cv)
        self.lobe(cv, p, (43, 56), p.lb, 1)
        self.crest(cv, p)
        self.antlers(cv, p, True)
        self.lobe(cv, p, (56, 52), p.lf, 0)
        self.upper(cv, p)
        cv.tag = "racines"
        q = [cv.T(z) for z in ((49, 88), (83, 88), (77, 101), (66, 95), (54, 101))]
        self.world(cv)
        cv.part()
        cv.tpoly(q, P.bark, flat=T[4])  # the dark between the roots
        self.roots(cv, p, (1, 3), P.far(P.bark))
        self.trunk(cv, p)
        self.rootlets(cv, p)
        self.roots(cv, p, (0, 4, 2), P.bark)
        if not p.bo:
            self.arm(cv, p, True)
        self.heart(cv, p)
        self.cloak(cv, p)
        self.arm(cv, p, False)
        self.head(cv, p)
        self.antlers(cv, p, False)
        self.world(cv)
        if p.front:
            cv.tag = None
            p.front(cv)
        return finish(cv, 2)

    def shroud(self, cv, h, lean, till=1.0):
        """Her cloak thrown over her, `h` pixels high, its top `lean` pixels to the right: lit at the top left, deep at
        the bottom right. `till` < 1: only the leaves already fallen, from the left."""
        w = 37.0
        cv.tag = "feuilles"
        if till >= 1.0:
            cv.part()
            cv.tpoly([(29, 111), (36, 111 - h * 0.45), (50 + lean * 0.5, 111 - h * 0.8), (64 + lean, 114 - h), (80 + lean * 0.6, 111 - h * 0.78),
                      (94, 111 - h * 0.42), (99, 111)], P.leaf, flat=T[4])
        for j, (u, n) in enumerate(((0.36, 7), (0.60, 6), (0.80, 4), (0.97, 3))):
            r = w * math.sqrt(max(0.0, 1 - u * u)) * 0.86
            for i in sorted(range(n), key=lambda i: -abs(i - (n - 1) / 2)):
                v, k = (i / (n - 1)) * 2 - 1, math.sin(i * 2.7 + j * 1.9)
                if v > till * 2 - 1:
                    continue
                x, y = 64.0 + v * r + lean * u + 1.6 * k, 111 - h * u * (1 - 0.10 * v * v) + 1.4 * k
                a = PI / 2 - v * (0.55 + 0.35 * u) + 0.16 * k
                light = u - 0.75 * v + 0.35 * k
                blade(cv, (x, y), a, min(21.0 + 3.5 * k, (112.5 - y) / max(0.5, math.sin(a))), 6.6 + 0.6 * k,
                      1 if light > 1.1 else 2 if light > 0.15 else 3, curl=-0.2 * v, tip=0 if light > 1.1 else 1 if light > -0.1 else 2)

    def mound(self, h, lean, crest, fall):
        """She sleeps under her cloak: a mound of leaves, `h` pixels high, her heart an ember between two of them, an antler
        and a hand left out."""
        cv = TCanvas(self.W, self.H)
        scraps(cv, fall)
        cv.tag = "racines"
        for x0, x1 in ((34, 25), (46, 38), (82, 90)):
            cv.part()
            cv.tcapsule((x0, 107), (x1, 110.6), 2.4, 1.1, P.bark, bias=-0.1)
        cv.tag = "tête"
        x, y = 78.0 + lean, 111.0 - h * 0.86
        for pts in (((x, y + 6), (x + 4, y - 2), (x + 9, y - 6), (x + 11, y - 13)), ((x + 6, y - 4), (x + 12, y - 4), (x + 17, y - 6))):
            cv.part()
            cv.tchain(pts, [1.6, 1.3, 1.0, 0.8][:len(pts)], P.bark, bias=0.06)
            cv.part(line=False)
            rect(cv, pts[-1], 3, 3, P.solid(P.sap_green), 2)
        cv.tag = "feuilles"
        for a, ln in crest:
            blade(cv, (64 + lean, 111 - h + 9), a, ln, 3.2, 2, tip=1)
        self.shroud(cv, h, lean)
        cv.tag = "bras"
        limb(cv, [(95, 100), (100, 102.5), (104, 105)], 2.4, 2.1, P.bark)
        fingers(cv, (104, 105), 0.25, 3, 9.0, 0.95, P.bark, r=1.0)
        cv.tag = "cœur"
        cv.part(line=False)
        c = (70.0, 111.0 - h * 0.52)
        cv.tellipse(c, 4.6, 3.6, P.bark, flat=T[4])
        cv.disc(c, 2.6, P.sap, flat=T[3])
        rect(cv, c, 2, 2, P.sap, 2)
        return finish(cv, 2)

    # -------------------------------------------------------------- the clips
    def clips(self):
        F = lambda **kw: self.draw(MPose(**kw))  # noqa: E731

        def seq(*frames, **base):  # the frames of a clip: each what it changes in `base`
            return [F(**{**base, **f}) for f in frames]
        idle = []
        for i in range(8):
            up = float(2 <= i <= 5)
            idle.append(F(br=up, csway=(0, 0, -1, -1, 0, 0, 1, 1)[i], flut=(0, .5, 1, .5, 0, -.5, -1, -.5)[i],
                          eye=0.0 if i == 6 else 1.0, drip=i // 2, hd=(8, 8, 8, 9, 9, 8, 8, 8)[i], hw=(3, 3, 4, 5, 5, 3, 3, 3)[i],
                          lv=1 if i in (3, 4) else 0, lit=0.5 if i in (3, 4) else 0.0, af=(101 + 0.5 * sway(i, 8), 87 - up),
                          ab=(30, 93 - up), aa=1.55 + 0.05 * sway(i, 8)))
        walk = []
        for i in range(8):
            st = TAU * i / 8
            ga, gb = gait(st, PI, 4.0, 5.0), gait(st, 0.0, 4.0, 8.0)
            feet = [(x + g[0], y + g[1]) for (x, y), g in zip(FEET, (ga, gb, ga, gb, ga))]
            for k, d in ((1, 0.5), (3, -0.5)):  # the far pair clears the near roots as it passes
                feet[k] = (feet[k][0] + d * gb[1], feet[k][1])
            sw = math.sin(st)
            walk.append(F(feet=feet, bx=1.4 * sw, by=(1.0, -1.0, -1.0, 0.0)[i % 4], trail=-2.5 + 2.0 * math.cos(2 * st), lean=0.03 + 0.02 * sw, csway=-1.0 - 0.6 * math.cos(2 * st),
                          hemx=2.0 * math.cos(2 * st - 0.8) + 1.0, flut=math.sin(2 * st - 0.8), hx=0.5, drip=i // 2,
                          af=(101 + 3.2 * math.sin(st), 87 - abs(sw)), aa=1.55 - 0.2 * sw, ab=(30 - 2.5 * sw, 93),
                          lb=(25 - sw, 30), lf=(45 - sw, 18)))
        # the call to the canopy
        up = dict(hy=-1.5, cs=1.0, ha=-0.06)
        tele = seq(
            dict(cl=0.88, cs=1.1, face=-0.5),
            dict(lb=(21, 24), lf=(43, 12), lo=0.3, cl=0.94, hd=9, rows=0.08),
            dict(lb=(14, 18), lf=(40, 8), lo=0.6, cl=0.97, cs=1.12, hd=9, hw=4, rows=0.16, lit=0.5, lv=1),
            dict(lb=(7, 17), lf=(40, 3), lo=0.9, cl=0.99, cs=1.15, hd=10, hw=5, lv=2, lit=1, rows=0.18, seeds=4),
            dict(lb=(6, 18), lf=(41, 2), lo=0.95, cl=0.99, cs=1.17, hd=10, hw=6, lv=2, lit=1, rows=0.16, seeds=4, cw=1, buds=2, wide=1),
            dict(lb=(8, 16), lf=(39, 3), lo=0.9, cl=0.99, cs=1.13, hd=10, hw=5, lv=2, lit=1, rows=0.14, seeds=4, cw=1, buds=2, wide=1,
                 af=(107, 74), aa=-0.75, am="open", eb=-1.0, ab=(14, 75), ba=-2.9, bm="open", bo=1), **up)
        atk = seq(
            dict(lb=(18, 24), lf=(46, 18), lo=0.7, hy=1.5, ha=0.06, cl=0.95, cs=1.1, hd=10, hw=5, lv=2, lit=1, rows=0.16, seeds=3,
                 af=(108, 82), aa=0.6, am="open", eb=-1.0, ab=(24, 90), bm="open"),
            dict(lb=(20, 38), lf=(47, 27), lo=0.5, hy=2.5, ha=0.08, by=1.5, cl=0.84, cs=1.2, csway=1, hd=9, hw=4, lv=1, lit=0.5, hem=0.12,
                 af=(104, 86), aa=1.0, am="open", ab=(27, 94),
                 front=lambda cv: (scraps(cv, ((14, 26, 0.4), (27, 12, 2.0), (38, 18, 1.0), (20, 5, 2.6), (47, 8, 0.2), (56, 16, 1.4))),
                                   motes(cv, ((33, 5, 2), (9, 15, 2), (42, 26, 1)), P.spore, 1))),
            dict(lb=(24, 25), lf=(47, 17), lo=0.4, hy=-0.5, cl=0.92, csway=-1, hd=9, hem=0.05,
                 front=lambda cv: scraps(cv, ((11, 19, 1.0), (24, 7, 2.6), (39, 11, 0.3), (57, 9, 2.2)))),
            dict(lb=(27, 28), lf=(47, 18), lo=0.2, hy=0.8, cl=0.86, csway=0.6,
                 front=lambda cv: scraps(cv, ((9, 25, 2.0), (22, 12, 0.6), (40, 7, 1.2)))),
            dict(lb=(27, 25), lf=(47, 15), csway=-0.4,
                 front=lambda cv: scraps(cv, ((8, 33, 0.3), (18, 18, 2.2), (41, 4, 0.0)))),
            dict(front=lambda cv: scraps(cv, ((8, 42, 1.6), (15, 25, 0.8), (38, 6, 2.6)))))
        # the blow of the root: the fist raised, dropped
        trace = lambda cv: ring(cv, (76, 50), 45.0, -0.84, -0.12, P.sap, 2, 3)  # noqa: E731
        hold = dict(am="fist", bx=-3, lean=-0.05, cl=1.0, cb=0.28, cs=0.9, hd=10, hw=5, lv=2, lit=1, bm="claw", ab=(29, 98), eb=-1.0)
        tfr = seq(
            dict(af=(95, 90), aa=1.9, cl=0.9, bx=-1),
            dict(af=(92, 88), aa=1.7, am="fist", cl=0.95, cs=1.0, hd=9, hw=4, bx=-1.5),
            dict(af=(101, 66), aa=-0.9, am="fist", cl=1.0, cs=1.0, hd=9, hw=4, lv=1, lit=0.5, bx=-2, eb=-1.0, lean=-0.02),
            dict(hold, af=(103, 37), aa=-1.4, cb=0.12, lean=-0.04),
            dict(hold, af=(100, 20), aa=-1.55, crack=1, hy=0.5, lb=(26, 26), lf=(45, 16)),
            dict(hold, af=(99, 21), aa=-1.55, crack=1, hy=0.5, eye=0.5, bx=-4, front=trace, lb=(26, 26), lf=(45, 16), cw=1))
        puffs = (((88, 106, 4.6, 3.4, 2), (117, 106, 5.0, 3.6, 2), (86, 103.4, 2.8, 2.2, 1), (119, 103, 3.0, 2.4, 1), (114, 108, 3.4, 2.4, 0)),
                 ((83, 105, 4.6, 3.6, 2), (120, 104, 4.4, 3.8, 2), (81, 101.4, 2.8, 2.2, 1), (121, 99.6, 2.8, 2.4, 1), (116, 107, 3.0, 2.2, 0)),
                 ((78, 101, 2.4, 1.8, 2), (121, 98, 2.6, 2.0, 2), (116, 104, 1.8, 1.4, 1)))

        def dust(k):
            def fx(cv):
                for x, y, rx, ry, t in puffs[k]:
                    cv.part(line=False)
                    cv.tellipse((x, y), rx, ry, P.root, flat=T[max(0, t - 1)])
                motes(cv, (((82, 96, 2), (112, 95, 2), (123, 97, 1), (92, 98, 1)), ((78, 91, 2), (115, 88, 2), (124, 91, 1), (90, 94, 1)),
                           ((75, 95, 1), (117, 91, 1)))[k], P.bark, 1)
                if k < 2:
                    cracks(cv, ((108, 110.5, 118, 109.4), (93, 110.5, 84, 109.4)))
            return fx

        def swoosh(cv):
            """The trail of the fist: a thin crescent that ends on it, a paler edge and a stroke inside the curve."""
            for d, n0, r, t in ((0.0, 0, 1.5, 1), (0.0, 5, 0.6, 0), (-4.0, 6, 0.6, 1)):
                q = [(x + d, y - d * 0.3) for x, y in bezier((104, 12), (117, 18), (121, 34), (114, 47), 12)][n0:]
                cv.part(line=False)
                cv.tchain(q, [max(0.5, r * math.sin(PI * (i + 0.6) / len(q))) for i in range(len(q))], P.bare(P.root), flat=T[t])
        low = dict(am="fist", hd=9, hw=4, eb=1.0)
        fr = seq(
            dict(af=(103.5, 50.5), aa=0.3, eb=-1.0, bx=0, cl=0.9, cb=0.2, lv=2, lit=1, hd=10, hw=5,
                 back=swoosh),
            dict(af=(99, 99.5), aa=1.45, bx=5, by=6, lean=0.13, lb=(29, 14), lf=(48, 4), cl=0.95, cs=0.9, cb=-0.25, hem=0.2, rows=0.1, lv=1, lit=0.5,
                 front=dust(0)),
            dict(af=(99, 99.5), aa=1.45, bx=5, by=9, lean=0.16, sq=0.95, lb=(27, 24), lf=(46, 14), cl=0.86, cb=-0.2, hem=0.22, eye=0.5,
                 hy=2, front=dust(1)),
            dict(af=(99, 99.5), aa=1.45, bx=4, by=4, lean=0.09, cl=0.9, hem=0.05, front=dust(2)),
            dict(af=(99, 99.5), aa=1.45, bx=2, by=1, lean=0.03, csway=-0.6, hd=8, hw=3),
            dict(af=(100, 93), aa=1.5, am="open", bx=1, csway=0.4, hd=8, hw=3), **low)
        # the sprouts: her claws in the ground, the sap going down
        clods = ((91, 107, 2), (110, 106, 2), (107, 103, 1), (22, 107, 2), (38, 106, 1), (94, 104, 1))
        dig = dict(af=(102, 101), aa=1.57, am="open", ab=(29, 101), ba=1.6, bm="open", by=3, lean=0.07, hy=2, cl=0.98, cs=0.95)
        soil = lambda g: lambda cv: ([glow_ground(cv, a, b, g > 1) for a, b in ((97, 108), (24, 35))] if g else None,  # noqa: E731
                                     motes(cv, clods, P.bark, 1))
        tpo = seq(
            dict(dig, af=(101, 93), ab=(29, 96), by=1.5, lean=0.04, cl=0.9, am="claw", bm="claw"),
            dict(dig, front=soil(0), cl=0.94, cs=0.9, hd=9, hw=4, flut=1.0, csway=-0.6),
            dict(dig, front=soil(0), by=4, hy=0.5, ha=-0.03, cl=0.97, cs=1.02, flut=-1.0, csway=0.5, rows=-0.03, lb=(27, 30), lf=(46, 15),
                 hd=10, hw=5, lv=2, lit=1, pearls=(0.5,)),
            dict(dig, front=soil(0), by=5, hy=2.5, ha=0.03, cl=1.0, cs=1.12, flut=1.2, csway=-0.5, rows=-0.07, lb=(28, 28), lf=(47, 18),
                 hd=10, hw=5, lv=2, lit=1, pearls=(0.95, 0.2), veins=0.6),
            dict(dig, front=soil(1), hd=10, hw=6, lv=2, lit=1, veins=1.0, by=5, rows=-0.10, cb=-0.16, lb=(30, 27), lf=(48, 18), wide=1),
            dict(dig, front=soil(2), hd=10, hw=5, lv=2, lit=1, veins=1.6, by=5, rows=-0.12, cb=-0.18, lb=(30, 27), lf=(48, 18), wide=1, cw=1, bx=-1))

        def burst(k):
            pts = ((-7, -6), (-4, -11), (0, -8), (3, -13), (6, -9), (9, -5), (-9, -3), (1, -4))
            return lambda cv: [motes(cv, [(x + a * k, 109 + b * k + 3 * k * k, 2 if j % 3 else 3) for j, (a, b) in enumerate(pts)],
                                     P.bark, 1 + z) for z, x in enumerate((102, 30))]
        high = dict(cl=0.78, cs=1.1)
        po = seq(
            dict(high, by=-4, af=(102, 99), aa=1.57, am="open", ab=(29, 99), ba=1.6, bm="open", hd=10, hw=5, lv=2, lit=1, veins=1.0,
                 front=soil(2), cb=0.25, br=1),
            dict(high, by=-4, af=(106, 84), aa=0.9, am="open", ab=(22, 87), ba=2.2, bm="open", hd=9, hw=4, lv=1, lit=0.5, ha=-0.1, cb=0.3,
                 front=burst(1.0), rows=0.1),
            dict(high, by=-2, af=(110, 58), aa=-0.8, am="open", eb=-1.0, ab=(15, 66), ba=-2.5, bm="open", bo=1, hx=-3, ha=-0.15, lb=(24, 19), lf=(46, 9),
                 lo=0.3, rows=0.18, front=burst(1.5), hd=9, hw=4),
            dict(by=1.5, af=(110, 70), aa=-0.2, am="open", eb=-1.0, ab=(15, 78), ba=2.9, bm="open", bo=1, hx=-1, csway=0.8, lb=(27, 27), lf=(47, 17), hem=0.08,
                 front=burst(1.9)),
            dict(by=0.5, af=(105, 80), aa=1.1, ab=(27, 88), ba=2.0, csway=-0.6),
            dict(af=(102, 86), aa=1.45, ab=(29, 92)))
        # the bubbles: the cage opens, the palm on the ground
        kneel = dict(by=5, lean=0.10, am="flat", af=(93, 104.0), rib=4, eb=1.0, feet=((30, 110.4), (44, 109.6), (58, 110.6),
                                                                                             (74, 109.6), (83, 110.4)))
        lamp = lambda t: lambda cv: (cv.part(line=False), cv.tellipse((95.5, 106.5), 3.0, 1.5, P.sap, flat=T[t]))  # noqa: E731
        tco = seq(
            dict(rib=1, cl=0.9, hd=8),
            dict(rib=3.5, cl=0.93, hd=10, hw=4, lit=0.7, lv=1, by=1, lean=0.02),
            dict(rib=4, cl=0.97, hd=12, hw=6, lit=1, lv=2, by=2.5, lean=0.06, af=(97, 94), aa=0.9, am="palm"),
            dict(kneel, cl=0.98, hd=12, hw=6, lit=1, lv=2, pearls=(0.5,), drip=1),
            dict(kneel, cl=1.0, hd=12, hw=7, lit=1, lv=2, drip=2, cs=1.0, buds=2,
                 front=lambda cv: (lamp(1)(cv), [bubble(cv, q, 2.0) for q in ((99, 101), (105, 100), (111, 102))])),
            dict(kneel, cl=1.0, hd=12, hw=6, lit=1, lv=2, drip=3, cs=1.0, cw=1, buds=2, bx=-0.6,
                 front=lambda cv: (lamp(0)(cv), [bubble(cv, q, 2.5) for q in ((98.5, 100.5), (104.5, 98.5), (110.5, 101.5))])))
        push = dict(kneel, af=(95, 104.0), am="flat")
        cow = seq(
            dict(push, hd=6, hw=3, lit=1, lv=0, cl=0.95, bx=1,
                 front=lambda cv: [bubble(cv, q, 3.0) for q in ((100, 98), (106, 94), (112, 99))]),
            dict(push, af=(95, 99), aa=0.5, am="palm", hd=10, hw=5, lit=1, lv=1, cl=0.92, csway=-1, by=4,
                 front=lambda cv: motes(cv, ((99, 106, 1), (103, 108, 1), (106, 105, 1)), P.sap, 1)),
            dict(push, af=(98, 95), aa=0.9, am="palm", hd=9, hw=4, lit=0.6, rib=3, by=3, lean=0.06),
            dict(af=(100, 91), aa=1.2, am="open", rib=1.2, by=1.5, lean=0.03, csway=0.6, hd=9),
            dict(af=(102, 87), aa=1.45, by=0.5, csway=-0.4, hd=8),
            dict(af=(101, 88)))
        # the leap: gathered, wrung, then in the air
        near = ((38, 110.4), (48, 109.6), (60, 110.6), (74, 109.6), (88, 110.4))
        half = tuple(((a + c) / 2, y) for (a, y), (c, _) in zip(FEET, near))
        wring = dict(feet=near, af=(98, 99), aa=1.5, am="open", ab=(33, 99), bm="open", cb=0.95, cs=0.7, cl=0.95, rows=-0.18,
                     lb=(34, 34), lf=(50, 28), eb=1.0)
        split = lambda cv: cracks(cv, ((28, 110.5, 22, 109), (66, 110.6, 71, 109.4), (99, 110.5, 105, 109)))  # noqa: E731
        tbo = seq(
            dict(feet=half, by=2, cl=0.9, cb=0.2, af=(101, 90)),
            dict(wring, by=8, sq=0.97, cb=0.6, lb=(32, 30), lf=(49, 22), hd=9, hw=4),
            dict(wring, by=11, sq=0.92, hd=9, hw=5, lv=1, lit=0.5),
            dict(wring, by=11, sq=0.91, veins=1, back=split, hx=2, hy=-2, ha=-0.14, hd=10, hw=5, lv=2, lit=1),
            dict(wring, by=13, sq=0.88, veins=1, back=split, hx=2, hy=-1, ha=-0.1, hd=10, hw=6, lv=2, lit=1, wide=1),
            dict(wring, by=13, sq=0.88, bx=-1, veins=1.6, hx=2, hy=-1, ha=-0.1, hd=10, hw=5, lv=2, lit=1, wide=1, cw=1,
                 back=lambda cv: (split(cv), motes(cv, ((24, 102, 2), (17, 97, 1), (106, 104, 2), (112, 99, 2)), P.bark, 1))))
        bond = []
        for i in range(6):
            a, b = 2 * sway(i, 6), 2 * sway(i, 6, 0.3)
            tail = tuple((x + b * (0.8 - 0.1 * j), y) for j, (x, y) in enumerate(((54, 105), (60, 108), (66, 111), (70, 107), (77, 103))))
            clod = [(56 + b, 100, 2), (76 + b, 98, 2), (63, 104, 2), (71, 102, 1), (59, 95, 1)]
            if i % 2:
                clod += [(50 - i, 107, 2), (82 + i, 104, 2), (74, 109, 1)]
            bond.append(F(knot=1 + i / 6, feet=tail, by=1, sq=0.96, lean=0.05, hy=7 + 0.4 * a, ha=0.05, cb=1.05 + 0.05 * a, cs=0.7, csway=a,
                          cl=0.95, lb=(25 + 0.5 * a, 36 - a), lf=(42 - 0.5 * a, 27 + b), lo=0.3, rows=0.12 + 0.03 * b, hem=0.1 + 0.04 * a,
                          flut=0.6 * a, af=(105, 71 + 1.3 * a), aa=-0.5 + 0.08 * a, am="open", eb=-1.0, ab=(15, 84 - 1.3 * a), ba=-2.8 + 0.08 * a, bm="open",
                          hd=10, hw=5, lv=1 if i % 3 else 2, lit=0.7, wide=1, front=lambda cv, c=clod: motes(cv, c, P.bark, 1)))
        # the hatching: two sprouts from under the cloak
        summ = seq(
            dict(hem=0.35, cl=0.95, hd=9, hw=4, rows=0.06),
            dict(hem=0.5, cl=0.98, hd=10, hw=5, lv=2, lit=1, rows=0.1, front=lambda cv: [sprout(cv, q, 0, 0) for q in ((30, 97), (45, 99))]),
            dict(hem=0.42, cl=0.96, hd=10, hw=5, lv=2, lit=1, bx=1, lean=0.03, af=(109, 74), aa=0.2, am="palm", eb=-1.0,
                 front=lambda cv: [sprout(cv, q, 0.2, 0) for q in ((26, 106.4), (47, 106.8))]),
            dict(hem=0.3, cl=0.93, hd=9, hw=4, lv=1, lit=0.5, bx=1, lean=0.02, af=(108, 82), aa=0.9, am="palm", eb=-1.0,
                 front=lambda cv: [sprout(cv, q, 1, 1) for q in ((25, 107), (47, 107.2))]),
            dict(hem=0.06, by=-1, csway=-0.8, af=(105, 84), aa=1.2, front=lambda cv: [sprout(cv, q, 1, 1) for q in ((24, 104), (48, 104.4))]),
            dict(csway=0.4))
        # the roar of a new phase
        wild = dict(by=-5, ha=-0.22, hx=-2, cl=0.76, cs=1.25, lb=(7, 23), lf=(40, 8), lo=0.95, af=(110, 45), aa=-1.1, am="open",
                    ab=(13, 69), ba=-3.1, bm="open", bo=1, rows=0.14, hem=0.12, buds=2, wide=1)
        full = dict(wild, mouth=1, rib=5, hd=14, hw=8, lv=2, lit=1, cw=1)
        heart_at = (71, 63)
        rays = lambda k: [(64 + math.cos(a) * r * k * 1.05, 58 + math.sin(a) * r * k * 0.9, a) for a, r in  # noqa: E731
                          ((-2.9, 46), (-2.55, 52), (-2.2, 50), (-0.75, 58), (-0.08, 48), (0.2, 46), (2.35, 44), (2.7, 50), (0.5, 50), (-1.95, 50))]
        roar = seq(
            dict(by=4, sq=0.96, af=(94, 82), aa=2.2, ab=(36, 88), rows=-0.12, cl=0.84, cb=0.3, eye=0.5, hd=8),
            dict(wild, by=-2, af=(108, 62), aa=-0.8, eb=-1.0, ab=(15, 72), ba=-2.6, lb=(15, 24), lf=(41, 12), lo=0.6, hd=9, hw=4, lv=1, lit=0.5, ha=-0.05, hx=0),
            dict(wild, hd=10, hw=5, lv=2, lit=1, rib=1),
            full,
            dict(full, bx=1, lb=(6, 24), front=lambda cv: (scraps(cv, rays(0.72)), surge(cv, heart_at, 20, 1.3))),
            dict(full, bx=-1, lb=(8, 22), csway=1, front=lambda cv: (scraps(cv, rays(0.9)), surge(cv, heart_at, 29, 0.6))),
            dict(full, bx=1, lf=(39, 9), csway=-1, front=lambda cv: scraps(cv, [q for q in rays(1.04) if 4 < q[0] < 123 and 4 < q[1] < 108])),
            dict(by=-1, ha=-0.05, lb=(20, 25), lf=(43, 14), lo=0.4, rib=1.5, hd=10, hw=5, lv=1, lit=0.6, af=(107, 76), aa=0.7, am="open", eb=-1.0,
                 ab=(24, 82), ba=2.6, bm="open", cl=0.86, rows=0.1))
        # struck, then put to sleep
        hit = dict(bx=-3, lean=-0.05, hx=-1.5, ha=-0.14, eye=0.0, cage=0.72, lv=-1, hd=7, hem=0.16, rows=0.08, cl=0.84, csway=1.5,
                   af=(99, 86), aa=1.3, ab=(27, 91))
        hurt = [flash(F(**hit)), F(bx=-1.5, lean=-0.02, ha=-0.07, eye=0.5, cage=0.87, lv=-1, hd=8, hem=0.07, csway=0.7)]
        fell = lambda k: [(20 - 0.4 * k, 94 + 4 * k, 0.5 + k), (33, 98 + 3 * k, 2.0 - k), (46, 101 + 2.4 * k, 1.0 + k),  # noqa: E731
                          (57, 99 + 2.8 * k, 2.6 + k), (26, 101 + 2.2 * k, 0.2 - k), (110, 90 + 5 * k, 1.2 + k)]
        dim = dict(lv=-2, hd=7, cl=0.84)
        sink = dict(dim, wilt=0.8, buds=0, af=(103, 101), aa=0.7, am="open", ab=(27, 101), eb=1.0)
        on_ground = [(21, 109.6, 0.1), (107, 109.6, 3.0), (13, 109.6, 0.2), (119, 109.6, 0.0)]
        death = [
            flash(F(**hit)),
            F(**{**hit, "bx": -2, "lv": 2, "hd": 9, "hw": 6, "lit": 1, "eye": 0.5}),
            F(**{**hit, "bx": 2, "lean": 0.05, "ha": 0.05, "hx": 1, "cage": 0.9, "lv": -1, "eye": 0.5, "af": (103, 91), "aa": 1.2}),
            F(**{**dim, "lean": 0.07, "bx": 2, "by": 2, "af": (103, 101), "aa": 0.7, "am": "open", "eye": 0.5, "ha": 0.08, "eb": 1.0}),
            F(**{**sink, "wilt": 0.5, "buds": 1, "lean": 0.07, "bx": 2, "by": 3, "eye": 0.5, "ha": 0.12}),
            F(**{**sink, "lean": 0.07, "bx": 2, "by": 4, "eye": 0.5, "ha": 0.16, "front": lambda cv: scraps(cv, fell(0))}),
            F(**{**sink, "lean": 0.06, "bx": 1, "by": 9, "sq": 0.95, "eye": 0.5, "ha": 0.2, "hy": 2, "lb": (22, 34), "lf": (43, 24),
                 "front": lambda cv: scraps(cv, fell(1.5))}),
            F(**{**sink, "lean": 0.05, "bx": 0, "by": 13, "sq": 0.85, "eye": 0.5, "ha": 0.26, "hy": 4, "lb": (18, 46), "lf": (39, 34),
                 "front": lambda cv: scraps(cv, fell(2.6))}),
            F(**{**sink, "lean": 0.06, "bx": 2, "by": 16, "sq": 0.80, "eye": 0.0, "ha": 0.34, "hy": 8, "hx": -3, "lb": (24, 58), "lf": (37, 46),
                 "hem": -0.25, "rows": -0.12, "cb": 0.4, "front": lambda cv: scraps(cv, on_ground[:2])}),
            F(**{**sink, "lean": 0.06, "bx": 0, "by": 22, "sq": 0.77, "eye": 0.0, "ha": 0.5, "hy": 11, "hx": -6, "lb": (30, 66), "lf": (42, 54),
                 "hem": -0.4, "rows": -0.25, "cb": 0.4, "front": lambda cv: (scraps(cv, on_ground[:2]), self.shroud(cv, 53, 10, 0.75))}),
            self.mound(50, 8, ((-1.9, 15), (-1.3, 14)), on_ground[:3]),
            self.mound(46, 6, ((-2.2, 13), (-1.0, 12)), on_ground)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=8, events=[(0, "footstep"), (4, "footstep")]),
            clip("telegraph", tele, durations=[0.12, 0.12, 0.14, 0.14, 0.14, 0.14]),
            clip("attack", atk, durations=[0.05, 0.05, 0.06, 0.08, 0.10, 0.12], events=[(1, "fire")]),
            clip("telegraph_frappe", tfr, durations=[0.10, 0.11, 0.12, 0.13, 0.14, 0.15]),
            clip("frappe", fr, durations=[0.04, 0.04, 0.06, 0.08, 0.10, 0.12], events=[(1, "hit")]),
            clip("telegraph_pousses", tpo, durations=[0.12, 0.13, 0.14, 0.15, 0.15, 0.16]),
            clip("pousses", po, durations=[0.04, 0.05, 0.07, 0.09, 0.11, 0.12], events=[(1, "fire")]),
            clip("telegraph_coeur", tco, durations=[0.10, 0.11, 0.12, 0.12, 0.12, 0.13]),
            clip("coeur", cow, durations=[0.05, 0.05, 0.07, 0.08, 0.10, 0.12], events=[(1, "fire")]),
            clip("telegraph_bond", tbo, durations=[0.08, 0.09, 0.10, 0.10, 0.11, 0.12]),
            clip("bond", bond, fps=12, loop=True),
            clip("summon", summ, durations=[0.08, 0.08, 0.10, 0.10, 0.12, 0.12]),
            clip("roar", roar, fps=8),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=14)]  # 12 images in 0.86 s: a dead enemy is gone after 0.9 s (Enemy::kill)


emit(AieuleRacine, __name__)
