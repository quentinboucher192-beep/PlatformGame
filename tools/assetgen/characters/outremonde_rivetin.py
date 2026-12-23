"""Outremonde, les Conduits: the Rivetin (24x16, box 12x12), a flea whose body is a rivet lying on two springs."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["conduits"]
NEAR, FAR = ((7.5, 3.5), (2.5, 15.5)), ((10.5, 4.5), (12.5, 15.5))  # the spring legs at rest: (knee, hoof)


class RPose(Pose):
    # dx, dy, tilt: the body, never the hooves; near, far: the two legs (None: gone); head: the rivet's head along the body, None:
    # gone; ant, ln: the antennae's sway and lengths; r: the gauge; load: the two rivets out of the muzzle; feet: the
    # small front legs' length; lean: the rivet's head stands up again from the body's tilt; halo: the heart's flare
    DEFAULTS = dict(dx=0, dy=0, tilt=0.0, near=NEAR, far=FAR, head=0, lean=0.0, halo=False, up=0.0, ant=0.0, ln=(5.0, 5.0), glow=0.0, r=2.0,
                    eye=1.0, load=False, spark=None, crack=False, feet=1.0)


def squeeze(k, out=0):
    """The two springs squeezed by `k` pixels: the knees open and come down half as much, the hooves slide `out`."""
    (nk, nh), (fk, fh) = NEAR, FAR
    return dict(near=((nk[0] - k, nk[1] + k / 2), (nh[0] - out, nh[1])), far=((fk[0] - k / 2, fk[1] + k / 2), (fh[0] + out, fh[1])))


class Leg:
    """A spring leg drawn in several times: the shin behind the body, the thigh of the near one and the far hoof over it."""

    def __init__(self, cv, hip, pts, m, joint):
        self.cv, self.hip, self.m, self.joint = cv, cv.T(hip), m, joint
        self.knee, self.hoof = pts

    def shin(self):
        cv = self.cv
        cv.part()
        cv.line(self.knee, self.hoof, self.m, T[2])
        for k in (0.45, 0.65, 0.85):  # the turns of the spring catch the light
            q = lerp2(self.knee, self.hoof, k)
            cv.line(q, (q[0] + 0.3, q[1] - 0.3), self.m, T[0], decal=True)

    def foot(self):
        self.cv.part()
        self.cv.line(self.hoof, (self.hoof[0] + 1, self.hoof[1]), P.iron, T[2])

    def thigh(self):
        cv = self.cv
        cv.part()
        cv.capsule(self.hip, self.knee, 1.1, 0.7, self.m, bias=0.08)
        cv.line(self.knee, self.knee, self.joint, T[0])


def rivet_head(cv, x=5.5, y=9.5, lean=0.0):
    """The head of the rivet, a disc seen edge on, patina at its bottom; `lean`: its own angle, over the canvas's."""
    flange(cv, (x, y), lean, 4.5, P.iron, w=3.0)
    at = frame((x, y), lean)
    for p0, p1, m, tone in (((-1, -3), (-1, 3), P.iron, 0), ((-1, -3), (-1, -3), P.steel, 0),
                            ((-1, 4), (0, 4), P.verdigris, 2), ((0, 3), (0, 3), P.verdigris, 2)):
        cv.tline(at(*p0), at(*p1), m, T[tone], decal=True)


class Rivetin:
    ID = "rivetin"
    REGION = "conduits"
    W, H = 24, 16
    BOX = (6, 4, 18, 16)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=(10, 11), offset=(p.dx, p.dy))
        far = p.far and Leg(cv, (13.5, 11.5), p.far, P.far(P.copper), P.far(P.copper))
        near = p.near and Leg(cv, (9.5, 11.0), p.near, P.copper, P.rust)
        if far:
            far.shin()
            if p.dy <= 0:
                far.foot()
            far.thigh()
        if near:
            near.shin()
            near.foot()
        for x in (15.5, 18.5) if p.feet else ():
            cv.part()
            q = cv.T((x, 12.5))
            cv.line(q, (q[0], q[1] + 1 + 2 * p.feet), P.iron, T[1])
        crest(cv, [(14.5, 7.2, p.ln[0]), (18.5, 7.2, p.ln[1])], p.up, 1.0, P.verdigris, tip=P.lichen, lie=-PI + 0.35, flat=0.6, sway=p.ant)
        if p.head is not None:
            rivet_head(cv, 5.5 + p.head, lean=p.lean)
        body = pipe(cv, [(7, 10), (18, 10), (21, 10.3)], (3.0, 3.0, 2.0 if p.load else 1.5), P.copper)
        cv.tpoly([(7, 9), (20, 9), (20, 11), (7, 11)], P.copper, flat=T[2], decal=True, clip=body)  # its waist: less shade
        cv.tpoly([(20, 9), (22, 9), (22, 11), (20, 11)], P.hole, flat=T[2], decal=True, clip=body)
        if p.head is None:  # the broken end of the shank
            cv.tline((7.5, 7.5), (7.5, 12.5), P.copper, T[3], decal=True)
        for x in (10.5, 15.5):
            cv.tline((x, 7.5), (x, 12.5), P.copper, T[3], decal=True)
        lichen(cv, body, (17.5, 12.5), 1.0, P.lichen)
        if far and p.dy > 0:
            far.foot()  # over the body: it still shows when the flea is squashed
        if near:
            near.thigh()
        gauge(cv, (13, 10), p.r, P.pilot, pulse=p.glow, crack=p.crack, halo=p.halo)
        eye(cv, (17, 9), 1.0, P.eye, open=p.eye, look=(1, 1), lid=P.copper)
        if p.load:
            for y in (8.8, 11.2):
                cv.part()
                cv.tline((21.2, y), (22.2, y), P.solid(P.pilot), T[1])
        if p.spark is not None:
            sparks(cv, (21.5, 9.5), 0.0, p.spark, P.bare(P.copper), n=2, r=5.0, spread=1.2)
        return finish(cv)

    def clips(self):
        F = lambda **kw: self.draw(RPose(**kw))  # noqa: E731
        idle = [F(), F(dy=1, **squeeze(1)), F(glow=0.5, dy=-1, feet=1.5, **squeeze(-1)), F(ant=0.35, eye=0.6)]
        walk = [F(dy=-2, tilt=-0.17, ant=-0.2, near=((5.5, 3.5), (2.5, 15.5)), far=((10.5, 3.5), (12.5, 15.5))),
                F(dy=-1, tilt=-0.1, near=((6.5, 3.5), (7.5, 14.5)), far=((10.5, 4.5), (12.5, 13.5))),
                F(near=((7.5, 4.5), (8.5, 14.5)), far=((10.5, 4.5), (14.5, 14.5)), feet=0.5),
                F(tilt=0.17, up=0.6, near=((8.5, 3.5), (9.5, 14.5)), far=((11.5, 3.5), (15.5, 14.5)), feet=0.5),
                F(up=0.4, near=((8.5, 3.5), (10.5, 15.5)), far=((12.5, 4.5), (16.5, 15.5))),
                F(dy=2, glow=0.5, near=squeeze(2, 1)["near"], far=((9.5, 5.5), (14.5, 15.5)))]
        up = dict(up=1.0, ln=(4.0, 2.9), tilt=-0.28, lean=0.13, dy=-0.5, near=((4.5, 3.5), (1.5, 15.5)),
                  far=squeeze(2)["far"])
        tele = [F(dy=2, up=0.4, glow=0.5, eye=0.5, **squeeze(2)), F(dy=2, up=1.0, glow=0.5, r=2.5, **squeeze(2)),
                F(glow=0.75, r=2.5, head=-1, **up),
                F(dx=-1, glow=1.0, head=-1, load=True, **up)]
        attack = [F(glow=0.75, halo=True, head=1, spark=0.3, **up),
                  F(dx=-2, dy=2, up=0.5, glow=0.5, eye=0.5, spark=0.6, **squeeze(2, 1)),
                  F(dx=1, dy=-1, up=0.2, glow=0.5), F(glow=-0.5)]
        return [
            clip("idle", idle, fps=7),
            clip("walk", walk, fps=10, events=[(0, "footstep")]),
            clip("telegraph", tele, durations=[0.13, 0.15, 0.15, 0.17]),
            clip("attack", attack, durations=[0.05, 0.06, 0.07, 0.08], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0, glow=-0.5)), F(dx=1, eye=0.5, glow=-0.5)], fps=12, loop=False),
            clip("death", self.death(), fps=10, loop=False),
        ]

    def death(self):
        F = lambda **kw: self.draw(RPose(**{**dict(eye=0.0, glow=-1.0), **kw}))  # noqa: E731

        def alone(piece, **kw):
            cv = TCanvas(self.W, self.H, **kw)
            piece(cv)
            return finish(cv)

        def steam(*balls):  # puff() breaks up at this size
            cv = TCanvas(self.W, self.H)
            for x, y, r in balls:
                cv.part(line=False)
                cv.tdisc((x, y), r, P.steam, flat=T[2])
                cv.tdisc((x - 0.3 * r, y - 0.3 * r), 0.6 * r, P.steam, flat=T[1])
            return fade(finish(cv), 0.8)
        flat = alone(lambda cv: rivet_head(cv, -0.5, 8.5), rot=PI / 2, center=(0, 14))
        coil = lambda x, y: alone(lambda cv: wheel(cv, (x, y), 2.0, 1.0, P.rust))  # noqa: E731
        low = dict(head=None, feet=0.0, near=None, far=None)
        lying = F(dx=-1, dy=2, **low)
        return [flash(F(glow=0.0)), F(crack=True, head=-2, glow=0.0),
                F(head=-3, dy=2, near=((5.5, 7.5), (1.5, 15.5)), far=((14.5, 6.5), (15.5, 15.5))),
                over(coil(19, 4), flat, F(dy=1, tilt=0.12, **low),
                     steam((11, 7, 2.0), (14, 4, 2.0))),
                over(coil(21, 8), flat, lying, steam((10, 6, 2.0), (14, 3, 1.0))),
                fade(over(coil(21, 13), flat, lying, steam((10, 5, 1.0), (13, 3, 1.0))), 0.4)]


emit(Rivetin, __name__)
