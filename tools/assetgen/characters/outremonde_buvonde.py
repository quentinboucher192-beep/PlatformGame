"""Outremonde, les Lacs du dessous: the Buvonde (60x44, box 24x24), three uneven bowls of tuf threaded on a leaning shaft: it drinks what ripples, and when it is full it gives it back."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]
WATER = P.solid(P.water)


class BPose(Pose):
    DEFAULTS = dict(dx=0, rise=0.0, fat=0, level=(1.0, 1.0, 1.0), wave=0.0, tip=0.0, over=0, glow=0.0, up=0.0, sway=0.0, dip=0.0, drop=None, run=1, spill=None, crack=False, dead=False)


class Buvonde:
    ID = "buvonde"
    REGION = "lacs"
    W, H = 60, 44
    BOX = (16, 20, 40, 44)
    FOOT = [(7, 43), (11, 40), (20, 38), (32, 37), (35, 41), (36, 43)]                                     # welded to the ground on one side only
    LEFT, RIGHT = [(39, 21), (30, 24), (20, 29), (9, 32)], [(39, 32), (31, 34), (20, 37), (9, 38)]         # the two flanks of the shaft, x at y: it leans forward
    BOWLS = [([(13, 28), (43, 28), (47, 29), (45, 32), (37, 34), (23, 34), (14, 32), (10, 29)], (10, 47, 29), 28, 1, -0.045, -0.12),   # outline, brim (a, b, y), where the shaft holds it, seed, how it leans, how far it pours:
             ([(28, 17), (50, 17), (53, 18), (50, 21), (43, 22), (33, 22), (27, 20), (25, 18)], (25, 53, 18), 33, 3, 0.07, 0.13),      # the low one overhangs behind, the middle one in front,
             ([(30, 7), (40, 7), (43, 8), (41, 11), (38, 12), (31, 12), (27, 10), (26, 8)], (26, 43, 8), 35, 5, -0.08, -0.17)]         # and the high one pours behind
    MIDS = [([(28, 17), (39, 17), (37, 19), (39, 22), (33, 22), (27, 20), (25, 18)], (27, 37, 18)), ([(39, 17), (50, 17), (53, 18), (50, 21), (43, 22), (39, 22), (37, 19)], (40, 51, 18))]   # the middle one, broken
    LOWS = [([(13, 28), (29, 28), (26, 31), (28, 34), (23, 34), (14, 32), (10, 29)], (12, 27, 29)), ([(29, 28), (43, 28), (47, 29), (45, 32), (37, 34), (28, 34), (26, 31)], (30, 45, 29))]    # the low one
    HALVES = [[(20, 40), (23, 31), (24, 25), (27, 26), (30, 25), (30, 34), (30, 40)], [(29, 40), (30, 34), (31, 26), (34, 27), (37, 25), (36, 31), (35, 40)]]       # the shaft, split
    STUMP = [(20, 40), (23, 32), (26, 28), (30, 31), (34, 33), (34, 40)]                                   # what it leaves
    CREST = [([(21, 29), (13, 28), (7, 30)], [(16, 30), (15, 27), (10, 19), (11, 11)]),                    # its gills, rooted in the rear lip of the low bowl, and on its flank
             ([(22, 31), (17, 30), (13, 31)], [(20, 30), (18, 27), (16, 18), (18, 13)])]
    HEART = 26, 26

    def lean(self, k, tip):
        return self.BOWLS[k][4] + tip * self.BOWLS[k][5]

    def at(self, k, pts, tip=0.0, dy=0):     # what a bowl carries goes with it
        _, (_, _, y), x, *_ = self.BOWLS[k]
        return turned(pts, (x, y), self.lean(k, tip), dy=dy)

    def stem(self, cv, y0, y1, fat=0, shade=True):   # the shaft from `y0` down to `y1`, a bowl's shade on its top
        ys = [y0] + [y for y in (20, 30) if y0 < y < y1] + [y1]
        a, b = ([float(np.interp(y, *zip(*sorted(side)))) for y in ys] for side in (self.LEFT, self.RIGHT))
        a, b = [x - fat for x in a], [x + fat for x in b]
        mask = tuf(cv, list(zip(a, ys)) + list(zip(b, ys))[::-1], P.tuf, seed=4, glint=0, pits=0, lit=0, bite=0.7,
                   light=[(x - 2, y) for x, y in zip(b, ys)] + list(zip(b, ys))[::-1])
        for i, tone in ((0, 4), (1, 3), (2, 3)) if shade else ():
            thread(cv, [(a[0] - 1, y0 + i), (b[0] + (1 if i < 2 else -3), y0 + i)], P.tuf, tone, clip=mask)

    def bowl(self, cv, k, level=0.0, wave=0.0, tip=0.0, dy=0, stem=None):   # its far lip, its dark inside, the shaft that comes out of it, the water, its near lip
        pts, (a, b, y), _, seed, *_ = self.BOWLS[k]
        ang = self.lean(k, tip)
        if k:                                                                                              # what dripped from it turned to stone
            x = (0, 43, 30)[k]
            tuf(cv, self.at(k, [(x, y + 2), (x + 2, y + 2), (x + 1, y + 5), (x, y + 6)], tip, dy), P.tuf, bite=0, glint=0, pits=0, soft=0)
        mask = tuf(cv, self.at(k, pts, tip, dy), P.tuf, seed=seed, glint=0, pits=0, under=0.36)
        row = lambda u, v, y_, m, tone, clip=mask: thread(cv, self.at(k, [(u, y_), (v, y_)], tip, dy), m, tone, clip=clip)  # noqa: E731
        row(a + 3, b - 3, y - 1, P.tuf, 3)
        row(a + 1, b - 1, y, P.tuf, 4)
        if stem:
            self.stem(cv, *stem)
        if level > 0:
            dry = min(0.75, max(0.0, abs(ang) - 0.03) * 3.0 + max(0.0, 1 - level))                         # it gathers at the low end
            u, v = a + 1 + (dry * (b - a) if ang > 0 else 0), b - 1 - (dry * (b - a) if ang < 0 else 0)
            row(u, v, y, P.water, 1 if level < 3 else 2)
            h = int(level - 0.5)
            if h:                                                                                          # it stands above its brim, its skin round
                in_ = 0.22 * (v - u) if level < 2 else 1
                u, v = u + in_, v - in_
                cv.part(line=False)
                cv.tpoly(self.at(k, [(u, y)] + [(u + (v + 1 - u) * (0.5 - 0.5 * math.cos(PI * j / 12)), y - (h + 0.1) * math.sin(PI * j / 12) ** 0.6) for j in range(1, 12)] + [(v + 1, y)], tip, dy), WATER, flat=T[1])
                u, v = u + 1.5 + 1.5 * h, v - 1.5 - 1.5 * h
            for off, n in ((0.1, 3), (0.62, 1)):                                                           # its gleam, in two pieces, that the ripple carries
                s = u + ((off + wave + 0.17 * k) % 1.0) * max(0.0, v - u - n)
                row(s, s + n, y - h, P.water, 0, None)
        for u, v, tone in ((0.02, 0.24, 1), (0.31, 0.66, 1), (0.74, 0.98, 1), (0.36, 0.52, 0), (0.8, 0.86, 0)):    # its near lip, in the light, broken
            row(round(a + (b - a) * u), round(a + (b - a) * v), y + 1, P.tuf, tone)
        return self.at(k, [(a, y), (b, y)], tip, dy)

    def crest(self, cv, up=0.0, sway=0.0, dip=0.0, at=lambda pts: pts):
        for i, (lie, stand) in enumerate(self.CREST):  # the short one has no teeth when it lies under the long one: a clear pixel shut between them would be an eye
            if not i:
                lie = lie[:-1] + [(lie[-1][0], lie[-1][1] + dip)]
            gills(cv, [(at(lie), at(stand))], up, P.gill, w=(2 - i,), tones=(1 + i,), sway=0 if i and up < 0.3 else sway, out=1 if up < 0.3 else None, teeth=0 if i and up < 0.4 else 3.0)

    def heart(self, cv, pulse=0.0, crack=False):   # the kit's two pockets, the small one drawn further out: a bean, not a disc
        x, y = self.HEART
        low = y + 6
        wide, hot, r = pulse >= 0.5, pulse >= 0.7, 7
        if pulse == 0.25:
            y, r, pulse = y - 1, (7, 7), 0
        g = 2 + wide
        tone = 1 if 0.7 <= pulse < 1 else 0 if pulse >= 1 else 4 if pulse == -1 else 2
        cv.part(line=False)
        cv.tdisc((x + 8 - (not hot), low + (not hot)), g + hot, P.rim if hot else P.coral, flat=T[4 if pulse == -1 else 0 if hot else 3])
        pouches(cv, (x, y), r, P.coral, pulse=pulse, crack=crack)
        cv.part(line=False)
        cv.tdisc((x + 8, low), g, P.coral, flat=T[tone])
        if tone == 2 and pulse > -0.25 and not crack:
            cv.tcapsule((x + 4, low - 2.5), (x + 6.6, low - 0.7), 2, 1.2, P.coral, flat=T[1], decal=True)                                    # its clear middle leans towards it

    def draw(self, p):   # rise: the shaft stretches, its upper bowls with it; fat: it swells; level: the water, low to high; tip: the bowls tilt, each to its open side; over: what runs over the brims
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        lift = (0, round(0.5 * p.rise), round(p.rise))
        tuf(cv, self.FOOT, P.tuf, seed=2, pits=0)
        self.stem(cv, 34, 39, p.fat)
        pores(cv, [(24, 36), (29, 37)], P.tuf)
        ends = [self.bowl(cv, 0, p.level[0], p.wave, p.tip, 0, (22 - lift[1], 29, p.fat)),
                self.bowl(cv, 1, p.level[1], p.wave, p.tip, -lift[1], (12 - lift[2], 18 - lift[1], p.fat)),
                self.bowl(cv, 2, p.level[2], p.wave, p.tip, -lift[2])]
        pores(cv, [(29, 25 - lift[1]), (33, 24 - lift[1])], P.tuf)
        pores(cv, [(34, 15 - lift[2])], P.tuf)
        if p.run:                                                                                          # the middle bowl always gives a little to the low one
            thread(cv, [(50, 21 - lift[1]), (46, 28)], P.water, 1, w=p.run, decal=False)
        if p.drop:
            thread(cv, [(16, p.drop[0]), (16, p.drop[1])], P.water, 0, decal=False)
        if p.over:
            for (x, y), n in ((ends[1][1], 2 + 2 * p.over), (ends[2][0], 1 + 2 * p.over)):
                thread(cv, [(x, y), (x, y + n)], P.water, 0, decal=False)
        at = lambda pts: self.at(0, pts, p.tip)  # noqa: E731
        thread(cv, at([(27, 31), (22, 32), (18, 31)]), P.vein)
        self.crest(cv, p.up, p.sway, p.dip, at)
        self.heart(cv, p.glow, p.crack)
        if p.spill is not None:
            self.spill(cv, p.spill, ends)
        return finish(drain(cv) if p.dead else cv)

    def spill(self, cv, i, ends):  # the blow: a sheet of water down each flank, its two crowns, what falls back
        if i < 2:
            (x, y), _ = ends[2]
            thread(cv, [(x, y), (x - 1, y + 2), (x - 1, 16)], P.water, 0, decal=False)                     # the high bowl gives to the middle one
        for (x, y), out in ((ends[0][0], -1), (ends[1][1], 1)) if i < 2 else ():
            x, y, low = round(x), round(y), 43 if i else 37
            for k, (tone, top, end) in enumerate(((1, 0, -2), (0, -1, 0), (0, 0, -4))):                    # three threads of uneven lengths, the inner one in the shade
                thread(cv, [(x + out * (k - 1), y + top), (x + out * (k - 1), low + (0 if i else end))], P.water, tone, decal=False)
            if not i:                                                                                      # it goes to drops before it lands
                for a, b in ((0, 40), (1, 36), (1, 42), (-1, 38)):
                    thread(cv, [(x + out * a, b)], P.water, 0, decal=False)
        for x in (10, 50) if i in (1, 2) else ():                                                          # a crown of thin tongues that open outwards, a drop let go at the end of each
            for y, w in ((43, 6), (42, 4)) if i == 1 else ((43, 7),):
                thread(cv, [(x - w, y), (x + w, y)], P.water, 1, decal=False)
            for k, (foot, dx, up) in enumerate(((-3, -7, 4), (3, 7, 5), (0, 1, 6), (-1, -5, 9), (1, 5, 8))):
                up, s = up if i == 1 else 0.6 * up, 1 if dx > 0 else -1
                fly = lambda t: (x + foot + (dx - foot) * t, 43 - up * (1 - (1 - 1.5 * t) ** 2))  # noqa: E731, B023
                line = [fly(j / 8 * (1 if k > 2 else 0.75)) for j in range(9)]
                if i == 1 or k > 2:                                                                        # then only the two highest are left, that fall back
                    thread(cv, line, P.water, 1 if k == 2 else 0, decal=False)
                if i == 1:
                    thread(cv, [(a - s, b) for a, b in line[:4]], P.water, 1, decal=False)                 # thicker at its foot
                    if k > 2:                                                                              # the two highest, lit along their outer side
                        for (a, b), (c, d) in ((line[j], line[j + 1]) for j in range(5)):
                            n = math.hypot(c - a, d - b)
                            thread(cv, [(q + s * abs(d - b) / n, t - abs(c - a) / n) for q, t in ((a, b), (c, d))], P.flare, 1, decal=False)
                    thread(cv, [fly(1.25)], P.water, 0, decal=False)
                else:                                                                                      # its drops, still in the air
                    thread(cv, [(x + dx, (39, 36, 34, 33, 31)[k])], P.water, 0, decal=False)

    def ruin(self, k):       # the water has gone: whole pieces come down, 0 the high bowl slides, 1 the middle one breaks, 2 the shaft splits to its foot, 3 the foot alone stands
        out = []

        def lay(piece, *a, **kw):                                                                          # each on its own canvas: its outline whole on what lies behind
            cv = TCanvas(self.W, self.H)
            piece(cv, *a, **kw)
            out.append(finish(drain(cv)))

        def shard(cv, piece, seed, dx, dy, ang):                                                           # a piece of a bowl, its dark inside along its brim
            pts, (a, b, y), *_ = piece
            by = lambda q: turned(q, ((a + b) / 2, y), ang, dx, dy)  # noqa: E731
            mask = tuf(cv, by(pts), P.tuf, seed=seed, glint=0, pits=0, under=0.36)
            thread(cv, by([(a, y + 1), (b, y + 1)]), P.tuf, 1, clip=mask)
            thread(cv, by([(a, y), (b, y)]), P.tuf, 4, clip=mask)

        def upright(cv):                                                                                   # what still stands, the heart out, the shaft that cracks
            tuf(cv, self.FOOT, P.tuf, seed=2, pits=0)
            self.stem(cv, 34, 39)
            self.bowl(cv, 0, stem=(22 if k == 0 else 15, 29, 0, k == 0))
            if k == 0:
                self.bowl(cv, 1, stem=(9, 18, 0, False))
            at = lambda pts: self.at(0, pts)  # noqa: E731
            thread(cv, at([(27, 31), (22, 32), (18, 31)]), P.vein)
            self.crest(cv, at=at)
            self.heart(cv, -1)
        if k < 2:
            lay(upright)
        elif k == 2:
            lay(shard, self.LOWS[1], 1, 3, 9, 0.35)
            lay(shard, self.BOWLS[2], 5, -16, 24, -0.5)
            lay(shard, self.LOWS[0], 1, 0, 6, -0.25)
            lay(self.crest, at=lambda pts: turned(pts, (19.5, 29), -0.25, 0, 6))                           # its gills lie whole on the piece that carried them
            for half, ang in zip(self.HALVES, (-0.17, 0.17)):
                lay(tuf, turned(half, (30, 38), ang), P.tuf, seed=4, glint=0, pits=0, soft=0)
            lay(tuf, self.FOOT, P.tuf, seed=2, pits=0)
        else:
            lay(tidemark, (30, 44), 54, P.bare(P.tuf))
            lay(tuf, self.STUMP, P.tuf, seed=4, glint=0, pits=0)
            lay(tuf, [(14, 43), (17, 40), (21, 38), (32, 37), (36, 41), (37, 43)], P.tuf, seed=2, pits=0)
        for piece in ((), ((self.MIDS[0], 3, -4, 4, -0.2), (self.MIDS[1], 3, 3, 9, 0.7)), ((self.MIDS[1], 3, 1, 22, 0.1),), ((self.MIDS[1], 3, -6, 19, 0.45), (self.MIDS[0], 3, 0, 21, 0.1)))[k]:
            lay(shard, *piece)
        if k != 2:
            lay(shard, self.BOWLS[2], 5, *{0: (-9, 5, -0.35), 1: (-17, 13, -0.8), 3: (-14, 29, -0.3)}[k])
        if k == 3:
            for x, y in ((9, 43), (49, 42)):
                lay(pearl, (x, y), 1, P.bare(P.nacre))
        return over(*out)

    def clips(self):
        F = lambda **kw: self.draw(BPose(**kw))  # noqa: E731
        full = dict(level=(0, 3, 3), up=1, rise=2, run=0, tip=-0.5, wave=0.3)
        dead = dict(dead=True, glow=-1, level=(0, 0, 0))
        idle = ((1, 1, 1, 0, 0, 0, (34, 36), 1), (1, 1, 1.5, 0.5, 0, 0, (34, 36), 1), (1, 1.5, 1, 0.25, 0, 1, (38, 39), 1),
                (1.5, 1, 1, 0, -1, 1, None, 1), (1, 1, 1, 0, -1, 0, (34, 34), 2), (1, 1, 1, 0.25, 0, -1, (34, 35), 1))
        return [
            clip("idle", [F(level=(a, b, c), wave=i / 6, glow=g, rise=r, dip=s, drop=d, run=w) for i, (a, b, c, g, r, s, d, w) in enumerate(idle)], fps=6),
            clip("telegraph", [F(level=(0, 1, 1), up=0.5, run=0, tip=-0.2, wave=0.1), F(level=(0, 2, 1), up=0.75, rise=1, glow=0.5, run=0, tip=-0.4, wave=0.2), F(glow=0.5, over=1, **full), F(glow=0.75, fat=1, over=2, **full),
                               F(glow=1, fat=1, dx=1, over=2, **full)], durations=[0.15] * 5),
            clip("attack", [F(level=(1, 1, 1), tip=1, up=1, glow=1, spill=0, run=0), F(level=(1, 1, 1), tip=1, up=0.9, glow=0.5, spill=1, run=0), F(level=(0.4, 0.4, 0.4), tip=-0.4, up=0.7, spill=2, run=0), F(level=(0, 0, 0), up=0.5, run=0)],
                 durations=[0.05, 0.05, 0.1, 0.1], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5), (44, 25), 0.5, P.water)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True, run=0), (30, 34), 0.4, P.water, run=5), weep(F(run=2, drop=(33, 39), **dead), (25, 11), 0.5, P.water, run=5)] + [self.ruin(k) for k in range(4)],
                 durations=[0.12] * 7),
        ]


emit(Buvonde, __name__)
