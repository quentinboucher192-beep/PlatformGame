"""Outremonde, les Conduits: the Avaloir (48x40, box 30x28), a living gramophone horn ambushed at the end of a pipe.

It opens its shutters and swallows the air (a vortex that pulls), or snaps them shut on what stands in front of it.
"""
from outremonde_common import *  # noqa: F401,F403

P = PAL["conduits"]
HAND = PI / 2 + PI / 6  # the gauge's hand at rest: seven o'clock (noon: + 5 PI / 6, five o'clock: + 5 PI / 3)
REST, WIDE = 0.42, 1.0  # the gap between the shutters, over the mouth's half height


class APose(Pose):
    DEFAULTS = dict(dx=0.0, dy=0.0, lean=0.0, aim=0.0, b=0.0, step=None, drag=0.0, glow=0.0, hand=0.0, up=0.0, sway=0.0,
                    gap=REST, big=0.0, flat=0.0, suck=0.0, turn=0.0, air=None, eye=1.0, hiss=None, blow=0,
                    pale=False, crack=False, fall=0.0, puff=None)


class Avaloir:
    ID = "avaloir"
    REGION = "conduits"
    W, H = 48, 40
    BOX = (9, 12, 39, 40)

    def legs(self, cv, p, far):
        """Two of the four stumps, `far` or near; the feet stay where they are when the body moves."""
        for k, x in enumerate((15.5, 21.5, 29.5, 35.5)):
            if (k % 2 == 1) != far:
                continue
            gx, gy = gait(p.step, 0.0 if k % 2 == 0 else PI, 1.6, 2.4)
            m = P.far(P.hide) if far else P.hide
            foot = (x + gx - p.dx + p.fall * (-4.0, -2.5, 2.0, 3.5)[k], 38.0 + gy - p.dy)  # the legs give way
            cv.part()
            cv.tcapsule((x - 0.8 + p.lean * 0.5, 31.0), foot, 2.6, 2.3, m)
            cv.tpoly([(foot[0] - 2.6, foot[1]), (foot[0] + 2.8, foot[1]), (foot[0] + 3.0, foot[1] + 2), (foot[0] - 2.6, foot[1] + 2)],
                     m, flat=T[2])
            for d in (0.3, 2.3):  # two nails
                cv.tline((foot[0] + d, foot[1] + 1.5), (foot[0] + d, foot[1] + 0.8), P.far(P.steel) if far else P.steel, T[1])

    def elbow(self, cv, p, y):
        """The blued pipe behind, down into the ground: its foot stays or drags."""
        foot = (8.4 + p.drag - p.dx - 5.0 * p.fall, 40.5 - p.dy - 4.0 * p.fall)  # `fall`: it tips over, its end off the ground
        top = (18.0 + p.lean, y - 0.5)
        knee = (foot[0] + 4.0 * p.fall, 32.0 - p.dy + 4.0 * p.fall)  # a smooth bend: a sharp joint leaves a smudge on the pipe at x4
        pts = [foot] + bezier(knee, (knee[0], y + 2.6), (12.0 + 0.7 * p.lean, y - 0.3), top, 9)
        tube = pipe(cv, pts, [5.5, 5.5] + [5.5 + 0.1 * k for k in range(1, 9)], P.iron, shine=1.0)
        stain(cv, tube, (foot[0] + 1.5, foot[1] - 1.5), 3.4, P.rust, seed=4, bias=0.06)
        if p.fall:
            flange(cv, (foot[0] + 2.2, foot[1] - 0.6), -0.3, 5.8, P.iron, w=1.8)
        else:
            flange(cv, (foot[0] + 0.3, 33.6 - p.dy), PI / 2, 6.4, P.iron, w=1.8)
            drip(cv, (foot[0] - 1.5, 35.0 - p.dy), 3.0, P.verdigris, n=3, seed=5)
        lichen(cv, tube, (foot[0] - 3.4, foot[1] - 2.6), 1.7, P.lichen)

    def mouth(self, cv, p, b, ang, R, dep, inside):
        """In the mouth `b`: the air that spirals down the throat, the two shutters."""
        q, a = cv.T(b), ang + cv.t_rot
        x, y = cv.px - q[0], cv.py - q[1]
        u, w = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
        iu, iw = dep - 2.0, R - 2.0
        rho = np.hypot(u / iu, w / iw)
        if p.air is not None:  # the rings run inwards, wound as a spiral: one period in three frames
            ph = (1.2 * rho + np.arctan2(w / iw, u / iu) / TAU + p.air) % 1.0
            cv.put(inside, np.where((ph > 0.38) & (ph < 0.6), T[0], T[3]).astype(np.float32), P.hole, decal=True)
            arm = inside & (ph < 0.38) & (rho > 0.2)  # one bright arm, brighter near the lip
            cv.put(arm, np.where(rho > 0.68, T[1], T[2]).astype(np.float32), P.iron, decal=True)
        edge = p.gap * iw * np.sqrt(np.clip(1 - 0.55 * (u / iu) ** 2, 0, 1))  # the lids' rounded edges
        for side in (-1, 1):
            d = side * w - edge
            lid = inside & (d >= 0)
            cv.put(lid, T[2] if side < 0 else T[3], P.iron, decal=True)
            cv.put(lid & (d >= 2.2) & (d < 3.2), T[3] if side < 0 else T[2], P.iron, decal=True)  # a fold
            cv.put(lid & (d < 1.15), T[0] if side < 0 else T[1], P.iron, decal=True)
        if p.blow:  # the blow: the shutters dark, their joint white hot
            cv.put(inside, T[3], P.iron, decal=True)
            joint = inside & (np.abs(w) < 1.0)
            cv.put(joint, T[0], P.copper, decal=True)
            if p.blow == 1:
                cv.put(joint & (np.abs(u) < 0.6 * iu), T[0], P.pilot, decal=True)

    def ribs(self, cv, p, a, ang, ln, R, horn):
        """The horn's eight ribs of copper, light and base in turn, darker and darker underneath; three seams open in the `fall`."""
        q, t = cv.T(a), ang + cv.t_rot
        x, y = cv.px - q[0], cv.py - q[1]
        u, w = x * math.cos(t) + y * math.sin(t), -x * math.sin(t) + y * math.cos(t)
        r = 6.2 + (R - 6.2) * np.clip(u / ln, 0, 1) ** (1.25 + 0.75 * p.suck)
        k = (np.arcsin(np.clip(w / r, -1, 1)) / PI + 0.5) * 8
        n = np.clip(k.astype(int), 0, 7)
        cv.put(horn, np.array(T, np.float32)[np.array([1, 2, 1, 2, 3, 2, 3, 3])[n]], P.copper, decal=True)
        cv.put(horn & (w > 0) & (r - w < 1.0), T[2], P.copper, decal=True)  # the ground's reflection
        cv.put(horn & (n == 2) & (k % 1.0 < 0.45) & (np.abs(u / ln - 0.5) < 0.25), T[0], P.copper, decal=True)
        if p.fall:
            seam = np.isin(np.round(k), (2, 4, 6)) & (np.abs(k - np.round(k)) * r * PI / 8 < 0.5)
            cv.put(horn & seam, T[3], P.hole, decal=True)

    def draw(self, p):
        """`lean`: the horn thrust forward, the feet planted; `aim`: its axis turned (up < 0); `gap`: the shutters;
        `big`, `flat`: the lip wider, crushed; `suck`: the cheeks hollow; `blow`: the snap, 1 the hit, 2 after; `fall`: it gives way."""
        cv = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
        y = 24.0 - 0.6 * p.b
        a = (16.0 + p.lean, y)
        ang = -0.19 + p.aim
        ln, R = 21.0 - 1.2 * p.flat, 15.0 + 0.5 * p.b + p.big - p.flat
        dep = 5.4 + 0.3 * p.big - 0.5 * p.flat
        b = (a[0] + math.cos(ang) * ln, a[1] + math.sin(ang) * ln)
        at = frame(a, ang)
        self.legs(cv, p, True)
        if p.hiss is not None:  # the air it swallows comes out between the louvres
            steam_jet(cv, (13.0 + p.lean, y - 6.0), -1.95, 13.0, p.hiss, P.steam, w=2.4, n=6)
        crest(cv, [(6.8 + p.lean * 0.1, y - 0.4, 0.64), (8.8 + p.lean * 0.4, y - 3.8, 0.8), (12.4 + p.lean * 0.7, y - 5.6, 0.9),
                   (16.9 + p.lean, y - 6.2, 0.95)], p.up, 14.0, P.verdigris, tip=P.lichen if p.up > 0 else None, w=3.0, taper=0.9, flat=0.5,
              lie=[-PI + 0.45, -PI + 0.65, -PI + 0.8, -PI + 1.0], stand=[-2.05, -1.92, -1.72, -1.5], sway=p.sway)
        self.elbow(cv, p, y)
        belly(cv, (22.5 + 0.7 * p.lean, 31.0), 10.5, 4.6, P.flesh, folds=4, swell=0.6 * p.b)
        self.legs(cv, p, False)
        cv.part()
        cv.tellipse(b, dep + 1, R + 1, P.hole, ang=ang, flat=T[3])  # the mouth's outline, two pixels thick
        horn, inside = bell(cv, a, b, 6.2, R, P.copper, P.hole, depth=dep / R, rim=2.0, flare=1.25 + 0.75 * p.suck)
        body = horn & (cv.pid != cv.cur)
        self.ribs(cv, p, a, ang, ln, R, body)
        shade = np.hypot(((cv.px - b[0] - p.dx) * math.cos(ang) + (cv.py - b[1] - p.dy) * math.sin(ang)) / (dep + 1.2),
                         ((cv.py - b[1] - p.dy) * math.cos(ang) - (cv.px - b[0] - p.dx) * math.sin(ang)) / (R + 1.2)) <= 1
        cv.put(body & shade, T[3], P.copper, decal=True)  # the lip's shadow
        self.mouth(cv, p, b, ang, R, dep, inside)
        rivets(cv, [(b[0] + math.cos(ang) * (dep - 1) * math.cos(t) - math.sin(ang) * (R - 1) * math.sin(t),
                     b[1] + math.sin(ang) * (dep - 1) * math.cos(t) + math.cos(ang) * (R - 1) * math.sin(t))
                    for t in (-2.3 + 0.2 * i for i in range(11))], 5, P.iron)
        flange(cv, at(1.0, 0), ang, 7.4, P.iron, w=1.6, patina=P.verdigris)
        stain(cv, body, at(11.5, 8.6), 1.9, P.verdigris, seed=6)
        r = lambda x: 6.2 + (R - 6.2) * (x / ln) ** (1.25 + 0.75 * p.suck)  # noqa: E731
        for x in (9.0, 15.2):  # two portholes on the brow
            c = at(x, -r(x) + 0.2)
            cv.part()
            cv.tdisc(c, 2.7, P.copper)
            eye(cv, (c[0] + 0.2, c[1]), 1.5, P.eye, open=p.eye, look=(1.0, 0.3), lid=P.hide)
        if p.fall:  # two plates of the horn sprung out
            flap(cv, at(4.5, -5.4), ang - 0.8, 9.0, 3.6, P.copper, 1.15)
            flap(cv, at(8.0, 6.0), ang + 0.3, 8.0, 3.4, P.copper, 1.1)
        glass = gauge(cv, at(6.4, 1.0), 4.0, P.pilot, pulse=p.glow, needle=HAND + p.hand, crack=p.crack)
        if p.pale:  # the attack's beat: the same size and halo, only the tint of the disc
            cv.put(glass & (cv.mat == cv.mat[glass][0]), T[1], P.pilot, decal=True)
        if p.blow:  # chips thrown off the joint, up and down the lip
            cv.part(line=False)
            tip = frame(b, ang)
            for k, t in enumerate((-1.0, -0.72, -0.45, -0.18, 0.18, 0.45, 0.9, 1.2)):
                out, ln = 1.0 + (1.0 + k % 3) * (p.blow - 1), (3.0, 5.0)[k % 2]
                q = tip((dep + 1.5 + out) * math.cos(t), (R + 0.5 + out) * math.sin(t))
                if q[0] > 44.0:  # no room for it in the frame
                    continue
                cv.tline(q, (min(46.0, q[0] + ln * math.cos(t)), q[1] + ln * math.sin(t)), P.bare(P.copper), T[(k + p.blow) % 2])
            if p.blow == 1:  # the joint's flash runs over the lip
                cv.tline(tip(dep - 2.0, 0), (46.0, tip(dep, 0)[1]), P.bare(P.copper), T[0])
        if p.blow == 2:
            for side in (-1, 1):  # the steam the joint spits
                puff(cv, (b[0] + dep + 3.5, b[1] + 4.0 * side), 2.6, P.steam, age=0.2, seed=4 + side)
        if p.puff is not None:
            for k, (x, yy) in enumerate(((12.0, 17.0), (30.0, 13.0), (21.0, 15.0))):
                puff(cv, (x, yy - 7.0 * p.puff), 3.2 - k * 0.4, P.steam, age=min(0.95, p.puff + 0.12 * k), seed=k + 2)
        if p.turn:  # the air it swallows: three strokes from x 46 to the mouth, their tails behind
            for k, (y0, y1) in enumerate(((11.0, 14.0), (20.0, 20.0), (29.0, 26.0))):
                t = (p.turn + k / 3) % 1.0
                x, s = 42.5 - 7.0 * t, (y1 - y0) / 9.0
                pt = [(z, y0 + s * (46.5 - z)) for z in (x, x + 3.0, min(x + 6.0, 46.3))]
                cv.part(line=False)
                cv.tcapsule(pt[1], pt[2], 0.7, 0.5, P.bare(P.iron), flat=T[1])
                cv.tcapsule(pt[0], pt[1], 0.75, 0.75, P.bare(P.iron), flat=T[0])
        return finish(cv)

    def wreck(self, age):
        """The end: the horn's lip flat on the ground, its ribs fallen around, the louvres, the dark gauge."""
        cv = TCanvas(self.W, self.H, offset=(0.0, round(2.0 * age)))
        pipe(cv, [(3.0, 36.0), (13.0, 35.0)], (4.6, 5.0), P.iron)
        flange(cv, (6.0, 35.8), -0.1, 5.6, P.iron, w=1.8)
        for x, y, a in ((12.0, 32.5, -0.35), (17.0, 30.5, 0.5)):
            flap(cv, (x, y), a, 8.0, 3.2, P.verdigris, 0.8)
        for x, y, a in ((22.0, 36.0, -1.95), (29.0, 35.0, -1.35), (36.0, 35.5, -0.8)):
            flap(cv, (x, y), a, 8.0, 5.0, P.copper, 1.3)
        bell(cv, (30.0, 40.0), (30.0, 35.5), 13.0, 14.0, P.copper, P.hole, depth=0.27, rim=1.6, flare=1.0)
        flap(cv, (31.0, 36.6), 0.2, 9.0, 3.2, P.iron, 0.8)
        flap(cv, (14.5, 38.0), -0.1, 10.0, 4.0, P.copper, 1.2)
        gauge(cv, (18.0, 34.0), 4.0, P.pilot, pulse=-1.0, needle=0.3)
        steam = TCanvas(self.W, self.H)
        for k, (x, y, r) in enumerate(((6.5, 31.0, 5.2), (17.0, 27.5, 4.2), (29.5, 25.5, 6.2), (41.5, 31.5, 4.4))):  # off the ground
            puff(steam, (x, y - 11.0 * age), r, P.steam, age=0.1 + 0.65 * age, seed=k + 1)
        return over(finish(cv), steam.render(outline=False))

    def clips(self):
        F = lambda **kw: self.draw(APose(**kw))  # noqa: E731
        dead = dict(glow=-1.0, eye=0.0, hand=2.4)
        noon, five = 5 * PI / 6, 5 * PI / 3
        return [
            clip("idle", [F(), F(b=1.0, gap=REST + 0.08, glow=0.2), F(b=0.6, eye=0.0, glow=0.5, gap=REST + 0.04),
                          F(b=-0.6, aim=0.02, gap=REST - 0.08, sway=-0.12)], fps=5),
            clip("walk", [F(step=TAU * (i + 0.5) / 6, aim=0.045 * sway(i, 6), drag=round(1.2 * sway(i, 6, 0.3)), b=breath(i, 3),
                            sway=0.12 * sway(i, 6, 0.4)) for i in range(6)], fps=7, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [
                F(dy=1.0, lean=-1.0, gap=REST - 0.15, eye=0.5),
                F(up=0.5, gap=0.55, hand=0.4 * noon, glow=0.25, lean=-1.0),
                F(up=1.0, gap=0.7, hand=noon, glow=0.5, lean=-1.5, b=0.5),
                F(up=1.0, gap=WIDE, hand=noon * 1.5, glow=0.75, lean=-2.0, b=1.0, hiss=0.3),
                F(up=1.08, gap=WIDE, hand=five, glow=1.0, lean=-1.0, big=2.0, hiss=0.6)],
                durations=[0.14, 0.15, 0.16, 0.17, 0.18]),
            clip("attack", [F(up=1.0, gap=WIDE, big=1.5, lean=-1.0, hand=five + 0.2 * (-1) ** i, glow=1.0, pale=i % 2 == 1,
                              suck=float(i % 2), air=i / 3, turn=1 + i / 6, hiss=i / 6, sway=0.06 * (-1) ** i)
                            for i in range(6)], fps=12, loop=True),
            clip("telegraph_claque", [
                F(lean=-2.0, gap=REST, eye=0.5, up=0.4),
                F(lean=-2.5, gap=0.55, up=1.0, glow=0.5, hand=noon),
                F(lean=-3.0, gap=0.8, up=1.0, aim=-0.17, glow=0.75, hand=noon * 1.5),
                F(lean=-4.0, gap=WIDE, up=1.08, aim=-0.24, glow=1.0, hand=five)],
                durations=[0.11, 0.12, 0.13, 0.14]),
            clip("claque", [
                F(lean=3.0, aim=0.08, flat=1.5, gap=0.0, up=0.6, glow=1.0, hand=five, blow=1, eye=0.5),
                F(lean=2.0, aim=0.1, flat=4.0, gap=0.0, up=0.3, glow=0.5, hand=noon, blow=2, eye=0.0),
                F(lean=1.0, aim=0.04, flat=1.0, gap=0.2, up=0.1, glow=0.25, hand=0.4),
                F()], durations=[0.05, 0.06, 0.09, 0.14], events=[(0, "hit")]),
            clip("hurt", [flash(F(dx=-1.0, eye=0.0, aim=-0.08, gap=0.15)), F(dx=1.0, eye=0.5, gap=0.3, glow=-0.5)], fps=12),
            clip("death", [flash(F(eye=0.0)), F(crack=True, hand=2.4, eye=0.0), F(up=-0.3, gap=0.6, aim=0.06, **dead),
                           F(up=-0.35, gap=0.75, aim=0.3, flat=1.6, b=-1.0, puff=0.1, **dead),
                           F(up=-0.35, dy=5.0, gap=0.85, aim=0.19, big=-5.0, b=-1.0, fall=1.0, puff=0.45, **dead),
                           self.wreck(0.0), fade(self.wreck(1.0), 0.4)], fps=9),
        ]


emit(Avaloir, __name__)
