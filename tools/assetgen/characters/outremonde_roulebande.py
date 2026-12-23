"""Outremonde, la Forge noyée: the Roulebande (144x32, box 40x26), a conveyor come alive: a wedge that slopes down to its nose, two
ingots riding on it and a ram of blued steel in front. The frame is wide for the rod of the ram, drawn as far as it hits."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
BIG, RA = (60, 19.5), 11.5      # the great roller at the back, its belt included: the ground is its lowest row
NOSE, RB = (85, 25), 6.0        # the small one, where the eyes are
RIDE = (70, 80)                 # where the two ingots ride at rest, their middles
PLATE = 91                      # the left side of the ram's plate at rest
SLOPE = 0.462                   # of the belt's upper strand
PITCH = 6                       # between two cleats: one pixel a frame, the walk loops
HUB = 0.68


class RPose(Pose):
    DEFAULTS = dict(dx=0, run=0, turn=0.0, ride=(0, 0), hop=(0, 0), ram=0, lift=0, glow=0.0, up=0.0, heat=0.0, shake=0, eye=1.0,
                    sag=0.0, squash=0, back=0, lean=0, crack=False, hit=None, speed=False, chips=(), cold=False)


class Roulebande:
    ID = "roulebande"
    REGION = "forge"
    W, H = 144, 32
    BOX = (52, 6, 92, 32)
    CREST = [([(59, 8), (50, 8), (54, 12)], [(60, 8), (52, 2), (55, 11)]),      # on top of the great roller, at its back
             ([(54, 13), (48, 13), (52, 18)], [(56, 10), (47, 6), (53, 16)])]

    # ------------------------------------------------------------------ pieces
    def ingot(self, cv, c, ang, light, slope=0.0, h=5.5):  # `c`: the middle of its foot; narrower at the top, as it left its mould
        at = frame(c, ang)
        block = casting(cv, [at(-3.5, -3.5 * slope), at(-3, -h - slope), at(3, -h + slope), at(3.5, 3.5 * slope)], P.iron, crown=0,
                        side=0.17, pits=0, shade=-1 if light else 0)
        self.dot(cv, at(*((0.5, -2) if light else (-1.5, -3))), P.iron, 3 if light else 4, block)

    def dot(self, cv, q, m, tone, clip):  # one pixel at the point `q`
        cv.part(line=False)
        x, y = cv.T(q)
        if cv.R == 1:
            x, y = math.floor(x) + 0.5, math.floor(y) + 0.5
        cv.disc((x, y), 0.56, m, flat=T[tone], decal=True, clip=clip)

    def rim(self, cv, c, rx, ry, turn, clip):  # four rivets and four pits near the edge: a quarter of a turn loops
        for i in range(4):
            for d, k, marks in ((0.0, 0.84, ((0, 0, 0), (0, 1, 4))), (0.13, 0.89, ((0, 0, 4),))):
                a = TAU * (turn + d + i / 4)
                for x, y, tone in marks[::-1]:
                    self.dot(cv, (c[0] + math.cos(a) * rx * k + x, c[1] + math.sin(a) * ry * k + y), P.iron, tone, clip)

    def strand(self, x, p):     # the top of the upper strand, that sags by `sag` pixels under its load
        n = math.asin((RA - RB) / math.hypot(NOSE[0] - BIG[0], NOSE[1] - BIG[1])) + math.atan2(NOSE[1] - BIG[1], NOSE[0] - BIG[0]) - PI / 2
        a, b = polar(BIG, n, RA), polar(NOSE, n, RB)
        if x < a[0]:
            return BIG[1] - math.sqrt(RA ** 2 - (x - BIG[0]) ** 2)
        return a[1] + (x - a[0]) * (b[1] - a[1]) / (b[0] - a[0]) + self.dip(x, p)

    def dip(self, x, p):
        return p.sag * np.sin(PI * np.clip((x - 64) / 21.0, 0, 1)) ** 2

    def cleats(self, cv, p):    # two pixels wide, their foot in the belt, their head one pixel above it; below, they come back
        run, belt_ = p.run % PITCH, cv.occupied()
        for a, b in ((1, 2), (0, 1)):  # the strand a tone darker than the heads
            cv.inten[belt_ & (cv.py < 26) & (cv.px > 64) & (cv.inten == np.float32(T[a]))] = T[b]
        cv.part(line=False)
        for x in range(60 + run, 87, PITCH):
            y = self.strand(x + 1, p)
            if cv.R == 1:       # the first row of the belt there: a head always stands out by one whole pixel
                y = int(np.argmax(belt_[:, int(cv.T((x, 0))[0])]))
            k = 0.4 * SLOPE     # it leans with the belt, less than half a pixel: whole pixels in x1
            slab = lambda u, v: [(x, y + u - k), (x + 2, y + u + k), (x + 2, y + v + k), (x, y + v - k)]  # noqa: E731
            cv.tpoly(slab(0, 2), P.scale, flat=T[3])
            cv.tpoly(slab(-1, 0), P.scale, flat=T[0])
        for x in range(64 + (-run) % PITCH, 85, PITCH):
            cv.tpoly([(x, 29), (x + 2, 29), (x + 2, 30), (x, 30)], P.scale, flat=T[4], decal=True)
            cv.tpoly([(x, 30), (x + 2, 30), (x + 2, 31), (x, 31)], P.ember, flat=T[3], decal=True)

    def nose(self, cv, c, eye=1.0, heat=0.0):  # the small roller: a face of cast iron, its eyes in a slit, its belly reddened from below
        r = RB - 1
        disc = casting(cv, [(c, r, r, 0.0)], P.iron, crown=0, side=0, pits=0)
        q = cv.T(c)
        x, y = cv.px - q[0], cv.py - q[1]
        cv.part(line=False)
        cv.tellipse(c, r, r, P.iron, flat=T[3], decal=True, clip=disc & (np.hypot(x + 1.5, y + 1.5) > r))
        cv.tellipse(c, r, r, P.ember, flat=T[2 if heat > 0.6 else 3], decal=True, clip=disc & (y > 0) & (np.hypot(x, y + 2.4) > r + 0.2))
        x, y = c[0] - 4, c[1] - 3
        cv.tpoly([(x, y), (x + 7, y), (x + 7, y + 3), (x, y + 3)], P.iron, flat=T[4], decal=True, clip=disc)
        for x in (-2, 1):
            bead(cv, (c[0] + x, c[1] - 1), P.eye, 2, 2, open=eye)

    def plate(self, cv, x, y, heat, lean=0):
        casting(cv, [(x - lean, 17 + y), (x + 3 - lean, 17 + y), (x + 3, 30 + y), (x, 30 + y)], P.blue, heat, crown=0, side=0, pits=0, shade=1, edge=0)

    def drum(self, cv, c, ry, thick):  # the great roller fallen over: its face seen from above, `thick` its side
        x, y = c
        r = RA - 1
        casting(cv, [((x, y + thick), r, ry, 0.0)], P.iron, crown=0, side=0, pits=0, shade=1)
        cv.tpoly([(x - r, y), (x + r, y), (x + r, y + thick), (x - r, y + thick)], P.iron, flat=T[3])
        self.rim(cv, c, r, ry, 0.06, roller(cv, c, (r, ry), P.iron, hub=HUB))
        core(cv, c, (4, max(1.5, 0.42 * ry)), P.acid, pulse=-1.0)

    # ------------------------------------------------------------------ the beast
    def draw(self, p):          # run: pixels the belt has run, turn: the roller (turns), ride: pixels each ingot has slid down, ram: pixels the plate is out
        cv = TCanvas(self.W, self.H, offset=(round(p.dx), 0))
        big = (BIG[0] + p.shake, BIG[1])
        x = PLATE + p.ram
        if p.ram > 3:
            bar(cv, [(NOSE[0], 26), (x + 1, 26)], 3, P.blue, heat=0.0)
        nose = (NOSE[0] - p.back, NOSE[1])
        flat = cv.py            # the upper strand sags: the belt is read a little higher there
        cv.py = flat - np.where(flat < 24, self.dip(cv.px - cv.T((0, 0))[0], p), 0).astype(np.float32)
        belt(cv, big, RA - 0.05, nose, RB, P.scale, w=2.0, cleats=0, heat=p.heat)
        cv.py = flat
        self.cleats(cv, p)
        for i in (0, 1):
            q = RIDE[i] + p.ride[i]  # by whole pixels: their drawing never changes
            self.ingot(cv, (q, math.floor(9.6 + SLOPE * (q - 64.8) + self.dip(q, p)) + 0.5 - p.hop[i]), 0.0, i == 0, SLOPE, 5.5 - p.squash)
        wheel_ = roller(cv, big, RA - 2.1, P.iron, hub=HUB)
        self.rim(cv, big, RA - 2, RA - 2, p.turn, wheel_)
        q = cv.T(big)           # its foot reddened from below, 2 to 3 pixels
        foot = np.hypot(cv.px - q[0], cv.py - q[1] + 4.0) > (10.7 if p.heat > 0.6 else 11.2)
        cv.tellipse(big, RA - 2, RA - 2, P.ember, flat=T[2 if p.heat > 0.6 else 3], decal=True, clip=wheel_ & foot)
        self.nose(cv, nose, p.eye, p.heat)
        self.plate(cv, x, -p.lift, p.heat, p.lean)
        comb(cv, self.CREST, p.up, P.blue)
        core(cv, BIG, (4, 4.5), P.acid, pulse=p.glow, crack=p.crack)
        if 0.2 < p.glow < 0.5:  # half way to the swollen heart: its clear point spreads
            cv.tcapsule((59, 18), (60, 18), 1.0, 1.0, P.acid, flat=T[1], decal=True)
        if p.speed:
            for y, a, b in ((19.5, 125, 132), (22.5, 119, 131), (29.5, 122, 130)):
                cv.tline((a, y), (b, y), P.bare(P.blue), T[0])
        if p.hit is not None:
            if p.hit == 0:
                burst(cv, (x + 2, 27.5), 4.6, P.flare, tone=1)
                burst(cv, (x + 2, 27.5), 3.6, P.flare, turn=0.125)
            else:
                burst(cv, (x + 2, 28), 3.2, P.flare, turn=0.125, tone=1)
        for x, y in p.chips:    # the hurt: three flakes of mill scale
            cv.part(line=False)
            cv.tline((x, y), (x + 1, y), P.bare(P.scale), T[1])
        return finish(chill(cv) if p.cold else cv)

    # ------------------------------------------------------------------ its end
    def broken(self):           # the belt gives way at the top: an end stays on the great roller, the other sags; an ingot goes over the nose
        cv = TCanvas(self.W, self.H)
        bar(cv, [(60, 30), (85, 30)], 2, P.scale)
        bar(cv, arc(BIG, RA - 1, PI / 2, PI * 1.7, 16) + [(70, 12)], 2, P.scale)
        self.rim(cv, BIG, RA - 2, RA - 2, 0.03, roller(cv, BIG, RA - 2.1, P.iron, hub=HUB))
        bar(cv, bezier((72, 24), (77, 27), (78, 20), (86, 20), 10), 2, P.scale)
        bar(cv, arc(NOSE, RB - 1, -PI / 2, PI / 2, 8), 2, P.scale)
        self.nose(cv, NOSE)
        self.plate(cv, PLATE, 1, None)
        self.ingot(cv, (67, 10.5), 0.0, True, 0.35)
        self.ingot(cv, (99, 25), 0.9, False)
        comb(cv, self.CREST, 0, P.blue)
        core(cv, BIG, (4, 4.5), P.acid, pulse=-1.0)
        return finish(chill(cv))

    def fallen(self, down):     # down: False the great roller tips over, True everything lies on the ground, an ingot on the heap
        cv = TCanvas(self.W, self.H)
        c, ry, thick = ((61, 22.5), 5.0, 3.5) if down else ((60, 19.5), 8.0, 3.5)
        blades = [[(57, 19), (49, 20), (54, 23.5)], [(54, 25), (47, 28), (54, 30)]] if down else [[(58, 12), (49, 12), (53, 16)], [(54, 15), (46, 18), (54, 21)]]
        nose = (85, 26)
        bar(cv, [(64, 30), (85, 30)], 2, P.scale)                               # the lower strand stays on the ground; its broken end falls back on it
        bar(cv, bezier((74, 29), (76, 27.5), (78, 21), nose, 12) if down else bezier((75, 28), (77, 27), (78, 18), nose, 14), 2, P.scale)
        comb(cv, [(blades[1], blades[1])], 0, P.blue)
        self.drum(cv, c, ry, thick)
        if not down:                                                            # what is left of the belt round the great roller
            bar(cv, [(c[0] + RA * math.cos(a), c[1] + 1.5 + (ry + 1) * math.sin(a)) for a in np.linspace(-0.1 * PI, 0.5 * PI, 14)], 2, P.scale)
        comb(cv, [(blades[0], blades[0])], 0, P.blue)
        self.nose(cv, nose)
        self.ingot(cv, (101, 30.5), 0.0, False)
        casting(cv, ribbon([(91, 30), (96, 24)] if down else [(90, 30.5), (93, 19.5)], 3), P.blue, crown=0, side=0, pits=0, shade=1, edge=0)
        self.ingot(cv, (69, 22.5) if down else (68, 16.5), 0.0, True)
        return finish(chill(cv))

    def clips(self):
        F = lambda **kw: self.draw(RPose(**kw))  # noqa: E731
        idle = [dict(), dict(ride=(-1, -1), run=-1, turn=-0.0625, glow=0.25, up=0.1, lift=1),
                dict(ride=(-2, -2), run=-2, turn=-0.125, glow=0.5, up=0.16, lift=1), dict(turn=-0.03, glow=0.25, up=0.05, squash=1)]
        walk = [dict(run=i, turn=i / 24, hop=((0, 1, 0, 1, 0, 0)[i], (0, 0, 0, 1, 0, 1)[i]), up=0.1 * (i % 2), glow=(0, 0, 0.25, 0.25, 0, 0)[i],
                     lift=(0, 0, 1, 0, 0, 1)[i]) for i in range(6)]
        tele = [dict(ride=((-3, -3), (-4, -5), (-5, -6), (-5, -6), (-5, -6))[i], run=(-3, -5, -8, -9, -10)[i], turn=(-0.06, -0.12, -0.18, -0.2, -0.22)[i],
                     ram=(0, -2, -2, -2, -2)[i], up=(0.5, 0.75, 1, 1, 1)[i], glow=(0.25, 0.5, 0.5, 0.75, 1)[i], heat=windup(i, 5),
                     sag=(0, 0.6, 1.4, 1.4, 1.4)[i], back=int(i > 1), lean=2 * int(i > 1), dx=(0, 0, -1, -1, -1)[i], shake=(0, 0, 0, -1, 0)[i]) for i in range(5)]
        blow = [dict(dx=1, ride=(9, 8), run=3, turn=0.1, up=1, glow=1, heat=1), dict(ride=(9, 8), hop=(1, 0), run=5, turn=0.15, ram=45, up=0.8, glow=0.75, heat=1, hit=0, speed=True),
                dict(ride=(7, 6), hop=(0, 1), run=6, turn=0.17, ram=44, up=0.5, glow=0.5, heat=0.7, hit=1), dict(ride=(3, 3), run=4, turn=0.1, ram=22, up=0.2, glow=0.25, heat=0.3)]
        heap = self.fallen(True)
        return [
            clip("idle", [F(**kw) for kw in idle], fps=8),
            clip("walk", [F(**kw) for kw in walk], fps=12, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(**kw) for kw in tele], durations=[0.14] * 5),
            clip("attack", [F(**kw) for kw in blow], durations=[0.05] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), F(dx=1, up=0.5, glow=-0.5, ride=(1, -1), chips=((45.5, 13.5), (42.5, 20.5), (46.5, 26.5)))], fps=12, loop=False),
            clip("death", [flash(F()), F(crack=True), F(cold=True, glow=-1.0), self.broken(), self.fallen(False), heap,
                           vapour(heap, (61, 17), 0.6, P.steam, h=11.0)], fps=8, loop=False),
        ]


emit(Roulebande, __name__)
