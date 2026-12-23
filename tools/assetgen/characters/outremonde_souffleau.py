"""Outremonde, les Lacs du dessous: the Souffleau (44x28, box 14x16), a huge round cheek that holds its breath: a tail that thins out along the ground behind, and through
the cheek a long curved slit of void, the air it brought down from the surface. All flesh, no tuf. When it lets go, its cheek falls flat and two bubbles rise from the ground."""
import outremonde_common as om
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]


class SPose(Pose):
    DEFAULTS = dict(
        dx=0, dy=0,
        puff=0.0, reach=0.0, lift=0.0,      # the cheek: swollen all around, stretched ahead (below 0: pulled in), raised
        hump=0.0, tail=0.0, flat=0.0,       # the back raised, the tail's end moved, the whole body settled
        open=0.0, fill=0.0,                 # the slit: opened (below 0: pinched), filled with water
        glow=0.0, up=0.0, sway=0.0,         # the heart, the gills, the drift of their tips
        late=0,                             # the heart's lag behind the skin, in whole pixels
        jet=None, crack=False, split=False, dead=False)


def ramp(v, a, b):
    return smooth(min(1.0, max(0.0, (v - a) / (b - a))))


def curve(pts):
    for _ in range(2):              # the corners cut twice, the two ends kept
        pts = pts[:1] + [lerp2(a, b, t) for a, b in zip(pts, pts[1:]) for t in (0.25, 0.75)] + pts[-1:]
    return pts


def slit(cv, roof, floor, m, fill):
    """The kit's `airhole`, smooth at every scale: its two walls follow the edges of the slit and end in points."""
    roof, floor = curve(roof), curve(floor)
    hole, wall = om._cells(cv, roof + floor), P.solid(m)
    cv.erase(hole)
    cv.part(line=False)
    if fill:
        om._lay(cv, hole, 0, wall)
    for edge, tone, a, b in ((roof, 0, 0.12, 0.8), (floor, 1, 0.12, 0.8)):
        if fill and not tone:
            continue
        n = len(edge) - 1
        part = edge[om._px(a * n):om._px(b * n) + 1]
        if cv.R == 1:               # the first pixel of each column: no crumb of void between the wall and the skin
            om._lay(cv, hole & ~om._moved(hole, 0, -1 if tone else 1, cv) & (cv.px > min(part)[0]) & (cv.px < max(part)[0] + 1), tone, wall)
        else:
            rs = [0.1 + 0.45 * math.sin(PI * (i + 0.5) / len(part)) ** 0.5 for i in range(len(part))]
            out = 1 if tone else -1  # thinner, it stays against the skin
            cv.tchain([(x + 0.5, y + 0.5 + out * (0.55 - q)) for (x, y), q in zip(part, rs)], rs, wall, flat=T[tone], clip=hole)


def beat(cv, x, y, tone):
    """The swollen heart of the telegraph (`pouches`, all one tone), its small pocket 1 pixel further out: the hollow of the bean still reads at x1."""
    q = cv.T((x, y))
    bean = lambda g: np.logical_or.reduce([((cv.px - _x - w / 2) / (w / 2 + g)) ** 2 + ((cv.py - _y - h / 2) / (h / 2 + g)) ** 2 <= (1.06 if cv.R == 1 else 1.0)  # noqa: E731
                                           for _x, _y, w, h in ((q[0] - 1, q[1] - 1, 8, 7), (q[0] + 5, q[1] + 3, 4, 4))])
    cv.part(line=False)
    om._lay(cv, bean(1), 0, P.rim)
    om._lay(cv, bean(0), tone, P.coral)


class Souffleau:
    ID = "souffleau"
    REGION = "lacs"
    W, H = 44, 28
    BOX = (18, 12, 32, 28)
    BODY = [(8, 27), (11, 25), (14, 20), (16, 14), (21, 9), (27, 6), (32, 7), (36, 12), (36, 19), (34.5, 23), (32, 26), (28, 27)]
    ROOF, FLOOR = [(20, 17), (21, 13.5), (26, 11), (32, 11), (33.5, 12.5)], [(33, 14), (28, 14.9), (24.5, 16.2), (22, 17.3), (20, 17)]              # the two edges of the slit
    CREST = [([(17, 18), (13, 22)], [(17, 18), (11, 14), (10, 7)]),
             ([(15, 23), (9, 27)], [(15, 22), (7, 19), (5, 14)])]
    HEART = 22, 19
    PORES = [(34, 18), (33, 21), (34, 24)]

    def at(self, q, p):             # where a point of the sheet goes: everything the skin carries follows it
        x, y = q
        front, high, mid = ramp(x, 19, 36), max(0.0, (27 - y) / 21), ramp(x, 9, 22)
        nx = x + (p.reach + p.puff) * front + p.tail * (1 - ramp(x, 8, 19)) + 0.35 * max(0, p.flat - 1) * (x - 22) / 14 * (1 - high)
        ny = y - (p.lift + p.puff) * front * min(1, 0.35 * (y < 26) + 1.3 * high) - p.hump * mid * high + p.flat * high ** 0.8
        return nx, ny

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, p.dy))
        go = lambda pts, dy=0.0: [(a, b + dy) for a, b in (self.at(q, p) for q in pts)]  # noqa: E731
        near = lambda q: tuple(round(b - a) for a, b in zip(q, self.at(q, p)))          # noqa: E731  # by how many WHOLE pixels a small piece follows
        flesh(cv, go(self.BODY), P.flesh)
        if p.open > -1:
            slit(cv, go(self.ROOF[:1]) + go(self.ROOF[1:], -p.open), go([(x, y - p.fill * (21 < x < 30)) for x, y in self.FLOOR]), P.water, p.fill)
        else:                       # pinched: one line is left of it
            thread(cv, go([(20, 16), (24, 14), (28, 13), (32, 13)]), P.flesh, 4)
        thread(cv, go([(9, 27), (28, 27), (32, 26), (34.5, 23)]), P.flesh, 3)                 # the hem, up the overhang of the cheek
        thread(cv, go([(29, 27), (32, 26)]), P.flesh, 4)
        hx, hy = near((27.4, 21))
        hx, hy = hx + p.late, 0 if p.glow > 0 else min(hy, 2)                           # swollen, it stays off the ground and off the slit
        thread(cv, [(24 + hx, 22 + hy)] + go([(16, 23)]), P.vein)
        lie = lambda pts, q: [(x + near(q)[0], y + near(q)[1]) for x, y in pts]          # noqa: E731  # moved whole: its teeth never jump
        gills(cv, [(lie(a, q), [(x + p.tail, y) for x, y in b]) for (a, b), q in zip(self.CREST, ((15, 20), (10, 26)))], p.up, P.gill, sway=p.sway)
        if p.glow > 0.5:
            beat(cv, self.HEART[0] + hx, self.HEART[1] + hy, 1 if p.glow < 1 else 0)
        elif p.flat < 6:
            pouches(cv, (self.HEART[0] + hx, self.HEART[1] + hy), 6, P.coral, pulse=p.glow, crack=p.crack)
        else:                       # an empty skin: what is left of it is a stain
            thread(cv, [(22, 25), (27, 25)], P.coral, 4, w=2)
        px, py = near((31, 21))
        pores(cv, [(x + px, y + py) for x, y in self.PORES], P.flesh)
        if p.split:                 # the cheek torn open from its top down to the slit
            cv.erase(cv.poly_mask([cv.T(q) for q in go([(27.5, 3), (32, 3), (30.3, 12), (29, 12)])]))
        for a, b in p.jet or ():    # the air it lets go under its foot
            thread(cv, [(a, 29), (b, 29)], P.flare, 1, decal=False)
        return finish(drain(cv) if p.dead else cv)

    def rest(self, skin):           # the end: a ring of limestone broken twice, in it the empty skin, thicker on the cheek's side; then three pearls
        cv = TCanvas(self.W, self.H)
        ring = lambda pts, tone: thread(cv, pts, P.bare(P.tuf), tone, decal=False)      # noqa: E731
        ring([(17, 23), (32, 23), (37, 24), (40, 25), (37, 26), (33, 27)], 2)
        ring([(14, 23), (11, 23), (6, 24), (3, 25), (6, 26), (10, 27)], 2)
        if skin:
            flesh(cv, [(6, 26), (12, 25), (19, 24.6), (24, 23), (29, 22.6), (33, 24), (37, 26)], P.flesh, soft=1.0, glint=[[(13, 25), (15, 25)], [(25, 23), (29, 23)]])
            thread(cv, [(20, 26), (23, 25)], P.flesh, 4)
        cv.part(line=False)
        ring([(11, 27), (24, 27)], 1)
        ring([(27, 27), (33, 27)], 1)
        if skin:
            return finish(drain(cv))
        top = TCanvas(self.W, self.H)                                                   # far apart and never level (two side by side would be eyes)
        for c in ((10, 27), (20, 26), (33, 27)):
            pearl(top, c, 1, P.nacre)
        return over(finish(cv), finish(top))

    def clips(self):
        F = lambda **kw: self.draw(SPose(**kw))  # noqa: E731
        dead = F(dead=True, split=True, glow=-1.0, flat=2, lift=-1)
        wet = F(dead=True, glow=-1.0, flat=13, open=-1)
        return [
            clip("idle", [F(), F(puff=1, glow=0.5, sway=-1), F(puff=0.4, open=0.6), F(reach=-1, flat=1, sway=1)], fps=6),
            clip("walk", [F(reach=(2, 2, 0, 3, 1, 0)[i], hump=(-1, 0, 1, -1.2, 0.5, 1)[i], tail=(0, 1, 2, -1, 1, 2)[i], flat=(1, 0, 0, 1, 0, 0)[i],
                            lift=(0, 0, 0, 0, 0, 1)[i], late=(-1, 0, 1, -1, 0, 1)[i], sway=(1, 0, -1, 1, 0, -1)[i]) for i in range(6)], fps=10),
            clip("telegraph", [F(lift=2, up=0.5, glow=0.5), F(lift=3, puff=2, open=1, up=0.8, glow=0.5),
                               F(lift=3, puff=2, fill=1, up=1, glow=0.75, dx=-1), F(lift=3, puff=2, fill=1, up=1, glow=1)],
                 durations=[0.12, 0.12, 0.13, 0.13]),
            clip("attack", [F(dy=-2, reach=-3, lift=-3, hump=-1, open=-1, up=0.9, glow=0.5, jet=[(11, 12), (18, 20), (27, 28)]),
                            F(reach=-1, lift=-2, flat=3, open=-1, up=0.75, glow=0.5), F(reach=-1, lift=-1, flat=1, up=0.6), F(reach=0, flat=0, up=0.5)],
                 durations=[0.07, 0.07, 0.08, 0.08], events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1)), weep(F(dx=1, up=0.5), (36, 20), 0.7, P.water, wide=8)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(split=True, crack=True, up=0.2), (25, 23), 0.4, P.water, run=4),
                           weep(dead, (31, 3), 0.6, P.water, n=4, fall=4, wide=12), wet, self.rest(True), self.rest(False)],
                 durations=[0.1] * 6, loop=False),
        ]


emit(Souffleau, __name__)
