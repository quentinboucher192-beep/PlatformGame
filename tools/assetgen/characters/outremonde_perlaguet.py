"""Outremonde, les Lacs du dessous: the Perlaguet (56x36, box 14x12), a cave pearl in an open case of tuf whose hinge is BEHIND it. From afar it is an energy orb on the ground; its two valves snap shut.
The marks (P, T, E) are those of its style sheet. Too small for a vein or pores."""
from outremonde_common import *  # noqa: F401,F403

P = PAL["lacs"]


class PPose(Pose):  # y: the whole body lower; vx, vy, ang: the big valve moved, turned (degrees, below 0 it opens); shut 0..1: the big valve comes down in front of the pearl; reach 0..1: the small one goes to meet it; low: the lip turned down; px, py: the pearl; fore, rear: the feet
    DEFAULTS = dict(dx=0, y=0, vx=0, vy=0, ang=0.0, shut=0.0, reach=0.0, low=0.0, px=0, py=0, puff=0.0, fore=(0, 0), rear=(0, 0), up=0.0, sway=0.0, glow=0.0, hit=None, crack=False, dead=False)


def gnawed(pts, cups):
    """The outline `pts` with its bites, (edge, where along it 0..1, depth) each: they are part of the piece and turn with it (the bites of `tuf` are looked for again in every pose: they swarm)."""
    side = 1 if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(pts, pts[1:] + pts[:1])) > 0 else -1
    out = []
    for i, (a, b) in enumerate(zip(pts, pts[1:] + pts[:1])):
        out.append(a)
        ln = math.hypot(b[0] - a[0], b[1] - a[1])
        u, v = (b[0] - a[0]) / ln, (b[1] - a[1]) / ln
        for t, d in [c[1:] for c in cups if c[0] == i]:
            x, y = lerp2(a, b, t)
            out += [(x - 1.5 * u, y - 1.5 * v), (x - side * d * v, y + side * d * u), (x + 1.5 * u, y + 1.5 * v)]
    return out


class Perlaguet:
    ID = "perlaguet"
    REGION = "lacs"
    W, H = 56, 36
    BOX = (20, 24, 34, 36)
    HINGE = 19, 30
    VALVE = [(21, 31), (14, 27), (12, 19), (15, 12), (22, 8), (30, 8), (33, 11), (24, 12), (18, 16), (17, 23), (21, 28)]      # the big valve: its back, from the hinge to its edge, then its hollow
    CLOSED = [(20, 30), (16, 26), (18, 21), (24, 18), (32, 17), (40, 21), (45, 27), (38, 28), (31, 29), (25, 29), (21, 30)]   # the same, shut: seen from outside
    LIP = [(19, 30), (22, 35), (31, 35), (37, 32), (40, 28), (36, 30), (30, 32), (23, 32)]                                    # the small valve
    LIP_CLOSED = [(19, 31), (22, 35), (33, 35), (41, 32), (45, 28), (38, 31), (31, 31), (23, 31)]                             # reaching out to meet the other edge
    LAID = [(3, 35), (3, 32), (7, 29), (13, 28), (18, 31), (20, 35), (17, 35), (14, 34), (9, 34), (6, 35)]                   # the big valve, fallen on its hollow
    CUPS = [(1, 0.45, 1.2), (3, 0.45, 1.3), (8, 0.5, 1.0)]
    LIP_CUPS = [(1, 0.3, 1.0), (1, 0.8, 1.2)]
    PITS = [(14, 21), (19, 12), (27, 10)]
    BODY = [(19, 31), (20, 26), (31, 26), (36, 28), (35, 32), (22, 32)]
    PEARL = 27.5, 23.5
    CREST = [([(18, 31), (14, 30), (11, 28)], [(18, 30), (9, 28), (6, 17)]),               # its two gills, behind the hinge
             ([(18, 33), (14, 34), (11, 33)], [(18, 32), (8, 33), (4, 25)])]
    HEART = 30, 26

    def rock(self, cv, pts, cups, seed):
        mask = tuf(cv, [(x, min(35, y)) for x, y in gnawed(pts, cups)], P.tuf, seed=seed, bite=0, pits=0)
        for _ in range(2 if cv.R == 1 else 0):  # x1: a pixel alone on top is a horn that comes and goes as the piece turns
            full = np.pad(mask, 1)
            horn = mask & ~full[1:-1, :-2] & ~full[1:-1, 2:] & ~full[:-2, 1:-1]
            cv.erase(horn)
            mask = mask & ~horn
        return mask

    def valve(self, cv, p):
        at = lambda pts: turned(pts, self.HINGE, math.radians(p.ang), p.vx, p.y + p.vy)  # noqa: E731
        shut = [(x, y + p.y) for x, y in self.CLOSED]
        mask = self.rock(cv, [lerp2(a, b, p.shut) for a, b in zip(at(self.VALVE), shut)], self.CUPS, 2)
        if p.shut:
            growth(cv, mask, (self.HINGE[0], self.HINGE[1] + p.y), P.tuf, (11, 17, 22))
        else:
            for q in at(self.PITS):
                thread(cv, [q], P.tuf, 3, clip=mask)

    def soft(self, cv, p):  # puff: its flesh swells
        flesh(cv, [(x, min(35, y + p.y)) for x, y in sag(self.BODY, -p.puff)], P.flesh)

    def lip(self, cv, p):
        self.rock(cv, [lerp2(a, (b[0], b[1] + p.y), p.reach) for a, b in zip(turned(self.LIP, self.HINGE, math.radians(p.low), 0, p.y), self.LIP_CLOSED)], self.LIP_CUPS, 3)

    def crest(self, cv, p):  # the teeth outside: over the upper one, under the lower one
        for i, plume in enumerate(self.CREST):
            gills(cv, [[[(a + 0.4 * p.shut * (18 - a), min(35 - i, b + p.y)) for a, b in line] for line in plume]], p.up, P.gill, w=(2 - i,), tones=(1 + i,), out=(1, -1)[i], sway=p.sway, teeth=(3.5, 5)[i])

    def heart(self, cv, p):  # shut in, it settles: a band of light between the two edges, not the round foot of a bean
        pouches(cv, (self.HEART[0], self.HEART[1] + p.y + 2 * (p.shut > 0)), 5, P.coral, pulse=p.glow, crack=p.crack)

    def nacre(self, cv, c, r=5.5, tones=(2, 1, 3, 2, 0), split=False):
        """The pearl; `tones`: its skin, its clear top, its shade (one crescent, low and behind), its growth line, its gleam. The marks of `pearl` fall apart into dots at x1."""
        x, y = c
        mask = cv.tellipse(c, r, r, P.nacre, flat=T[tones[2]])
        lay = lambda dx, dy, k, tone: cv.tellipse((x + dx, y + dy), r * k, r * k, P.nacre, flat=T[tone], decal=True, clip=mask)  # noqa: E731
        lay(0.16 * r, -0.2 * r, 0.96, tones[0])
        lay(0.1 * r, -0.3 * r, 0.66, tones[1])
        u, v = math.floor(x), math.floor(y)
        thread(cv, [(u, v - 4), (u - 1, v - 3.4), (u - 2, v - 2), (u - 2.3, v - 0.5), (u - 2, v + 1)], P.nacre, tones[3], clip=mask)
        for a, b in ((u + 1, u + 2), (u + 4, u + 4)) if tones[4] is not None else ():
            thread(cv, [(a, v - 3 + (a > u + 2)), (b, v - 3 + (a > u + 2))], P.nacre, tones[4], clip=mask)
        if split:
            thread(cv, [(u + 1, v - 5), (u, v - 2), (u + 2, v + 1), (u + 1, v + 4)], P.nacre, 4, clip=mask)

    DULL = (3, 3, 4, 4, None)

    def draw(self, p):
        cv = TCanvas(self.W, self.H, offset=(p.dx, 0))
        for x, (gx, gy), tone in ((20, p.rear, 3), (33, p.fore, 2)):
            thread(cv, [(x + 0.4 * gx, 32 + p.y), (x + gx, 35 - gy)], P.tuf, tone, w=3, decal=False)
        if not p.shut:
            self.valve(cv, p)
        self.soft(cv, p)
        if not p.shut:  # hidden from the first frame of the blow: it would show through the bites
            self.nacre(cv, (self.PEARL[0] + p.px, self.PEARL[1] + p.y + p.py), tones=self.DULL if p.dead else (2, 1, 3, 2, 0))
        for piece in (self.heart, self.lip, self.crest, self.valve) if p.shut else (self.lip, self.crest, self.heart):  # closing, both valves pass before the heart: a clear bean under an arch is an eye
            piece(cv, p)
        if p.hit is not None:  # the two edges meet
            cv.t_off = (0, 0)
            if p.hit == 0:
                burst(cv, (49.5, 28.5), 3.5, P.flare, tone=1)
            for w, pts in ((2, [(50, 25)]), (1, [(51, 24), (52, 23)]), (2, [(52, 28)]), (1, [(53, 28), (54, 27)]), (1, [(47, 23), (47, 24)]), (2, [(50, 32)]), (1, [(51, 33)]), (1, [(46, 33)])) if p.hit else ():  # what falls back
                thread(cv, pts, P.bare(P.nacre), 0, w=w, decal=False)
        return finish(drain(cv) if p.dead else cv)

    def orb(self):  # what the player took for an orb, fallen on the ground and tarnished: a pearl, and an edge of limestone that comes through under it
        cv = TCanvas(self.W, self.H)
        self.nacre(cv, (27.5, 30.5), 4.5, (1, 0, 2, 1, None))
        self.lip(cv, PPose(y=4))
        return finish(cv)

    def end(self, i):  # 0..2: the big valve comes off and falls flat behind, the flesh empties over the edge of the lip, the pearl rolls, cracked
        cv = TCanvas(self.W, self.H)
        if i:  # what the water leaves: one line, all round
            thread(cv, [(4, 34), (12, 33), (40, 33), (48, 34), (44, 35), (10, 35), (4, 34)], P.bare(P.tuf), 2, decal=False)
        go = (3, 4, 4)[i]
        if i == 0:
            p = PPose(glow=-1.0, dead=True, y=1)
            cv.t_off = (go, 0)
            self.soft(cv, p)
            self.nacre(cv, (28.5, 25.5), tones=self.DULL)
            self.heart(cv, p)
            cv.t_off = (0, 0)
            self.rock(cv, [(10 + 0.75 * (x - 19), y) for x, y in turned(self.VALVE, (19, 19), math.radians(-75), 0, 5)], self.CUPS, 2)
        else:
            self.rock(cv, turned(self.LAID, (3, 35), math.radians((0, -7, 0)[i])), [(2, 0.5, 1.2), (3, 0.6, 1.0)], 2)
            self.nacre(cv, (31.5 + (i - 1), 27.5 + (i - 1)), tones=self.DULL, split=True)
        self.rock(cv, turned(self.LIP, self.HINGE, math.radians((0, 3, 8)[i]), go, 0), self.LIP_CUPS, 3)
        if i:
            flesh(cv, [(38, 35), (41, 33), (46, 33), (52, 35)] if i == 1 else [(34, 35), (40, 34), (46, 35)], P.flesh, soft=0.7, glint=0)
        if i == 2:  # three crumbs of limestone
            for q in ((22, 34), (51, 35), (54, 34)):
                thread(cv, [q], P.bare(P.tuf), 2, decal=False)
        return finish(drain(cv))

    def clips(self):
        F = lambda **kw: self.draw(PPose(**kw))  # noqa: E731
        orb = TCanvas(self.W, self.H)
        orb.part()
        orb.tellipse((27.5, 22.5), 4.5, 4.5, P.flare, flat=T[1])
        return [
            clip("idle", [F(), F(py=-1, puff=1, glow=0.5, sway=-1), F(sway=0), F(vy=-1, sway=1)], fps=6),
            clip("reveal", [finish(orb), self.orb(), F(y=4, ang=22, up=0.15, low=-4), F(ang=-8, up=0.5, glow=0.75), F(glow=0.5)], durations=[0.1] * 5),
            clip("walk", [F(y=-1, fore=(3, 0), rear=(-2, 0)), F(y=-2, vy=1, fore=(1, 0), rear=(0, 2), sway=1), F(y=-2, fore=(-1, 0), rear=(2, 1), sway=0.5),
                          F(y=-1, fore=(-2, 0), rear=(3, 0)), F(y=-2, px=-1, fore=(0, 2), rear=(1, 0), sway=-1), F(y=-2, fore=(2, 1), rear=(-1, 0), sway=-0.5)],
                 fps=12, events=[(0, "footstep"), (3, "footstep")]),
            clip("telegraph", [F(y=1, up=0.5), F(up=0.75, ang=-15, glow=0.5, puff=1), F(up=1, ang=-25, low=5, py=-1, glow=0.75, puff=1),
                               F(dx=-1, up=1, ang=-25, low=5, py=-1, glow=1, puff=1)], durations=[0.11, 0.11, 0.11, 0.12]),
            clip("attack", [F(dx=5, vx=4, ang=43, shut=0.92, reach=0.4, low=2, glow=1, up=0.5), F(dx=5, y=1, shut=1, reach=1, up=0.2, glow=1, hit=0),
                            F(dx=5, shut=1, reach=1, up=0.1, glow=0.5, hit=1), F(up=0.5, ang=6)], durations=[0.04] * 4, events=[(0, "fire")]),
            clip("hurt", [flash(F(dx=-1, vy=1)), weep(F(dx=1, up=0.5, vx=-1), (35, 12), 0.5, P.water)], fps=12, loop=False),
            clip("death", [flash(F()), weep(F(crack=True), (17, 30), 0.4, P.water, run=4), F(dead=True, glow=-1.0, vy=1)] + [self.end(i) for i in range(3)], durations=[0.1] * 6),
        ]


emit(Perlaguet, __name__)
