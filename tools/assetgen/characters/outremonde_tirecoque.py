"""Outremonde, les Lacs du dessous: the Tirecoque (76x44, box 34x24), a low beam of flesh on two feet that pushes four blades of tuf. Its marks (P, T, E, px) are those of its sheet."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]
STILL = ((0, 0, 0.0),) * 4  # one (dx, dy, angle) per blade, the rear one first


class TPose(Pose):
    DEFAULTS = dict(dx=0, b=0, back=0.0, hang=0.0, tilt=0.0, blades=STILL, rear=(0, 0), fore=(0, 0), up=0.0, sway=0.0, glow=0.0, crack=False, dead=False, chips=False, blow=None)


class Tirecoque:
    ID = "tirecoque"
    REGION = "lacs"
    W, H = 76, 44
    BOX = (22, 20, 56, 44)
    REAR = [(19, 35), (28, 35), (24, 43), (15, 43)]                               # its two feet: the two first points hold to the beam, the others to the ground
    FORE = [(47, 35), (56, 35), (54, 41), (57, 43), (47, 43)]
    BEAM = [(17, 36), (17, 31), (22, 26), (35, 25), (51, 27), (58, 33), (56, 36)]
    BLADES = [([(24, 21), (16, 13), (14, 8), (25, 9), (35, 21)], (31, 21)),       # each blade and its hinge; its three last points: its ridge, which faces the light
              ([(38, 27), (36, 19), (35, 11), (41, 13), (50, 28)], (44, 27)),
              ([(47, 31), (46, 24), (46, 17), (51, 19), (60, 33)], (54, 31)),
              ([(65, 41), (55, 35), (57, 24), (64, 27), (71, 43)], (58, 31))]
    CREST = [([(21, 28), (17, 30), (15, 34), (15, 38)], [(19, 28), (14, 25), (10, 25), (7, 29)], [(19, 28), (13, 27), (9, 23), (8, 18)]),  # its two gills on the rump: lying
             ([(18, 31), (15, 33), (13, 36), (12, 40)], [(18, 31), (14, 32), (11, 34), (9, 37)], [(18, 30), (13, 31), (8, 31), (6, 27)])]  # against it, half way, erect
    GRIT = [[(71, 38), (73, 34), (73, 29), (70, 25)], [(73, 31), (70, 28), (72, 41), (74, 36)]]  # two grains, their way from frame to frame
    ENDS = [(14, -0.72), (31, -0.35), (45, 1.3), (61, -1.0)]                      # where each blade lies in the end: its middle, and how far it has turned

    def draw(self, p, blades=True):
        cv = TCanvas(self.W, self.H, offset=(round(p.dx), 0))

        def at(pts, soft=True):  # b: the breath, back: the rump stretched behind (below 0: huddled against the blades), tilt: all of it leaning on the prow
            pts = [(x - soft * p.back * max(0.0, min(1.0, (42 - x) / 22)), y - soft * p.b) for x, y in pts]
            return turned(pts, (66, 43), p.tilt)

        def whole(x, y):  # the same, for what sits on whole pixels
            return tuple(round(v) for v in at([(x, y)])[0])
        for pts, (fx, fy) in ((self.REAR, p.rear), (self.FORE, p.fore)):
            flesh(cv, at(pts[:2]) + [(x + fx, y - fy) for x, y in pts[2:]], P.flesh, shade=1, soft=1.0, glint=0, lit=0)
        belly = [(47, 36 + 0.6 * p.hang), (37, 36 + p.hang), (27, 36 + 0.7 * p.hang)]
        flesh(cv, at(self.BEAM + belly), P.flesh, seed=2)
        if blades:
            (dx, dy, ang), hinge = p.blades[0], self.BLADES[0][1]
            top = at(turned([(30, 20), (32, 20)], hinge, ang, dx, dy), False)     # what holds the first blade: flesh, wide at its foot, that bends with it
            foot, bend = at([(36, 27), (31, 27)]), max(-1.0, min(1.0, 8 * ang + dx))
            knee = [(x + bend, y) for x, y in (lerp2(top[1], foot[0], 0.55), lerp2(top[0], foot[1], 0.55))]
            flesh(cv, [top[0], top[1], knee[0], foot[0], foot[1], knee[1]], P.flesh, soft=0.5, glint=0, under=0)
            self.row(cv, [at(turned(pts, c, a, x, y), False) for (pts, c), (x, y, a) in zip(self.BLADES, p.blades)])
        root = whole(19, 29)
        way = (root[0] - 19, root[1] - 29)
        lag = lambda pts: [(x + way[0] * k, y + way[1]) for (x, y), k in zip(pts, (1, 0.75, 0.5, 0.3))]  # noqa: E731
        now = [lag([lerp2(m, s, 2 * p.up - 1) if p.up > 0.5 else lerp2(l, m, 2 * p.up) for l, m, s in zip(*plume)]) for plume in self.CREST]
        gills(cv, [(pts, pts) for pts in now], p.up, P.gill, sway=p.sway)
        heart = whole(26, 28)
        thread(cv, [(heart[0] + 3, heart[1] + 4), (heart[0] - 3, heart[1] + 3), (root[0] + 1, root[1] + 1)], P.vein)
        mid = whole(42, 33)
        pores(cv, [(mid[0] + x, mid[1] + y) for x, y in ((-3, -2), (0, 0), (3, -2))], P.flesh)
        self.bean(cv, heart, p.glow, p.crack)
        speck = lambda a, b: cv.tcapsule(*((x + 0.5 - round(p.dx), y + 0.5) for x, y in (a, b)), 0.5, 0.45, P.bare(P.tuf), flat=T[0])  # noqa: E731
        if p.chips:                                                               # the prow has bitten the ground: a roll of it, and what flies off, from the point up
            cv.part(line=False)
            cv.tellipse((71.8 - round(p.dx), 44), 2.4, 1.9, P.bare(P.tuf), flat=T[2])
            for a, b in (((72, 41), (73, 39)), ((74, 41), (74, 41))) if p.chips == 1 else (((71, 39), (72, 37)), ((74, 40), (74, 39))):
                speck(a, b)
        if p.blow is not None:
            high, i = p.blow
            cv.part(line=False)
            tip = (71, 72, 69, 70)[i]                                             # its two plumes, thrown up, then curled back over the ground
            for pts, tone in (((71, 43.5), (73.5, 43.5 - 0.3 * high), (74, 43.5 - 0.5 * high)), 1), (((69.5, 43.5), (72, 43 - 0.45 * high), (0.5 * tip + 36, 43 - 0.95 * high), (tip - 0.5, 43 - 1.15 * high)), 0):
                cv.tchain([(x - round(p.dx), y) for x, y in pts], [1.1 - 0.6 * k / (len(pts) - 1) for k in range(len(pts))], P.bare(P.tuf), flat=T[tone])
            for grain in self.GRIT:                                               # what the prow tears off the ground
                speck(grain[i], grain[i])
        return finish(drain(cv) if p.dead else cv)

    def bean(self, cv, at, pulse, crack):  # its heart, the contract of `pouches`, but LYING (7 by 5) and its small pocket 2 pixels out: here a rounder one is the eye of a head turned backwards
        g, hot, both = pulse >= 0.5, pulse >= 0.75, ((0, 0, 7, 5), (5, 3, 4, 4))

        def lay(ovals, m, tone, grow=0, dx=0, dy=0):
            for x, y, w, h in ovals:
                cv.tellipse((at[0] + x + w / 2 + dx, at[1] + y + h / 2 + dy), w / 2 + grow, h / 2 + grow, m, flat=T[tone], decal=True)
        cv.part(line=False)
        if pulse <= -1:
            return lay(both, P.coral, 4), lay(both, P.coral, 4, 0, -1, 1)
        lay(both, P.rim if hot else P.coral, 0 if hot else 3, g + hot, *((0, 0) if hot else (-1, 1)))
        lay(both, P.coral, 0 if pulse >= 1 else 1 if hot else 2, g)
        if crack:
            for k in (-1, 1):
                cv.tcapsule((at[0] + 2, at[1] + 3 - 2.5 * k), (at[0] + 7, at[1] + 3 + 2.5 * k), 0.5, 0.5, P.coral, flat=T[0], decal=True)
        elif not hot:
            lay(((1, 0, 5, 3), (4, 2, 3, 3)) if not g else ((0, -1, 6, 4), (4, 2, 4, 3)), P.coral, 1)

    def row(self, cv, blades):  # the four, each with a line of shade on the one behind
        seen = None
        for i, pts in enumerate(blades):
            if seen is not None:
                thread(cv, pts + pts[:1], P.tuf, 4, w=3, clip=seen)
            mask = self.blade(cv, i, pts)
            seen = mask if seen is None else seen | mask

    def blade(self, cv, i, pts):
        a, b, c = pts[2:]
        up = b[1] < (pts[0][1] + pts[1][1] + pts[4][1]) / 3                       # turned over, it no longer shows its ridge
        ridge = [[a, b, lerp2(b, c, 0.3)], [lerp2(b, c, 0.48), lerp2(b, c, 0.8)]]
        light = [pts[1], a, b, lerp2(b, c, 0.75), lerp2(pts[0], pts[1], 0.35)] if i % 2 else None
        mask = tuf(cv, pts, P.tuf, seed=i + 1, bite=0, pits=0.7, light=light, glint=ridge if up else 1)
        if i in (1, 2):
            thread(cv, [lerp2(a, b, 0.55), lerp2(pts[0], c, 0.62)], P.tuf, 3, clip=mask)
        else:
            growth(cv, mask, lerp2(pts[1], a, 0.5) if i else pts[4], P.tuf, (7, 13) if i else (9, 15))
        return mask

    def rubble(self, fell, drop, ring=0.0, pearls=()):  # its blades, standing on the flesh that empties, then lying down whole, one after the other: fell: how far, one per blade; drop: how far they came down
        cv = TCanvas(self.W, self.H)
        now = []
        for (pts, _), (x, ang), k in zip(self.BLADES, self.ENDS, fell):
            c = [(f([q[j] for q in pts]) + g([q[j] for q in pts])) / 2 for j, (f, g) in enumerate(((min, max),) * 2)]
            pts = turned(pts, c, ang * k, (x - c[0]) * k)
            low = max(q[1] for q in pts)
            to = lerp2((0, min(43, low + drop * (1.5 if not now else 1))), (0, 39), k)[1]
            now.append([(a, to + (b - low) * (1 - 0.2 * k)) for a, b in pts])
        self.row(cv, now)
        for x, y in pearls:
            pearl(cv, (x, y), 1.0, P.nacre)
        img = finish(drain(cv))
        if not ring:
            return img
        back, front = TCanvas(self.W, self.H), TCanvas(self.W, self.H)            # the ring of limestone, closed behind the blades and before them
        for part, a0 in ((back, PI), (front, 0)):
            thread(part, [(x - 0.5, y - 0.5) for x, y in arc((38, 40.4), 35 * ring, a0, a0 + PI, 24, 3)], P.bare(P.tuf), 2, decal=False)
        return finish(back), over(img, finish(front))

    def clips(self):
        F = lambda **kw: self.draw(TPose(**kw))  # noqa: E731
        up = lambda *ks: tuple((0, -k, a) for k, a in ks)  # noqa: E731
        walk = [dict(back=-2, rear=(2, 0), fore=(-3, 0), b=-1, sway=2, blades=up((0, -0.06), (0, 0), (0, 0), (0, 0))),       # it hauls: the prow first, the last blade lags
                dict(back=0, rear=(0, 0), fore=(1, 2), sway=0, blades=up((0, -0.03), (0, 0), (1, 0), (1, -0.03))),
                dict(back=2, rear=(-2, 0), fore=(3, 1), b=1, sway=-2, blades=up((0, 0.05), (1, 0), (1, 0), (1, 0))),
                dict(back=-2, rear=(-3, 0), fore=(2, 0), b=-1, sway=1, blades=up((1, 0.04), (0, 0), (0, 0), (0, 0))),
                dict(back=0, rear=(1, 2), fore=(0, 0), b=1, sway=-1, blades=up((0, -0.05), (0, 0), (0, 0), (1, -0.05))),
                dict(back=1, rear=(3, 1), fore=(-2, 0), sway=-1, blades=up((0, 0.0), (1, 0.02), (1, 0), (0, 0)))]
        prow = lambda a, k: ((0, 0, 0.5 * a), (0, 0, a), (0, 0, a), (0, -k, 1.2 * a))  # noqa: E731
        plant = lambda a, n=0: ((1, 0, a), (n, 0, 0.09), (n - 1, 0, 0.09), (-2, -1, 0.07))  # noqa: E731
        tele = [dict(back=3, up=0.5, glow=0.5, blades=prow(-0.05, 0)), dict(back=5, up=0.75, glow=0.5, blades=prow(-0.1, 2)), dict(back=5, up=1, glow=0.5, blades=plant(0.24)),
                dict(back=5, up=1, glow=0.75, b=-1, blades=plant(0.24, 1), chips=1), dict(back=6, up=1, glow=1, b=-1, blades=plant(0.3, 1), chips=2, dx=-1)]
        dead = dict(dead=True, glow=-1.0)
        skin = self.draw(TPose(**dead), False)
        ends = []
        for fell, drop, t, *ring in (((0, 0, 0, 0), 11, 0.4), ((0.55, 0, 0, 0), 12, 0.6), ((1, 0.5, 0, 0), 14, 0.75, 0.8, ((25, 41),)), ((1, 1, 0.35, 0), 14, 0.9, 0.9, ((25, 41), (58, 41))),
                                     ((1, 1, 1, 1), 14, 1.0, 1.0, ((25, 41), (41, 40), (58, 41)))):
            img, flat = self.rubble(fell, drop, *ring), ebb(skin, t, P.tuf, pearls=0, ring=0)
            ends.append(over(flat, img) if not ring else over(img[0], *(flat,) * (t < 1), img[1]))
        return [
            clip("idle", [F(), F(b=1, glow=0.5, sway=-1), F(hang=1, up=0.06, blades=((0, 0, -0.02),) + STILL[1:]), F(sway=1, blades=((-1, 0, -0.05),) + STILL[1:])], fps=6),
            clip("walk", [F(**kw) for kw in walk], fps=10, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(**kw) for kw in tele], durations=[0.15] * 5),
            clip("attack", [F(dx=-4, tilt=0.085, up=(0.7, 0.5, 0.45, 0.55)[i], back=(0, 1, 3, 1)[i], glow=0.75, sway=(0, 0, 0.5, 1)[i], blow=((4, 7, 5, 7)[i], i),
                              blades=((0, 0, (-0.12, -0.2, -0.24, -0.16)[i]),) + ((0, -(i == 3), 0.0),) * 3,
                              rear=((2, 0), (-1, 0), (-3, 1), (0, 2))[i], fore=((-2, 0), (0, 2), (2, 0), (0, 0))[i]) for i in range(4)], fps=12, loop=True),
            clip("recover", [F(b=(-2, -1, -2, -1)[i], hang=(2, 1, 2, 1)[i], glow=(0.5, 0, 0, 0)[i], up=(0.2, 0.1, 0, 0.1)[i], sway=(0, 1, 0, -1)[i],
                               blades=((-1, 0, -0.08), (-1, 0, -0.03), (0, 0, 0.0), (1, 0, 0.0)) if i == 3 else ((0, 1 - i % 2, 0.0),) * 3 + STILL[:1]) for i in range(4)], fps=6, loop=True),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5), (38, 37), 0.8, P.water, fall=4)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True), (28, 35), 0.4, P.water, run=4)] + ends, durations=[0.11] * 6 + [0.12], loop=False),
        ]


emit(Tirecoque, __name__)
