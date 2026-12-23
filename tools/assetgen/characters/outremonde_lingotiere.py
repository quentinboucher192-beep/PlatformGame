"""Outremonde, la Forge noyée: the Lingotière (52x50, box 36x44), a mould that stands open and askew on its crust and casts Lingotins."""
from contextlib import contextmanager

from outremonde_common import *  # noqa: F401,F403
import raster  # after the kit, which sets its path

P = PAL["forge"]
DEG = PI / 180
REAR, FRONT = (14.5, 44), (37, 44)  # the feet the two halves turn round


def arc(c, r, a, b, n=6):
    """The points of an arc round `c`, from `a` to `b` degrees: the half chamber a half of the mould bites round the heart."""
    return [(c[0] + r * math.cos((a + (b - a) * i / n) * DEG), c[1] + r * math.sin((a + (b - a) * i / n) * DEG)) for i in range(n + 1)]


class IPose(Pose):
    # rx, ra: the rear half, aside and turned (degrees; 5: upright); fx: the front half; hx, hy: the heart; lit: the lip of the funnel;
    # shut: what the slit shows (0 dark, 1 its foot red); up: the crest; heat: the light from below; glow: the heart; run: pixels a drop of slag hangs under the heart;
    # drip: where the drop that fell is (y); dust: 0 the puff at the foot, 1 it rises
    DEFAULTS = dict(dx=0, rx=0, ra=0.0, fx=0, hx=0, hy=0, up=0.0, heat=0.0, glow=0.0, eye=1.0, lit=False, shut=None, run=0, drip=None,
                    crack=False, cold=False, flare=False, dust=None, steam=None, chips=False, comb=None, shorn=False)


@contextmanager
def moved(cv, c, off, ang=0.0):
    """Inside it, everything is drawn turned by `ang` degrees round `c`, and `c` carried by `off`, over the canvas's own transform."""
    was = cv.t_rot, cv.t_c, cv.t_off
    q = cv.T((c[0] + off[0], c[1] + off[1]))
    cv.t_rot, cv.t_c, cv.t_off = was[0] + ang * DEG, c, (q[0] - c[0], q[1] - c[1])
    yield
    cv.t_rot, cv.t_c, cv.t_off = was


class Lingotiere:
    ID = "lingotiere"
    REGION = "forge"
    W, H = 52, 50
    BOX = (8, 6, 44, 50)
    CREST = [([(35, 18), (46, 13), (40, 18)], [(32, 19), (35, 7), (38, 17)]),
             ([(40, 18), (48, 19), (45, 23)], [(38, 17), (48, 12), (44, 21)])]
    FALLEN = [([(30.5, 18.5), (25.5, 28), (30.5, 23.5)],) * 2]  # the one blade the fallen front half keeps, flat along it
    # where the halves break: what falls, then the lower stump that stays on the crust
    BREAK = {"rear": ([(3, 29.5), (9, 28.8), (13, 29.5), (23, 27)], [(3, 31), (10, 33), (15, 36), (24, 40)]),
             "front": ([(27, 30), (34, 32), (39, 30.5), (48, 32)], [(27, 41), (34, 38), (38, 35), (48, 33)])}

    def crust(self, cv, p):
        body = casting(cv, [(6, 49), (8, 44), (17, 43), (35, 43), (43, 44), (46, 49)], P.scale, heat=p.heat, crown=0, side=0.12, pits=0.6,
                       shade=1, edge=1)
        stain(cv, body, (38, 47), 1.6, P.scale, seed=3)

    def stem(self, cv, p):
        with moved(cv, REAR, (p.rx, 0), p.ra):
            root = cv.T((17, 20.5))
        c = (25 + p.hx, 25 + p.hy)
        at = cv.T(c)
        cv.part()
        cv.chain([root, lerp2(root, at, 0.55), (at[0], at[1] - 1)], [1.6, 1.1, 1.4], P.slag, flat=T[2])
        a, b = lerp2(root, at, 0.1), lerp2(root, at, 0.6)
        cv.line((a[0], a[1] - 0.6), (b[0], b[1] - 0.6), P.slag, T[1], decal=True)
        if p.run:  # what ran along the stem hangs under the heart
            runnel(cv, (c[0], c[1] + 3), 2 + p.run, P.slag, w=2.0, clip=False)
        if p.drip:
            cv.part(line=False)
            cv.rect(c[0] - 1, p.drip, c[0] + 1, p.drip + 2, P.slag, flat=T[2])

    def heart(self, cv, p):
        core(cv, (25 + p.hx, 25 + p.hy), 4, P.acid, pulse=p.glow, crack=p.crack)

    def eye(self, cv, c, p):
        """A slit cut on the slant under a dark brow, set towards the right: it looks where the Lingotin will be born."""
        x, y = (math.floor(v + 0.5) for v in cv.T(c))
        ink = lambda pts, m, t: cv.put(cv.poly_mask([(x + u, y + v) for u, v in pts]), T[t], m, decal=True)  # noqa: E731
        cv.part(line=False)
        ink([(-3, -2), (0, -2), (2, 0), (2, 1), (-3, 1)], P.iron, 4)
        if p.eye >= 1:
            ink([(-2, -1), (0, -1), (2, 1), (-2, 1)], P.eye, 1)
        elif p.eye > 0:
            ink([(-2, 0), (2, 0), (2, 1), (-2, 1)], P.eye, 1)

    def glare(self, cv, mask, side):
        """The burst of the birth on the inner flank of a half (`side`: where the void is, 1 right): 1 pixel."""
        cv.part(line=False)
        cv.put(mask & ~raster._shifted(mask, 0, -side * cv.R) & (cv.py > 17), T[0], P.flare, decal=True)

    def funnel(self, cv, p):
        mask = casting(cv, [(9, 13), (3, 6), (19, 3), (17, 12)], P.scale, pits=0, crown=0, side=0.25)
        cv.tcapsule((4.5, 6.9), (18, 4.4), 0.5, 0.5, P.scale, flat=T[0 if p.cold else 1], decal=True, clip=mask)
        if p.lit:
            cv.tcapsule((3.5, 6.2), (18.5, 3.5), 0.55, 0.55, P.flare, flat=T[1], decal=True, clip=mask)

    def rear(self, cv, p):
        foot = frame(REAR, -p.ra * DEG)  # its foot stays flat on the crust while it straightens
        a, b = foot(-6.5, 0), foot(6.5, 0)
        den = arc((20.5, 26.4), 5, 250, 110)
        body = casting(cv, [a, (5, 16), (10, 11), (18, 12), (20, 18)] + den + [(19.5, 34), b], P.iron, heat=p.heat, crown=0, side=0.2, seed=2,
                       shade=-1)
        cv.tpoly([a, (5, 16), (9, 12), (13, 43)], P.iron, flat=T[3 if p.cold else 2], decal=True, clip=body)
        cv.tchain(den, [1.0] * len(den), P.iron, flat=T[3], decal=True, clip=body)  # the wall of the chamber
        runnel(cv, (15.5, 12), 5, P.slag, w=1.0, clip=body)
        for x, y in () if p.shorn else ((4.5, 26), (5.5, 37)):
            bar(cv, [(x, y), (x + 6, y)], 2.4, P.scale, shade=0)
        self.eye(cv, (13, 21), p)
        if p.flare:
            self.glare(cv, body, 1)

    def front(self, cv, p):
        comb(cv, p.comb or self.CREST, p.up, P.blue)
        den = arc((29, 27), 5, 65, -65)
        body = casting(cv, [(30, 44), (32, 33)] + den + [(29, 22), (32, 18), (40, 17), (45, 22), (44, 44)], P.iron, heat=p.heat, crown=0.1, side=0.25,
                       seed=5)
        cv.tchain(den, [1.0] * len(den), P.iron, flat=T[3], decal=True, clip=body)
        for y in () if p.shorn else (28, 37):
            bar(cv, [(41, y), (47.5, y)], 2.0, P.scale, shade=0)
        self.eye(cv, (39, 25), p)
        if p.flare:
            self.glare(cv, body, -1)

    def body(self, cv, p):
        if p.flare:  # one blade of light out of the void, wide at its foot, and a short one across into the chamber: a flash, no flame
            cv.part(line=False)
            for k, t in ((0, 1), (1, 0)):  # its edge, then its white
                cv.tpoly([(25, 8 + 2 * k), (28 - k, 20), (28.5 - k, 32), (32 - k, 44), (18 + k, 44), (21.5 + k, 32), (22 + k, 20)], P.flare, flat=T[t], decal=k > 0)
            cv.tpoly([(15, 25), (25, 21), (35, 25), (25, 29)], P.flare, flat=T[0])
        self.crust(cv, p)
        if p.shut is not None:  # the slit of the shut mould: dark, then its foot red
            cv.part(line=False)
            cv.tpoly([(23, 17), (30, 17), (30, 44), (23, 44)], P.hole, flat=T[4])
            if p.shut:
                cv.tpoly([(23, 33), (30, 33), (30, 44), (23, 44)], P.ember, flat=T[3], decal=True)
        self.stem(cv, p)
        with moved(cv, REAR, (p.rx, 0), p.ra):
            self.rear(cv, p)
            self.funnel(cv, p)
        with moved(cv, FRONT, (p.fx, 0)):
            self.front(cv, p)
        self.heart(cv, p)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        self.body(cv, p)
        cv.part(line=False)
        if p.dust is not None:
            for x, y, r in ((43.5, 45.5, 2.5), (48, 42, 2)) if p.dust else ((46.5, 46.5, 3.5),):
                ball = cv.disc((x, y), r, P.steam, flat=T[2])
                cv.disc((x - 1, y - 1), r, P.steam, flat=T[1], decal=True, clip=ball)
        if p.chips:
            for x, y, w in ((24, 12, 2), (28, 16, 1), (22, 17, 1)):
                cv.rect(x, y, x + w, y + 1, P.bare(P.scale), flat=T[1])
        img = finish(chill(cv) if p.cold else cv)
        return img if p.steam is None else vapour(img, (25, 20), p.steam, P.steam, h=14, w=2)

    def lay(self, p, *pieces):
        """The end, from the back to the front: each piece (its drawing, (from, to, degrees)), or a half's (name, 0 what falls or 1 its stump, ...):
        broken along BREAK, the clean metal showing on the break."""
        def one(f, how, cut=None, seam=()):
            def art(cv):
                f(cv, p)
                if seam:
                    cv.tchain(seam, [1.2] * len(seam), P.iron, flat=T[0], decal=True)
                chill(cv)
            return shatter(self.W, self.H, art, [(cut, how[0], how[1], how[2] * DEG)])
        out = []
        for q in pieces:
            if len(q) == 2:
                out.append(one(*q))
            else:
                seam = self.BREAK[q[0]][q[1]]
                y = 60 if q[1] else -10
                out.append(one(getattr(self, q[0]), q[2], seam + [(seam[-1][0], y), (seam[0][0], y)], seam))
        return over(out[0], *out[1:])

    def shard(self, cv, p):
        """The other blade of the crest, broken off, on the ground."""
        comb(cv, [([(30, 47.6), (37, 49), (30, 49)],) * 2], 0, P.blue)

    def clips(self):
        F = lambda **kw: self.draw(IPose(**kw))  # noqa: E731
        shut = dict(rx=4, ra=5.0, fx=-3, hx=1, hy=2)
        cold = dict(cold=True, eye=0.0, glow=-1.0, heat=None)
        dead, down = IPose(**cold), IPose(shorn=True, comb=self.FALLEN, **cold)
        neck, still, c = (13, 12), (REAR, REAR, 0), (25, 25)
        ground = (self.crust, still)
        # the two halves lie over their stumps
        end = self.lay(down, ground, (self.funnel, ((17, 12), (21.7, 42.8), 77.5)),
                       ("rear", 0, ((12, 20), (11, 42), -90)), ("front", 0, ((37, 23), (43.6, 41), 90)), (self.shard, still), (self.heart, (c, (23, 45), 0)))
        return [
            clip("idle", [F(), F(rx=-1, fx=1, glow=0.5), F(glow=0.25, run=1), F(run=2), F(rx=-1, fx=1, drip=34), F(eye=0.5)], fps=5),
            clip("telegraph", [F(rx=2, fx=-2, up=0.5, glow=0.25, heat=0.25), F(rx=2, fx=-2, up=0.7, glow=0.5, heat=0.5, lit=True, hx=1),
                               F(shut=0, up=0.85, glow=0.5, heat=0.6, lit=True, **shut), F(shut=1, up=1, glow=0.75, heat=0.8, lit=True, **shut),
                               F(shut=1, up=1, glow=0.75, heat=1.0, lit=True, **dict(shut, rx=3, fx=-2)),
                               F(shut=1, up=1, glow=1.0, heat=1.0, lit=True, **dict(shut, rx=4, fx=-1, hx=2))],
                 durations=[0.13] * 5 + [0.15]),
            clip("summon", [F(rx=-1, ra=5, fx=1, up=1, glow=1, heat=1.0, flare=True), F(rx=-1, ra=5, fx=1, up=0.9, glow=0.75, heat=0.7, dust=0),
                            F(ra=5, up=0.7, glow=0.5, heat=0.4, dust=1, steam=0.3), F(up=0.5, glow=0.25, steam=0.9)],
                 durations=[0.10] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, chips=True)], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True), F(**cold),
                           self.lay(dead, ground, (self.funnel, (neck, (17, 15), 25)), (self.stem, still), (self.rear, still), (self.front, still), (self.heart, still)),
                           self.lay(dead, ground, (self.funnel, (neck, (20.5, 25.5), 55)), ("rear", 1, (REAR, REAR, -4)), ("front", 1, (FRONT, FRONT, 4)),
                                    ("rear", 0, ((12, 20), (11, 26), -35)), ("front", 0, ((37, 23), (37.4, 26), 30)), (self.heart, (c, (25, 38), 0))),
                           end, vapour(end, (25, 28), 0.5, P.steam, h=14)], fps=8, loop=False),
        ]


emit(Lingotiere, __name__)
