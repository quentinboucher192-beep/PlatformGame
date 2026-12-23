"""Outremonde, les Lacs du dessous: the Affleurine (76x36, box 26x18), a small full wave of blind flesh lying on the ground, its torn hem hanging in front.

The whole beast goes through one map, `at`: it settles, its summit draws back, a hump runs along it, its hem reaches out or rises, and all it carries follows."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]


class APose(Pose):
    DEFAULTS = dict(dx=0, flat=0.0, rise=0.0, back=0.0, tail=0.0, hem=0.0, lift=0.0, tuck=0.0, hump=0.0, at=0.0, front=None, glow=0.0, up=0.0, sway=0.0,
                    foot=0, shine=0, crack=False, dead=False, trail=False, wet=False)


def limp(pts, n=4):
    """A soft line through the points of a drawing, `n` steps between two of them: no facet in slack flesh, and a hump has somewhere to pass."""
    out = []
    for p, a, b, q in zip(pts[:1] + pts, pts, pts[1:], pts[2:] + pts[-1:]):
        for t in (k / n for k in range(n)):
            h = ((-t + 2 * t * t - t ** 3) / 2, (2 - 5 * t * t + 3 * t ** 3) / 2, (t + 4 * t * t - 3 * t ** 3) / 2, (t ** 3 - t * t) / 2)
            out.append(tuple(sum(w * c[i] for w, c in zip(h, (p, a, b, q))) for i in (0, 1)))
    return out + [pts[-1]]


class Affleurine:
    ID = "affleurine"
    REGION = "lacs"
    W, H = 76, 36
    BOX = (18, 18, 44, 36)
    BACK = [(5, 35), (13, 31), (22, 24), (31, 18), (40, 15), (48, 16)]                       # the long slope, up to the summit
    HEM = [(54, 21), (55, 30), (52, 25), (50, 33), (47, 26), (46, 29), (45, 31), (44, 35)]   # the hem: a tip, a gap, a tip, a gap, the foot
    COIL = [(57, 22), (59, 32), (55, 26), (53, 35), (50, 27), (48, 32), (45, 28), (43, 35)]  # the same, about to break: thrown forward over its foot, three uneven rags hanging
    CREST = [([(26, 21), (18, 27), (12, 32)], [(26, 20), (21, 13), (23, 5)]),                # its two gills, lying on the back slope, then erect
             ([(22, 27), (18, 31), (14, 33)], [(22, 24), (15, 18), (15, 10)])]
    HEART = 32, 21                                                                           # the top left pixel of its big pocket
    SHINE = (27, 36), (40, 41), (44, 45)                                                     # the light from above on its back, from x to x
    RUN = [[(51, 20), (58, 23), (63, 28), (64, 34), (60, 29), (58, 35), (54, 30), (50, 35)],            # the hem that runs along the ground, one front per frame of the attack:
           [(51, 21), (60, 24), (68, 28), (73, 34), (68, 32), (65, 29), (62, 33), (60, 29), (52, 35), (52, 31), (47, 35)],  # its rags under it, never before it (it would be a jaw)
           [(51, 20), (57, 23), (61, 28), (62, 34), (57, 28), (55, 34), (51, 28), (48, 35)]]

    def at(self, p, x, y):
        h = max(0.0, (35 - y) / 20.0)
        bend = smooth((x - 20) / 22.0)
        w, v = max(0.0, (x - 45) / 9.0), max(0.0, (18 - x) / 13.0)
        y += h * (p.flat - p.rise * bend) - p.hump * (math.exp(-((x - p.at) / 5.0) ** 2) - 0.35 * math.exp(-((x - p.at + 9) / 4.0) ** 2)) * min(1.0, 3 * h)
        return x - p.back * h * bend - p.tail * v + p.hem * w, min(35.0, y - p.lift * w)

    def shape(self, p):
        if p.front is not None:
            return [(x, min(35.0, y)) for x, y in limp([self.at(p, *q) for q in self.BACK] + self.RUN[p.front])]
        hem = [lerp2(a, b, p.tuck) for a, b in zip(self.HEM, self.COIL)]
        return [self.at(p, *q) for q in limp(self.BACK + hem[:-3] + [(x + p.foot, y) for x, y in hem[-3:]])]

    def heart(self, cv, x, y, glow, crack):
        """The kit's bean; swollen, the kit's small pocket melts into the big one and leaves a disc, an eye: here it stands clear of it, a notch on each side."""
        if glow < 0.5:
            return pouches(cv, (x, y), 7, P.coral, pulse=glow, crack=crack)
        big, small = oval(x - 1, y - 1, x + 6, y + 5), oval(x + 4, y + 4, x + 8, y + 8)
        cv.part(line=False)

        def lay(e, m, tone, g=0.0, dx=0, dy=0):
            cv.tellipse((e[0][0] + dx, e[0][1] + dy), e[1] + g, e[2] + g, m, flat=T[tone])
        neck = tuple((b + 2 * s) / 3 for b, s in zip(big[0], small[0])), 1.9, 1.9
        for e in (big, small, neck):
            lay(e, P.rim, 0, 1.0) if glow >= 0.75 else lay(e, P.coral, 3, 0.0, -1, 1)
        for e in (big, small, neck):
            lay(e, P.coral, 0 if glow >= 1 else 1 if glow >= 0.75 else 2)
        if glow < 0.75:
            lay(oval(x, y, x + 5, y + 4), P.coral, 1)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        moved = lambda x, y: [round(a - b) for a, b in zip(self.at(p, x, y), (x, y))]  # noqa: E731  what is small moves by whole pixels
        skin = flesh(cv, self.shape(p), P.flesh, soft=0.7, glint=0)
        ridge = list(zip(*limp(self.BACK)))
        for a, b in self.SHINE:  # a line of shade under each piece, a pixel longer: it floats on the skin
            for k, tone in ((1, 2), (0, 0)):
                thread(cv, [(u, v + k) for u, v in (self.at(p, x, float(np.interp(x, *ridge))) for x in range(a + p.shine - k, b + p.shine + k + 1))], P.flesh, tone, clip=skin)
        thread(cv, [self.at(p, *q) for q in limp([(15, 33), (23, 30), (31, 29)])], P.flesh, 1, clip=skin)  # a second swell under the first
        gx, gy = moved(24, 22)
        for k, (lie, stand) in enumerate(self.CREST):  # lying, few teeth, on the skin, none on the second until it stands: they would melt into a chequer
            gills(cv, [([self.at(p, *q) for q in lie], [(x + gx, y + gy) for x, y in stand])], p.up, P.gill, w=(2 - k,), tones=(1 + k,), sway=p.sway, teeth=((4.5, 5)[p.up == 1] if p.up else 5.5) if k == 0 or p.up > 0.6 else 0, out=None if p.up else -1)
        hx, hy = moved(35, 24)
        thread(cv, [(32 + hx, 26 + hy), (22 + gx, 26 + gy)], P.vein)
        self.heart(cv, self.HEART[0] + hx, self.HEART[1] + hy, p.glow, p.crack)
        if p.trail:
            thread(cv, [(53, 23), (57, 24)], P.flesh, 0, clip=skin)
            thread(cv, [(60, 26), (67, 30)], P.flesh, 0, w=2, clip=skin)
        ex, ey = moved(45, 23)
        pores(cv, [(x + max(ex, hx), y + ey) for x, y in ((45, 20), (48, 22), (43, 23))], P.flesh)
        if p.wet:
            for q in ((63, 23), (65, 29), (67, 27), (70, 32)):
                thread(cv, [q], P.water, 0, decal=False)
        return finish(drain(cv) if p.dead else cv)

    SKIN = [[(5, 35), (13, 32), (22, 28), (31, 24), (40, 23), (47, 25), (50, 29), (48, 35)],      # the skin that empties, the heart gone out in it
            [(5, 35), (12, 32), (22, 30), (31, 28), (39, 28), (45, 31), (50, 34), (51, 35)],
            [(8, 35), (14, 34), (22, 33), (30, 32), (38, 32), (44, 34), (48, 35)],
            [(12, 35), (18, 34), (30, 34), (40, 34), (46, 35)]]
    DROP = [[(50, 27), (52, 28), (53, 32), (52, 34), (51, 32)], [(56, 27), (57, 29), (58, 33), (56, 35), (55, 32)]]  # two rags as they come off: one by a thread, the other in the air
    RAGS = (45, 6), (53, 4), (59, 9)                                                              # then the three flat on the ground: from x, how long

    def ebbs(self, i):
        cv = TCanvas(self.W, self.H)
        if i == 3:
            tidemark(cv, (38, 36), 62, P.bare(P.tuf), h=4)
        for ends in ([(13, 32), (10, 32), (7, 34), (9, 35)], [(62, 32), (65, 32), (68, 34), (66, 35)]) if i == 2 else ():  # the ring, its two ends first
            thread(cv, limp(ends), P.bare(P.tuf), 2, decal=False)
        flesh(cv, [(x, min(35.0, y)) for x, y in limp(self.SKIN[i])], P.flesh, soft=0.7)
        if i < 2:
            pouches(cv, (33, (25, 29)[i]), (7, (5, 3)[i]), P.coral, pulse=-1)
        for rag in self.DROP if i == 0 else ():
            flesh(cv, rag, P.flesh, soft=2)
        for x, n in self.RAGS if i else ():  # a wet tongue, its end frayed
            flesh(cv, limp([(x, 35), (x + 1, 34.4), (x + 0.5 * n, 34.4), (x + 0.5 * n + 1, 35), (x + n - 2, 34.5), (x + n - 1, 35)]), P.flesh, soft=0, under=0)
        for x in ((), (), (20,), (12, 34))[i]:
            pearl(cv, (x, 34), 1, P.nacre)
        return finish(drain(cv))

    def clips(self):
        F = lambda **kw: self.draw(APose(**kw))  # noqa: E731
        heart = (35, 27)
        return [
            clip("idle", [F(rise=(0, 1, -0.8, 0)[i], hem=(0, 0, -0.5, 1)[i], glow=(0, 0.5, 0, 0)[i], sway=(0, -1, 0.5, 1)[i], shine=(0, 0, 2, 1)[i]) for i in range(4)], fps=6),
            clip("walk", [F(tail=(2, 2, 1, -1, -1, 0)[i], hump=(0, 4.5, 3.5, 0, 0, 0)[i], at=(0, 18, 29, 0, 0, 0)[i], rise=(0, 0, 0, 2, 1, -1)[i], hem=(0, 0, 0, 1, 2, 1)[i], foot=(0, 0, -1, 0, 2, 1)[i],
                            sway=sway(i, 6)) for i in range(6)], fps=12),
            clip("telegraph", [F(flat=(2, 1, 0, 0, 0)[i], back=(1, 4, 5, 5, 5)[i], tuck=(0, 0.5, 1, 1, 1)[i], lift=(0, 0, 1, 3, 3)[i], up=(0.5, 0.75, 1, 1, 1)[i],
                                 glow=(0, 0.5, 0.5, 0.75, 1)[i], dx=(0, 0, 0, 0, 1)[i]) for i in range(5)], durations=[0.12] * 5),
            clip("attack", [F(front=(0, 1, 2, None)[i], flat=(4, 5, 3, 1)[i], up=(0.8, 0.7, 0.6, 0.5)[i], glow=(1, 1, 0.5, 0)[i], trail=i == 1, wet=i == 2) for i in range(4)],
                 durations=[0.05] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5), (61, 18), 0.5, P.water)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True), heart, 0.4, P.water, run=5), F(dead=True, glow=-1, flat=5)] + [self.ebbs(i) for i in range(4)],
                 durations=[0.1] * 7, loop=False),
        ]


emit(Affleurine, __name__)
