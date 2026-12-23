"""Outremonde, les Sables creux: the Voilesel (36x32, box 16x22, flying), a pleated veil of salt with false eyes, hinged on a heart: it shows itself in three places."""
from outremonde_common import *  # noqa: F401,F403
from outremonde_common import _moved
from raster import lerp
import raster

P = PAL["sables"]
C = (18, 23)  # the heart, and the hinge of the veil: everything turns about it
# the veil open: its five points and the hollows around them, (angle, length) from C
TIPS = [(-2.62, 16.0), (-2.16, 17.4), (-1.69, 20.0), (-1.18, 17.6), (-0.74, 15.6)]
DIPS = [(-2.98, 12.0), (-2.38, 13.6), (-1.93, 15.4), (-1.43, 15.4), (-0.95, 13.4), (-0.40, 11.0)]
RAIN = ((7.5, 13.5), (11.5, 18.5), (14.5, 9.5), (17.5, 15.5), (21.5, 11.5), (24.5, 19.5), (27.5, 15.5), (25.5, 27.5), (30.5, 24.5))  # what is left of the veil
TONES = [(0, 2), (1, 2), (1, 3), (2, 3), (2, 4)]  # the two faces of each pleat, the one towards the light first


class VPose(Pose):
    # open: the veil 1 .. 0 (a blade), sway: its points aside, haze: the hot air bends it, up: the needles, wag: the ribbon,
    # drop: per pleat (dx, dy, turn) once it has come off, None: gone; stub: pleats snapped short, holes: torn; apart: the needles further out, split: the hinge in slabs, ln: the blade, slip: the streaks fall behind
    DEFAULTS = dict(dx=0, dy=0, rot=0.0, open=1.0, sway=(0, 0, 0, 0, 0), haze=0.0, rim=None, up=0.0, glow=0.0, crack=False,
                    wag=0.0, run=None, bits=(), glint=(), trail=0, spark=False, drop=None, stub=(), holes=False,
                    veil=True, body=True, needles=True, ribbon=True, swept=False, apart=0.0, split=False, ln=23.0, slip=0)


class Voilesel:
    ID = "voilesel"
    REGION = "sables"
    W, H = 36, 32
    BOX = (10, 6, 26, 28)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.rot, center=C, offset=(p.dx, p.dy))
        if p.trail:
            self.trail(cv, p.trail, p.slip)
        behind = p.rot > 0.5  # the veil passes in front of its needles
        if p.needles and behind:
            self.needles(cv, p)
        if p.veil:
            self.veil(cv, p)
        if p.body and p.ribbon:
            self.ribbon(cv, p.wag)
        if p.needles and not behind:
            self.needles(cv, p)
        if p.body:
            self.hinge(cv, p.split, 1.5 * p.apart)
            fulgurite(cv, C, 3.0, P.fulgur, pulse=p.glow, crack=p.crack, halo=False)
        cv.part(line=False)
        if p.run is not None:
            trickle(cv, (19.5, 28), 4.5, p.run, P.dust, n=1, thread=0.0)
        for q in p.bits:
            cv.disc(q, 0.56, P.dust, flat=T[0])
        for q in p.glint:
            cv.disc(q, 0.56, P.brine, flat=T[0])
        if p.spark:
            x, y = cv.T(polar(C, -PI / 2, 21))
            x, y = math.floor(x) + 0.5, math.floor(y) + 0.5
            cv.capsule((x - 2, y), (x + 2, y), 0.55, 0.55, P.flare, flat=T[0])
            cv.capsule((x, y - 2), (x, y + 2), 0.55, 0.55, P.flare, flat=T[0])
        return finish(cv)

    def veil(self, cv, p):
        k = p.open
        if k < 0.4 and not p.drop:
            return self.blade(cv, p)
        salt = P.salt if p.body or p.drop else P.bare(P.salt)  # a copy has no outline
        f = min(1.0, max(0.0, 1 - k) / 0.8)  # folding, points and hollows draw level into a spearhead
        tips = [(a, lerp(d, e, f)) for (a, d), e in zip(TIPS, (12.5, 16.0, 23.0 if k < 0.3 else 20.5, 16.0, 12.5))]
        dips = [(a, lerp(d, e, f)) for (a, d), e in zip(DIPS, (9.0, 14.0, 17.0, 17.0, 14.0, 9.0))]
        at = lambda q, side=0.0: polar(polar(C, -PI / 2 + (q[0] + PI / 2) * k, q[1]), (q[0] + PI / 2) * k, side)  # noqa: E731
        whole = np.zeros(cv.mat.shape, bool)
        q = cv.T(C)
        high = (cv.px - q[0]) * math.sin(cv.t_rot) - (cv.py - q[1]) * math.cos(cv.t_rot)  # over the hinge, along the body
        cv.part(line=False)
        for i in (0, 4, 1, 3, 2):
            tip, a, b, foot = at(tips[i], p.sway[i]), at(dips[i]), at(dips[i + 1]), C
            if p.drop:
                if p.drop[i] is None:
                    continue
                mx, my, turn = p.drop[i]
                mid = lerp2(C, tip, 0.6)
                foot = lerp2(C, tip, 0.35)
                spin = lambda z: tuple(np.add(polar(mid, math.atan2(z[1] - mid[1], z[0] - mid[0]) + turn, math.dist(z, mid)), (mx, my)))  # noqa: E731
                tip, a, b, foot = spin(tip), spin(a), spin(b), spin(foot)
                cv.part()
            if i in p.stub:
                tip = lerp2(foot, tip, 0.62)
            blunt = polar(lerp2(tip, foot, 1.0 / max(1.0, math.dist(tip, foot))), math.atan2(b[1] - a[1], b[0] - a[0]), 2.3)  # cut aslant, a blade and no leaf
            for side, (z, tone) in enumerate(zip((a, b), TONES[i])):
                m = cv.tpoly([foot, z, blunt, tip] if side else [foot, z, tip], salt, flat=T[tone])
                if k > 0.7 and not p.drop:  # two beds of salt: the lower one a tone deeper, the lit edge of the upper one over it, level through all the pleats
                    cv.put(m & (high < 7.0), T[min(4, tone + 1)], salt, decal=True)
                    cv.put(m & (np.abs(high - 7.5) < 0.5), T[max(0, tone - 1)], salt, decal=True)
                whole |= m
            cv.tline(lerp2(foot, tip, 0.25), lerp2(foot, tip, 0.95), salt, inten=T[3], decal=True)
        rim = whole & (cv.mat >= 0) & ~(_moved(whole, 1, 0, cv) & _moved(whole, 0, 1, cv))
        cv.put(rim & (np.hypot(cv.px - q[0], cv.py - q[1]) > 7), T[0], p.rim or salt, decal=True)
        if p.holes:  # torn from its edge inwards, three wedges of three depths
            far, turn = np.hypot(cv.px - q[0], cv.py - q[1]), np.arctan2(cv.py - q[1], cv.px - q[0])
            for a, r0, w in ((-2.36, 8.0, 0.36), (-1.36, 9.5, 0.5), (-0.93, 6.5, 0.26)):
                cv.erase((far > r0) & (np.abs(turn - a) * far < (far - r0) * w + 0.3))
        if p.haze:  # the veil alone seen through hot air: its rows slide, one way then the other
            for y in range(cv.mat.shape[0]):
                d = int(round(p.haze * math.sin((y + 0.5) / cv.R * TAU / 7.0) * cv.R))
                for layer in (cv.mat, cv.inten, cv.pid):
                    layer[y] = np.roll(layer[y], d)
        if not p.drop:
            for z in dips[2:4]:  # the false eyes, in the hollow of two pleats: the haze leaves them alone
                bead(cv, at((z[0], 10.5)), P.eye if p.glow > -1 else P.far(P.far(P.far(P.amber))), 2, 2)

    def blade(self, cv, p):  # folded: a razor of two faces and one ridge; not quite shut, two short pleats beside it
        at = lambda u, v: polar(polar(C, -PI / 2, u), 0.0, v)  # noqa: E731
        wide = p.open > 0.25
        cv.part()
        if wide:
            whole = cv.tpoly([C, at(8, -3.6), at(17, -5.0), at(18, -3.6), at(15, -2.0)], P.salt, flat=T[1])
            whole |= cv.tpoly([C, at(8, 3.6), at(16, 5.0), at(17, 3.4), at(14, 2.0)], P.salt, flat=T[3])
            up, down = [C, at(15, -2.6), at(p.ln - 2, 0)], [C, at(15, 2.6), at(p.ln - 3, 1.2), at(p.ln - 2, 0)]
        else:
            up = [at(0, -1.2), at(7, -1.9), at(13, -2.6), at(18, -1.8), at(p.ln, 0), at(0, 0)]
            down = [at(0, 1.2), at(7, 1.9), at(13, 2.6), at(18, 1.8), at(p.ln - 1, 0.9), at(p.ln, 0), at(0, 0)]
        m = cv.tpoly(down, P.salt, flat=T[3 - wide]) | cv.tpoly(up, P.salt, flat=T[1])
        if wide:
            for v in (-1, 1):
                cv.tline(at(4, 0.7 * v), at(14.5, 2.4 * v), P.salt, inten=T[4], decal=True)
            whole |= m
            bead(cv, at(9.5, 0), P.eye, 2, 1)
        else:
            whole = m
        rim = whole & ~(_moved(whole, 1, 0, cv) & _moved(whole, 0, 1, cv))
        q = cv.T(C)
        cv.put(rim & (cv.mat >= 0) & (np.hypot(cv.px - q[0], cv.py - q[1]) > 5), T[0], P.salt, decal=True)

    def needles(self, cv, p):  # two needles of amber on both sides of the heart, upright whatever the body does
        rot, cv.t_rot = cv.t_rot, 0.0
        for s in (-1, 1) if p.needles is True else (p.needles,):
            base = (C[0] + s * (6.5 + (1.5 if p.rot > 0.5 else 2.0) * p.up + p.apart), C[1] - 1.0)
            a = (PI - 0.5 if s < 0 else 0.5) + p.up * (PI / 2 + 0.5) * -s
            if p.rot > 0.5 and not p.swept and p.up > 0.5:  # rooted on the two edges of the hinge that lies down
                base, a = (C[0] + (-4.5 if s < 0 else 3.5), C[1] - 4.0), -PI / 2 - (0.30 if s < 0 else 0.12)
            if p.swept:  # folded back by the speed, like the fletching of an arrow
                base, a = (C[0] - 2, C[1] + s * 5), PI - s * (0.45 + 0.05 * p.slip)
            if p.up > 0.85 and p.rot < 0.5:  # upright: a quarter of a pixel aside, two pixels then one, never two all along
                base = math.floor(base[0]) + 0.25, base[1]
            x, y = cv.T(base)
            room = (x - 2.5 if s < 0 else self.W - 2.5 - x) / max(0.05, abs(math.cos(a)))
            self.needle(cv, base, a, min(7.0 + (11.0 if p.rot < 0.5 else 4.5) * max(0.0, p.up - 0.4) / 0.6, room, (y - 2.5) / max(0.05, -math.sin(a))))
        cv.t_rot = rot

    def needle(self, cv, base, a, ln):  # thick near its foot, one pixel at its point; the shaded side darker
        cv.part()
        at = frame(base, a)
        m = cv.tchain([at(0, 0), at(0.25 * ln, 0), at(0.5 * ln, 0), at(0.75 * ln, 0), at(ln, 0)], [0.7, 1.2, 1.0, 0.6, 0.5], P.amber, flat=T[2])
        steep = abs(math.sin(a)) > 0.7
        cv.put(m & _moved(m, -steep, -(not steep), cv), T[0], P.amber, decal=True)
        cv.tcapsule(at(-0.5, 0), at(1.2, 0), 1.1, 1.1, P.amber, flat=T[3], decal=True, clip=m)

    def hinge(self, cv, split=False, arms=0.0):  # a cup of sandstone in lying beds; dead, its slabs slide off one another
        x, y = C
        cv.part()
        for i, (w0, w1, y0, y1, tone) in enumerate(((6, 6, 0, 1, 0), (6, 5.5, 1, 2, 2), (4.5, 4.5, 2, 3, 4), (5, 4.5, 3, 4, 1), (4.5, 4, 4, 5, 2), (2.5, 2, 5, 6, 3))):
            dx, dy = ((-1.0, 0.0), (3.0, 0.0), (-2.5, 0.0))[i // 2] if split else (0.0, 0.0)
            if i < 2:  # its upper slab slides out to carry the needles
                w0, w1 = w0 + arms, w1 + arms
            if split and i % 2 == 0:
                cv.part()
            cv.tpoly([(x - w0 + dx, y + y0 + dy), (x + w0 + dx, y + y0 + dy), (x + w1 + dx, y + y1 + dy), (x - w1 + dx, y + y1 + dy)], P.sandstone, flat=T[tone])

    def ribbon(self, cv, wag):  # the sand it trails, behind it, or hanging when it points at you
        rot, off, foot = cv.t_rot, cv.t_off, cv.T((C[0] - 1, C[1] + 5.5))
        cv.t_rot, cv.t_off = 0.0, (0.0, 0.0)
        ln = min(12.0, (foot[0] - 2) / max(0.1, math.cos(0.75 * rot)))
        pts = wave(root_pts(foot, 2.95 - 0.75 * rot, ln, n=6), 1.3, wag)
        low = max(y for _, y in pts)
        if low > self.H - 2.5:  # its point closes inside the frame
            k = (self.H - 2.5 - foot[1]) / max(0.1, low - foot[1])
            pts = [(x, foot[1] + (y - foot[1]) * max(-0.3, k)) for x, y in pts]
        cv.part(line=False)
        for q, tone in ((pts, 2), (pts[:5], 1), (pts[:3], 0)):  # paler where it leaves the hinge
            cv.tchain(q, [1.0 - 0.09 * i for i in range(len(q))], P.dust, flat=T[tone])
        cv.t_rot, cv.t_off = rot, off

    def trail(self, cv, ln, slip):  # streaks of salt along the back and the belly of the blade, and out of the hinge; paler where they leave
        cv.part(line=False)
        for v, u, k in ((-4.2, 15.0, 1.0), (0.0, -5.0, 1.0), (4.2, 11.0, 0.7)):
            a, b = (polar(polar(C, -PI / 2, z), 0.0, v) for z in (u - slip, u - slip - ln * k))
            if u < 0:  # not past the edge of the frame
                b = lerp2(a, b, min(1.0, (cv.T(a)[0] - 2.0) / (ln * k)))
            w = 0.55 if u < 0 else 0.9
            cv.tcapsule(a, b, w, 0.5, P.brine, flat=T[2])
            cv.tcapsule(a, lerp2(a, b, 0.6), w, 0.8 * w, P.brine, flat=T[1])

    def clips(self):
        F = lambda **kw: self.draw(VPose(**kw))  # noqa: E731
        W = lambda i: tuple(1.0 * math.sin(TAU * i / 4 + 1.2 * j) for j in range(5))  # noqa: E731

        def haunted(dx, k, **kw):  # the copies, behind the needles, are the veil alone: no heart, a pale edge and no outline
            ghost = flash(F(**{**kw, "body": False, "needles": False, "run": None, "rim": None}), 0.35, P.salt.ramp[0])
            solid = ghost[..., 3] > 0
            n = Canvas.SCALE
            edge = solid & ~np.logical_and.reduce([raster._shifted(solid, y, x) for y, x in ((0, n), (0, -n), (n, 0), (-n, 0))])
            ghost[..., 3] = np.round(ghost[..., 3] * k).astype(np.uint8)
            ghost[edge] = (*P.salt.ramp[0][:3], int(min(1.0, 1.8 * k) * 255))
            needles = F(**{**kw, "veil": False, "body": False, "run": None})
            return over(shift(ghost, -dx, 0), shift(ghost, dx, 0), needles, F(**kw, needles=False))

        def dry(img, k):  # the colours turn to sand, the dead heart stays dark
            out = flash(img, k, P.sandstone.ramp[2])
            dark = (img[..., :3] == np.array(P.fulgur.ramp[4][:3], np.uint8)).all(-1)
            out[dark] = img[dark]
            return out
        lance = PI / 2 + 0.12
        return [
            clip("idle", [F(sway=s, glow=g, wag=PI / 2 * i, run=i / 4) for i, (s, g) in
                          enumerate((((0,) * 5, 0.0), ((-1.2, -1, -1.4, -1, -1), 0.0), ((0,) * 5, 0.5), ((1, 1, 1.4, 1, 1.2), 0.5)))], fps=7),
            clip("move", [F(open=o, dy=y, rot=r, wag=TAU * i / 6, run=i / 6, sway=(s,) * 5) for i, (o, y, r, s) in
                          enumerate(((1.04, 0, 0.0, 0), (0.8, 1, 0.06, -1), (0.52, 2, 0.12, -1), (0.75, 1, 0.12, 0), (1.0, -1, 0.06, 1), (1.04, -1, 0.0, 1)))],
                 fps=11),
            clip("telegraph_mirage", [F(open=0.62, wag=0, run=0.1, up=0.45),
                                      F(open=0.52, wag=1, run=0.3, up=0.7, haze=0.9),
                                      F(open=0.5, wag=2, run=0.5, up=1.0, glow=0.5, apart=2.0),
                                      haunted(3, 0.4, open=0.46, wag=3, run=0.7, up=1.0, glow=0.75, apart=2.0),
                                      haunted(5, 0.4, open=0.46, wag=4, run=0.9, up=1.0, glow=1.0, apart=2.0)],
                 durations=[0.15, 0.16, 0.16, 0.16, 0.17]),
            clip("mirage", [haunted(5, 0.4, open=0.43, up=1.0, glow=1.0, rim=P.flare, apart=2.0),
                            haunted(7, 0.2, open=0.48, up=0.7, glow=0.5, wag=1),
                            F(open=1.04, up=0.45, wag=2, glint=((5, 9), (10.5, 4.5), (21.5, 4.5), (31, 9.5), (32, 21))),
                            F(run=0.8, wag=3)],
                 durations=[0.06, 0.07, 0.08, 0.09], events=[(0, "fire")]),
            clip("telegraph", [F(open=1.0, dy=-2, sway=(-1,) * 5, up=0.45, run=0.1),
                               F(open=0.5, rot=0.3, dx=-2, dy=-1, up=0.6, glow=0.5, wag=1, run=0.3),
                               F(open=0.3, rot=0.85, dx=-5, dy=-3, up=1.0, glow=0.5, wag=2, run=0.5),
                               F(open=0.17, rot=lance, dx=-7, dy=-4, up=1.0, glow=0.75, wag=3),
                               F(open=0.17, rot=lance, dx=-6, dy=-6, up=1.0, glow=1.0, wag=4)],
                 durations=[0.12] * 5),
            clip("attack", [F(open=0.17, rot=lance, dx=-7, dy=-5, swept=True, ln=22.0, glow=1.0, trail=6, spark=True, ribbon=False),
                            F(open=0.17, rot=lance, dx=-6, dy=-5, swept=True, ln=22.0, glow=0.5, trail=9, ribbon=False),
                            F(open=0.17, rot=lance, dx=-6, dy=-5, swept=True, glow=0.5, trail=6, slip=3, glint=((15.5, 13.5),), ribbon=False, bits=((2.5, 21.5), (12.5, 25.5), (8.5, 28.5))),
                            F(open=0.3, rot=1.3, dx=-5, dy=-4, swept=True, ribbon=False, bits=((3.5, 26.5), (8.5, 29.5))),
                            F(open=0.55, rot=0.6, dx=-2, dy=-1, wag=2)],
                 durations=[0.05, 0.07, 0.07, 0.08, 0.08], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, glow=-0.5, bits=((6.5, 27.5), (24.5, 29.5), (30.5, 24.5)))], fps=12, loop=False),
            clip("death", [flash(F()),
                           F(crack=True, stub=(2,), bits=((14.5, 5.5), (17.5, 8.5))),
                           dry(F(glow=-1.0, stub=(2,), holes=True, dy=1, open=0.95), 0.25),
                           dry(F(glow=-1.0, dy=2, ribbon=False, needles=-1, drop=((-1, 4, -0.9), (0, 3, -0.4), None, (2, 5, 1.2), (0, 6, 0.5)), stub=(3,),
                                 bits=((13.5, 6.5), (17.5, 9.5), (22.5, 8.5), (24.5, 12.5), (21.5, 13.5))), 0.35),
                           over(dry(F(glow=-1.0, dy=2, veil=False, ribbon=False, needles=False, split=True, bits=RAIN), 0.4), self.end(False)),
                           fade(self.end(), 0.55)], fps=10, loop=False),
        ]

    def end(self, last=True):  # the needle it leaves, planted where it fell; at last, on its little dune
        cv = TCanvas(self.W, self.H)
        self.needle(cv, (11.5, 29.5), -PI / 2 + 0.45, 11.5)
        cv.part(line=False)
        if last:
            dune(cv, (14, 32), 13, 4.0, P.sandstone)
            for q in ((9.5, 27.5), (19.5, 26.5), (22.5, 29.5)):
                cv.disc(q, 0.56, P.dust, flat=T[0])
        return finish(cv)


emit(Voilesel, __name__)
