"""Outremonde, les Lacs du dessous: the Tufarque (104x52, box 40x36), a round vault of flesh that holds its breath behind a curtain of tuf."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]


def gnawed(pts, out=0.9):        # a gap of the curtain, its long edges bitten in uneven notches
    c, rim, k = [sum(q[i] for q in pts) / len(pts) for i in (0, 1)], [], 0
    for a, b in zip(pts, pts[1:] + pts[:1]):
        rim.append(a)
        ln = math.hypot(b[0] - a[0], b[1] - a[1])
        if ln > 5:
            n = (-(b[1] - a[1]) / ln, (b[0] - a[0]) / ln)
            n = n if n[0] * (a[0] - c[0]) + n[1] * (a[1] - c[1]) > 0 else (-n[0], -n[1])
            for t, d in (((0.2, 0), (0.32, 1), (0.46, 0), (0.62, 0), (0.7, 0.7), (0.82, 0)), ((0.35, 0), (0.55, 1.2), (0.72, 0)))[k % 2]:
                x, y = lerp2(a, b, t)
                rim.append((x + n[0] * d * out, y + n[1] * d * out))
            k += 1
    return rim


class TPose(Pose):
    DEFAULTS = dict(dx=0, sink=0.0, lean=0.0, glow=0.0, up=0.0, sway=0.0, swing=0.0, hem=(0, 0), slump=0.0, wide=0.0, roll=0.0, slab=False,
                    drip=0.0, chips=None, blow=None, crack=False)


class Tufarque:
    ID = "tufarque"
    REGION = "lacs"
    W, H = 104, 52               # the blow lies down to x 101
    BOX = (15, 16, 55, 52)
    FOOT = 51                    # the row of the ground
    VAULT = [(13, 51), (10, 43), (12, 33), (20, 22), (31, 17), (41, 18), (43, 32), (41, 51)]
    SHADE = [[(9, 42), (13, 46), (19, 48), (28, 48), (35, 45), (39, 38), (42, 27), (43, 51), (9, 51)],  # the shade follows the round of the vault, three pleats come out of it
             [(36, 29), (38, 31), (38, 37), (36, 42), (36, 36)], [(17, 43), (18, 44), (18, 49), (16, 49)], [(26, 44), (27, 45), (26, 50), (24, 50)]]
    SLACK = [(35, 28), (36, 28), (37, 29)]                                               # the lit lip of the first one, a skin too wide
    CRUST = [(10, 43), (11, 32), (16, 23), (24, 16), (33, 13), (42, 14), (42, 19), (33, 18), (24, 22), (17, 32), (15, 43)]
    CURTAIN = [(38, 13), (46, 15), (49, 18), (56, 20), (59, 25), (64, 28), (66, 36), (70, 43), (71, 49), (69, 51), (64, 51), (62, 47), (58, 51),
               (53, 51), (51, 49), (49, 51), (44, 51), (42, 45), (39, 51), (37, 40)]
    # lifted by 25 degrees, as it is seen then: a cut end 24 pixels high and four uneven folds, never a point
    LIFTED = turned([(40, 24), (37, 17), (43, 17), (45, 12), (48, 10), (55, 12), (61, 12), (67, 13), (75, 14), (77, 19), (77, 25), (79, 30), (80, 37), (79, 41), (76, 41), (74, 38),
                     (73, 43), (69, 44), (67, 40), (65, 45), (60, 46), (59, 43), (57, 48), (54, 47), (53, 41), (48, 34)], (40, 14), math.radians(25))
    GAPS = [[(46, 26), (48, 25), (49, 27), (47, 38), (45, 40), (44, 38)],
            [(55, 24), (58, 25), (60, 29), (59, 36), (58, 44), (55, 46), (52, 44), (53, 37), (52, 32)]]
    FOLDS = [[(51, 20), (50, 32), (49, 46)], [(63, 32), (63, 40), (66, 47)], [(41, 18), (41, 30), (40, 43)]]
    HINGE = 40, 14
    # the curtain flat on the ground, the frame of the blow: 66 pixels from the middle of the box, its two gaps lying too
    SLAB = [(47, 51), (48, 43), (45, 35), (44, 27), (50, 27), (54, 32), (57, 38), (62, 42), (65, 43), (73, 45), (81, 43), (88, 45), (95, 45), (100, 47), (101, 49), (99, 51)]
    SLITS = [[(57, 47), (64, 46), (67, 48), (64, 49), (58, 49)], [(74, 47), (80, 46), (87, 47), (89, 48), (86, 49), (75, 49)]]
    GAPS, SLITS = [gnawed(g, 0.7) for g in GAPS], [gnawed(g, 0.7) for g in SLITS]
    CREASES = [[(47, 28), (49, 35), (53, 42), (52, 50)], [(50, 29), (54, 37), (58, 42)]]
    CREST = [([(15, 27), (9, 34), (7, 43)], [(15, 27), (7, 21), (5, 13)]),              # its two gills, on the shoulder: lying, then erect
             ([(18, 24), (11, 29), (7, 37)], [(19, 23), (12, 16), (13, 7)])]
    VEIN = [(28, 28), (22, 26), (17, 26)]
    HEART = 26, 24
    PORES = [(21, 41), (25, 38), (30, 42)]
    # the dust at both ends of the blow, from the ground up behind the slab, then flat on it and in holes: (ovals, holes)
    DUST = ([oval(58, 40, 63, 45), oval(61, 36, 67, 44), oval(65, 34, 73, 44), oval(72, 37, 77, 45), oval(76, 41, 80, 45), oval(84, 42, 88, 46), oval(87, 38, 93, 46), oval(91, 36, 99, 46),
             oval(97, 39, 101, 50)], []), \
           ([oval(86, 50, 90, 51), oval(89, 47, 96, 51), oval(95, 49, 101, 51)], [[(91, 50), (93, 50)], [(95, 49)], [(98, 50)]])
    CHIPS = [(66, 46), (74, 42), (84, 28)]
    # broken: the curtain between its two gaps
    REAR = [(38, 13), (46, 15), (50, 19), (49, 25), (46, 26), (44, 38), (47, 40), (49, 46), (49, 51), (44, 51), (42, 45), (39, 51), (37, 40)]
    FORE = [(51, 20), (56, 20), (59, 25), (64, 28), (66, 36), (70, 43), (71, 49), (69, 51), (64, 51), (62, 47), (58, 51), (53, 51), (51, 47), (50, 32)]
    EYELET = [(55, 27), (58, 27), (60, 32), (59, 37), (57, 43), (55, 42), (54, 34)]
    EYELET = gnawed(EYELET, 0.7)
    # the crust in two hollow shells, as they lie: one on its back, its hollow up, the other upside down; (outline, hollow, lit lip)
    SHELLS = [([(0, 3), (4, 1), (11, 0), (18, 1), (22, 4), (20, 8), (16, 11), (10, 12), (5, 10), (1, 7)], [(2, 4), (6, 3), (11, 2), (17, 3), (20, 5), (15, 7), (9, 7), (4, 6)], [(3, 7), (9, 8), (15, 8), (20, 6)]),
              ([(0, 9), (2, 5), (6, 1), (11, 0), (16, 2), (19, 6), (20, 10), (17, 11), (13, 9), (8, 9), (3, 11)], [(5, 10), (8, 7), (12, 7), (15, 10), (12, 10), (8, 10)], [(4, 9), (7, 6), (12, 6)])]
    PLEATS = [(41, 18), (41, 30), (40, 43)], [(45, 19), (43, 28), (42, 42)], [(63, 32), (63, 40), (66, 47)]

    def soft(self, pts, p):      # what the flesh carries: its foot never moves, its top comes down by `sink` and goes forward by `lean`
        k = lambda y: max(0.0, (self.FOOT - y) / 38.0)  # noqa: E731
        return [(x + p.lean * k(y) ** 1.3 + p.wide * (x - 27) / 15.0 * (1 - k(y)), y + p.sink * k(y)) for x, y in pts]

    def mark(self, at, pts, p):  # a heart, pores: moved in one piece, by whole pixels
        x, y = self.soft([at], p)[0]
        return [(a + round(x - at[0]), b + round(y - at[1])) for a, b in pts]

    def flesh(self, cv, p):
        skin = flesh(cv, self.soft(self.VAULT, p), P.flesh, seed=2, dark=[self.soft(d, p) for d in self.SHADE])
        thread(cv, self.mark((36, 28), self.SLACK, p), P.flesh, 1, clip=skin)
        thread(cv, [(15, 51), (30, 51)], P.flesh, 2, clip=skin)                        # the light that went through it

    def life(self, cv, p, hard):  # the crest on the crust, the vein, the heart, the pores
        gills(cv, [(self.soft(a, hard), self.soft(b, hard)) for a, b in self.CREST], p.up, P.gill, w=(2, 2), tones=(2, 1), sway=p.sway)
        thread(cv, self.mark((26, 26), self.VEIN, p), P.vein)
        self.heart(cv, self.mark((26, 32), [self.HEART], p)[0], p)
        pores(cv, self.mark((25, 40), self.PORES, p), P.flesh)

    def heart(self, cv, at, p):
        pouches(cv, at, 7, P.coral, pulse=p.glow, crack=p.crack)
        if p.glow >= 0.75:       # hot, then white: all of one colour, its small pocket goes a pixel further out or the bean is lost
            x, y = at[0] + 8.0, at[1] + 6.5
            cv.part(line=False)
            for r, m in ((3.4, P.rim), (2.4, P.coral)):
                cv.tellipse((x, y), r, r, m, flat=T[0 if m is P.rim or p.glow >= 1 else 1])
            cv.tcapsule((at[0] + 4.5, at[1] + 3.5), (x, y), 1.5, 1.5, P.coral, flat=T[0 if p.glow >= 1 else 1])

    def crust(self, cv, p):      # rigid: it rides on the back
        (x, y), = self.mark((28, 18), [(0, 0)], p)
        tuf(cv, [(a, min(b, self.FOOT)) for a, b in turned(self.CRUST, (28, 22), p.roll, x, y)], P.tuf, seed=3)

    def curtain(self, cv, p):    # swing: turned round its hinge, forward and up (in degrees); its hem rests on the ground
        if p.slab:
            tuf(cv, self.SLAB, P.tuf, holes=self.SLITS, folds=self.CREASES, seed=2, pits=0.6)
            return
        (hx, hy), = self.mark((40, 16), [(0, 0)], p)
        if p.slump:                                                                    # out of breath: it comes down with the vault, its foot slides forward and drags
            put = lambda pts: self.soft([(x + p.slump * max(0.0, (y - 16) / 35.0), y) for x, y in pts], p)  # noqa: E731
            tuf(cv, put(self.CURTAIN), P.tuf, holes=[put(g) for g in self.GAPS], folds=[put(f) for f in self.FOLDS], seed=1)
            return
        fall = lambda y: max(0.0, (y - 13) / 38.0) ** 1.3  # noqa: E731
        put = lambda pts: turned([(x + p.hem[0] * fall(y), y + p.hem[1] * fall(y)) for x, y in pts], self.HINGE, -math.radians(p.swing), hx, hy)  # noqa: E731
        rest = not p.swing and not any(p.hem)
        rim = [(x, y0 if rest and y0 > 48 else min(y, self.FOOT)) for (x, y), (_, y0) in zip(put(self.LIFTED if p.swing else self.CURTAIN), self.LIFTED if p.swing else self.CURTAIN)]
        tuf(cv, rim, P.tuf, holes=[put(g) for g in self.GAPS], folds=[put(f) for f in self.FOLDS], seed=1)
        if p.drip:                                                                     # a drop falls through the wide gap
            tear(cv, [round(v) for v in put([(56, 26)])[0]], p.drip, P.water, fall=14)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        hard = TPose() if p.crack else p                                               # the flesh sinks first: the tuf stands a moment longer
        self.flesh(cv, p)
        self.crust(cv, hard)
        self.life(cv, p, hard)
        if p.blow:
            clouds, holes = self.DUST[p.blow > 0.3]
            flesh(cv, clouds, P.bare(P.tuf), lit=0.12 * (p.blow < 0.3), under=0, glint=0, holes=holes)
        self.curtain(cv, hard)
        for k, (x, y) in enumerate(self.CHIPS if p.chips is not None else ()):         # three flakes of tuf, out of the gaps
            y = min(50, y + (5, 9, 18)[k] * p.chips)
            tuf(cv, [(x, y), (x + 1, y), (x + 1 - k % 2, y + 1)], P.tuf, bite=0, pits=0, glint=0, under=0, soft=0)
        if p.blow == 0:
            burst(cv, (98.5, 44.5), 3, P.flare, tone=1)
        return finish(cv)

    def lay(self, cv, pts, x, ang, thin=1.0, up=0.0, wide=1.0, holes=(), folds=(), seed=1):  # a whole piece of tuf, turned, its lowest corner on the ground (`up` pixels above)
        c = [sum(q[k] for q in pts) / len(pts) for k in (0, 1)]
        put = lambda q: [(x + a * wide, b * thin) for a, b in turned(q, c, ang, -c[0], -c[1])]  # noqa: E731
        dy = self.FOOT - up - max(b for _, b in put(pts))
        move = lambda q: [(a, b + dy) for a, b in put(q)]  # noqa: E731
        tuf(cv, move(pts), P.tuf, holes=[move(h) for h in holes], folds=[move(f) for f in folds], seed=seed)

    def shell(self, cv, k, x, up=0.0, ang=0.0):
        rim, hollow, lip = self.SHELLS[k]
        at = lambda q: [(a + x - 11, b + self.FOOT - up - max(v for _, v in turned(rim, (11, 6), ang))) for a, b in turned(q, (11, 6), ang)]  # noqa: E731
        tuf(cv, at(rim), P.tuf, seed=3 + k)
        tuf(cv, at(hollow), P.bare(P.tuf), shade=2, lit=0, under=0, pits=0, glint=0, bite=0)
        thread(cv, at(lip), P.tuf, 1)

    def rubble(self, i):         # what the flesh carried, frames 2 to 6: it stands, breaks, falls forward, lies down in whole pieces
        cv = TCanvas(self.W, self.H)
        if i < 5:                # the crust: a hollow arch on its rear foot
            self.lay(cv, self.CRUST, (25.5, 25.5, 24.5)[i - 2], (0, 0.0, 0.42)[i - 2], up=(3, 0, 0)[i - 2], seed=3)
        else:
            self.shell(cv, 0, 14, up=(0, 2)[i - 5], ang=(0.35, 0)[i - 5])
            self.shell(cv, 1, (42, 43)[i - 5], up=(0, 2)[i - 5], ang=(-0.35, 0)[i - 5])
        if i == 2:
            self.curtain(cv, TPose())
        else:
            self.lay(cv, self.REAR, (43, 52, 61, 65)[i - 3], (-0.06, 0.6, 1.2, 1.5)[i - 3], (1, 1, 0.9, 0.8)[i - 3], wide=(1, 1, 0.8, 0.6)[i - 3], folds=self.PLEATS[:2], seed=1)
            self.lay(cv, self.FORE, (64, 80, 84, 80.5)[i - 3], (0.14, 0.6, 1.0, 1.6)[i - 3], (1, 1, 0.85, 0.65)[i - 3], holes=[self.EYELET], folds=self.PLEATS[2:], seed=2)
        if i == 6:               # the near edge of the ring passes before the shells
            thread(cv, [(8, 50), (11, 51), (43, 51), (46, 50)], P.bare(P.tuf), 1, decal=False)
        for x in ((34,), (34, 56), (34, 56, 80))[i - 4] if i > 3 else ():
            pearl(cv, (x, 50), 1.0, P.nacre)
        return finish(drain(cv))

    def skin(self, p):           # its flesh alone, dead
        cv = TCanvas(self.W, self.H)
        self.flesh(cv, p)
        self.life(cv, p, p)
        return finish(drain(cv))

    def clips(self):
        F = lambda **kw: self.draw(TPose(**kw))  # noqa: E731
        lifted = dict(sink=-1, lean=-1, swing=25, up=1)
        skin = self.skin(TPose(glow=-1.0))
        dead = [over(ebb(skin, t, P.tuf, ring=40, pearls=0), self.rubble(i)) for i, t in ((2, 0.2), (3, 0.6), (4, 0.8), (5, 0.95), (6, 1.0))]
        return [
            clip("idle", [F(sink=(0, -1, -1, 1)[i], glow=(0, 0.5, 0, 0)[i], sway=(0, -1, -1, 0)[i], up=(0, 0.06, 0.06, 0)[i], drip=(0.3, 0.5, 0.75, 1)[i])
                          for i in range(4)], fps=4),
            clip("telegraph", [F(sink=3, lean=-1, up=0.5), F(sink=1, lean=-2, up=0.8, glow=0.5, hem=(-3, -4)), F(glow=0.5, **lifted),
                               F(glow=0.75, chips=0.45, sway=1, **lifted), F(glow=1, chips=1, dx=1, sway=2, **lifted)], durations=[0.16] * 5),
            clip("attack", [F(sink=2, lean=5, roll=0.08, swing=45, up=0.9, glow=1), F(sink=12, lean=9, roll=0.3, slab=True, up=0.8, glow=1, blow=0),
                            F(sink=10, lean=7, roll=0.25, slab=True, up=0.65, glow=0.5, blow=0.12), F(sink=4, lean=3, roll=0.1, swing=22, up=0.5, blow=0.45)],
                 durations=[0.05] * 4, events=[(0, "fire")]),
            clip("dizzy", [F(sink=(6, 7, 4, 7)[i], lean=(0, -2, 0, 2)[i], roll=(0, -0.04, 0, 0.04)[i], slump=(7, 8, 5, 8)[i], wide=2, glow=0.5, up=0.1, sway=(0, -1, 0, 1)[i], drip=(0.75, 1, 0.3, 0.5)[i])
                           for i in range(4)], fps=6, loop=True),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5, glow=-0.5), (62, 18), 0.5, P.water)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True, sink=5), (29, 33), 0.4, P.water, run=7)] + dead, durations=[0.12] * 6 + [0.13], loop=False),
        ]


emit(Tufarque, __name__)
