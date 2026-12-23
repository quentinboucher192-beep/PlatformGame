"""Outremonde, les Lacs du dessous: the Bercelame (52x52, box 24x14), a cradle of slack flesh that flies: ONE long horn, raised, in front, a torn fan behind, three stiff threads of
unequal lengths under it, a pearl at each. It beats time for the lakes. Its marks (P, T, E, px) are those of its style sheet."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]


class BPose(Pose):
    # y: the whole beast (whole pixels, > 0 lower); tilt: it rocks round its heart (> 0: forward); bend: its horn leans towards the middle, in pixels; fan: its fan opens (pixels at its edge);
    # pearls: how far each pearl lags (pixels, > 0: forward); pull: how much each thread is drawn up; milk: the drop under the cradle; deep: the cradle swells downwards;
    # fallen: per thread, None or (the middle of its pearl, what is left of the thread, 0..1): it broke; limp: both ends of the cradle come down, in pixels (19: it has turned over); thin: what is left of its thickness;
    # heart: the corner and the size of its big pocket; crease: how deep the folds of the emptied skin are, in pixels; clack: where two pearls knock
    DEFAULTS = dict(dx=0, y=0, tilt=0.0, bend=0.0, fan=0.0, pearls=(0, 0, 0), pull=(0, 0, 0), milk=None, deep=0.0, fallen=(None, None, None), limp=0.0, thin=1.0,
                    heart=(24, 24, 7), glow=0.0, up=0.0, sway=0.0, crack=False, dead=False, crease=0.0, clack=None)


class Bercelame:
    ID = "bercelame"
    REGION = "lacs"
    W, H = 52, 52
    BOX = (15, 16, 39, 30)
    HUB = 27, 26                                                                                                    # what it rocks round: its heart, which never tilts
    BODY = [(14, 27), (19, 21), (27, 22), (34, 20), (40, 16), (44, 9), (45, 14), (44, 20), (41, 26), (34, 32), (27, 34), (19, 32)]
    FAN = [(17, 29), (9, 27), (5, 23), (12, 23), (9, 20), (6, 16), (14, 20), (12, 16), (12, 12), (17, 18), (21, 22)]
    RIBS = [[(15, 26), (8, 25)], [(15, 22), (9, 18)], [(16, 19), (13, 15)]]
    ROOT = 18, 24                                                                                                   # what the fan opens round
    THREADS = [((18, 31), (17, 38), (17, 39.5), (2, 2.5)), ((27, 34), (27, 44), (27, 45.5), (2, 2.5)), ((36, 31), (37, 36), (38, 38), (2, 2))]  # its foot, its end, its pearl (centre, radii)
    CREST = [([(15, 29), (10, 30), (6, 32)], [(17, 24), (13, 16), (8, 9)], [(18, 21), (16, 13), (18, 6)]),          # each gill lying, half way (it swings over the fan, never across it), erect
             ([(16, 31), (13, 34), (10, 37)], [(20, 23), (18, 15), (15, 9)], [(20, 21), (22, 13), (21, 8)])]
    GLEAMS = [(22, 7), (32, 4), (39, 2)]                                                                            # the light from above, broken: where each piece starts along its back, how long it is
    FOLDS = [[(36, 21), (37, 23)], [(18, 27), (19, 29), (21, 30)]]                                        # two folds of its skin: at the root of the horn, under the fan
    VEIN = [(26, 27), (18, 25)]
    PORES = [(36, 27), (39, 25), (40, 22)]

    def at(self, pts, p):    # a line of the sheet on the beast as it rocks; its horn, and all it carries, leans
        pts = [(x - p.bend * (max(0, x - 32) / 12) ** 1.4 * (y < 30), y + p.deep * max(0, 1 - ((x - 27) / 12) ** 2) * (y > 28)) for x, y in pts]
        ends = min(0.65, p.limp / 25)                                                                               # emptied, it tapers to both ends
        pts = [(x, 27 + (y - 27) * p.thin * (1 - ends * min(1, abs(x - 27) / 17) ** 2) + p.limp * (min(1, abs(x - 27) / 17) ** 2) * (0.6 if x < 27 else 1)) for x, y in pts]
        pts = [(x, y + p.crease * (0.5 * math.sin(0.55 * x + 0.6) + math.exp(-((x - 32) / 2.6) ** 2) + 0.45 * math.sin(1.1 * x) * (y > 27))) for x, y in pts]
        return turned(pts, self.HUB, p.tilt, 0, p.y)

    def ball(self, cv, c, r, m, k=1.0):  # a drop, a pearl: round, lit from above behind, a crescent of shade below in front -> its mask
        (rx, ry), (x, y) = r, c
        cv.part()
        mask = cv.tellipse(c, rx, ry, m, flat=T[3])
        for tone, d in ((2, 0.75 * k), (1, 1.9 * k)):
            cv.tellipse((x - 0.8 * d, y - d), rx, ry, m, flat=T[tone], decal=True, clip=mask)
        cv.tcapsule((x - 0.55 * rx, y - 0.3 * ry), (x - 0.25 * rx, y - 0.6 * ry), 0.5, 0.5, m, flat=T[0], decal=True, clip=mask)
        return mask

    def gills(self, cv, p):
        k, a = min(1, 2 * p.up), max(0, 2 * p.up - 1)
        for lines, w, teeth, tone in zip(self.CREST, (2, 1), (5.0, 9.0 if cv.R == 1 else 4.0), (1, 2)):  # x1: a thin stem with two teeth would sparkle
            pts = self.at([lerp2(lerp2(u, v, k), e, a) for u, v, e in zip(*lines)], p)
            gills(cv, [(pts, pts)], p.up, P.gill, w=(w,), tones=(tone if p.up < 0.3 or p.up >= 0.75 else 1,), sway=p.sway, teeth=teeth if p.up < 0.75 else 3.0)

    def spread(self, pts, p):  # the fan: each ray turns away from the middle one
        out = []
        for x, y in pts:
            a, r = math.atan2(y - self.ROOT[1], self.ROOT[0] - x), math.hypot(x - self.ROOT[0], y - self.ROOT[1])
            a += p.fan / 13 * max(-1, min(1, (a + 0.25) / 0.6)) * min(1, r / 8)
            out.append((self.ROOT[0] - r * math.cos(a), self.ROOT[1] + r * math.sin(a)) if x < 17 else (x, y))
        return self.at(out, p)

    def threads(self, cv, p):
        for (a, b, c, r), lag, pull, fell in zip(self.THREADS, p.pearls, p.pull, p.fallen):
            (x, y), = self.at([a], p)
            x, y, n = round(x), round(y), fell[1] if fell else 1
            end = x + b[0] - a[0] + lag, y + b[1] - a[1] - pull
            if n:
                thread(cv, [(x + (end[0] - x) * (k / 4 * n) ** 1.5, y - 1 + (end[1] - y + 1) * k / 4 * n) for k in range(5)], P.flesh, 2, decal=False)
            self.ball(cv, fell[0] if fell else (end[0] + c[0] - b[0], end[1] + c[1] - b[1]), r, P.nacre, 0.6)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        self.threads(cv, p)
        flesh(cv, self.spread(self.FAN, p), P.flesh, shade=1, seed=2, soft=0.5, glint=0)
        for pts in self.RIBS:
            thread(cv, self.spread(pts, p), P.flesh, 2)
        body = self.BODY if not p.crease else [lerp2(a, b, k / 4) for a, b in zip(self.BODY, self.BODY[1:] + self.BODY[:1]) for k in range(4)]
        skin = flesh(cv, self.at(body, p), P.flesh, soft=1.6, lit=0.2, glint=0)
        for a, n in self.GLEAMS:
            (x, _), = self.at([(a, 21)], p)
            on = (cv.px >= round(x) + p.dx) & (cv.px < round(x) + p.dx + n)
            cv.put(skin & (np.cumsum(skin, 0) <= 2 * cv.R) & on, T[2], P.flesh, decal=True)                             # a line of shade under it: it floats on the skin
            cv.put(skin & (np.cumsum(skin, 0) <= cv.R) & on, T[0], P.flesh, decal=True)
        for pts in self.FOLDS:
            thread(cv, self.at(pts, p), P.flesh, 3, clip=skin)
        if p.thin > 0.6:
            self.gills(cv, p)
        thread(cv, self.at(self.VEIN, p), P.vein)
        if p.milk:                                                                                                    # the drop: (its middle, its radius, still held)
            c, r, held = p.milk
            if held:
                thread(cv, [(27, 32 + p.y), (27, round(c[1] - r))], P.flesh, 1, decal=False)
            drop = self.ball(cv, c, (r, r), P.flesh, 0.35 + 0.15 * r)
            if not held:                                                                                              # where it broke off: the shot takes its place
                cv.tcapsule((c[0] - 1.5, c[1] - r + 0.5), (c[0] + 0.5, c[1] - r + 0.5), 0.5, 0.5, P.flare, flat=T[1], decal=True, clip=drop)
        if p.heart:
            pouches(cv, (p.heart[0], p.heart[1] + p.y), p.heart[2] if len(p.heart) < 4 else p.heart[2:], P.coral, pulse=p.glow, crack=p.crack)
        if p.thin > 0.6:                                                                                             # closed once the skin is empty
            (x, y), = self.at(self.PORES[1:2], p)                                                                   # the three move as one: always the same broken line
            pores(cv, [(a + round(x) - self.PORES[1][0], b + round(y) - self.PORES[1][1]) for a, b in self.PORES], P.flesh)
        if p.clack:
            thread(cv, p.clack, P.nacre, 0)
        return finish(drain(cv) if p.dead else cv)

    def clips(self):
        F = lambda **kw: self.draw(BPose(**kw))  # noqa: E731
        d = PI / 180
        dead = dict(dead=True, glow=-1.0)
        return [
            clip("idle", [F(tilt=(0, 4, 0, 0, -4, -1)[i] * d, pearls=((0, 0, 0), (-1, -1, -1), (0, 0, 0), (0, 1, 0), (1, 1, 1), (0, 1, 0))[i], y=(0, 0, -1, 0, 0, 0)[i],
                            glow=(0, 0, 0.5, 0, 0, 0)[i], fan=(0, 1, 2, 1, 0, 0)[i], sway=(0, 1, 1, 0, -1, -1)[i], up=(0, 0.05, 0.1, 0.05, 0, 0)[i]) for i in range(6)], fps=6),
            clip("move", [F(tilt=(6, 4, 0, -6, -3, 1)[i] * d, pearls=((-1, -1, -1), (-2, -2, -2), (-1, -1, -1), (1, 1, 1), (2, 2, 2), (1, 1, 1))[i], y=(1, 0, -2, -1, 0, 1)[i],  # gathered, it pushes, it glides
                            fan=(-3, -1, 4, 3, 1, -2)[i], bend=(0, 0, 2, 3, 1, 0)[i], sway=(0, -1, -1, 0, 1, 1)[i], up=0.08) for i in range(6)], fps=8),
            clip("telegraph", [F(up=(0.5, 0.8, 1, 1)[i], glow=(0, 0.5, 0.75, 1)[i], bend=(1, 3, 3, 3)[i], tilt=(-1, -4, -7, -8)[i] * d, fan=(0, -1, -3, -3)[i], deep=(0, 0, 1, 1)[i],
                                 pull=((0, 0, 0), (1, 0, 1), (2, -1, 2), (2, -1, 2))[i], milk=(None, None, ((27.5, 37.5), 2.5, True), ((27.5, 39.5), 4.5, True))[i], dx=tremble(i, 4, 1)) for i in range(4)],
                 durations=[0.2] * 4, loop=False),
            clip("attack", [F(up=(1, 1, 0.8, 0.5)[i], glow=(1, 0.5, 0.5, 0)[i], tilt=(5, 3, 1, 0)[i] * d, bend=(-1, -1, 0, 0)[i], fan=(3, 3, 2, 0)[i], y=(0, -2, 0, 0)[i],
                              milk=(((31, 43), 4, False), None, None, None)[i], pull=((0, 1, 0), (0, 0, 0), (0, 2, 0), (0, 4, 1))[i], pearls=((-3, -8, 3), (-1, -1, -1), (2, 0, -3), (4, -2, -3))[i], clack=[(20, 39), (20, 40)] if i == 3 else None)
                            for i in range(4)], durations=[0.05] * 4, loop=False, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5), (30, 34), 0.5, P.water)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True), (25, 30), 0.4, P.water, run=6),
                           F(limp=2, fallen=(((17, 43.5), 0.5), None, ((38, 42), 0.4)), **dead),                    # two threads break
                           F(limp=13, thin=0.72, y=2, tilt=6 * d, fan=-2, heart=(24, 25, 7, 5), fallen=(((19, 46.5), 0.3), ((27, 47.5), 0.3), ((39, 46), 0.2)), **dead),
                           F(limp=19, thin=0.5, y=5, fan=-3, heart=(24, 26, 6, 3), fallen=(((19, 47.5), 0), ((26, 46.5), 0), ((33, 48), 0)), **dead),        # over it goes, its horn down
                           F(limp=10, thin=0.34, y=12, fan=-3, heart=None, crease=2.0, fallen=(((19, 47.5), 0), ((26, 46.5), 0), ((33, 48), 0)), **dead)],       # an empty skin, and what it carried
                 durations=[0.1] * 6, loop=False),
        ]


emit(Bercelame, __name__)
