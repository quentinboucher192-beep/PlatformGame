"""Outremonde, les Lacs du dessous: the Larmière (52x60, box 20x24), a flat hat of vault rock and the ONE huge drop of flesh that hangs from it by a
ringed neck; it flies, so its box ends (y 36) well above the point of the drop."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]


class LPose(Pose):
    # b: the whole beast up (whole pixels), lean: the hat, hang: the drop's point swings, long: it stretches, fat: its belly, tight: its neck, fil: the
    # filament's end, rip: the neck broken by that many pixels, hit: which of SPLASH leaves its point (1 to 4), drip: (dx, dy) of a drop of water from its point
    DEFAULTS = dict(dx=0, b=0, lean=0.0, hang=0.0, long=0.0, fat=0.0, tight=0.0, fil=0.0, up=0.0, sway=0.0, glow=0.0, rip=0, hit=0, drip=None,
                    crack=False, dead=False)


class Larmiere:
    ID = "larmiere"
    REGION = "lacs"
    W, H = 52, 60
    BOX = (15, 12, 35, 36)
    STUB = [(16, 22), (23, 22), (22, 27), (17, 28)]   # short, broken clean: longer, it is a muzzle
    DROP = [(27, 21), (36, 21), (36, 29), (38, 32), (40, 36), (41, 41), (39, 46), (35, 50), (33, 55), (31, 50), (27, 46), (25, 41), (26, 36), (27, 33), (28, 29)]
    SHADE = [(41, 41), (41, 43), (39, 47), (35, 51), (33, 55), (31, 50), (28, 48), (33, 50), (37, 48), (40, 45)]   # it turns away from the light, low and in front
    LIT = [(27, 21), (36, 21), (36, 29), (38, 32), (40, 37), (37, 36), (34, 34), (30, 34), (27, 38), (26, 42), (25, 41), (26, 36), (27, 33), (28, 29)]
    HAT = [(9, 20), (13, 16), (21, 16), (27, 13), (37, 16), (44, 20), (40, 24), (31, 23), (22, 25), (13, 24)]
    NOTCHES = [[(17, 26), (17, 24), (18, 26)], [(35, 26), (36, 23), (38, 26)], [(23, 13), (23, 15), (24, 14)]]   # what the water gnawed off its rim
    SKY = [[(14, 16), (20, 16)], [(26, 14), (29, 14)], [(34, 16), (37, 16)]]   # the surface, broken, on its ridge
    LEDGE = [[(12, 18), (22, 18), (22, 19), (12, 19)], [(27, 16), (36, 18), (40, 19), (30, 18)]]
    STRATA = [[(12, 22), (17, 21), (21, 22)], [(26, 20), (33, 20), (41, 21)]]
    FILAMENT = [(9, 22), (8, 26), (9, 29), (8, 32)]
    RINGS = [[(27, 27), (36, 27)], [(27, 31), (37, 31)]]
    CREST = [([(20, 15), (13, 14), (6, 16)], [(20, 15), (19, 10), (15, 7), (9, 6)]), ([(18, 17), (14, 16), (10, 17)], [(17, 16), (13, 14), (9, 14)])]
    PORES = [(37, 45), (34, 47), (31, 46)]   # under the swollen heart, well inside the skin
    SPLASH = [[((0, 0), (1, 0)), ((0, 1), (1, 1)), ((0, 1), (0, 3)), ((0, 0), (-2, -1)), ((1, 1), (2, 1))],
              [((0, 0), (0, 3)), ((-1, 1), (1, 1)), ((-1, 2), (1, 2))],
              [((0, 0), (1, 0)), ((0, 1), (1, 1)), ((1, 1), (1, 3)), ((1, 0), (3, -1)), ((0, 1), (-1, 1))],
              [((0, 1), (0, 2)), ((-1, 2), (0, 2))]]   # lines of pixels from under its point: the tear that tears itself off
    HEART = 29, 36
    STUMP = [(27, 21), (36, 21), (36, 27), (34, 28), (32, 26), (29, 28), (27, 26)]   # what the broken neck leaves under the hat
    # the hat broken in two: what each half keeps, the point it turns round
    HALVES = [([(0, 0), (33, 0), (33, 15), (31, 18), (32, 21), (31, 60), (0, 60)], (20, 20)),
              ([(33, 0), (52, 0), (52, 60), (31, 60), (32, 21), (31, 18), (33, 15)], (37, 20))]
    # the drop once fallen: a heap whose neck has folded over it, a wet sheet, a skin; then its heart, out
    HEAPS = [([(17, 59), (18, 55), (23, 53), (26, 49), (27, 45), (33, 43), (36, 45), (37, 50), (42, 53), (45, 56), (46, 59)], (28, 54, (7, 3))),
             ([(12, 59), (15, 57), (21, 55), (26, 53), (32, 54), (38, 55), (43, 57), (46, 59)], None),
             ([(16, 59), (18, 57), (25, 56), (32, 57), (37, 59)], None)]
    LIMP = [[(23, 23), (16, 22), (9, 26)], [(22, 26), (17, 26), (13, 29)]]   # its gills, torn off, that fall after the hat

    def hat(self, pts, p):
        return turned(pts, (26, 20), p.lean, 0, -p.b)

    def hung(self, pts, p):  # ONE function moves the drop and all it carries: soft, its point lags the most
        out = []
        for x, y in pts:
            k = min(1.0, max(0.0, (y - 23) / 32.0))
            neck, belly = max(0.0, 1 - abs(y - 29) / 6.0), math.cos(min(1.0, abs(y - 41) / 13.0) * PI / 2) ** 2
            side = 1 if x > 32 else -1
            out.append((x + p.hang * k ** 1.2 + side * (p.fat * belly - p.tight * neck), y + p.long * k - p.b))
        return out

    def carried(self, pts, p, y):  # what must keep its shape (heart, pores): moved whole, by whole pixels
        still = p.copy(fat=0.0, tight=0.0)
        my = self.hung([(32, y)], still)[0][1]
        return [(round(self.hung([(a, c)], still)[0][0]), c + round(my - y)) for a, c in pts]   # each slides as the skin does on its own row

    def ring(self, cv, i, p):  # calcite round its neck: it sticks out on both sides, gnawed in one place
        a, b = [(round(x), round(y)) for x, y in self.hung(self.RINGS[i], p)]
        thread(cv, [(a[0], a[1] + 1), (b[0] + 1, b[1] + 1)], P.tuf, 1, w=2, decal=False)
        thread(cv, [(a[0] - 1, a[1] + 1), (b[0] + 1, b[1] + 1)], P.tuf, 3)
        thread(cv, [(a[0] + 3 + 3 * i, a[1])], P.tuf, 3)

    def drop(self, cv, p, top=0):  # top: the neck is cut under that row
        pts = [(x, max(y, top)) for x, y in self.DROP] if top else self.DROP
        skin = flesh(cv, self.hung(pts, p), P.flesh, seed=2, soft=1.0, light=self.hung(self.LIT, p), dark=self.hung(self.SHADE, p), glint=0)
        thread(cv, self.hung([(40, 44), (38, 47), (35, 50)], p), P.flesh, 2, clip=skin)          # the light that went through it comes out below
        for line in ([(37, 31), (39, 34)], [(40, 37), (40, 38)], [(27, 34), (26, 36)]):           # the surface, broken, on its two shoulders
            thread(cv, self.hung(line, p), P.flesh, 0, clip=skin)
        for i in range(1 if top else 0, 2):
            self.ring(cv, i, p)
        beat = pouches(cv, self.carried([self.HEART], p, 39)[0], 7, P.coral, pulse=p.glow, crack=p.crack)
        dots = self.carried(self.PORES, p, 46)
        for x, y in dots:   # never on the outline nor under the heart: they would blink
            for dx, dy in ((0, 0), (2, 0), (-2, 0), (0, 2), (0, -2)):
                q = cv.T((x + dx + 0.5, y + dy + 0.5))
                at = int(q[1] * cv.R), int(q[0] * cv.R)
                if not skin[at] or (beat[at] and abs(dx) + abs(dy) == 0):
                    fail("larmiere: the pore %s is less than 2 pixels from the outline, or under the heart" % ((x, y),))
        pores(cv, dots, P.flesh)

    def vault(self, cv, p, crest=True):
        if crest:   # its debris have neither stump nor gills: they would make heads of them
            tuf(cv, self.hat(self.STUB, p), P.tuf, shade=1, seed=3, bite=0, pits=0, glint=0, light=())
        stone = tuf(cv, self.hat(self.HAT, p), P.tuf, seed=1, pits=0, glint=0, light=[self.hat(z, p) for z in self.LEDGE], holes=[self.hat(z, p) for z in self.NOTCHES])
        for lines, tone in ((self.STRATA, 3), (self.SKY, 0), ([[(44, 20)]], 3)):
            for line in lines:
                thread(cv, self.hat(line, p), P.tuf, tone, clip=stone)
        if crest:
            for i in (1, 0):  # the teeth of each on its outer side: none between the two; dead, they lie on one another: a gap between them is an eye
                gills(cv, [tuple(self.hat([(x, y - i * p.dead) for x, y in line], p) for line in self.CREST[i])], p.up, P.gill, w=(2,), tones=(1 + i,), out=1 - 2 * i, sway=p.sway * (1 - 0.4 * i), teeth=0 if p.dead else 3.5)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        thread(cv, swung(self.hat(self.FILAMENT, p), p.fil), P.flesh, 1, decal=False)
        if p.rip:  # the neck breaks between its two rings
            flesh(cv, self.hung(self.STUMP, p), P.flesh, soft=0.5, glint=0)
            self.ring(cv, 0, p)
            self.drop(cv, p.copy(b=p.b - p.rip), 30)
        else:
            self.drop(cv, p)
        self.vault(cv, p)
        x, y = self.hung([(33, 55)], p)[0]
        if p.drip:
            cv.part(line=False)
            cv.tcapsule((x + p.drip[0] + 0.5, y + p.drip[1] + 0.5), (x + p.drip[0] + 0.5, y + p.drip[1] + 1.5), 0.5, 0.5, P.water, flat=T[0])
        if p.hit:
            cv.part(line=False)
            r = (0.85, 0.2) if cv.R > 1 and p.hit % 2 else (0.5, 0.5)   # finer, its branches are points
            for a, b in self.SPLASH[p.hit - 1]:
                cv.tcapsule((round(x) + a[0] + 0.5, round(y) + a[1] + 1.5), (round(x) + b[0] + 0.5, round(y) + b[1] + 1.5), *r, P.flare, flat=T[1])
        return finish(drain(cv) if p.dead else cv)

    def skin(self, i):  # its drop alone, fallen on the last row of the frame, that empties
        cv, (pts, heart) = TCanvas(self.W, self.H), self.HEAPS[i]
        if i == 2:
            tidemark(cv, (27, self.H), 38, P.bare(P.tuf), h=3.0, seed=1)
        flesh(cv, pts, P.flesh, seed=2, soft=1.0, glint=0)
        if heart:  # its folds, its last ring askew
            for fold in ([(29, 49), (26, 53), (21, 56)], [(35, 48), (37, 53), (42, 56)]):
                thread(cv, fold, P.flesh, 3)
            thread(cv, [(28, 47), (35, 46)], P.tuf, 1)
            thread(cv, [(28, 48), (35, 47)], P.flesh, 3)
            pouches(cv, heart[:2], heart[2], P.coral, pulse=-1.0)
        if i == 1:
            gills(cv, [(line, line) for line in self.LIMP], 0.0, P.gill, teeth=0)
        beads = TCanvas(self.W, self.H)
        for x, y in ((5, 59), (49, 59)) if i == 2 else ():
            pearl(beads, (x, y), 1.0, P.bare(P.nacre))
        return over(finish(drain(cv)), finish(beads))

    def rubble(self, lay):   # its hat broken in two whole pieces: (to, angle) for each
        def dead(cv):
            self.vault(cv, LPose(), False)
            drain(cv)
        return shatter(self.W, self.H, dead, [(cut, c, to, ang) for (cut, c), (to, ang) in zip(self.HALVES, lay)])

    def alone(self, p):      # its hat, still up while the drop falls
        cv = TCanvas(self.W, self.H)
        thread(cv, swung(self.hat(self.FILAMENT, p), p.fil), P.flesh, 1, decal=False)
        flesh(cv, self.hat(self.STUMP, p), P.flesh, soft=0.5, glint=0)
        self.ring(cv, 0, p)
        self.vault(cv, p)
        return finish(drain(cv))

    def clips(self):
        F = lambda **kw: self.draw(LPose(**kw))  # noqa: E731
        return [
            clip("idle", [F(),
                          F(b=-1, glow=0.5, fil=-1, long=-1, hang=0.6, up=0.05, sway=-1),
                          F(b=-2, long=-3, fat=0.5, fil=-1, hang=1, up=0.1, drip=(0, 1)),
                          F(b=-1, long=-2, fil=1, hang=-0.6, up=0.05, sway=1, drip=(0, 3))], fps=6),
            clip("move", [F(lean=0.12, hang=-4, fil=-1, sway=-1),
                          F(lean=0.09, b=1, hang=-6, long=-1, fil=-3, up=0.1, sway=-2),
                          F(lean=0.06, hang=-4, long=1, fil=-2, up=0.2, sway=-1),
                          F(lean=0.09, b=1, hang=-2, up=0.1, sway=1, drip=(-4, 1))], fps=8),
            clip("telegraph", [F(up=0.5, tight=1, long=-1, fat=0.5, b=-1, fil=1),
                               F(up=0.8, tight=1, long=3, fat=1, glow=0.5, fil=-1, b=1),
                               F(up=1.0, tight=1, long=3, fat=2, glow=0.75, lean=-0.05, b=1),
                               F(up=1.0, tight=1, long=3, fat=2, glow=1.0, lean=-0.05, dx=1, fil=-1, b=1)], durations=[0.12, 0.12, 0.13, 0.13]),
            clip("attack", [F(up=1.0, tight=1, b=2, long=1, fat=0.5, glow=1.0, hit=1, fil=1, sway=-1),
                            F(up=0.95, b=-1, long=-2, fat=2, glow=0.75, hit=2, fil=-1, sway=1),
                            F(up=0.9, tight=1, b=2, long=1, fat=0.5, glow=1.0, hit=3, fil=1, sway=-1),
                            F(up=0.8, b=-1, long=-2, fat=1.5, glow=0.75, hit=2, fil=-1, sway=1),
                            F(up=0.5, b=1, glow=0.5, hit=4)], durations=[0.08] * 5, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, hang=-2, up=0.2)), weep(weep(F(dx=1, up=0.5, glow=-0.5, hang=2, fil=2), (23, 32), 0.6, P.water, n=1), (46, 27), 0.6, P.water, n=2, wide=7)], fps=12, loop=False),
            clip("death", [flash(F()),
                           weep(F(crack=True, up=0.3), (33, 43), 0.3, P.water, run=9),
                           F(dead=True, glow=-1.0, rip=3, b=1),
                           over(self.skin(0), self.alone(LPose(b=-3, lean=-0.05, fil=-2, dead=True))),
                           over(self.rubble([((18, 43), 0.18), ((41, 34), 0.45)]), self.skin(1)),
                           over(self.rubble([((19, 50), 0.08), ((40, 53), 0.2)]), self.skin(2))], durations=[0.1] * 6, loop=False),
        ]


emit(Larmiere, __name__)
