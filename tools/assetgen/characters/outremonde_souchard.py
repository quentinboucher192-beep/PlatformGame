"""Outremonde, les Racines suspendues: the Souchard (48x48, box 26x30), an old stump that walks. It hides behind its
arm of bark and slams the ground with its club of a fist; its heart of sap glows in the knot hole of its mouth."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["racines"]
BARK, FAR, LEAF = P.bark, P.far(P.bark), P.leaf
WOOD = P.root                               # the pale wood of the sawn top
SHADE = P.far(BARK)
DUST, CRACK = P.bare(P.root), P.bare(BARK)  # dust and speed lines, cracks in the ground: no outline

CX = 24.0             # the trunk's axis
REST = (40.3, 38.8)   # the club at rest (its centre), 4 pixels above the ground
ARM = (9.4, 7.6)      # upper arm, forearm


class SPose(Pose):
    DEFAULTS = dict(
        dx=0.0, dy=0.0, tilt=0.0,           # the trunk: moved, tilted about its feet
        h=24.0, wide=0.0, base=40.0,        # its height (breath, squash), widening, the row under it
        legs=(0.0, 0.0), step=(0.0, 0.0), splay=0.0,  # each foot's lift and stride, the feet apart; legs None: none
        fist=REST, bend=1.0, elbow=None, ka=0.0, guard=0.0, sh=None,  # the big arm (frame pixels); fist None: none
        back=(8.5, 35.5),                   # the small arm's fist; None: none
        crest=0.0, sw=0.0, wilt=0.0, bare=0,  # the twig: -1 laid back .. 0 .. 1 raised, sway, wilting, leaves lost
        glow=0.0, hr=2.0,                   # the heart: pulse (0.5 bright, 1 flaring, -0.5 dull, -1 out), radius
        eye=1.0, brow=0.0, mouth=0.0, face=True,
        crack=0.0, slide=None,              # death: the split runs down; the front half slides (dx, dy, rot)
        fx=None, club=None, lost=None, shard=False)  # effects; death: the club lying, a leaf, a shard of the front half


def aim(cv, rot=0.0, center=(0.0, 0.0), offset=(0.0, 0.0)):
    """The transform of the pieces drawn next (the trunk and what it carries tilt together; the rest does not)."""
    cv.t_rot, cv.t_c, cv.t_off = rot, center, offset


def local(cv):
    """The samples' centres in the canvas's own frame: the inverse of `cv.T` (to shape a piece under a tilt)."""
    x, y = cv.px - cv.t_off[0] - cv.t_c[0], cv.py - cv.t_off[1] - cv.t_c[1]
    c, s = math.cos(cv.t_rot), math.sin(cv.t_rot)
    return cv.t_c[0] + x * c + y * s, cv.t_c[1] - x * s + y * c


def split(cv, side):
    """The samples of one half of the split trunk (-1 rear, +1 front, 0: all of it): a zigzag down its middle."""
    if not side:
        return None
    lx, ly = local(cv)
    return side * (lx - 23.0 - 1.5 * (4.0 * np.abs((ly / 6.0) % 1.0 - 0.5) - 1.0)) > 0


class Souchard:
    ID = "souchard"
    W, H = 48, 48
    BOX = (11, 18, 37, 48)

    # ------------------------------------------------------------------ the pieces
    def legs(self, cv, p):
        for k, x in enumerate((16.5, 30.5)):
            x += p.step[k] + (2 * k - 1) * p.splay
            y1 = 48.0 - p.legs[k]
            cv.part()
            cv.tpoly([(x - 3.0, 38.0 + p.dy), (x + 3.0, 38.0 + p.dy), (x + 3.5, y1), (x - 3.5, y1)], FAR,
                     bevel=1.6, base=0.62)
            for j in range(3):  # three toes of root, the front one past the stump
                cv.tline((x - 3.4 + 3.0 * j, y1 - 0.5), (x - 2.4 + 3.0 * j, y1 - 0.5), BARK, inten=T[1 if j == 2 else 2])

    def small_arm(self, cv, sh, p):
        f = p.back
        e = ik2(sh, f, 6.4, 6.0, -1.0)
        cv.part()
        cv.tcapsule(sh, e, 1.7, 1.4, FAR)
        cv.tcapsule(e, f, 1.4, 1.6, FAR)
        cv.part()
        cv.tdisc(f, 2.45, FAR)

    def trunk(self, cv, p, side):
        """The barrel of bark, lit as a cylinder, its furrows, the moss and the leaves of its rear shoulder."""
        top, cut = p.base - p.h, split(cv, side)
        lx, ly = local(cv)
        t = np.clip((ly - top) / p.h, 0.0, 1.0)
        foot = np.clip((ly - (p.base - 4.5)) / 4.5, 0.0, 1.0)
        w = 12.0 + p.wide + 0.5 * np.sin(PI * t) + 2.0 * foot * foot * (3.0 - 2.0 * foot)  # a barrel on a wide base
        u = (lx - CX) / w
        mask = (np.abs(u) <= 1.0) & (ly >= top) & (ly <= p.base + 0.4 + 1.5 * np.abs(np.sin(0.72 * (lx - 10.6))))
        inten = cv.light_from_normal(0.95 * u, 0.3 * (t - 0.4), np.sqrt(np.clip(1.0 - u * u, 0.0, 1.0))) - 0.15
        for k, x0 in enumerate((14.4, 18.8, 23.4, 28.2, 32.8)):  # furrows: a dark groove, its lit lip
            d = lx - (x0 + 0.6 * np.sin(0.8 * (ly - top) + 1.7 * k))
            run = np.sin(0.55 * (ly - top) + 2.3 * k) > -0.45
            inten = inten - 0.2 * (run & (np.abs(d) < 0.5)) + 0.1 * (run & (d >= 0.5) & (d < 1.5) & (u < 0.2))
        cv.part()
        body = cv.put(mask if cut is None else mask & cut, inten.astype(np.float32), BARK)
        if side > 0:
            return
        sel = body & (lx < 18.6 + 0.8 * np.sin(1.3 * ly)) & (ly < top + 4.6 + 0.9 * np.sin(2.2 * lx))
        cv.put(sel, cv.inten, LEAF, -0.12, decal=True)
        if p.h > 16:  # two rows of leaves, a mantle hanging from the rim, over the rear shoulder
            s = 0.08 * p.sw
            for x, y, a, n, m in ((13.2, 6.6, 2.05, 6.4, P.far(LEAF)), (17.2, 7.0, 1.55, 6.8, P.far(LEAF)),
                                  (12.6, 2.6, 2.4, 6.4, LEAF), (15.6, 3.6, 1.85, 6.6, LEAF),
                                  (19.6, 3.6, 1.45, 5.6, LEAF)):
                leaf(cv, (x, top + y), a + s, n, 2.0, m)

    def cut_top(self, cv, p, side):
        """The sawn top: pale wood, its rings, the lit rim; a splinter standing at the back."""
        top, cut = p.base - p.h, split(cv, side)
        rx = 12.0 + p.wide
        if side <= 0:
            cv.part()
            cv.tpoly([(12.3, top + 0.5), (13.0, top - 6.6), (14.6, top - 2.6), (15.8, top - 0.5)], BARK,
                     bevel=1.0, base=0.74)
        cv.part()
        m = cv.tellipse((CX, top), rx, 3.0, WOOD, flat=T[0], clip=cut)
        cv.tellipse((CX + 0.9, top + 0.6), rx, 3.0, WOOD, flat=T[1], clip=m)
        if side > 0:  # the fallen half: too tilted for its rings to read
            m &= False
        cv.tellipse((CX + 0.6, top + 0.3), rx - 3.4, 1.9, WOOD, flat=T[2], clip=m)   # two rings and the pith
        cv.tellipse((CX + 0.6, top + 0.3), rx - 5.0, 1.1, WOOD, flat=T[1], clip=m)
        cv.tellipse((CX + 0.6, top + 0.3), 1.6, 0.56, WOOD, flat=T[3], clip=m)
        if p.slide is not None or p.h < 16:  # broken: splinters stand on the rim
            for x, hgt in ((19.5, 3.4), (29.5, 4.4)):
                if side == 0 or side < 0 and x < 23.0:
                    cv.part()
                    cv.tpoly([(x - 1.3, top + 1.0), (x - 0.2, top - hgt), (x + 1.4, top + 1.0)], BARK,
                             bevel=1.0, base=0.74)

    def crest(self, cv, p):
        """The twig growing from the top, at the back, and its three leaves: laid back, at rest, or raised."""
        top = p.base - p.h
        c, w = p.crest, p.wilt
        up, back = max(0.0, c), max(0.0, -c)
        b = (17.0, top - 1.6)
        sa = -PI / 2 - 0.12 + 0.16 * up - 1.0 * back + 0.13 * p.sw + 1.5 * w  # the stem's direction
        ln = 5.4 - 1.1 * up - 0.6 * back - 1.2 * w  # raised, the leaves grow and their knot sinks: they stay in the frame
        k = polar(b, sa, ln)
        mid = polar(b, -PI / 2 - 0.1 * back, ln * 0.55)
        cv.part()
        cv.tchain(bezier(b, lerp2(b, mid, 0.6), mid, k, 5), [0.9, 0.85, 0.75, 0.65, 0.6], FAR)
        rest, high, low, hang = (-1.2, 0.5, 1.75), (-0.95, 0.0, 0.95), (-0.55, -0.1, 0.35), (0.5, 0.1, -0.3)
        for j in (0, 2, 1)[:3 - p.bare]:  # the middle leaf on top
            a = rest[j] + (high[j] - rest[j]) * up + (low[j] - rest[j]) * back
            a = sa + a + 0.16 * p.sw * (j - 1)
            if w:
                a = a + (PI / 2 + hang[j] - a) * w  # hanging
            m = P.far(LEAF) if (j == 0 and up <= 0.5 or w > 0.5) else LEAF
            n = (6.6 if j == 1 else 6.0) + 1.5 * up - 0.8 * w
            tip = leaf(cv, k, a, n, 2.1, m)
            if w < 0.5:  # the pale tip
                cv.tline(lerp2(k, tip, 0.72), lerp2(k, tip, 0.9), m, inten=T[0], decal=True)

    def face(self, cv, p, fy):
        lx, ly = local(cv)
        sel = (lx > 22.4) & (lx < 35.6) & (ly > fy(22.4)) & (ly < fy(26.8))  # the sockets, in the brow's shadow
        cv.put(sel, cv.inten, BARK, -0.24, decal=True)
        for ex in (25.0, 31.0) if p.slide is None else ():
            eye(cv, (ex, fy(25.0)), 1.0, P.eye, open=p.eye, lid=BARK)
        cv.part()  # the brow, an overhang of bark
        cv.tcapsule((21.6, fy(21.5) + 0.7 * p.brow), (35.4, fy(21.7) + 1.2 * p.brow), 1.2, 1.05, BARK, bias=-0.06)
        c = (28.0, fy(32.0))
        rx, ry = 4.0 + 1.5 * p.mouth, 3.0 + 1.5 * p.mouth
        cv.part(line=False)  # the knot hole: a lip of bark, lit at the top left
        lip = 1.0 if p.slide is None else 0.4
        m = cv.tellipse(c, rx + lip, ry + lip, BARK, flat=T[3], decal=True)
        cv.tellipse((c[0] - 0.7, c[1] - 0.7), rx + lip, ry + lip, BARK, flat=T[1], decal=True, clip=m)
        cv.tellipse(c, rx, ry, DARK, flat=T[0], decal=True)
        if p.glow >= 0.75:  # flaring: the whole hole is lit from inside, its dark rim stays
            cv.tellipse(c, rx - 0.7, ry - 0.7, P.sap, flat=T[3], decal=True)
            cv.tellipse(c, rx - 1.6, ry - 1.2, P.sap, flat=T[2], decal=True)
        heart(cv, c, p.hr, P.sap, pulse=p.glow, halo=p.glow < 0.75)

    def fist(self, cv, f, ka):
        """The club: a round knot of wood, three pale spines on its front."""
        for a in (ka - 0.8, ka + 0.8, ka):
            at = frame(f, a)
            cv.part()
            cv.tpoly([at(3.6, -1.7), at(6.6, -0.5), at(6.6, 0.5), at(3.6, 1.7)], WOOD, bevel=0.8, base=0.86)
            cv.tline(at(5.4, 0.0), at(6.3, 0.0), WOOD, inten=T[0], decal=True)
        cv.part()
        m = cv.tdisc(f, 4.9, BARK, bias=-0.02)
        cv.tdisc((f[0] + 0.7, f[1] + 0.7), 2.4, BARK, flat=T[3], decal=True, clip=m)  # the knot's ring
        cv.tdisc((f[0] + 0.4, f[1] + 0.4), 1.25, BARK, flat=T[2], decal=True, clip=m)

    def big_arm(self, cv, sh, p):
        f, g = p.fist, p.guard
        reach = math.hypot(f[0] - sh[0], f[1] - sh[1]) / (ARM[0] + ARM[1] - 0.4)
        s = max(1.0, reach)  # it stretches at the top of the wind-up and on the blow
        e = p.elbow or ik2(sh, f, ARM[0] * s, ARM[1] * s, p.bend)
        if g > 0.9:  # raised as a shield, it casts its shadow on the trunk
            for a, b, ra, rb in ((e, f, 6.4, 6.8), (sh, e, 4.4, 5.0)):
                cv.tcapsule(a, b, ra, rb, SHADE, flat=T[3], decal=True, within=lambda px, py: py > sh[1] - 6.0)
        cv.part()
        cv.tcapsule(sh, e, 3.2, 2.8, BARK, bias=-0.1)
        cv.part()
        cv.tcapsule(e, f, 2.9 + 1.6 * g, 3.6 + 1.0 * g, BARK, bias=-0.06)
        if g > 0.5:  # its plates of bark show a pale edge, and so does its whole rear side
            ax, ay = f[0] - e[0], f[1] - e[1]
            n = math.hypot(ax, ay) or 1.0
            ax, ay = ax / n, ay / n
            for q in (0.02, 0.34):
                c = lerp2(e, f, q)
                a, b = (c[0] + ay * 4.2, c[1] - ax * 4.2), (c[0] - ay * 4.2, c[1] + ax * 4.2)
                cv.tline(a, b, BARK, inten=T[4], decal=True)
                cv.tline((a[0] + ax, a[1] + ay), (b[0] + ax, b[1] + ay), BARK, inten=T[0], decal=True)
            o = 2.4 + 1.6 * g
            cv.tline((e[0] - o, e[1] + 2.0), (f[0] - o, f[1] + 3.0), BARK, inten=T[0], decal=True)
        for q, a, m in ((1.2, 1.15, P.far(LEAF)), (-0.6, 1.9, LEAF))[g > 0.5:]:  # two leaves lie on the shoulder
            leaf(cv, (sh[0] + q, sh[1] - 2.6), a + 0.06 * p.sw, 5.6, 1.9, m)
        self.fist(cv, f, p.ka)

    def effects(self, cv, p):
        name, t = p.fx
        cv.part(line=False)
        if name == "trail":  # the club's fall: a crescent behind it
            for dx, r, tone in ((-0.5, 1.2, 1), (0.6, 0.56, 0)):
                pts = bezier((37.5, 4.0), (42.5 + dx, 5.0), (44.6 + dx, 10.0), (43.6 + dx, 20.0), 8)[0 if tone else 4:]
                cv.tchain(pts, [0.56 + (r - 0.56) * k / (len(pts) - 1) for k in range(len(pts))], DUST,
                          flat=T[tone])
        elif name == "shake":  # held at its highest, trembling
            f = p.fist
            for sx in (-1, 1):
                cv.tline((f[0] - 0.6 + sx * 6.4, f[1] - 2.0), (f[0] - 0.6 + sx * 6.4, f[1] + 1.5), DUST, inten=T[1])
            cv.tline((f[0] - 8.6, f[1] + 0.5), (f[0] - 8.6, f[1] + 2.5), DUST, inten=T[2])
        elif name == "impact":  # the ground cracks, dust shoots along it each side; `t` 0, 0.5: wider, thinner
            f = p.fist
            for sx in (-1, 1):
                x = f[0] + sx * 7.0
                r0, r1 = 1.7 - 1.4 * t, 0.7 - 0.2 * t  # a low puff, drawn out away from the club
                a = (x + sx * (1.2 + 1.2 * t), 47.0 - r0)
                b = (min(46.9 - r1, x + sx * (3.4 + 2.4 * t)), 47.0 - r1)
                m = cv.tcapsule(a, b, r0, r1, DUST, flat=T[1])
                cv.tcapsule((a[0] - 0.4, a[1] - 1.2), (b[0] - 0.4 - 0.6 * sx, b[1] - 1.0), r0, r1, DUST, flat=T[0], clip=m)
                cv.tline((x - 0.5 * sx, 47.5), (min(46.5, x + 3.0 * sx), 47.5), CRACK, inten=T[2])

    def remains(self, cv, p):
        """Death: the club lying on the right, a shard of the front half against the stump, a leaf on the ground."""
        if p.club:
            f = p.club
            cv.part()
            cv.tcapsule((f[0] - 6.6, 46.0), (f[0] - 2.0, f[1] + 1.0), 2.0, 2.8, BARK, bias=-0.1)
            self.fist(cv, f, -0.5)
        if p.shard:
            cv.part()
            pts = [(23.6, 47.6), (25.4, 42.0), (27.4, 43.0), (30.4, 36.4), (32.6, 40.0), (35.4, 39.2), (36.4, 47.6)]
            cv.tpoly([(x + 1.0 * (1 if x > 30 else -1), y - 1.0) for x, y in pts], DARK, flat=T[0])  # its own contour
            cv.part()
            cv.tpoly(pts, BARK, bevel=1.4, base=0.6)
            cv.tpoly([(27.0, 47.6), (28.0, 44.0), (30.6, 40.4), (33.4, 42.6), (33.8, 47.6)], WOOD, flat=T[1], decal=True)
            for x in (29.4, 31.8):  # the grain of its broken face
                cv.tline((x, 43.6), (x - 0.4, 47.0), WOOD, inten=T[2], decal=True)
            for x, y in ((6.5, 46.6), (10.0, 47.0)):  # chips of bark
                cv.part()
                cv.tpoly([(x - 1.4, 47.6), (x, y - 1.4), (x + 1.4, 47.6)], BARK, bevel=0.8, base=0.8)
        if p.lost:
            leaf(cv, p.lost, PI + 0.08, 5.4, 1.5, P.far(LEAF))

    # ------------------------------------------------------------------ one frame
    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        body = dict(rot=p.tilt, center=(CX, 47.0), offset=(p.dx, p.dy))

        def fy(y):  # a height of the idle trunk, on this one (breathing, squashed, cut down)
            return p.base - (40.0 - y) * p.h / 24.0
        aim(cv, **body)
        sh, sh2 = cv.T((36.2, fy(24.2))), cv.T((12.6, fy(25.0)))
        aim(cv)
        if p.back is not None:
            self.small_arm(cv, sh2, p)
        if p.legs is not None:
            self.legs(cv, p)
        halves = [(0, body)]
        if p.slide is not None:
            sx, sy, sr = p.slide
            halves = [(-1, body), (1, dict(rot=p.tilt + sr, center=(32.0, p.base), offset=(p.dx + sx, p.dy + sy)))]
        for side, tf in halves:
            aim(cv, **tf)
            self.trunk(cv, p, side)
            self.cut_top(cv, p, side)
            if side <= 0:
                self.crest(cv, p)
            if side >= 0 and p.face:
                self.face(cv, p, fy)
            if p.crack and not side:  # the split, before the halves part: a notch in the top, narrower at the foot
                lx, ly = local(cv)
                top, edge = p.base - p.h, split(cv, 1)
                line = edge & ~np.roll(edge, cv.R, 1)
                line |= np.roll(line, cv.R, 1) & (ly < top + 0.6 * p.h)
                run = (ly > top - 3.0) & (ly < top + p.crack * p.h)
                cv.put(np.roll(line, -cv.R, 1) & run & (ly > top + 2.0), T[1], BARK, decal=True)  # its lit lip
                cv.put(line & run, T[4], DARK, decal=True)
        aim(cv)
        self.remains(cv, p)
        if p.fx and p.fx[0] == "trail":
            self.effects(cv, p)
        if p.fist is not None:
            self.big_arm(cv, p.sh or sh, p)
        if p.fx and p.fx[0] != "trail":
            self.effects(cv, p)
        img = finish(cv)
        if Canvas.SCALE == 1:  # nothing may be cut by the frame: only the outline reaches its sides and top
            edge = np.concatenate([img[0], img[:, 0], img[:, -1]])
            edge = edge[(edge[:, 3] > 0) & (edge[:, :3] != OUTLINE[:3]).any(1)]
            assert not len(edge), "souchard: cut by the frame"
        return img

    # ------------------------------------------------------------------ the sheet
    def clips(self):
        F = lambda **kw: self.draw(SPose(**kw))  # noqa: E731
        fx, fyy = REST

        idle = [F(h=24 + b, fist=(fx, fyy - a), back=(8.5, 35.5 - a), sw=s, glow=g)
                for b, a, s, g in ((0, 0, 0.0, 0.0), (1, 0, 0.5, 0.0), (1, 1, 1.0, 0.5), (0, 1, 0.5, 0.0))]

        walk = []
        for i in range(6):
            st = TAU * i / 6
            feet = [gait(st, ph, 1.2, 2.3) for ph in (TAU / 3, TAU / 3 + PI)]  # they land on frames 1 and 4
            lift = [round(-f[1]) for f in feet]
            land = i in (1, 4)
            walk.append(F(legs=lift, step=[f[0] for f in feet], dy=1.0 if land else 0.0,
                          tilt=0.035 * (lift[0] - lift[1]) / 2.0,  # it leans on the foot that stands
                          fist=(fx - 2.0 + 2.0 * math.sin(st - 0.6), fyy - 0.6 * abs(math.sin(st - 0.6))),
                          back=(8.5 - 1.5 * math.sin(st - 0.6), 35.5), sw=1.4 * math.sin(st - 1.6),
                          glow=0.5 if land else 0.0))

        defend = [
            F(fist=(37.5, 31.5), elbow=(40.0, 34.5), guard=0.2, brow=0.5, crest=-0.4, back=(7.5, 36.5)),
            F(fist=(33.0, 25.0), elbow=(34.8, 36.0), guard=0.8, brow=1.0, eye=0.5, crest=-0.8, back=(6.5, 38.0),
              h=23.5),
            F(fist=(28.0, 25.0), elbow=(28.5, 36.6), guard=1.0, brow=1.0, eye=0.5, crest=-1.0, back=(5.5, 39.5),
              h=23.0, tilt=-0.02),
        ]

        telegraph = [
            F(fist=(37.5, 42.0), ka=0.5, h=23.0, tilt=0.03, crest=0.4, glow=0.5, brow=0.5),
            F(fist=(40.2, 20.0), elbow=(41.5, 29.0), ka=-0.5, crest=0.7, glow=1.0, brow=0.6),
            F(fist=(38.5, 9.0), bend=-1.0, ka=0.3, h=24.5, crest=1.0, glow=1.0, brow=0.8, mouth=0.4),
            F(fist=(37.0, 8.0), bend=-1.0, ka=0.3, h=25.0, tilt=-0.06, crest=1.0, glow=1.0, hr=3.0, brow=1.0,
              mouth=1.0, back=(6.5, 34.0)),
            F(fist=(39.0, 6.6), bend=-1.0, ka=0.6, h=25.0, tilt=-0.06, crest=1.0, glow=1.0, hr=3.0, brow=1.0,
              mouth=1.0, eye=0.5, back=(6.0, 33.0), fx=("shake", 0)),
        ]

        hit = (36.3, 42.8)
        attack = [
            F(fist=(40.5, 20.0), elbow=(38.0, 31.0), ka=1.2, tilt=0.05, crest=0.4, sw=-1.5, glow=1.0, hr=3.0,
              brow=1.0, mouth=1.0, fx=("trail", 0)),
            F(fist=hit, ka=0.0, h=21.5, wide=0.8, dy=1.0, tilt=0.07, splay=1.0, crest=0.2, sw=2.0, glow=1.0,
              hr=3.0, brow=1.0, mouth=1.0, eye=0.5, back=(7.0, 38.0), fx=("impact", 0.0)),
            F(fist=hit, ka=0.0, h=25.0, tilt=0.0, crest=0.0, sw=-1.0, glow=0.5, brow=0.5, mouth=0.5,
              fx=("impact", 0.5)),
            F(fist=(hit[0], hit[1] - 3.0), ka=0.3, glow=0.5, sw=0.5),
        ]

        ouch = dict(eye=0.0, glow=-0.5, crest=-0.6, brow=-0.5)
        hurt = [flash(F(tilt=-0.06, fist=(fx - 2.0, fyy - 2.0), back=(6.5, 33.5), **ouch), 0.5),
                F(tilt=-0.03, fist=(fx - 1.0, fyy - 1.0), back=(7.5, 34.5), **ouch)]

        dead = dict(eye=0.0, glow=-1.0, brow=-0.5)
        lying = (40.2, 42.8)
        death = [
            flash(F(tilt=-0.06, fist=(fx - 2.0, fyy - 2.0), back=(6.5, 33.5), **ouch), 0.5),
            F(tilt=-0.04, fist=(fx - 0.5, fyy), crest=-0.3, wilt=0.15, **dead),
            F(tilt=-0.02, fist=(40.5, 41.0), sh=(37.0, 30.0), elbow=(37.5, 36.0), ka=0.5, crest=-0.2, wilt=0.3,
              back=(8.0, 37.0), **dead),
            F(dy=1.0, splay=1.0, fist=None, club=lying, crack=1.0, wilt=0.5, back=(7.5, 38.5), **dead),
            F(dx=-3.0, dy=4.0, splay=2.0, h=21.0, base=40.0, fist=None, club=lying, slide=(2.5, 3.0, 0.2), wilt=0.75,
              back=(6.5, 41.5), **dead),
            F(h=10.0, base=48.0, legs=None, back=None, fist=None, face=False, club=lying, wilt=1.0, shard=True),
            F(h=8.0, base=48.0, legs=None, back=None, fist=None, face=False, club=lying, wilt=1.0, bare=1,
              lost=(9.5, 46.6)),
        ]

        return [
            clip("idle", idle, fps=5),
            clip("walk", walk, fps=7, events=[(1, "footstep"), (4, "footstep")]),
            clip("defend", defend, durations=[0.08, 0.10, 0.20]),
            clip("telegraph", telegraph, durations=[0.14, 0.16, 0.18, 0.18, 0.20]),
            clip("attack", attack, durations=[0.05, 0.07, 0.10, 0.12], events=[(1, "hit")]),
            clip("hurt", hurt, fps=12),
            clip("death", death, fps=9),
        ]


emit(Souchard, __name__)
