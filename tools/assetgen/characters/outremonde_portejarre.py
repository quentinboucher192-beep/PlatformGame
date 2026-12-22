"""Outremonde, les Sables creux: the Portejarre (36x32, box 22x24), a low beast that carries an urn; two Bechons look out of its crack."""
from outremonde_common import *  # noqa: F401,F403
from raster import _disc_max

P = PAL["sables"]
CRACK = [(-1.4, -5.0), (0.6, -4.4), (2.0, -4.0), (2.2, -1.8), (4.2, -0.6), (4.8, 2.6), (6.0, 4.0), (4.4, 5.6), (1.4, 5.2), (-0.8, 5.8), (-1.6, 3.0),
         (-4.6, 2.2), (-5.0, -0.6), (-4.0, -4.0)]
BRANCH = [[(1.5, -4), (3.5, -6), (2.5, -8)], [(-4.5, 1), (-6.5, 2.5), (-6.5, 4.5)]]  # the two thin ends of the crack, uneven
BREAK = [[(1, -4), (3, -6), (3, -7)], [(3, -2), (6, -3), (7, -5)], [(-5, 0), (-7, -1), (-8, 1)], [(-2, 4), (-4, 5), (-5, 7)], [(6, 4), (8, 2)]]
# the four sherds of the broken urn, cut out of it around its centre, and the middle each one turns around: a neck, a dome, a foot, a bowl
NECK, TOP, FOOT, BELLY = SHERDS = [
    ([(-20, -14), (-6.5, -14), (-5, -5), (-6.5, -2.5), (-4.5, 0), (-6.5, 3), (-5, 5), (-6, 14), (-20, 14)], (-10, 0)),
    ([(-9, -14), (-9, 0.5), (-6.5, -1), (-4, -2.4), (-1.5, -1.4), (1, -2.6), (3.5, -1), (6, 0.5), (6, -14)], (-1, -4.5)),
    ([(3.5, -14), (4.5, -5), (3, -3), (4.6, 0), (3, 2.5), (4.5, 5), (4, 14), (20, 14), (20, -14)], (8, 0)),
    ([(-9, 14), (-9, -1), (-6, 1), (-3.5, 2.4), (-1.5, 1.2), (1, 2.6), (3.5, 1.4), (6, -1), (6, 14)], (-1, 4.5))]


class JPose(Pose):
    # dx, dy: the whole beast; ux, uy, ua: the urn off its seat and its tilt (+: forward); hind: how far the rump is lifted;
    # head: the head up (-) or down (+); look: the two eyes in the crack, 1 open, 0 shut, None: gone; eyey: their hop;
    # feet: (far hind, far fore, hind, fore) shifts; front: the urn before the beast;
    # heart: its half size; press: the urn crushed on the ground by the blow; run: the sand from the mouth;
    # blow: the dust of the blow, -1: the swing before it
    DEFAULTS = dict(dx=0, dy=0, ux=0.0, uy=0.0, ua=0.0, hind=0.0, head=0.0, look=1.0, eyey=0, front=False, feet=((0, 0),) * 4,
                    glow=0.0, heart=3.0, press=0.0, up=0.0, blade=9.0, eye=1.0, run=None, crack=False, lit=False, blow=None, squat=0.0)


class Portejarre:
    ID = "portejarre"
    REGION = "sables"
    W, H = 36, 32
    BOX = (7, 8, 29, 32)

    @staticmethod
    def jar(cv, up, blade=9.0):
        """The empty jar around (0, 0), its mouth to the left, the crest round its neck. Returns the belly's mask."""
        cv.part()
        neck = cv.tpoly([(-13, -2.2), (-6, -2.6), (-6, 3.0), (-13, 2.6)], P.clay, flat=T[2])
        cv.tpoly([(-13, 0.6), (-6, 0.6), (-6, 3.2), (-13, 3.0)], P.clay, flat=T[3], decal=True, clip=neck)
        cv.part()
        lip = cv.tpoly([(-17, -5.0), (-15.4, -5.0), (-12.4, -2.8), (-12.4, 2.8), (-15.4, 5.0), (-17, 5.0)], P.clay, flat=T[2])
        cv.tpoly([(-17, -5.0), (-12.4, -5.0), (-12.4, -1.0), (-17, -1.0)], P.clay, flat=T[1], decal=True, clip=lip)
        cv.tellipse((-15.2, 0), 1.2, 3.4, P.hole, flat=T[3], decal=True, clip=lip)  # the dark of the mouth behind its lip
        cv.tline((-16.5, -4.5), (-16.5, 4.5), P.clay, T[0], decal=True)
        if up is not None:
            rose(cv, [(-5.6, -6.0, 0.72 + 0.28 * up), (-7.6, -2.8, 0.4 + 0.6 * min(1.0, 2 * up)), (-7.0, 4.4)], up, blade, P.salt, w=3.0,
                 lie=(-PI + 0.75, -PI + 0.5, PI - 0.3), stand=(-PI / 2 + 0.1, -PI / 2 - 0.7, PI / 2 + 0.6))
        cv.part()
        cv.tcapsule((7.5, 0), (8.0, 0), 4.2, 4.0, P.clay, bias=-0.1)  # the foot of the jar
        cv.part()
        body = cv.tellipse((0, 0), 9.4, 8.2, P.clay, bias=-0.1)
        for x in (4.0, 7.0):  # the engraved frieze: two rings and the marks between them
            for v0, v1 in ((-7, -3), (-3, 2), (2, 7)):
                cv.tline((x + 0.5 - v0 * v0 * 0.04, v0), (x + 0.5 - v1 * v1 * 0.04, v1), P.clay, T[4], decal=True)
        for y in (-5, -2, 1, 4):
            cv.tline((6.2 - y * y * 0.04, y), (6.2 - y * y * 0.04, y + 0.9), P.clay, T[0 if y < 0 else 1], decal=True)
        for x0, x1, y, tone in ((-7, -4, -4, 3), (-9, -6, 0, 3), (-8, -4, 3, 4), (-4, 1, 6, 4)):
            cv.tline((x0 + 0.5, y + 0.5), (x1 + 0.5, y + 0.5), P.clay, T[tone], decal=True)  # the beds of the clay
        return body

    def urn(self, cv, p):
        """The jar on the back, its mouth behind, its crack, the heart and the two pairs of eyes in it."""
        c = (20 + p.ux + p.dx, 14.5 + p.uy + p.dy)
        cv.t_rot, cv.t_c, cv.t_off, cv.t_s = p.ua, (0.0, 0.0), c, (1 - p.press, 1 + p.press)
        body = self.jar(cv, p.up, p.blade)
        for pts in BREAK if p.crack else ():
            for a, b in zip(pts, pts[1:]):
                cv.tline(a, b, P.hole, T[3], decal=True)
        cv.part(line=False)
        for pts in BRANCH:
            for a, b in zip(pts, pts[1:]):
                cv.tline(a, b, P.hole, T[3], decal=True)
        cv.tpoly(CRACK, P.hole, flat=T[3], decal=True, clip=body)
        if p.lit:
            cv.tpoly([(x * 1.12, y * 1.12) for x, y in CRACK], P.fulgur, flat=T[2], decal=True, clip=body)
            cv.tpoly([(x * 0.85, y * 0.85) for x, y in CRACK], P.fulgur, flat=T[3], decal=True, clip=body)
        fulgurite(cv, (-1.0, -1.0), p.heart, P.fulgur, pulse=p.glow, crack=p.crack, halo=False)
        if not p.lit:  # a chip of clay bites the rim of the heart: a crack, not a porthole
            cv.tpoly([(-6.0, 0.4), (-2.6, 0.8), (-1.6, 2.6), (-3.0, 3.6), (-6.0, 3.0)], P.clay, flat=T[3], decal=True, clip=body)
        if p.look is not None:
            for x, y in ((3.2, 2.0), (1.2, 4.0)):
                q = cv.T((x, y))
                cv.t_rot, cv.t_off = 0.0, (0.0, 0.0)
                if p.look >= 0.5:
                    bead(cv, (q[0], q[1] + p.eyey), P.eye, 1, 1)
                cv.t_rot, cv.t_off = p.ua, c
        mouth = cv.T((-15.5, 4.5))
        cv.t_rot, cv.t_off, cv.t_s = 0.0, (0.0, 0.0), (1.0, 1.0)
        return mouth

    def beast(self, cv, p):
        """The low body: it swings around its fore paws; the paws stay where they are planted."""
        paw = (24 + p.dx, 31.0)
        cv.t_rot, cv.t_c, cv.t_off = p.hind, paw, (0, 0)
        y = p.dy + p.squat
        hips = [cv.T((x + p.dx, 26 + y)) for x in (15, 25, 12.5, 22)]
        raised = [cv.T((x + p.dx, 31 + p.dy)) for x in (14, 25.5, 11, 21.5)]
        cv.t_rot = 0.0
        far = P.far(P.chitin)
        for k in (0, 1):
            self.paw(cv, hips[k], raised[k], p.feet[k], far, k % 2 == 0 and p.hind)
        cv.t_rot = p.hind
        d = p.dx
        cv.part()
        cv.tellipse((14.5 + d, 24.5 + y), 5.0, 3.6, P.chitin)
        cv.tcapsule((15 + d, 24.6 + y), (25.5 + d, 24.4 + y), 3.2, 3.0, P.chitin)
        strata(cv, [(9 + d, 20 + y), (12 + d, 21 + y), (25.5 + d, 21 + y), (28 + d, 20 + y), (27 + d, 24 + y), (10 + d, 24 + y)], P.sandstone, band=2.0, seed=2, step=0.3, notch=0.0)
        h = (29.0 + d, 25.0 + y + p.head)
        cv.part()
        cv.tcapsule((25.5 + d, 24.0 + y), h, 2.4, 2.6, P.chitin, flat=T[2])  # the neck and the pebble of a head
        face = cv.tellipse(h, 3.6, 2.9, P.chitin, ang=0.12, flat=T[2])
        cv.tellipse((h[0] - 0.8, h[1] - 1.4), 2.9, 1.9, P.chitin, flat=T[1], decal=True, clip=face)
        cv.tcapsule((h[0] - 2.0, h[1] - 2.4), (h[0] + 1.0, h[1] - 2.4), 0.5, 0.5, P.chitin, flat=T[0], decal=True, clip=face)
        cv.tcapsule((h[0] - 1.0, h[1] + 2.4), (h[0] + 3.0, h[1] + 1.8), 0.6, 0.6, P.chitin, flat=T[3], decal=True, clip=face)
        q = cv.T((h[0] + 1.2, h[1] - 0.2))
        cv.t_rot, cv.t_off = 0.0, (0, 0)
        bead(cv, q, P.eye, 2, 1, open=p.eye)
        for k in (2, 3):
            self.paw(cv, hips[k], raised[k], p.feet[k], P.chitin, k % 2 == 0 and p.hind)

    @staticmethod
    def paw(cv, hip, raised, shift_, m, up):
        foot = raised if up else (raised[0] + shift_[0], 31.0 + shift_[1])
        cv.part()
        cv.tcapsule(hip, foot, 1.5, 1.2, m)
        cv.tcapsule(foot, (foot[0] + 1.0, foot[1]), 1.1, 0.9, m)

    def draw(self, p):
        cv = TCanvas(self.W, self.H)
        if p.blow == -1:  # the arc of light the mouth leaves behind it as the urn goes over
            cv.part(line=False)
            ring = lambda a, q: (18.0 + q * math.cos(a), 22.0 + q * math.sin(a))  # noqa: E731
            for a0, a1, q0, w in ((-1.02 * PI, -0.68 * PI, 16.0, 5.0), (-0.3 * PI, 0.06 * PI, 16.0, 2.5)):
                arc = [(a0 + (a1 - a0) * k / 8, w * k / 8) for k in range(9)]
                cv.tpoly([ring(a, q0) for a, _ in arc] + [ring(a, q0 - h) for a, h in reversed(arc)], P.flare, flat=T[1])
        if p.front:
            self.beast(cv, p)
        mouth = self.urn(cv, p)
        if not p.front:
            self.beast(cv, p)
        if p.run is not None:
            trickle(cv, (math.floor(mouth[0]) + 0.5, mouth[1]), 30 - mouth[1], p.run, P.dust, n=2)
        if p.blow is not None and p.blow >= 0:
            self.dust(cv, p.blow)
        return finish(cv)

    @staticmethod
    def dust(cv, t):
        """The sand the belly throws from where it strikes (29, 32), low and towards the right."""
        if t == 0:  # the frame of the blow: a crown of light on both sides of the foot
            spray(cv, (22.5, 31.5), 6.0, 6.0, 0.0, P.flare, n=4)
            spray(cv, (31.0, 31.5), 5.0, 9.0, 0.0, P.flare, n=4)
            return
        for k, (x, y, w) in enumerate(((24.0 - 2 * t, 30.4, 2.4), (30.0 + t, 28.4, 2.4), (32.0, 30.4, 1.8))):
            q = (x, y - 2.5 * t)
            puff(cv, q, w, P.dust, age=0.8 * t, seed=3 + k)
            if t < 0.6:
                cv.part(line=False)
                cv.tcapsule((q[0] - 0.9, q[1] - 0.9), (q[0] - 0.2, q[1] - 1.1), 0.5, 0.5, P.dust, flat=T[0])
        sparks(cv, (29.5, 27.5), -PI / 2 + 0.2, 0.5 + 0.5 * t, P.dust, n=4, r=6.0, spread=1.0, seed=4)

    def clips(self):
        F = lambda **kw: self.draw(JPose(**kw))  # noqa: E731
        idle = [F(run=0.0), F(uy=-1, heart=3.5, up=0.07, run=1 / 6), F(uy=-1, heart=3.5, up=0.1, look=0.0, run=2 / 6),
                F(uy=-0.5, ua=0.03, up=0.06, head=-1, run=3 / 6), F(squat=0.5, uy=0.5, head=1, run=4 / 6), F(eyey=-1, run=5 / 6)]
        walk = []
        for i in range(8):
            g = [gait(TAU * i / 8, ph, 1.6, 2.0) for ph in (PI / 2, -PI / 2, PI, 0.0)]
            walk.append(F(feet=g, uy=-(i % 2), ua=(0, 0.06, 0, 0, 0, -0.06, 0, 0)[i], head=(0, 0, 1, 0, 0, 0, 1, 0)[i], run=i / 8))
        tele = [F(dx=-1, squat=1, head=1, uy=1, up=0.3, glow=0.3, heart=3.5, eye=0.5, run=0.2),
                F(dx=-1, hind=0.14, uy=-1, ux=0.5, ua=0.16, up=0.6, blade=6.0, glow=0.5, heart=3.5, head=0.5, run=0.5),
                F(dx=-1, squat=1, hind=0.26, ux=1.5, uy=1, ua=0.44, up=1.0, blade=6.5, glow=0.75, head=0.5),
                F(dx=-2, squat=1, hind=0.26, ux=1.5, uy=1, ua=0.44, up=1.0, blade=6.5, glow=1.0, lit=True, head=0.5)]
        # the fore paws stay planted from the telegraph on: only the urn goes, over the head and down in front
        slam = dict(dx=-2, hind=0.4, ux=5.5, uy=7, ua=1.1, up=0.8, blade=8.0, glow=1.0, lit=True, head=1, eye=0.0, front=True)
        attack = [F(blow=-1, **{**slam, "hind": 0.34, "ux": 5, "uy": 4.5, "ua": 0.85, "up": 1.0}), F(blow=0.0, press=0.07, **slam),
                  F(blow=0.3, press=0.04, **{**slam, "uy": 8, "glow": 0.75}), F(blow=0.6, **{**slam, "up": 0.6, "glow": 0.5, "lit": False})]
        recover = [F(blow=0.9, **{**slam, "up": 0.5, "glow": 0.5, "lit": False}),
                   F(dx=-1, hind=0.2, ux=2, uy=5, ua=0.85, up=0.4, glow=0.3, eye=0.5, front=True),
                   F(dx=-1, squat=1, hind=0.08, ux=1.5, uy=2.5, ua=0.6, up=0.4, blade=7.0),
                   F(dx=-1, ux=1, uy=0, ua=0.26, up=0.5, blade=7.5, run=0.3), F(run=0.6)]
        return [
            clip("idle", idle, fps=6),
            clip("walk", walk, fps=10, events=[(k, "footstep") for k in (0, 2, 4, 6)]),
            clip("telegraph", tele, durations=[0.14, 0.15, 0.15, 0.16]),
            clip("attack", attack, durations=[0.03, 0.04, 0.04, 0.04], events=[(0, "fire")]),
            clip("recover", recover, durations=[0.14, 0.16, 0.18, 0.20, 0.22], loop=False),
            clip("hurt", [flash(F(dx=-1, eye=0.0)), F(dx=1, up=0.5, eye=0.5, glow=-0.5, run=0.3)], fps=12, loop=False),
            clip("death", self.death(), fps=10, loop=False, events=[(1, "sfx:shell_shatter")]),
        ]

    def death(self):
        F = lambda **kw: self.draw(JPose(**kw))  # noqa: E731

        def ruin(*sherds, body=None, dead=False, heap=None, blade=None, beds=False):
            """What is left: the `sherds` (which, where its middle is, its angle), the beast over them, the dune, one `blade` of the crest
            (its foot, its angle) that flies, falls and stays planted; it all dries."""
            layers_ = []
            cv = TCanvas(self.W, self.H)
            if beds:  # the saddle and the body, two beds that slide apart into the dune
                strata(cv, [(13, 23), (30, 23), (31, 28), (12, 28)], P.chitin, band=2.0, seed=4, step=0.6)
                strata(cv, [(7, 19), (23, 19), (25, 23.5), (6, 23.5)], P.sandstone, band=2.0, seed=2, step=0.6)
            slabs = finish(cv)
            for (cut, mid), at, ang in sherds:
                cv = TCanvas(self.W, self.H, rot=ang, center=mid, offset=(at[0] - mid[0], at[1] - mid[1]))
                self.jar(cv, 0.3 if dead else None)
                gone = ~cv.poly_mask([cv.T(q) for q in cut])
                cv.erase(gone)
                if not dead:  # the break shows the inside of the jar
                    cv.put(_disc_max(gone, round(1.5 * cv.R)), T[4], P.clay, decal=True)
                layers_.append(finish(cv))
            cv = TCanvas(self.W, self.H, offset=(20, 14.5))
            if dead:  # the dark of the urn between its two halves, the heart gone out
                cv.tpoly([(1, -7.8), (2.6, -6), (4.4, -4), (3.6, 0), (5.4, 3), (3, 7), (0, 6), (-2, 4), (-5, 2), (-5, -2), (-2.6, -4), (-0.6, -6)], P.hole, flat=T[3])
                fulgurite(cv, (-0.5, -0.5), 3.0, P.fulgur, pulse=-1.0, halo=False)
            else:
                layers_ = [flash(f, 0.28, P.sandstone.ramp[2]) for f in layers_]
            heart_ = finish(cv)
            cv = TCanvas(self.W, self.H)
            if body:
                self.beast(cv, JPose(**body))
            beast = flash(finish(cv), 0.12 if dead else 0.28, P.sandstone.ramp[2])
            cv = TCanvas(self.W, self.H)
            if blade:
                shard(cv, *blade, 9.0, 3.0, P.salt)
            if heap:
                dune(cv, (18, 32), heap[0], heap[1], P.sandstone, lean=0.2, seed=3)
            return over(slabs, *layers_, heart_, beast, finish(cv))
        planted = ((19, 29), -PI / 2 + 0.3)
        low = dict(eye=0.0, squat=2.5, head=1.5, feet=((-2, 0), (2, 0), (-3, 0), (2, 0)))
        return [flash(F(eye=0.0)), F(crack=True, eye=0.0),
                ruin((NECK, (10.5, 15), -0.12), (BELLY, (18.5, 20), 0.0), (FOOT, (28.5, 15), 0.15), (TOP, (19, 9), -0.1), dead=True,
                     body=dict(eye=0.0, squat=1, head=1)),
                ruin((NECK, (10, 17), -0.5), (BELLY, (17, 21.5), -0.1), (FOOT, (29, 20), 0.6), (TOP, (21, 6.5), 0.15), body=low, blade=((13, 11), -PI / 2 - 0.7)),
                ruin((TOP, (24, 16.5), 0.6), (NECK, (9, 28.5), -1.1), (FOOT, (29.5, 28), 1.0), beds=True, heap=(26, 7), blade=((17, 21), -PI / 2 - 0.2)),
                ruin((NECK, (9, 29.5), -1.1), (FOOT, (28, 29), 1.1), (TOP, (14, 28), -0.3), heap=(20, 5), blade=planted),
                fade(ruin((NECK, (9, 31), -1.1), (FOOT, (28, 31), 1.1), heap=(20, 4), blade=planted), 0.4)]


emit(Portejarre, __name__)
