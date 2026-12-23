"""Outremonde, la Forge noyée: the Lingotin (60x30, box 20x14), an ingot just out of its mould that trots, its pouring head still on its rump."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
HIP = (20, 24)                   # what the body rears round: the top of the near hind leg
LEAN = -PI / 2 - 0.95            # the pouring head trails back like a tail, always: upright it would make a locomotive, or a head
CREST = [([(38.5, 15.5), (31.2, 9.5), (33, 15.5)], [(38, 15.5), (36, 6), (34, 15.5)]),       # the front blade is the light one, the
         ([(33.5, 15.5), (25.2, 11), (27.5, 15.5)], [(34, 15.5), (27.5, 8.3), (30, 15.5)])]  # rear one shorter: never two ears
# the bound, frame by frame: where the hind feet then the fore feet are, (forward, lifted), and how high the body is
STRIDE = [((2.5, 2), (3, 0), 0), ((2.5, 1), (1, 0), -1), ((1, 0), (-1.5, 0), 0),
          ((-3, 0), (-2, 2), 0), ((-3, 1), (0.5, 2), -1), ((-0.5, 0), (2, 1), 0)]


class IPose(Pose):
    # go: the whole beast forward; dx, dy, tilt: the body alone, its feet planted; hind, fore: the feet (forward, lifted); paws: the fore
    # feet leave the ground with the body; lean: the pouring head; belly: how far it reddens; blow: the attack's effect;
    # soot, embers: lone flakes; legs: None once the halves lie on them; cup: False once the pouring head has come off
    DEFAULTS = dict(go=0, dx=0, dy=0, tilt=0.0, hind=(0, 0), fore=(0, 0), paws=False, lean=0.0, up=0.0, glow=0.0, heat=0.0, belly=2.0,
                    eye=1.0, crack=False, chips=(), soot=(), embers=(), blow=None, legs=True, cup=True)


def cup(cv, a, ang):
    """The pouring head on its neck of 3 pixels, seen a little from behind: the dark of its mouth within its clear lip."""
    at = frame(a, ang)                       # not `funnel`: a longer neck and a later flare, or its outline swells into a head
    casting(cv, [at(0, -1.5), at(5.5, -1.5), at(10, -4.5), at(10, 4.5), at(5.5, 1.5), at(0, 1.5)], P.iron, pits=0, crown=0, side=0.3)
    lip = at(10, 0)
    cv.part(line=False)
    cv.tellipse(lip, 1.7, 4.6, P.iron, ang=ang, flat=T[0])
    cv.tellipse(lip, 0.8, 3.5, P.iron, ang=ang, flat=T[4])


class Lingotin:
    ID = "lingotin"
    REGION = "forge"
    W, H = 60, 30
    BOX = (20, 16, 40, 30)

    def body(self, cv, p):
        if p.legs:
            still = frame(HIP, -p.tilt)      # a point of the ground, in the coordinates of the tilted body

            def leg(x, foot, by, shade, paw):
                fx, fy = foot + by[0], 30 - by[1]
                if not paw:
                    fx, fy = still(fx - HIP[0] - p.dx, fy - HIP[1] - p.dy)
                bar(cv, [(x, 22.5), (x + 0.4 * (fx - x), 26), (fx, fy)], 2.0, P.iron, heat=p.heat if shade < 0 else None, shade=shade)
            for shade, xs in ((1, ((24, 23, 1), (36, 37, -1))), (-1, ((20, 18, 0), (40, 42, 0)))):  # the far pair, then the near one
                for (x, foot, lag), by, paw in zip(xs, (p.hind, p.fore), (False, p.paws)):
                    leg(x, foot, (by[0] + lag * (p.hind != p.fore), by[1]), shade, paw)
        if p.cup:
            cup(cv, (21, 16), LEAN - p.lean)
        block = casting(cv, [(19, 15), (40, 15), (45, 19), (42, 24), (18, 24), (15, 19)], P.iron, heat=p.heat, belly=p.belly, crown=0.33,
                        side=0, pits=0)
        for facet, tone in (([(39, 16), (42, 16), (44, 19), (41.5, 24 - p.belly), (37.5, 24 - p.belly), (37.5, 18)], 3),
                            ([(18.5, 16), (16, 19), (17.5, 24 - p.belly), (19, 24 - p.belly), (18, 18)], 1)):    # its two bevelled ends
            cv.tpoly(facet, P.iron, flat=T[tone], decal=True, clip=block)
        cv.tline((40.5, 15.6), (44, 18.4), P.iron, T[1], decal=True)     # the clear edge of the front bevel: the nose reads on the soot
        for q in ((18.5, 20.5), (26.5, 17.5), (36.5, 18.5)):     # its pits, laid by hand: clear of the number, the heart and the eyes
            cv.tdisc(q, 0.56, P.iron, flat=T[4], decal=True)
        for x in (21.5, 24.5):               # its casting number
            cv.tline((x, 20), (x, 22), P.iron, T[4], decal=True)
        tip = comb(cv, CREST, p.up, P.blue)[1]
        cv.tcapsule((tip[0] + 0.3, tip[1] + 0.3), (33, 15), 0.5, 0.5, P.blue, flat=T[1], decal=True, clip=cv.occupied())  # the rear blade keeps one clear edge
        core(cv, (31.5, 19.5), 3.5, P.acid, pulse=p.glow)
        if p.crack:                          # the kit's cross fills a heart this small: two thin cracks, askew, on the swollen one
            cv.tdisc((31.5, 19.5), 3.4, P.acid, flat=T[2], decal=True)
            for a, b in (((30.5, 16.5), (32.5, 22.5)), ((28.5, 20.5), (34.5, 18.5))):
                cv.tline(a, b, P.acid, T[0], decal=True)
        face = frame((40, 20), -p.tilt)      # the eyes stay 3 pixels apart on the picture, whatever the tilt: never one blot
        for q in ((0, 0), (3, 0 if p.tilt == 0 else -1)):
            bead(cv, face(*q), P.eye, 2, 2, open=p.eye)
        return block

    def canvas(self, p):
        return TCanvas(self.W, self.H, rot=p.tilt, center=HIP, offset=(p.go + p.dx, p.dy))

    def draw(self, p, cold=False):
        cv = self.canvas(p)
        self.body(cv, p)
        flake = lambda q, m, tone: cv.disc((q[0] + 0.5, q[1] + 0.5), 0.56, m, flat=T[tone])  # noqa: E731
        cv.part(line=False)
        for q in p.embers:
            flake(q, P.bare(P.ember), 0)
        for q in p.soot:
            flake(q, P.bare(P.foam), 3)
        for q in p.chips:
            flake(q, P.bare(P.scale), 1)
        if p.blow == 0:
            burst(cv, (49.5, 25.5), 5.5, P.flare, tone=1)
            burst(cv, (49.5, 25.5), 3.6, P.flare)
        elif p.blow:
            for x0, x1, y in {1: ((49, 55, 23.5), (47, 58, 25.5), (50, 56, 27.5)), 2: ((51, 54, 22.5), (52, 57, 25.5), (51, 55, 27.5))}[p.blow]:
                cv.line((x0 + 0.5, y), (x1 + 0.5, y), P.flare, T[2])     # from the belly, never level with the eyes; cooler at the tip
                if p.blow == 1:
                    cv.line((x0 + 0.5, y), (x1 - 2.5, y), P.flare, T[1])
        return finish(chill(cv) if cold else cv)

    def lay(self, rear, front, steam, **kw):
        """The end: the two halves carried by `rear` and `front`, (dx, dy, angle), the heart whole in the second one."""
        p = IPose(glow=-1.0, eye=0.0, **kw)
        D = lambda cv: (self.body(cv, p), chill(cv))  # noqa: E731
        cut = [(24, 0), (24, 15), (27, 15), (26.5, 18.5), (27.5, 21), (26, 30)]
        parts = [(side + cut, c, (c[0] + dx, c[1] + dy), a) for side, c, (dx, dy, a) in
                 (([(0, 30), (0, 0)], (20, 24), rear), ([(60, 30), (60, 0)], (40, 24), front))]
        img = shatter(self.W, self.H, D, parts)
        if not p.cup:                        # fallen from the rump, lying behind on its side
            alone = TCanvas(self.W, self.H)
            cup(alone, (14.5, 28), PI + 0.3)
            img = over(img, finish(chill(alone)))
        return vapour(img, (26.7, 22), steam, P.steam) if steam is not None else img

    def clips(self):
        F = lambda **kw: self.draw(IPose(**kw))  # noqa: E731
        trot = lambda i, **kw: F(**{**dict(hind=STRIDE[i][0], fore=STRIDE[i][1], dy=STRIDE[i][2],  # noqa: E731
                                           lean=(0, -0.05, 0, 0.03, 0.09, 0.03)[i], up=(0, 0.12, 0, 0, 0.12, 0)[i]), **kw})
        embers = [(), ((11, 21),), (), (), ((12, 22), (9, 18)), ()]
        cold = self.draw(IPose(glow=-1.0, eye=0.0, dy=1), cold=True)
        return [
            clip("idle", [F(), F(dy=-1, glow=0.5, lean=0.09, up=0.12), F(lean=0.03, up=0.06), F(soot=((8, 15), (10, 20)), lean=-0.05)], fps=6),
            clip("walk", [trot(i) for i in range(6)], fps=12, events=[(0, "footstep"), (3, "footstep")]),
            clip("rage", [trot(i, heat=1.0, belly=4.0, up=0.5, embers=embers[i]) for i in range(6)], fps=14, loop=True,
                 events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(dy=1, up=0.5, glow=0.25, heat=0.3, lean=0.03),
                               F(dy=1, tilt=-0.175, paws=True, fore=(-1, 1), lean=-0.08, up=0.75, glow=0.5, heat=0.6),
                               F(dy=1, tilt=-0.314, paws=True, fore=(-2, 1.5), lean=-0.12, up=1.0, glow=0.75, heat=1.0),
                               F(dx=1, dy=1, tilt=-0.314, paws=True, fore=(-2, 1.5), lean=-0.12, up=1.0, glow=1.0, heat=1.0)],
                 durations=[0.12, 0.12, 0.12, 0.14]),
            clip("attack", [F(go=3, dy=2, hind=(-3, 0), fore=(2, 0), up=1.0, glow=1.0, heat=1.0, lean=-0.05, blow=0),
                            F(go=3, dy=1, hind=(-3, 0), fore=(2, 0), up=0.9, glow=0.75, heat=1.0, lean=0.12, blow=1),
                            F(go=2, hind=(-2, 0), fore=(1, 0), up=0.7, glow=0.5, heat=0.6, blow=2),
                            F(up=0.5, glow=0.25, heat=0.3)], durations=[0.04] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(go=-1)), F(go=1, up=0.5, chips=((12, 18), (9, 23), (14, 26)))], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True, glow=0.5), cold,
                           self.lay((-2, 1, 0.06), (2, 1, -0.06), None),
                           self.lay((-2, 6, 0.0), (2, 6, 0.0), 0.2, legs=None, lean=0.3),
                           self.lay((-2, 6, 0.0), (2, 6, 0.0), 0.9, legs=None, cup=False)], fps=10, loop=False),
        ]


emit(Lingotin, __name__)
