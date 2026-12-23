"""Outremonde, la Forge noyée: the Creusard (88x48, box 30x28), a wedge of cast iron that pushes a crucible taller than itself."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
FOOT = (57, 43)                                                       # the middle of the crucible's foot at rest: it tilts round it
CREST = [([(46, 13), (58, 7.5), (54, 13.5)], [(46, 13), (55, 1.5), (55, 13)]),   # its two blades, on the REAR edge of the lip only
         ([(57, 13), (66, 8.5), (63, 13.5)], [(56, 13), (62, 6), (62, 13)])]
WALK = [(2, 0), (0.7, 0), (-0.7, 0), (-2, 0), (-0.7, -2), (0.7, -2)]  # a paw: four frames on the ground, two in the air
PAWS = [(30, 2, True), (41, 0, True), (24.5, 3, False), (35.5, 1, False)]  # a wave from the front to the rump: no two ever touch


class CPose(Pose):
    # dx: all of it; bx, by: the wedge; sh: its shoulder, low: its rump; step: the frame of the walk; foot, ang: the crucible
    DEFAULTS = dict(dx=0, bx=0, by=0, sh=0, low=0, step=None, foot=FOOT, ang=0.0, up=0.0, glow=0.0, heat=0.0, eye=1.0, fill=0, arms=True,
                    jet=None, grit=None, chips=None, crack=False, cold=False)


class Creusard:
    ID = "creusard"
    REGION = "forge"
    W, H = 88, 48
    BOX = (29, 20, 59, 48)

    def paw(self, cv, p, x, k, far):
        gx, gy = (0, 0) if p.step is None else WALK[(p.step + k) % 6]
        bar(cv, [(x + p.bx, 40 + p.by), (x + round(p.bx / 2) + gx + (0.5 if x > 34 else -0.5), 47 + gy)], 3, P.scale,
            heat=None if far else p.heat, shade=int(far))

    def body(self, cv, p):
        """The wedge, its four paws, its two arms up to the crucible (or their stumps)."""
        q = lambda x, y, s=0.0: (x + p.bx, y + p.by - s)  # noqa: E731
        for x, k, far in PAWS[:2]:
            self.paw(cv, p, x, k, far)
        top = [q(21, 35, -p.low), q(42, 19, p.sh), q(44, 20, p.sh)]
        wedge = casting(cv, [q(21, 40, -p.low)] + top + [q(44, 42), q(24, 42)], P.iron, heat=p.heat, crown=0, side=0, seed=5)
        cv.part(line=False)
        on = dict(decal=True, clip=wedge)
        cv.tpoly([q(33, 28), q(42, 20.5, p.sh), q(43, 21, p.sh), q(43, 28)], P.iron, flat=T[1], **on)         # the shoulder in the light
        cv.tpoly([q(20, 38.5), q(44, 38.5), q(44, 41), q(23, 41)], P.iron, flat=T[3], **on)                  # the foot of the wedge
        foam(cv, [q(36, 31, p.sh), q(37, 31, p.sh), q(37, 30, p.sh), q(39, 30, p.sh), q(39, 31, p.sh), q(42, 31, p.sh), q(42, 33, p.sh), q(41, 34, p.sh), q(37, 34, p.sh), q(36, 33, p.sh)], P.foam, seed=2, lumps=0, shade=int(p.cold))
        for x, y in ((38.5, 32.5), (40.5, 32.5)):                      # its two bubbles
            cv.tline(q(x, y, p.sh), q(x, y, p.sh), P.foam, T[4], decal=True)
        cv.part(line=False)
        cv.tpoly([q(38, 23, p.sh), q(43, 23, p.sh), q(43, 25, p.sh), q(38, 25, p.sh)], P.hole, flat=T[2], **on)    # the slit
        if p.eye:
            bead(cv, q(41, 24.5, p.sh), P.eye, 4, 1)
            cv.tline(q(41.5, 24.5, p.sh), q(41.5, 24.5, p.sh), P.hole, T[4], decal=True)
        core(cv, q(31, 35), 4, P.acid, pulse=p.glow, crack=p.crack)
        at = frame(p.foot, p.ang)
        for a, b in ((q(42, 29, p.sh), at(-7, -14)), (q(42, 38), at(-6, -5))):
            bar(cv, [a, b if p.arms else (a[0] + 4, a[1] + 1)], 2, P.foam, shade=2, edge=3)
            cv.part(line=False)
            cv.tdisc(a, 1.05, P.iron, flat=T[4])                       # the rivet it turns on
        for x, k, far in PAWS[2:]:
            self.paw(cv, p, x, k, far)

    def pot(self, cv, p):
        """The crucible and what it carries, all in the coordinates of the sheet: the canvas itself tilts, so that its shades follow it."""
        x0, y0 = FOOT
        cv.t_rot, cv.t_c, cv.t_off = p.ang, FOOT, (p.dx + p.foot[0] - x0, p.foot[1] - y0)
        at = lambda x, y: (x0 + x, y0 + y)  # noqa: E731
        mask, beak, _ = crucible(cv, at(0, -29), 20, 29, P.iron, spout=2.5, fill=p.fill, heat=None if p.cold else p.heat, belly=4, pits=0)
        cv.part(line=False)
        on = dict(decal=True, clip=mask)
        cv.tpoly([at(-10, -27), at(-6, -27), at(-4.4, -4), at(-10, -4)], P.iron, flat=T[1], **on)            # its lit side
        for x, y in ((-3.5, -7.5), (-1.5, -6.5), (-2.5, -5.5), (2.5, -7.5), (3.5, -5.5), (-2.5, -14.5), (-0.5, -13.5)):   # pits, in three nests
            cv.tdisc(at(x, y), 0.6, P.iron, flat=T[4], **on)
        bow = lambda x, y: at(x, y - x * x / 60)  # noqa: E731
        for y, tones in ((-10, (4, 4, 4)), (-11, (0, 1, 2))):          # the cast hoop, a bow like the lip's
            for x, t in zip((-9, -3, 3), tones):
                cv.tpoly([bow(x + i, y) for i in range(0, 7, 2)] + [bow(x + i, y + 1) for i in range(6, -1, -2)], P.iron, flat=T[t], **on)
        for x, y, ln in ((3.5, -26, 9), (4.5, -26, 10), (-0.5, -26, 5)):
            cv.tline(at(x, y), at(x, y + ln), P.slag, T[1 if x < 4 else 2], decal=True)
        comb(cv, CREST, p.up, P.blue)
        beak = cv.T(beak)
        cv.t_rot, cv.t_off = 0.0, (p.dx, 0)
        return beak[0] - p.dx, beak[1]

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        self.body(cv, p)
        x, y = self.pot(cv, p)
        if p.jet == 0:                                                 # the first jet, still a tongue
            pour(cv, (x, y), (x + 2.5, y + 7), 4, 0.1, P.flare)
        elif p.jet == 1:                                               # the sheet of melt: as wide as the blow, 43 pixels from the middle
            pour(cv, (x + 0.5, y + 2), (78, 43.5), 8, 0.25, P.flare)
            for q, a in (((71.5, 41), -2.2), ((84, 40), -0.9)):        # two splashes
                droplet(cv, q, 1.2, P.solid(P.flare), ang=a, tail=0.8)
        if p.jet in (1, 2):                                            # where it lands, then falls back: 4 pixels high
            cv.part(line=False)
            for w, h, m, t in ((8, 4, P.ember, 3), (7, 2.8, P.flare, 1), (4.5, 1.5, P.flare, 0)):
                cv.tellipse((78, 47), w, h, m, flat=T[t], within=lambda px, py: py <= 47)
        if p.jet is not None and p.jet >= 2:
            for dx, dy in ((2, 5), (4, 12)) if p.jet == 2 else ((3, 16), (5, 22)):
                droplet(cv, (x + dx, y + dy), 1.4, P.solid(P.flare), ang=PI / 2, tail=0.8)
        for x, y in p.grit or ():                                      # grains it scrapes from the ground
            cv.part(line=False)
            cv.tline((x, y), (x, y), P.bare(P.foam), T[0])
        if p.chips is not None:
            trickle(cv, (20, 31), 14, p.chips, P.bare(P.scale), n=3, thread=0, drift=-6, tone0=0)
        return finish(chill(cv) if p.cold else cv)

    def lay(self, p, blocks, foot, ang, steam=None):
        """One frame of the end: the wedge in three blocks, the crucible on its flank."""
        crack = [(31, 26), (33, 28.5), (35, 28.7), (39, 28), (45, 28.5)]
        cuts = [[(20, 0)] + crack + [(60, 28), (60, 0)],                                       # the shoulder and its eye
                [(0, 0), (20, 0)] + crack[:3] + [(35, 39), (33, 39), (33, 48), (0, 48)],                           # the ramp and its heart, whole
                crack[2:] + [(45, 48), (33, 48), (33, 39), (35, 39)]]                                    # the front and its plate of foam
        img = shatter(self.W, self.H, lambda cv: (self.body(cv, p), chill(cv)), [(cuts[k], c, to, a) for k, c, to, a in blocks])
        cv = TCanvas(self.W, self.H)
        self.pot(cv, CPose(cold=True, foot=foot, ang=ang))
        img = over(img, finish(chill(cv)))
        return img if steam is None else vapour(img, (22, 30), steam, P.steam, h=9, w=2)

    def clips(self):
        F = lambda **kw: self.draw(CPose(**kw))  # noqa: E731
        x, y = FOOT
        tele = [dict(by=1, up=0.5, glow=0.25, heat=0.2),
                dict(by=1, bx=-2, foot=(x - 2, y), up=0.8, glow=0.5, heat=0.5),
                dict(by=1, bx=-4, foot=(x - 2, y), ang=-0.14, up=1, glow=0.75, heat=0.8, fill=0.5),
                dict(by=1, bx=-4, foot=(x - 2, y), ang=-0.14, up=1, glow=1, heat=1, fill=0.5, dx=1)]
        blow = [dict(bx=-4, sh=1, foot=(47, 38), ang=0.70, up=0.5, glow=1, heat=1, fill=1, jet=0),
                dict(bx=-4, by=1, foot=(47, 38), ang=0.76, up=0.4, glow=0.75, heat=1, fill=1, jet=1),
                dict(bx=-4, foot=(48, 39), ang=0.62, up=0.25, glow=0.5, heat=0.5, fill=1, jet=2),
                dict(bx=-2, foot=(52, 41), ang=0.35, up=0.1, glow=0.25, heat=0.2, fill=0.5, jet=3)]
        dead = dict(cold=True, glow=-1, eye=0, heat=None)
        D = CPose(arms=False, **dead)
        fall = [(1, (28, 47), (27, 46), -0.25), (2, (39, 47), (40, 45.5), 0.35), (0, (39, 24), (19, 27), -1.2)]
        heap = [(0, (39, 24), (9, 45), -2.55), (1, (28, 38), (21, 38), -0.8), (2, (39, 38), (38, 42), 1.5)]
        return [
            clip("idle", [F(), F(sh=1, glow=0.5), F(eye=0), F(foot=(x, y + 1), glow=0.25)], fps=6),
            clip("walk", [F(step=0, foot=(x + 1, y + 2)), F(step=1, sh=1, foot=(x + 1, y + 3)),                 # the crucible hangs low, then scrapes
                          F(step=2, foot=(x, y + 4), grit=[(51, 46), (50, 46), (49, 45)]),
                          F(step=3, bx=1, foot=(x, y + 4), grit=[(48, 44), (47, 44), (45, 43)]),               # the wedge shoves
                          F(step=4, bx=1, sh=1, low=1, foot=(x + 1, y + 3)), F(step=5, foot=(x + 1, y + 2))], fps=10,
                 events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(**kw) for kw in tele], durations=[0.15] * 4),
            clip("attack", [F(**kw) for kw in blow], durations=[0.05] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, chips=0.4)], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True), F(by=1, foot=(x, y + 1), **dead), F(arms=False, by=1, foot=(58, 45), ang=0.52, **dead),
                           self.lay(D, fall, (50.5, 42), 1.15), self.lay(D, heap, (50, 42), 1.3, 0.4), self.lay(D, heap, (50, 42), 1.3)],
                 fps=8, loop=False),  # cold from frame 2, then broken clean in three
        ]


emit(Creusard, __name__)
