"""Outremonde, la Forge noyée: the Croquepalan (36x48, box 20x34), a feral hoist: a pierced link, a wheel, a great open hook. It flies."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["forge"]
WHEEL, HUB = (19.5, 22), (19.5, 21.5)      # the middle of the wheel; the heart
SHANK = (19, 31)                           # what the hook turns round
CREST = [([(11, 16), (4, 12), (8, 20)], [(10, 17), (5, 4), (17, 13)]),       # on the back of the wheel, lying then erect
         ([(9, 21), (2, 19), (8, 25)], [(8, 23), (2, 10), (11, 17)])]
TIP = (-11.6, 1.2)                         # the hook's point, from SHANK, behind the beast


def curve(pts, n=4):
    """`n` points between each two of `pts`, on the smooth line through them all (Catmull-Rom): no facet at x4."""
    out = []
    for i in range(len(pts) - 1):
        a, b, c, d = pts[max(0, i - 1)], pts[i], pts[i + 1], pts[min(len(pts) - 1, i + 2)]
        out += [tuple(b[k] + t * ((c[k] - a[k]) / 2 + t * ((2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) / 2 + t * (3 * b[k] - a[k] - 3 * c[k] + d[k]) / 2))
                      for k in (0, 1)) for t in (j / n for j in range(n))]
    return out + [pts[-1]]


HOOK = curve([(0, 1), (3.5, 2.6), (6.5, 5), (7.45, 8.2), (6.1, 11), (3.3, 12.7), (0, 13.1), (-3.3, 12.6), (-6, 10.8), (-8, 7.8), TIP])


class QPose(Pose):
    # dx, dy, tilt: the whole beast; ring: the link's lean in pixels; ringy: it stays behind by so many; hang: the hook's
    # swing (+: its point goes back); lift: the hook drawn up; face: 1 its point behind, -1 in front (between: half turned);
    # turn: the wheel, in turns; look: the eyes gone round the rim (+: down and forward); up, flap: the crest, its points blown to the right; open: the link broken
    DEFAULTS = dict(dx=0, dy=0, tilt=0.0, ring=0.0, ringy=0, hang=0.0, lift=0.0, face=1.0, turn=0.0, look=0.0, up=0.0, flap=0.0,
                    glow=0.0, heat=0.0, eye=1.0, crack=False, open=False, lines=False, hit=False, chips=False, cold=False, bolts=True)


class Croquepalan:
    ID = "croquepalan"
    REGION = "forge"
    W, H = 36, 48
    BOX = (8, 12, 28, 46)

    # ---- the three storeys, each on the canvas it is given
    def link(self, cv, p):
        x, y = 18 + p.ring, 6 + p.ringy
        bar(cv, [(x + 0.8, y + 2), (19, 14)], 2.0, P.iron, shade=1)
        cv.part()
        casting(cv, [((x, y), 5.0, 4.0, 0.0)], P.iron, crown=0, side=0, pits=0)
        cv.erase(cv.poly_mask([cv.T(q) for q in arc((x, y), 2.6, 0, TAU, 24, ry=2.0)]))
        if p.open:  # broken: a gap at its top right
            cv.erase(cv.poly_mask([cv.T(q) for q in ((x, y - 1), (x + 1, y - 6), (x + 6, y - 5), (x + 6, y - 1))]))

    def wheel(self, cv, p):
        casting(cv, [(14.5, 10.5), (24.5, 10.5), (28, 17), (11, 17)], P.iron, edge=0, crown=0, side=0, pits=0)  # the clevis
        comb(cv, CREST, p.up, P.blue, sway=p.flap)
        disc = roller(cv, WHEEL, (10.5, 10), P.scale, hub=0.72, heat=p.heat)
        for k in (0, 0.5) if p.bolts else ():                       # two bolts on the rim: they show that it turns
            a = TAU * (p.turn + 0.15 + k)
            self.stud(cv, (WHEEL[0] + 8.7 * math.cos(a), WHEEL[1] + 8.0 * math.sin(a)), disc)
        at = frame(WHEEL, p.look)
        for q in ((5.5, -6), (8.5, -2)) if p.eye is not None else ():
            q = at(*q)
            self.stud(cv, q, disc, light=False)
            bead(cv, q, P.eye, 2, 2, open=p.eye)

    def stud(self, cv, q, clip, light=True):
        # 2x2 whole pixels at `q`, in a dark socket that opens towards the hub; never tilted, like `bead`
        x, y = (round(v) for v in cv.T(q))
        hx, hy = cv.T(HUB)
        x0, y0 = x - 1 - (hx < x), y - 1 - (hy < y)
        cv.part(line=False)
        for a, b, w, k in ((x0, y0, 3, 4), (x - 1, y - 1, 2, 0))[:1 + light]:
            cv.poly([(a, b), (a + w, b), (a + w, b + w), (a, b + w)], P.scale, flat=T[k], decal=True, clip=clip)

    def heart(self, cv, p):
        core(cv, HUB, 4.5, P.acid, pulse=p.glow, crack=p.crack)

    def hook(self, cv, p):
        at = frame((SHANK[0], SHANK[1] - p.lift), p.hang)
        close = p.lift > 0 or p.face < 0
        go = lambda q: at(q[0] * p.face, q[1])  # noqa: E731
        mask = bar(cv, [go(q) for q in HOOK], [4.0] * (len(HOOK) - 7) + [4.0, 3.9, 3.7, 3.2, 2.6, 1.7, 0.6], P.iron,
                   heat=None if close else p.heat)
        if close:                                                   # no red on its shank, against the red of the wheel
            underglow(cv, mask & (cv.py > cv.T(at(0, 6))[1]), p.heat)
        return go(TIP)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, rot=p.tilt, center=WHEEL, offset=(p.dx, p.dy))
        self.link(cv, p)
        tip = self.hook(cv, p)
        low = 33.5 - max(1.5 * (p.face < 0), p.lift)
        casting(cv, [(16, 29), (23, 29), (21, low), (17, low)], P.iron, crown=0, pits=0)  # the swivel
        self.wheel(cv, p)
        self.heart(cv, p)
        for a, b in ((17.5, 1.5), (20.5, 7.5)), ((25.5, 4.5), (28.5, 10.5)), ((2.5, 30.5), (5.5, 36.5)):
            if p.lines:                                             # the air torn behind the dive, along its way
                cv.part(line=False)
                cv.line(a, b, P.bare(P.blue), T[0])
        for q in ((7.5, 29.5), (3.5, 33.5), (5.5, 39.5)) if p.chips else ():
            cv.part(line=False)
            cv.tline(q, (q[0] + 1, q[1]), P.bare(P.scale), T[1])
        img = finish(chill(cv) if p.cold else cv)
        if p.hit:                                                   # just past the point, square to the pixels: four equal branches
            x, y = cv.T(tip)
            star = TCanvas(self.W, self.H)
            burst(star, (math.floor(x) + 0.5, math.floor(y) + 0.5), 4.0, P.flare)
            img = over(img, finish(star))
        return img

    def clips(self):
        F = lambda **kw: self.draw(QPose(**kw))  # noqa: E731
        s = 0.08                                                    # one pixel at the bottom of the hook
        idle = [F(), F(hang=1.5 * s, glow=0.25, up=0.06), F(hang=0.5 * s, dy=-1, ringy=1, glow=0.5, up=0.12),
                F(hang=-1.5 * s, dy=-1, ringy=1, glow=0.25, up=0.12, eye=0.0), F(hang=-2 * s, up=0.06, ring=-1), F(hang=-0.5 * s, ring=1)]
        move = [F(tilt=0.105, dx=-1, hang=h * s, turn=i / 12, up=0.1 * (i % 2), ring=r, dy=y, ringy=-y, flap=i % 2)
                for i, (h, r, y) in enumerate(((0.4, 0, 0), (2.5, 1.4, -1), (1.2, 1.4, -1), (2, 0, 0), (0, -1, 0), (-1, -1, 0)))]
        tele = [F(lift=2, up=0.5, glow=0.25, heat=0.2, eye=0.5),
                F(lift=2, up=0.8, glow=0.5, heat=0.5, face=-0.85, hang=s, eye=0.5, ring=1),
                F(lift=1, up=1.0, glow=0.75, heat=1.0, face=-1.0, hang=2 * s, eye=0.5, tilt=0.05),
                F(lift=1, up=1.0, glow=0.75, heat=1.0, face=-1.0, hang=3 * s, turn=-0.1, tilt=0.08, eye=0.5),
                F(lift=1, up=1.0, glow=1.0, heat=1.0, face=-1.0, hang=3 * s, turn=-0.4, tilt=0.08, dx=1, eye=0.5)]
        dive = dict(tilt=-0.436, face=-1.0, heat=1.0, flap=4, look=1.03, dx=-2)
        attack = [F(up=0.35, glow=1.0, turn=0.1, lift=1, hang=0.6, **dive), F(up=0.3, glow=1.0, turn=0.2, lift=-0.5, hang=0.97, ring=-1, lines=True, **dive),
                  F(up=0.3, glow=0.75, turn=0.3, lift=-2, hang=1.1, ring=-1, hit=True, **dive), F(up=0.3, glow=0.5, turn=0.31, lift=-1, hang=1.0, **dive)]
        return [
            clip("idle", idle, fps=8),
            clip("move", move, fps=10),
            clip("telegraph", tele, durations=[0.17, 0.17, 0.15, 0.15, 0.16]),
            clip("attack", attack, durations=[0.05] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, eye=0.0, flap=1)), F(dx=1, up=0.5, glow=-0.5, eye=0.5, chips=True)], fps=12, loop=False),
            clip("death", self.death(), fps=10, loop=False),
        ]

    # ---- the death: the wheel in two halves, its hub, the hook and the open link, each whole, each on its own canvas
    # `top`: the rear half cut off above it, and the end of the shank: they would only show as crumbs behind the other pieces
    def lay(self, rear, front, hub, hook, link, face=1.0, top=5):  # each: (where its middle goes, its angle); the hook from SHANK
        p = QPose(eye=None, open=True, cold=True, face=face, bolts=False)
        crack = [(19, 5), (18, 13), (20.5, 16), (18.5, 27), (20.5, 30), (19, 40)]

        def half(cv):
            self.wheel(cv, p)
            cv.erase(cv.poly_mask([cv.T(q) for q in arc(HUB, 6.0, 0, TAU, 24)]))
            chill(cv)

        def alone(piece, c, to, ang):
            cv = TCanvas(self.W, self.H, rot=ang, center=c, offset=(to[0] - c[0], to[1] - c[1]))
            piece(cv)
            return finish(chill(cv))

        def crook(cv):
            self.hook(cv, p)
            if top > 5:
                cv.erase(cv.poly_mask([cv.T(q) for q in arc(SHANK, 4.0, 0, TAU, 24)]))

        def boss(cv):
            roller(cv, HUB, 6.0, P.scale, hub=0)
            core(cv, HUB, 4.5, P.acid, pulse=-1.0)
        cut = lambda pts, w: shatter(self.W, self.H, half, [(pts, WHEEL) + w])  # noqa: E731
        return dict(rear=cut([(-9, top), (19, top)] + [q for q in crack if q[1] > top] + [(-9, 40)], rear),
                    front=cut([(45, 5)] + crack + [(45, 40)], front), hub=alone(boss, HUB, *hub),
                    hook=alone(crook, SHANK, *hook), link=alone(lambda cv: self.link(cv, p), (18, 6), *link))

    def death(self):
        F = lambda **kw: self.draw(QPose(**kw))  # noqa: E731

        def pile(**kw):                                             # from the back to the front
            parts = self.lay(**kw)
            return over(*[parts[k] for k in ("hub", "rear", "hook", "link", "front")])
        split = pile(rear=((19, 22), -0.05), front=((22.5, 23), 0.14), hub=((20.5, 23), 0), hook=((20, 31), 0.1), link=((20, 6), 0.25))
        fall = pile(rear=((14, 29), 0.8), front=((23.6, 40), -1.25), hub=((13, 40), 0), hook=((26, 32), 2.4), link=((28.2, 8.5), 0.6), face=-1.0, top=16)
        rest = pile(rear=((12, 41), 1.15), front=((24.6, 45), -1.571), hub=((10, 39.5), 0), hook=((24, 41), 2.68), link=((30, 31), 1.0),
                    face=-1.0, top=16)

        def steam(h, t):                                            # from the dead heart, in a slow S, wide at its foot
            cv = TCanvas(self.W, self.H)
            cv.part(line=False)
            pts = [(8.6 + 1.7 * math.sin(TAU * (0.055 * h * j / 10 + t)), 37 - h * j / 10) for j in range(11)]
            cv.tchain(pts, [1.2 - 0.06 * j for j in range(11)], P.steam, flat=T[1])
            return over(rest, fade(finish(cv), 0.5))
        return [flash(F(eye=0.0)), F(crack=True, eye=0.0), F(cold=True, glow=-1.0, eye=0.0, open=True), split, fall, steam(12, 0.0), steam(20, 0.05)]


emit(Croquepalan, __name__)
